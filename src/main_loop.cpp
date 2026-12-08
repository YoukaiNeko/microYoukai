/* ===========================================================================
 * src/main_loop.cpp - 默认游戏主循环
 * =========================================================================== */
#include "my/main_loop.hpp"

#include "my/audio.hpp"
#include "my/camera_view.hpp"
#include "my/input.hpp"
#include "my/renderer.hpp"
#include "my/scene.hpp"
#include "my/stage.hpp"
#include "my/window.hpp"

#include <SDL2/SDL.h>

#include <vector>

namespace my {

namespace {

void syncFocus(Stage& stage) {
    Window& window = stage.window();
    Scene* top = stage.top();
    window.uiDispatcher().setFocus(
        top != nullptr && top->view() != nullptr ? top->view() : nullptr);
}

} /* namespace */

bool runFrame(Stage& stage, double dt) {
    Window& window = stage.window();

    /* 先让上一帧排队的场景切换生效。 */
    stage.apply();

    Input& input = window.input();
    input.beginFrame();
    window.pump();

    for (int i = 0; i < stage.count(); ++i) {
        Scene* scene = stage.at(i);
        if (scene == nullptr) {
            continue;
        }
        scene->update(dt);
        if (scene->active()) {
            scene->flush(dt, input);
            scene->updateCameras(dt);
        }
    }

    window.uiRoot().update();
    if (stage.audio() != nullptr) {
        stage.audio()->update();
    }

    Renderer& renderer = window.renderer();
    if (!renderer.begin(true)) {
        return false;
    }

    bool firstWorld = true;
    for (int i = 0; i < stage.count(); ++i) {
        Scene* scene = stage.at(i);
        if (scene == nullptr) {
            continue;
        }
        const std::vector<CameraView*>& views = scene->views();
        for (std::size_t v = 0; v < views.size(); ++v) {
            CameraView* view = views[v];
            if (view == nullptr || view->world() == nullptr) {
                continue;
            }
            if (!view->beginRender(renderer, firstWorld)) {
                continue;
            }
            (void)view->drawWorld(renderer);
            view->endRender(renderer);
            firstWorld = false;
        }
    }

    (void)renderer.drawUi(window.uiRoot());
    renderer.end();
    window.present();

    stage.apply();
    syncFocus(stage);
    return true;
}

int mainLoop(Stage& stage, int maxFrames) {
    Window& window = stage.window();

    /* 用户可以直接 replace 根场景后调用 mainLoop，不必手动 apply。 */
    stage.apply();

    unsigned long long last = SDL_GetPerformanceCounter();
    const unsigned long long frequency = SDL_GetPerformanceFrequency();
    int frames = 0;

    while (!window.shouldClose()) {
        if (maxFrames > 0 && frames >= maxFrames) {
            break;
        }

        const unsigned long long now = SDL_GetPerformanceCounter();
        double dt = frequency > 0
                        ? static_cast<double>(now - last) /
                              static_cast<double>(frequency)
                        : 0.0;
        last = now;
        if (dt < 0.0) {
            dt = 0.0;
        }
        if (dt > 0.1) {
            dt = 0.1;
        }

        if (!runFrame(stage, dt)) {
            return 1;
        }
        ++frames;
        if (!window.vsync()) {
            SDL_Delay(1);
        }
    }
    return 0;
}

} /* namespace my */
