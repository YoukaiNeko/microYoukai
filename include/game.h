/* ===========================================================================
 * include/game.h - 玩法层 API（game 层）
 *
 * 建立在 core 之上的控件与 UI：
 *   世界空间控件：my_button、my_slider
 *   像素 UI：my_ui、my_ui_label、my_ui_button、my_ui_slider
 *   相机显示区域：my_camera_view（引用 my_camera 与 my_scene）
 *   应用运行时：my_game（窗口、渲染器、场景栈、相机、UI、主循环）
 *
 * 该头文件包含 core.h，可单独包含并完成编译。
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
