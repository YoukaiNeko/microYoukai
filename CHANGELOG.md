# Changelog

## [alpha7.1] - 2026-12-08

### Added

- `Vec2` `Vec3` 数乘以及点乘的运算符支持
- `GameObject` 支持通过 `Vec2` 直接设置相对坐标
- `Window` 自动创建并持有 `Renderer` 与 `Input`；新增
  `Window::renderer()` / `Window::input()`；
- `Stage::window()` / `Stage::input()` / `Stage::renderer()`；
- `Stage::setAudio(Audio*)` / `Stage::audio()`：可选、非拥有音频指针；
  `mainLoop` 每帧自动调用 `audio.update()`；
- `my/main_loop.hpp`：`my::mainLoop(stage, maxFrames = 0)` 与
  `my::runFrame(stage, dt)`；
- `mainLoop` 自动执行 `stage.apply()`、输入泵、场景 update/flush/
  updateCameras、UI 布局、渲染、present、关闭检测和帧末 apply；
- `178` 项 `--autotest` 检查。

### Changed

- 构建布局改为 `build/<Debug|Release>/{lib,include,bin}`：每个配置目录都是
  可直接打包上传 GitHub Release 的自包含 SDK（静态库 + 依赖库导入库/静态库 +
  引擎与依赖库头文件 + 依赖运行时文件）；
- 根 Makefile 只负责生成并打包静态库；demo 与 humanization 各自维护自己的
  `build/<cfg>/`，只编译自己的可执行文件，头文件/链接库/运行期文件全部取自
  引擎包 `build/<cfg>/{include,lib,bin}`（除编译器外不引用 `win32sdk/`）；
- 依赖库 `bin/` 下的全部文件（DLL 与 `LICENSE.*.txt` 声明）随引擎包发布，
  并复制到各子项目自己的 `build/<cfg>/bin/`；
- 用户运行时简化为：创建 Window → 绑定 Input → 创建 Stage → 设置根场景 →
  `my::mainLoop(stage)`；
- `Renderer::create` 不再对外公开，由 `Window` 在 GL 上下文有效期内创建、
  持有和销毁；
- `Window::shutdown()` 按 Input → Renderer → UI/事件 → GL/窗口的顺序释放；
- 版本号更新为 `alpha7.1`（`0x00070100`）。

### Removed

- 用户侧手写的 Renderer 创建、Input attach 与默认主循环样板代码。

## [alpha7.0] - 2026-12-06

### Added

- `EventBus`：按 C++ 类型订阅/发送玩法边沿事件，不依赖 RTTI；
- `GameObject::onFlush(double dt, EventBus&)`、`World::flush`、`Scene::flush`；
  每个 `GameObject` 持有共享 `Input*`；
- `Input::getVector`：四向动作名由使用者注册，不写死方向；
- `ActionEvent` 与 `Input::setEventBus`：按键按下/松开的边沿事件；
- `Input::axis` 支持按钮动作；
- `Vec2` 值类型；
- 实例状态直接使用 C++ 字段，引擎不复制状态存储；
- `my/window_events.hpp`：`WindowCloseEvent`、`WindowResizeEvent`、
  `WindowFocusEvent`、`WindowPointerEvent`、`GamepadConnectionEvent`；
- `Window::events()`：窗口生命周期边沿事件总线；标题栏 X 与 Alt+F4 统一为
  一个 `WindowCloseEvent`，默认接受并关闭，`*accepted = false` 可取消；
- `Window::focused()` / `pointerInside()` / `cancelClose()`；
- `Input::attach(Window&)` / `Input::detach()`：同时订阅窗口焦点、指针离开
  与手柄断开事件；
- `171` 项 `--autotest` 检查。

### Changed

- 每帧顺序明确为 `Scene::update` → `Scene::flush` → `Scene::updateCameras`；
- 窗口关闭/缩放/焦点/指针进出/手柄插拔不再走树形 `EventType`，改为
  `Window::events()` 的类型化事件；原始键鼠/文本仍走树形派发；
- 窗口生命周期事件在本帧原始输入之后发出，保证失焦/离开窗口时状态清理
  顺序正确；
