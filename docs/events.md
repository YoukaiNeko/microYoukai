# 状态、事件与输入

> Version: alpha7.1

alpha7.x 把“边沿事件”和“电平状态”分开：

- **事件**：关闭窗口、窗口缩放、W 按下/松开、受到伤害、敌人被击败；
- **状态**：窗口是否有焦点、W 是否持续按住、HP、速度；在 `onFlush` 或
  每帧查询函数里轮询。

```text
外部设备
  → Window::pump()
      ├── 窗口生命周期（关闭/缩放/焦点/指针进出/手柄插拔）
      │     └── Window::events()  类型化 EventBus
      ├── 原始输入
      │     ├── Input 状态 + ActionEvent（边沿）
      │     └── UI/世界树形 Event（指针/键盘/文本/手柄按钮）
      └── Scene::flush(dt, input)
            └── GameObject::onFlush(dt, EventBus&)  轮询状态
```

窗口生命周期事件在处理完本帧原始输入之后发出，因此“失去焦点/离开窗口”
一定会在同帧的鼠标、键盘事件之后清空状态。

## 1. 窗口生命周期事件

点击标题栏 “X” 与键盘 Alt+F4 在 Windows 上都会变成 WM_CLOSE，SDL 再把它
归一化为 `SDL_QUIT` / `SDL_WINDOWEVENT_CLOSE`。引擎只发出一个
`my::WindowCloseEvent`，订阅者不需要区分来源。

```cpp
my::Connection close = window->events().on<my::WindowCloseEvent>(
    [](const my::WindowCloseEvent& e) {
        if (!saveGame()) {
            /* 取消关闭；accepted 只在回调期间有效 */
            *e.accepted = false;
        }
    });
```

默认 `accepted == true`，所以收到关闭事件后 `window->shouldClose()` 变为
`true`，主循环自然退出；不需要额外写“退出”监听器。`Window::requestClose()`
也走同一条路径（例如菜单里的 Quit 按钮），`cancelClose()` 可以清掉状态。

| 事件 | 负载 | 当前状态查询 |
|---|---|---|
| `WindowCloseEvent` | `window`, `accepted` | `shouldClose()` |
| `WindowResizeEvent` | `width`, `height`, `viewWidth`, `viewHeight` | `pixelWidth()`, `pixelHeight()`, `viewWidth()`, `viewHeight()` |
| `WindowFocusEvent` | `focused` | `focused()` |
| `WindowPointerEvent` | `entered` | `pointerInside()` |
| `GamepadConnectionEvent` | `slot`, `connected`, `name` | `gamepadCount()`, `gamepadName()` |

```cpp
window->events().on<my::WindowResizeEvent>(
    [](const my::WindowResizeEvent& e) { relayout(e.width, e.height); });

window->events().on<my::WindowFocusEvent>(
    [](const my::WindowFocusEvent& e) {
        if (!e.focused) { pauseGame(); }
    });

window->events().on<my::GamepadConnectionEvent>(
    [](const my::GamepadConnectionEvent& e) {
        if (e.connected) { useSlot(e.slot, e.name); }
    });
```

失去焦点时 `Input` 会自动清空键盘/鼠标/手柄状态，鼠标离开窗口时只清鼠标
状态。用户不需要再订阅这些事件做清理。

窗口不再默认把 ESC 当成关闭键。ESC 和其他按键一样，应该注册成
`Input` 动作，由场景决定是暂停、返回菜单还是退出。

## 2. 树形 Event

树形 `Event` 只承载“有目标位置”的原始输入和控件焦点：

```cpp
enum class EventType {
    None = 0,
    KeyDown, KeyUp, Text,
    MouseMove, MouseDown, MouseUp, MouseEnter, MouseLeave, Wheel,
    FocusIn, FocusOut,
    GamepadButtonDown, GamepadButtonUp, GamepadAxis,
    Count
};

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

`FocusIn` / `FocusOut`、`MouseEnter` / `MouseLeave` 是派发器为目标合成的
控件焦点事件；窗口自己的焦点/指针进出使用上一节的类型化事件。

事件在单帧内按值传递；`Event` 不拥有任何对象。

## 3. 监听器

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

## 4. 世界派发器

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

## 5. UI 派发器

```cpp
UiDispatcher(Window& window);
void setRoot(UiNode* root);
bool dispatchNow(Event& ev);
UiNode* pick(double px, double py);
```

- 使用绝对像素矩形与 `worldZ`；
- 先调用通知链（输入映射），再调用窗口捕获监听器；
- 路由 UI 树，最后调用窗口冒泡监听器；
- 构造时订阅 `WindowFocusEvent` / `WindowPointerEvent`，窗口失焦或鼠标离开
  时清理 UI 焦点/悬停；关闭、缩放、手柄插拔不经过 UI 树。

## 6. CameraView 桥

`CameraView` 是 UI 控件，也是世界事件入口：

```cpp
CameraView(Ui& ui, Camera& camera, World* world, bool fullscreen);
void setWorldInput(Dispatcher* dispatcher);
void setEventFn(CameraViewEventFn fn);
```

处理流程：

1. UI 派发器命中 camera view 或窗口焦点/指针事件到达；
2. view 把 `px/py` 换算成 `wx/wy`；
3. 调用 `eventFn`，或把事件交给 `worldInput`；
4. 场景示例中 `eventFn` 调用应用层 `dispatchWorldEvent()`；
5. 应用从栈顶向下派发，遇到 modal 停止。

## 7. 输入映射

`Window` 自动创建 `Input` 并挂到 UI 派发器/窗口事件：

```cpp
my::Input& input = window->input();

