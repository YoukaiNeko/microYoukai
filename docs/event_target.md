# 事件目标与所有权

> Version: alpha7.1

alpha7.x 删除了 C 时代的 `my::Object` 类型系统：没有 `typeName()`、没有
手动 vtable、没有 `magic`、引用计数和首成员继承。现在只剩一个很薄的
`my::EventTarget`，职责是“接收事件”：

```cpp
class EventTarget {
public:
    explicit EventTarget(std::string name = {});
    virtual ~EventTarget();

    const std::string& name() const;
    EventTarget& setName(std::string name);

    virtual bool onEvent(Event& ev);
    Connection listen(EventType type, int priority, Handler handler);
    Connection listenCapture(EventType type, int priority, Handler handler);
};
```

它不提供 `parent()`，也不识别具体类型；父子关系分别属于
`GameObject::parentGameObject()` 与 `UiNode::parentNode()`。

## 1. 为什么还需要 EventTarget

`Dispatcher`/`UiDispatcher` 需要一个统一的“事件接收者”指针来保存
focus/hover/pressed，并调用 `deliver()`。`EventTarget` 只承担这件事：

- 名字（调试用）；
- 实例监听器；
- `onEvent()` 虚函数入口。

具体类型通过普通 C++ 继承扩展：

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

## 2. 树所有权

```cpp
class GameObject : public EventTarget {
    std::vector<std::unique_ptr<GameObject>> children_;
    GameObject* parent_;
};

class UiNode : public EventTarget {
    std::vector<std::unique_ptr<UiNode>> children_;
    UiNode* parentNode_;
};
```

- 父节点独占子节点；
- `addChild(std::unique_ptr<T>)` 成功即转移所有权；
- `detachChild(T&)` 返回 `unique_ptr<T>`，可重新挂到别处；
- 外部保存的 `T*` 是观察指针，必须保证树仍存活；
- 不允许把 `GameObject` 挂到 `UiNode`，反之亦然（编译期类型检查）。

`emplace<T>(args...)` 是推荐的创建方式：

```cpp
my::GameObject& player =
    world.emplace<my::GameObject>("player", 1.2, 1.2);
player.setPosition(6.4, 4.8);
```

## 3. 监听器与 Connection

```cpp
my::Connection c = button.listen(
    my::EventType::MouseUp, 10, [](my::Event& ev) {
        return ev.clicked();
    });
```

- 按 priority 从高到低执行；
- `listenCapture` 在捕获阶段执行；
- `Connection` 析构、`disconnect()`、移动赋值都会摘除监听器；
- 对象先析构时，`Connection` 仍然可以安全销毁（内部 detach 已被清空）；
- 监听器回调返回 `true` 表示事件被消费。

## 4. 资源共享

纹理、字体、音效、音乐不属于对象树，使用 `std::shared_ptr`：

```cpp
std::shared_ptr<my::Texture> tex = my::Texture::load("player.png");
player.setTexture(tex);               // 世界对象共享持有

std::shared_ptr<my::Font> font = my::Font::load("font.ttf", 16);
ui.emplace<my::UiLabel>(font, "Hello", 10.0, 10.0);
```

共享资源的析构时机由最后一个 `shared_ptr` 决定。

## 5. 场景与窗口

`Scene` 以 `unique_ptr` 拥有 world，以 `shared_ptr` 拥有 UI 层；`Camera`
是 world 的子节点，`CameraView` 由场景 UI 拥有；`Stage` 以
`unique_ptr` 拥有场景；`Window` 拥有 UI 根、派发器、Renderer 与 Input。
应用只需保证声明顺序：

```cpp
auto window = my::Window::create(...);   // 先声明，自动创建 Renderer/Input
my::Stage stage(*window);                // 后声明
// 析构逆序：stage -> window（Renderer/Input 随 window 释放）
```

## 6. 不再提供的能力

- `my_object_get/put`、引用计数；
- `my_object_type` / `release`；
- `MY_CONTAINER_OF` / 首成员继承；
- `magic` 校验；
- `typeName()` / 手动类型标签；
- 手动 `my_object_destroy/free`。

这些能力由 C++ 类型系统、虚析构和智能指针替代。