- 窗口不再默认把 ESC 当作关闭键；ESC 由使用者注册成 `Input` 动作；
- `GameObject::onFlush` 默认转调旧的 `onUpdate`，保持兼容；
- 版本号更新为 `alpha7.0`（`0x00070000`）。

### Removed

- `EventType::Quit`、`Resize`、`WindowEnter`、`WindowLeave`、
  `GamepadAdded`、`GamepadRemoved`；窗口生命周期改用类型化事件。

### Fixed

- 鼠标离开窗口只清理鼠标状态，不再清空键盘按键状态。

## [alpha6.0] - 2026-12-05

### Changed

- 公共 API 全面迁移到 C++14，统一 `namespace my`；删除 `my_*` C 函数与
  公共结构体布局。
- 对象模型改为 C++ 继承 + 虚函数：`EventTarget` → `GameObject` / `UiNode`；
  删除 `typeName()`、`magic`、首成员继承、`MY_CONTAINER_OF` 与 `ops` 行为表。
- 生命周期改为 RAII：树节点 `unique_ptr`、纹理/字体/音效/音乐
  `shared_ptr`、监听器/通知链 `Connection`。
- 构造改用 `Window::create` / `Renderer::create` / `Audio::create`；
  失败返回空指针，原因在 `SDL_GetError()` / `Audio::error()`。
- 场景改为继承 `Scene` 并覆写 `onEnter/onLeave/onPause/onResume/onUpdate`；
  `Stage` 以 `unique_ptr<Scene>` 独占并延迟 `apply()`。
- 默认相机改为 world 下的普通 `GameObject`；一个场景可以创建多个
  `Camera` 与 `CameraView`，渲染循环遍历 `scene.views()`。
- UI 创建改由 `Ui::emplace<T>()` 注入 `Ui&`；世界对象使用
  `GameObject::emplace<T>()`。
- 音频资源改为共享所有权；`Sound`/`Music` 不再有 `get/put`。
- 构建改用 `g++ -std=gnu++14 -fno-exceptions -fno-rtti`，保留 Windows XP
  静态运行时与 PE 子系统 5.1。
- demo、autotest、selftest 全部重写为 C++；公共头文件拆分为
  `include/my/*.hpp`，统一入口仍为 `include/microYoukai.h`。
- 版本号更新为 `alpha6.0`（`0x00060000`）。

### Removed

- 全部旧 C API：`my_object_*`、`my_game_obj_*`、`my_ui_*`、`my_scene_*`、
  `my_stage_*`、`my_window_*`、`my_renderer_*`、`my_audio_*` 等。
- 引用计数 `get/put`、`destroy/free`、`my_object_type::release`。
- `my_list_head`、`my_listener`、`my_notifier` 公共结构体。
- `include/core/`、`include/game/`、`src/*.c`、`test/demo/*.c`。

### Added

- `include/my/*.hpp` C++ 公共头文件（22 个，加 `microYoukai.h` 共 23 个）。
- `docs/migration.md`：alpha5.0 → alpha6.0 迁移对照。
- `Connection`：监听器与输入通知链的 RAII 句柄。
- `UiDispatcher` / `Dispatcher` 的 C++ 队列、拾取缓存与对象失效清理。
- 123 项 `--autotest` 检查；Debug/Release 均通过。
- XP 二进制检查命令与 PE 5.1 验证。

### Fixed

- 修复中文输入法/文本输入默认开启时吞掉 WASD 键的问题：`Window` 默认
  `SDL_StopTextInput()`，需要文字输入时调用 `setTextInputEnabled(true)`。
- 键盘绑定同时匹配 keycode 与 scancode，输入法只给出 scancode 时仍可移动。
- 修复 C 版本场景析构时派生 `leave` 钩子不执行导致的 UI 层残留；
- 修复对象销毁后派发器 `focus/hover/pressed` 悬垂指针；
- 修复窗口关闭时游戏手柄槽位泄漏；
- 修复通知链比派发器活得久时的 detach 悬垂调用。

## [alpha5.0] - 2026-11-13

### Added

