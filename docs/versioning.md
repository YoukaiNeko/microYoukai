# 版本与兼容性

## 1. 当前版本

```text
Version: alpha5.0
Status:  alpha
Number:  0x00050000
```

公共定义位于 [`include/core/my_version.h`](../include/core/my_version.h)。

```c
#define MY_VERSION_MAJOR  5
#define MY_VERSION_MINOR  0
#define MY_VERSION_PATCH  0
#define MY_VERSION_STATUS "alpha"
#define MY_VERSION_STRING "alpha5.0"
#define MY_VERSION_NUMBER 0x00050000
```

运行时查询：

```c
const char* my_version_string(void);
unsigned int my_version_number(void);
```

## 2. 编号规则

```text
0xMMmmpp
  MM = major
  mm = minor
  pp = patch
```

alpha 阶段的版本号仍使用同一编码。alpha5.0 表示：

- 一次破坏性架构升级；
- 公共 API 与 alpha4.x 不保证源码兼容；
- 旧运行时 `my_game` 被移除；
- 场景、窗口、UI 的所有权模型重新定义。

## 3. alpha5.0 兼容性

允许的变更：

- 删除或重命名 alpha4.x 的公共类型/函数；
- 调整结构体布局；
- 调整所有权和引用计数契约；
- 调整事件派发与渲染顺序；
- 调整场景栈 API。

alpha5.0 明确移除：

- `my_game`、`my_game_*`；
- 世界空间 `my_button` / `my_slider`；
- `my_object_ops`（拆分为 `my_object_type` + 分支 ops）；
- `my_window` 的 `my_game_obj` 基类；
- `my_scene` 的世界根身份；
- `my_camera_view` 对 `my_scene` 的强引用。

alpha5.0 明确新增/替换：

- `my_object_type`：`type_name` + `release`；
- `my_game_obj_ops`、`my_ui_node_ops`；
- `my_ui_node`；
- `my_world`；
- `my_scene` 上下文（world/ui/camera/view）；
- `my_stage` 场景栈；
- 世界派发器与 UI 派发器分离；
- `my_renderer_draw_world` / `my_renderer_draw_ui(my_ui_node*)`。

## 4. 版本历史

| 版本 | 日期 | 主要变更 |
|---|---|---|
| alpha5.0 | 2026-11-13 | UI/世界分离；`my_object` 纯类型系统；window 私有 UI 根；scene 上下文 + stage；移除 `my_game` |
| alpha4.3 | 2026-11-11 | OpenGL 1.4 固定管线；POT 纹理；XP 手柄修复；软件渲染交由部署层 |
| alpha4.1 | 2026-11-07 | 音频子系统；场景栈；音频/输入集成 |
| alpha3.x | - | UI 控件、相机显示区域、文本、事件派发 |
| alpha1.x | - | 对象系统、窗口、渲染器、纹理、字体 |

## 5. 兼容性检查

提交前至少确认：

- `my_version_string()` 与 `MY_VERSION_STRING` 一致；
- `my_version_number()` 与头文件宏一致；
- 所有公共头文件独立编译；
- Debug/Release 构建无 warning；
- `--autotest` 与 `--selftest` 通过；
- README/docs 中的版本号同步。
