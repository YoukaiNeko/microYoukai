/* ===========================================================================
 * test/demo/demo_autotest.cpp - C++ 对象/UI/场景栈自动测试
 * =========================================================================== */
#include "demo.h"
#include "demo_internal.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>

namespace {

int gChecks = 0;
int gFailures = 0;

void check(bool condition, const char* message) {
    ++gChecks;
    if (!condition) {
        ++gFailures;
        std::printf("[FAIL] %s\n", message);
    }
}

void pumpUi(DemoApp& app) {
    app.window->uiRoot().update();
}

bool clickUi(DemoApp& app, my::UiNode& node) {
    pumpUi(app);
    const double px = node.px() + node.pw() * 0.5;
    const double py = node.py() + node.ph() * 0.5;

    my::Event down;
    down.type = my::EventType::MouseDown;
    down.button = 1;
    down.px = px;
    down.py = py;
    down.flags = my::EventHasPixel;
    (void)app.window->uiDispatcher().dispatchNow(down);

    my::Event up;
    up.type = my::EventType::MouseUp;
    up.button = 1;
    up.px = px;
    up.py = py;
    up.flags = my::EventHasPixel;
    return app.window->uiDispatcher().dispatchNow(up);
}

bool worldClick(DemoApp& app, my::GameObject& object) {
    my::Event ev;
    ev.type = my::EventType::MouseDown;
    ev.button = 1;
    ev.wx = object.worldX();
    ev.wy = object.worldY();
    app.dispatchWorldEvent(ev);
    return ev.handled();
}

void pressEscape(DemoApp& app) {
    my::Event ev;
    ev.type = my::EventType::KeyDown;
    ev.key = SDLK_ESCAPE;
    ev.pressed = 1;
    (void)app.window->uiDispatcher().dispatchNow(ev);
    /* ESC 是 Input 动作，不再由 Window 的 KeyDown 监听器直接处理；
     * 派发后让场景 onUpdate 轮询到 pressed("pause")。 */
    app.update(0.016);
}

struct ProbeEvent {
    int value;

    ProbeEvent() : value(0) {}
    explicit ProbeEvent(int v) : value(v) {}
};

class FlushProbe : public my::GameObject {
public:
    explicit FlushProbe(std::string name = "probe.flush")
        : my::GameObject(std::move(name), 0.0, 0.0),
          flushes(0),
          hp(100.0),
          observedHp(0.0),
          observedAxis(0.0),
          observedInput(false) {}

    void onFlush(double dt, my::EventBus& events) override {
        (void)dt;
        (void)events;
        ++flushes;
        observedHp = hp;
        observedInput = input() != nullptr;
        if (input() != nullptr) {
            observedAxis = input()->axis("probe_left");
        }
    }