- `my_object_type`：`type_name` + `release`，`my_object` 收缩为纯类型系统。
- `my_game_obj_ops`：世界对象的 init/flush/render/event 行为表。
- `my_ui_node` 与 `my_ui_node_ops`：像素 UI 节点、绝对像素矩形、像素 z。
- `my_world`：独立的 `my_game_obj` 世界根。
- `my_scene` 上下文：强引用 world/ui/camera/view，不再继承 `my_game_obj`。
- `my_stage`：轻量场景栈，支持 push/pop/replace、modal/additive、延迟切换。
- UI 层 attach/detach：scene enter 时挂到 `window->ui_root`，leave 时摘除。
- 场景自有 camera + fullscreen camera_view；additive 场景可独立相机。
- `my_ui_dispatcher`：像素 UI 事件派发器，与世界派发器分离。
- `my_renderer_draw_ui(my_ui_node*)`：像素 UI pass。
- `my_renderer_draw_world(my_game_obj*)`：世界 pass。
- `my_text` 改为 `my_ui_node`，尺寸直接使用 TTF 像素尺寸。
- 截图检查：菜单、世界 HUD、modal 暂停层。

### Changed

- `my_window` 继承 `my_object`，私有持有 `my_ui* ui_root`；不再继承
  `my_game_obj`。
- `my_window` 的视口米数改为显式 `view_width` / `view_height`。
- `my_scene_new` 创建 world + UI 层 + camera + view；`my_scene_new_ui` 创建
  纯 UI modal 场景。
- `my_scene` 的 world/ui/camera 不再作为 `my_object` 子节点。
- `my_camera_view` 强引用 camera/world，默认 z=-1000，通过应用层事件路由
  路由世界事件。
- `my_input_attach` 改为挂到 `my_ui_dispatcher*`。
- `my_object_add_child` 只做链接；分支包装函数负责 activate/拾取失效。
- `my_object_free` 不再依赖事件系统；派生 release 调用
  `my_event_object_cleanup()`。
- demo 改为手动组装 window/renderer/stage/scene/UI/input/audio。
- 版本号更新为 `alpha5.0`（`0x00050000`）。
- README、API、场景、事件、相机、音频、性能、测试与版本文档同步重写。

### Removed

- `my_game`、`my_game_*` 全部 API。
- 世界空间 `my_button`、`my_slider`（像素 UI 控件保留）。
- `my_object_ops`。
- `my_window` 的 `my_game_obj` 基类。
- `my_scene` 的世界根身份。
- `my_object` 的 `pick_version` 与行为回调。
- `my_camera_view` 对 `my_scene` 的强引用。

### Fixed

- 修复 UI 文本/按钮依赖像素/米换算导致的布局抖动和重复 dirty。
- 修复 modal 下层 UI 被隐藏、输入穿透和 camera_view 绑定错误。
- 修复窗口监听器在 UI 派发器根下收不到 ESC/关闭事件的问题。
- 修复场景自身监听器（滚轮缩放）在 world 派发器根下收不到事件的问题。
- 修复 pause 对话框 z 高于标题文字导致遮挡的问题。

## [alpha4.3] - 2026-11-11

### Added

- `my_texture_tex_width` / `my_texture_tex_height`：查询实际上传的 POT 纹理
  尺寸；`my_texture_width` / `height` 继续返回原始内容尺寸。
- `my_window_gamepad_count` / `my_window_gamepad_name`：查询实际打开的手柄
  数量和 SDL 名称，便于 Windows XP 上排查设备识别问题。
- `my_window_new` 在创建上下文后检查 `GL_VERSION`，低于 OpenGL 1.4 时返回
  `NULL`，错误信息说明最低版本要求。
- `--autotest` 新增非 2 次幂表面转 POT、默认内容 UV、透明布局节点跳过和
  POT 纹理尺寸检查。

### Changed

- 渲染器最低要求从 OpenGL 2.0 / GLSL 1.10 降到 **OpenGL 1.4 固定管线**；
  移除运行期 GLSL 程序、GL 2.0 入口点表和顶点属性数组。
