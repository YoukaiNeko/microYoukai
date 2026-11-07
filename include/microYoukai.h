/* ===========================================================================
 * include/microYoukai.h - microYoukai 统一入口
 *
 * Version: alpha4.1
 *
 * 用法：
 *   #include "microYoukai.h"
 *
 * microYoukai.h 为品牌入口，保留 CamelCase 命名；公共类型与函数使用
 * my_* 小写命名。
 *
 * 分层：
 *   core.h        底层引擎：对象、几何、窗口、渲染、纹理、音频、文字、事件、输入
 *   game.h        玩法层：世界控件、像素 UI、相机显示区域、my_game
 *   microYoukai.h = core.h + game.h
 *
 * 按依赖范围选择入口：
 *   #include "core.h"   仅使用底层 API
 *   #include "game.h"   使用玩法层 API（自动包含 core.h）
 *
 * Windows 入口要求：
 *   SDL.h 将 main 宏替换为 SDL_main，入口必须写为：
 *     int main(int argc, char* argv[])
 *   不得写为 int main(void)，否则会产生 SDL_main 类型冲突。
 *
 * 依赖方向（箭头指向被依赖者）：
 *   my_input -> my_event -> my_game_obj -> my_object
 *   my_window -> my_game_obj / my_event
 *   my_scene -> my_event
 *   my_camera -> my_game_obj
 *   my_renderer -> my_window / my_scene / my_camera / my_texture
 *   my_texture -> my_object
 *   my_sound / my_music -> my_object
 *   my_audio -> my_sound / my_music
 *   my_text -> my_font / my_game_obj / my_texture
 *   my_ui -> my_game_obj
 *   my_camera_view -> my_ui / my_camera / my_scene
 *   my_game -> my_window / my_renderer / my_scene / my_camera /
 *              my_camera_view / my_ui / my_input / my_audio
 *   my_ui_label / my_ui_button / my_ui_slider -> my_ui / my_text
 *   my_button / my_slider -> my_game_obj
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MICROYOUKAI_H
#define MICRO_YOUKAI_MICROYOUKAI_H

#include "core.h"
#include "game.h"

#endif /* MICRO_YOUKAI_MICROYOUKAI_H */