    int flushes;
    double hp;
    double observedHp;
    double observedAxis;
    bool observedInput;
};

void testFlushAndEvents() {
    my::World world("flush.world");
    FlushProbe& probe = world.emplace<FlushProbe>("flush.probe");
    probe.hp = 42.0;

    my::Input input;
    input.bindKey("probe_left", SDLK_j);
    my::EventBus bus;
    world.bindInput(&input);
    world.flush(0.016, bus);
    check(probe.flushes == 1, "world flush calls onFlush once");
    check(probe.observedHp == 42.0,
          "onFlush reads the instance's own field directly");
    check(probe.observedInput,
          "every world node receives the shared input service");

    probe.setEnabled(false);
    world.flush(0.016, bus);
    check(probe.flushes == 1, "disabled node skips onFlush");
    probe.setEnabled(true);

    int seen = 0;
    my::Connection connection = bus.on<ProbeEvent>(
        [&seen](const ProbeEvent& ev) { seen = ev.value; });
    bus.emit(ProbeEvent(7));
    check(seen == 7, "typed event bus delivers a custom event");
    connection.disconnect();
    bus.emit(ProbeEvent(9));
    check(seen == 7, "disconnected event subscriber is not called");

    my::Connection first = bus.on<ProbeEvent>(
        [&seen](const ProbeEvent& ev) { seen += ev.value; });
    my::Connection second = bus.on<ProbeEvent>(
        [&seen](const ProbeEvent& ev) { seen += ev.value * 10; });
    bus.emit(ProbeEvent(2));
    check(seen == 7 + 2 + 20, "multiple event subscribers run");
    bus.clear();
    check(!first.connected() && !second.connected(),
          "clear disconnects event subscribers safely");

    my::Connection survivor;
    {
        my::EventBus temporary;
        survivor = temporary.on<ProbeEvent>(
            [](const ProbeEvent&) {});
    }
    check(!survivor.connected(),
          "event connection can outlive its event bus");
}

void testEventTargetCore() {
    my::World world("probe.world");
    check(!world.pickable(), "world root is not pickable");
    check(world.width() == 0.0 && world.height() == 0.0,
          "world root has zero size");

    my::GameObject& parent = world.emplace<my::GameObject>("parent", 2.0, 2.0);
    parent.setPosition(2.0, 3.0);
    parent.setZ(2.0);
    check(parent.worldX() == 2.0 && parent.worldY() == 3.0,
          "world transform composes");
    check(parent.worldZ() == 2.0, "world z composes");

    my::Camera camera("probe.camera");
    my::Mat2x3 identity;
    camera.viewMatrix(&identity);
    check(identity.a == 1.0 && identity.d == 1.0 && identity.e == 0.0,
          "camera view matrix starts as identity");
    double vx = 0.0;
    double vy = 0.0;
    double wx = 0.0;
    double wy = 0.0;
    camera.worldToView(1.5, -2.0, &vx, &vy);
    camera.viewToWorld(vx, vy, &wx, &wy);
    check(std::fabs(wx - 1.5) < 1e-9 && std::fabs(wy + 2.0) < 1e-9,
          "camera world/view roundtrip");

    my::UiNode probeNode("probe.node");
    probeNode.setRect(10.0, 20.0, 30.0, 40.0);
    check(probeNode.contains(10.0, 20.0) &&
              probeNode.contains(40.0, 60.0) &&
              !probeNode.contains(9.0, 20.0),
          "UI node rectangle hit test");

    check(world.children().size() == 1, "world owns one child");
    check(parent.parentGameObject() == &world, "parent pointer is linked");
    check(parent.worldX() == 2.0 && parent.worldY() == 3.0,
          "world transform composes");

    my::GameObject& child = parent.emplace<my::GameObject>("child", 1.0, 1.0);
    child.setPosition(1.0, 0.0);
    check(child.parentGameObject() == &parent, "child parent is linked");
    check(std::fabs(child.worldX() - 3.0) < 1e-9,
          "child world position composes");
    check(child.contains(3.0, 3.0), "child contains its world center");
    check(!child.contains(20.0, 20.0), "child rejects far point");

    std::unique_ptr<my::GameObject> detached = parent.detachChild(child);
    check(detached != nullptr && detached->parentGameObject() == nullptr,
          "detachChild releases ownership");
    check(parent.children().empty(), "parent has no children after detach");
    parent.addChild(std::move(detached));

    int listenCalls = 0;
    my::Connection connection = child.listen(
        my::EventType::MouseDown, 0, [&listenCalls](my::Event& ev) {
            (void)ev;
            ++listenCalls;
            return true;
        });
    check(connection.connected(), "Connection is connected");
    my::Connection moved(std::move(connection));
    check(moved.connected() && !connection.connected(),
          "Connection move preserves the subscription");
    moved.disconnect();
    check(!moved.connected(), "Connection disconnects");

    check(my::eventMask(my::EventType::MouseDown) !=
              my::eventMask(my::EventType::MouseUp),
          "event mask bits are distinct");

    check(world.name() == "probe.world", "event target keeps its name");
}

void testUiLayer(DemoApp& app) {
    my::Ui& root = app.window->uiRoot();
    my::Ui layer(*app.window);
    std::unique_ptr<my::UiNode> nodePtr(
        new my::UiNode("autotest.node"));
    my::UiNode& node = *nodePtr;
    node.setSize(40.0, 20.0);
    layer.addChild(std::move(nodePtr));
    check(layer.children().size() == 1, "temporary UI layer has a node");
    check(root.attach(layer), "temporary UI layer attaches");
    check(layer.attached(), "layer marks attached");
    std::vector<my::UiNode*> children;
    root.collectChildren(children);
    bool found = false;
    for (std::size_t i = 0; i < children.size(); ++i) {
        if (children[i] == &layer) {
            found = true;
        }
    }
    check(found, "root traversal sees the attached layer");
    check(root.detach(layer), "temporary UI layer detaches");
    check(!layer.attached(), "layer marks detached");
}

} /* namespace */

