/* ===========================================================================
 * include/core/my_event.h - 世界事件派发器与像素 UI 事件派发器
 *
 * 两个派发器共享 my_event / my_listener / my_notifier 数据结构，但目标树不同：
 *   - my_dispatcher      目标树是 my_game_obj（世界，米）；
 *   - my_ui_dispatcher   目标树是 my_ui_node（像素 UI）。
 *
 * 派发器只决定“谁收到”，不解释业务。my_camera_view 是两者之间的桥：
 * UI 派发器命中 view 后，view 把像素坐标换算成世界坐标，再交给场景/世界派发器。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_EVENT_H
#define MICRO_YOUKAI_MY_EVENT_H

#include "my_game_obj.h"
#include "my_ui_node.h"

#define MY_EV_TEXT_MAX   64
#define MY_DISPATCH_QUEUE_MAX 64

enum my_event_type {
    MY_EV_NONE = 0,
    MY_EV_QUIT,
    MY_EV_RESIZE,
    MY_EV_FOCUS_IN,
    MY_EV_FOCUS_OUT,
    MY_EV_KEY_DOWN,
    MY_EV_KEY_UP,
    MY_EV_TEXT,
    MY_EV_MOUSE_MOVE,
    MY_EV_MOUSE_DOWN,
    MY_EV_MOUSE_UP,
    MY_EV_MOUSE_ENTER,
    MY_EV_MOUSE_LEAVE,
    MY_EV_WHEEL,
    MY_EV_WINDOW_ENTER,
    MY_EV_WINDOW_LEAVE,
    MY_EV_GAMEPAD_ADDED,
    MY_EV_GAMEPAD_REMOVED,
    MY_EV_GAMEPAD_BUTTON_DOWN,
    MY_EV_GAMEPAD_BUTTON_UP,
    MY_EV_GAMEPAD_AXIS,
    MY_EV_COUNT
};

#define MY_EV_MASK(type) (1u << (unsigned int)(type))

#define MY_EVF_HANDLED  (1u << 0)
#define MY_EVF_CLICKED  (1u << 1)
#define MY_EVF_HAS_PIXEL (1u << 2)  /* px/py 有效，可由相机显示区域重新映射 */

#define MY_EV_PHASE_CAPTURE 1
#define MY_EV_PHASE_TARGET  2
#define MY_EV_PHASE_BUBBLE  3

#define MY_EV_CONTINUE 0
#define MY_EV_CONSUMED 1

typedef struct my_event my_event;

struct my_event {
    int type;
    unsigned int flags;
    int phase;
    double time_ms;

    struct my_window* window;   /* 弱引用 */

    double px, py;              /* 像素坐标（窗口左上原点） */
    double wx, wy;              /* 世界坐标（米，左下原点） */

    int button;
    int pressed;
    int key;
    int scancode;
    int repeat;
    int mods;
    double wheel_x, wheel_y;

    int gamepad;
    int gamepad_button;
    int gamepad_axis;
    double gamepad_value;

    char text[MY_EV_TEXT_MAX];

    my_object* target;          /* 当前接收者，由派发器填 */
};

/* --------------------------------------------------------------------------
 * 实例监听器
 * -------------------------------------------------------------------------- */
typedef struct my_listener my_listener;

#define MY_LISTENER_CAPTURE (1u << 0)

struct my_listener {
    my_list_head node;
    unsigned int mask;
    unsigned int flags;
    int priority;
    int (*call)(my_object* self, my_event* ev, void* userdata);
    void* userdata;
};

my_listener* my_object_listen(my_object* self, unsigned int mask, int priority,
                              int (*call)(my_object*, my_event*, void*),
                              void* userdata);
my_listener* my_object_listen_capture(my_object* self, unsigned int mask,
                                      int priority,
                                      int (*call)(my_object*, my_event*, void*),
                                      void* userdata);
void my_object_unlisten(my_listener* listener);

/* --------------------------------------------------------------------------
 * 通知链
 * -------------------------------------------------------------------------- */
typedef struct my_notifier my_notifier;

struct my_notifier {
    my_list_head node;
    int priority;
    int (*call)(my_notifier* self, my_event* ev);
    void* data;
};

/* --------------------------------------------------------------------------
 * 世界派发器
 * -------------------------------------------------------------------------- */
typedef struct my_dispatcher my_dispatcher;

typedef struct my_pick_item {
    my_game_obj* obj;
    double z;
    int seq;
} my_pick_item;

struct my_dispatcher {
    struct my_window* window;
    my_game_obj* root;

    my_event queue[MY_DISPATCH_QUEUE_MAX];
    int queue_head;
    int queue_tail;
    int queue_count;
    unsigned int dropped;

    my_game_obj* focus;
    my_game_obj* hover;
    my_game_obj* pressed;

    my_list_head notifiers;
    my_list_head active_link;

