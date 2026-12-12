# microYoukai


> Version: alpha7.1
> Status: alpha
> Target: Windows Xp+ / POSIX
> Language: C++14 (`namespace my`)

microYoukai 是我从 2026 年初就想开始写的一个游戏引擎，依稀记得故事的开始是我在一台安装了Windows XP 32 位系统的低配 ThinkPad r60e 上用 Code::Blocks 和 GCC 5 写了一个可以同时在 Windows NT 和 POSIX 系统下正常编译的项目，面对自己搓出来的极致兼容性的可谓是大为欣喜。然后就一点一点堆代码，也历经了不少次的重构，后来把主要开发平台换到我的一台台式机之后也没有改变这个极致的兼容性，后来用了 DeepSeek 来构建这个项目显著的提高了进展。然而我垮在了 DeepSeek 前面，因为这个纯 C 语言看上去实在是太曲折了。我为了让代码不那么难懂，在最近换成了 C++。诚然 C++ 谈不上简单，但是代码确实比 Linux Kernel 风格的面对对象的 C 语言简单易懂多了。顺便一提，编译的场景也是蔚为壮观（笑）

虽然有 DeepSeek 介入，我也会经常维护 API 面向人的一面，test/humanization 文件夹就是专门为了实践这些 API 而建立的。

高二学业不易，更新缓慢是常态，有意合作者请发送邮件至 fly2theluna@hotmail.com - 2026/12/9 零点 家中小记

其实是因为还不熟悉多人的 Git 工作流而不敢在社媒找人一起干（汗


microYoukai 是一个使用 C++ 编写的 2D 游戏引擎，基于 SDL2 与 OpenGL 1.4+。
alpha7.1 在 alpha7.0 的事件/轮询模型上，把之前要自己写的mainLoop也收进了引擎：

- **Window 自动渲染/处理输入**：`Window::create()` 自动创建 Renderer 与 Input，
  用户通过 `window->renderer()` / `window->input()` 使用；
- **默认主循环**：组装 Stage 与根场景后直接 `my::mainLoop(stage)`，
  不再手写输入泵、更新、渲染、present 与 scene apply；
- **状态（State）**：就是实例自己的 C++ 字段，例如 `Enemy::hp`；
  持有目标实例即可访问；
- **事件（Event）**：输入/UI 继续使用树形 `Event`，玩法与窗口生命周期使用
  类型化 `EventBus`，两者都返回 RAII `Connection`；
- **轮询钩子**：`World::flush` 遍历启用节点调用 `GameObject::onFlush`；
  每个节点持有同一个 `Input*`，可直接轮询输入；
- **输入动作**：`Input::getVector` 接受用户注册的动作名；
- 对象生命周期由容器 `unique_ptr`、共享资源 `shared_ptr` 与 RAII 连接句柄管理；
- 公开入口为 `#include "microYoukai.h"`，全部类型位于 `namespace my`；
- Windows 构建仍静态链接 gcc/libstdc++ 运行时，PE 子系统版本固定为 5.01，
  使用项目内置的 sdk 的编译产物可直接在 Windows XP 上运行。

### Copyright (c) 2026-2027 YoukaiNeko. All rights reserved.

## 设计约定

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
├── my::Window                 窗口 + GL + Renderer + Input + UI 根
└── my::Scene                  场景上下文
```

运行时关系：

```text
my::mainLoop(stage)
└── my::Stage                  Window* + 场景栈 + 可选 Audio*
    └── my::Scene
        ├── World*             世界根（Camera 是它的子节点）
        ├── Ui*                场景 UI 层（attach 到 Window 的 UI 根）
        ├── Camera*            默认相机（观察）
        ├── CameraView*        默认显示区域（由 Ui 拥有）
        ├── EventBus           场景级类型化事件
        └── Dispatcher         世界事件派发器
