# 状态、事件与输入

> Version: alpha7.0

alpha7.0 把“边沿事件”和“电平状态”分开：

- **事件**：W 按下/松开、受到伤害、敌人被击败；用 `EventBus` 或树形 `Event` 订阅。
- **状态**：W 持续按住、摇杆方向、HP、速度；在 `onFlush` 里轮询。

```text
外部设备
  → Input 状态 + ActionEvent（边沿）
  → World::flush → GameObject::onFlush(dt, EventBus&)（轮询状态）
  → EventBus（玩法边沿事件）
```

输入/UI 仍使用树形派发器：

alpha7.0 保留两套派发器，但接口改为 C++ 类与 RAII 连接：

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
input.bindKey("move_left", SDLK_a);
input.bindKey("move_left", SDLK_LEFT);
input.bindKey("move_right", SDLK_d);
input.bindKey("move_right", SDLK_RIGHT);
input.bindKey("move_up", SDLK_w);
input.bindKey("move_up", SDLK_UP);
input.bindKey("move_down", SDLK_s);
input.bindKey("move_down", SDLK_DOWN);
input.bindKey("jump", SDLK_SPACE);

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

## 7. 类型化 EventBus

树形 `Event` 负责输入/UI/窗口；玩法边沿事件使用 `EventBus`：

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
- `Scene` 自带一个 `EventBus`，跨场景事件可由应用持有；
- `emit` 立即派发；不要在回调中销毁正在 `onFlush` 的对象，销毁应延迟到帧末。

## 8. 状态轮询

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

## 9. 线程与生命周期

- 全部派发与输入都在主线程；
- 监听器回调中不要销毁事件目标；需要延迟销毁时使用场景栈 `apply()`；
- `Connection` 可以比对象活得久，但回调不能比对象活得久。
