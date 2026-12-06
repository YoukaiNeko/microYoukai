/* ===========================================================================
 * test/demo/demo_app.cpp - C++ demo：window + stage + scene-owned UI
 * =========================================================================== */
#include "demo.h"
#include "demo_internal.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace {

const double kWorldW = 12.8;
const double kWorldH = 9.6;

const double kCoinX[5] = {3.0, 5.8, 8.8, 10.5, 6.2};
const double kCoinY[5] = {7.2, 6.0, 7.4, 4.5, 3.5};

bool isPointerEvent(my::EventType type) {
    return type == my::EventType::MouseMove ||
           type == my::EventType::MouseDown ||
           type == my::EventType::MouseUp ||
           type == my::EventType::Wheel;
}

std::string statusText(const DemoApp& app) {
    char buffer[192];
    std::snprintf(buffer, sizeof(buffer),
                  "Score %d/5  |  clicks %d  |  %s%s  |  %s", app.score,
                  app.playerClicks, app.gamePaused ? "PAUSED" : "running",
                  app.overlayOn ? " + debug" : "",
                  app.cameraFollowing ? "follow" : "free camera");
    return std::string(buffer);
}

} /* namespace */

/* ==========================================================================
 * MenuScene
 * ========================================================================== */
class MenuScene : public my::Scene {
public:
    explicit MenuScene(DemoApp& app)
        : my::Scene(*app.window, "demo.menu"), app_(app), startConn_(),
          quitConn_() {
        view()->setEventFn([this](my::CameraView&, my::Event& ev) {
            app_.dispatchWorldEvent(ev);
            return ev.handled();
        });
        buildUi();
        buildWorld();
        camera()->setPosition(kWorldW * 0.5, kWorldH * 0.5);
        camera()->setViewHeight(app_.window->viewHeight());
    }

    ~MenuScene() override { onLeave(); }

    void onEnter() override {
        app_.menuScene = this;
        app_.menuUi = ui();
        app_.layoutUi();
    }

    void onLeave() override {
        if (app_.menuScene == this || app_.menuScene == nullptr) {
            app_.menuScene = nullptr;
            app_.menuUi = nullptr;
            app_.menuBackdrop = nullptr;
            app_.menuTitle = nullptr;
            app_.menuSubtitle = nullptr;
            app_.menuStart = nullptr;
            app_.menuQuit = nullptr;
            app_.menuOrbs.clear();
        }
    }

    void onUpdate(double dt) override {
        app_.menuTime += dt;
        for (std::size_t i = 0; i < app_.menuOrbs.size(); ++i) {
            app_.menuOrbs[i]->setRotation(app_.menuTime * 38.0 +
                                          90.0 * static_cast<double>(i));
        }
        if (app_.input->pressed("confirm")) {
            app_.startGame();
        }
    }

private:
    void buildUi() {
        my::Ui& layer = *ui();
        const double w = static_cast<double>(app_.window->pixelWidth());
        const double h = static_cast<double>(app_.window->pixelHeight());
        app_.menuBackdrop =
            &layer.emplace<my::UiPanel>(0.0, 0.0, w, h, 0.04, 0.06, 0.10,
                                        0.86);
        app_.menuBackdrop->setPickable(true);

        if (app_.fontBig) {
            app_.menuTitle = &layer.emplace<my::UiLabel>(
                app_.fontBig, "microYoukai", 0.0, -92.0);
            app_.menuTitle->setAnchor(0.5, 0.5);
            app_.menuTitle->setColor(0.96, 0.97, 1.0, 1.0);

            app_.menuSubtitle = &layer.emplace<my::UiLabel>(
                app_.font, "C++ API: world -> modal / additive scenes", 0.0,
                -45.0);
            app_.menuSubtitle->setAnchor(0.5, 0.5);
            app_.menuSubtitle->setColor(0.72, 0.80, 0.92, 1.0);
        }

        app_.menuStart = &layer.emplace<my::UiButton>(
            0.0, 45.0, 220.0, 44.0, app_.font, "Start Game", 0.24, 0.56,
            0.82);
        app_.menuStart->setAnchor(0.5, 0.5);
        app_.menuQuit = &layer.emplace<my::UiButton>(
            0.0, 103.0, 220.0, 44.0, app_.font, "Quit", 0.42, 0.44, 0.52);
        app_.menuQuit->setAnchor(0.5, 0.5);

        startConn_ = app_.menuStart->listen(
            my::EventType::MouseUp, 10, [this](my::Event& ev) {
                if (ev.clicked()) {
                    app_.startGame();
                    return true;
                }
                return false;
            });
        quitConn_ = app_.menuQuit->listen(
            my::EventType::MouseUp, 10, [this](my::Event& ev) {
                if (ev.clicked()) {
                    app_.quit();
                    return true;
                }
                return false;
            });
    }

