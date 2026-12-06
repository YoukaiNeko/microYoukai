/* ===========================================================================
 * test/demo/demo_internal.hpp - demo 内部共享状态
 * =========================================================================== */
#ifndef MICRO_YOUKAI_DEMO_INTERNAL_HPP
#define MICRO_YOUKAI_DEMO_INTERNAL_HPP

#include "microYoukai.h"

#include <SDL2/SDL.h>

#include <memory>
#include <string>
#include <vector>

struct DemoApp {
    std::unique_ptr<my::Window> window;
    std::unique_ptr<my::Renderer> renderer;
    std::unique_ptr<my::Audio> audio;
    std::unique_ptr<my::Input> input;
    my::Connection inputConnection;
    std::unique_ptr<my::Stage> stage;

    std::shared_ptr<my::Font> font;
    std::shared_ptr<my::Font> fontBig;
    my::Connection resizeConnection;
    my::Connection escapeConnection;
    std::shared_ptr<my::Sound> click;

    my::Scene* menuScene;
    my::Scene* playScene;
    my::Scene* pauseScene;
    my::Scene* debugScene;

    my::Ui* menuUi;
    my::Ui* hudUi;
    my::Ui* pauseUi;

    my::UiPanel* menuBackdrop;
    my::UiPanel* pauseBackdrop;
    my::UiPanel* pauseDialog;
    my::UiLabel* menuTitle;
    my::UiLabel* menuSubtitle;
    my::UiLabel* hudHelp;
    my::UiLabel* hudStatus;
    my::UiLabel* pauseTitle;
    my::UiLabel* pauseHint;
    my::UiButton* menuStart;
    my::UiButton* menuQuit;
    my::UiButton* hudPause;
    my::UiButton* pauseResume;
    my::UiButton* pauseMenu;
    my::UiButton* pauseQuit;

    my::Camera* camera;
    my::CameraView* view;
    my::World* world;

    std::vector<my::GameObject*> menuOrbs;
    my::GameObject* player;
    std::vector<my::GameObject*> coins;

    int score;
    int playerClicks;
    bool showGrid;
    bool cameraFollowing;
    bool overlayOn;
    bool gamePaused;
    double menuTime;
    unsigned int hudTick;
    unsigned int hudLastScore;
    unsigned int hudLastClicks;
    std::string shotPath;

    unsigned long frameCount;
    double dt;
    double elapsed;
    unsigned long long lastCounter;
    bool stop;
    int frameDelayMs;

    DemoApp();
    ~DemoApp();

    bool create();
    void destroy();

    void layoutUi();
    void refreshHud();
    void update(double delta);
    bool draw();
    bool step();
    bool runFrames(int frames);
    bool shouldClose() const;

    void dispatchWorldEvent(my::Event& ev);
    void syncFocus();

    void startGame();
    void pauseGame();
    void resumeGame();
    void returnToMenu();
    void toggleDebug();
    void resetGame();
    void cameraReset();
    void playClick();
    void quit();

private:
    void bindInput();
    bool loadClickSound();
    void clearScenePointers();
};

const char* demoFindFontPath();
int demoWavBuild(unsigned char* data, int capacity, double seconds,
                 double frequency);

#endif /* MICRO_YOUKAI_DEMO_INTERNAL_HPP */
