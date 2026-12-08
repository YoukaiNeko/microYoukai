# 场景上下文与场景栈

> Version: alpha7.1

## 1. 场景拥有什么

```text
my::Scene                     : my::EventTarget
├── std::unique_ptr<World>      世界根
│   └── Camera*                 默认相机（普通 GameObject）
├── std::shared_ptr<Ui>         场景 UI 层
│   └── CameraView*             一个或多个显示区域（观察）
├── std::vector<CameraView*>    views()
└── Dispatcher                  世界事件派发器
```

- `Scene(Window&, std::string name, bool uiOnly = false)`；
- `uiOnly = true` 时 world/camera/view 为 `nullptr`，适合 modal 对话框；
- 默认 `Camera` 是 `World` 的子节点，`scene.camera()` 是观察指针；
- `CameraView` 由 `Ui` 树拥有，`scene.view()` 返回默认显示区域；
- `scene.createCamera()` / `scene.createView()` 可以创建多机位；
- `Scene` 自身监听器（例如滚轮缩放）在 dispatcher 失败后收到目标阶段事件。

## 2. 生命周期钩子

```cpp
class MainScene : public my::Scene {
public:
    explicit MainScene(my::Window& window)
        : my::Scene(window, "main") {}

    void onEnter() override;      // UI attach 之后
    void onLeave() override;      // UI detach 之前
    void onPause() override;
    void onResume() override;
    void onUpdate(double dt) override;
};
```

`Scene::update(dt)` 只在 `entered && !paused` 时调用 `onUpdate`，并递增
`updateCount()`。

场景还拥有一个玩法事件总线：

```cpp
my::EventBus& events = scene.events();       // 玩法边沿事件
```

每帧在 `Scene::update` 之后调用：

```cpp
scene.flush(dt, input);   // 遍历 world 树，每个 GameObject onFlush
```

`onFlush` 适合轮询输入/实例状态；实例状态就是对象自己的 C++ 字段。
一次性变化用 `events().on<T>()` 订阅。

## 3. 场景栈

```cpp
my::Stage stage(window);
stage.replace(std::make_unique<MenuScene>(window));  // NORMAL 根

// 在 Scene::onUpdate / 事件回调里按需切换：
// stage.push(std::make_unique<PauseScene>(window), my::SceneMode::Modal);
// stage.push(std::make_unique<DebugScene>(window), my::SceneMode::Additive);
// stage.pop();

return my::mainLoop(stage);   // 自动 apply、输入、更新、渲染、present
```

规则：

- `push` 只接受 `Additive` / `Modal`；
- `replace` 接管新根场景；
- 根场景不能 `pop`，返回 `false`；
- 成功即接管 `unique_ptr`；失败时传入场景被销毁；
- 切换在 `apply()` 生效；`mainLoop` 每帧自动调用 `apply()`；
- `Stage` 提供 `window()` / `input()` / `renderer()` / 可选 `audio()`，
  自身仍不拥有这些服务。

## 4. 模式

| 模式 | 下层 update | 下层输入 | 绘制 |
|---|---|---|---|
| `Normal` | — | — | 根场景 |
| `Additive` | 继续 | 继续（未被消费时） | `clear = false` 叠加 |
| `Modal` | 暂停 | 阻断 | 下层继续渲染 |

- 最上层 modal 及其上方场景构成活动输入区；
- modal 下方场景保持 entered，但 paused；
- additive 不暂停下层；
- 应用层事件路由从栈顶向下，遇到 modal 停止。

## 5. UI 层 attach/detach

```text
Window
└── Ui root
    ├── Scene A UI layer   (attached, z = 1000)
    └── Scene B UI layer   (attached, z = 1100)
```

- 场景 enter 时 `window.uiRoot().attach(*scene.ui())`；
- leave 时 `detach`；
- 根只保存观察指针，场景层由 `Scene` 以 `shared_ptr` 拥有；
- stage 按栈序设置图层 z：`1000 + index * 100`；
- modal 下两层都保持 attached，渲染顺序由 z 决定。

## 6. 多相机

每个 world 场景默认创建一个 `Camera` 和一个 fullscreen `CameraView`：

```cpp
my::Camera* camera = scene.camera();       // World 的子节点
my::CameraView* view = scene.view();       // 默认显示区域
```

需要小地图/分屏时：

```cpp
my::Camera* minimap = scene.createCamera("minimap");
minimap->setPosition(player->worldX(), player->worldY());
minimap->setViewHeight(4.0);

my::CameraView& miniView =
    scene.createView(*minimap, 10.0, 10.0, 200.0, 150.0);
```

- `createCamera` 把相机挂到 world 下，world 拥有它；
- `createView` 把显示区域挂到场景 UI 层，UI 层拥有它；
- 同一个相机可以被多个 view 显示（通过 `CameraView::setCamera`）；
- `scene.views()` 按创建顺序返回所有显示区域；
- additive 场景可以拥有独立相机与 view；
- `CameraView` 默认 z = -1000，控件 z >= 0。

## 7. 销毁顺序

`Stage` 析构时：

1. 销毁待处理命令中的场景；
2. 从栈顶向下 `leave()` 再销毁场景；
3. 场景析构先清空 view 观察列表，再销毁 UI 层，最后由 world 销毁相机。

`Window` 必须在 `Stage` 之后销毁，否则 UI 根会先于场景层消失。
