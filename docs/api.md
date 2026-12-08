# microYoukai alpha7.1 C++ API 速查

> Target: Windows XP+ / POSIX
> Toolchain: C++14 + SDL2 + OpenGL 1.4+（固定管线，POT 纹理）
> Namespace: `my`

统一入口：

```cpp
#include "microYoukai.h"
```

所有公共类型都位于 `namespace my`。对象由容器独占，资源由 `shared_ptr`
共享，取消订阅由 `Connection` 自动完成；公共 API 不暴露 `new/delete`、
`get/put` 或 C 结构体布局。

---

## 1. 类型树

```text
my::EventTarget
├── my::GameObject
│   ├── my::World
│   ├── my::Camera
│   └── 玩法对象
├── my::UiNode
│   ├── my::Ui
│   ├── my::Text
│   └── my::UiWidget
│       ├── my::UiPanel
│       ├── my::UiLabel
│       ├── my::UiButton
│       ├── my::UiSlider
│       └── my::CameraView
├── my::Window
└── my::Scene
```

---

## 2. `my::EventTarget`

只负责名字、事件监听器与虚函数 `onEvent()`；没有 `typeName()` 或父指针。

```cpp
using Handler = std::function<bool(Event&)>;

EventTarget(std::string name = {});
virtual bool onEvent(Event& ev);

Connection listen(EventType type, int priority, Handler handler);
Connection listen(uint32_t mask, int priority, Handler handler);
Connection listenCapture(EventType type, int priority, Handler handler);

const std::string& name() const;
EventTarget& setName(std::string name);
```

监听器按 priority 从高到低执行；`Connection` 析构、`disconnect()` 或重新赋值
都会安全摘除。对象析构后 `Connection` 仍可安全销毁。

---

## 3. `my::GameObject`

2D 世界对象；单位米。

```cpp
GameObject(std::string name, double width, double height);

GameObject& addChild(std::unique_ptr<GameObject> child);
std::unique_ptr<GameObject> detachChild(GameObject& child);

template <typename T, typename... Args>
T& emplace(Args&&... args);

GameObject& setPosition(double x, double y);
GameObject& setZ(double z);
GameObject& setRotation(double degrees);
GameObject& setScale(double sx, double sy);
GameObject& setSize(double width, double height);
GameObject& setAnchor(double ax, double ay);
GameObject& setTexture(std::shared_ptr<Texture> texture);
GameObject& setColor(double r, double g, double b, double a);
GameObject& setAlpha(double alpha);
GameObject& setVisible(bool visible);
GameObject& setPickable(bool pickable);
GameObject& setEnabled(bool enabled);

Input* input() const;
void bindInput(Input* input);

virtual void onFlush(double dt, EventBus& events);  // 每帧轮询钩子
virtual void onUpdate(float dt);           // 兼容旧写法；onFlush 默认转调
virtual void onRender(Renderer& renderer);

const Mat2x3& worldMatrix();
double worldX(), worldY(), worldZ(), worldRotation();
void worldScale(double* sx, double* sy);
void worldToLocal(double wx, double wy, double* lx, double* ly);
bool contains(double wx, double wy);
```

`addChild`/`emplace` 成功即把子对象所有权交给父节点。外部保存的
`GameObject*` 是观察指针。

`World` 是 0 尺寸世界根：不绘制自身、不参与拾取；`World::flush(ctx)`
遍历整棵世界树调用 `onFlush`。

---

## 4. `my::UiNode`

像素 UI 节点；矩形相对父节点，布局后得到窗口绝对像素。

```cpp
UiNode(std::string name = "node");

UiNode& addChild(std::unique_ptr<UiNode> child);
std::unique_ptr<UiNode> detachChild(UiNode& child);

template <typename T, typename... Args>
T& emplace(Args&&... args);

UiNode& setRect(double x, double y, double w, double h);
UiNode& setPosition(double x, double y);
UiNode& setSize(double w, double h);
UiNode& setAnchor(double ax, double ay);
UiNode& setZ(double z);
UiNode& setVisible(bool visible);
UiNode& setPickable(bool pickable);
UiNode& setTexture(std::shared_ptr<Texture> texture);
UiNode& setColor(const Color& color);

void layout();
bool contains(double px, double py) const;
double px(), py(), pw(), ph(), z(), worldZ() const;

virtual void onLayout();
virtual bool onEvent(Event& ev);
```

`Ui::emplace<T>()` 会把 `Ui&` 作为构造首参注入，用于创建控件：

