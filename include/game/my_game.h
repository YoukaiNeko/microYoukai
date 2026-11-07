/* ===========================================================================
 * include/game/my_game.h - 应用运行时：窗口、渲染器、场景栈、相机、UI、主循环
 *
 * 最小示例：
 *
 *   my_game* game = my_game_new("my game", 800, 600);
 *   my_game_obj* player = my_game_obj_new("player", 1.0, 1.0);
 *   my_game_obj_add_child((my_game_obj*)my_game_scene(game), player);
 *   my_input_bind_key_pair(my_game_input(game), "move_x", SDLK_a, SDLK_d);
 *   my_camera_follow(my_game_camera(game), player, 6.0);
 *   my_game_mainloop(game);
 *   my_game_free(game);
 *
 * my_game_new 创建并拥有：
 *   - 窗口与 OpenGL 渲染器；
 *   - 一个根 my_scene；
 *   - 一台全屏正交相机，初始中心为默认视口中心，可见高度为窗口高度；
 *   - 一个像素 UI 根节点和一个全屏 my_camera_view；
 *   - 一个已挂接到窗口事件链的 my_input；
 *   - 一个音频子系统 my_audio。
 *
 * 每帧顺序：
 *   my_input_begin_frame -> my_window_pump -> 全局 update 回调 ->
 *   场景栈 update -> my_audio_update -> my_camera_update -> UI 布局 ->
 *   相机 pass + 场景栈（底到顶）-> UI pass -> present -> 帧率限制 ->
 *   应用本帧排队的场景切换。
 *
 * 场景栈：
 *   - 根场景由 my_game_replace_scene 替换。
 *   - my_game_push_scene 可以添加 ADDITIVE 场景（并行更新、渲染、接收输入）
 *     或 MODAL 场景（暂停下层更新和输入，但继续渲染下层）。
 *   - push、pop、replace 在帧尾统一生效，回调中不会销毁正在使用的场景。
 *   - 输入从栈顶向下派发，遇到 modal 层停止。
 *
 * 自定义渲染或多机位场景仍可直接使用 my_window、my_renderer 与
 * my_camera_view。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_GAME_H
#define MICRO_YOUKAI_MY_GAME_H

#include "core/my_audio.h"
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

/* 每帧全局更新回调。在事件泵之后、场景更新和相机自动更新之前调用。 */
typedef void (*my_game_update_fn)(my_game* game, double dt, void* userdata);

/* 绘制回调。在相机 pass 内、场景子对象之前调用，可用于绘制背景网格或
 * 坐标轴。此时 renderer 的视口与投影对应当前相机。 */
typedef void (*my_game_draw_fn)(my_game* game, my_renderer* renderer,
                               void* userdata);

/* ==========================================================================
 * 生命周期
 * ========================================================================== */

/* 创建全部默认对象。title 为 NULL 时使用 "microYoukai"。
 * 失败返回 NULL，原因由 SDL_GetError() 提供。一个进程只能有一个窗口，
 * 因此也只能有一个 my_game。 */
my_game* my_game_new(const char* title, int pixel_width, int pixel_height);

/* 停止并释放 my_game 拥有的全部对象：场景栈、UI、音频、view、camera、
 * input、renderer、window。释放顺序保证场景 leave 回调仍可访问 UI 与音频。 */
void my_game_free(my_game* self);

int my_game_valid(const my_game* self);

/* ==========================================================================
 * 默认对象
 * ========================================================================== */
my_window* my_game_window(my_game* self);
my_renderer* my_game_renderer(my_game* self);
my_camera* my_game_camera(my_game* self);
my_input* my_game_input(my_game* self);
my_ui* my_game_ui(my_game* self);
my_camera_view* my_game_view(my_game* self);

/* 音频子系统。设备不可用时仍返回有效对象，播放接口返回 MY_ENODEV，
 * 使用前可通过 my_audio_available 查询。 */
my_audio* my_game_audio(my_game* self);