```

## 核心模块

- **事件目标**：`my::EventTarget` 只用 C++ 虚函数提供 `listen()` 与 `onEvent()`；
- **实例状态**：直接使用 C++ 字段（例如 `double hp`）；持有目标实例就能读取；
- **输入服务**：每个 `GameObject` 通过 `input()` 持有同一个 `Input*`，
  `onFlush` 里直接轮询；
- **玩法事件**：`my::EventBus` 按 C++ 类型订阅/发送；
- **每帧轮询**：`GameObject::onFlush(double dt, EventBus& events)`，由 `Scene::flush` 驱动；
- **世界对象**：`my::GameObject`，米制坐标、锚点、旋转/缩放、世界矩阵、命中测试；
- **像素 UI**：`my::UiNode`，绝对像素矩形、像素 z、纹理/颜色/UV；
- **窗口**：`my::Window::create()`，拥有 SDL 窗口、GL 上下文、Renderer、
  Input、UI 根与输入泵；
- **窗口生命周期**：`my::Window::events()` 用类型化事件描述关闭/缩放/焦点/
  指针进出/手柄插拔；标题栏 X 与 Alt+F4 是同一个 `WindowCloseEvent`，默认
  接受并让主循环退出；
- **主循环**：`my::mainLoop(stage)` 负责 beginFrame/pump/update/flush/
  updateCameras/UI/render/present/apply；`my::runFrame(stage, dt)` 供自定义循环；
- **事件**：`my::Dispatcher`（世界）与 `my::UiDispatcher`（UI）分离，
  `my::CameraView` 把像素事件换算成世界事件；
- **渲染**：`Window` 持有 `my::Renderer`，负责 world pass 与 UI pass，
  按 `worldZ` 稳定排序；
- **场景**：`my::Scene` 虚函数钩子；`my::Stage` 管理 push/pop/replace、
  modal/additive 与延迟切换，并转发 window/input/renderer/audio；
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
| [`my/stage.hpp`](include/my/stage.hpp) | `Stage`（场景栈 + 运行时访问器） |
| [`my/main_loop.hpp`](include/my/main_loop.hpp) | `mainLoop`、`runFrame` |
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
/* alpha7.1 (0x70100) */
```

## 最小可运行程序

```cpp
#include "microYoukai.h"

#include <SDL2/SDL.h>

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

    window->input().bindKeyPair("move_x", SDLK_a, SDLK_d);
    window->input().bindKeyPair("move_y", SDLK_s, SDLK_w);

    my::Stage stage(*window);
    stage.replace(std::unique_ptr<my::Scene>(new MainScene(*window)));

    return my::mainLoop(stage);
}
```

`Window` 已经自动创建 Renderer 与 Input；`Stage` 只保存 Window 指针和
场景栈。需要音频时：

```cpp
auto audio = my::Audio::create();
stage.setAudio(audio.get());   // mainLoop 每帧自动 audio.update()
```

需要截图、固定步长或自定义统计时，可以不调用 `mainLoop`，改用
`my::runFrame(stage, dt)` 组合自己的循环。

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

引擎本体只负责静态库，产出的是可以直接打包上传 GitHub Release 的目录：

```text
build/Debug/{lib,include,bin}
build/Release/{lib,include,bin}
```

- `lib/`：`libmicroYoukai.a`，以及依赖库的导入库与静态库
  （`libSDL2*.dll.a`、`libSDL2*.a`、`libintl.dll.a`、`libiconv.dll.a` 等）；
- `include/`：公共头文件（`include/`）与依赖库头文件（`SDL2/`、
  `libintl.h`、`iconv.h` 等）合并后的副本；
- `bin/`：依赖库运行时的全部文件 —— SDL2 系列 `.dll` 以及随附的
  `LICENSE.*.txt` 声明文件。

用这个包编译自己的游戏时，只需要它自带的 `include/`、`lib/`、`bin/`：