    void buildWorld() {
        static const double colors[3][3] = {
            {0.88, 0.38, 0.30}, {0.30, 0.78, 0.52}, {0.32, 0.56, 0.94}};
        app_.menuOrbs.clear();
        for (int i = 0; i < 3; ++i) {
            my::GameObject& orb = world()->emplace<my::GameObject>(
                "menu.orb", 1.25, 1.25);
            orb.setColor(colors[i][0], colors[i][1], colors[i][2], 0.95);
            orb.setRotation(20.0 * static_cast<double>(i));
            orb.setPosition(2.0 + 4.4 * static_cast<double>(i),
                            7.6 - 0.6 * static_cast<double>(i % 2));
            app_.menuOrbs.push_back(&orb);
        }
    }

    DemoApp& app_;
    my::Connection startConn_;
    my::Connection quitConn_;
};

/* ==========================================================================
 * PlayScene
 * ========================================================================== */
class PlayScene : public my::Scene {
public:
    explicit PlayScene(DemoApp& app)
        : my::Scene(*app.window, "demo.play"), app_(app), player_(nullptr),
          playerConn_(), wheelConn_(), pauseConn_() {
        view()->setEventFn([this](my::CameraView&, my::Event& ev) {
            app_.dispatchWorldEvent(ev);
            return ev.handled();
        });
        buildUi();
        buildWorld();
    }

    ~PlayScene() override { onLeave(); }

    void onEnter() override {
        app_.playScene = this;
        app_.hudUi = ui();
        app_.camera = camera();
        app_.view = view();
        app_.world = world();
        app_.player = player_;
        app_.coins = coins_;
        app_.gamePaused = false;
        app_.resetGame();
        app_.layoutUi();
    }

    void onLeave() override {
        if (app_.playScene == this || app_.playScene == nullptr) {
            app_.playScene = nullptr;
            app_.hudUi = nullptr;
            app_.hudHelp = nullptr;
            app_.hudStatus = nullptr;
            app_.hudPause = nullptr;
            app_.player = nullptr;
            app_.camera = nullptr;
            app_.view = nullptr;
            app_.world = nullptr;
            app_.coins.clear();
        }
    }

    void onPause() override {
        app_.gamePaused = true;
        app_.refreshHud();
    }

    void onResume() override {
        app_.gamePaused = false;
        app_.refreshHud();
    }

    void onUpdate(double dt) override {
        if (app_.player == nullptr) {
            return;
        }
        if (app_.input->pressed("pause")) {
            app_.pauseGame();
            return;
        }
        if (app_.input->pressed("debug")) {
            app_.toggleDebug();
        }
        if (app_.input->pressed("reset")) {
            app_.resetGame();
        }
        if (app_.input->pressed("camera_reset")) {
            app_.cameraReset();
        }
        if (app_.input->pressed("follow")) {
            if (app_.cameraFollowing) {
                app_.camera->clearFollow();
                app_.cameraFollowing = false;
            } else {
                app_.camera->follow(app_.player, 5.0);
                app_.cameraFollowing = true;
            }
        }

        const double zoomAxis = app_.input->axis("camera_zoom");
        const double yawAxis = app_.input->axis("camera_yaw");
        if (zoomAxis != 0.0) {
            app_.camera->zoomBy(std::exp(zoomAxis * dt * 2.0));
        }
        if (yawAxis != 0.0) {
            app_.camera->setRotation(app_.camera->worldRotation() +
                                     yawAxis * dt * 45.0);
        }

        const double ax = app_.input->axis("move_x");
        const double ay = app_.input->axis("move_y");
        if (ax != 0.0 || ay != 0.0) {
            double px = app_.player->worldX() + ax * 4.5 * dt;
            double py = app_.player->worldY() + ay * 4.5 * dt;
            const double half = 0.6;
            if (px < half) px = half;
            if (px > kWorldW - half) px = kWorldW - half;
            if (py < half) py = half;
            if (py > kWorldH - half) py = kWorldH - half;
            app_.player->setPosition(px, py);
        }

        collectCoins();
        app_.refreshHud();
    }

    void resetGame() {
        app_.resetGame();
    }

private:
    void buildUi() {
        my::Ui& layer = *ui();
        app_.hudUi = &layer;
        if (app_.font) {
            app_.hudHelp = &layer.emplace<my::UiLabel>(
                app_.font,
                "WASD move | ESC pause | F3 debug | C follow | R reset",
                12.0, 10.0);
            app_.hudHelp->setColor(0.82, 0.88, 0.96, 1.0);
            app_.hudStatus =
                &layer.emplace<my::UiLabel>(app_.font, "Score 0/5", 12.0,
                                            34.0);
            app_.hudStatus->setColor(0.98, 0.84, 0.42, 1.0);
        }
        app_.hudPause = &layer.emplace<my::UiButton>(
            -12.0, 10.0, 110.0, 34.0, app_.font, "Pause", 0.36, 0.42, 0.56);
        app_.hudPause->setAnchor(1.0, 0.0);
        pauseConn_ = app_.hudPause->listen(
            my::EventType::MouseUp, 10, [this](my::Event& ev) {
                if (ev.clicked()) {
                    app_.pauseGame();
                    return true;
                }
                return false;
            });
    }

