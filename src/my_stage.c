/* ===========================================================================
 * src/my_stage.c - 轻量场景栈实现
 * =========================================================================== */
#include "core/my_stage.h"

#include "core/my_window.h"
#include "game/my_ui.h"

#include <stdlib.h>

typedef enum stage_cmd_op {
    STAGE_CMD_PUSH = 1,
    STAGE_CMD_POP,
    STAGE_CMD_REPLACE
} stage_cmd_op;

typedef struct stage_cmd {
    stage_cmd_op op;
    my_scene* scene;
    my_scene_mode mode;
} stage_cmd;

struct my_stage {
    my_object base;
    my_window* window;

    my_scene** scenes;
    int scene_count;
    int scene_capacity;

    stage_cmd* commands;
    int command_count;
    int command_capacity;

    int applying;
    uint32_t magic;
};

static void stage_release(my_object* self);
static const my_object_type g_stage_type = {
    "my_stage", stage_release
};

int my_stage_valid(const my_stage* self) {
    return self != NULL && self->magic == MY_STAGE_MAGIC;
}

static void stage_clear_contents(my_stage* self) {
    int i;

    for (i = 0; i < self->command_count; i++) {
        if (self->commands[i].scene != NULL) {
            my_scene_destroy(self->commands[i].scene);
        }
    }
    free(self->commands);
    self->commands = NULL;
    self->command_count = 0;
    self->command_capacity = 0;

    for (i = self->scene_count - 1; i >= 0; i--) {
        my_scene_destroy(self->scenes[i]);
    }
    free(self->scenes);
    self->scenes = NULL;
    self->scene_count = 0;
    self->scene_capacity = 0;
    self->window = NULL;
}

static void stage_release(my_object* self) {
    my_stage* stage = MY_CONTAINER_OF(self, my_stage, base);

    stage_clear_contents(stage);
    my_event_object_cleanup(self);
    my_object_free(self);
}

my_stage* my_stage_new(my_window* window) {
    my_stage* self;

    if (!my_window_valid(window)) {
        return NULL;
    }
    self = (my_stage*)calloc(1, sizeof(*self));
    if (self == NULL) {
        return NULL;
    }
    if (my_object_init(&self->base, &g_stage_type, "stage") != MY_OK) {
        free(self);
        return NULL;
    }
    self->window = window;
    self->magic = MY_STAGE_MAGIC;
    return self;
}

void my_stage_free(my_stage* self) {
    if (my_stage_valid(self)) {
        my_object_destroy(&self->base);
    }
}

/* --------------------------------------------------------------------------
 * 栈容量/命令
 * -------------------------------------------------------------------------- */
static int stage_reserve_scenes(my_stage* self, int extra) {
    my_scene** grown;
    int needed;
    int capacity;

    needed = self->scene_count + extra;
    if (needed <= self->scene_capacity) {
        return MY_OK;
    }
    capacity = self->scene_capacity > 0 ? self->scene_capacity * 2 : 4;
    if (capacity < needed) {
        capacity = needed;
    }
    grown = (my_scene**)realloc(self->scenes,
                                (size_t)capacity * sizeof(*grown));
    if (grown == NULL) {
        return MY_ENOMEM;
    }
    self->scenes = grown;
    self->scene_capacity = capacity;
    return MY_OK;
}

static int stage_queue(my_stage* self, stage_cmd_op op, my_scene* scene,
                       my_scene_mode mode) {
    stage_cmd* grown;
    int capacity;

    if (self->command_count == self->command_capacity) {
        capacity = self->command_capacity > 0 ? self->command_capacity * 2 : 4;
        grown = (stage_cmd*)realloc(self->commands,
                                    (size_t)capacity * sizeof(*grown));
        if (grown == NULL) {
            return MY_ENOMEM;
        }
        self->commands = grown;
        self->command_capacity = capacity;
    }
    self->commands[self->command_count].op = op;
    self->commands[self->command_count].scene = scene;
    self->commands[self->command_count].mode = mode;
    self->command_count++;
    return MY_OK;
}

static int stage_contains(const my_stage* self, const my_scene* scene) {
    int i;

    for (i = 0; i < self->scene_count; i++) {
        if (self->scenes[i] == scene) {
            return 1;
        }
    }
    for (i = 0; i < self->command_count; i++) {
        if (self->commands[i].scene == scene &&
            self->commands[i].op != STAGE_CMD_POP) {
            return 1;
        }
    }
    return 0;
}

static int stage_effective_count(const my_stage* self) {
    int count = self->scene_count;
    int i;

    for (i = 0; i < self->command_count; i++) {
        switch (self->commands[i].op) {
        case STAGE_CMD_PUSH:
            count++;
            break;
        case STAGE_CMD_POP:
            count--;
            break;
        case STAGE_CMD_REPLACE:
            count = 1;
            break;
        default:
            break;
        }
    }
    return count > 0 ? count : 0;
}

/* --------------------------------------------------------------------------
 * 栈状态
 * -------------------------------------------------------------------------- */
static my_scene* stage_top_internal(const my_stage* self) {
    return self->scene_count > 0 ? self->scenes[self->scene_count - 1] : NULL;
}

static int stage_top_modal(const my_stage* self) {
    int i;

    for (i = self->scene_count - 1; i >= 0; i--) {
        if (self->scenes[i]->mode == MY_SCENE_MODE_MODAL) {
            return i;
        }
    }
    return -1;
}

