# microYoukai 文档索引

本目录包含 alpha4.3 的用户文档、API 参考和工程规范。文档面向四类读者：

| 读者 | 建议入口 |
|---|---|
| 首次使用者 | [README.md](../README.md) → [game.md](game.md) |
| 场景栈使用者 | [scene.md](scene.md) → [game.md](game.md) |
| 音频使用者 | [audio.md](audio.md) → [api.md](api.md) |
| 性能调优 | [performance.md](performance.md) → [api.md](api.md) |
| 底层 API 使用者 | [api.md](api.md) → [camera.md](camera.md) |
| 引擎维护者 | [style.md](style.md) → [testing.md](testing.md) → [versioning.md](versioning.md) |

## 文档目录

| 文档 | 类型 | 内容 |
|---|---|---|
| [game.md](game.md) | 指南 | `my_game` 默认对象、场景栈、主循环、回调、UI、手动步进 |
| [scene.md](scene.md) | 指南 | `my_scene_ops`、根场景替换、modal/additive、输入屏障、延迟切换 |
| [api.md](api.md) | 参考 | 公开函数、所有权、错误码、事件、输入、纹理、UI、示例与 FAQ |
| [camera.md](camera.md) | 指南/参考 | `my_scene`、`my_camera`、`my_camera_view`、多机位与坐标换算 |
| [audio.md](audio.md) | 指南/参考 | `my_audio`、`my_sound`、`my_music`、音量总线、淡入淡出、资源生命周期 |
| [performance.md](performance.md) | 评估 | 绘制调用、对象数量、拾取缓存、内存与优化优先级 |
| [my_object.md](my_object.md) | 设计说明 | 对象模型、引用计数、场景树、与 Linux 内核概念的对应 |
| [events.md](events.md) | 设计说明 | 事件分层、捕获/目标/冒泡、通知链、输入焦点 |
| [testing.md](testing.md) | 工程规范 | 构建矩阵、测试分层、质量门禁、截图约定 |
| [versioning.md](versioning.md) | 工程规范 | 版本号规则、兼容性策略、alpha4.3 状态 |
| [style.md](style.md) | 工程规范 | 注释、API 命名、所有权与 Markdown 编写规范 |
| [CHANGELOG.md](../CHANGELOG.md) | 变更记录 | 版本历史、已修复问题与计划项 |

## 版本

当前版本：`alpha4.3`。

版本宏与函数位于 [`include/core/my_version.h`](../include/core/my_version.h)：

```c
MY_VERSION_STRING   /* "alpha4.3" */
MY_VERSION_NUMBER   /* 0x00040300 */
my_version_string()
my_version_number()
```

变更记录见 [CHANGELOG.md](../CHANGELOG.md)。

## 文档维护规则

1. 公共 API 变更必须同步更新至少一个参考文档（`api.md` 或对应模块文档）。
2. 行为变更必须同步更新示例或测试说明。
3. 版本变更必须更新 `README.md`、`CHANGELOG.md` 与 `versioning.md`。
4. 文档中的代码示例应使用当前公开 API，不得引用已删除的函数。
5. 文件内引用使用相对路径；跨目录引用使用可点击的 Markdown 链接。
6. 不记录临时调试信息、个人环境路径或未实现计划，除非明确标记为
   `Planned` 或 `Current limitation`。

## 文档状态

alpha4.3 文档覆盖：

- 公共对象、场景、相机、事件、输入、纹理、音频、字体、UI 与运行时；
- OpenGL 1.4 固定管线、POT 纹理转换与默认内容 UV；
- 系统 OpenGL 1.4+ 要求，以及由部署者手动选择 Mesa 软件渲染的方式；
- 场景栈生命周期与 modal/additive 规则；
- 音频设备、资源、通道、音乐、音量总线与静音降级；
- 对象数量、draw call、拾取缓存与内存的实测性能评估；
- 构建、测试、截图与版本门禁；
- 代码注释与 API 命名规范。

未覆盖：

- 离屏 FBO、场景纹理合成、可替换渲染管线；
- 场景序列化、动画系统、物理系统；
- 任意采样点循环、3D 定位与音频设备热插拔。