    void buildWorld() {
        world()->setColor(0.0, 0.0, 0.0, 0.0);
        camera()->setPosition(kWorldW * 0.5, kWorldH * 0.5);
        camera()->setViewHeight(app_.window->viewHeight());

        SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(
            0, 64, 64, 32, SDL_PIXELFORMAT_RGBA32);
        if (surface != nullptr) {
            SDL_LockSurface(surface);
            for (int y = 0; y < 64; ++y) {
                Uint32* row = reinterpret_cast<Uint32*>(
                    static_cast<Uint8*>(surface->pixels) +
                    static_cast<std::size_t>(y) * surface->pitch);
                for (int x = 0; x < 64; ++x) {
                    const int checker = ((x / 8) + (y / 8)) & 1;
                    Uint8 v = checker ? 220u : 78u;
                    Uint8 r = v;
                    Uint8 g = v;
                    Uint8 b = v;
                    if (x < 16 && y < 16) {
                        r = 236u;
                        g = 84u;
                        b = 64u;
                    }
                    row[x] = SDL_MapRGBA(surface->format, r, g, b, 255u);
                }
            }
            SDL_UnlockSurface(surface);
        }

        player_ = &world()->emplace<my::GameObject>("player", 1.2, 1.2);
        if (surface != nullptr) {
            std::shared_ptr<my::Texture> texture =
                my::Texture::fromSurface(surface);
            SDL_FreeSurface(surface);
            if (texture) {
                player_->setTexture(texture);
            }
        }
        player_->setColor(1.0, 1.0, 1.0, 1.0);
        playerConn_ = player_->listen(
            my::eventMask(my::EventType::MouseEnter) |
                my::eventMask(my::EventType::MouseLeave) |
                my::eventMask(my::EventType::MouseDown),
            10, [this](my::Event& ev) {
                if (ev.type == my::EventType::MouseDown && ev.button == 1) {
                    ++app_.playerClicks;
                    app_.player->setColor(0.98, 0.74, 0.28, 1.0);
                    return true;
                }
                if (ev.type == my::EventType::MouseEnter) {
                    app_.player->setAlpha(0.82);
                    return true;
                }
                if (ev.type == my::EventType::MouseLeave) {
                    app_.player->setAlpha(1.0);
                    return true;
                }
                return false;
            });

        coins_.clear();
        for (int i = 0; i < 5; ++i) {
            my::GameObject& coin =
                world()->emplace<my::GameObject>("coin", 0.55, 0.55);
            coin.setColor(0.98, 0.78, 0.24, 1.0);
            coin.setPosition(kCoinX[i], kCoinY[i]);
            coins_.push_back(&coin);
        }

        wheelConn_ = listen(my::EventType::Wheel, 20,
                            [this](my::Event& ev) {
                                if (ev.wheelY == 0.0) {
                                    return false;
                                }
                                app_.camera->zoomBy(
                                    std::pow(1.15, ev.wheelY));
                                return true;
                            });
    }

    void collectCoins() {
        if (app_.player == nullptr) {
            return;
        }
        const double px = app_.player->worldX();
        const double py = app_.player->worldY();
        for (std::size_t i = 0; i < app_.coins.size(); ++i) {
            my::GameObject* coin = app_.coins[i];
            if (!coin->visible()) {
                continue;
            }
            if (std::fabs(coin->worldX() - px) < 0.78 &&
                std::fabs(coin->worldY() - py) < 0.78) {
                coin->setVisible(false);
                ++app_.score;
            }
        }
    }

    DemoApp& app_;
    my::GameObject* player_;
    std::vector<my::GameObject*> coins_;
    my::Connection playerConn_;
    my::Connection wheelConn_;
    my::Connection pauseConn_;
};

/* ==========================================================================
 * PauseScene
 * ========================================================================== */
class PauseScene : public my::Scene {
public:
    explicit PauseScene(DemoApp& app)
        : my::Scene(*app.window, "demo.pause", true), app_(app),
          resumeConn_(), menuConn_(), quitConn_() {
        buildUi();
    }

    ~PauseScene() override { onLeave(); }

    void onEnter() override {
        app_.pauseScene = this;
        app_.pauseUi = ui();
        app_.gamePaused = true;
        app_.layoutUi();
        app_.refreshHud();
    }

