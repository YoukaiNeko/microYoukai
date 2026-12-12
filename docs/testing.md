# 构建与测试规范

本文定义 alpha7.1 的构建矩阵、测试分层与质量门禁。

## 1. 构建矩阵

| 配置 | 库 | Demo | 编译器设置 |
|---|---|---|---|
| Debug | `build/Debug/lib/libmicroYoukai.a` | `test/demo/build/Debug/bin/microYoukai.exe` | `-O0 -g` |
| Release | `build/Release/lib/libmicroYoukai.a` | `test/demo/build/Release/bin/microYoukai.exe` | `-O2` |
| POSIX | `build/<cfg>/lib/libmicroYoukai.a` | `test/demo/build/<cfg>/bin/microYoukai` | 由 `configure` 生成 `config.mk` |

每个 `build/<cfg>/` 都是自包含目录：`lib/`（静态库 + 依赖库导入库/静态库）、
`include/`（公共头文件与依赖库头文件合并后的副本）、`bin/`（依赖运行时文件与
`LICENSE.*.txt` 声明文件）、`obj/`（目标文件）。
引擎的 `bin/` 装的是依赖运行时；demo / humanization 的 `bin/` 装的是可执行文件
加同一组依赖运行时文件。

Windows Release demo 使用 `-mwindows`，子系统为 Windows GUI，不创建控制台窗口。
需要在终端查看 `--autotest` / `--selftest` 输出时，使用 Debug 版本。

Windows 构建要求：

- 使用仓库自带 MinGW（TDM-GCC 5.1）；
- `-std=gnu++14 -fno-exceptions -fno-rtti`；
- `-D_WIN32_WINNT=0x0501 -DWINVER=0x0501`；
- PE 子系统版本 5.01；
- `-static-libgcc -static-libstdc++`；
- 运行期 DLL 由各项目 Makefile 从引擎包的 `build/<cfg>/bin/` 复制到自己的
  `build/<cfg>/bin/`（含 LICENSE 声明）；子项目除编译器外不引用 `win32sdk/`；
- SDL2、SDL2_image、SDL2_ttf、SDL2_mixer、OpenGL 1.4+。

## 2. 公共头文件独立编译

每个公共头文件都应能单独编译：

```bat
for %h in (include\my\*.hpp) do
  win32sdk\MinGW\bin\g++.exe -std=gnu++14 -Iinclude -fsyntax-only %h
win32sdk\MinGW\bin\g++.exe -std=gnu++14 -Iinclude -fsyntax-only include\microYoukai.h
```

公共头文件不依赖 SDL/OpenGL 头文件；`Window`、`Renderer` 使用 pimpl。

## 3. 测试分层

| 目标 | 内容 |
|---|---|
| `microYoukai.exe --autotest` | 对象树、UI 布局/拾取、场景栈、modal/additive、事件桥、窗口生命周期事件、类型化事件总线、Window 自持 Renderer/Input、mainLoop/runFrame、状态轮询/onFlush、输入（keycode + scancode + IME 默认关闭 + 自定义动作向量）、渲染、音频对象 |
| `microYoukai.exe --selftest` | SDL/图像/字体/音频/OpenGL/gettext 加载 |
| `microYoukai.exe --scene ...` | 菜单、世界 HUD、modal 暂停层、additive 调试层 |

## 4. 验收门禁

提交前至少确认：

- Debug/Release 构建无 warning；
- `--autotest`：178 checks，0 failures（两种配置）；
- `--selftest`：PASS，0 fail / 0 warn；
- 26 个公共头文件独立编译；
- `test/humanization` 能用 `mainLoop(stage, 3)` 独立运行；
- demo 菜单、世界、modal/additive 截图检查；
- PE 子系统 5.1，且没有 libstdc++/libgcc DLL 导入；
- `my::versionString()` / `my::versionNumber()` 与头文件一致。

## 5. 命令

```bat
cd microYoukai
build.bat clean
build.bat all
test\demo\build.bat all
test\demo\build\Debug\bin\microYoukai.exe --autotest
test\demo\build\Release\bin\microYoukai.exe --autotest
test\demo\build\Debug\bin\microYoukai.exe --selftest
test\demo\build\Debug\bin\microYoukai.exe --frames 120 --shot out.png
test\demo\build\Debug\bin\microYoukai.exe --frames 4 --scene play --shot play.png
test\demo\build\Debug\bin\microYoukai.exe --frames 4 --scene pause --shot pause.png
test\demo\build\Debug\bin\microYoukai.exe --frames 4 --scene debug --shot debug.png
test\humanization\build.bat all
test\humanization\build\Debug\bin\microYoukai.exe 3
```

POSIX：

```sh
./configure
make clean
make all
make -C test/demo all
./test/demo/build/Debug/bin/microYoukai --autotest
```

## 6. XP 二进制检查

```bat
win32sdk\MinGW\bin\objdump.exe -p test\demo\build\Debug\bin\microYoukai.exe
```

检查：

```text
MajorSubsystemVersion 5
MinorSubsystemVersion 1
DLL Name: KERNEL32.dll
DLL Name: msvcrt.dll
DLL Name: OPENGL32.DLL
DLL Name: SDL2.dll
```

不应出现 `libstdc++-6.dll` 或 `libgcc_s_*.dll`。

## 7. 截图约定

- 默认尺寸 800×600；
- 菜单、play HUD、modal pause、additive debug 各保留一张；
- 图片放在 `test/demo/build/<cfg>/bin/` 下的临时目录，不提交到仓库；
- 截图应能看出背景、网格、控件和文字层级。