input.bindKey("move_left", SDLK_a);
input.bindKey("move_left", SDLK_LEFT);
input.bindKey("move_right", SDLK_d);
input.bindKey("move_right", SDLK_RIGHT);
input.bindKey("move_up", SDLK_w);
input.bindKey("move_up", SDLK_UP);
input.bindKey("move_down", SDLK_s);
input.bindKey("move_down", SDLK_DOWN);
input.bindKey("jump", SDLK_SPACE);
input.bindKey("pause", SDLK_ESCAPE);

// mainLoop/runFrame 已经调用 beginFrame；只有自定义循环才需要这一行。
input.beginFrame();

my::Vec2 dir = input.getVector(
    "move_left", "move_right", "move_up", "move_down");
bool fire = input.pressed("jump");
```

动作名完全由使用者注册，引擎不写死方向名。`getVector` 返回长度 <= 1
的二维向量，斜向自动归一化。

需要边沿事件时：

```cpp
my::Connection c = scene.events().on<my::ActionEvent>(
    [](const my::ActionEvent& e) {
        if (e.pressed) { /* W 刚按下 */ }
        if (e.released) { /* W 刚松开 */ }
    });
input.setEventBus(&scene.events());
```

通知链在 UI 路由之前执行，因此游戏动作总能看到原始键盘/手柄事件。
窗口默认关闭 SDL 文本输入，避免中文输入法吞掉 WASD。需要文字输入时调用
`window->setTextInputEnabled(true)`。

## 8. 类型化 EventBus

窗口生命周期、输入动作和玩法边沿事件都使用 `EventBus`：

```cpp
struct Defeated {
    my::GameObject* enemy;
    int score;
};

my::Connection c = scene.events().on<Defeated>(
    [](const Defeated& e) { /* ... */ });
scene.events().emit(Defeated{enemy, 100});
```

- 按 C++ 类型订阅，不依赖 RTTI；
- 不占用 `EventType` 的 32 位；
- 回调中增删订阅安全（emit 使用快照）；
- `Connection` 析构或 `EventBus::clear()` 自动取消；
- `Window` 和 `Scene` 各自带一个 `EventBus`；
- `emit` 立即派发；不要在回调中销毁正在 `onFlush` 的对象，销毁应延迟到帧末。

## 9. 状态轮询

状态就是实例自己的字段，不需要额外容器：

```cpp
class Enemy : public my::GameObject {
public:
    double hp = 100.0;
};

class Controller : public my::GameObject {
    void onFlush(double dt, my::EventBus& events) override {
        (void)dt;
        (void)events;
        if (input() == nullptr) {
            return;
        }
        my::Vec2 dir = input()->getVector(
            "move_left", "move_right", "move_up", "move_down");
        if (target_->hp <= 0.0) {
            // 持有目标实例，直接读字段
        }
    }
    Enemy* target_;
};
```

`Scene::flush(dt, input)` 会把同一个 `Input` 绑定到 world 树的每个节点：

- `GameObject::input()` 返回共享的 `Input*`；
- `onFlush` 中直接 `input()->...` 轮询；
- 目标实例的 HP 直接读 `target_->hp`，不复制、不注册。

`World::flush` 由 `Scene::flush(dt, input)` 驱动；每个启用的
`GameObject` 会收到一次 `onFlush`。不要在 `onFlush` 中直接增删世界树节点，
需要销毁时延迟到帧末（`Stage::apply` / 命令队列）。

## 10. 线程与生命周期

- 全部派发与输入都在主线程；
- 监听器回调中不要销毁事件目标；需要延迟销毁时使用场景栈 `apply()`；
- `Connection` 可以比对象活得久，但回调不能比对象活得久；
- `WindowCloseEvent::accepted` 只在 `emit` 期间有效，不要保存指针。
