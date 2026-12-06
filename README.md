# microYoukai

> Version: alpha7.0
> Status: alpha
> Target: Windows XP+ / POSIX
> Language: C++14 (`namespace my`)

microYoukai 是一个使用 C++ 编写的 2D 游戏引擎，基于 SDL2 与 OpenGL 1.4+。
alpha7.0 在 alpha6.0 的 C++ API 上增加了通用事件/轮询服务：

- **状态（State）**：就是实例自己的 C++ 字段，例如 `Enemy::hp`；
  持有目标实例即可轮询，不复制到额外的状态表；
- **事件（Event）**：输入/UI 继续使用树形 `Event`，玩法使用类型化
  `EventBus`，两者都返回 RAII `Connection`；
- **轮询钩子**：`World::flush` 遍历启用节点调用 `GameObject::onFlush`；
  每个节点持有同一个 `Input*`，可直接轮询输入；
- **输入动作**：`Input::getVector` 接受用户注册的动作名，不写死方向；
- 对象生命周期由容器 `unique_ptr`、共享资源 `shared_ptr` 与 RAII 连接句柄管理；
- 公开入口为 `#include "microYoukai.h"`，全部类型位于 `namespace my`；
- Windows 构建仍静态链接 gcc/libstdc++ 运行时，PE 子系统版本固定为 5.01，
  可直接在 Windows XP 上运行。

## 设计约束

- 世界树节点继承 `my::GameObject`，UI 节点继承 `my::UiNode`；
- 父节点以 `std::unique_ptr` 独占子节点，外部指针均为观察指针；
- 纹理、字体、音效、音乐使用 `std::shared_ptr` 共享所有权；
- 事件监听器、输入通知链返回 `my::Connection`，析构即取消订阅；
- 场景由 `my::Stage` 以 `std::unique_ptr<my::Scene>` 独占，切换延迟到 `apply()`；
- 失败路径使用 `bool` / 空指针 / `std::string error()`，不抛出异常
  （构建使用 `-fno-exceptions -fno-rtti`）；
- 单线程模型：窗口、渲染、对象、场景与输入均在主线程。

## 目标结构

```text
my::EventTarget                名字、监听器（事件目标）
├── my::GameObject             2D 世界对象（米）
│   ├── my::World              世界根
│   ├── my::Camera             正交机位
│   └── 玩法对象
├── my::UiNode                 像素 UI 节点
│   ├── my::Text               位图文本
│   └── my::UiWidget
│       ├── my::UiPanel
│       ├── my::UiLabel
│       ├── my::UiButton
│       ├── my::UiSlider
│       └── my::CameraView     相机显示区域
├── my::Window                 窗口 + GL + UI 输入泵 + 私有 UI 根
└── my::Scene                  场景上下文
```

运行时关系：

```text
my::Stage
└── my::Scene
    ├── World*                 世界根（Camera 是它的子节点）
    ├── Ui*                    场景 UI 层（attach 到 Window 的 UI 根）
    ├── Camera*                默认相机（观察）
    ├── CameraView*            默认显示区域（由 Ui 拥有）
    ├── EventBus               场景级类型化事件
    └── Dispatcher             世界事件派发器
```

## 核心模块

- **事件目标**：`my::EventTarget` 只用 C++ 虚函数提供 `listen()` 与 `onEvent()`；
  不再有 `typeName()` 或父指针，父子关系属于各自的树节点类型；
- **实例状态**：直接使用 C++ 字段（例如 `double hp`）；持有目标实例就能读取，
  引擎不复制一份状态存储；
- **输入服务**：每个 `GameObject` 通过 `input()` 持有同一个 `Input*`，
  `onFlush` 里直接轮询；
- **玩法事件**：`my::EventBus` 按 C++ 类型订阅/发送，不依赖 RTTI，
  不占用 `EventType` 的 32 位；
