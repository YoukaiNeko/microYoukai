/* ===========================================================================
 * src/my_scene.c - 场景上下文：world/ui/camera/view 与生命周期
 * =========================================================================== */
#include "core/my_scene.h"

#include "core/my_window.h"
#include "game/my_camera_view.h"
#include "game/my_ui.h"

#include <stdlib.h>

static void scene_release(my_object* self) {
    my_scene* scene = MY_CONTAINER_OF(self, my_scene, base);

    my_scene_leave(scene);
    my_dispatcher_free(&scene->input);

    if (scene->ui != NULL) {
        scene->view = NULL;
        my_ui_destroy(scene->ui);
        scene->ui = NULL;
    }
    if (scene->world != NULL) {
        my_object_destroy(&scene->world->base.base);
        scene->world = NULL;
    }
    if (scene->camera != NULL) {
        my_camera_put(scene->camera);
        scene->camera = NULL;
    }
    scene->window = NULL;
    scene->ops = NULL;
    scene->userdata = NULL;
    my_event_object_cleanup(self);
    my_object_free(self);
}

static const my_object_type g_scene_type = {
    "my_scene", scene_release
};

int my_scene_valid(const my_scene* self) {
    return self != NULL && self->magic == MY_SCENE_MAGIC;
}

static my_scene* scene_alloc(struct my_window* window, const char* name) {    my_scene* self;

    if (!my_window_valid(window)) {
        return NULL;
    }
    self = (my_scene*)calloc(1, sizeof(*self));
    if (self == NULL) {
        return NULL;
    }
    if (my_object_init(&self->base, &g_scene_type, name) != MY_OK) {
        free(self);
        return NULL;
    }
    self->window = window;
    self->mode = MY_SCENE_MODE_NORMAL;
    self->magic = MY_SCENE_MAGIC;
    my_dispatcher_init(&self->input, window);
    return self;
}

static int scene_view_event(my_camera_view* view, my_event* ev, void* userdata) {
    my_scene* self = (my_scene*)userdata;

    (void)view;
    if (!my_scene_valid(self) || ev == NULL) {
        return MY_EV_CONTINUE;
    }
    return my_scene_dispatch(self, ev) ? MY_EV_CONSUMED : MY_EV_CONTINUE;
}

my_scene* my_scene_new(struct my_window* window, const char* name) {
    my_scene* self = scene_alloc(window, name);

    if (self == NULL) {
        return NULL;
    }
    self->world = my_world_new("world");
    self->ui = my_ui_new(window);
    self->camera = my_camera_new("camera");
    if (self->world == NULL || self->ui == NULL || self->camera == NULL) {
        my_scene_destroy(self);
        return NULL;
    }

    my_camera_set_position(self->camera,
                           window->view_width * 0.5,
                           my_window_view_height(window) * 0.5);
    my_camera_set_view_height(self->camera, my_window_view_height(window));

    self->view = my_camera_view_new_fullscreen(self->ui, self->camera,
                                                self->world);
    if (self->view == NULL) {
        my_scene_destroy(self);
        return NULL;
    }
    my_camera_view_set_world_input(self->view, &self->input);
    my_camera_view_set_event_fn(self->view, scene_view_event, self);
    my_dispatcher_set_root(&self->input, &self->world->base);
    return self;
}

my_scene* my_scene_new_ui(struct my_window* window, const char* name) {
    my_scene* self = scene_alloc(window, name);

    if (self == NULL) {
        return NULL;
    }
    self->ui = my_ui_new(window);
    if (self->ui == NULL) {
        my_scene_destroy(self);
        return NULL;
    }
    return self;
}

void my_scene_destroy(my_scene* self) {
    if (my_scene_valid(self)) {
        my_object_destroy(&self->base);
    }
}

void my_scene_get(my_scene* self) {
    if (my_scene_valid(self)) {
        my_object_get(&self->base);
    }
}

void my_scene_put(my_scene* self) {
    if (my_scene_valid(self)) {
        my_object_put(&self->base);
    }
}

my_world* my_scene_world(my_scene* self) {
    return my_scene_valid(self) ? self->world : NULL;
}

my_ui* my_scene_ui(my_scene* self) {
    return my_scene_valid(self) ? self->ui : NULL;
}

my_camera* my_scene_camera(my_scene* self) {
    return my_scene_valid(self) ? self->camera : NULL;
}

