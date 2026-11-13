/* ===========================================================================
 * include/microYoukai.h - microYoukai 统一入口
 *
 * Version: alpha5.0
 *
 * 用法：
 *   #include "microYoukai.h"
 *
 * 分层：
 *   core.h   对象、世界对象、像素 UI 节点、窗口、场景/舞台、渲染、纹理、
 *            音频、文字、事件、输入
 *   game.h   像素 UI 控件、文本标签、按钮、滑块、相机显示区域
 *
 * 依赖方向（箭头指向被依赖者）：
 *   my_object           纯类型系统
 *   my_game_obj         -> my_object
 *   my_ui_node          -> my_object
 *   my_event            -> my_game_obj / my_ui_node
 *   my_window           -> my_object / my_event
 *   my_scene            -> my_object / my_world / my_ui / my_camera
 *   my_stage            -> my_scene
 *   my_camera           -> my_game_obj
 *   my_renderer         -> my_window / my_game_obj / my_ui_node / my_camera
 *   my_text             -> my_ui_node / my_font
 *   my_ui               -> my_ui_node
 *   my_camera_view      -> my_ui / my_camera / my_world
 *   my_ui_label/button/slider -> my_ui / my_text
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MICROYOUKAI_H
#define MICRO_YOUKAI_MICROYOUKAI_H

#include "core.h"
#include "game.h"

#endif /* MICRO_YOUKAI_MICROYOUKAI_H */
