/* ===========================================================================
 * src/my_scene.c —— 独立虚拟世界根 + 世界自己的事件派发器
 * =========================================================================== */
#include "core/my_scene.h"

#include "core/my_window.h"

#include <stdlib.h>

static void scene_release(my_object* self) {
    my_scene* scene = MY_CONTAINER_OF(self, my_scene, base.base);

    my_dispatcher_free(&scene->input);
    scene->window = NULL;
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
    self->magic = MY_SCENE_MAGIC;

    /* 场景根不画自己，只画子节点；但 visible 必须为 1，
     * 否则 draw_children / 拾取会连子树一起跳过。 */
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
