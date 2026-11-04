# microYoukai

一个用 C 写的 2D 游戏引擎：**内核风格的对象模型 + SDL2 + OpenGL 2.0+**，
目标平台是 Windows XP 及以上，同时保持 POSIX 可编译。

引擎本身很小，重点是“把 C 里靠约定维持的东西固化成规则”：基类首成员继承、
`container_of`、引用计数、侵入式链表、`ops` 行为表、负 errno 返回值。
写法参照 Linux 内核的 `kobject` / `kref` / `file_operations` / `list_head`。

## 特性

- **对象系统**：`my_object` 根对象，magic 校验、引用计数、场景树、每实例监听器；
- **几何节点**：`my_game_obj`，米制坐标、锚点、旋转/缩放、世界矩阵缓存、
  矩形命中测试；
- **窗口**：`my_window`，SDL 窗口 + GL 上下文 + 事件泵 + 像素/世界坐标换算，
  固定视口宽度（默认 12.8m）；
- **渲染**：`my_renderer`，OpenGL 2.0 / GLSL 1.10，按 `world_z` 稳定排序，
  纹理/纯色、UV 子矩形、翻转、透明度、调试线段；
- **纹理**：`my_texture`，PNG/JPG 加载、引用计数、自动垂直翻转；
- **事件**：命中测试 → 捕获 → 目标 → 冒泡，捕获监听器、hover/focus/指针捕获，
  合成 ENTER/LEAVE、FOCUS_IN/OUT，拾取结果按场景版本缓存；
- **输入映射**：`my_input`，键盘/鼠标/手柄 → 具名动作，轴、边沿、按住状态；
- **屏幕文字**：`my_font` + `my_text`，TTF 渲染、HUD 像素定位、颜色染色；
- **像素 UI**：`my_ui` 像素坐标布局，面板、标签、按钮、滑块，支持锚点、
  resize 自动对齐、非拾取装饰层；
- **手柄**：窗口自动打开最多 4 个 SDL GameController，支持热插拔、按钮、
  摇杆/扳机轴和死区；
- **世界控件**：`my_button`、`my_slider`（米制，拖动使用指针捕获）；
- **设置菜单 Demo**：像素 UI 的第二层模态菜单，包含滑块、开关、关闭、
  ESC/背景关闭，实际控制移动速度、玩家缩放和网格显示；
- **自动测试**：`--autotest` 用合成事件覆盖点击、拖动、按键、手柄、捕获、
  拾取缓存、设置菜单、焦点清理；
- **XP 兼容**：PE 子系统 5.01、静态链接 gcc/C++ 运行时、DLL 随构建复制。

## 构建

Windows（仓库自带 MinGW 和 SDL2，无需配置 PATH）：

```bat
cd microYoukai
.\win32sdk\MinGW\bin\mingw32-make.exe debug
bin\Debug\microYoukai.exe
```

POSIX：

```sh
./configure
make debug
./bin/Debug/microYoukai
```

其他目标：

| 命令 | 说明 |
|---|---|
| `make debug` | 控制台版，`-O0 -g`，保留 `printf` |
| `make release` | 优化版，`-O2 -s`；Windows 下是 GUI 程序 |
| `make clean` | 删除 `obj/` 和 `bin/` |
| `make rebuild` | clean + all |
| `make help` | 列出目标 |

Windows 上构建后会把运行期 DLL 复制到 `bin/Debug` / `bin/Release`，可原地运行。

## 运行

```bat
bin\Debug\microYoukai.exe                  :: 一直运行，ESC / 关窗口退出
bin\Debug\microYoukai.exe --frames 300     :: 跑 300 帧后退出
bin\Debug\microYoukai.exe --shot out.png   :: 第二帧存 PNG
bin\Debug\microYoukai.exe --texture a.png  :: 用指定图片替换内置棋盘纹理
bin\Debug\microYoukai.exe --settings       :: 启动时直接打开设置菜单
bin\Debug\microYoukai.exe --autotest       :: 自动交互测试
bin\Debug\microYoukai.exe --selftest       :: SDL/GL/图片/字体/音频加载自检
```

