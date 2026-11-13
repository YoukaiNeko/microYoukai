# 构建与测试规范

本文定义 alpha5.0 的构建矩阵、测试分层与质量门禁。

## 1. 构建矩阵

| 配置 | 库 | Demo | 编译器设置 |
|---|---|---|---|
| Debug | `lib/Debug/libmicroYoukai.a` | `test/demo/bin/Debug/microYoukai.exe` | `-O0 -g` |
| Release | `lib/Release/libmicroYoukai.a` | `test/demo/bin/Release/microYoukai.exe` | `-O2`，Windows 下 `-mwindows` |
| POSIX | `lib/<cfg>/libmicroYoukai.a` | `test/demo/bin/<cfg>/microYoukai` | 由 `configure` 生成 `config.mk` |

Windows 构建要求：

- 使用仓库自带 MinGW；
- PE 子系统版本 5.01；
- 运行期 DLL 由 demo Makefile 复制；
- SDL2、SDL2_image、SDL2_ttf、SDL2_mixer、OpenGL 1.4+（固定管线、POT 纹理）；
- 引擎链接 `-lopengl32`；需要软件渲染时由测试者手动把 Mesa DLL 放到 exe 旁。

## 2. 测试分层

### 2.1 编译门禁

- 引擎 Debug/Release 无 warning；
- demo Debug/Release 无 warning；
- 26 个公共头文件逐个独立编译：

```sh
for h in $(find include -name '*.h'); do
  gcc -std=gnu11 -Wall -Wextra -Iinclude \
      $(pkg-config --cflags sdl2 SDL2_image SDL2_ttf SDL2_mixer) \
      -fsyntax-only -x c "$h" || exit 1
done
```

### 2.2 `--selftest`

覆盖：

- SDL video/audio 初始化；
- SDL2_image BMP 往返；
- SDL2_ttf 字体渲染；
- SDL2_mixer 解码器与设备；
- iconv/gettext；
- OpenGL 上下文与版本；
- 事件循环。

### 2.3 `--autotest`

`--autotest` 在创建运行时对象之前把 `SDL_AUDIODRIVER` 设为 `dummy`（若调用者
尚未设置），避免真实声卡/驱动影响测试稳定性。

alpha5.0 覆盖：

- `my_object` 纯类型系统：类型名、对象图、add/del/destroy；
- `my_window` 继承 `my_object`，私有 UI 根不在窗口子节点中；
- 场景上下文：world/ui/camera/view 所有权；
- 场景 UI 层 attach/detach；
- stage 延迟 replace、push、pop；
- modal：`world == NULL`、下层暂停但 entered、UI 层保持、输入屏障；
- additive：下层继续 update/input/render、各自 camera/view；
- 像素 UI 命中、按钮点击、`camera_view` 把 ESC 转发到 stage；
- 绘制 world + UI；
- 根场景不可 pop、NORMAL 不可 push；
- 临时 UI 层 attach/detach 与销毁；
- 帧循环与关闭。

### 2.4 视觉检查

demo 截图至少检查：

- 菜单 UI 文本、按钮、背景；
- 世界 HUD 与 Pause 按钮；
- modal 暂停对话框在 HUD 之上、世界之下变暗；
- additive 调试层不与下层错位。

## 3. 质量门禁

提交前：

1. `make clean && make demo`：无 warning；
2. `make demo-release`：无 warning；
3. `--selftest`：0 fail / 0 warn；
4. `--autotest`：0 failures；
5. Release `--autotest`：0 failures；
6. 26 个公共头文件独立编译；
7. 文档版本与 `MY_VERSION_STRING` 一致。

## 4. alpha5.0 当前结果

```text
Debug build           : clean, no warnings
Release build         : clean, no warnings
--selftest            : PASS (0 fail, 0 warn)
--autotest (Debug)    : 95 checks, 0 failures
--autotest (Release)  : 95 checks, 0 failures
public headers        : 26/26 compile independently
screenshots           : menu / play HUD / modal pause checked
```

## 5. 失败排查

- `my_window_new` 失败：先看 `SDL_GetError()`；GL 版本必须 >= 1.4；
- 场景切换后指针失效：`push/replace` 成功后场景归 stage 所有，应用只保留弱引用；
- UI 点击无效：确认 `my_ui_update(window->ui_root)` 在事件泵之前/上一帧已执行；
- modal 下层仍响应：确认应用层事件路由遍历 stage，并在 modal 层停止；
  modal 场景处于栈顶；
- 退出时崩溃：确认释放顺序是 stage -> input -> audio -> renderer -> window。
