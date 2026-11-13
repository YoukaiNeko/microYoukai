/* ===========================================================================
 * src/my_ui_event.c - 像素 UI 事件派发器（my_ui_node 树）
 *
 * 与世界派发器分离：
 *   - 命中测试直接使用绝对像素矩形与 world_z；
 *   - 不读取 my_event.wx/wy；
 *   - 事件坐标从窗口像素坐标进入，不经过米制换算。
 * =========================================================================== */
#include "core/my_event.h"

#include "core/my_window.h"

#include <stdlib.h>
#include <string.h>

static my_list_head g_ui_dispatchers;
static int g_ui_dispatchers_ready = 0;
static unsigned int g_ui_pick_generation = 1;

static void list_insert_before(my_list_head* node, my_list_head* where) {
    node->next = where;
    node->prev = where->prev;
    where->prev->next = node;
    where->prev = node;
}

static void list_remove(my_list_head* node) {
    node->prev->next = node->next;
    node->next->prev = node->prev;
    node->next = node;
    node->prev = node;
}

static int event_mask_ok(int type) {
    return type > MY_EV_NONE && type < MY_EV_COUNT;
}

static int dispatch_chain(my_ui_dispatcher* self, my_ui_node* target,
                          my_event* ev);

void my_ui_event_pick_invalidate(void) {
    g_ui_pick_generation++;
    if (g_ui_pick_generation == 0u) {
        g_ui_pick_generation = 1u;
    }
}

void my_ui_event_object_gone(my_object* obj) {
    my_list_head* node;

    my_ui_event_pick_invalidate();
    if (!g_ui_dispatchers_ready) {
        return;
    }
    for (node = g_ui_dispatchers.next; node != &g_ui_dispatchers;
         node = node->next) {
        my_ui_dispatcher* dispatcher = MY_CONTAINER_OF(node, my_ui_dispatcher,
                                                       active_link);
        if ((my_object*)dispatcher->focus == obj) {
            dispatcher->focus = NULL;
        }
        if ((my_object*)dispatcher->hover == obj) {
            dispatcher->hover = NULL;
        }
        if ((my_object*)dispatcher->pressed == obj) {
            dispatcher->pressed = NULL;
        }
    }
}

/* --------------------------------------------------------------------------
 * 生命周期
 * -------------------------------------------------------------------------- */
void my_ui_dispatcher_init(my_ui_dispatcher* self, struct my_window* window) {
    memset(self, 0, sizeof(*self));
    self->window = window;
    self->root = NULL;
    my_list_init(&self->notifiers);

    if (!g_ui_dispatchers_ready) {
        my_list_init(&g_ui_dispatchers);
        g_ui_dispatchers_ready = 1;
    }
    my_list_init(&self->active_link);
    list_insert_before(&self->active_link, &g_ui_dispatchers);
}

void my_ui_dispatcher_free(my_ui_dispatcher* self) {
    if (self == NULL) {
        return;
    }
    while (!my_list_empty(&self->notifiers)) {
        my_notifier* cur = MY_CONTAINER_OF(self->notifiers.next, my_notifier, node);
        my_dispatcher_notifier_del(cur);
    }
    if (self->active_link.next != NULL && self->active_link.prev != NULL) {
        list_remove(&self->active_link);
    }
    free(self->picks);
    self->picks = NULL;
    self->pick_count = 0;
    self->pick_capacity = 0;
    self->root = NULL;
    self->window = NULL;
}

void my_ui_dispatcher_set_root(my_ui_dispatcher* self, my_ui_node* root) {
    if (self == NULL) {
        return;
    }
    self->root = root;
    self->focus = NULL;
    self->hover = NULL;
    self->pressed = NULL;
    self->pick_ready = 0;
}

/* --------------------------------------------------------------------------
 * 通知链
 * -------------------------------------------------------------------------- */
