/* ===========================================================================
 * include/my_input.h - 输入映射：原始事件 -> 具名动作
 *
 * 用途：把 "W 键" / "鼠标左键" 从游戏逻辑里拿掉，逻辑只认 move_x / fire 之类的动作。
 * 事件通过 dispatcher 的通知链进入（场景派发之前，UI 消费不掉）。
 *
 * 用法：
 *   my_input* in = my_input_new();
 *   my_input_bind_key_pair(in, "move_x", SDLK_a, SDLK_d);
 *   my_input_bind_key(in, "jump", SDLK_SPACE);
 *   my_input_attach(in, my_window_dispatcher(win));
 *
 *   每帧：my_input_begin_frame(in); my_window_pump(win);
 *         axis = my_input_axis(in, "move_x");
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_INPUT_H
#define MICRO_YOUKAI_MY_INPUT_H

#include "my_event.h"

#define MY_INPUT_MAX_ACTIONS  32
#define MY_INPUT_MAX_BINDINGS 64
#define MY_INPUT_MAX_GAMEPAD_BUTTONS 32
#define MY_INPUT_MAX_GAMEPAD_AXES    8

typedef struct my_input my_input;

my_input* my_input_new(void);
void my_input_free(my_input* self);

/* 绑定（动作不存在会自动注册）。成功返回 MY_OK，满了返回 MY_ENOMEM */
int my_input_bind_key(my_input* self, const char* action, int key);
int my_input_bind_key_pair(my_input* self, const char* action, int negative, int positive);
int my_input_bind_mouse(my_input* self, const char* action, int button);

/* 手柄：button 用 SDL_CONTROLLER_BUTTON_*，axis 用 SDL_CONTROLLER_AXIS_*。
 * invert 非 0 时轴值取反（例如左摇杆 Y 向上是 -1，世界坐标向上是 +1）。 */
int my_input_bind_gamepad_button(my_input* self, const char* action, int button);
int my_input_bind_gamepad_axis(my_input* self, const char* action, int axis,
                               int invert);

/* 摇杆死区，默认 0.2；范围 0..0.9 */
void my_input_set_deadzone(my_input* self, double deadzone);
double my_input_deadzone(const my_input* self);

/* 挂到窗口 UI 派发器的通知链；返回的节点用于摘链（dispatcher 销毁前必须先摘） */
my_notifier* my_input_attach(my_input* self, my_ui_dispatcher* dispatcher);
void my_input_detach(my_notifier* node);

/* 每帧、pump 之前调用：清掉上一帧的 pressed/released 边沿 */
void my_input_begin_frame(my_input* self);

/* 查询；动作不存在时返回 0 / 0.0 */
int my_input_down(const my_input* self, const char* action);
int my_input_pressed(const my_input* self, const char* action);
int my_input_released(const my_input* self, const char* action);
double my_input_axis(const my_input* self, const char* action);

int my_input_action_count(const my_input* self);
const char* my_input_action_name(const my_input* self, int id);

#endif /* MICRO_YOUKAI_MY_INPUT_H */
