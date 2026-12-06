# 事件与输入

> Version: alpha6.0

alpha6.0 保留两套派发器，但接口改为 C++ 类与 RAII 连接：

```text
Window::pump()
  └── UiDispatcher                像素 UI 树（UiNode）
        ├── HUD / 菜单 / 按钮 / 滑块
        └── CameraView            （像素 -> 世界坐标）
              └── Scene::dispatch()
                    └── Stage      （栈顶 -> 栈底，modal 停止）
                          └── Dispatcher  世界树（GameObject）
```

## 1. Event

```cpp
struct Event {
    EventType type;
    unsigned int flags;   // EventHandled / EventClicked / EventHasPixel
    int phase;            // PhaseCapture / PhaseTarget / PhaseBubble
    double timeMs;
    Window* window;
    double px, py;        // 窗口像素
    double wx, wy;        // 世界米
    int button, pressed, key, scancode, repeat, mods;
    double wheelX, wheelY;
    int gamepad, gamepadButton, gamepadAxis;
    double gamepadValue;
    char text[64];
    EventTarget* target;
};
```

事件在单帧内按值传递；`Event` 不拥有任何对象。

## 2. 监听器

```cpp
my::Connection onDown = player.listen(
    my::EventType::MouseDown, 10, [](my::Event& ev) {
        return ev.button == 1;
    });
```

- 优先级高的先执行；
- `listenCapture` 只在捕获阶段；
- 回调返回 `true` 时设置 `EventHandled` 并停止后续监听器；
- `Connection` 析构即取消订阅。

## 3. 世界派发器

```cpp
Dispatcher(Window& window);
void setRoot(World* root);
bool dispatchNow(Event& ev);
Connection addNotifier(int priority, std::function<bool(Event&)> handler);
GameObject* pick(double wx, double wy);
```

路由规则：

- 指针事件按 `worldZ` + 树顺序拾取；
- 捕获：从根到目标的父链；
- 目标：命中的对象；
- 冒泡：从父链回到根；
- `MouseEnter/Leave`、`FocusIn/Out` 由派发器合成。

## 4. UI 派发器

```cpp
UiDispatcher(Window& window);
void setRoot(UiNode* root);
bool dispatchNow(Event& ev);
UiNode* pick(double px, double py);
```

- 使用绝对像素矩形与 `worldZ`；
- 先调用通知链（输入映射），再调用窗口捕获监听器；
- 路由 UI 树，最后调用窗口冒泡监听器；
- 窗口的 ESC/关闭监听器属于冒泡阶段。

## 5. CameraView 桥

`CameraView` 是 UI 控件，也是世界事件入口：

```cpp
CameraView(Ui& ui, Camera& camera, World* world, bool fullscreen);
void setWorldInput(Dispatcher* dispatcher);
void setEventFn(CameraViewEventFn fn);
```

处理流程：

1. UI 派发器命中 camera view；
2. view 把 `px/py` 换算成 `wx/wy`；
3. 调用 `eventFn`，或把事件交给 `worldInput`；
4. 场景示例中 `eventFn` 调用应用层 `dispatchWorldEvent()`；
5. 应用从栈顶向下派发，遇到 modal 停止。

## 6. 输入映射

`Input` 挂在窗口 UI 派发器的通知链上：

```cpp
my::Input input;
my::Connection node = input.attach(window->uiDispatcher());
input.bindKeyPair("move_x", SDLK_a, SDLK_d);
input.bindKey("jump", SDLK_SPACE);

input.beginFrame();
double x = input.axis("move_x");
bool fire = input.pressed("fire");
```

通知链在 UI 路由之前执行，因此游戏动作总能看到原始键盘/手柄事件。
键绑定同时匹配 keycode 与 scancode；窗口默认关闭 SDL 文本输入，避免
中文输入法吞掉 WASD。需要文字输入时调用
`window->setTextInputEnabled(true)`。

## 7. 线程与生命周期

- 全部派发与输入都在主线程；
- 监听器回调中不要销毁事件目标；需要延迟销毁时使用场景栈 `apply()`；
- `Connection` 可以比对象活得久，但回调不能比对象活得久。
