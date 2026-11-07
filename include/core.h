/* ===========================================================================
 * include/core.h - 底层引擎 API（core 层）
 *
 * 包含与玩法无关的基础设施：
 *   对象系统、几何、窗口、场景与相机、渲染器、纹理、音频、字体与文字、
 *   事件、输入。
 *
 * 玩法层（控件、像素 UI、my_game）位于 game.h。统一入口为 microYoukai.h。
 *
 * 头文件仅依赖 include/ 目录，无需额外 -I 子目录：
 *   gcc -Iinclude ...
 * =========================================================================== */
#ifndef MICRO_YOUKAI_CORE_H
#define MICRO_YOUKAI_CORE_H

#include "core/my_version.h"
#include "core/my_object.h"
#include "core/my_game_obj.h"
#include "core/my_texture.h"
#include "core/my_sound.h"
#include "core/my_music.h"
#include "core/my_audio.h"
#include "core/my_font.h"
#include "core/my_text.h"
#include "core/my_event.h"
#include "core/my_input.h"
#include "core/my_window.h"
#include "core/my_scene.h"
#include "core/my_camera.h"
#include "core/my_renderer.h"

#endif /* MICRO_YOUKAI_CORE_H */
