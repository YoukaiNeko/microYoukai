# 应用运行时：Window + Renderer + Stage + Scene

> Version: alpha7.0

alpha7.0 的运行时由应用显式组装，全部对象使用 C++ RAII：

```text
my::Window       SDL 窗口、GL 上下文、像素 UI 输入泵、私有 UI 根
my::Renderer     OpenGL 1.4 固定管线
my::Stage        场景栈，独占 Scene
my::Scene        场景上下文（world + UI 层 + camera + view）
my::Input        键鼠/手柄 -> 具名动作
my::Audio        音频设备与混音器
```

demo 的 [`test/demo/demo_app.cpp`](../test/demo/demo_app.cpp) 是完整示例。

## 1. 创建顺序

```cpp
auto window = my::Window::create("game", 800, 600);
if (!window) {
    return 1;
}
auto renderer = my::Renderer::create(*window);
if (!renderer) {
    return 1;
}
my::Stage stage(*window);
my::Input input;
my::Connection inputNode = input.attach(*window);
auto audio = my::Audio::create();

stage.replace(std::unique_ptr<my::Scene>(new MainScene(*window)));
stage.apply();
```

注意：

- `Window` 私有持有 `Ui` 根；场景 UI 层在 `Scene::enter()` attach、
  `leave()` detach；
- `Stage::push/replace` 接收 `unique_ptr`，成功即接管；失败时场景被销毁；
- `Stage::apply()` 之前不修改栈，UI/输入/渲染仍看到旧场景。

## 2. 场景内容

```cpp
class MainScene : public my::Scene {
public:
    explicit MainScene(my::Window& window)
        : my::Scene(window, "main") {
        my::GameObject& player =
            world()->emplace<my::GameObject>("player", 1.2, 1.2);
        player.setPosition(6.4, 4.8);
        player.setColor(0.90, 0.40, 0.20, 1.0);

        camera()->setPosition(6.4, 4.8);
        camera()->setViewHeight(window.viewHeight());

        ui()->emplace<my::UiLabel>(font, "HUD", 12.0, 10.0);
    }
};
```

`Scene` 拥有 world 与场景 UI；`Camera` 是 world 的子节点，`CameraView`
由场景 UI 拥有。`scene.camera()` / `scene.view()` 都是观察指针。

## 3. 每帧顺序

```text
input.beginFrame()
window.pump()
for each scene:
    scene.update(dt)                 // Scene 级钩子
    if scene.active():
        scene.flush(dt, input)       // 每个 GameObject onFlush
        scene.updateCameras(dt)
audio.update()
window.uiRoot().update()

renderer.begin(clear = true)
for each scene bottom -> top:
    for each view in scene.views():
        if view.world:
            view.beginRender(renderer, clear = first)
            optional grid/axes
            view.drawWorld(renderer)
            view.endRender(renderer)
renderer.drawUi(window.uiRoot())
renderer.end()
window.present()

stage.apply()          // 帧末切换
```

## 4. 绘制世界与 UI

```cpp
renderer->begin(true);

bool firstWorld = true;
for (int i = 0; i < stage.count(); ++i) {
    my::Scene* scene = stage.at(i);
    for (my::CameraView* view : scene->views()) {
        if (view == nullptr || view->world() == nullptr) {
            continue;
        }
        if (!view->beginRender(*renderer, firstWorld)) {
            continue;
        }
        view->drawWorld(*renderer);
        view->endRender(*renderer);
        firstWorld = false;
    }
}
renderer->drawUi(window->uiRoot());
renderer->end();
window->present();
```

- 第一个 world pass `clear = true`；additive 层 `clear = false`；
- UI pass 在所有 world pass 之后；
- UI 节点按 `worldZ` 排序，`CameraView` 默认 z = -1000。

## 5. 输入