- 渲染器改用 `glMatrixMode` / `glLoadMatrixf`、`glTexEnvi(GL_MODULATE)` 和
  客户端顶点数组；批处理、z 排序与相机裁剪行为保持不变。
- 所有纹理强制为 2 的幂。非 2 次幂图片不缩放，按 OpenGL 原点正确翻转后放在
  透明 POT 画布左下角；`my_game_obj_set_texture` 默认把 UV 设为内容矩形，
  图集可用 `my_game_obj_set_uv` 覆盖。
- 版本号更新为 `alpha4.3`（`0x00040300`）。
- 引擎不内置软件渲染后端或自动回退；需要软件 OpenGL 时由用户自行提供
  `opengl32.dll`（Windows）或设置 Mesa 环境变量（类 Unix）。
- Demo 的 `main.c` 拆分为入口、场景、自动测试、自检和工具五个编译单元。
- README、API、版本、性能、测试和 Demo 文档同步更新。

### Removed

- 移除 `my_window_software_gl()`、`MICRO_YOUKAI_FORCE_SOFTWARE`、
  `MICRO_YOUKAI_SOFTWARE_GL`、`MICRO_YOUKAI_GL_PROBE`、`--software`、demo
  构建中的 Mesa 复制步骤以及仓库内的 Mesa 副本。软件渲染改为部署层面的选择。

### Fixed

- 修复透明布局节点（`alpha == 0`）被渲染器当作内存错误，导致同一批次后的
  对象不再绘制的问题；现在透明节点会跳过，后续对象继续绘制。该问题此前会
  让菜单标题等透明容器后的控件不显示。
- 修复 Windows XP 上 Xbox 兼容手柄无法控制的问题：SDL 2.0.22 默认启用的
  RAWINPUT 手柄驱动在 XP 上无法枚举设备（SDL issue #6400）；Windows 构建
  现在关闭该驱动，改走 DirectInput/XInput，并自动加载当前目录的
  `gamecontrollerdb.txt`。
- 对没有 SDL 映射、名称含 Xbox/XInput/360 的第三方手柄补标准 DirectInput
  兜底映射，覆盖左摇杆、面键、肩键、D-pad 和 Start/Back。

## [alpha4.1] - 2026-11-07

### Added

- 音频子系统 `my_audio`：SDL2_mixer 后端、OGG/MP3 解码器初始化、设备打开与
  关闭、静音降级。
- 音频资源类型 `my_sound` 与 `my_music`，引用计数与播放期临时引用。
- 音效通道：播放、循环、停止、暂停、恢复、通道音量、淡入、淡出、全体控制。
- 音乐流：播放、循环、停止、暂停、恢复、音量、淡入、淡出。
- 音量总线：`MASTER`、`MUSIC`、`SFX`、`UI`，支持运行期调整。
- `my_audio_load_sound_rw` / `my_audio_load_music_rw`，支持从 `SDL_RWops`
  加载，为后续资源包与内存资源预留入口。
- `my_game_audio` 与 `my_game` 生命周期集成；`my_game_step` 自动调用
  `my_audio_update`。
- Demo 使用内存合成的 WAV 生成按钮音效；`--autotest` 覆盖音频资源、通道、
  音乐、错误文本与静音降级。

### Changed

- 版本号更新为 `alpha4.1`（`0x00040100`）。
- `my_game` 默认对象新增 `my_audio`；销毁顺序为场景栈、UI、音频、camera、
  input、renderer、window。
- `my_object.h` 新增 `MY_EIO` 与 `MY_ENODEV` 错误码。
- README、API 手册、场景指南、测试规范、版本规范新增音频章节与索引。
- 新增性能评估文档，记录对象数量、绘制调用、拾取缓存和内存数据。

### Fixed

- 修复 UI 布局在像素/米换算末位差异下每帧重复调用 `set_size` /
  `set_position`，导致拾取缓存失效和子树重复标脏的问题。
- 修复 `my_ui_label`、`my_ui_button`、`my_ui_slider` 每帧无条件
  `set_anchor` 的同类问题。
- `my_text_set_ppm` 在 ppm 未变化时不再重复计算文本尺寸。