my_notifier* my_ui_dispatcher_notifier_add(my_ui_dispatcher* self, int priority,
                                           int (*call)(my_notifier*, my_event*),
                                           void* data) {
    my_notifier* notifier;
    my_list_head* node;

    if (self == NULL || call == NULL) {
        return NULL;
    }
    notifier = (my_notifier*)calloc(1, sizeof(*notifier));
    if (notifier == NULL) {
        return NULL;
    }
    notifier->priority = priority;
    notifier->call = call;
    notifier->data = data;

    node = self->notifiers.next;
    while (node != &self->notifiers) {
        my_notifier* cur = MY_CONTAINER_OF(node, my_notifier, node);
        if (cur->priority < priority) {
            break;
        }
        node = node->next;
    }
    list_insert_before(&notifier->node, node);
    return notifier;
}

static int notify_all(my_ui_dispatcher* self, my_event* ev) {
    my_list_head* node = self->notifiers.next;

    while (node != &self->notifiers) {
        my_notifier* cur = MY_CONTAINER_OF(node, my_notifier, node);
        node = node->next;
        if (cur->call != NULL && cur->call(cur, ev) == MY_EV_CONSUMED) {
            ev->flags |= MY_EVF_HANDLED;
            return 1;
        }
    }
    return 0;
}

/* --------------------------------------------------------------------------
 * 队列
 * -------------------------------------------------------------------------- */
void my_ui_dispatcher_push(my_ui_dispatcher* self, const my_event* ev) {
    if (self == NULL || ev == NULL) {
        return;
    }
    if (self->queue_count >= MY_DISPATCH_QUEUE_MAX) {
        self->queue_head = (self->queue_head + 1) % MY_DISPATCH_QUEUE_MAX;
        self->queue_count--;
        self->dropped++;
    }
    self->queue[self->queue_tail] = *ev;
    self->queue_tail = (self->queue_tail + 1) % MY_DISPATCH_QUEUE_MAX;
    self->queue_count++;
}

static int queue_pop(my_ui_dispatcher* self, my_event* out) {
    if (self->queue_count <= 0) {
        return 0;
    }
    *out = self->queue[self->queue_head];
    self->queue_head = (self->queue_head + 1) % MY_DISPATCH_QUEUE_MAX;
    self->queue_count--;
    return 1;
}

/* --------------------------------------------------------------------------
 * 命中测试
 * -------------------------------------------------------------------------- */
static int pick_push(my_ui_dispatcher* self, my_ui_node* node) {
    my_ui_pick_item* items;
    int capacity;

    if (self->pick_count == self->pick_capacity) {
        capacity = self->pick_capacity != 0 ? self->pick_capacity * 2 : 32;
        items = (my_ui_pick_item*)realloc(
            self->picks, (size_t)capacity * sizeof(*items));
        if (items == NULL) {
            return 0;
        }
        self->picks = items;
        self->pick_capacity = capacity;
    }
    self->picks[self->pick_count].node = node;
    self->picks[self->pick_count].z = node->world_z;
    self->picks[self->pick_count].seq = self->pick_count;
    self->pick_count++;
    return 1;
}

static int pick_collect(my_ui_dispatcher* self, my_ui_node* node) {
    my_ui_node* child;

    if (node == NULL || !my_ui_node_valid(node) || node->visible == 0) {
        return 1;
    }
    if (node->pickable != 0 && node->pw > 0.0 && node->ph > 0.0) {
        if (!pick_push(self, node)) {
            return 0;
        }
    }
    for (child = my_ui_node_first_child(node); child != NULL;
         child = my_ui_node_next_sibling(child)) {
        if (!pick_collect(self, child)) {
            return 0;
        }
    }
    return 1;
}

static int pick_compare(const void* lhs, const void* rhs) {
    const my_ui_pick_item* a = (const my_ui_pick_item*)lhs;
    const my_ui_pick_item* b = (const my_ui_pick_item*)rhs;

    if (a->z < b->z) return -1;
    if (a->z > b->z) return 1;
    return a->seq - b->seq;
}

