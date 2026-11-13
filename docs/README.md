# microYoukai 文档索引

本目录包含 alpha5.0 的用户文档、API 参考和工程规范。

| 读者 | 建议入口 |
|---|---|
| 首次使用者 | [README.md](../README.md) → [game.md](game.md) |
| 场景/UI 架构 | [scene.md](scene.md) → [game.md](game.md) |
| 底层 API 使用者 | [api.md](api.md) → [camera.md](camera.md) |
| 音频使用者 | [audio.md](audio.md) → [api.md](api.md) |
| 性能调优 | [performance.md](performance.md) → [api.md](api.md) |
| 引擎维护者 | [style.md](style.md) → [testing.md](testing.md) → [versioning.md](versioning.md) |

## 文档目录

| 文档 | 类型 | 内容 |
|---|---|---|
| [game.md](game.md) | 指南 | window/renderer/stage/scene 手动运行时、主循环、UI、输入、释放顺序 |
| [scene.md](scene.md) | 指南 | scene 上下文、stage、modal/additive、场景 UI 层、多相机 |
| [api.md](api.md) | 参考 | 公开函数、所有权、错误码、事件、输入、纹理、UI、示例 |
| [camera.md](camera.md) | 指南/参考 | `my_camera`、`my_camera_view`、坐标换算、多机位 |
| [audio.md](audio.md) | 指南/参考 | `my_audio`、`my_sound`、`my_music`、音量总线、生命周期 |
| [performance.md](performance.md) | 评估 | 绘制调用、对象数量、拾取缓存、内存与优化优先级 |
| [my_object.md](my_object.md) | 设计说明 | 纯类型系统、引用计数、对象图、分支 ops |
| [events.md](events.md) | 设计说明 | 世界/UI 派发器、捕获/目标/冒泡、通知链、输入焦点 |
| [testing.md](testing.md) | 工程规范 | 构建矩阵、测试分层、质量门禁、截图约定 |
| [versioning.md](versioning.md) | 工程规范 | 版本号规则、兼容性策略、alpha5.0 状态 |
| [style.md](style.md) | 工程规范 | 注释、API 命名、所有权与 Markdown 编写规范 |
| [CHANGELOG.md](../CHANGELOG.md) | 变更记录 | 版本历史、已修复问题与计划项 |

## 版本

当前版本：`alpha5.0`。

```c
MY_VERSION_STRING   /* "alpha5.0" */
MY_VERSION_NUMBER   /* 0x00050000 */
my_version_string()
my_version_number()
```

变更记录见 [CHANGELOG.md](../CHANGELOG.md)。

## alpha5.0 阅读顺序

1. [game.md](game.md)：先看应用如何组装运行时；
2. [scene.md](scene.md)：理解 scene 上下文与 stage；
3. [my_object.md](my_object.md)：纯类型系统与分支 ops；
4. [events.md](events.md)：UI 世界两套派发器如何协作；
5. [camera.md](camera.md)：camera_view 的像素/世界换算；
6. [testing.md](testing.md)：构建与验收命令。