/* 创建额外 UI 根节点，例如菜单、HUD 或暂停界面。my_game 拥有该 UI，并自动
 * 每帧 update 与 draw。返回的 my_ui 不得由调用者 destroy。默认 z 为 1000，
 * 可以再通过 my_game_obj_set_z 调整。 */
my_ui* my_game_create_ui(my_game* self);

/* ==========================================================================
 * 场景栈
 *
 * 所有权：push 与 replace 成功时接管调用者持有的 scene 引用；失败时调用者
 * 继续持有该引用。pop 在帧尾释放栈持有的引用，最后一个引用归零时销毁场景。
 *
 * 栈底称为根场景（my_game_scene），栈顶称为当前场景（my_game_top_scene）。
 * 数量与下标查询只反映已经生效的栈，不包含本帧排队、尚未应用的切换。
 * ========================================================================== */

/* 根场景。无场景时返回 NULL。通常为游戏主世界。 */
my_scene* my_game_scene(my_game* self);

/* 栈顶场景。输入与渲染最后处理该场景。 */
my_scene* my_game_top_scene(my_game* self);

int my_game_scene_count(const my_game* self);

/* index 为 0 时表示栈底根场景。越界返回 NULL。 */
my_scene* my_game_scene_at(const my_game* self, int index);

/* 压入叠加或模态场景。mode 必须为 ADDITIVE 或 MODAL；NORMAL 仅用于根场景，
 * 直接 push 返回 MY_EINVAL。场景已在栈中或已在本帧排队时返回 MY_EBUSY。 */
int my_game_push_scene(my_game* self, my_scene* scene, my_scene_mode mode);

/* 弹出栈顶场景。根场景不能弹出，尝试时返回 MY_EBUSY。 */
int my_game_pop_scene(my_game* self);

/* 用 scene 替换整个栈：先自栈顶向下 leave 旧场景，再 enter 新根场景。
 * scene 的 mode 会被设置为 NORMAL。 */
int my_game_replace_scene(my_game* self, my_scene* scene);

/* 立即应用当前排队的场景切换。通常不需要手动调用：my_game_step 在帧尾
 * 自动调用。工具或测试需要同步检查栈状态时可以使用。 */
int my_game_apply_scene_changes(my_game* self);

/* 按场景栈派发一个已经是世界坐标的事件（my_event.wx/wy 有效）。
 * 从栈顶向下派发，遇到 modal 层停止。返回 1 表示某个场景消费了该事件。
 * my_camera_view 内部通过该入口转发 SDL 事件。 */
int my_game_dispatch_event(my_game* self, my_event* ev);

/* ==========================================================================
 * 回调
 * ========================================================================== */
void my_game_set_update(my_game* self, my_game_update_fn fn, void* userdata);
void my_game_set_world_draw(my_game* self, my_game_draw_fn fn, void* userdata);

/* 渲染完成、交换缓冲之前调用，适用于 my_renderer_screenshot()。 */
void my_game_set_before_present(my_game* self, my_game_draw_fn fn, void* userdata);

/* ==========================================================================
 * 主循环
 * ========================================================================== */

/* 运行到窗口关闭或调用 my_game_quit()。返回 MY_OK 或负错误码。 */
int my_game_mainloop(my_game* self);

/* 运行指定帧数。frames <= 0 表示持续运行。返回 MY_OK 或负错误码。 */
int my_game_run_frames(my_game* self, int frames);

/* 运行一帧：事件、update、相机、UI、绘制、present。 */
int my_game_step(my_game* self);

/* 仅绘制一帧，不泵事件、不更新、不 present。返回 MY_OK 或负错误码。
 * 适用于截图、工具或自定义事件循环。 */
int my_game_draw(my_game* self);

void my_game_quit(my_game* self);
int my_game_should_close(my_game* self);

unsigned long my_game_frame_count(const my_game* self);
double my_game_dt(const my_game* self);
double my_game_elapsed(const my_game* self);

/* 每帧末尾 SDL_Delay 的毫秒数。默认值：存在 vsync 时为 0，否则为 16。
 * 0 表示不限制。 */
void my_game_set_frame_delay(my_game* self, int milliseconds);

#endif /* MICRO_YOUKAI_MY_GAME_H */