    void onLeave() override {
        if (app_.pauseScene == this || app_.pauseScene == nullptr) {
            app_.pauseScene = nullptr;
            app_.pauseUi = nullptr;
            app_.pauseBackdrop = nullptr;
            app_.pauseDialog = nullptr;
            app_.pauseTitle = nullptr;
            app_.pauseHint = nullptr;
            app_.pauseResume = nullptr;
            app_.pauseMenu = nullptr;
            app_.pauseQuit = nullptr;
        }
        app_.gamePaused = false;
    }

    void onUpdate(double dt) override {
        (void)dt;
        if (app_.input->pressed("pause")) {
            app_.resumeGame();
        }
    }

private:
    void buildUi() {
        my::Ui& layer = *ui();
        const double w = static_cast<double>(app_.window->pixelWidth());
        const double h = static_cast<double>(app_.window->pixelHeight());

        app_.pauseBackdrop = &layer.emplace<my::UiPanel>(
            0.0, 0.0, w, h, 0.01, 0.02, 0.04, 0.62);
        app_.pauseBackdrop->setPickable(true);

        app_.pauseDialog = &layer.emplace<my::UiPanel>(
            0.0, 0.0, 380.0, 280.0, 0.10, 0.12, 0.17, 0.97);
        app_.pauseDialog->setAnchor(0.5, 0.5);
        app_.pauseDialog->setZ(0.0);

        if (app_.fontBig) {
            app_.pauseTitle = &layer.emplace<my::UiLabel>(
                app_.fontBig, "Paused", 0.0, -95.0);
            app_.pauseTitle->setAnchor(0.5, 0.5);
            app_.pauseTitle->setColor(0.96, 0.97, 1.0, 1.0);
        }
        if (app_.font) {
            app_.pauseHint = &layer.emplace<my::UiLabel>(
                app_.font, "modal scene: world frozen and input-blocked", 0.0,
                -50.0);
            app_.pauseHint->setAnchor(0.5, 0.5);
            app_.pauseHint->setColor(0.72, 0.80, 0.92, 1.0);
        }

        app_.pauseResume = &layer.emplace<my::UiButton>(
            0.0, 10.0, 200.0, 40.0, app_.font, "Resume", 0.24, 0.56, 0.82);
        app_.pauseMenu = &layer.emplace<my::UiButton>(
            0.0, 62.0, 200.0, 40.0, app_.font, "Main Menu", 0.34, 0.44,
            0.62);
        app_.pauseQuit = &layer.emplace<my::UiButton>(
            0.0, 114.0, 200.0, 40.0, app_.font, "Quit", 0.42, 0.44, 0.52);
        app_.pauseResume->setAnchor(0.5, 0.5);
        app_.pauseMenu->setAnchor(0.5, 0.5);
        app_.pauseQuit->setAnchor(0.5, 0.5);

        resumeConn_ = app_.pauseResume->listen(
            my::EventType::MouseUp, 10, [this](my::Event& ev) {
                if (ev.clicked()) {
                    app_.resumeGame();
                    return true;
                }
                return false;
            });
        menuConn_ = app_.pauseMenu->listen(
            my::EventType::MouseUp, 10, [this](my::Event& ev) {
                if (ev.clicked()) {
                    app_.returnToMenu();
                    return true;
                }
                return false;
            });
        quitConn_ = app_.pauseQuit->listen(
            my::EventType::MouseUp, 10, [this](my::Event& ev) {
                if (ev.clicked()) {
                    app_.quit();
                    return true;
                }
                return false;
            });
    }

    DemoApp& app_;
    my::Connection resumeConn_;
    my::Connection menuConn_;
    my::Connection quitConn_;
};

/* ==========================================================================
 * DebugScene
 * ========================================================================== */
class DebugScene : public my::Scene {
public:
    explicit DebugScene(DemoApp& app)
        : my::Scene(*app.window, "demo.debug"), app_(app), marker_(nullptr) {
        view()->setEventFn([this](my::CameraView&, my::Event& ev) {
            app_.dispatchWorldEvent(ev);
            return ev.handled();
        });
        marker_ = &world()->emplace<my::GameObject>("debug.marker", 1.8, 1.8);
        marker_->setColor(0.28, 0.94, 0.82, 0.22);
        marker_->setPickable(false);
        if (app_.player != nullptr) {
            marker_->setPosition(app_.player->worldX(),
                                 app_.player->worldY());
        }
    }

    ~DebugScene() override { onLeave(); }

    void onEnter() override {
        app_.debugScene = this;
        app_.overlayOn = true;
        app_.refreshHud();
    }

    void onLeave() override {
        if (app_.debugScene == this || app_.debugScene == nullptr) {
            app_.debugScene = nullptr;
        }
        app_.overlayOn = false;
        app_.refreshHud();
    }