static void pick_rebuild(my_ui_dispatcher* self) {
    my_ui_node* child;

    self->pick_count = 0;
    if (self->root != NULL) {
        for (child = my_ui_node_first_child(self->root); child != NULL;
             child = my_ui_node_next_sibling(child)) {
            if (!pick_collect(self, child)) {
                break;
            }
        }
    }
    if (self->pick_count > 1) {
        qsort(self->picks, (size_t)self->pick_count, sizeof(self->picks[0]),
              pick_compare);
    }
    self->pick_generation = g_ui_pick_generation;
    self->pick_ready = 1;
    self->pick_rebuilds++;
}

my_ui_node* my_ui_dispatcher_pick(my_ui_dispatcher* self, double px, double py) {
    int i;

    if (self == NULL) {
        return NULL;
    }
    if (!self->pick_ready || self->pick_generation != g_ui_pick_generation) {
        pick_rebuild(self);
    }
    for (i = self->pick_count - 1; i >= 0; i--) {
        if (my_ui_node_contains(self->picks[i].node, px, py)) {
            return self->picks[i].node;
        }
    }
    return NULL;
}

/* --------------------------------------------------------------------------
 * 派发
 * -------------------------------------------------------------------------- */
static int call_object(my_ui_node* node, my_event* ev, int phase) {
    my_object* base = &node->base;
    my_list_head* list;
    int consumed = 0;

    ev->target = base;
    ev->phase = phase;

    if (phase != MY_EV_PHASE_CAPTURE &&
        my_ui_node_event(node, ev) == MY_EV_CONSUMED) {
        consumed = 1;
    }

    list = base->listeners.next;
    while (list != &base->listeners) {
        my_listener* listener = MY_CONTAINER_OF(list, my_listener, node);
        list = list->next;

        if (phase == MY_EV_PHASE_CAPTURE &&
            (listener->flags & MY_LISTENER_CAPTURE) == 0u) {
            continue;
        }
        if (phase == MY_EV_PHASE_BUBBLE &&
            (listener->flags & MY_LISTENER_CAPTURE) != 0u) {
            continue;
        }
        if (!event_mask_ok(ev->type) ||
            (listener->mask & MY_EV_MASK(ev->type)) == 0) {
            continue;
        }
        if (listener->call != NULL &&
            listener->call(base, ev, listener->userdata) == MY_EV_CONSUMED) {
            consumed = 1;
            break;
        }
    }
    if (consumed) {
        ev->flags |= MY_EVF_HANDLED;
    }
    return consumed;
}

static int call_stops(my_ui_node* node, my_event* ev, int phase) {
    return call_object(node, ev, phase) || (ev->flags & MY_EVF_HANDLED);
}

static int dispatch_capture(my_ui_node* node, my_ui_node* target, my_event* ev) {
    my_ui_node* parent = my_ui_node_parent(node);

    if (parent != NULL) {
        if (dispatch_capture(parent, target, ev)) {
            return 1;
        }
    }
    if (node == target) {
        return 0;
    }
    return call_stops(node, ev, MY_EV_PHASE_CAPTURE);
}

static int dispatch_bubble(my_ui_node* node, my_ui_node* root, my_event* ev) {
    while (node != NULL) {
        if (call_stops(node, ev, MY_EV_PHASE_BUBBLE)) {
            return 1;
        }
        if (node == root) {
            break;
        }
        node = my_ui_node_parent(node);
    }
    return 0;
}

static int dispatch_chain(my_ui_dispatcher* self, my_ui_node* target,
                          my_event* ev) {
    if (target == NULL || !my_ui_node_valid(target)) {
        return 0;
    }
    if (dispatch_capture(target, target, ev)) {
        return 1;
    }
    if (call_stops(target, ev, MY_EV_PHASE_TARGET)) {
        return 1;
    }
    return dispatch_bubble(my_ui_node_parent(target), self->root, ev);
}

static void synthetic(my_ui_dispatcher* self, const my_event* source, int type,
                      my_ui_node* target) {
    my_event ev = *source;

    ev.type = type;
    ev.flags = 0;
    ev.target = NULL;
    ev.window = self->window;
    dispatch_chain(self, target, &ev);
}