    my_pick_item* picks;
    int pick_count;
    int pick_capacity;
    unsigned int pick_generation;
    unsigned int pick_root_version;
    unsigned int pick_rebuilds;
    int pick_ready;
    int pick_failed;
};

void my_dispatcher_init(my_dispatcher* self, struct my_window* window);
void my_dispatcher_free(my_dispatcher* self);
void my_dispatcher_set_root(my_dispatcher* self, my_game_obj* root);
void my_dispatcher_push(my_dispatcher* self, const my_event* ev);
int  my_dispatcher_flush(my_dispatcher* self);
int  my_dispatcher_dispatch_now(my_dispatcher* self, my_event* ev);
my_notifier* my_dispatcher_notifier_add(my_dispatcher* self, int priority,
                                        int (*call)(my_notifier*, my_event*),
                                        void* data);
void my_dispatcher_notifier_del(my_notifier* self);
my_game_obj* my_dispatcher_focus(const my_dispatcher* self);
my_game_obj* my_dispatcher_hover(const my_dispatcher* self);
my_game_obj* my_dispatcher_pressed(const my_dispatcher* self);
void my_dispatcher_set_focus(my_dispatcher* self, my_game_obj* obj);
void my_dispatcher_clear_hover(my_dispatcher* self);
void my_dispatcher_clear_pointer(my_dispatcher* self);
my_game_obj* my_dispatcher_pick(my_dispatcher* self, double wx, double wy);
unsigned int my_dispatcher_dropped(const my_dispatcher* self);
unsigned int my_dispatcher_pick_rebuilds(const my_dispatcher* self);

/* --------------------------------------------------------------------------
 * 像素 UI 派发器
 * -------------------------------------------------------------------------- */
typedef struct my_ui_dispatcher my_ui_dispatcher;

typedef struct my_ui_pick_item {
    my_ui_node* node;
    double z;
    int seq;
} my_ui_pick_item;

struct my_ui_dispatcher {
    struct my_window* window;
    my_ui_node* root;

    my_event queue[MY_DISPATCH_QUEUE_MAX];
    int queue_head;
    int queue_tail;
    int queue_count;
    unsigned int dropped;

    my_ui_node* focus;
    my_ui_node* hover;
    my_ui_node* pressed;

    my_list_head notifiers;
    my_list_head active_link;

    my_ui_pick_item* picks;
    int pick_count;
    int pick_capacity;
    unsigned int pick_generation;
    unsigned int pick_rebuilds;
    int pick_ready;
};

void my_ui_dispatcher_init(my_ui_dispatcher* self, struct my_window* window);
void my_ui_dispatcher_free(my_ui_dispatcher* self);
void my_ui_dispatcher_set_root(my_ui_dispatcher* self, my_ui_node* root);
void my_ui_dispatcher_push(my_ui_dispatcher* self, const my_event* ev);
int  my_ui_dispatcher_flush(my_ui_dispatcher* self);
int  my_ui_dispatcher_dispatch_now(my_ui_dispatcher* self, my_event* ev);
my_notifier* my_ui_dispatcher_notifier_add(my_ui_dispatcher* self, int priority,
                                           int (*call)(my_notifier*, my_event*),
                                           void* data);
void my_ui_dispatcher_notifier_del(my_notifier* self);
my_ui_node* my_ui_dispatcher_focus(const my_ui_dispatcher* self);
my_ui_node* my_ui_dispatcher_hover(const my_ui_dispatcher* self);
my_ui_node* my_ui_dispatcher_pressed(const my_ui_dispatcher* self);
void my_ui_dispatcher_set_focus(my_ui_dispatcher* self, my_ui_node* node);
void my_ui_dispatcher_clear_hover(my_ui_dispatcher* self);
void my_ui_dispatcher_clear_pointer(my_ui_dispatcher* self);
my_ui_node* my_ui_dispatcher_pick(my_ui_dispatcher* self, double px, double py);
unsigned int my_ui_dispatcher_dropped(const my_ui_dispatcher* self);
unsigned int my_ui_dispatcher_pick_rebuilds(const my_ui_dispatcher* self);

/* --------------------------------------------------------------------------
 * 生命周期/缓存失效
 * -------------------------------------------------------------------------- */

/* 对象销毁前调用：清空所有派发器中的 focus/hover/pressed，并释放实例监听器。
 * 派生类型的 release 必须调用它（my_object_free 本身不依赖事件系统）。 */
void my_event_object_cleanup(my_object* obj);

/* 兼容旧名：等价于 my_event_object_cleanup。 */
void my_event_target_gone(my_object* obj);

/* 世界/UI 拾取缓存失效。任何影响命中排序/可见性/树结构的变化都调用它。 */
void my_event_pick_invalidate(void);
void my_event_pick_invalidate_obj(my_object* obj);
void my_ui_event_pick_invalidate(void);

#endif /* MICRO_YOUKAI_MY_EVENT_H */