- **每帧轮询**：`GameObject::onFlush(double dt, EventBus& events)`，由 `Scene::flush` 驱动；
- **世界对象**：`my::GameObject`，米制坐标、锚点、旋转/缩放、世界矩阵、命中测试；
- **像素 UI**：`my::UiNode`，绝对像素矩形、像素 z、纹理/颜色/UV；
- **窗口**：`my::Window::create()`，拥有 SDL 窗口、GL 上下文、UI 根与输入泵；
- **窗口生命周期**：`my::Window::events()` 用类型化事件描述关闭/缩放/焦点/
  指针进出/手柄插拔；标题栏 X 与 Alt+F4 是同一个 `WindowCloseEvent`，默认
  接受并让主循环退出；
- **事件**：`my::Dispatcher`（世界）与 `my::UiDispatcher`（UI）分离，
  `my::CameraView` 把像素事件换算成世界事件；
- **渲染**：`my::Renderer` 负责 world pass 与 UI pass，按 `worldZ` 稳定排序；
- **场景**：`my::Scene` 虚函数钩子；`my::Stage` 管理 push/pop/replace、
  modal/additive 与延迟切换；
- **文本**：`my::Text` 是像素 UI 节点；
- **音频**：`my::Audio` + `my::Sound` / `my::Music`；
- **输入**：`my::Input` 把键鼠/手柄映射为具名动作，`getVector` 使用用户动作名。

## API 分层

| 头文件 | 内容 |
|---|---|
| [`microYoukai.h`](include/microYoukai.h) | 一次引入全部公共类型 |
| [`my/types.hpp`](include/my/types.hpp) | `Mat2x3`、`Vec2`、`Color`、`UiRect`、`RenderProps` |
| [`my/event_bus.hpp`](include/my/event_bus.hpp) | `EventBus` |
| [`my/event_target.hpp`](include/my/event_target.hpp) | `EventTarget`、`Connection` |
| [`my/game_object.hpp`](include/my/game_object.hpp) | `GameObject`、`World` |
| [`my/ui_node.hpp`](include/my/ui_node.hpp) | `UiNode` |
| [`my/ui.hpp`](include/my/ui.hpp) | `Ui`、`UiWidget`、`UiPanel` |
| [`my/ui_widgets.hpp`](include/my/ui_widgets.hpp) | `UiLabel`、`UiButton`、`UiSlider` |
| [`my/window.hpp`](include/my/window.hpp) | `Window` |
| [`my/window_events.hpp`](include/my/window_events.hpp) | `WindowCloseEvent`、`WindowResizeEvent`、`WindowFocusEvent`、`WindowPointerEvent`、`GamepadConnectionEvent` |
| [`my/renderer.hpp`](include/my/renderer.hpp) | `Renderer` |
| [`my/scene.hpp`](include/my/scene.hpp) | `Scene`、`SceneMode` |
| [`my/stage.hpp`](include/my/stage.hpp) | `Stage` |
| [`my/camera.hpp`](include/my/camera.hpp) | `Camera` |
| [`my/camera_view.hpp`](include/my/camera_view.hpp) | `CameraView` |
| [`my/dispatcher.hpp`](include/my/dispatcher.hpp) | `Dispatcher`、`UiDispatcher` |
| [`my/event.hpp`](include/my/event.hpp) | `Event`、`EventType` |
| [`my/input.hpp`](include/my/input.hpp) | `Input`、`ActionEvent` |
| [`my/audio.hpp`](include/my/audio.hpp) | `Audio`、`Sound`、`Music` |
| [`my/texture.hpp`](include/my/texture.hpp) | `Texture` |
| [`my/font.hpp`](include/my/font.hpp) | `Font` |
| [`my/text.hpp`](include/my/text.hpp) | `Text` |

版本信息：

```cpp
std::printf("%s (%#x)\n", my::versionString(), my::versionNumber());
/* alpha7.0 (0x70000) */
```

