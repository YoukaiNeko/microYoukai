/* ===========================================================================
 * include/my_window.h - my_window：引擎视口与场景树根节点
 *
 * 继承：my_game_obj -> my_object（首成员，偏移 0），因此
 *   my_window* 可直接作为 my_game_obj* 或 my_object* 使用。
 *
 * 坐标：
 *   - 窗口自身的 width/height 是**视口尺寸（米）**，默认视口宽 12.8m，
 *     高度按窗口像素宽高比推导；
 *   - 对象尺寸永远是米，窗口像素尺寸变化不会改变它们；
 *   - 渲染时 ppm = 像素宽 / 视口宽（米），左下角为世界原点、y 轴向上。
 *
 * 单窗口：一个进程只允许一个 my_window，第二次创建返回 NULL。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_WINDOW_H
#define MICRO_YOUKAI_MY_WINDOW_H

#include "my_game_obj.h"
#include "my_event.h"

#include <SDL2/SDL.h>

#define MY_WINDOW_MAGIC 0x4D59574Eu            /* 'MYWN' */
#define MY_WINDOW_DEFAULT_VIEW_WIDTH 12.8      /* 米 */
#define MY_WINDOW_MAX_GAMEPADS 4

typedef struct my_window my_window;

struct my_window {
    my_game_obj base;                  /* R1：首成员 */

    SDL_Window* window;
    SDL_GLContext gl;

    char* title;                       /* 本对象独占 */
    int pixel_width;
    int pixel_height;
    double view_width;                 /* 视口宽度（米） */

    int fullscreen;
    int close_requested;               /* 只置标志，由引擎决定何时退出 */
    int msaa_samples;                  /* 实际 MSAA 样本数；0 = 未启用 */
    int vsync;                         /* SDL_GL_SetSwapInterval(1) 是否成功 */

    SDL_GameController* gamepads[MY_WINDOW_MAX_GAMEPADS];
    int gamepad_count;
    int gamepads_ready;                /* 控制器子系统是否初始化成功 */

    my_dispatcher input;               /* 事件队列 + 焦点/悬停/捕获 + 通知链 */

    uint32_t magic;
};

/* R1 my_window 的基类必须落在偏移 0 */
_Static_assert(offsetof(my_window, base) == 0,
               "my_window: base must be the first member");

/* ==========================================================================
 * 生命周期
 * ========================================================================== */

/* 创建窗口 + OpenGL 上下文。像素尺寸给窗口用，视口宽度默认 12.8m */
my_window* my_window_new(const char* title, int pixel_width, int pixel_height);

/* 销毁整棵场景树（窗口是根）并释放 SDL/GL 资源 */
void my_window_destroy(my_window* self);

int my_window_valid(const my_window* self);

/* ==========================================================================
 * 帧循环
 * ========================================================================== */

/* 泵一轮 SDL 事件：翻译成 my_event、入队、派发；返回处理的事件数 */
int my_window_pump(my_window* self);

/* 事件派发器（焦点/悬停/捕获、通知链、事件队列都在这里） */
my_dispatcher* my_window_dispatcher(my_window* self);

/* 是否已经请求关闭（点 X / ESC / 主动 request_close） */
int my_window_should_close(my_window* self);

/* 主动请求关闭：只置标志（ESC / 关窗事件都由默认监听器走到这里） */
void my_window_request_close(my_window* self);

/* 绑定当前 GL 上下文（每帧渲染前调一次） */
int my_window_make_current(my_window* self);

/* 交换缓冲 */
void my_window_present(my_window* self);

/* 全屏切换；成功返回 MY_OK */
int my_window_set_fullscreen(my_window* self, int on);

/* 实际 MSAA 样本数（0 = 关闭）和垂直同步是否成功开启 */
int my_window_msaa_samples(my_window* self);
int my_window_vsync(my_window* self);

/* 已打开的 SDL GameController 数量（0..MY_WINDOW_MAX_GAMEPADS）。
 * name() 返回 SDL 持有的只读名称；槽位无效或为空时返回空字符串。 */
int my_window_gamepad_count(const my_window* self);
const char* my_window_gamepad_name(const my_window* self, int slot);

/* ==========================================================================
 * 视口与坐标换算
 * ========================================================================== */

/* 设置视口宽度（米）；高度按窗口像素宽高比推导 */
void my_window_set_view_width(my_window* self, double metres);

/* 像素/米 */
double my_window_ppm(my_window* self);

/* 视口高度（米） */
double my_window_view_height(my_window* self);

/* 当前像素尺寸：直接读 self->pixel_width / self->pixel_height（结构体公开） */

/* 像素（左上角原点，y 向下）-> 世界（左下角原点，y 向上，米） */
void my_window_pixel_to_world(my_window* self, int px, int py,
                              double* world_x, double* world_y);

/* 世界（米）-> 像素（左上角原点） */
void my_window_world_to_pixel(my_window* self, double world_x, double world_y,
                              int* px, int* py);

/* 逃生口：需要做 SDL 专属操作时用（正常渲染不需要） */
SDL_Window* my_window_sdl(my_window* self);

#endif /* MICRO_YOUKAI_MY_WINDOW_H */