Demo 操作：

| 输入 | 行为 |
|---|---|
| `W A S D` / 方向键 / 左摇杆 | 移动棋盘方块 |
| 鼠标左键点三个色块 | 改变方块颜色 |
| 拖动底部滑块 | 缩放方块 |
| 右上角 UI `Reset` | 重置 |
| 右上角 UI `Settings` | 打开像素 UI 设置菜单 |
| 设置菜单 | Move speed / Player scale 滑块、Grid / Fullscreen 开关、Close |
| `R` / 手柄 `Y` | 重置 |
| `ESC` | 关闭设置菜单；菜单关闭时退出 |

**OpenGL 2.0+ 是硬要求**。只有 1.1（Windows 自带的 GDI Generic）时渲染器会
失败，Demo 弹出“缺少 OpenGL 2.0 显卡驱动”。Windows XP 需要显卡厂商的 XP 驱动。

## 目录

```text
microYoukai/
├── include/          公共头文件（my_engine.h 是统一入口）
├── src/              实现；main.c 是交互 demo
├── docs/             api.md / my_object.md / events.md
├── win32sdk/         内置 MinGW 与 SDL2/SDL2_image/ttf/mixer/gettext
├── obj/              中间文件（按 Debug/Release 分目录）
├── bin/              可执行文件与运行期 DLL
├── Makefile          跨平台构建
├── configure         POSIX 构建配置
└── build.bat/.sh     进入目录并调用 make 的包装脚本
```

## 文档

| 文档 | 内容 |
|---|---|
| [docs/api.md](docs/api.md) | **用户 API 手册**：所有公开函数、所有权、捕获/冒泡、拾取缓存、手柄、屏幕文字、像素 UI、完整示例、FAQ |
| [docs/my_object.md](docs/my_object.md) | `my_object` 的设计约束、生命周期状态机、与 Linux 内核的对照 |
| [docs/events.md](docs/events.md) | 事件/输入的分层、派发规则、通知链、自动测试覆盖 |

## 最小代码

> 仅示意，省略了全部错误处理；完整版见文档里的示例。

```c
#include "my_engine.h"

int main(int argc, char* argv[])
{
    my_window* win;
    my_renderer* r;
    my_game_obj* box;

    (void)argc;
    (void)argv;

    win = my_window_new("hello", 800, 600);
    r = my_renderer_new(win);
    box = my_game_obj_new("box", 2.0, 2.0);

    my_game_obj_set_position(box, 6.4, 3.0);
    my_game_obj_set_color(box, 0.9, 0.4, 0.2, 1.0);
    my_game_obj_add_child((my_game_obj*)win, box);

    while (!my_window_should_close(win)) {
        my_window_pump(win);
        if (my_renderer_begin(r, 1) == MY_OK) {
            my_renderer_draw_children(r, (my_game_obj*)win);
            my_renderer_end(r);
        }
        my_window_present(win);
        SDL_Delay(16);
    }

    my_renderer_free(r);
    my_window_destroy(win);
    return 0;
}
```

完整版（含错误处理、输入映射、按钮和滑块）见
[docs/api.md 第 15 节](docs/api.md#15-完整示例)。

## 状态与边界

当前实现覆盖“能玩的 2D demo”所需的最小闭环：窗口、渲染、纹理、事件
（捕获/目标/冒泡）、键盘/鼠标/手柄输入、拾取缓存、TTF 屏幕文字、像素 UI
套件和世界空间控件。尚未实现：逐像素命中、文本输入/IME、震动/触摸板、
音频封装、资源管理、场景序列化、动画、物理。每个对象一次 draw call，拾取
缓存按场景版本整体重建；对象极多时需要更细的脏区域。详见
[docs/api.md 第 17 节](docs/api.md#17-内部-api-与当前边界)。

## 许可

仓库目前没有附带 `LICENSE` 文件。
