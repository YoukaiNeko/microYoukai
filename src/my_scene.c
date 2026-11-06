/* ===========================================================================
 * src/my_scene.c - 虚拟世界根、场景生命周期与世界事件派发
 *
 * 职责：
 *   - 管理场景世界树与内嵌派发器；
 *   - 维护 enter/leave/pause/resume 状态机；
 *   - 为场景栈提供 update 计数与状态查询。
 * =========================================================================== */
#include "core/my_scene.h"

#include "core/my_window.h"

#include <stdlib.h>

static void scene_release(my_object* self) {
    my_scene* scene = MY_CONTAINER_OF(self, my_scene, base.base);

    /* 安全路径：正常流程由 my_game 在出栈时调用 leave；直接 destroy 时
     * 在此完成剩余清理。 */
    my_scene_leave(scene);
    my_dispatcher_free(&scene->input);
    scene->window = NULL;
    scene->ops = NULL;
    scene->userdata = NULL;
    my_object_free(self);
}

static const my_object_ops g_scene_ops = {
    "my_scene",
    NULL,               /* init */
    NULL,               /* flush */
    NULL,               /* render */
    scene_release,
    NULL,               /* event */
};

int my_scene_valid(const my_scene* self) {
    return self != NULL && self->magic == MY_SCENE_MAGIC;
}

my_scene* my_scene_new(struct my_window* window, const char* name) {
    my_scene* self;

    if (!my_window_valid(window)) {
        SDL_SetError("my_scene_new: invalid window");
        return NULL;
    }
    self = (my_scene*)calloc(1, sizeof(*self));
    if (self == NULL) {
        SDL_SetError("my_scene_new: out of memory");
        return NULL;
    }
    if (my_game_obj_init(&self->base, &g_scene_ops, name, 0.0, 0.0) != MY_OK) {
        free(self);
        SDL_SetError("my_scene_new: out of memory");
        return NULL;
    }

    self->window = window;
    self->mode = MY_SCENE_MODE_NORMAL;
    self->magic = MY_SCENE_MAGIC;

    /* 场景根不绘制自身，仅绘制子节点。visible 必须保持为 1，否则
     * 子节点遍历与拾取会一并跳过。 */
    my_game_obj_set_visible(&self->base, 1);
    my_game_obj_set_pickable(&self->base, 0);
    my_game_obj_set_color(&self->base, 0.0, 0.0, 0.0, 0.0);
    my_game_obj_set_z(&self->base, 0.0);

    my_dispatcher_init(&self->input, window);
    my_dispatcher_set_root(&self->input, &self->base);
    return self;
}

void my_scene_destroy(my_scene* self) {
    if (my_scene_valid(self)) {
        my_scene_leave(self);
        my_object_destroy(&self->base.base);
    }
}

void my_scene_get(my_scene* self) {
    if (my_scene_valid(self)) {
        my_object_get(&self->base.base);
    }
}

void my_scene_put(my_scene* self) {
    if (my_scene_valid(self)) {
        my_object_put(&self->base.base);
    }
}

my_dispatcher* my_scene_dispatcher(my_scene* self) {
    return my_scene_valid(self) ? &self->input : NULL;
}

int my_scene_dispatch(my_scene* self, my_event* ev) {
    if (!my_scene_valid(self) || ev == NULL) {
        return 0;
    }
    ev->window = self->window;
    return my_dispatcher_dispatch_now(&self->input, ev);
}

/* --------------------------------------------------------------------------
 * 生命周期
 * -------------------------------------------------------------------------- */
void my_scene_set_ops(my_scene* self, const my_scene_ops* ops, void* userdata) {
    if (!my_scene_valid(self)) {
        return;
    }
    self->ops = ops;
    self->userdata = ops != NULL ? userdata : NULL;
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
    if (self->ops != NULL && self->ops->enter != NULL) {
        self->ops->enter(self);
    }
}

void my_scene_leave(my_scene* self) {
    if (!my_scene_valid(self) || !self->entered) {
        return;
    }
    self->entered = 0;
    self->paused = 0;
    if (self->ops != NULL && self->ops->leave != NULL) {
        self->ops->leave(self);
    }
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

unsigned long my_scene_update_count(const my_scene* self) {
    return my_scene_valid(self) ? self->update_count : 0;
}