## 最小运行时

```cpp
#include "microYoukai.h"

#include <cstdio>

class MainScene : public my::Scene {
public:
    explicit MainScene(my::Window& window) : my::Scene(window, "main") {
        world()->emplace<my::GameObject>("player", 1.2, 1.2)
            .setPosition(6.4, 4.8)
            .setColor(0.90, 0.40, 0.20, 1.0);
        camera()->setPosition(6.4, 4.8);
        camera()->setViewHeight(window.viewHeight());
    }
};

int main() {
    auto window = my::Window::create("hello microYoukai", 800, 600);
    if (!window) {
        return 1;
    }
    auto renderer = my::Renderer::create(*window);
    if (!renderer) {
        return 1;
    }
    my::Stage stage(*window);
    stage.replace(std::unique_ptr<my::Scene>(new MainScene(*window)));
    stage.apply();

    my::Input input;
    my::Connection inputNode = input.attach(*window);

    while (!window->shouldClose()) {
        input.beginFrame();
        window->pump();
        for (int i = 0; i < stage.count(); ++i) {
            my::Scene* scene = stage.at(i);
            scene->update(1.0 / 60.0);
            if (scene->active()) {
                scene->flush(1.0 / 60.0, input);
                scene->updateCameras(1.0 / 60.0);
            }
        }
        window->uiRoot().update();

        renderer->begin(true);
        bool firstWorld = true;
        for (int i = 0; i < stage.count(); ++i) {
            my::Scene* scene = stage.at(i);
            for (my::CameraView* view : scene->views()) {
                if (view == nullptr || view->world() == nullptr) {
                    continue;
                }
                if (view->beginRender(*renderer, firstWorld)) {
                    view->drawWorld(*renderer);
                    view->endRender(*renderer);
                    firstWorld = false;
                }
            }
        }
        renderer->drawUi(window->uiRoot());
        renderer->end();
        window->present();
        stage.apply();
    }
    return 0;
}
```

`Ui` 可创建像素控件：

```cpp
my::Ui& ui = *scene.ui();
my::UiButton& start = ui.emplace<my::UiButton>(
    0.0, 40.0, 220.0, 44.0, font, "Start", 0.24, 0.56, 0.82);
start.setAnchor(0.5, 0.5);
my::Connection click = start.listen(my::EventType::MouseUp, 10,
    [](my::Event& ev) { return ev.clicked(); });
```

`onFlush` 直接轮询实例字段和共享 Input：

```cpp
class Enemy : public my::GameObject {
public:
    double hp = 100.0;
};

class PlayerController : public my::GameObject {
public:
    explicit PlayerController(Enemy& target)
        : my::GameObject("player.controller", 0.0, 0.0),
          target_(&target) {}

    void onFlush(double dt, my::EventBus& events) override {
        (void)events;
        if (input() == nullptr) {
            return;
        }
        const my::Vec2 dir = input()->getVector(
            "move_left", "move_right", "move_up", "move_down");
        setPosition(x() + dir.x * 4.5 * dt,
                    y() + dir.y * 4.5 * dt);

        // 持有目标实例即可轮询，不需要额外状态表
        if (target_->hp <= 0.0) {
            // 持续条件
        }
    }

private:
    Enemy* target_;
};
```

`Scene::flush` 会把同一个 `Input` 绑定到 world 树的每个节点，
所以 `input()` 在 `onFlush` 里始终可用。

玩法边沿事件用 `EventBus`：

```cpp
struct Defeated {
    my::GameObject* enemy;
    int score;
};

my::Connection killed = scene.events().on<Defeated>(
    [&](const Defeated& e) {
        score += e.score;
    });

scene.events().emit(Defeated{enemy, 100});
```

`Input` 的边沿事件（按下/松开）也可以订阅：

```cpp
my::Connection edge = scene.events().on<my::ActionEvent>(
    [](const my::ActionEvent& e) {
        if (e.pressed) { /* ... */ }
    });
input.setEventBus(&scene.events());
```

