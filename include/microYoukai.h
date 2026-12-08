/* ===========================================================================
 * include/microYoukai.h - microYoukai C++ 统一入口
 *
 * Version: alpha7.1
 *
 * 用法：
 *   #include "microYoukai.h"
 *
 * 所有公共类型位于 namespace my，生命周期由 RAII/智能指针管理。
 * 目标平台：Windows XP+ / POSIX；Windows 构建静态链接 gcc/libstdc++。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MICROYOUKAI_H
#define MICRO_YOUKAI_MICROYOUKAI_H

#include "my/version.hpp"
#include "my/types.hpp"
#include "my/event.hpp"
#include "my/event_target.hpp"
#include "my/event_bus.hpp"
#include "my/game_object.hpp"
#include "my/ui_node.hpp"
#include "my/texture.hpp"
#include "my/font.hpp"
#include "my/text.hpp"
#include "my/ui.hpp"
#include "my/ui_widgets.hpp"
#include "my/camera.hpp"
#include "my/camera_view.hpp"
#include "my/dispatcher.hpp"
#include "my/window_events.hpp"
#include "my/window.hpp"
#include "my/renderer.hpp"
#include "my/scene.hpp"
#include "my/stage.hpp"
#include "my/main_loop.hpp"
#include "my/input.hpp"
#include "my/sound.hpp"
#include "my/music.hpp"
#include "my/audio.hpp"
#include "my/keycode.hpp"

#endif /* MICRO_YOUKAI_MICROYOUKAI_H */