    void onUpdate(double dt) override {
        if (marker_ != nullptr && app_.player != nullptr) {
            marker_->setPosition(app_.player->worldX(),
                                 app_.player->worldY());
            marker_->setRotation(marker_->worldRotation() + dt * 120.0);
        }
        if (app_.player == nullptr || app_.camera == nullptr) {
            return;
        }
        camera()->setPosition(app_.camera->worldX(), app_.camera->worldY());
        camera()->setRotation(app_.camera->worldRotation());
        camera()->setViewHeight(app_.camera->viewHeight());
    }

private:
    DemoApp& app_;
    my::GameObject* marker_;
};

/* ==========================================================================
 * DemoApp
 * ========================================================================== */
DemoApp::DemoApp()
    : window(), renderer(), audio(), input(), inputConnection(), stage(),
      font(), fontBig(), resizeConnection(), escapeConnection(), click(),
      menuScene(nullptr), playScene(nullptr), pauseScene(nullptr),
      debugScene(nullptr), menuUi(nullptr), hudUi(nullptr), pauseUi(nullptr),
      menuBackdrop(nullptr), pauseBackdrop(nullptr), pauseDialog(nullptr),
      menuTitle(nullptr), menuSubtitle(nullptr), hudHelp(nullptr),
      hudStatus(nullptr), pauseTitle(nullptr), pauseHint(nullptr),
      menuStart(nullptr), menuQuit(nullptr), hudPause(nullptr),
      pauseResume(nullptr), pauseMenu(nullptr), pauseQuit(nullptr),
      camera(nullptr), view(nullptr), world(nullptr), menuOrbs(), player(nullptr),
      coins(), score(0), playerClicks(0), showGrid(true),
      cameraFollowing(false), overlayOn(false), gamePaused(false),
      menuTime(0.0), hudTick(0u), hudLastScore(0u), hudLastClicks(0u),
      shotPath(), frameCount(0), dt(0.0), elapsed(0.0), lastCounter(0),
      stop(false), frameDelayMs(1) {}

DemoApp::~DemoApp() {
    destroy();
}

void DemoApp::destroy() {
    inputConnection.disconnect();
    resizeConnection.disconnect();
    escapeConnection.disconnect();
    stage.reset();
    click.reset();
    audio.reset();
    fontBig.reset();
    font.reset();
    input.reset();
    renderer.reset();
    window.reset();
    clearScenePointers();
}

void DemoApp::clearScenePointers() {
    menuScene = nullptr;
    playScene = nullptr;
    pauseScene = nullptr;
    debugScene = nullptr;
    menuUi = nullptr;
    hudUi = nullptr;
    pauseUi = nullptr;
    menuBackdrop = nullptr;
    pauseBackdrop = nullptr;
    pauseDialog = nullptr;
    menuTitle = nullptr;
    menuSubtitle = nullptr;
    hudHelp = nullptr;
    hudStatus = nullptr;
    pauseTitle = nullptr;
    pauseHint = nullptr;
    menuStart = nullptr;
    menuQuit = nullptr;
    hudPause = nullptr;
    pauseResume = nullptr;
    pauseMenu = nullptr;
    pauseQuit = nullptr;
    camera = nullptr;
    view = nullptr;
    world = nullptr;
    player = nullptr;
    menuOrbs.clear();
    coins.clear();
}

bool DemoApp::create() {
    window = my::Window::create(
        std::string("microYoukai ") + MY_VERSION_STRING +
            " C++ stage/scene demo",
        DEMO_WINDOW_W, DEMO_WINDOW_H);
    if (!window) {
        std::printf("[demo] window: %s\n", SDL_GetError());
        return false;
    }
    frameDelayMs = window->vsync() ? 0 : 1;

    renderer = my::Renderer::create(*window);
    if (!renderer) {
        std::printf("[demo] renderer: %s\n", SDL_GetError());
        return false;
    }
    audio = my::Audio::create();
    input.reset(new my::Input());
    stage.reset(new my::Stage(*window));
    if (!audio || !input || !stage) {
        std::printf("[demo] subsystem allocation failed\n");
        return false;
    }
    inputConnection = input->attach(window->uiDispatcher());
    bindInput();

    const char* fontPath = demoFindFontPath();
    if (fontPath != nullptr) {
        font = my::Font::load(fontPath, 16);
        fontBig = my::Font::load(fontPath, 34);
    }
    if (!font) {
        std::printf("[demo] no usable system font; UI text disabled (%s)\n",
                    SDL_GetError());
    }

    if (!loadClickSound()) {
        std::printf("[demo] click sound unavailable: %s\n",
                    audio->error().c_str());
    }

    resizeConnection = window->listen(
        my::EventType::Resize, 0, [this](my::Event&) {
            layoutUi();
            return false;
        });
    escapeConnection = window->listen(
        my::EventType::KeyDown, 500, [this](my::Event& ev) {
            if (ev.key != SDLK_ESCAPE) {
                return false;
            }
            if (pauseScene != nullptr) {
                resumeGame();
            } else if (playScene != nullptr) {
                pauseGame();
            } else {
                quit();
            }
            return true;
        });

    std::unique_ptr<MenuScene> menu(new MenuScene(*this));
    if (!stage->replace(std::move(menu))) {
        std::printf("[demo] cannot queue the menu scene\n");
        return false;
    }
    stage->apply();
    if (menuScene == nullptr) {
        std::printf("[demo] menu scene did not enter\n");
        return false;
    }
    lastCounter = SDL_GetPerformanceCounter();
    layoutUi();
    syncFocus();
    return true;
}