static void update_hover(my_ui_dispatcher* self, my_ui_node* hit, my_event* ev) {
    my_ui_node* old = self->hover;

    if (old == hit) {
        return;
    }
    self->hover = hit;
    if (old != NULL) {
        synthetic(self, ev, MY_EV_MOUSE_LEAVE, old);
    }
    if (hit != NULL) {
        synthetic(self, ev, MY_EV_MOUSE_ENTER, hit);
    }
}

static void update_focus(my_ui_dispatcher* self, my_ui_node* target, my_event* ev) {
    my_ui_node* old = self->focus;

    if (old == target) {
        return;
    }
    self->focus = target;
    if (old != NULL) {
        synthetic(self, ev, MY_EV_FOCUS_OUT, old);
    }
    if (target != NULL) {
        synthetic(self, ev, MY_EV_FOCUS_IN, target);
    }
}

static void dispatch_pointer(my_ui_dispatcher* self, my_event* ev) {
    my_ui_node* hit = my_ui_dispatcher_pick(self, ev->px, ev->py);

    switch (ev->type) {
    case MY_EV_MOUSE_MOVE:
        update_hover(self, hit, ev);
        if (self->pressed != NULL) {
            dispatch_chain(self, self->pressed, ev);
        } else if (hit != NULL) {
            dispatch_chain(self, hit, ev);
        } else {
            dispatch_chain(self, self->root, ev);
        }
        break;

    case MY_EV_MOUSE_DOWN:
        update_hover(self, hit, ev);
        update_focus(self, hit, ev);
        self->pressed = hit;
        dispatch_chain(self, hit != NULL ? hit : self->root, ev);
        break;

    case MY_EV_MOUSE_UP:
        if (self->pressed != NULL) {
            dispatch_chain(self, self->pressed, ev);
        } else {
            dispatch_chain(self, hit != NULL ? hit : self->root, ev);
        }
        self->pressed = NULL;
        update_hover(self, hit, ev);
        break;

    case MY_EV_WHEEL:
        dispatch_chain(self, hit != NULL ? hit : self->root, ev);
        break;

    default:
        dispatch_chain(self, self->root, ev);
        break;
    }
}

static void dispatch_key(my_ui_dispatcher* self, my_event* ev) {
    my_ui_node* target = self->focus;

    if (target == NULL || !my_ui_node_valid(target)) {
        self->focus = NULL;
        target = self->root;
    }
    dispatch_chain(self, target, ev);
}

static int route(my_ui_dispatcher* self, my_event* ev) {
    switch (ev->type) {
    case MY_EV_MOUSE_MOVE:
    case MY_EV_MOUSE_DOWN:
    case MY_EV_MOUSE_UP:
    case MY_EV_WHEEL:
    case MY_EV_MOUSE_ENTER:
    case MY_EV_MOUSE_LEAVE:
        dispatch_pointer(self, ev);
        break;

    case MY_EV_KEY_DOWN:
    case MY_EV_KEY_UP:
    case MY_EV_TEXT:
    case MY_EV_GAMEPAD_BUTTON_DOWN:
    case MY_EV_GAMEPAD_BUTTON_UP:
    case MY_EV_GAMEPAD_AXIS:
        dispatch_key(self, ev);
        break;

    case MY_EV_WINDOW_LEAVE:
        update_hover(self, NULL, ev);
        dispatch_chain(self, self->root, ev);
        break;

    case MY_EV_FOCUS_OUT:
        self->pressed = NULL;
        dispatch_chain(self, self->root, ev);
        break;

    default:
        dispatch_chain(self, self->root, ev);
        break;
    }
    return (ev->flags & MY_EVF_HANDLED) != 0;
}