static void stage_refresh(my_stage* self) {
    int modal = stage_top_modal(self);
    int i;

    for (i = 0; i < self->scene_count; i++) {
        my_scene* scene = self->scenes[i];

        if (i < modal) {
            my_scene_pause(scene);
        } else {
            my_scene_resume(scene);
        }
        if (scene->ui != NULL) {
            my_ui_node_set_z(&scene->ui->base, 1000.0 + (double)i * 100.0);
        }
    }
}

static int stage_push_internal(my_stage* self, my_scene* scene,
                               my_scene_mode mode) {
    if (stage_reserve_scenes(self, 1) != MY_OK) {
        return MY_ENOMEM;
    }
    my_scene_set_mode(scene, mode);
    self->scenes[self->scene_count++] = scene;
    my_scene_enter(scene);
    stage_refresh(self);
    return MY_OK;
}

static void stage_pop_internal(my_stage* self) {
    my_scene* top = stage_top_internal(self);

    if (top == NULL) {
        return;
    }
    self->scene_count--;
    my_scene_destroy(top);
    stage_refresh(self);
}

static void stage_clear_internal(my_stage* self) {
    while (self->scene_count > 0) {
        my_scene* top = self->scenes[self->scene_count - 1];

        self->scene_count--;
        my_scene_destroy(top);
    }
}

/* --------------------------------------------------------------------------
 * 公共栈操作
 * -------------------------------------------------------------------------- */
int my_stage_push(my_stage* self, my_scene* scene, my_scene_mode mode) {
    if (!my_stage_valid(self) || !my_scene_valid(scene)) {
        return MY_EINVAL;
    }
    if (mode != MY_SCENE_MODE_ADDITIVE && mode != MY_SCENE_MODE_MODAL) {
        return MY_EINVAL;
    }
    if (stage_contains(self, scene)) {
        return MY_EBUSY;
    }
    return stage_queue(self, STAGE_CMD_PUSH, scene, mode);
}

int my_stage_pop(my_stage* self) {
    if (!my_stage_valid(self)) {
        return MY_EINVAL;
    }
    if (stage_effective_count(self) <= 1) {
        return MY_EBUSY;
    }
    return stage_queue(self, STAGE_CMD_POP, NULL, MY_SCENE_MODE_NORMAL);
}

int my_stage_replace(my_stage* self, my_scene* scene) {
    if (!my_stage_valid(self) || !my_scene_valid(scene)) {
        return MY_EINVAL;
    }
    if (stage_contains(self, scene)) {
        return MY_EBUSY;
    }
    return stage_queue(self, STAGE_CMD_REPLACE, scene, MY_SCENE_MODE_NORMAL);
}

int my_stage_apply(my_stage* self) {
    stage_cmd* commands;
    int count;
    int i;
    int ret = MY_OK;

    if (!my_stage_valid(self)) {
        return MY_EINVAL;
    }
    if (self->applying || self->command_count == 0) {
        return self->applying ? MY_EBUSY : MY_OK;
    }
    self->applying = 1;
    commands = self->commands;
    count = self->command_count;
    self->commands = NULL;
    self->command_count = 0;
    self->command_capacity = 0;

    for (i = 0; i < count; i++) {
        stage_cmd* cmd = &commands[i];

        if (ret != MY_OK) {
            if (cmd->scene != NULL) {
                my_scene_destroy(cmd->scene);
            }
            continue;
        }
        switch (cmd->op) {
        case STAGE_CMD_PUSH:
            ret = stage_push_internal(self, cmd->scene, cmd->mode);
            if (ret != MY_OK) {
                my_scene_destroy(cmd->scene);
            }
            break;

        case STAGE_CMD_POP:
            stage_pop_internal(self);
            break;

        case STAGE_CMD_REPLACE:
            if (stage_reserve_scenes(self, 1) != MY_OK) {
                my_scene_destroy(cmd->scene);
                ret = MY_ENOMEM;
                break;
            }
            stage_clear_internal(self);
            my_scene_set_mode(cmd->scene, MY_SCENE_MODE_NORMAL);
            ret = stage_push_internal(self, cmd->scene, MY_SCENE_MODE_NORMAL);
            if (ret != MY_OK) {
                my_scene_destroy(cmd->scene);
            }
            break;

        default:
            if (cmd->scene != NULL) {
                my_scene_destroy(cmd->scene);
            }
            ret = MY_EINVAL;
            break;
        }
    }
    free(commands);
    self->applying = 0;
    return ret;
}

/* --------------------------------------------------------------------------
 * 查询/事件/更新
 * -------------------------------------------------------------------------- */
int my_stage_scene_count(const my_stage* self) {
    return my_stage_valid(self) ? self->scene_count : 0;
}

my_scene* my_stage_scene_at(const my_stage* self, int index) {
    if (!my_stage_valid(self) || index < 0 || index >= self->scene_count) {
        return NULL;
    }
    return self->scenes[index];
}

my_scene* my_stage_top(const my_stage* self) {
    return my_stage_valid(self) ? stage_top_internal(self) : NULL;
}

my_scene* my_stage_bottom(const my_stage* self) {
    return my_stage_valid(self) && self->scene_count > 0
               ? self->scenes[0]
               : NULL;
}