```cpp
UiButton& button = ui.emplace<UiButton>(
    0.0, 40.0, 220.0, 44.0, font, "Start", 0.24, 0.56, 0.82);
```

---

## 5. `my::Window`

```cpp
static std::unique_ptr<Window> create(const std::string& title,
                                      int pixelWidth, int pixelHeight);
~Window();

int pump();
bool shouldClose() const;
void requestClose();
void cancelClose();

EventBus& events();
bool focused() const;
bool pointerInside() const;

bool makeCurrent();
void present();
bool setFullscreen(bool on);

Renderer& renderer() const;   // Window 自动创建并持有
Input& input() const;         // Window 自动创建并绑定
bool setTextInputEnabled(bool enabled);
bool textInputEnabled() const;

int pixelWidth(), pixelHeight() const;
double viewWidth(), viewHeight() const;
void setViewWidth(double metres);
double ppm() const;
void pixelToWorld(int px, int py, double* wx, double* wy) const;
void worldToPixel(double wx, double wy, int* px, int* py) const;

Ui& uiRoot() const;
UiDispatcher& uiDispatcher() const;
```

窗口私有持有 `Ui` 根；场景 UI 层在 `Scene::enter()` 时 attach，在
`leave()` 时 detach。窗口不拥有世界或场景。

窗口同时自动创建并持有 `Renderer` 与 `Input`，并完成 Input 到
UI 派发器/窗口事件的 attach。因此用户不再手写 `Renderer::create` 或
`Input::attach`，直接使用 `window.renderer()` / `window.input()`。

窗口生命周期用类型化事件（`my/window_events.hpp`）：

```cpp
struct WindowCloseEvent        { Window* window; bool* accepted; };
struct WindowResizeEvent       { Window* window; int width, height;
                                 double viewWidth, viewHeight; };
struct WindowFocusEvent        { Window* window; bool focused; };
struct WindowPointerEvent      { Window* window; bool entered; };
struct GamepadConnectionEvent  { Window* window; int slot; bool connected;
                                 std::string name; };
```

点击标题栏 “X” 和 Alt+F4 都归一化为一个 `WindowCloseEvent`；默认
`accepted == true`，收到后 `shouldClose()` 变为 `true`。订阅者可以在回调里
把 `*accepted` 设为 `false` 取消关闭。`requestClose()` 也发出同一个事件。

窗口默认关闭 SDL 文本输入，避免中文输入法截获 WASD 等游戏按键；
需要输入文字的控件显式调用 `setTextInputEnabled(true)`，失去焦点时关闭。

---

## 6. `my::Scene` / `my::Stage`

```cpp
enum class SceneMode { Normal, Additive, Modal };

Scene(Window& window, std::string name, bool uiOnly = false);

World* world() const;        // uiOnly 时为 nullptr
Ui* ui() const;
Camera* camera() const;      // 默认相机；uiOnly 时为 nullptr
CameraView* view() const;    // 默认显示区域；uiOnly 时为 nullptr
const std::vector<CameraView*>& views() const;
Dispatcher& dispatcher();

EventBus& events();

Camera* createCamera(const std::string& name = "camera");
CameraView& createView(Camera& camera, double x, double y, double w,
                       double h);
CameraView& createView(Camera& camera);
void updateCameras(double dt);
void flush(double dt, Input& input);

void update(double dt);

virtual void onEnter();
virtual void onLeave();
virtual void onPause();
virtual void onResume();
virtual void onUpdate(double dt);
```

`Scene` 拥有 world 与场景 UI；`Camera` 是 world 的子节点，`CameraView`
由场景 UI 拥有；`Stage` 以 `unique_ptr<Scene>` 拥有场景。

```cpp
Stage(Window& window);

Window& window() const;
Input& input() const;
Renderer& renderer() const;

void setAudio(Audio* audio);   // 可选，非拥有
Audio* audio() const;

bool push(std::unique_ptr<Scene> scene, SceneMode mode);
bool pop();
bool replace(std::unique_ptr<Scene> scene);
void apply();

int count() const;
Scene* at(int index);
Scene* top();
Scene* bottom();
```

- `push` 只接受 `Additive` / `Modal`；成功接管所有权，失败销毁传入场景；
- `replace` 接管新根场景；
- 根场景不能 `pop`；
- 所有切换在 `apply()` 生效；
- `mainLoop` 会调用 `apply()`；自定义循环在帧末调用。

## 6.1 `my::mainLoop`

```cpp
bool runFrame(Stage& stage, double dt);
int mainLoop(Stage& stage, int maxFrames = 0);
```

`mainLoop` 是默认运行时：