void DemoApp::bindInput() {
    input->bindKeyPair("move_x", SDLK_a, SDLK_d);
    input->bindKeyPair("move_x", SDLK_LEFT, SDLK_RIGHT);
    input->bindKeyPair("move_y", SDLK_s, SDLK_w);
    input->bindKeyPair("move_y", SDLK_DOWN, SDLK_UP);
    input->bindKey("pause", SDLK_ESCAPE);
    input->bindKey("debug", SDLK_F3);
    input->bindKey("reset", SDLK_r);
    input->bindKey("follow", SDLK_c);
    input->bindKey("camera_reset", SDLK_z);
    input->bindKeyPair("camera_zoom", SDLK_MINUS, SDLK_EQUALS);
    input->bindKeyPair("camera_yaw", SDLK_q, SDLK_e);
    input->bindKey("confirm", SDLK_RETURN);
    input->bindKey("confirm", SDLK_SPACE);
    input->bindGamepadAxis("move_x", SDL_CONTROLLER_AXIS_LEFTX, false);
    input->bindGamepadAxis("move_y", SDL_CONTROLLER_AXIS_LEFTY, true);
    input->bindGamepadButton("reset", SDL_CONTROLLER_BUTTON_Y);
    input->bindGamepadButton("pause", SDL_CONTROLLER_BUTTON_START);
}

bool DemoApp::loadClickSound() {
    if (!audio || !audio->available()) {
        return false;
    }
    static unsigned char wav[65536];
    const int bytes = demoWavBuild(wav, static_cast<int>(sizeof(wav)), 0.18,
                                   880.0);
    if (bytes <= 0) {
        return false;
    }
    SDL_RWops* rw = SDL_RWFromConstMem(wav, bytes);
    if (rw == nullptr) {
        return false;
    }
    click = audio->loadSound(rw, true);
    return static_cast<bool>(click);
}

void DemoApp::playClick() {
    if (click && audio && audio->available()) {
        (void)audio->play(click, 0, 0.35f);
    }
}

void DemoApp::layoutUi() {
    if (!window) {
        return;
    }
    const double w = static_cast<double>(window->pixelWidth());
    const double h = static_cast<double>(window->pixelHeight());
    if (menuBackdrop != nullptr) {
        menuBackdrop->setRect(0.0, 0.0, w, h);
    }
    if (pauseBackdrop != nullptr) {
        pauseBackdrop->setRect(0.0, 0.0, w, h);
    }
    window->uiRoot().update();
}

void DemoApp::refreshHud() {
    if (hudStatus == nullptr) {
        return;
    }
    const std::string text = statusText(*this);
    if (hudStatus->string() != text) {
        (void)hudStatus->setText(text);
    }
}

void DemoApp::update(double delta) {
    if (!stage) {
        return;
    }
    for (int i = 0; i < stage->count(); ++i) {
        my::Scene* scene = stage->at(i);
        if (scene == nullptr) {
            continue;
        }
        scene->update(delta);
        if (scene->active()) {
            scene->flush(delta, *input);
            scene->updateCameras(delta);
        }
    }
}

bool DemoApp::draw() {
    if (!window || !renderer) {
        return false;
    }
    window->uiRoot().update();
    if (!renderer->begin(true)) {
        return false;
    }

    bool firstWorld = true;
    for (int i = 0; i < stage->count(); ++i) {
        my::Scene* scene = stage->at(i);
        if (scene == nullptr) {
            continue;
        }
        const std::vector<my::CameraView*>& views = scene->views();
        for (std::size_t v = 0; v < views.size(); ++v) {
            my::CameraView* sceneView = views[v];
            if (sceneView == nullptr || sceneView->world() == nullptr) {
                continue;
            }
            if (!sceneView->beginRender(*renderer, firstWorld)) {
                continue;
            }
            if (firstWorld && showGrid) {
                sceneView->drawGrid(*renderer, 1.0, 0.18, 0.20, 0.24, 1.0);
                sceneView->drawAxes(*renderer);
            }
            (void)sceneView->drawWorld(*renderer);
            sceneView->endRender(*renderer);
            firstWorld = false;
        }
    }

    (void)renderer->drawUi(window->uiRoot());
    renderer->end();
    return true;
}

