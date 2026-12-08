# 版本与兼容性

## 1. 当前版本

```text
Version: alpha7.1
Status:  alpha
Number:  0x00070100
```

公共定义位于 [`include/my/version.hpp`](../include/my/version.hpp)。

```cpp
#define MY_VERSION_MAJOR  7
#define MY_VERSION_MINOR  1
#define MY_VERSION_PATCH  0
#define MY_VERSION_STATUS "alpha"
#define MY_VERSION_STRING "alpha7.1"
#define MY_VERSION_NUMBER 0x00070100
```

运行时查询：

```cpp
const char* my::versionString();
unsigned int my::versionNumber();
```

## 2. 编号规则

```text
0xMMmmpp
  MM = major
  mm = minor
  pp = patch
```

alpha 阶段的版本号仍使用同一编码。

## 3. alpha6.0 兼容性

alpha6.0 是一次破坏性架构升级：

- 公共 API 全部改为 C++（`namespace my`）；
- 删除旧 C API、C 结构体布局、`ops` 行为表与引用计数；
- 不保证与 alpha5.0 的源码或二进制 ABI 兼容；
- 磁盘资源格式不变：PNG/JPG、WAV/OGG/MP3、TTF；
- Windows XP 仍是硬性运行目标。

允许的变更：

- 删除或重命名 alpha5.0 的公共类型/函数；
- 调整类布局与所有权契约；
- 调整事件派发与渲染顺序；
- 调整场景栈 API。

alpha6.0 明确移除：

- 所有 `my_*` 公共函数与结构体；
- `my_object_get/put`、`my_object_destroy/free`；
- `my_object_type` / `my_game_obj_ops` / `my_ui_node_ops` / `my_scene_ops`；
- `MY_CONTAINER_OF` 与首成员继承；
- `magic` 字段与 `_Static_assert` 布局约束。

alpha6.0 明确新增/替换：

- `my::EventTarget`、`my::GameObject`、`my::UiNode` 继承体系；
- `my::Window::create` / `my::Renderer::create` / `my::Audio::create`；
- `my::Connection` RAII 监听器句柄；
- `my::Stage` 独占 `unique_ptr<Scene>`；
- `my::Scene` 虚函数钩子；
- `std::shared_ptr` 资源（纹理、字体、音效、音乐）；
- C++14 + XP 静态运行时构建矩阵。

## 3.1 alpha7.0 新增

alpha7.0 不改变 C++ ABI 目标，但新增：

- `my::EventBus`：按 C++ 类型订阅玩法边沿事件；
- `Window::events()` 与 `my/window_events.hpp`：关闭/缩放/焦点/指针进出/
  手柄插拔事件；标题栏 X 与 Alt+F4 统一为一个 `WindowCloseEvent`；
- `GameObject::onFlush(double dt, EventBus&)`；每个 `GameObject` 持有共享 `Input*`；
- `GameObject::onFlush` / `World::flush` / `Scene::flush`；
- `Input::getVector` 与 `ActionEvent`；
- alpha6.0 → alpha7.0 大部分源码兼容；窗口生命周期的旧 `EventType`
  由类型化事件替代，旧的 `onUpdate` 仍可工作。

## 3.2 alpha7.1 新增

alpha7.1 把运行时组装收进引擎：

- `Window` 自动创建并持有 `Renderer` 与 `Input`；
- `Window::renderer()` / `Window::input()`；
- `Stage::window()` / `input()` / `renderer()` / 可选 `setAudio(Audio*)`；
- `my::mainLoop(stage)` 与 `my::runFrame(stage, dt)`；
- `mainLoop` 自动 `stage.apply()`，用户不再手写主循环；
- `Renderer::create` 不再对外公开，改由 `Window` 创建；
- alpha7.0 → alpha7.1 的旧代码需要去掉手工 `Renderer::create` 与
  `Input::attach`，改用 `window.renderer()` / `window.input()`；
- 旧的 `onUpdate`、事件、场景 API 仍可工作。

## 4. 版本历史

| 版本 | 日期 | 主要变更 |
|---|---|---|
| alpha7.1 | 2026-12-08 | Window 自持 Renderer/Input、Stage 运行时访问器、mainLoop/runFrame |
| alpha7.0 | 2026-12-06 | 实例字段轮询、类型化 EventBus、窗口生命周期事件、onFlush(dt, EventBus&)、Input getVector/ActionEvent |
| alpha6.0 | 2026-12-05 | 公共 API 全面 C++ 化；RAII/智能指针；C++ 对象模型；保持 XP 二进制兼容性 |
| alpha5.0 | 2026-11-13 | UI/世界分离；`my_object` 纯类型系统；window 私有 UI 根；scene + stage |
| alpha4.3 | 2026-11-11 | OpenGL 1.4 固定管线；POT 纹理；XP 手柄修复 |
| alpha4.1 | 2026-11-07 | 音频子系统；场景栈；音频/输入集成 |
| alpha3.x | - | UI 控件、相机显示区域、文本、事件派发 |
| alpha1.x | - | 对象系统、窗口、渲染器、纹理、字体 |

## 5. 兼容性检查

提交前至少确认：

- `my::versionString()` 与 `MY_VERSION_STRING` 一致；
- `my::versionNumber()` 与头文件宏一致；
- 所有公共头文件独立编译；
- Debug/Release 构建无 warning；
- `--autotest` 与 `--selftest` 通过；
- PE 子系统 5.1，无 libstdc++/libgcc DLL；
- README/docs 中的版本号同步。
