# microYoukai 代码与文档规范

本规范适用于公共头文件、引擎实现、测试与文档。目标是保持 API、注释与
Markdown 结构一致，减少跨模块阅读成本。

## 1. 语言与标准

- 公共 API 使用 C++14（`-std=gnu++14`）；
- 不使用 C++17 的 `std::filesystem`、`std::optional`、`std::variant`、
  `std::string_view`；
- 引擎与 demo 使用 `-fno-exceptions -fno-rtti`；
- 不使用 C 风格类型转换、`malloc/free` 管理对象生命周期；
- 目标平台包含 Windows XP，禁止依赖 Vista+ API。

## 2. 命名

- 命名空间统一为 `my`；
- 类型使用 `CamelCase`：`GameObject`、`UiNode`、`CameraView`；
- 函数与方法使用 `camelCase`：`setPosition`、`worldToPixel`；
- 成员变量使用 `trailingUnderscore_`：`children_`、`viewHeight_`；
- 枚举使用 `enum class`，值使用 `CamelCase`：`SceneMode::Additive`；
- 宏仅保留版本号等编译期常量，使用 `MY_` 前缀；
- 公共头文件扩展名 `.hpp`，统一入口保留 `microYoukai.h`。

## 3. 所有权注释

公共 API 必须说明：

- 谁拥有对象（`unique_ptr` / `shared_ptr` / 观察指针）；
- 谁负责销毁；
- 失败行为（返回空指针、`false`、错误字符串）；
- 线程约束（当前全部为主线程）。

示例：

```cpp
/* 成功即把 child 所有权交给本节点。
 * 外部保存的 child 指针变为观察指针。 */
GameObject& addChild(std::unique_ptr<GameObject> child);
```

## 4. 头文件结构

```cpp
/* ===========================================================================
 * include/my/xxx.hpp - 一句话职责
 *
 * 职责：
 *   - ...
 * 所有权：
 *   - ...
 * 约束：
 *   - ...
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_XXX_HPP
#define MICRO_YOUKAI_MY_XXX_HPP

namespace my {
// ...
} /* namespace my */

#endif /* MICRO_YOUKAI_MY_XXX_HPP */
```

- 前向声明优先，避免公共头文件拖入 SDL/OpenGL；
- `Window`、`Renderer` 使用 pimpl 隐藏实现细节；
- 只包含必要的标准库头文件。

## 5. 错误处理

- 构造函数不抛异常；可失败对象使用 `static create()` 返回 `unique_ptr`；
- 资源加载返回 `shared_ptr`，失败返回空；
- 可失败的操作用 `bool`，详细原因写入 `SDL_SetError` 或 `Audio::error()`；
- 不在库内调用 `abort`、`exit` 或抛出异常；
- 失败路径必须保持对象状态一致。

## 6. 实现注释

- 行内注释使用 `//` 或 `/* ... */`，保持与现有文件一致；
- 注释说明不变量、所有权、错误路径和边界条件；
- 分节注释使用：

```cpp
/* --------------------------------------------------------------------------
 * 生命周期
 * -------------------------------------------------------------------------- */
```

## 7. Markdown

- 每个文件只有一个一级标题；
- 代码块标注 `cpp`、`c`、`sh`、`bat`、`text`；
- 示例只使用当前公开 API；
- 文件链接使用相对路径；
- 未实现内容标记 `Current limitation` / `Planned` / `Experimental`。

## 8. 测试

- 新增公开 API 时，至少增加一个 `--autotest` 检查；
- 行为变更时同步更新 `README.md` 与对应 docs；
- 删除 API 时删除所有旧示例与迁移表中的条目。