int run_autotest() {
    std::printf("=== microYoukai %s C++ autotest ===\n", MY_VERSION_STRING);
    if (std::getenv("SDL_AUDIODRIVER") == nullptr) {
        (void)SDL_setenv("SDL_AUDIODRIVER", "dummy", 0);
    }

    check(std::strcmp(my::versionString(), MY_VERSION_STRING) == 0,
          "versionString matches the header");
    check(my::versionNumber() == MY_VERSION_NUMBER,
          "versionNumber matches the header");

    testEventTargetCore();
    testFlushAndEvents();

    DemoApp app;
    if (!app.create()) {
        std::printf("[FAIL] DemoApp::create: %s\n", SDL_GetError());
        return 1;
    }

    my::UiDispatcher& uiInput = app.window->uiDispatcher();
    my::Ui& root = app.window->uiRoot();

    check(app.audio != nullptr, "audio subsystem object created");
    check(app.renderer == &app.window->renderer(),
          "window owns its renderer");
    check(app.input == &app.window->input(), "window owns its input");
    check(&app.stage->window() == app.window.get(),
          "stage points at the window");
    check(&app.stage->input() == app.input,
          "stage proxies the window input");
    check(&app.stage->renderer() == app.renderer,
          "stage proxies the window renderer");
    check(app.input->actionCount() > 0, "input actions are bound");
    check(!app.input->down("move_x"), "input action starts released");
    check(!app.window->textInputEnabled(),
          "IME/text input is disabled for the game window");
    {
        my::Event keyDown;
        keyDown.type = my::EventType::KeyDown;
        keyDown.key = 0;
        keyDown.scancode = SDL_SCANCODE_A;
        keyDown.pressed = 1;
        (void)uiInput.dispatchNow(keyDown);
        check(app.input->down("move_x"),
              "scancode-only key down reaches input");
        check(app.input->axis("move_x") < -0.5,
              "scancode-only key produces a negative axis");

        my::Event keyUp;
        keyUp.type = my::EventType::KeyUp;
        keyUp.key = 0;
        keyUp.scancode = SDL_SCANCODE_A;
        (void)uiInput.dispatchNow(keyUp);
        check(!app.input->down("move_x"),
              "scancode-only key up clears input");
    }
    {
        my::Event keyDown;
        keyDown.type = my::EventType::KeyDown;
        keyDown.key = SDLK_w;
        keyDown.pressed = 1;
        (void)uiInput.dispatchNow(keyDown);
        check(app.input->down("move_y"), "keyboard key updates input action");
        check(app.input->axis("move_y") > 0.5,
              "keyboard pair produces a positive axis");

        my::Event keyUp;
        keyUp.type = my::EventType::KeyUp;
        keyUp.key = SDLK_w;
        (void)uiInput.dispatchNow(keyUp);
        check(!app.input->down("move_y"), "keyboard release clears action");
    }
    {
        check(app.input->bindKey("probe_left", SDLK_j),
              "custom input action binds without engine names");
        check(app.input->bindKey("probe_right", SDLK_l),
              "custom input action binds a second direction");
        check(app.input->bindKey("probe_up", SDLK_i),
              "custom input action binds an up action");
        check(app.input->bindKey("probe_down", SDLK_k),
              "custom input action binds a down action");

        my::EventBus inputEvents;
        app.input->setEventBus(&inputEvents);
        int actionPresses = 0;
        int actionReleases = 0;
        const char* actionName = nullptr;
        my::Connection actionConnection = inputEvents.on<my::ActionEvent>(
            [&](const my::ActionEvent& ev) {
                if (ev.pressed) {
                    ++actionPresses;
                }
                if (ev.released) {
                    ++actionReleases;
                }
                actionName = ev.name;
            });

        my::Event keyDown;
        keyDown.type = my::EventType::KeyDown;
        keyDown.key = SDLK_j;
        keyDown.pressed = 1;
        (void)uiInput.dispatchNow(keyDown);
        check(actionPresses == 1 && actionReleases == 0,
              "action edges are emitted on key down");
        check(actionName != nullptr &&
                  std::strcmp(actionName, "probe_left") == 0,
              "action edge carries the user action name");
        const my::Vec2 dir = app.input->getVector(
            "probe_left", "probe_right", "probe_up", "probe_down");
        check(dir.x < -0.5 && std::fabs(dir.y) < 1e-9,
              "getVector accepts user-defined action names");

        my::Event keyUp;
        keyUp.type = my::EventType::KeyUp;
        keyUp.key = SDLK_j;
        (void)uiInput.dispatchNow(keyUp);
        check(actionReleases == 1, "action edges are emitted on key up");
        app.input->setEventBus(nullptr);
        actionConnection.disconnect();
    }
    {
        /* 走真实 SDL 事件队列，验证 Window::pump 到 Input 的完整链路。 */
        SDL_Event sdl;
        SDL_zero(sdl);
        sdl.type = SDL_KEYDOWN;
        sdl.key.state = SDL_PRESSED;
        sdl.key.keysym.sym = SDLK_d;
        sdl.key.keysym.scancode = SDL_SCANCODE_D;
        check(SDL_PushEvent(&sdl) == 1, "SDL accepts a synthetic key down");
        app.window->pump();
        check(app.input->down("move_x"), "SDL key down reaches input");
        check(app.input->axis("move_x") > 0.5,
              "SDL key down produces a positive axis");
        check(app.input->pressed("move_x"),
              "SDL key down produces a one-shot press");

        SDL_Event sdlUp;
        SDL_zero(sdlUp);
        sdlUp.type = SDL_KEYUP;
        sdlUp.key.state = SDL_RELEASED;
        sdlUp.key.keysym.sym = SDLK_d;
        sdlUp.key.keysym.scancode = SDL_SCANCODE_D;
        check(SDL_PushEvent(&sdlUp) == 1, "SDL accepts a synthetic key up");
        app.window->pump();
        check(!app.input->down("move_x"), "SDL key up clears input");
        check(app.input->axis("move_x") == 0.0,
              "SDL key up clears the axis");
    }
    {
        double wx = 0.0;
        double wy = 0.0;
        int px = 0;
        int py = 0;
        app.window->pixelToWorld(100, 200, &wx, &wy);
        app.window->worldToPixel(wx, wy, &px, &py);
        check(px == 100 && py == 200, "window pixel/world roundtrip");
    }

    check(app.window->pixelWidth() == DEMO_WINDOW_W,
          "window reports its pixel width");
    check(root.parentNode() == nullptr, "UI root has no parent");
    check(uiInput.root() == &root, "UI dispatcher root is window UI");
    check(uiInput.focus() != nullptr, "UI dispatcher has a focus target");
    check(app.stage->count() == 1, "stage starts with one scene");
    check(app.menuScene != nullptr && app.stage->top() == app.menuScene,
          "menu is the root scene");
    check(app.menuScene->entered(), "menu scene is entered");
    check(app.stage->bottom() == app.stage->top(),
          "root scene is both bottom and top");
    check(app.menuScene->world() != nullptr && app.menuScene->ui() != nullptr &&
              app.menuScene->camera() != nullptr &&
              app.menuScene->view() != nullptr,
          "menu owns world/ui/camera/view");
    check(app.menuScene->ui()->attached(), "menu UI layer is attached");
    {
        std::vector<my::UiNode*> layers;
        root.collectChildren(layers);
        check(layers.size() == 1, "window UI root has one layer");
    }

    pumpUi(app);
    check(app.menuStart != nullptr, "menu Start button exists");
    check(app.menuStart->pw() > 0.0, "menu Start button has a pixel rect");
    my::UiNode* hit = uiInput.pick(app.menuStart->px() + 10.0,
                                   app.menuStart->py() + 10.0);
    check(hit == app.menuStart, "pixel pick hits the Start button");

    (void)clickUi(app, *app.menuStart);
    check(app.menuStart->clicks() == 1, "Start button registered a click");
    check(app.stage->count() == 1, "replace is deferred until apply");
    app.stage->apply();
    check(app.stage->count() == 1, "one scene after replace");
    check(app.playScene != nullptr, "Start button created the play scene");
    check(app.stage->top() == app.playScene, "play is the new root");
    check(app.playScene->entered() && !app.playScene->paused(),
          "play scene entered and active");
    check(app.playScene->ui()->attached(), "play UI layer attached");
    check(app.player != nullptr && app.player->parentGameObject() == app.world,
          "player belongs to the play world");
    check(static_cast<bool>(app.player->texture()),
          "player has a generated texture");
    check(app.playScene->camera() != nullptr &&
              app.playScene->camera()->parentGameObject() == app.world,
          "default camera is a normal world child");
    check(app.playScene->views().size() == 1,
          "scene starts with one camera view");
    {
        FlushProbe& sceneProbe =
            app.world->emplace<FlushProbe>("scene.probe");
        sceneProbe.hp = 7.0;
        app.playScene->flush(0.016, *app.input);
        check(sceneProbe.flushes == 1 && sceneProbe.observedHp == 7.0,
              "Scene::flush polls an instance field through onFlush");
        check(sceneProbe.observedInput,
              "Scene::flush binds the shared Input to every world node");

        int sceneEvents = 0;
        my::Connection sceneEventConnection =
            app.playScene->events().on<ProbeEvent>(
                [&sceneEvents](const ProbeEvent& ev) {
                    sceneEvents += ev.value;
                });
        app.playScene->events().emit(ProbeEvent(3));
        check(sceneEvents == 3, "scene owns a typed event bus");
        sceneEventConnection.disconnect();
    }
    {
        my::Camera* minimap = app.playScene->createCamera("minimap");
        check(minimap != nullptr && minimap->parentGameObject() == app.world,
              "createCamera adds another camera to the world");
        if (minimap != nullptr) {
            minimap->setPosition(2.0, 2.0);
            minimap->setViewHeight(3.0);
            my::CameraView* miniView =
                &app.playScene->createView(*minimap, 10.0, 10.0, 200.0, 150.0);
            miniView->setPickable(false);
            check(app.playScene->views().size() == 2,
                  "scene can own multiple camera views");
            check(miniView->camera() == minimap,
                  "second view uses the second camera");
            check(app.draw(), "multi-view frame draws");
        }
    }

    {
        /* 完整帧链路：SDL 事件 -> Window::pump -> Input -> PlayScene::onUpdate */
        const double beforeY = app.player->worldY();
        SDL_Event sdl;
        SDL_zero(sdl);
        sdl.type = SDL_KEYDOWN;
        sdl.key.state = SDL_PRESSED;
        sdl.key.keysym.sym = SDLK_w;
        sdl.key.keysym.scancode = SDL_SCANCODE_W;
        (void)SDL_PushEvent(&sdl);
        check(app.step(), "frame with held W runs");
        check(app.player->worldY() > beforeY,
              "holding W moves the player upward");

        SDL_Event up;
        SDL_zero(up);
        up.type = SDL_KEYUP;
        up.key.state = SDL_RELEASED;
        up.key.keysym.sym = SDLK_w;
        up.key.keysym.scancode = SDL_SCANCODE_W;
        (void)SDL_PushEvent(&up);
        check(app.step(), "frame after releasing W runs");
        check(app.input->axis("move_y") == 0.0,
              "releasing W stops movement");
    }

    check(app.draw(), "world + UI frame draws");
    check(app.renderer->objectCount() > 0,
          "renderer drew at least one object");
    check(app.renderer->drawCalls() > 0, "renderer issued draw calls");

    {
        const int before = app.playerClicks;
        (void)worldClick(app, *app.player);
        check(app.playerClicks == before + 1,
              "world pointer pick reaches the player");
    }

    {
        const int before = app.playerClicks;
        double px = 0.0;
        double py = 0.0;
        app.playScene->view()->worldToPixel(app.player->worldX(),
                                            app.player->worldY(), &px, &py);
        my::Event ev;
        ev.type = my::EventType::MouseDown;
        ev.button = 1;
        ev.px = px;
        ev.py = py;
        ev.flags = my::EventHasPixel;
        (void)uiInput.dispatchNow(ev);
        check(app.playerClicks == before + 1,
              "camera_view maps pixel input into world input");
    }

    pressEscape(app);
    check(app.stage->count() == 1, "modal push is deferred");
    app.stage->apply();
    check(app.pauseScene != nullptr, "ESC pauses the play scene");
    check(app.stage->count() == 2, "modal stack has two scenes");
    check(app.stage->top() == app.pauseScene, "pause is top");
    check(app.stage->bottom() == app.playScene,
          "play remains the bottom scene");
    check(app.pauseScene->mode() == my::SceneMode::Modal,
          "pause scene is modal");
    check(app.pauseScene->world() == nullptr &&
              app.pauseScene->camera() == nullptr &&
              app.pauseScene->view() == nullptr,
          "modal scene can have world == NULL");
    check(app.playScene->paused(), "lower play scene is paused");
    check(app.playScene->entered(), "lower play scene remains entered");
    {
        std::vector<my::UiNode*> layers;
        root.collectChildren(layers);
        check(layers.size() == 2, "window UI root has both layers");
    }
    check(app.draw(), "modal frame still draws lower world");

    {
        const int before = app.playerClicks;
        (void)worldClick(app, *app.player);
        check(app.playerClicks == before,
              "modal input barrier blocks lower world");
    }

    (void)clickUi(app, *app.pauseResume);
    app.stage->apply();
    check(app.stage->count() == 1, "modal pop applies");
    check(app.pauseScene == nullptr, "pause scene pointer cleared");
    check(!app.playScene->paused(), "play scene resumed");
    {
        std::vector<my::UiNode*> layers;
        root.collectChildren(layers);
        check(layers.size() == 1, "modal UI layer detached");
    }

    app.toggleDebug();
    app.stage->apply();
    check(app.stage->count() == 2, "additive stack has two scenes");
    check(app.stage->top() == app.debugScene, "debug is top");
    check(app.debugScene->mode() == my::SceneMode::Additive,
          "debug scene is additive");
    check(app.debugScene->world() != nullptr &&
              app.debugScene->view() != nullptr,
          "additive scene owns its own world/view");
    check(!app.playScene->paused(), "additive does not pause lower scene");
    check(app.playScene->active() && app.debugScene->active(),
          "both additive scenes are active");
    check(app.draw(), "additive frame draws both worlds");

    {
        const int before = app.playerClicks;
        (void)worldClick(app, *app.player);
        check(app.playerClicks == before + 1,
              "additive allows lower world input");
    }

    app.toggleDebug();
    app.stage->apply();
    check(app.stage->count() == 1, "additive pop applies");
    check(app.debugScene == nullptr, "debug scene pointer cleared");

    check(!app.stage->pop(), "cannot pop the root scene");
    {
        std::unique_ptr<my::Scene> bad(
            new my::Scene(*app.window, "bad.normal"));
        check(!app.stage->push(std::move(bad), my::SceneMode::Normal),
              "push rejects NORMAL mode");
        check(app.stage->count() == 1, "rejected push leaves the stack");
    }

    app.returnToMenu();
    app.stage->apply();
    check(app.stage->count() == 1, "menu stack has one scene");
    check(app.menuScene != nullptr && app.stage->top() == app.menuScene,
          "menu is root again");
    check(app.menuScene->entered(), "menu entered");
    check(app.playScene == nullptr, "play scene released");
    check(app.player == nullptr, "player pointer cleared");

    testUiLayer(app);

    {
        const int before = static_cast<int>(app.frameCount);
        check(app.runFrames(3), "three demo frames run");
        check(static_cast<int>(app.frameCount) >= before + 3,
              "frame counter advances");
    }

    {
        int resizes = 0;
        int width = 0;
        int height = 0;
        my::Connection resize = app.window->events().on<my::WindowResizeEvent>(
            [&](const my::WindowResizeEvent& ev) {
                ++resizes;
                width = ev.width;
                height = ev.height;
            });
        SDL_Event event;
        SDL_zero(event);
        event.type = SDL_WINDOWEVENT;
        event.window.event = SDL_WINDOWEVENT_RESIZED;
        event.window.data1 = DEMO_WINDOW_W;
        event.window.data2 = DEMO_WINDOW_H;
        check(SDL_PushEvent(&event) == 1, "SDL accepts a synthetic resize");
        app.window->pump();
        check(resizes == 1 && width == DEMO_WINDOW_W &&
                  height == DEMO_WINDOW_H,
              "window resize emits WindowResizeEvent");
        resize.disconnect();
    }

    {
        SDL_Event down;
        SDL_zero(down);
        down.type = SDL_KEYDOWN;
        down.key.state = SDL_PRESSED;
        down.key.keysym.sym = SDLK_d;
        down.key.keysym.scancode = SDL_SCANCODE_D;
        check(SDL_PushEvent(&down) == 1, "SDL accepts a focus probe key");
        app.window->pump();
        check(app.input->down("move_x"), "focus probe key reaches input");

        int focusEvents = 0;
        bool focused = true;
        my::Connection focus = app.window->events().on<my::WindowFocusEvent>(
            [&](const my::WindowFocusEvent& ev) {
                ++focusEvents;
                focused = ev.focused;
            });

        SDL_Event lost;
        SDL_zero(lost);
        lost.type = SDL_WINDOWEVENT;
        lost.window.event = SDL_WINDOWEVENT_FOCUS_LOST;
        check(SDL_PushEvent(&lost) == 1, "SDL accepts focus lost");
        app.window->pump();
        check(focusEvents == 1 && !focused,
              "window focus loss emits WindowFocusEvent");
        check(!app.window->focused(), "window focus state is polled");
        check(!app.input->down("move_x"),
              "window focus loss clears input state");

        SDL_Event gained;
        SDL_zero(gained);
        gained.type = SDL_WINDOWEVENT;
        gained.window.event = SDL_WINDOWEVENT_FOCUS_GAINED;
        check(SDL_PushEvent(&gained) == 1, "SDL accepts focus gained");
        app.window->pump();
        check(app.window->focused(), "window focus restore is polled");
        focus.disconnect();
    }

    {
        int pointerEvents = 0;
        bool entered = false;
        my::Connection pointer = app.window->events().on<my::WindowPointerEvent>(
            [&](const my::WindowPointerEvent& ev) {
                ++pointerEvents;
                entered = ev.entered;
            });

        SDL_Event enter;
        SDL_zero(enter);
        enter.type = SDL_WINDOWEVENT;
        enter.window.event = SDL_WINDOWEVENT_ENTER;
        check(SDL_PushEvent(&enter) == 1, "SDL accepts pointer enter");
        app.window->pump();
        check(pointerEvents == 1 && entered,
              "window pointer enter emits WindowPointerEvent");
        check(app.window->pointerInside(), "pointer enter state is polled");

        SDL_Event leave;
        SDL_zero(leave);
        leave.type = SDL_WINDOWEVENT;
        leave.window.event = SDL_WINDOWEVENT_LEAVE;
        check(SDL_PushEvent(&leave) == 1, "SDL accepts pointer leave");
        app.window->pump();
        check(pointerEvents == 2 && !entered,
              "window pointer leave emits WindowPointerEvent");
        check(!app.window->pointerInside(), "pointer leave state is polled");
        pointer.disconnect();
    }

    check(my::runFrame(*app.stage, 1.0 / 60.0),
          "runFrame renders one frame");
    check(my::mainLoop(*app.stage, 1) == 0,
          "mainLoop runs a bounded frame");

    {
        int closeEvents = 0;
        bool accepted = false;
        my::Connection close = app.window->events().on<my::WindowCloseEvent>(
            [&](const my::WindowCloseEvent& ev) {
                ++closeEvents;
                accepted = ev.accepted != nullptr && *ev.accepted;
            });
        app.window->requestClose();
        check(closeEvents == 1, "requestClose emits WindowCloseEvent");
        check(accepted, "close is accepted by default");
        check(app.window->shouldClose(), "close event closes by default");

        app.window->cancelClose();
        check(!app.window->shouldClose(), "cancelClose clears the request");
        close.disconnect();
    }

    {
        int closeEvents = 0;
        my::Connection close = app.window->events().on<my::WindowCloseEvent>(
            [&](const my::WindowCloseEvent& ev) {
                ++closeEvents;
                if (ev.accepted != nullptr) {
                    *ev.accepted = false;
                }
            });
        app.window->requestClose();
        check(closeEvents == 1, "veto handler receives the close event");
        check(!app.window->shouldClose(),
              "close handler can veto the request");
        close.disconnect();
    }

    {
        int closeEvents = 0;
        my::Connection close = app.window->events().on<my::WindowCloseEvent>(
            [&](const my::WindowCloseEvent&) { ++closeEvents; });

        SDL_Event quit;
        SDL_zero(quit);
        quit.type = SDL_QUIT;
        check(SDL_PushEvent(&quit) == 1, "SDL accepts a synthetic quit");
        app.window->pump();
        check(closeEvents == 1, "SDL_QUIT becomes a WindowCloseEvent");
        check(app.window->shouldClose(), "SDL_QUIT closes by default");

        app.window->cancelClose();
        SDL_Event windowClose;
        SDL_zero(windowClose);
        windowClose.type = SDL_WINDOWEVENT;
        windowClose.window.event = SDL_WINDOWEVENT_CLOSE;
        check(SDL_PushEvent(&windowClose) == 1,
              "SDL accepts a synthetic window close");
        app.window->pump();
        check(closeEvents == 2,
              "titlebar X and Alt+F4 share the same close event");
        check(app.window->shouldClose(), "titlebar close closes by default");
        close.disconnect();
    }

    app.quit();
    check(app.shouldClose(), "quit requests close");

    {
        const int playClicks = app.playerClicks;
        check(playClicks >= 0, "player click counter is stable");
    }

    std::printf("=== autotest: %d checks, %d failures ===\n", gChecks,
                gFailures);
    return gFailures == 0 ? 0 : 1;
}