```cpp
input.bindKeyPair("move_x", SDLK_a, SDLK_d);
input.bindKeyPair("move_y", SDLK_s, SDLK_w);
input.bindKey("pause", SDLK_ESCAPE);
input.bindGamepadAxis("move_x", SDL_CONTROLLER_AXIS_LEFTX, false);

my::Connection node = input.attach(*window);
```

每个场景的 `CameraView` 把 UI 指针事件换算成世界坐标，再交给应用层路由：

- UI 命中优先（菜单/HUD/按钮）；
- 命中 camera view 时，view 调用 `CameraViewEventFn`；
- 应用从栈顶向下派发，遇到 modal 停止；
- additive 下层可以继续接收未被消费的事件；
- 键盘事件由 UI 焦点（通常是栈顶 view）转发。

## 6. UI 层

```cpp
my::Ui& ui = *scene.ui();
my::UiPanel& panel =
    ui.emplace<my::UiPanel>(0, 0, 800, 600, 0.05, 0.06, 0.08, 0.9);
my::UiButton& button = ui.emplace<my::UiButton>(
    0, 0, 220, 44, font, "Start", 0.24, 0.56, 0.82);
button.setAnchor(0.5, 0.5);
```

- 场景 enter 时 UI 层 attach 到窗口根；
- leave 时 detach；图层仍由 scene 持有；
- modal 场景可以只有 UI 层（`uiOnly = true`）；
- 下层 UI 在 modal 下保持 attached、继续渲染；
- 输入到 modal 层停止，不穿透到下层。

## 7. 相机

```cpp
my::Camera* camera = scene.camera();   // World 的子节点
camera->setPosition(6.4, 4.8);
camera->setViewHeight(window->viewHeight());
camera->follow(player, 6.0);
camera->setDeadzone(1.5, 1.0);

// 需要小地图/分屏：
my::Camera* minimap = scene.createCamera("minimap");
minimap->setPosition(player->worldX(), player->worldY());
scene.createView(*minimap, 10.0, 10.0, 200.0, 150.0);
```

应用在 scene update 之后调用 `scene.updateCameras(dt)`，所有相机的跟随
在同一帧生效。

## 8. 状态与事件

- **实例状态**：就是普通的 C++ 字段，例如 `Enemy::hp`；持有目标实例后直接
  `target->hp`，不需要额外状态容器。
- **输入状态**：`input()->getVector("left", "right", "up", "down")`，名字由
  使用者注册；`Scene::flush` 把同一个 `Input*` 绑定到每个节点。
- **边沿事件**：`scene.events().on<T>()` / `emit(T{...})`；输入边沿可用
  `my::ActionEvent`。
- **窗口事件**：`window->events().on<my::WindowCloseEvent>()` 等类型化事件；
  关闭默认接受（`shouldClose()` 变 true），可在回调里把 `*accepted` 设为
  false 取消。
- **树形事件**：`EventTarget::listen(EventType, ...)` 仍用于 UI/指针/键盘等
  有目标位置的原始输入。

```cpp
class Enemy : public my::GameObject {
public:
    double hp = 100.0;
};

void Controller::onFlush(double dt, my::EventBus& events) {
    (void)dt;
    (void)events;
    if (input() != nullptr) {
        my::Vec2 dir = input()->getVector(
            "move_left", "move_right", "move_up", "move_down");
    }
    if (target_->hp <= 0.0) { /* 持续条件 */ }
}

struct Defeated { my::GameObject* enemy; int score; };
my::Connection c = scene.events().on<Defeated>(
    [](const Defeated& e) { /* score += e.score */ });
scene.events().emit(Defeated{enemy, 100});
```

## 9. 退出与释放

按声明逆序销毁即可：

```cpp
// 通常由作用域自动完成
// stage 先析构：销毁场景并 detach UI 层
// renderer 再析构：删除 GL 资源
// window 最后析构：销毁 UI 根与 GL 上下文
```

顺序不能反：`Window` 销毁后再销毁场景会留下悬垂的 UI 根指针。
