# Changelog

本文件记录面向用户的版本变更。格式参考 Keep a Changelog，版本号遵循
[docs/versioning.md](docs/versioning.md)。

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

- 离屏 FBO 与场景纹理合成。
- 可替换场景渲染 pass。
- 场景转场辅助 API。
