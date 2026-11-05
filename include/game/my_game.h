/* ===========================================================================
 * include/game/my_game.h —— 应用运行时：窗口 + 渲染器 + 场景 + 相机 + UI + 主循环
 *
 * 目标：把每个游戏都会写的样板代码收进库。
 *
 *   my_game* game = my_game_new("my game", 800, 600);
 *   my_game_obj* player = my_game_obj_new("player", 1, 1);
 *   my_game_obj_add_child((my_game_obj*)my_game_scene(game), player);
 *   my_input_bind_key_pair(my_game_input(game), "move_x", SDLK_a, SDLK_d);
 *   my_camera_follow(my_game_camera(game), player, 6.0);
 *   my_game_mainloop(game);
 *   my_game_free(game);
 *
 * 默认创建并拥有：
 *   - 窗口与 OpenGL 渲染器；
 *   - 一个 my_scene 虚拟世界；
 *   - 一台全屏正交相机，初始中心是默认视口中心，可见高度=窗口高度；
 *   - 一个像素 UI 根节点和全屏 my_camera_view；
 *   - 一个已经挂到窗口事件链上的 my_input。
 *
 * 主循环自动完成：
 *   my_input_begin_frame -> my_window_pump -> update 回调 ->
 *   my_camera_update（跟随/死区/边界）-> UI 布局 ->
 *   相机 pass + 世界 -> UI pass -> present -> 帧率限制。
 *
 * 更高层只负责业务：往 scene 挂对象、绑定输入、写 update 回调。需要自定义
 * 渲染或多机位时，仍可直接使用 my_window / my_renderer / my_camera_view。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_GAME_H
#define MICRO_YOUKAI_MY_GAME_H

#include "core/my_camera.h"
#include "core/my_input.h"
#include "core/my_renderer.h"
#include "core/my_scene.h"
#include "core/my_window.h"
#include "game/my_camera_view.h"
#include "game/my_ui.h"

#define MY_GAME_MAGIC 0x4D59474Du /* 'MYGM' */
#define MY_GAME_DEFAULT_FRAME_DELAY 16 /* 无 vsync 时的回退帧间隔（毫秒） */

typedef struct my_game my_game;

/* 每帧业务更新：在事件泵之后、相机自动更新和绘制之前调用。 */
typedef void (*my_game_update_fn)(my_game* game, double dt, void* userdata);

/* 绘制回调：在相机 pass 内、scene 子对象之前（例如画网格）。
 * 此时 renderer 的视口/投影已经是当前相机的。 */
typedef void (*my_game_draw_fn)(my_game* game, my_renderer* renderer,
                               void* userdata);

/* ==========================================================================
 * 生命周期
 * ========================================================================== */

/* 创建全部默认对象。title 为 NULL 时使用 "microYoukai"。
 * 失败返回 NULL，原因在 SDL_GetError()。一个进程只能有一个窗口，因此也只能
 * 有一个 my_game。 */
my_game* my_game_new(const char* title, int pixel_width, int pixel_height);

/* 停止并释放 my_game 拥有的一切（UI、view、camera、scene、input、renderer、window） */
void my_game_free(my_game* self);

int my_game_valid(const my_game* self);

/* ==========================================================================
 * 默认对象
 * ========================================================================== */
my_window* my_game_window(my_game* self);
my_renderer* my_game_renderer(my_game* self);
my_scene* my_game_scene(my_game* self);
my_camera* my_game_camera(my_game* self);
my_input* my_game_input(my_game* self);
my_ui* my_game_ui(my_game* self);
my_camera_view* my_game_view(my_game* self);

/* 额外 UI 根节点（例如模态设置菜单）。my_game 拥有它，并自动每帧 update/draw。
 * 返回的 my_ui 不要自己 destroy。z 默认 1000，可以再 set_z 到更高。 */
my_ui* my_game_create_ui(my_game* self);

/* ==========================================================================
 * 回调
 * ========================================================================== */
void my_game_set_update(my_game* self, my_game_update_fn fn, void* userdata);
void my_game_set_world_draw(my_game* self, my_game_draw_fn fn, void* userdata);

/* 渲染完成、交换缓冲之前调用。适合 my_renderer_screenshot()。 */
void my_game_set_before_present(my_game* self, my_game_draw_fn fn, void* userdata);

/* ==========================================================================
 * 主循环
 * ========================================================================== */

/* 一直运行到窗口关闭或 my_game_quit()。返回 MY_OK 或错误码。 */
int my_game_mainloop(my_game* self);

/* 运行指定帧数；frames <= 0 表示一直运行。返回 MY_OK 或错误码。 */
int my_game_run_frames(my_game* self, int frames);

/* 只跑一帧：事件、update、相机、UI、绘制、present。 */
int my_game_step(my_game* self);

/* 只绘制一帧，不泵事件、不更新、不 present。返回 MY_OK 或错误码。
 * 供截图、工具或自己做事件循环时使用。 */
int my_game_draw(my_game* self);

void my_game_quit(my_game* self);
int my_game_should_close(my_game* self);

unsigned long my_game_frame_count(const my_game* self);
double my_game_dt(const my_game* self);
double my_game_elapsed(const my_game* self);

/* 每帧末尾 SDL_Delay 的毫秒数；默认有 vsync 时为 0，无 vsync 时为 16。
 * 0 = 不限制。 */
void my_game_set_frame_delay(my_game* self, int milliseconds);

#endif /* MICRO_YOUKAI_MY_GAME_H */