```text
apply -> input.beginFrame -> window.pump
-> scene.update/flush/updateCameras
-> optional audio.update
-> uiRoot.update
-> render all views + UI -> present -> apply
```

- `maxFrames <= 0` 时一直运行到窗口关闭；
- 返回 `0` 正常退出，`1` 渲染失败；
- 需要截图/固定步长时自己循环调用 `runFrame(stage, dt)`。

---

## 7. `my::Camera` / `my::CameraView`

```cpp
Camera(std::string name = "camera");

Camera& setPosition(double x, double y);
Camera& setRotation(double degrees);
Camera& setViewHeight(double metres);
double viewHeight() const;
void zoomBy(double factor);
Camera& setClearColor(double r, double g, double b, double a);

void follow(GameObject* target, double speed);
void clearFollow();
void setDeadzone(double width, double height);
void setBounds(double x0, double y0, double x1, double y1);
void update(double dt);

void viewMatrix(Mat2x3* out);
void worldToView(double wx, double wy, double* vx, double* vy);
void viewToWorld(double vx, double vy, double* wx, double* wy);
```

`Camera` 是 `GameObject`，位置为可见区域中心；`target` 是观察指针。

```cpp
CameraView(Ui& ui, Camera& camera, World* world,
           double x, double y, double w, double h);
CameraView(Ui& ui, Camera& camera, World* world, bool fullscreen);

void setCamera(Camera& camera);
void setWorld(World* world);
void setWorldInput(Dispatcher* dispatcher);
void setEventFn(CameraViewEventFn fn);   // bool(CameraView&, Event&)

void pixelToWorld(double px, double py, double* wx, double* wy);
void worldToPixel(double wx, double wy, double* px, double* py);

bool beginRender(Renderer& renderer, bool clear);
int drawWorld(Renderer& renderer);
void endRender(Renderer& renderer);
```

`CameraView` 是 `UiWidget`，默认 z = -1000；指针事件在这里换算成世界坐标。

---

## 8. `my::Renderer`

```cpp
/* Renderer 由 Window 自动创建；通过 window.renderer() 取得。 */

bool begin(bool clear);
void end();

bool beginCamera(Camera& camera, double px, double py, double pw, double ph,
                 bool clear);
void endCamera();

int drawWorld(GameObject& world);
int drawTree(GameObject& root);
int drawChildren(GameObject& root);
int drawCamera(Camera& camera, GameObject& world,
               double px, double py, double pw, double ph);
int drawUi(UiNode& root);

void drawObject(GameObject& object);
void drawLines(const double* points, int count, const Color& color);

bool screenshot(const std::string& path);
int objectCount() const;
int drawCalls() const;
const char* glVersion() const;
const char* glRenderer() const;
```

- `Renderer::create` 不对外公开；`Window` 负责创建、持有和在 GL 上下文
  有效时销毁；
- world pass 使用米制投影；
- UI pass 使用像素投影，y 向下；
- 两者都按 `worldZ` 稳定排序；
- UI pass 必须在所有 world pass 之后。

---

## 9. 状态与事件

状态是实例自己的 C++ 字段；持有目标实例即可读取，引擎不复制存储：

```cpp
class Enemy : public my::GameObject {
public:
    double hp = 100.0;
};

Enemy* target = ...;
double hp = target->hp;      // 直接轮询
```

`onFlush` 里通过 `input()` 轮询共享的 Input：

```cpp
void Controller::onFlush(double dt, my::EventBus& events) {
    (void)dt;
    (void)events;
    if (input() == nullptr) {
        return;
    }
    my::Vec2 dir = input()->getVector(
        "move_left", "move_right", "move_up", "move_down");
}
```

`Scene::flush(dt, input)` 会把同一个 `Input*` 绑定到 world 树的每个节点。

玩法边沿事件用类型化 `EventBus`：

```cpp
struct Defeated {
    my::GameObject* enemy;
    int score;
};

my::Connection c = scene.events().on<Defeated>(
    [](const Defeated& e) { /* ... */ });
scene.events().emit(Defeated{enemy, 100});
c.disconnect();
```

```cpp
template <typename T>
Connection EventBus::on(std::function<void(const T&)> handler);
template <typename T>
void EventBus::emit(const T& event);
void EventBus::clear();
```


`onFlush` 的参数直接展开为帧时间和场景事件总线：

```cpp
virtual void onFlush(double dt, EventBus& events);
```

输入通过每个节点的 `input()` 访问；实例状态通过对象字段读取。