### Performance

- 渲染器改为按连续纹理段合批：顶点在 CPU 侧变换到世界空间，逐顶点上传
  颜色；同纹理对象从每对象一次 draw call 降为每批一次。
- 相机 pass 增加世界包围圆裁剪；屏幕外对象不进入排序和批次。
- 拾取缓存改为根子树局部版本；位置/旋转/缩放/锚点变化不再使缓存失效，
  只有 z、可见性、可拾取性和树结构变化才重建。
- UI 布局重复 setter 修复后，静态 UI 不再每帧让拾取缓存失效。
- 性能评估显示 50,000 静态对象 step 从约 34.8 ms 降至约 24.6 ms，
  “移动 + 每帧拾取”从约 54.8 ms 降至约 34.7 ms。

### Tests

- `--autotest` 新增音频设备格式、OGG 解码器、内存 WAV、音效通道、音量、
  暂停/恢复/停止、音乐流与错误路径检查。
- `--autotest` 新增同纹理合批、相机屏幕外裁剪、移动不重建拾取缓存和 z 变化
  重建检查。
- 自动测试在未指定驱动时使用 SDL dummy 音频驱动，保证无声卡环境可运行。

## [alpha4.0] - 2026-11-06

### Added

- 场景生命周期 `my_scene_ops`：`enter`、`leave`、`pause`、`resume`、`update`。
- 场景状态查询：`my_scene_entered`、`my_scene_paused`、`my_scene_active`、
  `my_scene_get_mode`、`my_scene_update_count`。
- 场景栈 API：`my_game_push_scene`、`my_game_pop_scene`、
  `my_game_replace_scene`、`my_game_apply_scene_changes`、
  `my_game_dispatch_event`。
- 场景栈查询：`my_game_scene_count`、`my_game_scene_at`、
  `my_game_top_scene`。
- `my_camera_view` 可替换世界事件出口：
  `my_camera_view_set_event_fn` / `my_camera_view_get_event_fn`。
- `my_game_obj_visible` 查询接口。
- 版本模块：`my_version_string`、`my_version_number`。
- 文档索引、代码规范、测试规范与版本规范。

### Changed

- `my_game` 从单一默认场景升级为场景栈；根场景替换、additive 与 modal
  分层由运行时统一管理。
- modal 场景会暂停下层 update 并阻断下层输入，但继续渲染下层。
- 场景切换在帧尾统一应用，避免在事件或 update 回调中销毁场景。
- `my_game_free` 先销毁场景栈，再销毁 UI，保证场景 leave 回调仍可访问 UI。
- `my_game_scene_at` 的参数改为 `const my_game*`。
- `my_camera_view_set_scene` 接受 `NULL`，用于清除场景引用。
- Demo 重做为开始菜单、游戏世界、暂停 modal、additive 调试层四个场景。
- Demo 移除旧世界按钮/滑块、旧设置菜单、全屏开关、第二 camera view、
  `--texture` 与 `--settings` 参数。

### Fixed

- 修复 `my_game_free` 在场景 leave 回调访问已销毁 UI 的顺序问题。
- 修复 demo 的 ESC 被窗口默认关闭监听器抢先处理的问题。
- 修复场景替换在容量分配失败时可能丢失根场景的问题。
- 修复 `my_game_free` 期间场景回调继续排队切换的问题。
- 修复场景栈根场景替换、modal 叠加、additive 输入派发和 UI 焦点清理的
  边界行为。

### Tests

- `--autotest` 扩展到场景生命周期、延迟切换、modal 输入屏障、additive
  并行更新、输入顺序、F3/ESC、UI 按钮、全栈替换、压栈弹栈压力与关闭清理。
- 新增版本字符串与数值检查。
- Debug 与 Release 构建通过；`autotest` 0 失败；`selftest` 0 失败、0 警告。

## [Unreleased]

### Planned

- 音频组/场景组：离开场景时只停止该组的声音。
- 任意采样点循环与双音乐交叉淡化。
- 2D 定位、距离衰减与 listener。
- 可替换场景渲染 pass。
- 场景转场辅助 API。