## 场景栈与 UI 层

```cpp
stage.replace(std::move(menu));                 // NORMAL 根场景
stage.push(std::move(pause), my::SceneMode::Modal);
stage.push(std::move(debug), my::SceneMode::Additive);
stage.pop();
stage.apply();                                  // 帧末统一应用
```

- `push` / `replace` 成功即接管 `unique_ptr`；失败时传入的场景被销毁；
- 根场景不能 `pop`；
- modal 下方场景保持 entered，但进入 paused；
- modal 场景可以没有 world/camera/view；
- additive 场景不暂停下层，事件从栈顶向下派发。

## 构建

Windows（仓库自带 MinGW 与 SDL2）：

```bat
cd microYoukai
.\build.bat demo
test\demo\bin\Debug\microYoukai.exe
```

POSIX：

```sh
cd microYoukai
./configure
make demo
./test/demo/bin/Debug/microYoukai
```

常用目标：

```text
build.bat debug / release     静态库
build.bat demo / demo-all     可执行 demo
make autotest                 自动测试
make selftest                 SDL/GL/字体/音频自检
build.bat clean
```

Release demo 在 Windows 下使用 `-mwindows`（GUI 子系统），运行时不创建控制台；
需要控制台日志时请使用 Debug 版本。

## Windows XP 二进制兼容

- 编译器：仓库内 TDM-GCC 5.1（`win32sdk/MinGW`）；
- 语言标准：`-std=gnu++14`，不使用 C++17 的 `std::filesystem` / `std::optional`；
- `-D_WIN32_WINNT=0x0501 -DWINVER=0x0501`；
- 链接：`-static-libgcc -static-libstdc++`，PE 子系统版本固定 5.01；
- 运行时只依赖 `KERNEL32` / `msvcrt` / `OPENGL32` 与随包的 SDL2 系列 DLL。

可用以下命令复核：

```bat
win32sdk\MinGW\bin\objdump.exe -p test\demo\bin\Debug\microYoukai.exe
```

应看到 `MajorSubsystemVersion 5`、`MinorSubsystemVersion 1`，且没有
`libstdc++-6.dll` / `libgcc_s_*.dll` 导入。

## 本次 alpha7.0 验证

- 干净构建：Debug / Release 无 warning / error；
- `--autotest`：171 checks，0 failures（Debug 与 Release）；
- `--selftest`：PASS，0 fail / 0 warn；
- 25 个公共头文件独立编译通过；
- demo 菜单、世界 HUD、modal 暂停层与 additive 调试层截图检查通过；
- PE 子系统 5.1，未依赖 libstdc++ / libgcc DLL。

## 文档

| 文件 | 内容 |
|---|---|
| [docs/game.md](docs/game.md) | 应用运行时：window/renderer/stage/scene/UI 主循环 |
| [docs/scene.md](docs/scene.md) | 场景上下文、场景栈、modal/additive、UI 层 |
| [docs/api.md](docs/api.md) | alpha7.0 公共 API 速查 |
| [docs/migration.md](docs/migration.md) | C API 到 C++ API 的迁移对照 |
| [docs/event_target.md](docs/event_target.md) | 事件目标与所有权 |
| [docs/events.md](docs/events.md) | 世界/UI 事件派发 |
| [docs/camera.md](docs/camera.md) | 相机与相机显示区域 |
| [docs/audio.md](docs/audio.md) | 音频子系统 |
| [docs/testing.md](docs/testing.md) | 构建矩阵与质量门禁 |
| [docs/versioning.md](docs/versioning.md) | 版本规则与兼容性策略 |
| [docs/performance.md](docs/performance.md) | 性能与内存 |
| [test/demo/README.md](test/demo/README.md) | demo 结构与操作 |

## 许可

见仓库根目录的许可文件。
