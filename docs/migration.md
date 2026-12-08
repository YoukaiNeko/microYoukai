# 从 C API 迁移到 C++ API

> alpha5.0 → alpha6.0

alpha6.0 是破坏性 API 变更：公共头文件不再提供 `my_*` C 函数、结构体布局、
`get/put` 引用计数和 `ops` 行为表。新 API 位于 `namespace my`，使用 C++14。

## 1. 命名对照

| alpha5.0（C） | alpha6.0（C++） |
|---|---|
| `my_object*` | 无直接对应；事件目标为 `my::EventTarget*` |
| `my_game_obj*` / `my_world*` | `my::GameObject*` / `my::World*` |
| `my_ui_node*` / `my_ui*` | `my::UiNode*` / `my::Ui*` |
| `my_ui_widget*` / `my_ui_panel*` | `my::UiWidget*` / `my::UiPanel*` |
| `my_ui_label*` / `my_ui_button*` / `my_ui_slider*` | `my::UiLabel*` / `my::UiButton*` / `my::UiSlider*` |
| `my_text*` / `my_font*` / `my_texture*` | `my::Text*` / `my::Font*` / `my::Texture*` |
| `my_camera*` / `my_camera_view*` | `my::Camera*` / `my::CameraView*` |
| `my_window*` / `my_renderer*` | `my::Window*` / `my::Renderer*` |
| `my_scene*` / `my_stage*` | `my::Scene*` / `my::Stage*` |
| `my_dispatcher*` / `my_ui_dispatcher*` | `my::Dispatcher*` / `my::UiDispatcher*` |
| `my_input*` / `my_audio*` | `my::Input*` / `my::Audio*` |
| `my_sound*` / `my_music*` | `my::Sound*` / `my::Music*` |
| `my_event` / `my_listener*` | `my::Event` / `my::Connection` |

`my_object_type` 的 `type_name` / `release` 不再替代为新的手动类型系统：
行为差异用 C++ 虚函数表达，不再依赖字符串类型名；`Event::target` 的类型是
`my::EventTarget*`。引擎以 `-fno-rtti` 构建，不提供 `typeName()`。

## 2. 生命周期

| alpha5.0 | alpha6.0 |
|---|---|
| `my_game_obj_new()` + `my_object_put()` | `world.emplace<GameObject>(...)`，由父节点独占 |
| `my_object_get/put` | 不暴露；树所有权用 `unique_ptr`，资源共享用 `shared_ptr` |
| `my_object_add_child(parent, child)` | `parent.addChild(std::move(child))` |
| `my_object_del_child(child)` | `parent.detachChild(child)` |
| `my_scene_new()` + `my_scene_destroy()` | `std::make_unique<Scene>(...)`，交给 `Stage` |
| `my_stage_replace(stage, scene)` | `stage.replace(std::move(scene))` |
| `my_object_listen()` + `my_object_unlisten()` | `Connection c = obj.listen(...)`，析构自动摘除 |
| `my_input_attach()` + `my_input_detach()` | `my::Input& input = window.input()`（Window 自动 attach） |
| `my_texture_get/put` | `std::shared_ptr<Texture>` |
| `my_font_get/put` | `std::shared_ptr<Font>` |
| `my_sound_get/put` | `std::shared_ptr<Sound>` |
| `my_music_get/put` | `std::shared_ptr<Music>` |

## 3. 行为表 → 虚函数

alpha5.0：
`c
static const my_game_obj_ops ops = {
    &type, init, flush, render, event
};
my_game_obj_init(obj, &ops, ...);`

alpha6.0：
`cpp
class Enemy : public my::GameObject {
public:
    Enemy() : my::GameObject("enemy", 1.0, 1.0) {}
    void onUpdate(float dt) override { /* ... */ }
    bool onEvent(my::Event& ev) override { /* ... */ return false; }
};`

- `init` → 构造函数；
- `flush` → `onUpdate`；
- `render` → `onRender`；
- `event` → `onEvent`；
- `release` → 析构函数。