bool DemoApp::step() {
    if (!window || !stage || !input) {
        return false;
    }
    if (shouldClose()) {
        return true;
    }

    input->beginFrame();
    window->pump();

    const unsigned long long now = SDL_GetPerformanceCounter();
    const unsigned long long frequency = SDL_GetPerformanceFrequency();
    dt = frequency > 0
             ? static_cast<double>(now - lastCounter) /
                   static_cast<double>(frequency)
             : 0.0;
    lastCounter = now;
    if (dt < 0.0) dt = 0.0;
    if (dt > 0.1) dt = 0.1;
    elapsed += dt;

    update(dt);
    if (audio) {
        audio->update();
    }

    if (!draw()) {
        return false;
    }
    if (!shotPath.empty() && frameCount == 0) {
        if (renderer->screenshot(shotPath)) {
            std::printf("[demo] screenshot: %s\n", shotPath.c_str());
        } else {
            std::printf("[demo] screenshot failed: %s\n", SDL_GetError());
        }
        shotPath.clear();
    }
    window->present();
    ++frameCount;

    stage->apply();
    syncFocus();
    if (frameDelayMs > 0) {
        SDL_Delay(static_cast<Uint32>(frameDelayMs));
    }
    return true;
}

bool DemoApp::runFrames(int frames) {
    const unsigned long start = frameCount;
    while (!shouldClose()) {
        if (frames > 0 &&
            static_cast<int>(frameCount - start) >= frames) {
            break;
        }
        if (!step()) {
            return false;
        }
    }
    return true;
}

bool DemoApp::shouldClose() const {
    return stop || !window || window->shouldClose();
}

void DemoApp::dispatchWorldEvent(my::Event& ev) {
    if (!stage) {
        return;
    }
    if (ev.type == my::EventType::MouseLeave ||
        ev.type == my::EventType::WindowLeave ||
        ev.type == my::EventType::FocusOut) {
        for (int i = 0; i < stage->count(); ++i) {
            my::Scene* scene = stage->at(i);
            if (scene != nullptr) {
                scene->dispatcher().clearPointer();
            }
        }
        return;
    }

    int modal = -1;
    for (int i = stage->count() - 1; i >= 0; --i) {
        my::Scene* scene = stage->at(i);
        if (scene != nullptr && scene->mode() == my::SceneMode::Modal) {
            modal = i;
            break;
        }
    }

    for (int i = stage->count() - 1; i >= 0; --i) {
        if (i < modal) {
            break;
        }
        my::Scene* scene = stage->at(i);
        if (scene == nullptr || !scene->entered()) {
            continue;
        }
        my::Event copy = ev;
        if (isPointerEvent(ev.type) && ev.hasPixel()) {
            my::CameraView* targetView = nullptr;
            const std::vector<my::CameraView*>& views = scene->views();
            for (std::size_t v = views.size(); v > 0; --v) {
                my::CameraView* candidate = views[v - 1];
                if (candidate != nullptr &&
                    candidate->contains(ev.px, ev.py)) {
                    targetView = candidate;
                    break;
                }
            }
            if (targetView == nullptr) {
                targetView = scene->view();
            }
            if (targetView != nullptr) {
                targetView->pixelToWorld(ev.px, ev.py, &copy.wx, &copy.wy);
            }
        }
        if (scene->dispatch(copy)) {
            ev.flags |= my::EventHandled;
            return;
        }
    }
}

void DemoApp::syncFocus() {
    if (!window || !stage) {
        return;
    }
    my::Scene* top = stage->top();
    if (top != nullptr && top->view() != nullptr) {
        window->uiDispatcher().setFocus(top->view());
    } else {
        window->uiDispatcher().setFocus(nullptr);
    }
}

void DemoApp::startGame() {
    if (playScene != nullptr || !stage) {
        return;
    }
    std::unique_ptr<PlayScene> play(new PlayScene(*this));
    playScene = play.get();
    if (!stage->replace(std::move(play))) {
        playScene = nullptr;
        return;
    }
    playClick();
}

void DemoApp::pauseGame() {
    if (pauseScene != nullptr || playScene == nullptr || !stage) {
        return;
    }
    std::unique_ptr<PauseScene> pause(new PauseScene(*this));
    pauseScene = pause.get();
    if (!stage->push(std::move(pause), my::SceneMode::Modal)) {
        pauseScene = nullptr;
        return;
    }
    playClick();
}

void DemoApp::resumeGame() {
    if (pauseScene == nullptr || !stage) {
        return;
    }
    if (stage->pop()) {
        playClick();
    }
}

void DemoApp::returnToMenu() {
    if (menuScene != nullptr || !stage) {
        return;
    }
    std::unique_ptr<MenuScene> menu(new MenuScene(*this));
    menuScene = menu.get();
    if (!stage->replace(std::move(menu))) {
        menuScene = nullptr;
        return;
    }
    playClick();
}

