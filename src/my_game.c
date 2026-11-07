/* ===========================================================================
 * src/my_game.c - 应用运行时：默认对象组装、场景栈与主循环
 *
 * 职责范围：
 *   - 默认对象的创建与销毁顺序；
 *   - 场景栈及延迟切换；
 *   - 事件泵、输入边沿、dt、场景 update、相机跟随与 UI 布局；
 *   - 相机 pass、场景栈绘制、UI pass 与 present。
 * =========================================================================== */
#include "game/my_game.h"

#include <SDL2/SDL.h>

#include <stdint.h>
#include <stdlib.h>

typedef enum game_scene_cmd_op {
    GAME_SCENE_PUSH = 1,
    GAME_SCENE_POP,
    GAME_SCENE_REPLACE
} game_scene_cmd_op;

typedef struct game_scene_cmd {
    game_scene_cmd_op op;
    my_scene* scene;        /* PUSH/REPLACE 持有一次强引用；POP 为 NULL */
    my_scene_mode mode;
} game_scene_cmd;

struct my_game {
    my_window* window;
    my_renderer* renderer;
    my_audio* audio;
    my_camera* camera;
    my_input* input;
    my_notifier* input_node;
    my_camera_view* view;

    my_scene** scenes;              /* 已经生效的场景栈，0 = 根 */
    int scene_count;
    int scene_capacity;

    game_scene_cmd* commands;       /* 帧尾统一应用的切换队列 */
    int command_count;
    int command_capacity;

    my_ui** uis;
    int ui_count;
    int ui_capacity;

    my_game_update_fn update;
    void* update_userdata;
    my_game_draw_fn world_draw;
    void* world_userdata;
    my_game_draw_fn before_present;
    void* before_present_userdata;

    uint64_t last_counter;
    double dt;
    double elapsed;
    unsigned long frame_count;
    int frame_delay_ms;
    int stop;
    int freeing;                    /* 非零表示 my_game_free() 正在执行 */
    int applying;                   /* 非零表示场景切换正在应用 */
    uint32_t magic;
};

/* --------------------------------------------------------------------------
 * 内部辅助
 * -------------------------------------------------------------------------- */
static int game_add_ui(my_game* self, my_ui* ui) {
    my_ui** grown;
    int capacity;

    if (self->ui_count == self->ui_capacity) {
        capacity = self->ui_capacity > 0 ? self->ui_capacity * 2 : 4;
        grown = (my_ui**)realloc(self->uis, (size_t)capacity * sizeof(*grown));
        if (grown == NULL) {
            return MY_ENOMEM;
        }
        self->uis = grown;
        self->ui_capacity = capacity;
    }
    self->uis[self->ui_count++] = ui;
    return MY_OK;
}