## 4. 场景钩子

alpha5.0：
`c
static const my_scene_ops ops = { enter, leave, pause, resume, update };
my_scene_set_ops(scene, &ops, app);`

alpha6.0：
`cpp
class MainScene : public my::Scene {
public:
    explicit MainScene(my::Window& window) : my::Scene(window, "main") {}
    void onEnter() override {}
    void onLeave() override {}
    void onPause() override {}
    void onResume() override {}
    void onUpdate(double dt) override {}
};`

## 5. 创建与销毁

```cpp
auto window = my::Window::create("game", 800, 600);
if (!window) {
    return 1;
}

my::Stage stage(*window);
stage.replace(std::unique_ptr<my::Scene>(new MainScene(*window)));

// 退出：stage → window；Renderer/Input 随 Window 释放
return my::mainLoop(stage);
```

`Window::create` / `Audio::create` 失败返回空指针，原因在 `SDL_GetError()`；
`Renderer` 与 `Input` 由 `Window` 自动创建，其余对象通过构造函数创建，
不抛异常（构建使用 `-fno-exceptions`）。

## 6. 二进制与平台

- alpha6.0 不保证与 alpha5.0 的 C ABI 兼容；
- 磁盘资源格式不变：PNG/JPG、WAV/OGG/MP3、TTF；
- 引擎没有自定义存档格式；
- Windows XP 仍是硬性目标：C++14、静态 libstdc++/libgcc、PE 子系统 5.01。

## 7. 迁移检查清单

1. 把所有 `#include "core.h"` / `"game.h"` 改为 `#include "microYoukai.h"`；
2. 把 `my_x_y(obj, ...)` 改成 `obj->y(...)` 或 `my::X::y(...)`；
3. 删除 `get/put/free/destroy`，用作用域和智能指针表达生命周期；
4. 把 `my_object_listen` 的返回值改为 `my::Connection` 成员；
5. 场景改为继承 `my::Scene`，删除 `my_scene_ops`；
6. 世界/UI 子对象改用 `emplace`，不再手动 `new` + `add_child`；
7. 纹理/字体/音频资源改为 `shared_ptr`；
8. 重新编译并运行 `--autotest` 与 `--selftest`。

## 8. alpha6.0 → alpha7.0

alpha7.0 是增量升级，alpha6.0 的源码继续可用：

- `GameObject::onUpdate` 仍会被 `onFlush` 默认调用；
- 新增 `onFlush(double dt, EventBus&)`，用于每帧轮询状态；
- 实例状态就是对象自己的 C++ 字段，持有目标实例即可读取；
- 新增 `EventBus`，玩法边沿事件按 C++ 类型订阅；
- 每个 `GameObject` 持有共享 `Input*`，`Scene::flush` 自动绑定；
- 新增 `Input::getVector` / `ActionEvent`，动作名不写死；
- `Scene::flush(dt, input)` 由应用每帧调用。

## 9. alpha7.0 → alpha7.1

alpha7.1 把运行时组装收进引擎，旧代码按下面几步简化：

```cpp
// alpha7.0
auto renderer = my::Renderer::create(*window);
my::Input input;
my::Connection inputNode = input.attach(*window);
my::Stage stage(*window);
stage.replace(std::unique_ptr<my::Scene>(new MainScene(*window)));
stage.apply();
while (...) { /* 手写主循环 */ }

// alpha7.1
my::Stage stage(*window);
stage.replace(std::unique_ptr<my::Scene>(new MainScene(*window)));
return my::mainLoop(stage);
```

- `Window` 自动创建并持有 `Renderer` / `Input`，使用
  `window.renderer()` / `window.input()`；
- `Renderer::create` 不再公开；
- `Stage` 提供 `window()` / `input()` / `renderer()` / 可选 `audio()`；
- `mainLoop(stage)` 自动 apply、输入泵、更新、渲染与 present；
- 需要自定义循环时改用 `runFrame(stage, dt)`；
- `stage.apply()` 仍可手动调用，但 `mainLoop` 会自动处理。
