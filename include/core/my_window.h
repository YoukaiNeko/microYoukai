/* ===========================================================================
 * include/core/my_window.h - 平台窗口、GL 上下文、输入泵与私有 UI 根
 *
 * 继承：my_window -> my_object（首成员，偏移 0）。
 * 窗口不再继承 my_game_obj，不拥有世界树，也不拥有场景。
 *
 * 私有成员 ui_root 是窗口 UI 树的根，由窗口创建并销毁；场景 UI 层在
 * enter/leave 时 attach/detach 到它。ui_root 不是 my_window 的子对象。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_WINDOW_H
#define MICRO_YOUKAI_MY_WINDOW_H

#include "my_object.h"
#include "my_event.h"

#include <SDL2/SDL.h>

#define MY_WINDOW_MAGIC 0x4D59574Eu            /* 'MYWN' */
#define MY_WINDOW_DEFAULT_VIEW_WIDTH 12.8      /* 米 */
#define MY_WINDOW_MAX_GAMEPADS 4

typedef struct my_window my_window;
typedef struct my_ui     my_ui;

struct my_window {
    my_object base;                 /* R1：首成员 */

    SDL_Window* window;
    SDL_GLContext gl;

    char* title;
    int pixel_width;
    int pixel_height;
    double view_width;              /* 世界视口宽度（米），仅用于便捷换算 */
    double view_height;             /* 世界视口高度（米），由像素宽高比推导 */

    int fullscreen;
    int close_requested;
    int msaa_samples;
    int vsync;

    SDL_GameController* gamepads[MY_WINDOW_MAX_GAMEPADS];
    int gamepad_count;
    int gamepads_ready;

    my_ui* ui_root;                 /* 强引用，私有 UI 根 */
    my_ui_dispatcher input;         /* 像素 UI 事件队列 */

    uint32_t magic;
};

_Static_assert(offsetof(my_window, base) == 0,
               "my_window: base must be the first member");

my_window* my_window_new(const char* title, int pixel_width, int pixel_height);
void my_window_destroy(my_window* self);
int my_window_valid(const my_window* self);

int my_window_pump(my_window* self);
my_ui_dispatcher* my_window_ui_dispatcher(my_window* self);
my_ui* my_window_ui_root(my_window* self);
int my_window_should_close(my_window* self);
void my_window_request_close(my_window* self);
int my_window_make_current(my_window* self);
void my_window_present(my_window* self);
int my_window_set_fullscreen(my_window* self, int on);
int my_window_msaa_samples(my_window* self);
int my_window_vsync(my_window* self);
int my_window_gamepad_count(const my_window* self);
const char* my_window_gamepad_name(const my_window* self, int slot);

/* 世界视口换算（相机显示区域有自己的 camera view 换算） */
void my_window_set_view_width(my_window* self, double metres);
double my_window_ppm(my_window* self);
double my_window_view_height(my_window* self);
void my_window_pixel_to_world(my_window* self, int px, int py,
                              double* world_x, double* world_y);
void my_window_world_to_pixel(my_window* self, double world_x, double world_y,
                              int* px, int* py);

SDL_Window* my_window_sdl(my_window* self);

#endif /* MICRO_YOUKAI_MY_WINDOW_H */
