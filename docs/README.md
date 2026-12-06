# microYoukai 文档索引

本目录包含 alpha7.0 的用户文档、API 参考和工程规范。

| 读者 | 建议入口 |
|---|---|
| 首次使用者 | [README.md](../README.md) → [game.md](game.md) |
| 从 C 版本迁移 | [migration.md](migration.md) |
| 场景/UI 架构 | [scene.md](scene.md) → [game.md](game.md) |
| 底层 API 使用者 | [api.md](api.md) → [camera.md](camera.md) |
| 音频使用者 | [audio.md](audio.md) → [api.md](api.md) |
| 性能调优 | [performance.md](performance.md) → [api.md](api.md) |
| 引擎维护者 | [style.md](style.md) → [testing.md](testing.md) → [versioning.md](versioning.md) |

## 文档目录

| 文档 | 类型 | 内容 |
|---|---|---|
| [game.md](game.md) | 指南 | Window/Renderer/Stage/Scene 运行时、主循环、UI、输入、释放顺序 |
| [scene.md](scene.md) | 指南 | Scene 上下文、Stage、modal/additive、场景 UI 层、多相机 |
| [api.md](api.md) | 参考 | C++ 类、所有权、事件、输入、纹理、UI、示例 |
| [migration.md](migration.md) | 迁移 | C API → C++ API 命名/所有权对照 |
| [camera.md](camera.md) | 指南/参考 | `Camera`、`CameraView`、坐标换算、多机位 |
| [audio.md](audio.md) | 指南/参考 | `Audio`、`Sound`、`Music`、音量总线、生命周期 |
| [performance.md](performance.md) | 评估 | 绘制调用、拾取缓存、内存与优化优先级 |
| [event_target.md](event_target.md) | 设计说明 | EventTarget、树所有权、监听器、共享资源 |
| [events.md](events.md) | 设计说明 | 状态/事件分离、世界/UI 派发器、EventBus、输入映射 |
| [testing.md](testing.md) | 工程规范 | 构建矩阵、测试分层、XP 二进制检查 |
| [versioning.md](versioning.md) | 工程规范 | 版本号规则、兼容性策略、alpha7.0 状态 |
| [style.md](style.md) | 工程规范 | C++ 命名、所有权注释、错误处理、Markdown 规范 |
| [CHANGELOG.md](../CHANGELOG.md) | 变更记录 | 版本历史、已修复问题与计划项 |

## 版本

当前版本：`alpha7.0`。

```cpp
MY_VERSION_STRING   // "alpha7.0"
MY_VERSION_NUMBER   // 0x00070000
my::versionString()
my::versionNumber()
```

变更记录见 [CHANGELOG.md](../CHANGELOG.md)。

## alpha7.0 阅读顺序

1. [game.md](game.md)：应用如何组装运行时；
2. [scene.md](scene.md)：场景上下文与 stage；
3. [event_target.md](event_target.md)：事件目标与所有权；
4. [events.md](events.md)：窗口生命周期事件、两套派发器与输入；
5. [camera.md](camera.md)：camera view 的像素/世界换算；
6. [migration.md](migration.md)：从 alpha5.0 迁移；
7. [testing.md](testing.md)：构建与验收命令。