```bat
g++ -std=gnu++14 -fno-exceptions -fno-rtti ^
    -Ibuild\Release\include -Ibuild\Release\include\SDL2 game.cpp ^
    -Lbuild\Release\lib -lmicroYoukai ^
    -lmingw32 -lSDL2main -lSDL2 -lSDL2_image -lSDL2_ttf -lSDL2_mixer ^
    -lintl -liconv -lopengl32 -luser32 -lgdi32 -lwinmm -ldxguid ^
    -Wl,--major-subsystem-version,5 -Wl,--minor-subsystem-version,1 ^
    -static-libgcc -static-libstdc++ -o bin\game.exe
```

（`-I...\include\SDL2` 不能省：引擎头文件里用的是 `<SDL_keycode.h>` 这种写法。）

demo 与 humanization 是独立子项目，各自有 Makefile 和自己的 `build/<cfg>/`，
只负责编译自己的可执行文件：头文件、链接库和运行期文件全部取自上面的引擎包
（`build/<cfg>/{include,lib,bin}`），除编译器外不引用 `win32sdk/` 里的任何内容。

Windows（仓库自带 MinGW 与 SDL2）：

```bat
cd microYoukai
.\build.bat all                 :: build\Debug + build\Release
test\demo\build.bat             :: 先有引擎库，再构建 demo
test\demo\build\Debug\bin\microYoukai.exe
```

POSIX：

```sh
cd microYoukai
./configure
make all
make -C test/demo
./test/demo/build/Debug/bin/microYoukai
```

常用目标：

```text
build.bat all / debug / release   引擎包（lib + include + bin）
build.bat clean                   清空 build\
make -C test/demo                 demo（Debug + Release）
make -C test/humanization         humanization
test\demo\build\Debug\bin\microYoukai.exe --autotest
test\demo\build\Debug\bin\microYoukai.exe --selftest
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
win32sdk\MinGW\bin\objdump.exe -p test\demo\build\Debug\bin\microYoukai.exe
```

应看到 `MajorSubsystemVersion 5`、`MinorSubsystemVersion 1`，且没有
`libstdc++-6.dll` / `libgcc_s_*.dll` 导入。

## 本次 alpha7.1 验证 （DeepSeek辅助）

- 干净构建：Debug / Release 无 warning / error；
- 构建产物：`build/<cfg>/{lib,include,bin}`，demo 与 humanization 各自的
  `build/<cfg>/bin/` 都能直接运行；
- `--autotest`：178 checks，0 failures（Debug 与 Release）；
- `--selftest`：PASS，0 fail / 0 warn；
- 26 个公共头文件独立编译通过；
- demo 菜单、世界 HUD、modal 暂停层与 additive 调试层截图检查通过；
- PE 子系统 5.1，未依赖 libstdc++ / libgcc DLL。

## 文档

| 文件 | 内容 |
|---|---|
| [docs/game.md](docs/game.md) | 应用运行时：window/renderer/stage/scene/UI 主循环 |
| [docs/scene.md](docs/scene.md) | 场景上下文、场景栈、modal/additive、UI 层 |
| [docs/api.md](docs/api.md) | alpha7.1 公共 API 速查 |
| [docs/migration.md](docs/migration.md) | C API 到 C++ API 的迁移对照 |
| [docs/event_target.md](docs/event_target.md) | 事件目标与所有权 |
| [docs/events.md](docs/events.md) | 世界/UI 事件派发 |
| [docs/camera.md](docs/camera.md) | 相机与相机显示区域 |
| [docs/audio.md](docs/audio.md) | 音频子系统 |
| [docs/testing.md](docs/testing.md) | 构建矩阵与质量要求 |
| [docs/versioning.md](docs/versioning.md) | 版本规则与兼容性策略 |
| [docs/performance.md](docs/performance.md) | 性能与内存 |
| [test/demo/README.md](test/demo/README.md) | demo 结构与操作 |

## 许可

暂时没有呢 暂时版权所有

