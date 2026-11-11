# 版本与兼容性

## 1. 当前版本

```text
Version: alpha4.3
Status:  alpha
Number:  0x00040300
```

公共定义位于 [`include/core/my_version.h`](../include/core/my_version.h)。

```c
#define MY_VERSION_MAJOR  4
#define MY_VERSION_MINOR  3
#define MY_VERSION_PATCH  0
#define MY_VERSION_STATUS "alpha"
#define MY_VERSION_STRING "alpha4.3"
#define MY_VERSION_NUMBER 0x00040300
```

运行时查询：

```c
const char* my_version_string(void);
unsigned int my_version_number(void);
```

## 2. 版本字段语义

| 字段 | 含义 | 当前值 |
|---|---|---|
| major | 不兼容 API 或架构变更 | 4 |
| minor | 向后兼容的功能新增 | 3 |
| patch | 向后兼容的修复 | 0 |
| status | 发布阶段 | alpha |

`MY_VERSION_NUMBER` 的编码为：

```text
0xMMmmpp
  MM = major
  mm = minor
  pp = patch
```

## 3. alpha 阶段约定

alpha4.3 为 alpha 版本，允许以下变更：

- 公共 API 可能重命名或删除；
- 行为语义可能调整；
- ABI 不保证稳定；
- 文档中的 `Current limitation` 可能在后续版本变化。

alpha 阶段的兼容性要求：

1. 已记录在 CHANGELOG 的破坏性变更必须说明迁移方式；
2. 公共头文件中的已删除函数不得继续出现在示例中；
3. 对象所有权变更必须更新 `docs/api.md` 与相关模块文档；
4. 新增公开 API 必须有注释、测试和文档。

## 4. 兼容性基线

| 项目 | 基线 |
|---|---|
| C 标准 | GNU C11 (`-std=gnu11`) |
| 图形 | OpenGL 1.4+ 固定管线，全部纹理为 2 的幂 |
| 平台 | Windows XP+，POSIX |
| 窗口 | 单窗口、单线程 |
| 输入 | SDL2 键盘、鼠标、GameController |
| 字体 | SDL2_ttf |
| 图像 | SDL2_image |
| 音频 | SDL2_mixer 2.0.4，单设备、单音乐流 |

不支持的目标：

- OpenGL 1.1 / GDI Generic 硬件路径（引擎不自动回退；用户可自行提供 Mesa）；
- 非 2 次幂纹理（引擎在加载时转换，调用者不要直接上传 NPOT）；
- 多窗口；
- 多线程渲染；
- 多音频设备、任意循环点或 3D 音频（Current limitation）；
- 离屏 FBO 与可替换渲染管线（Current limitation）。

## 5. 发布检查清单

发布新版本前：

1. 更新 `MY_VERSION_MAJOR/MINOR/PATCH/STATUS/STRING`；
2. 更新 `README.md` 的版本与状态；
3. 更新 `docs/README.md` 的版本；
4. 更新 `CHANGELOG.md`；
5. 执行 `docs/testing.md` 的全部质量门禁；
6. 确认公共头文件可独立编译；
7. 确认无运行期生命周期告警；
8. 确认示例中的函数名与当前 API 一致。

## 6. 版本历史

| 版本 | 日期 | 说明 |
|---|---|---|
| alpha4.3 | 2026-11-11 | OpenGL 1.4 固定管线；POT 纹理；XP 手柄修复；软件渲染交由部署层 |
| alpha4.1 | 2026-11-07 | 音频子系统、性能评估、合批/裁剪、拾取缓存优化、UI 布局修复 |
| alpha4.0 | 2026-11-06 | 场景栈、生命周期、场景 Demo、文档规范、版本 API |