static int dispatch_window_listeners(my_ui_dispatcher* self, my_event* ev,
                                     int phase) {
    my_object* base;
    my_list_head* node;

    if (self == NULL || !my_window_valid(self->window)) {
        return 0;
    }
    base = &self->window->base;
    ev->target = base;
    ev->phase = phase;

    node = base->listeners.next;
    while (node != &base->listeners) {
        my_listener* listener = MY_CONTAINER_OF(node, my_listener, node);
        node = node->next;

        if (phase == MY_EV_PHASE_CAPTURE &&
            (listener->flags & MY_LISTENER_CAPTURE) == 0u) {
            continue;
        }
        if (phase == MY_EV_PHASE_BUBBLE &&
            (listener->flags & MY_LISTENER_CAPTURE) != 0u) {
            continue;
        }
        if (!event_mask_ok(ev->type) ||
            (listener->mask & MY_EV_MASK(ev->type)) == 0) {
            continue;
        }
        if (listener->call != NULL &&
            listener->call(base, ev, listener->userdata) == MY_EV_CONSUMED) {
            ev->flags |= MY_EVF_HANDLED;
            return 1;
        }
    }
    return 0;
}

int my_ui_dispatcher_dispatch_now(my_ui_dispatcher* self, my_event* ev) {
    if (self == NULL || ev == NULL) {
        return 0;
    }
    ev->window = self->window;
    ev->target = NULL;
    ev->phase = 0;
    ev->flags &= ~MY_EVF_HANDLED;

    if (notify_all(self, ev)) {
        return 1;
    }
    if (dispatch_window_listeners(self, ev, MY_EV_PHASE_CAPTURE)) {
        return 1;
    }
    if (route(self, ev)) {
        return 1;
    }
    return dispatch_window_listeners(self, ev, MY_EV_PHASE_BUBBLE);
}

int my_ui_dispatcher_flush(my_ui_dispatcher* self) {
    my_event ev;
    int count = 0;

    if (self == NULL) {
        return 0;
    }
    if (self->focus != NULL && !my_ui_node_valid(self->focus)) {
        self->focus = NULL;
    }
    if (self->hover != NULL && !my_ui_node_valid(self->hover)) {
        self->hover = NULL;
    }
    if (self->pressed != NULL && !my_ui_node_valid(self->pressed)) {
        self->pressed = NULL;
    }
    while (queue_pop(self, &ev)) {
        my_ui_dispatcher_dispatch_now(self, &ev);
        count++;
    }
    return count;
}

/* --------------------------------------------------------------------------
 * 查询/控制
 * -------------------------------------------------------------------------- */
my_ui_node* my_ui_dispatcher_focus(const my_ui_dispatcher* self) {
    return self != NULL ? self->focus : NULL;
}

my_ui_node* my_ui_dispatcher_hover(const my_ui_dispatcher* self) {
    return self != NULL ? self->hover : NULL;
}

my_ui_node* my_ui_dispatcher_pressed(const my_ui_dispatcher* self) {
    return self != NULL ? self->pressed : NULL;
}

void my_ui_dispatcher_set_focus(my_ui_dispatcher* self, my_ui_node* node) {
    my_event ev;

    if (self == NULL) {
        return;
    }
    memset(&ev, 0, sizeof(ev));
    ev.window = self->window;
    update_focus(self, node, &ev);
}

void my_ui_dispatcher_clear_hover(my_ui_dispatcher* self) {
    my_event ev;
    my_ui_node* old;

    if (self == NULL) {
        return;
    }
    old = self->hover;
    self->hover = NULL;
    if (old == NULL) {
        return;
    }
    memset(&ev, 0, sizeof(ev));
    ev.window = self->window;
    ev.type = MY_EV_MOUSE_LEAVE;
    dispatch_chain(self, old, &ev);
}

void my_ui_dispatcher_clear_pointer(my_ui_dispatcher* self) {
    if (self == NULL) {
        return;
    }
    self->pressed = NULL;
    my_ui_dispatcher_clear_hover(self);
}

unsigned int my_ui_dispatcher_dropped(const my_ui_dispatcher* self) {
    return self != NULL ? self->dropped : 0;
}

unsigned int my_ui_dispatcher_pick_rebuilds(const my_ui_dispatcher* self) {
    return self != NULL ? self->pick_rebuilds : 0;
}
