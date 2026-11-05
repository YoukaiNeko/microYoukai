/* ===========================================================================
 * include/game.h —— 玩法层 API（game 层）
 *
 * 建立在 core 之上的控件与 UI：
 *   世界空间控件：my_button / my_slider
 *   像素 UI 套件：my_ui / my_ui_label / my_ui_button / my_ui_slider
 *   相机显示区域：my_camera_view（UI 控件，引用 my_camera + my_scene）
 *   应用运行时：my_game（默认 window/renderer/scene/camera/UI + 主循环）
 *
 * 这些头文件内部会引用 core，单独 include "game.h" 也能编译。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_GAME_H
#define MICRO_YOUKAI_GAME_H

#include "core.h"

#include "game/my_button.h"
#include "game/my_slider.h"
#include "game/my_ui.h"
#include "game/my_camera_view.h"
#include "game/my_ui_label.h"
#include "game/my_ui_button.h"
#include "game/my_ui_slider.h"
#include "game/my_game.h"

#endif /* MICRO_YOUKAI_GAME_H */