`Event`（有目标的输入/UI 路由）与 `EventBus`（窗口生命周期/玩法）分离。
窗口关闭、缩放、焦点、指针进出、手柄插拔使用 `Window::events()` 的
类型化事件，不在下面的 `EventType` 中：

```cpp
enum class EventType { None, KeyDown, KeyUp, Text, MouseMove, MouseDown,
                       MouseUp, MouseEnter, MouseLeave, Wheel, FocusIn,
                       FocusOut, GamepadButtonDown, GamepadButtonUp,
                       GamepadAxis, Count };

struct Event {
    EventType type;
    unsigned int flags;       // EventHandled / EventClicked / EventHasPixel
    int phase;                // PhaseCapture / PhaseTarget / PhaseBubble
    double timeMs;
    Window* window;
    double px, py;            // 窗口像素
    double wx, wy;            // 世界米
    int button, pressed, key, scancode, repeat, mods;
    double wheelX, wheelY;
    int gamepad, gamepadButton, gamepadAxis;
    double gamepadValue;
    char text[64];
    EventTarget* target;
};
```

派发器：

```cpp
Dispatcher(Window& window);
void setRoot(World* root);
void push(const Event& ev);
int flush();
bool dispatchNow(Event& ev);
Connection addNotifier(int priority, std::function<bool(Event&)> handler);
GameObject* pick(double wx, double wy);
GameObject* focus() / hover() / pressed();
void setFocus(GameObject*);
void clearHover() / clearPointer();

UiDispatcher(Window& window);
void setRoot(UiNode* root);
// 其余接口与 Dispatcher 对称，坐标使用 px/py
```

规则：

- UI 派发器先于世界派发器处理原始输入；
- `CameraView` 把像素事件换算成世界事件并交给 `Scene::dispatch()`；
- modal 输入屏障由应用层事件路由实现：从栈顶向下，遇到 modal 停止；
- additive 允许下层继续接收未被消费的事件。

---

## 10. 输入 / 音频 / 资源 / 文本

```cpp
Input& input = window.input();            // Window 自动创建并 attach
input.bindKey("move_left", SDLK_a);       // 名字由使用者定义
input.bindKey("move_left", SDLK_LEFT);
input.bindKey("move_right", SDLK_d);
input.bindKey("move_right", SDLK_RIGHT);
input.bindKey("move_up", SDLK_w);
input.bindKey("move_up", SDLK_UP);
input.bindKey("move_down", SDLK_s);
input.bindKey("move_down", SDLK_DOWN);
input.bindKey("jump", SDLK_SPACE);
input.setEventBus(&scene.events());

input.beginFrame();
Vec2 dir = input.getVector("move_left", "move_right",
                           "move_up", "move_down");
double jump = input.axis("jump");

auto audio = Audio::create();
stage.setAudio(audio.get());            // mainLoop 每帧自动 update
auto click = audio->loadSound("click.wav");
int channel = audio->play(click, 0, 0.35f);
```

- `Window` 自动 attach Input，并订阅窗口焦点、指针离开和手柄断开事件；
  失焦时清空持续输入状态；
- `Sound` / `Music` 是 `shared_ptr`；播放期间 `Audio` 额外持有引用；
- 设备不可用时 `Audio::create()` 仍返回对象，`available() == false`；
- `Texture::load()` / `Texture::fromSurface()` 返回 `shared_ptr<Texture>`；
- `Font::load(path, pointSize)` 返回 `shared_ptr<Font>`；
- `Text` 是 `UiNode`，尺寸直接使用 TTF 像素尺寸。

---

## 11. 所有权速查

| 对象 | 拥有者 | 外部指针 |
|---|---|---|
| `GameObject` 子节点 | 父 `GameObject`（`unique_ptr`） | 观察 |
| `UiNode` 子节点 | 父 `UiNode`（`unique_ptr`） | 观察 |
| `World` / `Ui` | `Scene` | 观察 |
| `Camera` | `World` 树 | 观察 |
| `Scene` | `Stage`（`unique_ptr`） | 观察 |
| `Ui` 场景层 | `Scene`（`shared_ptr`）；窗口根只观察 | 观察 |
| `Texture` / `Font` / `Sound` / `Music` | `shared_ptr` | 共享 |
| 监听器 / 通知链 | `Connection`（RAII 句柄） | — |
| `Window` / `Renderer` / `Audio` | 应用（`unique_ptr`） | 引用/观察 |

销毁顺序：`Stage` → `Renderer` → `Window`；音频资源应在 `Audio` 之前或之后
按 `shared_ptr` 规则释放；纹理应在 `Window` 销毁前释放。
