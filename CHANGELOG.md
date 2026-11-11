# Changelog

本文件记录面向用户的版本变更。格式参考 Keep a Changelog，版本号遵循
[docs/versioning.md](docs/versioning.md)。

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
- 离屏 FBO 与场景纹理合成。
- 可替换场景渲染 pass。
- 场景转场辅助 API。
