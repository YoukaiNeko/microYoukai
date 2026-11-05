/* ===========================================================================
 * include/microYoukai.h —— microYoukai 的统一入口
 *
 * 用法：
 *   #include "microYoukai.h"
 *
 * 这是品牌名，刻意保留 CamelCase，不遵循代码里的 my_* 小写命名规则。
 *
 * 分层：
 *   core.h  —— 底层引擎：对象、几何、窗口、渲染、纹理、文字、事件、输入
 *   game.h  —— 玩法层：世界控件、像素 UI 套件、相机显示区域、my_game
 *   microYoukai.h = core.h + game.h
 *
 * 想控制依赖时只包含对应层：
 *   #include "core.h"   只要引擎底层
 *   #include "game.h"   控件/UI（会自动带进 core）
 *
 * Windows 注意：SDL.h 会把 main 宏替换成 SDL_main，入口请写成
 *   int main(int argc, char* argv[])
 * 不要写 int main(void)，否则会报 conflicting types for 'SDL_main'。
 *
 * 依赖方向（箭头指向被依赖者）：
 *   my_input ─→ my_event ─→ my_game_obj ─→ my_object
 *   my_window ─→ my_game_obj / my_event
 *   my_scene ─→ my_event
 *   my_camera ─→ my_game_obj
 *   my_renderer ─→ my_window / my_scene / my_camera / my_texture
 *   my_texture ─→ my_object
 *   my_text ─→ my_font / my_game_obj / my_texture
 *   my_ui ─→ my_game_obj
 *   my_camera_view ─→ my_ui / my_camera / my_scene
 *   my_game ─→ my_window / my_renderer / my_scene / my_camera /
 *             my_camera_view / my_ui / my_input
 *   my_ui_label / my_ui_button / my_ui_slider ─→ my_ui / my_text
 *   my_button / my_slider ─→ my_game_obj
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MICROYOUKAI_H
#define MICRO_YOUKAI_MICROYOUKAI_H

#include "core.h"
#include "game.h"

#endif /* MICRO_YOUKAI_MICROYOUKAI_H */