static int game_reserve_scene_slots(my_game* self, int extra) {
    my_scene** grown;
    int needed;
    int capacity;

    if (extra <= 0) {
        return MY_OK;
    }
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

static int game_add_scene_slot(my_game* self, my_scene* scene,
                               my_scene_mode mode) {
    if (game_reserve_scene_slots(self, 1) != MY_OK) {
        return MY_ENOMEM;
    }
    scene->mode = mode;
    self->scenes[self->scene_count++] = scene;
    return MY_OK;
}

static int game_scene_is_active_or_pending(const my_game* self,
                                           const my_scene* scene) {
    int i;

    for (i = 0; i < self->scene_count; i++) {
        if (self->scenes[i] == scene) {
            return 1;
        }
    }
    for (i = 0; i < self->command_count; i++) {
        if (self->commands[i].scene == scene &&
            self->commands[i].op != GAME_SCENE_POP) {
            return 1;
        }
    }
    return 0;
}

/* 应用排队命令后的预期栈大小，用于 pop 的前置校验。 */
static int game_effective_scene_count(const my_game* self) {
    int count = self->scene_count;
    int i;

    for (i = 0; i < self->command_count; i++) {
        switch (self->commands[i].op) {
        case GAME_SCENE_PUSH:
            count++;
            break;
        case GAME_SCENE_POP:
            count--;
            break;
        case GAME_SCENE_REPLACE:
            count = 1;
            break;
        default:
            break;
        }
    }
    if (count < 0) {
        count = 0;
    }
    return count;
}

static int game_queue_command(my_game* self, game_scene_cmd_op op,
                              my_scene* scene, my_scene_mode mode) {
    game_scene_cmd* grown;
    int capacity;

    if (self->command_count == self->command_capacity) {
        capacity = self->command_capacity > 0 ? self->command_capacity * 2 : 4;
        grown = (game_scene_cmd*)realloc(
            self->commands, (size_t)capacity * sizeof(*grown));
        if (grown == NULL) {
            return MY_ENOMEM;
        }
        self->commands = grown;
        self->command_capacity = capacity;
    }

    if (scene != NULL) {
        my_scene_get(scene);            /* 队列持有引用，直至命令被应用 */
    }
    self->commands[self->command_count].op = op;
    self->commands[self->command_count].scene = scene;
    self->commands[self->command_count].mode = mode;
    self->command_count++;
    return MY_OK;
}

/* --------------------------------------------------------------------------
 * 场景栈内部操作
 * -------------------------------------------------------------------------- */
static my_scene* game_top_scene_internal(const my_game* self) {
    return self->scene_count > 0 ? self->scenes[self->scene_count - 1] : NULL;
}

static int game_top_modal_index(const my_game* self) {
    int i;

    for (i = self->scene_count - 1; i >= 0; i--) {
        if (self->scenes[i]->mode == MY_SCENE_MODE_MODAL) {
            return i;
        }
    }
    return -1;
}

static void game_clear_scene_input(my_game* self) {
    int i;

    for (i = 0; i < self->scene_count; i++) {
        my_dispatcher* dispatcher = my_scene_dispatcher(self->scenes[i]);

        if (dispatcher != NULL) {
            my_dispatcher_clear_pointer(dispatcher);
            my_dispatcher_set_focus(dispatcher, NULL);
        }
    }
}

/* 重新计算暂停区、将相机显示区域绑定到栈顶，并清理旧场景的指针状态。
 *
 * 暂停规则：最上层 modal 及其上方场景构成活动区，其下方场景全部暂停。
 * 存在多个 modal 时，低层 modal 同样属于下层，会被更高 modal 暂停。 */
static void game_refresh_scene_states(my_game* self) {
    int modal = game_top_modal_index(self);
    int i;
    my_scene* top = game_top_scene_internal(self);
    my_dispatcher* window_dispatcher;

    for (i = self->scene_count - 1; i >= 0; i--) {
        if (i < modal) {
            my_scene_pause(self->scenes[i]);
        }
    }
    for (i = 0; i <= self->scene_count - 1; i++) {
        if (i >= modal) {
            my_scene_resume(self->scenes[i]);
        }
    }

    if (self->view != NULL) {
        my_camera_view_set_scene(self->view,
                                 my_scene_valid(top) ? top : NULL);
    }

    game_clear_scene_input(self);
    if (my_window_valid(self->window)) {
        window_dispatcher = my_window_dispatcher(self->window);
        my_dispatcher_clear_pointer(window_dispatcher);
        if (self->view != NULL) {
            /* 场景切换后由场景栈重新接收键盘事件；UI 控件在下次点击时
             * 重新获得焦点。 */
            my_dispatcher_set_focus(window_dispatcher,
                                    (my_game_obj*)self->view);
        }
    }
}

static int game_stack_push_owned(my_game* self, my_scene* scene,
                                 my_scene_mode mode) {
    if (game_add_scene_slot(self, scene, mode) != MY_OK) {
        return MY_ENOMEM;
    }
    my_scene_enter(scene);
    game_refresh_scene_states(self);
    return MY_OK;
}

static void game_stack_pop_internal(my_game* self) {
    my_scene* top = game_top_scene_internal(self);

    if (top == NULL) {
        return;
    }
    self->scene_count--;
    /* 场景栈同时拥有世界树。出栈时必须调用 destroy，以递归销毁子对象；
     * 仅调用 put 会使子对象继续挂接在已移除的场景根上。 */
    my_scene_destroy(top);
    game_refresh_scene_states(self);
}

static void game_stack_clear_internal(my_game* self) {
    while (self->scene_count > 0) {
        my_scene* top = self->scenes[self->scene_count - 1];

        self->scene_count--;
        my_scene_destroy(top);
    }
}

/* 初始根场景在 my_game_new 中已入栈但尚未 enter；首次 step 或 draw 前
 * 完成 enter，使业务可以在取得 my_game 后设置 my_scene_ops。 */
static void game_ensure_scenes_entered(my_game* self) {
    int i;
    int changed = 0;

    for (i = 0; i < self->scene_count; i++) {
        if (!my_scene_entered(self->scenes[i])) {
            my_scene_enter(self->scenes[i]);
            changed = 1;
        }
    }
    if (changed) {
        /* 例如首帧前压入 modal：根场景此时才 enter，需要重新计算暂停区。 */
        game_refresh_scene_states(self);
    }
}

/* --------------------------------------------------------------------------
 * 事件出口：相机显示区域将世界事件转发至 my_game
 * -------------------------------------------------------------------------- */
static int game_view_event(my_camera_view* view, my_event* ev, void* userdata) {
    my_game* self = (my_game*)userdata;

    (void)view;
    if (!my_game_valid(self) || ev == NULL) {
        return MY_EV_CONTINUE;
    }

    if (ev->type == MY_EV_MOUSE_LEAVE || ev->type == MY_EV_WINDOW_LEAVE) {
        game_clear_scene_input(self);
        if (ev->type == MY_EV_WINDOW_LEAVE && my_window_valid(self->window)) {
            my_dispatcher_clear_pointer(my_window_dispatcher(self->window));
        }
        return MY_EV_CONSUMED;
    }
    if (ev->type == MY_EV_FOCUS_OUT) {
        game_clear_scene_input(self);
        if (my_window_valid(self->window)) {
            my_dispatcher_clear_pointer(my_window_dispatcher(self->window));
        }
        return MY_EV_CONTINUE;
    }
    return my_game_dispatch_event(self, ev) ? MY_EV_CONSUMED : MY_EV_CONTINUE;
}

/* --------------------------------------------------------------------------
 * 有效性
 * -------------------------------------------------------------------------- */
int my_game_valid(const my_game* self) {
    return self != NULL && self->magic == MY_GAME_MAGIC;
}

/* --------------------------------------------------------------------------
 * 生命周期
 * -------------------------------------------------------------------------- */
my_game* my_game_new(const char* title, int pixel_width, int pixel_height) {
    my_game* self;
    my_scene* root;

    if (title == NULL) {
        title = "microYoukai";
    }
    if (pixel_width <= 0) {
        pixel_width = 800;
    }
    if (pixel_height <= 0) {
        pixel_height = 600;
    }

    self = (my_game*)calloc(1, sizeof(*self));
    if (self == NULL) {
        return NULL;
    }
    self->magic = MY_GAME_MAGIC;

    self->window = my_window_new(title, pixel_width, pixel_height);
    if (self->window == NULL) {
        my_game_free(self);
        return NULL;
    }
    /* 启用 vsync 时不叠加固定 sleep，避免等待时间叠加导致帧率减半。 */
    self->frame_delay_ms = my_window_vsync(self->window)
                               ? 0
                               : MY_GAME_DEFAULT_FRAME_DELAY;
    self->renderer = my_renderer_new(self->window);
    if (self->renderer == NULL) {
        my_game_free(self);
        return NULL;
    }

    /* 音频设备失败时 my_audio_new 返回静音对象，不阻止游戏启动。 */
    self->audio = my_audio_new(NULL);
    if (self->audio == NULL) {
        my_game_free(self);
        return NULL;
    }

    root = my_scene_new(self->window, "game.scene");
    if (root == NULL) {
        my_game_free(self);
        return NULL;
    }
    if (game_add_scene_slot(self, root, MY_SCENE_MODE_NORMAL) != MY_OK) {
        my_scene_destroy(root);
        my_game_free(self);
        return NULL;
    }

    self->camera = my_camera_new("game.camera");
    if (self->camera == NULL) {
        my_game_free(self);
        return NULL;
    }

    /* 世界原点位于视口左下角，因此初始相机中心为默认视口中心。 */
    my_camera_set_position(self->camera,
                           self->window->base.width * 0.5,
                           self->window->base.height * 0.5);
    my_camera_set_view_height(self->camera,
                              my_window_view_height(self->window));

    self->input = my_input_new();
    if (self->input == NULL) {
        my_game_free(self);
        return NULL;
    }
    self->input_node = my_input_attach(self->input,
                                       my_window_dispatcher(self->window));
    if (self->input_node == NULL) {
        SDL_SetError("my_game_new: cannot attach input to window");
        my_game_free(self);
        return NULL;
    }

    if (my_game_create_ui(self) == NULL) {
        my_game_free(self);
        return NULL;
    }
    self->view = my_camera_view_new_fullscreen(my_game_ui(self), self->camera,
                                               self->scenes[0]);
    if (self->view == NULL) {
        my_game_free(self);
        return NULL;
    }
    my_camera_view_set_event_fn(self->view, game_view_event, self);
    my_dispatcher_set_focus(my_window_dispatcher(self->window),
                            (my_game_obj*)self->view);

    self->last_counter = SDL_GetPerformanceCounter();
    self->magic = MY_GAME_MAGIC;
    return self;
}

void my_game_free(my_game* self) {
    int i;

    if (!my_game_valid(self)) {
        return;
    }
    if (self->freeing) {
        return;
    }
    self->freeing = 1;

    if (self->input_node != NULL) {
        my_input_detach(self->input_node);
        self->input_node = NULL;
    }
    my_camera_clear_follow(self->camera);

    /* 未应用的切换队列同时持有 scene 引用。 */
    for (i = 0; i < self->command_count; i++) {
        if (self->commands[i].scene != NULL) {
            my_scene_destroy(self->commands[i].scene);
        }
    }
    free(self->commands);
    self->commands = NULL;
    self->command_count = 0;
    self->command_capacity = 0;

    /* 先销毁场景栈：leave 回调可能仍需访问该场景的 UI。camera_view 对栈顶
     * 场景持有强引用，因此栈顶对象会保留到 UI 销毁之后。 */
    for (i = self->scene_count - 1; i >= 0; i--) {
        my_scene_destroy(self->scenes[i]);
    }
    free(self->scenes);
    self->scenes = NULL;
    self->scene_count = 0;
    self->scene_capacity = 0;

    /* 随后销毁 UI：camera_view 在此释放 camera 与 scene 的强引用。 */
    for (i = self->ui_count - 1; i >= 0; i--) {
        my_ui_destroy(self->uis[i]);
    }
    free(self->uis);
    self->uis = NULL;
    self->ui_count = 0;
    self->ui_capacity = 0;
    self->view = NULL;

    /* 场景与 UI 已销毁；此时音频仍可被 leave 回调访问，随后统一关闭设备。 */
    my_audio_free(self->audio);
    self->audio = NULL;

    my_camera_destroy(self->camera);
    my_input_free(self->input);
    my_renderer_free(self->renderer);
    my_window_destroy(self->window);

    self->camera = NULL;
    self->input = NULL;
    self->renderer = NULL;
    self->window = NULL;
    self->magic = 0;
    free(self);
}

/* --------------------------------------------------------------------------
 * 默认对象
 * -------------------------------------------------------------------------- */
my_window* my_game_window(my_game* self) {
    return my_game_valid(self) ? self->window : NULL;
}

my_renderer* my_game_renderer(my_game* self) {
    return my_game_valid(self) ? self->renderer : NULL;
}

my_audio* my_game_audio(my_game* self) {
    return my_game_valid(self) ? self->audio : NULL;
}

my_scene* my_game_scene(my_game* self) {
    return my_game_valid(self) && self->scene_count > 0 ? self->scenes[0] : NULL;
}

my_scene* my_game_top_scene(my_game* self) {
    return my_game_valid(self) ? game_top_scene_internal(self) : NULL;
}

int my_game_scene_count(const my_game* self) {
    return my_game_valid(self) ? self->scene_count : 0;
}

my_scene* my_game_scene_at(const my_game* self, int index) {
    if (!my_game_valid(self) || index < 0 || index >= self->scene_count) {
        return NULL;
    }
    return self->scenes[index];
}

my_camera* my_game_camera(my_game* self) {
    return my_game_valid(self) ? self->camera : NULL;
}

my_input* my_game_input(my_game* self) {
    return my_game_valid(self) ? self->input : NULL;
}

my_ui* my_game_ui(my_game* self) {
    return my_game_valid(self) && self->ui_count > 0 ? self->uis[0] : NULL;
}

my_camera_view* my_game_view(my_game* self) {
    return my_game_valid(self) ? self->view : NULL;
}

my_ui* my_game_create_ui(my_game* self) {
    my_ui* ui;

    if (!my_game_valid(self) || self->freeing) {
        return NULL;
    }
    ui = my_ui_new(self->window);
    if (ui == NULL) {
        return NULL;
    }
    if (game_add_ui(self, ui) != MY_OK) {
        my_ui_destroy(ui);
        SDL_SetError("my_game_create_ui: out of memory");
        return NULL;
    }
    return ui;
}

/* --------------------------------------------------------------------------
 * 场景栈
 * -------------------------------------------------------------------------- */
int my_game_push_scene(my_game* self, my_scene* scene, my_scene_mode mode) {
    if (!my_game_valid(self) || !my_scene_valid(scene)) {
        return MY_EINVAL;
    }
    if (self->freeing) {
        return MY_EBUSY;
    }
    if (mode != MY_SCENE_MODE_ADDITIVE && mode != MY_SCENE_MODE_MODAL) {
        return MY_EINVAL;
    }
    if (game_scene_is_active_or_pending(self, scene)) {
        return MY_EBUSY;
    }
    return game_queue_command(self, GAME_SCENE_PUSH, scene, mode);
}

int my_game_pop_scene(my_game* self) {
    if (!my_game_valid(self)) {
        return MY_EINVAL;
    }
    if (self->freeing) {
        return MY_EBUSY;
    }
    if (game_effective_scene_count(self) <= 1) {
        return MY_EBUSY;
    }
    return game_queue_command(self, GAME_SCENE_POP, NULL, MY_SCENE_MODE_NORMAL);
}

int my_game_replace_scene(my_game* self, my_scene* scene) {
    if (!my_game_valid(self) || !my_scene_valid(scene)) {
        return MY_EINVAL;
    }
    if (self->freeing) {
        return MY_EBUSY;
    }
    if (game_scene_is_active_or_pending(self, scene)) {
        return MY_EBUSY;
    }
    return game_queue_command(self, GAME_SCENE_REPLACE, scene,
                              MY_SCENE_MODE_NORMAL);
}

int my_game_dispatch_event(my_game* self, my_event* ev) {
    int modal;
    int i;

    if (!my_game_valid(self) || self->freeing || ev == NULL) {
        return 0;
    }

    if (ev->type == MY_EV_MOUSE_LEAVE || ev->type == MY_EV_WINDOW_LEAVE ||
        ev->type == MY_EV_FOCUS_OUT) {
        game_clear_scene_input(self);
        return 0;
    }

    modal = game_top_modal_index(self);
    for (i = self->scene_count - 1; i >= 0; i--) {
        my_event copy;

        if (i < modal) {
            break;                      /* modal 以下不接收输入 */
        }
        if (!my_scene_entered(self->scenes[i])) {
            continue;
        }
        copy = *ev;
        if (my_scene_dispatch(self->scenes[i], &copy)) {
            ev->flags |= MY_EVF_HANDLED;
            return 1;
        }
    }
    return 0;
}

int my_game_apply_scene_changes(my_game* self) {
    game_scene_cmd* commands;
    int count;
    int i;
    int ret = MY_OK;

    if (!my_game_valid(self)) {
        return MY_EINVAL;
    }
    if (self->freeing || self->applying) {
        return MY_EBUSY;
    }
    if (self->command_count == 0) {
        return MY_OK;
    }
    self->applying = 1;

    /* 先脱离当前命令队列。回调中新增的切换进入下一批，不会影响本次
     * 遍历。 */
    commands = self->commands;
    count = self->command_count;
    self->commands = NULL;
    self->command_count = 0;
    self->command_capacity = 0;

    for (i = 0; i < count; i++) {
        game_scene_cmd* cmd = &commands[i];

        if (ret != MY_OK) {
            /* 前置命令失败时，后续命令持有的场景引用仍需释放。 */
            if (cmd->scene != NULL) {
                my_scene_destroy(cmd->scene);
            }
            continue;
        }

        switch (cmd->op) {
        case GAME_SCENE_PUSH:
            if (cmd->scene == NULL) {
                ret = MY_EINVAL;
            } else {
                ret = game_stack_push_owned(self, cmd->scene, cmd->mode);
                if (ret != MY_OK) {
                    my_scene_destroy(cmd->scene);
                }
            }
            break;

        case GAME_SCENE_POP:
            game_stack_pop_internal(self);
            break;

        case GAME_SCENE_REPLACE:
            if (cmd->scene == NULL) {
                ret = MY_EINVAL;
            } else if (game_reserve_scene_slots(self, 1) != MY_OK) {
                /* 在清空旧栈前完成容量分配。分配失败时保留原根场景，
                 * 避免进入无根场景状态。 */
                my_scene_destroy(cmd->scene);
                ret = MY_ENOMEM;
            } else {
                game_stack_clear_internal(self);
                cmd->scene->mode = MY_SCENE_MODE_NORMAL;
                ret = game_stack_push_owned(self, cmd->scene,
                                            MY_SCENE_MODE_NORMAL);
                if (ret != MY_OK) {
                    my_scene_destroy(cmd->scene);
                }
            }
            break;

        default:
            ret = MY_EINVAL;
            if (cmd->scene != NULL) {
                my_scene_destroy(cmd->scene);
            }
            break;
        }
    }

    free(commands);
    self->applying = 0;
    return ret;
}

/* --------------------------------------------------------------------------
 * 回调
 * -------------------------------------------------------------------------- */
void my_game_set_update(my_game* self, my_game_update_fn fn, void* userdata) {
    if (my_game_valid(self)) {
        self->update = fn;
        self->update_userdata = fn != NULL ? userdata : NULL;
    }
}

void my_game_set_world_draw(my_game* self, my_game_draw_fn fn, void* userdata) {
    if (my_game_valid(self)) {
        self->world_draw = fn;
        self->world_userdata = fn != NULL ? userdata : NULL;
    }
}

void my_game_set_before_present(my_game* self, my_game_draw_fn fn,
                               void* userdata) {
    if (my_game_valid(self)) {
        self->before_present = fn;
        self->before_present_userdata = fn != NULL ? userdata : NULL;
    }
}

/* --------------------------------------------------------------------------
 * 绘制
 * -------------------------------------------------------------------------- */
int my_game_draw(my_game* self) {
    int i;

    if (!my_game_valid(self) || !my_window_valid(self->window) ||
        self->renderer == NULL) {
        return MY_EINVAL;
    }
    game_ensure_scenes_entered(self);

    for (i = 0; i < self->ui_count; i++) {
        my_ui_update(self->uis[i]);
    }

    if (my_renderer_begin(self->renderer, 1) != MY_OK) {
        return MY_EINVAL;
    }

    if (my_camera_view_valid(self->view) &&
        my_camera_view_begin_render(self->view, self->renderer, 1) == MY_OK) {
        if (self->world_draw != NULL) {
            self->world_draw(self, self->renderer, self->world_userdata);
        }
        /* 按栈底到栈顶绘制：modal 下层继续渲染，additive 覆盖其上。 */
        for (i = 0; i < self->scene_count; i++) {
            (void)my_renderer_draw_scene(self->renderer, self->scenes[i]);
        }
        my_camera_view_end_render(self->view, self->renderer);
    }

    for (i = 0; i < self->ui_count; i++) {
        (void)my_renderer_draw_ui(self->renderer,
                                  (my_game_obj*)self->uis[i]);
    }
    my_renderer_end(self->renderer);
    return MY_OK;
}

/* --------------------------------------------------------------------------
 * 主循环
 * -------------------------------------------------------------------------- */
double my_game_dt(const my_game* self) {
    return my_game_valid(self) ? self->dt : 0.0;
}

double my_game_elapsed(const my_game* self) {
    return my_game_valid(self) ? self->elapsed : 0.0;
}

unsigned long my_game_frame_count(const my_game* self) {
    return my_game_valid(self) ? self->frame_count : 0;
}

void my_game_set_frame_delay(my_game* self, int milliseconds) {
    if (!my_game_valid(self)) {
        return;
    }
    if (milliseconds < 0) {
        milliseconds = 0;
    }
    self->frame_delay_ms = milliseconds;
}

int my_game_should_close(my_game* self) {
    if (!my_game_valid(self)) {
        return 1;
    }
    return self->stop || my_window_should_close(self->window);
}

void my_game_quit(my_game* self) {
    if (my_game_valid(self)) {
        self->stop = 1;
        my_window_request_close(self->window);
    }
}

int my_game_step(my_game* self) {
    Uint64 now;
    Uint64 freq;
    double dt;
    int i;

    if (!my_game_valid(self) || !my_window_valid(self->window)) {
        return MY_EINVAL;
    }
    if (my_game_should_close(self)) {
        return MY_OK;
    }
    game_ensure_scenes_entered(self);

    my_input_begin_frame(self->input);
    my_window_pump(self->window);

    now = SDL_GetPerformanceCounter();
    freq = SDL_GetPerformanceFrequency();
    dt = freq > 0 ? (double)(now - self->last_counter) / (double)freq : 0.0;
    self->last_counter = now;
    if (dt < 0.0) {
        dt = 0.0;
    }
    if (dt > 0.1) {
        dt = 0.1;
    }
    self->dt = dt;
    self->elapsed += dt;

    if (self->update != NULL) {
        self->update(self, dt, self->update_userdata);
    }

    /* 场景按栈底到栈顶更新；被 modal 暂停的场景由 my_scene_update 跳过。 */
    for (i = 0; i < self->scene_count; i++) {
        my_scene_update(self->scenes[i], dt);
    }

    /* 回收本帧结束的音效/音乐引用，并推进音效淡入。 */
    my_audio_update(self->audio);

    /* 目标对象在场景 update 中移动，因此相机跟随必须在其后执行。 */
    my_camera_update(self->camera, dt);

    if (my_game_draw(self) != MY_OK) {
        return MY_EINVAL;
    }
    if (self->before_present != NULL) {
        self->before_present(self, self->renderer,
                             self->before_present_userdata);
    }
    my_window_present(self->window);
    self->frame_count++;

    /* 在帧尾统一应用切换，避免在事件或 update 回调中销毁场景。 */
    if (my_game_apply_scene_changes(self) != MY_OK) {
        return MY_EINVAL;
    }

    if (self->frame_delay_ms > 0) {
        SDL_Delay((Uint32)self->frame_delay_ms);
    }
    return MY_OK;
}

int my_game_run_frames(my_game* self, int frames) {
    unsigned long start;

    if (!my_game_valid(self)) {
        return MY_EINVAL;
    }
    start = self->frame_count;
    while (!my_game_should_close(self)) {
        if (frames > 0 && (int)(self->frame_count - start) >= frames) {
            break;
        }
        if (my_game_step(self) != MY_OK) {
            return MY_EINVAL;
        }
    }
    return MY_OK;
}

int my_game_mainloop(my_game* self) {
    return my_game_run_frames(self, 0);
}