void DemoApp::toggleDebug() {
    if (!stage) {
        return;
    }
    if (debugScene != nullptr) {
        (void)stage->pop();
        return;
    }
    std::unique_ptr<DebugScene> debug(new DebugScene(*this));
    debugScene = debug.get();
    if (!stage->push(std::move(debug), my::SceneMode::Additive)) {
        debugScene = nullptr;
        return;
    }
    playClick();
}

void DemoApp::resetGame() {
    if (player == nullptr) {
        return;
    }
    player->setPosition(6.4, 2.4);
    player->setScale(1.0, 1.0);
    player->setColor(1.0, 1.0, 1.0, 1.0);
    for (std::size_t i = 0; i < coins.size(); ++i) {
        coins[i]->setPosition(kCoinX[i], kCoinY[i]);
        coins[i]->setVisible(true);
        coins[i]->setRotation(15.0 * static_cast<double>(i));
    }
    score = 0;
    playerClicks = 0;
    hudTick = 0;
    cameraReset();
    refreshHud();
}

void DemoApp::cameraReset() {
    if (camera == nullptr || !window) {
        return;
    }
    camera->clearFollow();
    camera->setPosition(kWorldW * 0.5, kWorldH * 0.5);
    camera->setRotation(0.0);
    camera->setViewHeight(window->viewHeight());
    cameraFollowing = false;
}

void DemoApp::quit() {
    stop = true;
    if (window) {
        window->requestClose();
    }
}

/* ==========================================================================
 * 运行入口
 * ========================================================================== */
int run_demo(int frames, const char* shotPath, const char* scene) {
    DemoApp app;
    if (!app.create()) {
        const char* detail = SDL_GetError();
        std::printf("[demo] initialization failed: %s\n", detail);
        char message[512];
        std::snprintf(message, sizeof(message), "初始化失败\n\n%s", detail);
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "microYoukai",
                                 message, nullptr);
        return 1;
    }
    if (shotPath != nullptr) {
        app.shotPath = shotPath;
    }
    if (scene != nullptr && std::strcmp(scene, "menu") != 0) {
        app.startGame();
        app.stage->apply();
        if (std::strcmp(scene, "pause") == 0) {
            app.pauseGame();
            app.stage->apply();
        } else if (std::strcmp(scene, "debug") == 0) {
            app.toggleDebug();
            app.stage->apply();
        }
        app.syncFocus();
    }

    std::printf("=== microYoukai %s C++ stage demo ===\n", MY_VERSION_STRING);
    std::printf("  version: %s (%#06x)\n", my::versionString(),
                my::versionNumber());
    std::printf("  GL     : %s\n", app.renderer->glVersion());
    std::printf("  device : %s\n", app.renderer->glRenderer());
    std::printf("  MSAA   : %d samples, vsync %s\n",
                app.window->msaaSamples(),
                app.window->vsync() ? "on" : "off");
    if (app.audio->available()) {
        std::printf("  audio  : %d Hz, %d ch, %d voices\n",
                    app.audio->frequency(), app.audio->channels(),
                    app.audio->channelCount());
    } else {
        std::printf("  audio  : silent fallback (%s)\n",
                    app.audio->error().c_str());
    }
    std::printf("  gamepads : %d", app.window->gamepadCount());
    for (int i = 0; i < app.window->gamepadCount(); ++i) {
        const std::string name = app.window->gamepadName(i);
        if (!name.empty()) {
            std::printf(" [%d] %s", i, name.c_str());
        }
    }
    std::printf("\n");
    std::printf("  scenes : menu(root) -> play -> modal pause / additive debug\n");
    std::printf("--- controls ---\n");
    std::printf("  Enter / Start Game       : enter the world scene\n");
    std::printf("  WASD / arrows / left stick : move\n");
    std::printf("  ESC / gamepad Start      : pause modal\n");
    std::printf("  F3                       : toggle additive debug scene\n");
    std::printf("  C / Z                    : camera follow / reset\n");
    std::printf("  +/- / wheel              : camera zoom\n");
    std::printf("  Q / E                    : camera yaw\n");
    std::printf("  R / gamepad Y            : reset world\n");
    std::printf("----------------\n");

    const bool ok = app.runFrames(frames);

    std::printf("[demo] frames=%lu, scenes=%d, updates(menu=%lu play=%lu "
                "pause=%lu debug=%lu)\n",
                app.frameCount, app.stage ? app.stage->count() : 0,
                app.menuScene ? app.menuScene->updateCount() : 0,
                app.playScene ? app.playScene->updateCount() : 0,
                app.pauseScene ? app.pauseScene->updateCount() : 0,
                app.debugScene ? app.debugScene->updateCount() : 0);
    std::printf("[demo] score=%d, clicks=%d, overlay=%s, paused=%s\n",
                app.score, app.playerClicks, app.overlayOn ? "on" : "off",
                app.gamePaused ? "yes" : "no");
    return ok ? 0 : 1;
}