my_camera_view* my_scene_view(my_scene* self) {
    return my_scene_valid(self) ? self->view : NULL;
}

my_dispatcher* my_scene_dispatcher(my_scene* self) {
    return my_scene_valid(self) ? &self->input : NULL;
}

int my_scene_dispatch(my_scene* self, my_event* ev) {
    my_list_head* node;
    int handled;

    if (!my_scene_valid(self) || ev == NULL) {
        return 0;
    }
    ev->window = self->window;
    handled = my_dispatcher_dispatch_now(&self->input, ev);
    if (handled) {
        return 1;
    }

    /* 场景自身的监听器（例如滚轮缩放）不属于 world 树，单独在目标阶段调用。 */
    ev->target = &self->base;
    ev->phase = MY_EV_PHASE_TARGET;
    node = self->base.listeners.next;
    while (node != &self->base.listeners) {
        my_listener* listener = MY_CONTAINER_OF(node, my_listener, node);

        node = node->next;
        if ((listener->flags & MY_LISTENER_CAPTURE) != 0u) {
            continue;
        }
        if (ev->type <= MY_EV_NONE || ev->type >= MY_EV_COUNT ||
            (listener->mask & MY_EV_MASK(ev->type)) == 0) {
            continue;
        }
        if (listener->call != NULL &&
            listener->call(&self->base, ev, listener->userdata) ==
                MY_EV_CONSUMED) {
            ev->flags |= MY_EVF_HANDLED;
            return 1;
        }
    }
    return 0;
}

void my_scene_set_ops(my_scene* self, const my_scene_ops* ops, void* userdata) {
    if (my_scene_valid(self)) {
        self->ops = ops;
        self->userdata = ops != NULL ? userdata : NULL;
    }
}

const my_scene_ops* my_scene_get_ops(const my_scene* self) {
    return my_scene_valid(self) ? self->ops : NULL;
}

void* my_scene_userdata(const my_scene* self) {
    return my_scene_valid(self) ? self->userdata : NULL;
}

void my_scene_enter(my_scene* self) {
    if (!my_scene_valid(self) || self->entered) {
        return;
    }
    self->entered = 1;
    self->paused = 0;
    if (self->ui != NULL && self->window != NULL &&
        self->window->ui_root != NULL) {
        (void)my_ui_attach(self->window->ui_root, self->ui);
    }
    if (self->ops != NULL && self->ops->enter != NULL) {
        self->ops->enter(self);
    }
}

void my_scene_leave(my_scene* self) {
    if (!my_scene_valid(self) || !self->entered) {
        return;
    }
    if (self->ops != NULL && self->ops->leave != NULL) {
        self->ops->leave(self);
    }
    if (self->ui != NULL) {
        (void)my_ui_detach(self->ui);
    }
    self->entered = 0;
    self->paused = 0;
}

void my_scene_pause(my_scene* self) {
    if (!my_scene_valid(self) || !self->entered || self->paused) {
        return;
    }
    self->paused = 1;
    if (self->ops != NULL && self->ops->pause != NULL) {
        self->ops->pause(self);
    }
}

void my_scene_resume(my_scene* self) {
    if (!my_scene_valid(self) || !self->entered || !self->paused) {
        return;
    }
    self->paused = 0;
    if (self->ops != NULL && self->ops->resume != NULL) {
        self->ops->resume(self);
    }
}

void my_scene_update(my_scene* self, double dt) {
    if (!my_scene_valid(self) || !self->entered || self->paused) {
        return;
    }
    self->update_count++;
    if (self->ops != NULL && self->ops->update != NULL) {
        self->ops->update(self, dt);
    }
}

int my_scene_entered(const my_scene* self) {
    return my_scene_valid(self) ? self->entered : 0;
}

int my_scene_paused(const my_scene* self) {
    return my_scene_valid(self) ? self->paused : 0;
}

int my_scene_active(const my_scene* self) {
    return my_scene_valid(self) && self->entered && !self->paused;
}

my_scene_mode my_scene_get_mode(const my_scene* self) {
    return my_scene_valid(self) ? self->mode : MY_SCENE_MODE_NORMAL;
}

void my_scene_set_mode(my_scene* self, my_scene_mode mode) {
    if (my_scene_valid(self)) {
        self->mode = mode;
    }
}

unsigned long my_scene_update_count(const my_scene* self) {
    return my_scene_valid(self) ? self->update_count : 0;
}
