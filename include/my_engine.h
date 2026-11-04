/* ===========================================================================
 * include/my_engine.h —— 引擎的统一入口头文件
 *
 * 用法：
 *   #include "my_engine.h"
 *
 * 它只做 include，不引入任何额外宏或代码。需要控制依赖时，也可以按需
 * 单独包含下面的头文件（顺序不重要，每个头文件都有 include guard）。
 *
 * Windows 注意：SDL.h 会把 main 宏替换成 SDL_main，入口请写成
 *   int main(int argc, char* argv[])
 * 不要写 int main(void)，否则会报 conflicting types for 'SDL_main'。
 *
 * 依赖方向（箭头指向被依赖者）：
 *   my_input ─→ my_event ─→ my_game_obj ─→ my_object
 *   my_window ─→ my_game_obj / my_event
 *   my_renderer ─→ my_window / my_texture
 *   my_texture ─→ my_object
 *   my_text ─→ my_font / my_game_obj / my_texture
 *   my_ui ─→ my_game_obj
 *   my_ui_label / my_ui_button / my_ui_slider ─→ my_ui / my_text
 *   my_button / my_slider ─→ my_game_obj
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_ENGINE_H
#define MICRO_YOUKAI_MY_ENGINE_H

#include "my_object.h"
#include "my_game_obj.h"
#include "my_event.h"
#include "my_input.h"
#include "my_window.h"
#include "my_renderer.h"
#include "my_texture.h"
#include "my_font.h"
#include "my_text.h"
#include "my_ui.h"
#include "my_ui_label.h"
#include "my_ui_button.h"
#include "my_ui_slider.h"
#include "my_button.h"
#include "my_slider.h"

#endif /* MICRO_YOUKAI_MY_ENGINE_H */
