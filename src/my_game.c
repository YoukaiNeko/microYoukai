/* ===========================================================================
 * src/my_game.c —— 应用运行时：默认对象组装 + 主循环
 *
 * 这里只做“每局游戏都一样”的事，不掺业务：
 *   - 对象的创建/销毁顺序；
 *   - 事件泵、输入边沿、dt、相机跟随、UI 布局；
 *   - 相机 pass -> UI pass -> present。
 * =========================================================================== */
#include "game/my_game.h"

#include <SDL2/SDL.h>

#include <stdint.h>
#include <stdlib.h>

struct my_game {
    my_window* window;
    my_renderer* renderer;
    my_scene* scene;
    my_camera* camera;
    my_input* input;
    my_notifier* input_node;
    my_camera_view* view;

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
    uint32_t magic;
};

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

int my_game_valid(const my_game* self) {
    return self != NULL && self->magic == MY_GAME_MAGIC;
}

/* --------------------------------------------------------------------------
 * 生命周期
 * -------------------------------------------------------------------------- */
my_game* my_game_new(const char* title, int pixel_width, int pixel_height) {
    my_game* self;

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
    /* 有 vsync 时不要再叠固定 sleep，否则会从 60Hz 掉到约 30Hz。 */
    self->frame_delay_ms = my_window_vsync(self->window)
                               ? 0
                               : MY_GAME_DEFAULT_FRAME_DELAY;
    self->renderer = my_renderer_new(self->window);
    if (self->renderer == NULL) {
        my_game_free(self);
        return NULL;
    }
    self->scene = my_scene_new(self->window, "game.scene");
    self->camera = my_camera_new("game.camera");
    if (self->scene == NULL || self->camera == NULL) {
        my_game_free(self);
        return NULL;
    }

    /* 默认把世界原点放在左下角：相机中心 = 默认视口中心。 */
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
                                               self->scene);
    if (self->view == NULL) {
        my_game_free(self);
        return NULL;
    }

    self->last_counter = SDL_GetPerformanceCounter();
    self->magic = MY_GAME_MAGIC;
    return self;
}

void my_game_free(my_game* self) {
    int i;

    if (!my_game_valid(self)) {
        return;
    }

    if (self->input_node != NULL) {
        my_input_detach(self->input_node);
        self->input_node = NULL;
    }
    my_camera_clear_follow(self->camera);

    /* 先销毁 UI：camera_view 是 UI 的子控件，它会放掉 camera/scene 引用。 */
    for (i = self->ui_count - 1; i >= 0; i--) {
        my_ui_destroy(self->uis[i]);
    }
    free(self->uis);
    self->uis = NULL;
    self->ui_count = 0;
    self->ui_capacity = 0;

    my_camera_destroy(self->camera);
    my_scene_destroy(self->scene);
    my_input_free(self->input);
    my_renderer_free(self->renderer);
    my_window_destroy(self->window);

    self->camera = NULL;
    self->scene = NULL;
    self->input = NULL;
    self->renderer = NULL;
    self->window = NULL;
    self->view = NULL;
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

my_scene* my_game_scene(my_game* self) {
    return my_game_valid(self) ? self->scene : NULL;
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

    if (!my_game_valid(self)) {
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
        (void)my_camera_view_draw_scene(self->view, self->renderer);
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

    if (!my_game_valid(self) || !my_window_valid(self->window)) {
        return MY_EINVAL;
    }
    if (my_game_should_close(self)) {
        return MY_OK;
    }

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
    /* 玩家对象在 update 里移动，所以跟随必须在其后。 */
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
