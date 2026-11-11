# microYoukai 用户 API 手册

> Version: alpha4.3
> Status: alpha
> Target: Windows XP+ / POSIX
> Toolchain: SDL2 + OpenGL 1.4+（固定管线，POT 纹理）

对应头文件：

- 统一入口：[`microYoukai.h`](../include/microYoukai.h)
- 底层 API：[`core.h`](../include/core.h)
- 玩法层 API：[`game.h`](../include/game.h)

对应实现：`src/`。本文说明公开 API 的使用方式。对象模型的设计理由见
[my_object.md](my_object.md)，事件分层见 [events.md](events.md)，场景与
相机架构见 [camera.md](camera.md)，高层运行时见 [game.md](game.md) 与
[scene.md](scene.md)。

---

## 目录

1. [快速开始](#1-快速开始)
2. [公共约定](#2-公共约定)
3. [头文件与模块](#3-头文件与模块)
4. [my_object：对象与场景树](#4-my_object对象与场景树)
5. [my_game_obj：几何节点](#5-my_game_obj几何节点)
6. [my_window：窗口与帧循环](#6-my_window窗口与帧循环)
7. [my_renderer：渲染器与相机 pass](#7-my_renderer渲染器)
8. [my_texture：纹理](#8-my_texture纹理)
9. [my_event：事件、监听器、派发器](#9-my_event事件监听器派发器)
10. [my_input：输入映射](#10-my_input输入映射)
11. [my_button / my_slider：内置控件](#11-my_button--my_slider内置控件)
12. [my_font / my_text：屏幕文字](#12-my_font--my_text屏幕文字)
13. [my_ui：像素坐标 UI 套件](#13-my_ui像素坐标-ui-套件)
14. [生命周期与销毁顺序](#14-生命周期与销毁顺序)
15. [完整示例](#15-完整示例)
16. [常见问题](#16-常见问题)
17. [内部 API 与当前边界](#17-内部-api-与当前边界)
18. [my_audio：音频](#18-my_audio音频)

---

## 1. 快速开始

> 大多数项目不需要手写下面的窗口/渲染/主循环。`my_game` 已封装默认对象和
> 每帧顺序，完整示例见 [game.md](game.md)。本节保留底层流程，便于理解或完全
> 自定义渲染。

### 1.1 最小程序

```c
#include "microYoukai.h"

#include <stdio.h>

int main(int argc, char* argv[])
{
    my_window* win;
    my_renderer* renderer;
    my_scene* world;
    my_camera* cam;
    my_ui* ui;
    my_camera_view* view;
    my_game_obj* box;

    (void)argc;
    (void)argv;

    win = my_window_new("hello microYoukai", 800, 600);
    if (win == NULL) {
        fprintf(stderr, "window: %s\n", SDL_GetError());
        return 1;
    }

    renderer = my_renderer_new(win);
    if (renderer == NULL) {
        fprintf(stderr, "renderer: %s\n", SDL_GetError());
        my_window_destroy(win);
        return 1;
    }

    /* 1. 虚拟世界：对象挂在 scene 下，不挂窗口 */
    world = my_scene_new(win, "world");
    box = my_game_obj_new("box", 2.0, 2.0);
    if (world == NULL || box == NULL) {
        fprintf(stderr, "world: %s\n", SDL_GetError());
        if (box != NULL) {
            my_object_destroy(&box->base);
        }
        my_scene_destroy(world);
        my_renderer_free(renderer);
        my_window_destroy(win);
        return 1;
    }
    my_game_obj_set_position(box, 6.4, 4.8);
    my_game_obj_set_color(box, 0.90, 0.40, 0.20, 1.0);
    if (my_game_obj_add_child((my_game_obj*)world, box) != MY_OK) {
        my_object_destroy(&box->base);
        my_scene_destroy(world);
        my_renderer_free(renderer);
        my_window_destroy(win);
        return 1;
    }

    /* 2. 机位 + 屏幕显示区域（UI 控件，默认全屏） */
    cam = my_camera_new("main");
    my_camera_set_position(cam, 6.4, 4.8);
    my_camera_set_view_height(cam, 9.6);

    ui = my_ui_new(win);
    view = my_camera_view_new_fullscreen(ui, cam, world);
    if (cam == NULL || ui == NULL || view == NULL) {
        fprintf(stderr, "camera: %s\n", SDL_GetError());
        my_camera_view_destroy(view);
        my_scene_destroy(world);
        my_camera_destroy(cam);
        my_renderer_free(renderer);
        my_window_destroy(win);
        return 1;
    }

    while (!my_window_should_close(win)) {
        my_window_pump(win);
        my_camera_update(cam, 1.0 / 60.0);
        my_ui_update(ui);

        if (my_renderer_begin(renderer, 1) == MY_OK) {
            my_camera_view_draw(view, renderer);
            my_renderer_draw_ui(renderer, (my_game_obj*)ui);
            my_renderer_end(renderer);
        }
        my_window_present(win);
        SDL_Delay(16);
    }

    my_camera_view_destroy(view);
    my_scene_destroy(world);
    my_camera_destroy(cam);
    my_renderer_free(renderer);
    my_window_destroy(win);
    return 0;
}
```

这个程序在 800×600 下画出 12.8 × 9.6m 的可见世界，橙色方块 2m × 2m
位于 `(6.4, 4.8)`。相机显示区域是全屏 UI 控件；UI 永远在世界上方。
`ESC` 或点关闭按钮退出，由窗口内置的默认监听器处理。

需要“开始菜单 → 世界 → 暂停 modal → additive 叠加层”时，用 `my_game` 的
场景栈，见 [scene.md](scene.md)。

> 旧的“世界对象直接挂窗口、用 `my_renderer_draw_children(window)` 画”的
> 写法仍然兼容，但没有多机位和世界/UI 分离。新项目建议按上面的 scene +
> camera + camera_view 结构写。完整说明见 [camera.md](camera.md)。

### 1.2 构建与运行

Windows：

```bat
cd microYoukai
REM 静态库
.\win32sdk\MinGW\bin\mingw32-make.exe all
REM 库 + 可运行 demo
.\win32sdk\MinGW\bin\mingw32-make.exe demo
test\demo\bin\Debug\microYoukai.exe
```

POSIX：

```sh
./configure
make                 # 静态库
make demo            # 库 + Debug demo
./test/demo/bin/Debug/microYoukai
```

当前仓库的结构是：

```text
src/*.c                 -> lib/<cfg>/libmicroYoukai.a
test/demo/main.c        -> test/demo/bin/<cfg>/microYoukai[.exe]
```

`src/` 不再包含 `main.c`。可运行的程序在 `test/demo`，它只 include
`include/`、链接静态库和 SDL2，不重新编译引擎源码。要试上面的最小程序，
把 `main.c` 放到自己的工程里，链接 `libmicroYoukai.a` 即可；
`test/demo/Makefile` 是完整的链接示例。

> **Windows 入口签名**：`microYoukai.h` 会带进 `SDL.h`，SDL2 的 `SDL_main` 会把
> `main` 宏替换成 `SDL_main`，所以入口要写成
> `int main(int argc, char* argv[])`，不能用 `int main(void)`（会报
> `conflicting types for 'SDL_main'`）。本文的完整示例都按前者写。

- `make debug` / `make release`：只构建静态库；
- `make demo` / `make demo-release`：构建对应配置的库和 demo；
- `make autotest` / `make selftest`：构建 Debug demo 并运行；
- Windows 的运行时 DLL 由 `test/demo/Makefile` 复制到
  `test/demo/bin/Debug` / `test/demo/bin/Release`，可原地运行。

链接自己的程序时，公开头文件在 `include/`，静态库在 `lib/<cfg>/`。
把 `-lmicroYoukai` 放在 SDL 库前面：

```text
-Iinclude -Llib/Debug -lmicroYoukai \
-lSDL2 -lSDL2_image -lSDL2_ttf -lSDL2_mixer -lopengl32 ...
```

POSIX 上把 `-lopengl32` 换成 `-lGL`。Windows 的应用程序目录优先于系统目录，
因此把 Mesa `opengl32.dll` 放在 exe 旁边即可覆盖系统实现。

`test/demo/Makefile` 是完整的 MinGW/POSIX 链接示例。

### 1.3 Demo 操作

Demo 现在是一个场景栈示例：开始菜单（根场景）→ 游戏世界（替换根场景）→
暂停菜单（MODAL）→ 调试层（ADDITIVE）。

| 输入 | 行为 |
|---|---|
| `Enter` / `Start Game` | 用游戏世界替换开始菜单根场景 |
| `W A S D` / 方向键 / 左摇杆 | 移动玩家 |
| `ESC` / 手柄 `Start` | 打开暂停菜单；在暂停菜单里再按一次恢复 |
| `F3` | 开关 ADDITIVE 调试层（与游戏世界并行更新/渲染） |
| `R` / 手柄 `Y` | 重置玩家、金币、分数和相机 |
| `C` | 开关相机跟随 |
| `Z` | 相机复位（世界中心、1x、0°） |
| `+` / `-` / 鼠标滚轮 | 相机拉近/拉远（改变可见高度） |
| `Q` / `E` | 相机滚转 |
| `Pause` / `Resume` / `Main Menu` / `Quit` | 暂停菜单按钮 |
| `ESC`（开始菜单） | 退出 |

命令行参数：`--frames N`（跑 N 帧退出）、`--shot out.png`（第二帧存图）、
`--autotest`（场景栈 + 合成事件自测）、`--selftest`（库加载自检）。

---

## 2. 公共约定

### 2.1 返回值与错误码

引擎不用异常，也不依赖全局 `errno`。可能失败的函数返回 `int`，`0` 表示成功，
负值是错误码：

| 宏 | 值 | 含义 |
|---|---:|---|
| `MY_OK` | `0` | 成功 |
| `MY_ENOENT` | `-2` | 对象/条目不存在 |
| `MY_EIO` | `-5` | 输入输出或设备操作失败 |
| `MY_ENOMEM` | `-12` | 内存不足，或表已满 |
| `MY_EBUSY` | `-16` | 状态冲突（如节点已经挂载） |
| `MY_ENODEV` | `-19` | 设备不可用 |
| `MY_EINVAL` | `-22` | 参数非法、对象无效、当前状态不允许 |

构造函数（`*_new`、`*_load`）失败返回 `NULL`。窗口、渲染器、纹理等依赖
SDL 的路径通常会用 `SDL_SetError()` 留下原因，用 `SDL_GetError()` 读取；
`my_object_new` / `my_game_obj_new` / `my_input_new` 只可能因内存不足失败，
不设置 SDL 错误。音频加载与播放失败的原因通过 `my_audio_error` 读取。

```c
if (my_object_add_child(parent, child) != MY_OK) {
    /* 失败时状态不变；child 仍归调用者所有 */
}
```

“失败时状态不变”是硬约定：挂载失败会回滚链表，`my_object_set_name` 失败会
保留旧名字。大多数 `set_*` 是 `void`，只做赋值或 clamp，不会失败。

### 2.2 单位、坐标与矩阵

| 概念 | 约定 |
|---|---|
| 长度 | **米**（`double`） |
| 角度 | **度**，逆时针为正 |
| 时间 | 秒（`float delta`）或毫秒（`event.time_ms`） |
| 世界坐标 | 虚拟世界的绝对值，单位米；原点由场景自己决定（不一定是屏幕左下角） |
| 屏幕空间 | 窗口 UI 坐标，原点在视口**左下角**，y 轴向上 |
| 像素坐标 | 原点在窗口**左上角**，y 轴向下（SDL 风格） |
| 相机 | 可见高度 `view_height`，宽度由显示矩形宽高比推导 |
| 锚点 | `0..1`，默认 `(0.5, 0.5)` 即中心 |

窗口/UI 的换算（屏幕空间）：

```text
ppm   = pixel_width / view_width          （像素/米）
view_height = view_width * pixel_height / pixel_width
screen_x = px / ppm
screen_y = (pixel_height - py) / ppm
```

相机世界坐标的换算不同，必须通过显示矩形：

```c
my_camera_view_pixel_to_world(view, px, py, &wx, &wy);
my_camera_view_world_to_pixel(view, wx, wy, &px, &py);
```

窗口像素尺寸变化（拖边框、全屏）只会改变 `ppm` 和屏幕空间高度，
**不会改变任何对象的 `width/height`**——它们永远是米。相机 view 的高度
由 `my_camera.view_height` 决定，不随窗口比例变化；横向可见宽度会变。

`my_mat2x3` 是行向量约定的 2D 仿射矩阵：

```text
x' = a*x + c*y + e
y' = b*x + d*y + f
```

通常不需要自己碰矩阵，查询用 `my_game_obj_world_*`。

### 2.3 命名与对象约定

- 类型、函数、字段：小写下划线，前缀 `my_`；宏：全大写 `MY_*`。
- 所有方法第一个参数叫 `self`，表示接收者。
- 每个派生结构体的**第一个成员**是基类（偏移 0），向上转型直接强转，
  向下转型用 `MY_CONTAINER_OF`。
- 每个对象带 `magic`；公开 API 入口先校验，误传类型时安全返回。
- 一个类型一对文件：底层 `include/core/my_x.h`，玩法层 `include/game/my_x.h`，
  实现统一在 `src/my_x.c`；
- 分层入口：`core.h`（底层）、`game.h`（玩法）、`microYoukai.h`（全部，
  品牌名保留 CamelCase）。

### 2.4 所有权：谁负责释放

所有权规则如下：

1. **构造函数返回的对象引用计数为 1，调用者拥有它。**
2. **`add_child` 成功即转移所有权**：父节点负责释放，调用者不要再 `put`。
3. **`destroy` 销毁整棵子树**，包括所有后代。
4. **getter 返回的是借用指针**，不要 `put`，也不要在对象销毁后继续用。

| 资源 | 拥有者 | 释放方式 |
|---|---|---|
| `my_object` / `my_game_obj` | 创建者，或挂载后的父节点 | `my_object_destroy` / 父节点销毁 |
| `my_scene`（独立使用） | 创建者；`my_camera_view` 另加强引用 | `my_scene_destroy` / 最后一个引用释放 |
| `my_scene`（交给 `my_game` 栈） | 成功 push/replace 后归场景栈 | 栈 pop/replace/`my_game_free` 时销毁 |
| 场景树根 `my_window` | 创建者 | `my_window_destroy` |
| `my_texture` | 引用计数；`my_game_obj` 持强引用 | `my_texture_put` |
| `my_sound` | 引用计数；播放期间 `my_audio` 另持一次 | `my_sound_put` |
| `my_music` | 引用计数；播放期间 `my_audio` 另持一次 | `my_music_put` |
| `my_audio` | `my_game` 或创建者 | `my_audio_free`（先释放音乐；音效可延后） |
| `my_font` | 引用计数；`my_text` 持强引用 | `my_font_put` |
| `my_text` | 创建者，或挂载后的父节点 | `my_object_destroy` / 父节点销毁 |
| `my_ui` | 窗口（自动挂载） | `my_ui_destroy` / 窗口销毁 |
| `my_ui_widget` | `my_ui` 根节点 | `my_ui_destroy` / 父节点销毁 |
| `my_listener` | 挂载的对象 | `my_object_unlisten`，或对象销毁时自动释放 |
| `my_notifier` | 添加者 | `my_dispatcher_notifier_del` |
| `my_input` | 创建者 | `my_input_free`（先 detach） |
| `my_renderer` | 创建者 | `my_renderer_free`（窗口销毁前） |
| `my_event` | 派发器/栈 | 回调结束后失效，不要保存 |

### 2.5 线程与窗口

- **单线程**：事件、渲染、对象生命周期都必须在主线程。`my_ref` 不是原子操作。
- **单窗口、单音频设备**：一个进程只允许一个 `my_window` 与一个 `my_audio`。
- 引擎接管 SDL 的 video 与 audio 子系统；`my_window_destroy` 会
  `SDL_QuitSubSystem(SDL_INIT_VIDEO)`，`my_audio_free` 会关闭音频设备并
  `SDL_QuitSubSystem(SDL_INIT_AUDIO)`。

### 2.6 OpenGL 要求

渲染器要求 **OpenGL 1.4+**，使用固定管线，不要求 GLSL、VBO 或 VAO。
引擎正常链接 `opengl32`（Windows）或 `libGL`（类 Unix）；`my_window_new`
创建上下文后读取 `GL_VERSION`，低于 1.4 时销毁上下文、返回 `NULL`，并在
`SDL_GetError()` 中说明最低版本要求。

引擎**不包含软件渲染后端、探针进程或自动回退**，也不读取任何 Mesa 专用
环境变量。需要软件 OpenGL 时由部署者用系统加载机制替换实现：

- Windows：把 Mesa 的 `opengl32.dll` 和 `dxtn.dll` 放在 exe 同目录；应用
  程序目录优先于系统目录，原有导入会解析到该 DLL。删除后恢复系统驱动。
- Linux / 其他 Mesa 平台：用 `LIBGL_ALWAYS_SOFTWARE=1` 或
  `MESA_LOADER_DRIVER_OVERRIDE=llvmpipe` 运行，或用 `LD_LIBRARY_PATH`
  指向自编译的 Mesa。

这样平台差异留在部署层，引擎只有一条 OpenGL 路径。llvmpipe 只保证可运行，
性能明显低于显卡驱动。Windows XP 仍建议安装显卡厂商的 XP 驱动以走硬件路径。

所有纹理必须是 2 的幂。`my_texture` 在加载时把非 2 次幂图片放入透明的 POT
画布，`my_game_obj_set_texture` 会把默认 UV 限制在内容矩形内。

窗口创建会依次尝试 **4x / 2x / 关闭 MSAA**，不会因为显卡不支持多重采样而
启动失败；实际样本数用 `my_window_msaa_samples()` 查询。渲染器每帧启用
`GL_MULTISAMPLE`。垂直同步成功时 `my_window_vsync()` 返回 1，`my_game`
默认不再额外 `SDL_Delay(16)`，避免 vsync + sleep 叠加把帧率压到约 30Hz。

---

## 3. 头文件与模块

### 3.1 底层 core

| 头文件 | 主要类型 | 职责 |
|---|---|---|
| [`core/my_version.h`](../include/core/my_version.h) | `MY_VERSION_*`、`my_version_string`、`my_version_number` | 版本宏、版本字符串与数值 |
| [`core/my_object.h`](../include/core/my_object.h) | `my_object`、`my_object_ops`、`my_list_head` | 根对象、引用计数、场景树、回调分发 |
| [`core/my_game_obj.h`](../include/core/my_game_obj.h) | `my_game_obj`、`my_mat2x3`、`my_render_props` | 几何节点、局部/世界变换、渲染属性 |
| [`core/my_window.h`](../include/core/my_window.h) | `my_window` | SDL 窗口、GL 上下文、帧循环、坐标换算 |
| [`core/my_scene.h`](../include/core/my_scene.h) | `my_scene`、`my_scene_ops` | 虚拟世界根、场景生命周期与世界派发器 |
| [`core/my_camera.h`](../include/core/my_camera.h) | `my_camera` | 2D 正交机位：中心、旋转、可见高度、跟随 |
| [`core/my_renderer.h`](../include/core/my_renderer.h) | `my_renderer` | 固定管线、场景遍历、相机 pass、排序绘制、调试线 |
| [`core/my_texture.h`](../include/core/my_texture.h) | `my_texture` | 图片 → GL 纹理，引用计数 |
| [`core/my_sound.h`](../include/core/my_sound.h) | `my_sound` | 已解码音效，引用计数 |
| [`core/my_music.h`](../include/core/my_music.h) | `my_music` | 流式音乐，引用计数 |
| [`core/my_audio.h`](../include/core/my_audio.h) | `my_audio`、`my_audio_bus`、`my_audio_options` | 设备、混音通道、音乐、音量总线 |
| [`core/my_font.h`](../include/core/my_font.h) | `my_font` | TTF 字体，引用计数 |
| [`core/my_text.h`](../include/core/my_text.h) | `my_text` | 文本节点：字体 + 字符串 → 纹理 |
| [`core/my_event.h`](../include/core/my_event.h) | `my_event`、`my_listener`、`my_notifier`、`my_dispatcher` | 事件值对象、监听器、通知链、派发 |
| [`core/my_input.h`](../include/core/my_input.h) | `my_input` | 键盘/鼠标/手柄 → 具名动作 |

### 3.2 玩法层 game

| 头文件 | 主要类型 | 职责 |
|---|---|---|
| [`game/my_button.h`](../include/game/my_button.h) | `my_button` | 世界空间按钮控件 |
| [`game/my_slider.h`](../include/game/my_slider.h) | `my_slider` | 世界空间滑块控件 |
| [`game/my_ui.h`](../include/game/my_ui.h) | `my_ui`、`my_ui_widget`、`my_ui_rect`、`my_ui_panel` | 像素 UI 根、布局、面板 |
| [`game/my_ui_label.h`](../include/game/my_ui_label.h) | `my_ui_label` | 像素文字标签 |
| [`game/my_ui_button.h`](../include/game/my_ui_button.h) | `my_ui_button` | 像素按钮 |
| [`game/my_ui_slider.h`](../include/game/my_ui_slider.h) | `my_ui_slider` | 像素滑块 |
| [`game/my_camera_view.h`](../include/game/my_camera_view.h) | `my_camera_view` | 相机在屏幕上的像素矩形（UI 控件） |
| [`game/my_game.h`](../include/game/my_game.h) | `my_game` | 高层运行时：默认窗口/音频/场景/相机/UI + 主循环 |

### 3.3 统一入口

| 头文件 | 内容 |
|---|---|
| [`core.h`](../include/core.h) | 只包含 core 层 |
| [`game.h`](../include/game.h) | 包含 core + 玩法层 |
| [`microYoukai.h`](../include/microYoukai.h) | 全部（品牌名，保留 CamelCase） |

默认只包含 `microYoukai.h` 即可。想控制编译依赖时：

```c
#include "core.h"           /* 只用底层：对象/窗口/渲染/音频/事件/输入 */
#include "game.h"           /* 玩法层，会自动带进 core */
#include "core/my_window.h" /* 也可以直接包含单个模块 */
```

头文件按目录组织，但不需要额外 `-I` 子目录：只加 `-Iinclude` 即可，
`core/` 和 `game/` 之间用相对路径引用。

模块依赖方向（箭头指向被依赖者）：

```text
my_input ──→ my_event ──→ my_game_obj ──→ my_object
                ↑              ↑
my_window ──────┴──────────────┘

my_renderer ──→ my_window / my_scene / my_camera / my_texture
my_texture ──→ my_object
my_sound / my_music ──→ my_object
my_audio ──→ my_sound / my_music

my_text ──→ my_font / my_game_obj / my_texture
my_scene ──→ my_event
my_camera ──→ my_game_obj
my_ui ──→ my_game_obj
my_ui_label / my_ui_button / my_ui_slider ──→ my_ui / my_text
my_camera_view ──→ my_ui / my_camera / my_scene
my_game ──→ my_window / my_renderer / my_scene / my_camera / my_ui /
           my_camera_view / my_input / my_audio
my_button ──→ my_game_obj
my_slider ──→ my_game_obj
```

窗口树只放 UI；世界对象挂在 `my_scene` 下。`my_camera_view` 是两者的桥：
屏幕上是 UI 矩形，指针进入后把坐标换算成世界坐标再转发给 scene。

---

## 4. my_object：对象与场景树

`my_object` 是所有 `my_*` 类型的根。场景树里的节点实际都是 `my_game_obj`
派生类型，所以日常写游戏时直接调 `my_game_obj_*` 更多；但生命周期、
引用计数、监听器这些规则来自 `my_object`。

完整的设计约束（R1–R11）、所有权状态机和 Linux 内核对照见
[my_object.md](my_object.md)。本节只列用户需要知道的接口。

### 4.1 类型与常量

```c
struct my_object {
    uint32_t magic;
    my_ref ref;                 /* 引用计数，当前非原子 */
    const my_object_ops* ops;   /* 行为表，静态常量，可空项 */
    char* name;                 /* 对象独占的拷贝，可空 */
    my_object* parent;          /* 弱引用，不持有父对象 */
    my_list_head children;
    my_list_head sibling;
    my_list_head listeners;     /* 实例监听器链 */
    void* private_data;         /* 借用指针，不负责释放 */
    unsigned int flags;
};
```

| 宏 / 内联函数 | 说明 |
|---|---|
| `MY_OBJECT_MAGIC` | 根对象 magic（`'MYOB'`） |
| `MY_CONTAINER_OF(ptr, type, member)` | 由成员地址反查宿主，等价内核 `container_of` |
| `MY_LIST_HEAD_INIT(name)` | 静态初始化一个空链表头 |
| `my_list_init(head)` / `my_list_empty(head)` | 运行期初始化/判空 |

### 4.2 生命周期

| 函数 | 返回 | 说明 |
|---|---|---|
| `my_object_new(ops, name)` | `my_object*` | 分配 + 初始化，引用计数 1；`name` 会被拷贝 |
| `my_object_init(self, ops, name)` | `int` | 只填字段，不分配、不调 `ops->init`；用于内嵌/静态对象 |
| `my_object_get(self)` | `void` | 引用 +1 |
| `my_object_put(self)` | `void` | 引用 -1；归零时调 `ops->release` |
| `my_object_destroy(self)` | `void` | 深度优先销毁子树，再与父节点解除关系 |
| `my_object_free(self)` | `void` | 释放名字、监听器、对象本体；**只应在 `ops->release` 里调用** |
| `my_object_valid(self)` | `int` | magic 是否有效（NULL 安全） |

关键规则：

- `add_child` 成功后不得再对 child 调用 `put`，否则父子各持一份引用，导致泄漏；
- child 仍有 `parent` 时直接 `put` 属于误用，调试版会打印警告并强制摘链；
- child 仍有 children 时直接 `put` 属于误用，调试版会打印警告并强制销毁子树；
- `destroy` 是正常回收整棵子树的方式。若对象还挂在父节点上，它先销毁后代，
  再由 `del_child` 放掉父节点持有的那份引用；
- `my_object_free` 不释放 `private_data`，它是借用指针，由业务自己管理。

### 4.3 场景树

| 函数 | 返回 | 说明 |
|---|---|---|
| `my_object_add_child(parent, child)` | `int` | 尾插；成功转移所有权；child 已挂载返回 `MY_EBUSY` |
| `my_object_del_child(child)` | `int` | 从父链摘除，并对 child 做一次 `put` |
| `my_object_activate(self)` | `int` | 首次挂载时执行 `ops->init`，幂等 |
| `my_object_first_child(self)` | `my_object*` | 第一个子节点，空返回 `NULL` |
| `my_object_next_sibling(self)` | `my_object*` | 下一个兄弟，末尾返回 `NULL` |
| `my_object_child_count(self)` | `int` | 直接子节点数量 |

`add_child` 内部会调用 `activate`（即 `ops->init`）。`init` 失败时挂载回滚，
child 保持未挂载状态，调用者仍需负责释放。

同层遍历顺序 = 添加顺序；渲染时 z 相同的对象也按这个顺序稳定排列。

### 4.4 属性

| 函数 | 返回 | 说明 |
|---|---|---|
| `my_object_set_name(self, name)` | `int` | 拷贝新名字；`NULL` 表示清空；失败不动旧值 |
| `my_object_name(self)` | `const char*` | 借用；可能为 `NULL` |
| `my_object_parent(self)` | `my_object*` | 借用；根节点返回 `NULL` |
| `my_object_set_private(self, data)` | `int` | 设置借用指针，不释放 |
| `my_object_private(self)` | `void*` | 读取私有指针 |

### 4.5 行为表（ops）

```c
struct my_object_ops {
    const char* type_name;
    int  (*init)(my_object* self);
    int  (*flush)(my_object* self, float delta);
    void (*render)(my_object* self);
    void (*release)(my_object* self);
    int  (*event)(my_object* self, struct my_event* ev);
};
```

| 成员 | 调用时机 | 约定 |
|---|---|---|
| `type_name` | 调试/日志 | 建议非空 |
| `init` | 首次挂载 | 返回非 `MY_OK` 则挂载失败并回滚 |
| `flush` | 自定义更新遍历时 | 返回非 `MY_OK` 中止本帧遍历；当前引擎没有内置 update 循环 |
| `render` | 引擎遍历时 | 无返回值；不要在这里交换缓冲 |
| `release` | 引用归零 | **必须释放整块对象内存**，通常调 `my_object_free` |
| `event` | 事件派发 | 返回 `MY_EV_CONSUMED` 停止冒泡，见第 9 节 |

既有代码可以只初始化前 5 项；`event` 放在最后以保持兼容。
未实现的行为应设为 `NULL`，不应提供空实现。

### 4.6 回调分发

| 函数 | 返回 | 说明 |
|---|---|---|
| `my_object_flush(self, delta)` | `int` | 调用 `ops->flush`；对象/ops 为空时返回 `MY_OK` |
| `my_object_render(self)` | `void` | 调用 `ops->render`；为空时什么也不做 |

渲染器目前不调用 `ops->render`，它直接遍历 `my_game_obj` 绘制。
当前引擎也没有内置的 update 遍历，`my_object_flush` 需要调用者自己遍历场景
调用；这两个函数留给自定义循环或后续扩展。

---

## 5. my_game_obj：几何节点

`my_game_obj` 是场景树里真正可见/可命中的节点：位置、旋转、缩放、尺寸、
锚点、颜色、纹理、UV、可见性。

### 5.1 结构体与默认值

```c
struct my_game_obj {
    my_object base;             /* 必须首成员 */

    double x, y, z;             /* 局部位置（米），z 只参与同层排序 */
    double rz;                  /* 旋转（度，逆时针） */
    double sx, sy;              /* 缩放，默认 1.0 */

    double width, height;       /* 尺寸（米） */
    double anchor_x, anchor_y;  /* 锚点 0..1，默认 0.5 */

    my_render_props render;     /* 纹理/颜色/UV/翻转 */
    int visible;                /* 0 = 整个子树不画、不拾取 */
    int pickable;               /* 0 = 不参与命中（UI 文字/装饰） */

    my_mat2x3 world;            /* 世界矩阵缓存，只读 */
    double world_z;             /* 世界 z（父链累加），只读 */
    int world_dirty;            /* 内部脏标记，只读 */

    uint32_t magic;
};
```

`my_render_props` 默认值：

| 字段 | 默认 | 说明 |
|---|---|---|
| `texture` | `NULL` | 强引用；`NULL` 时用 1×1 白纹理 + 颜色 |
| `r, g, b, a` | `1.0` | 染色 + 透明度，`0..1` |
| `u0, v0, u1, v1` | `0, 0, 1, 1` | UV 子矩形；`v=0` 是图片底部。设置纹理时自动改为内容矩形 |
| `flags` | `0` | `MY_RF_FLIP_X` / `MY_RF_FLIP_Y`，只翻 UV |

`width/height` 由构造函数给出，单位米；窗口缩放不会改变它们。
`visible` 和 `pickable` 默认都是 1；UI 的标签/面板会把 `pickable` 设为 0。

### 5.2 构造与行为表

| 函数 | 返回 | 说明 |
|---|---|---|
| `my_game_obj_new(name, width, height)` | `my_game_obj*` | 创建节点，引用计数 1 |
| `my_game_obj_init(self, ops, name, width, height)` | `int` | 两阶段构造的第一步；派生类用 |
| `my_game_obj_valid(self)` | `int` | magic 检查 |
| `my_game_obj_ops()` | `const my_object_ops*` | 默认行为表，派生类可复制后改 |

自定义派生类型的惯用写法：

```c
typedef struct my_label {
    my_game_obj base;       /* 首成员 */
    /* ... 自己的字段 ... */
    uint32_t magic;
} my_label;

static void label_release(my_object* self)
{
    my_object_free(self);   /* 先做自己的清理，再释放整块内存 */
}

static const my_object_ops g_label_ops = {
    "my_label", NULL, NULL, NULL, label_release, NULL
};

my_label* my_label_new(const char* name)
{
    my_label* self = (my_label*)calloc(1, sizeof(*self));

    if (self == NULL) {
        return NULL;
    }
    if (my_game_obj_init(&self->base, &g_label_ops, name, 1.0, 1.0) != MY_OK) {
        free(self);
        return NULL;
    }
    self->magic = 0x4D594C42u;  /* 'MYLB'，自定义即可 */
    return self;
}
```

注意：`my_game_obj_init` 只填基类字段，不会执行 `ops->init`；挂载时由
`my_object_activate` 统一执行。

### 5.3 局部变换

| 函数 | 说明 |
|---|---|
| `my_game_obj_set_position(self, x, y)` | 设置局部位置（米） |
| `my_game_obj_set_z(self, z)` | 设置局部 z；排序用 `world_z` |
| `my_game_obj_set_rotation(self, degrees)` | 旋转，度，逆时针为正 |
| `my_game_obj_set_scale(self, sx, sy)` | 缩放，默认 `1.0` |
| `my_game_obj_set_size(self, width, height)` | 设置矩形尺寸（米） |
| `my_game_obj_set_anchor(self, anchor_x, anchor_y)` | 设置锚点，`0..1` |

所有 setter 都会把**自身及整棵子树**标脏；世界矩阵在下次查询时惰性重算。
`set_size` / `set_anchor` 不标脏，因为它们只影响局部矩形，不影响变换。

### 5.4 世界变换查询

| 函数 | 返回 | 说明 |
|---|---|---|
| `my_game_obj_world_matrix(self, out)` | `void` | 输出世界矩阵（`my_mat2x3`） |
| `my_game_obj_world_x(self)` | `double` | 世界 x（米） |
| `my_game_obj_world_y(self)` | `double` | 世界 y（米） |
| `my_game_obj_world_z(self)` | `double` | 世界 z（父链累加） |
| `my_game_obj_world_rotation(self)` | `double` | 世界旋转（度，`(-180, 180]`） |
| `my_game_obj_world_scale(self, sx, sy)` | `void` | 世界缩放（取轴长，忽略剪切） |
| `my_game_obj_world_to_local(self, wx, wy, lx, ly)` | `void` | 世界 → 该对象的局部坐标 |
| `my_game_obj_contains(self, wx, wy)` | `int` | 世界点是否落在矩形内 |
| `my_game_obj_mark_dirty(self)` | `void` | 显式标脏；一般不用手动调 |

- 首次查询世界变换是 `O(深度)`（沿父链重算），之后 `O(1)`；父节点变化会让
  整棵子树失效，这是预期行为。
- `world_to_local` 在矩阵退化（缩放为 0 等）时输出 `(0, 0)`。
- `contains` 会考虑锚点、父子变换、旋转和缩放，边界算内部；**不做逐像素
  alpha 测试**。
- `world_scale` 是从矩阵轴长反推的近似值；父子同时旋转 + 非均匀缩放时会有
  剪切，严格的分解并不唯一，这个值只适合显示/调试。

### 5.5 渲染属性

| 函数 | 说明 |
|---|---|
| `my_game_obj_set_texture(self, texture)` | 设置纹理；内部 `get`，旧纹理 `put`；传 `NULL` 清除；UV 重置为内容矩形 |
| `my_game_obj_texture(self)` | 返回借用指针，不要 `put` |
| `my_game_obj_set_color(self, r, g, b, a)` | 染色 + 透明度，逐通道 clamp 到 `0..1` |
| `my_game_obj_set_alpha(self, alpha)` | 只改透明度，clamp 到 `0..1` |
| `my_game_obj_set_uv(self, u0, v0, u1, v1)` | 设置 UV 子矩形；不 clamp，可用于图集/精灵表 |
| `my_game_obj_set_flip(self, flip_x, flip_y)` | 只翻转 UV，不改变顶点/位置 |
| `my_game_obj_set_visible(self, visible)` | `0` 时连同子树跳过渲染和拾取 |
| `my_game_obj_visible(self)` | 查询 visible 标志 |
| `my_game_obj_set_pickable(self, pickable)` | `0` 时不参与命中测试（UI 标签/面板/装饰） |
| `my_game_obj_pickable(self)` | 查询是否可拾取 |

纹理是**强引用**：`set_texture` 会 `my_texture_get`，对象销毁时在
`game_obj_release` 里 `my_texture_put`。因此调用者典型写法是：

```c
my_texture* tex = my_texture_load("player.png");
my_game_obj_set_texture(player, tex);
my_texture_put(tex);        /* 对象已持有一份，调用者放掉自己的 */
```

UV 的 `v` 方向与图片一致：`v0=0` 是图片底部，`v1=1` 是顶部。
`MY_RF_FLIP_Y` 会交换 `v0/v1`，常用于修正不同来源的图片朝向。

### 5.6 树操作（带类型）

| 函数 | 返回 | 说明 |
|---|---|---|
| `my_game_obj_add_child(parent, child)` | `int` | 挂载并标脏；成功转移所有权 |
| `my_game_obj_parent(self)` | `my_game_obj*` | 父节点，没有返回 `NULL` |
| `my_game_obj_first_child(self)` | `my_game_obj*` | 第一个子节点 |
| `my_game_obj_next_sibling(self)` | `my_game_obj*` | 下一个兄弟 |

这些只是 `my_object_*` 的类型化包装；内部仍要求节点确实以 `my_game_obj`
为首成员。不要往场景树里塞裸 `my_object`。

---

## 6. my_window：窗口与帧循环

`my_window` 继承 `my_game_obj`，是 **UI 场景树**的根，也是 SDL 窗口 + OpenGL
上下文的持有者。它**不负责绘制场景**，绘制交给 `my_renderer`。

> 新架构下，虚拟世界对象挂在独立的 `my_scene` 下，窗口树下只放 UI
> （包括 `my_camera_view`）。既有的“世界对象直接挂窗口”写法仍可渲染，
> 但没有相机、多机位和世界/UI 分离。推荐从 [camera.md](camera.md) 开始。

### 6.1 创建与销毁

| 函数 | 返回 | 说明 |
|---|---|---|
| `my_window_new(title, pixel_width, pixel_height)` | `my_window*` | 创建窗口和 GL 上下文；单例 |
| `my_window_destroy(self)` | `void` | 销毁整棵场景树，释放 GL/SDL 资源 |
| `my_window_valid(self)` | `int` | magic 检查 |

- 视口宽默认 `MY_WINDOW_DEFAULT_VIEW_WIDTH`（12.8m），高度按像素宽高比推导；
- 窗口可缩放（`SDL_WINDOW_RESIZABLE`），缩放时自动刷新视口高度并标脏；
- 创建失败（没有 SDL video、没有 GL 上下文、GL 低于 1.4、已有窗口）返回
  `NULL`，原因在 `SDL_GetError()`；
- 窗口会尝试初始化手柄子系统并打开最多 `MY_WINDOW_MAX_GAMEPADS`（4）个
  已连接手柄；手柄子系统失败不影响窗口/键鼠；
- Windows 上固定关闭 SDL 的 RAWINPUT 手柄驱动：SDL 2.0.22 的 RAWINPUT 在
  Windows XP 上无法枚举设备，而引擎最多只需要 4 个手柄，关闭后走
  DirectInput/XInput；同时自动加载当前目录的 `gamecontrollerdb.txt`；
- 没有 SDL 映射、但名称是 Xbox/XInput/360 系列的设备，会补一个标准
  DirectInput 布局的兜底映射；可用 `my_window_gamepad_count` /
  `my_window_gamepad_name` 查看实际打开的设备；
- GL 初始化只使用当前系统加载的 `opengl32.dll` / `libGL`；创建上下文后检查
  `GL_VERSION >= 1.4`，不满足时返回 `NULL`，不做软件回退。

### 6.2 帧循环

| 函数 | 返回 | 说明 |
|---|---|---|
| `my_window_pump(self)` | `int` | 泵一轮 SDL 事件：翻译（含手柄热插拔/按钮/轴）、入队、派发；返回处理的 SDL 事件数 |
| `my_window_should_close(self)` | `int` | 是否已请求关闭；无效窗口返回 `1` |
| `my_window_request_close(self)` | `void` | 只置关闭标志，不立即销毁 |
| `my_window_dispatcher(self)` | `my_dispatcher*` | 窗口内嵌的派发器 |
| `my_window_make_current(self)` | `int` | 绑定 GL 上下文；渲染器会自动调 |
| `my_window_present(self)` | `void` | 交换缓冲 |
| `my_window_set_fullscreen(self, on)` | `int` | 全屏切换；独占失败时回退桌面全屏，成功后刷新视口 |
| `my_window_msaa_samples(self)` | `int` | 驱动实际给出的 MSAA 样本数；`0` = 未启用 |
| `my_window_vsync(self)` | `int` | `SDL_GL_SetSwapInterval(1)` 是否成功 |
| `my_window_gamepad_count(self)` | `int` | 已打开的手柄数量，`0..4` |
| `my_window_gamepad_name(self, slot)` | `const char*` | SDL 手柄名称；无效槽位返回空字符串 |

推荐的每帧顺序：

```c
my_input_begin_frame(input);    /* 1. 清上一帧的边沿 */
my_window_pump(win);            /* 2. 泵事件 + 派发（UI 或 scene） */
/* 3. 更新游戏状态（读 input、改对象、my_camera_update） */
my_ui_update(ui);

if (my_renderer_begin(renderer, 1) == MY_OK) {
    /* 4a. 相机 pass：世界画在 view 的矩形里 */
    my_camera_view_begin_render(view, renderer, 1);
    my_renderer_draw_children(renderer, (my_game_obj*)world);
    my_camera_view_end_render(view, renderer);

    /* 4b. UI pass：整窗口，最后覆盖 */
    my_renderer_draw_ui(renderer, (my_game_obj*)ui);
    my_renderer_end(renderer);
}
my_window_present(win);         /* 5. 交换缓冲 */
SDL_Delay(16);                  /* 6. 约 60fps；或用自己的计时器 */
```

如果暂时不用场景/相机，也可以用旧的 `my_renderer_draw_children(win)` 画窗口树；
但世界对象和 UI 会混在一起，没有多机位。

> 上面的顺序就是 `my_game_step()` 内部做的事。用 `my_game` 时不需要自己写这个
> 循环，也不需要手动调用 `my_camera_update`；见 [game.md](game.md)。

`my_window_pump` 会一次性抽干 SDL 队列，然后统一 `flush` 派发。队列容量
`MY_DISPATCH_QUEUE_MAX`（64）；一次泵入超过 64 个事件时会丢最旧的，
`my_dispatcher_dropped()` 可以查丢弃计数。

`my_window_set_fullscreen(on)` 先尝试 `SDL_WINDOW_FULLSCREEN`；某些驱动/
分辨率会报 `ChangeDisplaySettingsEx() failed`，这时自动回退到
`SDL_WINDOW_FULLSCREEN_DESKTOP`（桌面全屏，不切分辨率），所以设置菜单里的
Fullscreen 开关在普通 Windows 桌面上也能生效。

关闭行为：

- 点窗口 X → `SDL_QUIT` / `WINDOWEVENT_CLOSE` → `MY_EV_QUIT`；
- `ESC` → `MY_EV_KEY_DOWN`，窗口的默认监听器（优先级 `-1000`）处理；
- 两者最终都只是 `my_window_request_close()`，由主循环决定何时退出；
- 窗口默认监听器**不在捕获阶段处理**，所以焦点对象仍有机会先消费 `ESC`；
- 如果焦点对象消费了 `ESC`，窗口的默认监听器就不会执行，窗口不会关闭。

### 6.3 视口与坐标换算

| 函数 / 字段 | 说明 |
|---|---|
| `self->pixel_width` / `pixel_height` | 当前像素尺寸（公开字段，只读） |
| `self->view_width` | 视口宽度（米），默认 12.8 |
| `my_window_set_view_width(self, metres)` | 设置视口宽度；高度按宽高比重算 |
| `my_window_ppm(self)` | 像素/米 |
| `my_window_view_height(self)` | 视口高度（米） |
| `my_window_pixel_to_world(self, px, py, &wx, &wy)` | 左上原点的像素 → 屏幕空间（UI 坐标，米） |
| `my_window_world_to_pixel(self, wx, wy, &px, &py)` | 屏幕空间（UI 坐标，米）→ 像素 |
| `my_window_sdl(self)` | 取出原始 `SDL_Window*`（逃生口） |

```c
double wx, wy;
int px, py;

my_window_pixel_to_world(win, 400, 300, &wx, &wy);  /* 800x600 窗口中心 */
my_window_world_to_pixel(win, 6.4, 3.0, &px, &py);
```

注意：

- 像素坐标原点是左上角，`py=0` 对应窗口顶部；`y` 向上；
- `world_to_pixel` 使用 `int` 截断，边界处可能差 1 像素；
- **窗口的 `pixel_to_world` 是屏幕空间（UI 坐标），不是相机世界坐标**：
  相机区域要用 `my_camera_view_pixel_to_world()`，见 [camera.md](camera.md)；
- 窗口视口宽度固定意味着缩放窗口会改变“可见的米数高度”，但不会缩放 UI；
- 4:3 窗口的视口高度是 `12.8 * 3/4 = 9.6m`，16:9 全屏只有
  `12.8 * 9/16 = 7.2m`。如果直接在窗口下摆世界对象，固定 `y=8` 在 16:9
  全屏会跑到视口上方。现在世界对象应放在 `my_scene` 里，由 `my_camera`
  的 `view_height` 控制可见范围。

### 6.4 公开字段

```c
struct my_window {
    my_game_obj base;           /* 窗口也是场景节点；width/height 是视口米数 */
    SDL_Window* window;
    SDL_GLContext gl;
    char* title;
    int pixel_width;
    int pixel_height;
    double view_width;
    int fullscreen;
    int close_requested;
    int msaa_samples;
    int vsync;

    SDL_GameController* gamepads[MY_WINDOW_MAX_GAMEPADS];
    int gamepad_count;
    int gamepads_ready;

    my_dispatcher input;
    uint32_t magic;
};
```

除了 `pixel_width` / `pixel_height` / `view_width` 的只读访问，其他字段请通过
API 操作。直接改 `base.width` 会破坏视口一致性。

---

## 7. my_renderer：渲染器

### 7.1 创建与要求

| 函数 | 返回 | 说明 |
|---|---|---|
| `my_renderer_new(window)` | `my_renderer*` | 要求窗口有效、GL 上下文可 current、GL ≥ 1.4 |
| `my_renderer_free(self)` | `void` | 删除白纹理；NULL 安全 |

创建过程：

1. `my_window_make_current`；
2. 读 `GL_VERSION`，低于 1.4 直接失败；
3. 创建 1×1 白纹理（无纹理对象也走同一条固定管线）。

失败时返回 `NULL`，`SDL_GetError()` 里带具体原因（无上下文、版本低、
白纹理创建失败等）。

### 7.2 一帧的绘制

| 函数 | 返回 | 说明 |
|---|---|---|
| `my_renderer_begin(self, clear)` | `int` | 绑定上下文、设视口/投影/混合、清零统计；`clear != 0` 清屏 |
| `my_renderer_end(self)` | `void` | 关闭纹理和客户端数组 |
| `my_renderer_draw_tree(self, root)` | `int` | 绘制 root 及其子树，按 world_z 稳定排序 |
| `my_renderer_draw_children(self, root)` | `int` | 只绘制 root 的子节点（窗口当根时用这个） |
| `my_renderer_draw_object(self, obj)` | `void` | 立即画一个对象，不排序 |
| `my_renderer_draw_lines(self, points, count, r, g, b, a)` | `void` | 世界坐标线段，GL_LINES |

基本用法：

```c
if (my_renderer_begin(renderer, 1) == MY_OK) {
    my_renderer_draw_children(renderer, (my_game_obj*)win);
    my_renderer_end(renderer);
}
my_window_present(win);
```

要点：

- `begin` 会设置 `glViewport`、正交投影、`GL_BLEND`（src alpha / one-minus-src-alpha），
  并关闭深度测试和背面剔除；每帧的 `objects` / `calls` 统计在这里清零。
- `end` **不交换缓冲**；交换由 `my_window_present` 负责。
- `draw_children(window)` 是旧式窗口内场景的常用形式：窗口本身不画，只画
  窗口子树。新结构里世界挂在 `my_scene`，要在相机 pass 里
  `draw_children(scene)` 或 `my_renderer_draw_scene(scene)`；UI 用
  `my_renderer_draw_ui(ui)`。
  `draw_tree(window)` 会绘制窗口自身（默认白色铺满视口），通常不应使用。
- 返回值是**实际进入批次的对象数**，不是 draw call 数；`begin` 里的统计才是
  实际绘制数（`my_renderer_object_count` / `my_renderer_draw_calls`）。
- 收集顺序是深度优先；排序按 `world_z` 升序（小的先画、在后面），z 相同
  按收集顺序稳定排列，因此同层“后添加的”盖在“先添加的”上面。
- `visible == 0` 的节点连同子树一起跳过。
- `render.a == 0` 的节点自身不进入批次，但**子树仍会遍历**；UI 的透明布局
  容器依赖这一点。跳过透明节点不会中断后续对象的绘制。
- 相机 pass 内会按世界包围圆裁剪屏幕外对象；UI pass 与低层直接绘制不裁剪。
- 连续且同纹理的对象会合批为一个 `glDrawArrays(GL_TRIANGLES)`；纹理切换时
  批次拆分。`draw_calls` 是本帧批次数，不是对象数。所有纹理必须是 POT，
  由 `my_texture` 在加载时保证。

### 7.3 调试线段

```c
double lines[] = {
    0.0, 0.0,   12.8, 0.0,     /* x 轴 */
    0.0, 0.0,   0.0,  7.5      /* y 轴 */
};

my_renderer_draw_lines(renderer, lines, 4, 0.8, 0.2, 0.2, 1.0);
```

- `points` 是 `count` 个**顶点**，每个顶点两个 `double`（x, y），世界坐标；
- `GL_LINES` 两两成线，`count` 应为偶数；
- 不参与 z 排序，调用顺序决定遮挡关系（没有深度测试）；
- 必须在 `begin` 和 `end` 之间调用；
- 会计入 `draw_calls`，但不计入 `objects`。

注意不得将“double 的个数”当作顶点数传入：数组包含 `N` 个坐标分量时，
实际顶点数是 `N / 2`。`my_camera_view_draw_grid()` 已经封装了这个换算，
自己画线时仍需注意。

### 7.4 查询

| 函数 | 返回 | 说明 |
|---|---|---|
| `my_renderer_object_count(self)` | `int` | 本帧实际绘制的对象数 |
| `my_renderer_draw_calls(self)` | `int` | 本帧 draw call 数（含 `draw_lines`） |
| `my_renderer_gl_version(self)` | `const char*` | `GL_VERSION` 字符串 |
| `my_renderer_gl_renderer(self)` | `const char*` | `GL_RENDERER` 字符串 |
| `my_renderer_screenshot(self, path)` | `int` | 把当前后缓冲保存为 PNG（窗口像素尺寸）；要在 present 之前调用 |

统计从最近一次 `my_renderer_begin` 开始累计；`free` 后不要再用。
截图失败返回负 errno，原因在 `SDL_GetError()`。

### 7.5 相机 pass 与多机位

世界对象不再直接挂在窗口下，而是挂在 `my_scene`；`my_camera_view` 是窗口里
的 UI 矩形，负责把 scene 画进这个矩形。完整说明见 [camera.md](camera.md)。

| 函数 | 返回 | 说明 |
|---|---|---|
| `my_renderer_begin_camera(r, camera, px, py, pw, ph, clear)` | `int` | 设置 viewport/scissor、相机投影和 view；`px/py` 是窗口左上原点的像素 |
| `my_renderer_end_camera(r)` | `void` | 恢复整窗口视口、关闭 scissor、切回 UI 投影 |
| `my_renderer_draw_scene(r, scene)` | `int` | 画 scene 的子节点（不画 scene 自己） |
| `my_renderer_draw_camera(r, camera, scene, px, py, pw, ph)` | `int` | `begin_camera + draw_scene + end_camera` 的便捷版 |
| `my_renderer_draw_ui(r, ui_root)` | `int` | 整窗口 UI 投影 + identity view，画 UI 子树 |

典型一帧：

```c
my_renderer_begin(r, 1);

my_camera_view_begin_render(main_view, r, 1);
my_renderer_draw_children(r, (my_game_obj*)world);
my_camera_view_end_render(main_view, r);

/* 第二个机位可以继续画；后画的覆盖先画的 */
my_camera_view_draw(pip_view, r);

my_renderer_draw_ui(r, (my_game_obj*)ui);
my_renderer_end(r);
```

`my_camera_view` 是像素矩形 UI 控件，默认 `z=-1000`、`alpha=0`、`pickable=1`：
它不参与 UI 绘制，但会接住指针，把事件换算成世界坐标后转发给 scene。UI 永远
画在相机区域之后，所以菜单可以盖住世界。

> 相机 pass 用 `glViewport + glScissor`，不是 FBO；Windows XP 的 GL 1.4 驱动
> 也能用。**显示矩形本身**不能旋转/做后处理（相机内容可以旋转），但分屏、
> 画中画、小地图都足够。

### 7.6 my_scene / my_camera / my_camera_view 速查

**my_scene**

| 函数 | 返回 | 说明 |
|---|---|---|
| `my_scene_new(window, name)` | `my_scene*` | 独立世界根；世界对象用 `my_game_obj_add_child` 挂进来 |
| `my_scene_destroy(self)` | `void` | 递归销毁世界对象并放掉调用者引用 |
| `my_scene_valid(self)` | `int` | magic 检查 |
| `my_scene_get/put(self)` | `void` | 强引用；camera_view 内部使用 |
| `my_scene_dispatcher(self)` | `my_dispatcher*` | 世界自己的 focus/hover/pressed |
| `my_scene_dispatch(self, ev)` | `int` | 派发一个已经是世界坐标的事件 |
| `my_scene_set_ops(self, ops, user)` | `void` | 绑定 enter/leave/pause/resume/update 回调 |
| `my_scene_get_ops/userdata` | 对应类型 | 查询场景回调和用户数据 |
| `my_scene_enter/leave/pause/resume` | `void` | 生命周期通知；幂等，my_game 自动调用 |
| `my_scene_update(self, dt)` | `void` | 仅 `entered && !paused` 时调用 update 回调 |
| `my_scene_entered/paused/active` | `int` | 查询生命周期状态 |
| `my_scene_get_mode(self)` | `my_scene_mode` | `NORMAL` / `ADDITIVE` / `MODAL` |
| `my_scene_update_count(self)` | `unsigned long` | 已执行的 update 次数（调试/测试） |

独立使用时，场景生命周期要自己调；使用 `my_game` 时由栈自动管理。
`my_game_push_scene` / `my_game_replace_scene` 成功即接管调用者那份引用，
失败时调用者仍拥有它。栈的完整规则见 [scene.md](scene.md)。

**my_camera**

| 函数 | 返回 | 说明 |
|---|---|---|
| `my_camera_new(name)` | `my_camera*` | 正交机位，默认 `view_height=9.6` |
| `my_camera_destroy(self)` | `void` | 放掉 target 强引用并销毁 |
| `my_camera_set_position(self, x, y)` | `void` | 可见区域中心（米） |
| `my_camera_set_rotation(self, degrees)` | `void` | 相机滚转，逆时针为正 |
| `my_camera_set_view_height(self, m)` | `void` | 可见高度；越小越近 |
| `my_camera_view_height(self)` | `double` | 当前可见高度 |
| `my_camera_zoom_by(self, factor)` | `void` | `view_height /= factor` |
| `my_camera_set_clear_color(...)` | `void` | 相机矩形清屏色 |
| `my_camera_follow(self, target, speed)` | `void` | 强引用目标；`speed=0` 立即吸附 |
| `my_camera_clear_follow(self)` | `void` | 停止跟随 |
| `my_camera_set_deadzone(self, w, h)` | `void` | 中心死区（米） |
| `my_camera_set_bounds(...)` | `void` | 相机中心边界 |
| `my_camera_update(self, dt)` | `void` | 跟随/平滑/死区/边界 |

**my_camera_view**

| 函数 | 返回 | 说明 |
|---|---|---|
| `my_camera_view_new(ui, cam, scene, x, y, w, h)` | `my_camera_view*` | 自定义像素矩形 |
| `my_camera_view_new_fullscreen(ui, cam, scene)` | `my_camera_view*` | 默认全屏，随窗口 resize |
| `my_camera_view_destroy(self)` | `void` | 放掉 camera/scene 强引用 |
| `my_camera_view_set_rect/anchor/fullscreen` | `void` | 布局 |
| `my_camera_view_pixel_to_world(self, px, py, &wx, &wy)` | `void` | 像素 → 世界 |
| `my_camera_view_world_to_pixel(self, wx, wy, &px, &py)` | `void` | 世界 → 像素 |
| `my_camera_view_visible_rect(...)` | `void` | 可见世界 AABB |
| `my_camera_view_draw_grid(self, renderer, spacing, red, green, blue, alpha)` | `void` | 相机 pass 内画米制网格（自动限制线数） |
| `my_camera_view_draw_axes(self, r)` | `void` | 相机 pass 内画世界 X/Y 轴 |
| `my_camera_view_begin_render/draw_scene/end_render` | `int`/`void` | 相机 pass |
| `my_camera_view_draw(self, renderer)` | `int` | begin + draw scene + end |
| `my_camera_view_set_event_fn(self, fn, user)` | `void` | 替换场景事件出口；`NULL` 恢复直接转发给 scene |
| `my_camera_view_get_event_fn(self)` | 函数指针 | 查询当前事件出口 |

`my_game` 会把 `set_event_fn` 指向自己的场景栈路由器；单独使用 camera_view
时可以完全不设置它。完整示例、分屏与生命周期说明见 [camera.md](camera.md)。

### 7.7 my_game 速查

`my_game` 是高层便利层，封装默认对象、场景栈与主循环；完整说明见
[game.md](game.md)。根场景在 `my_game_new` 后尚未 `enter`，首次
`my_game_step` 或 `my_game_draw` 前会自动 `enter`，因此业务可以在此之前
设置 `my_scene_ops`。

| 函数 | 返回 | 说明 |
|---|---|---|
| `my_game_new(title, w, h)` | `my_game*` | 创建窗口/渲染器/音频/根 scene/camera/UI/input/view |
| `my_game_free(self)` | `void` | 按顺序释放 my_game 拥有的一切 |
| `my_game_window/renderer/audio/scene/camera/input/ui/view` | 对应类型 | 访问默认/根对象 |
| `my_game_scene(self)` | `my_scene*` | 栈底根场景 |
| `my_game_top_scene(self)` | `my_scene*` | 栈顶场景 |
| `my_game_scene_count(self)` | `int` | 当前栈大小（不含尚未应用的切换） |
| `my_game_scene_at(self, i)` | `my_scene*` | 0 = 根；越界返回 `NULL` |
| `my_game_push_scene(self, scene, mode)` | `int` | 压入 `ADDITIVE` / `MODAL` 场景 |
| `my_game_pop_scene(self)` | `int` | 弹出栈顶；根场景不可弹出 |
| `my_game_replace_scene(self, scene)` | `int` | 清空整个栈并替换根场景 |
| `my_game_apply_scene_changes(self)` | `int` | 立即应用排队切换；一般由 `step` 自动调用 |
| `my_game_dispatch_event(self, ev)` | `int` | 按栈顶→底派发世界事件，modal 处停止 |
| `my_game_create_ui(self)` | `my_ui*` | 额外 UI 根（菜单/HUD）；my_game 拥有并自动绘制 |
| `my_game_set_update(self, fn, user)` | `void` | 每帧全局更新（场景更新之前） |
| `my_game_set_world_draw(self, fn, user)` | `void` | 相机 pass 内、场景之前的背景绘制 |
| `my_game_set_before_present(self, fn, user)` | `void` | present 前回调（截图） |
| `my_game_mainloop(self)` | `int` | 跑主循环直到关闭（`my_game` 的方法） |
| `my_game_run_frames(self, n)` | `int` | 跑 n 帧；`n <= 0` 无限 |
| `my_game_step(self)` | `int` | 手动跑一帧 |
| `my_game_draw(self)` | `int` | 只更新 UI + 渲染，不泵事件/不 present |
| `my_game_quit` / `my_game_should_close` | `void` / `int` | 请求/查询关闭 |
| `my_game_frame_count/dt/elapsed` | `unsigned long`/`double` | 帧数、上一帧 dt、总时间 |
| `my_game_set_frame_delay(self, ms)` | `void` | 有 vsync 时默认 0，否则 16；0 = 不限制 |

**自动行为**：`my_input_begin_frame`、`my_window_pump`、场景 update、
`my_camera_update`、`my_ui_update`、相机 pass、场景栈绘制、UI pass、present
与帧尾场景切换均由 my_game 完成。业务代码不得重复调用 `my_camera_update`。
场景回调中不得直接销毁场景；push/pop/replace 会延迟到帧尾统一应用。

`my_game_apply_scene_changes` 仅用于测试或工具同步检查；正常运行时不得在
渲染回调中调用，否则会提前切换场景。场景切换应用期间重入调用返回
`MY_EBUSY`。

---

## 8. my_texture：纹理

`my_texture` 是 `my_object` 的派生类型，用引用计数管理 GL 纹理生命周期。

### 8.1 API

| 函数 | 返回 | 说明 |
|---|---|---|
| `my_texture_load(path)` | `my_texture*` | 从 PNG/JPG 加载；引用计数 1 |
| `my_texture_from_surface(surface)` | `my_texture*` | 从任意格式的 `SDL_Surface` 创建 POT 纹理；调用者保留 surface |
| `my_texture_get(self)` | `void` | 引用 +1；NULL 安全 |
| `my_texture_put(self)` | `void` | 引用 -1；归零时删除 GL 纹理 |
| `my_texture_valid(self)` | `int` | magic 检查 |
| `my_texture_id(self)` | `unsigned int` | GL 纹理名；无效返回 0 |
| `my_texture_width(self)` / `height(self)` | `int` | 原始内容像素尺寸 |
| `my_texture_tex_width(self)` / `tex_height(self)` | `int` | 实际 GL 纹理尺寸，2 的幂 |

### 8.2 使用约定

```c
my_texture* tex = my_texture_load("assets/player.png");
if (tex == NULL) {
    fprintf(stderr, "texture: %s\n", SDL_GetError());
    return;
}
my_game_obj_set_texture(player, tex);
my_texture_put(tex);        /* 对象持有一份，调用者放掉自己的 */
```

- **加载与释放均要求当前存在 GL 上下文**：窗口有效且上下文已创建。
  在 `my_window_destroy` 之后释放纹理，`glDeleteTextures` 没有上下文，属于未定义行为。
- `my_texture_load` 内部会 `IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG)`；不负责 `IMG_Quit`。
- 上传时统一转成 RGBA32，并**上下翻转**，所以纹理的 `v=0` 对应图片底部，
  与世界坐标 y 向上一致。
- 所有 GL 纹理都是 2 的幂。非 2 次幂图片**不缩放**，像素放在透明 POT 画布
  左下角；`my_texture_width/height` 是原图尺寸，`my_texture_tex_width/height`
  是 GL 纹理尺寸。
- `my_game_obj_set_texture` 会把 UV 设为内容矩形
  `(0,0)-(width/tex_width, height/tex_height)`，所以默认不会显示 POT 留白。
  图集子矩形在 `set_texture` 之后用 `my_game_obj_set_uv` 覆盖。
- 过滤是 `GL_LINEAR`，包裹是 `GL_CLAMP_TO_EDGE`。
- `my_texture_from_surface` 会复制/转换表面，调用者仍拥有传入的 surface。
- 纹理的 `name` 在 `my_texture_load` 里被设为路径，方便调试；`from_surface` 没有名字。

---

## 9. my_event：事件、监听器、派发器

事件系统的完整分层、派发顺序和设计取舍见 [events.md](events.md)。本节是
API 参考和使用规则。

### 9.1 数据流

```text
SDL_Event
    │  my_window_pump()：翻译 + 像素/世界坐标换算 + 入队
    ▼
my_event（栈上 POD，值语义）
    │  my_dispatcher_flush()
    │    1. 通知链（输入映射、日志）——在场景派发之前
    │    2. 命中测试 → 捕获（窗口→父）→ 目标 → 冒泡（父→窗口）
    ▼
ops->event（类型行为） / 实例监听器（业务）
```

### 9.2 事件结构

```c
struct my_event {
    int type;                   /* MY_EV_* */
    unsigned int flags;         /* MY_EVF_HANDLED / MY_EVF_CLICKED */
    int phase;                  /* MY_EV_PHASE_CAPTURE / TARGET / BUBBLE */
    double time_ms;             /* SDL_GetTicks()，毫秒 */

    struct my_window* window;   /* 弱引用，只用于查询 */

    double px, py;              /* 像素坐标（左上原点） */
    double wx, wy;              /* 米；窗口事件=屏幕空间，scene 事件=相机世界 */

    int button;                 /* 鼠标键：1 左、2 中、3 右 */
    int pressed;                /* 0/1 */
    int key;                    /* SDL_Keycode，如 SDLK_a */
    int scancode;
    int repeat;
    int mods;                   /* SDL_GetModState() */
    double wheel_x, wheel_y;

    int gamepad;                /* 手柄槽位 0..3；-1 = 未知 */
    int gamepad_button;         /* SDL_CONTROLLER_BUTTON_* */
    int gamepad_axis;           /* SDL_CONTROLLER_AXIS_* */
    double gamepad_value;       /* 轴值 -1..1 */

    char text[MY_EV_TEXT_MAX];  /* UTF-8，仅 MY_EV_TEXT */

    my_game_obj* target;        /* 当前接收者，派发器填 */
};
```

事件是值语义：入队、合成 ENTER/LEAVE 时整体拷贝，`text` 是内嵌数组，
不存在借用指针。回调结束后事件失效，不要保存 `my_event*`。

`wx/wy` 的含义取决于派发器：

- 窗口 UI 派发器：屏幕空间米数，可用 `my_window_pixel_to_world` 换算；
- `my_camera_view` 转发到 `my_scene` 的事件：相机世界坐标，由 view 换算。

UI 永远先于相机区域命中，所以设置菜单盖住世界时，世界对象不会收到指针事件。
详见 [camera.md](camera.md)。

### 9.3 事件类型

| 类型 | 触发 | 有效字段 | 默认目标 |
|---|---|---|---|
| `MY_EV_QUIT` | 点窗口 X / `SDL_QUIT` | — | 窗口 |
| `MY_EV_RESIZE` | 窗口像素尺寸变化 | `px/py` = 新像素尺寸；`wx/wy` = 新屏幕空间米数 | 窗口 |
| `MY_EV_FOCUS_IN` | 窗口获得系统焦点；或焦点对象变化（合成） | — | 窗口 / 新焦点对象 |
| `MY_EV_FOCUS_OUT` | 窗口失去系统焦点；或焦点对象变化（合成） | — | 窗口 / 旧焦点对象 |
| `MY_EV_KEY_DOWN` | 按键按下（含 repeat） | `key`、`scancode`、`repeat`、`mods` | 焦点对象，否则窗口 |
| `MY_EV_KEY_UP` | 按键抬起 | `key`、`scancode`、`mods` | 焦点对象，否则窗口 |
| `MY_EV_TEXT` | 文本输入 | `text`（UTF-8） | 焦点对象，否则窗口 |
| `MY_EV_MOUSE_MOVE` | 鼠标移动 | `px/py`、`wx/wy` | 捕获对象，否则 hover，否则窗口 |
| `MY_EV_MOUSE_DOWN` | 鼠标按下 | `button`、`pressed=1`、坐标 | 命中对象，否则窗口 |
| `MY_EV_MOUSE_UP` | 鼠标抬起 | `button`、`pressed=0`、坐标 | 捕获对象，否则命中对象，否则窗口 |
| `MY_EV_MOUSE_ENTER` | **合成**：指针进入对象 | 拷贝来源事件坐标 | 进入的对象 |
| `MY_EV_MOUSE_LEAVE` | **合成**：指针离开对象 | 拷贝来源事件坐标 | 离开的对象 |
| `MY_EV_WHEEL` | 滚轮 | `wheel_x/wheel_y`、当前鼠标坐标 | hover，否则窗口 |
| `MY_EV_WINDOW_ENTER` | 指针进入窗口 | — | 窗口 |
| `MY_EV_WINDOW_LEAVE` | 指针离开窗口 | — | 窗口 |
| `MY_EV_GAMEPAD_ADDED` | 手柄接入 | `gamepad` = 槽位 | 窗口 |
| `MY_EV_GAMEPAD_REMOVED` | 手柄拔出 | `gamepad` = 槽位 | 窗口 |
| `MY_EV_GAMEPAD_BUTTON_DOWN` | 手柄按钮按下 | `gamepad_button`、`pressed=1` | 焦点对象，否则窗口 |
| `MY_EV_GAMEPAD_BUTTON_UP` | 手柄按钮抬起 | `gamepad_button`、`pressed=0` | 焦点对象，否则窗口 |
| `MY_EV_GAMEPAD_AXIS` | 摇杆/扳机轴 | `gamepad_axis`、`gamepad_value` | 焦点对象，否则窗口 |

`MY_EV_FOCUS_IN/OUT` 有两个来源：操作系统焦点变化（发给窗口）和焦点对象
变化（合成给旧/新对象）。做控件时通常只关心后者。

### 9.4 返回值、标志与阶段

```c
#define MY_EV_CONTINUE 0    /* 没处理，继续 */
#define MY_EV_CONSUMED 1    /* 已处理，停止冒泡 */
```

| 标志 / 阶段 | 说明 |
|---|---|
| `MY_EVF_HANDLED` | 派发器在有人消费后设置；处理函数通常**不用**自己设 |
| `MY_EVF_CLICKED` | UI 语义：一次完整点击（在按钮内按下并在按钮内抬起） |
| `MY_EV_PHASE_CAPTURE` | 捕获阶段：窗口到目标父节点，只调捕获监听器 |
| `MY_EV_PHASE_TARGET` | 目标阶段：`ops->event` + 全部监听器 |
| `MY_EV_PHASE_BUBBLE` | 冒泡阶段：目标父节点到窗口，调普通监听器 |

阶段数值是 `CAPTURE=1`、`TARGET=2`、`BUBBLE=3`；业务代码应该用宏，不要写死数字
（旧版本的 `TARGET=1/BUBBLE=2` 已经变了）。

处理函数返回 `MY_EV_CONSUMED` 后，派发器置 `MY_EVF_HANDLED` 并停止后续阶段。
如果只是想“观察”，返回 `MY_EV_CONTINUE`。

### 9.5 实例监听器

监听器挂在某个具体对象上，适合业务逻辑；不需要为每种行为派生新类型。

```c
static int on_player_event(my_object* self, my_event* ev, void* userdata)
{
    my_game_obj* player = (my_game_obj*)self;

    (void)userdata;
    if (ev->type == MY_EV_MOUSE_ENTER) {
        my_game_obj_set_alpha(player, 0.80);
        return MY_EV_CONSUMED;
    }
    if (ev->type == MY_EV_MOUSE_LEAVE) {
        my_game_obj_set_alpha(player, 1.0);
        return MY_EV_CONSUMED;
    }
    return MY_EV_CONTINUE;
}

my_listener* node = my_object_listen(
    &player->base,
    MY_EV_MASK(MY_EV_MOUSE_ENTER) | MY_EV_MASK(MY_EV_MOUSE_LEAVE),
    10,                 /* priority，大的先调用 */
    on_player_event,
    NULL);              /* userdata */
```

| 函数 | 返回 | 说明 |
|---|---|---|
| `my_object_listen(self, mask, priority, call, userdata)` | `my_listener*` | 普通监听器：目标 + 冒泡；失败返回 `NULL` |
| `my_object_listen_capture(self, mask, priority, call, userdata)` | `my_listener*` | 捕获监听器：捕获阶段先调用，目标阶段也会调用 |
| `my_object_unlisten(listener)` | `void` | 摘除并释放；NULL 安全 |

捕获监听器示例（窗口级快捷键/容器拦截）：

```c
static int on_capture(my_object* self, my_event* ev, void* userdata)
{
    (void)self;
    (void)userdata;
    if (ev->type == MY_EV_MOUSE_DOWN) {
        /* 这里早于目标对象；返回 CONSUMED 可以完全拦截 */
    }
    return MY_EV_CONTINUE;
}

my_listener* cap = my_object_listen_capture(
    &win->base.base, MY_EV_MASK(MY_EV_MOUSE_DOWN), 500, on_capture, NULL);
```

规则：

- `mask` 是 `MY_EV_MASK(type)` 的或；事件类型必须 `< 32`；
- 同一对象上按 `priority` 从大到小调用，相同优先级按注册顺序；
- **捕获阶段只调用捕获监听器，不调用 `ops->event`**；所以祖先控件不会在
  捕获阶段抢走事件；
- **目标阶段 `ops->event` 先于该对象的监听器执行**；`ops->event` 返回
  `CONSUMED` 不会跳过同一对象的监听器（监听器仍会收到事件），但会阻止
  继续向父节点冒泡；
- 捕获监听器在目标阶段也会被调用一次（此时 `phase == TARGET`）；
- 捕获阶段返回 `CONSUMED` 会阻止目标阶段和冒泡阶段；
- 某个监听器返回 `CONSUMED` 会跳过同一对象上剩余的监听器，并停止冒泡；
- 回调里可以 `my_object_unlisten`（遍历时先取了 next）；
- 对象销毁时，剩余监听器由 `my_object_free` 自动释放，不需要手动摘；
- `self` 是监听器挂载的对象（`my_object*`），需要派生类型时用 `MY_CONTAINER_OF`。

按钮的监听器典型写法（详见第 11 节）：

```c
static int on_button_up(my_object* self, my_event* ev, void* userdata)
{
    (void)self;
    if (ev->type == MY_EV_MOUSE_UP && (ev->flags & MY_EVF_CLICKED) != 0) {
        /* 一次完整点击 */
        return MY_EV_CONSUMED;
    }
    return MY_EV_CONTINUE;
}
```

### 9.6 全局通知链

通知链在场景派发**之前**看到所有事件，适合输入映射、调试日志等“旁观者”。

| 函数 | 返回 | 说明 |
|---|---|---|
| `my_dispatcher_notifier_add(dispatcher, priority, call, data)` | `my_notifier*` | 添加；大的先调用 |
| `my_dispatcher_notifier_del(notifier)` | `void` | 摘除并释放 |

```c
static int log_event(my_notifier* self, my_event* ev)
{
    (void)self;
    printf("event %d at (%.2f, %.2f)\n", ev->type, ev->wx, ev->wy);
    return MY_EV_CONTINUE;      /* 不阻断场景派发 */
}
```

- 返回 `MY_EV_CONSUMED` 会设置 `MY_EVF_HANDLED` 并**完全跳过场景派发**；
- `my_input_attach` 就是添加一个优先级 100 的通知器；
- 通知器节点归添加者所有；`my_dispatcher_free` 会释放仍未摘除的节点，
  但如果节点指针仍由其他代码持有，必须先摘除，否则会悬垂。输入映射因此要求
  “先 detach，再销毁窗口”。

### 9.7 派发器

窗口内嵌一个 `my_dispatcher`，通常只通过 `my_window_dispatcher(win)` 拿到。

| 函数 | 返回 | 说明 |
|---|---|---|
| `my_dispatcher_focus(self)` | `my_game_obj*` | 当前键盘焦点（借用） |
| `my_dispatcher_hover(self)` | `my_game_obj*` | 当前悬停对象（借用） |
| `my_dispatcher_pressed(self)` | `my_game_obj*` | 当前指针捕获对象（借用） |
| `my_dispatcher_set_root(self, root)` | `void` | 改事件树根（窗口 UI 或 scene）；清空焦点/拾取缓存 |
| `my_dispatcher_set_focus(self, obj)` | `void` | 主动设焦点，会合成 FOCUS_OUT/IN |
| `my_dispatcher_clear_hover(self)` | `void` | 清 hover 并给旧对象合成 LEAVE |
| `my_dispatcher_clear_pointer(self)` | `void` | 清 hover + pressed；窗口失焦时用 |
| `my_dispatcher_pick(self, wx, wy)` | `my_game_obj*` | 做一次命中测试，返回最上层对象；使用缓存 |
| `my_dispatcher_pick_rebuilds(self)` | `unsigned int` | 拾取缓存的重建次数（调试/性能） |
| `my_dispatcher_dropped(self)` | `unsigned int` | 因队列满而丢弃的事件数 |
| `my_dispatcher_push(self, ev)` | `void` | 入队（不立即派发） |
| `my_dispatcher_flush(self)` | `int` | 派发队列中的全部事件，返回数量 |
| `my_dispatcher_dispatch_now(self, ev)` | `int` | 跳过队列立即派发；返回是否被消费 |

`my_dispatcher_init/free` 由 `my_window` 调用；自己内嵌派发器时才需要它们
（见第 17 节）。

### 9.8 派发规则

| 事件 | 路由 |
|---|---|
| `MOUSE_MOVE` | 有捕获 → 捕获对象；否则最上层命中对象；否则窗口 |
| `MOUSE_DOWN` | 命中对象（无命中则窗口）；同时设置 `focus` 和 `pressed` |
| `MOUSE_UP` | 捕获对象；抬起后清捕获，再重算 hover |
| `MOUSE_ENTER/LEAVE` | 由 hover 变化合成，发给进入/离开的对象 |
| `KEY_DOWN/UP/TEXT` | 焦点对象，沿父链冒泡到窗口；没有焦点则直接窗口 |
| `GAMEPAD_BUTTON_*/AXIS` | 焦点对象，沿父链冒泡到窗口；没有焦点则直接窗口 |
| `GAMEPAD_ADDED/REMOVED` | 窗口 |
| `WHEEL` | hover 对象，否则窗口 |
| `RESIZE/QUIT/FOCUS/WINDOW_*` | 窗口 |

所有经过场景派发的事件都走 **捕获 → 目标 → 冒泡**：捕获从窗口向下到目标
父节点，冒泡从目标父节点向上到窗口。窗口是根，所以它会在捕获和冒泡各收到
一次（`phase` 不同）；窗口默认监听器只在非捕获阶段处理 ESC/QUIT。

命中测试与渲染共用一套规则：

- 从窗口的**子节点**开始收集（窗口自身不参与命中）；
- 跳过 `visible == 0` 的子树；
- 只收集 `width > 0 && height > 0 && render.a > 0` 的对象；
- 按 `world_z` 升序排序，从后往前用 `my_game_obj_contains()` 判断；
- 不做逐像素 alpha 测试，透明区域仍可能挡住下层。

**拾取缓存**：收集/排序结果按根子树版本缓存；纯位置/旋转/缩放变化不会
重排，因为命中测试读取实时 transform。以下操作会让根子树缓存失效：

- `add_child` / `del_child` / 对象销毁；
- `z` 变化（影响排序）；
- 尺寸、锚点、可见性、可拾取性；
- `ops->init` 执行、窗口 resize 导致的 UI 尺寸变化。

因此**改对象请用 setter**：直接写 `obj->x = ...` 不会更新 world transform，
下一次拾取可能仍按旧 transform 判断。`my_dispatcher_pick_rebuilds()` 可以
用来观察重建次数。

`focus` / `hover` / `pressed` 都是弱引用。对象销毁时 `my_object_free` 会调用
`my_event_target_gone`，把派发器里指向它的指针清掉，所以正常销毁不会悬垂。
不要在事件回调里销毁对象——派发栈上还握着它和祖先链，应该置“待销毁”标志，
在 `pump` 之后统一处理。

### 9.9 合成事件与坐标

- `MOUSE_ENTER/LEAVE` 不是 SDL 事件，由派发器在 hover 变化时合成；
- 焦点变化（鼠标按下、`set_focus`）会合成 `FOCUS_OUT/IN`；
- 合成事件拷贝来源事件的坐标、`time_ms`、`window`，但 `flags` 和 `target` 重置；
- 键盘/文本/退出/焦点事件的 `px/py/wx/wy` 为 0；
- `MY_EV_RESIZE` 的 `px/py` 是新像素尺寸，`wx/wy` 是新屏幕空间米数；
- `MOUSE_UP` 的 `ev->target` 是当前冒泡节点，不一定是按下时的对象；按下对象
  用 `my_dispatcher_pressed()` 在抬起前查询，或者用 `MY_EVF_CLICKED`。

---

## 10. my_input：输入映射

输入映射把“W 键”“鼠标左键”从游戏逻辑里拿掉，逻辑只认 `move_x`、`fire`
这样的具名动作。

### 10.1 API

| 函数 | 返回 | 说明 |
|---|---|---|
| `my_input_new()` | `my_input*` | 创建；失败返回 `NULL` |
| `my_input_free(self)` | `void` | 释放；不会自动 detach |
| `my_input_bind_key(self, action, key)` | `int` | 单键 → 动作；动作不存在会自动注册 |
| `my_input_bind_key_pair(self, action, negative, positive)` | `int` | 一对键 → 轴 |
| `my_input_bind_mouse(self, action, button)` | `int` | 鼠标键 → 动作 |
| `my_input_bind_gamepad_button(self, action, button)` | `int` | 手柄按钮 → 动作 |
| `my_input_bind_gamepad_axis(self, action, axis, invert)` | `int` | 手柄轴 → 轴（`invert` 取反） |
| `my_input_set_deadzone(self, deadzone)` | `void` | 摇杆死区，默认 `0.2`，范围 `0..0.9` |
| `my_input_deadzone(self)` | `double` | 当前死区 |
| `my_input_attach(self, dispatcher)` | `my_notifier*` | 挂到通知链（优先级 100） |
| `my_input_detach(node)` | `void` | 摘链并释放节点 |
| `my_input_begin_frame(self)` | `void` | 清 `pressed/released` 边沿 |
| `my_input_down(self, action)` | `int` | 当前是否按住 |
| `my_input_pressed(self, action)` | `int` | 本帧是否刚按下 |
| `my_input_released(self, action)` | `int` | 本帧是否刚松开 |
| `my_input_axis(self, action)` | `double` | 轴值，`-1..1` |
| `my_input_action_count(self)` | `int` | 已注册动作数 |
| `my_input_action_name(self, id)` | `const char*` | 调试用；无效 id 返回 `NULL` |

### 10.2 绑定与帧协议

```c
my_input* input = my_input_new();
my_input_bind_key_pair(input, "move_x", SDLK_a, SDLK_d);
my_input_bind_key_pair(input, "move_x", SDLK_LEFT, SDLK_RIGHT);
my_input_bind_key_pair(input, "move_y", SDLK_s, SDLK_w);
my_input_bind_key(input, "jump", SDLK_SPACE);
my_input_bind_mouse(input, "fire", 1);

/* 手柄：左摇杆移动，Y 重置。SDL 的左摇杆 Y 向上是 -1，所以要 invert */
my_input_bind_gamepad_axis(input, "move_x", SDL_CONTROLLER_AXIS_LEFTX, 0);
my_input_bind_gamepad_axis(input, "move_y", SDL_CONTROLLER_AXIS_LEFTY, 1);
my_input_bind_gamepad_button(input, "reset", SDL_CONTROLLER_BUTTON_Y);

my_notifier* input_node = my_input_attach(input, my_window_dispatcher(win));

while (!my_window_should_close(win)) {
    my_input_begin_frame(input);    /* 必须在 pump 之前 */
    my_window_pump(win);

    double ax = my_input_axis(input, "move_x");
    if (my_input_pressed(input, "jump")) {
        /* 起跳 */
    }
    /* ... */
}
```

- 动作和绑定都有上限：`MY_INPUT_MAX_ACTIONS`（32）、`MY_INPUT_MAX_BINDINGS`（64）；
- 动作名最长 31 个字符（`char name[32]`），超出会截断；
- 同名动作复用；多个绑定可以指向同一个动作；
- `begin_frame` 清边沿，`pressed/released` 只在本次 pump 后到下一次
  `begin_frame` 之前为真；
- 同时按住的键最多记录 32 个，鼠标键最多 8 个，手柄按钮最多 32 个、轴 8 个，
  超出部分忽略；
- `FOCUS_OUT` / `WINDOW_LEAVE` 会清空所有按键、鼠标和手柄状态，避免“按键卡住”；
- 手柄拔出（`MY_EV_GAMEPAD_REMOVED`）会清空全部手柄状态；
- 多个手柄的按钮/轴会合并成同一份输入状态，不区分槽位；需要分玩家时直接
  监听 `MY_EV_GAMEPAD_*` 的 `gamepad` 字段；
- 输入映射是通知器，在场景派发之前运行，UI 消费事件不会影响它。

### 10.3 轴语义

`my_input_axis` 统计两类轴绑定：

- `bind_key_pair`：正键按住 `+1`，负键按住 `-1`，两者都按住为 `0`；
- `bind_gamepad_axis`：读摇杆原始值，先减死区再归一化到 `0..1`，`invert`
  为真时取反；
- 同一个动作可以绑多对键/多个轴（例如 A/D、左右方向键、左摇杆），结果相加后
  clamp 到 `-1..1`；
- 单键、鼠标、手柄按钮绑定只影响 `down/pressed/released`，不贡献轴值；
- 手柄轴动作的 `down` 在 `|raw| > deadzone` 时为真，`pressed/released` 是
  跨越死区的边沿。

默认死区 `0.2`；需要更灵敏或更防漂移时用 `my_input_set_deadzone()`。

### 10.4 清理

```c
if (input_node != NULL) {
    my_input_detach(input_node);    /* 先摘链 */
    input_node = NULL;
}
my_input_free(input);
```

`my_input_free` 只释放输入对象，不会从派发器上摘节点。先 detach 再 free，
否则派发器还持有指向已释放对象的指针。窗口销毁前也要完成这一步。

---

## 11. my_button / my_slider：内置控件

两个控件都是 `my_game_obj` 派生类型，挂在场景树里就能画、能命中。

### 11.1 my_button

```c
struct my_button {
    my_game_obj base;
    double base_r, base_g, base_b;  /* 基础色 */
    int hovered;
    int pressed;
    unsigned int clicks;
    uint32_t magic;
};
```

| 函数 | 返回 | 说明 |
|---|---|---|
| `my_button_new(name, width, height, r, g, b)` | `my_button*` | 创建按钮，颜色 clamp 到 `0..1` |
| `my_button_valid(self)` | `int` | magic 检查 |
| `my_button_set_color(self, r, g, b)` | `void` | 改基础色，并按当前状态刷新显示 |
| `my_button_clicks(self)` | `unsigned int` | 累计完整点击数 |
| `my_button_hovered(self)` | `int` | 是否悬停 |
| `my_button_pressed(self)` | `int` | 是否按住 |

交互规则：

- `MOUSE_ENTER/LEAVE` 改 `hovered`，悬停时颜色提亮 `+0.12`；
- `MOUSE_DOWN`（左键，且在矩形内）进入 `pressed`，颜色乘 `0.70`；
- `MOUSE_UP`（左键，且此前按下）：
  - 指针仍在矩形内 → `clicks++`，并在事件上置 `MY_EVF_CLICKED`；
  - 指针已经移出 → 不算点击，只重置 `pressed`；
- 只响应鼠标左键（`button == 1`）；
- 按钮的 `ops->event` 会消费这些事件，但**实例监听器仍会收到**
  （同一对象先跑 ops，再跑监听器），所以业务用监听器即可：

```c
static int on_button_click(my_object* self, my_event* ev, void* userdata)
{
    my_button* button = MY_CONTAINER_OF(
        MY_CONTAINER_OF(self, my_game_obj, base), my_button, base);

    (void)userdata;
    if (ev->type != MY_EV_MOUSE_UP || (ev->flags & MY_EVF_CLICKED) == 0) {
        return MY_EV_CONTINUE;
    }
    printf("clicked %u times\n", my_button_clicks(button));
    return MY_EV_CONSUMED;
}
```

按钮没有 `on_click` 回调字段；用监听器 + `MY_EVF_CLICKED`，或每帧轮询
`my_button_clicks()`。

### 11.2 my_slider

```c
struct my_slider {
    my_game_obj base;       /* 轨道 */
    my_game_obj* knob;      /* 子节点，slider 拥有 */
    double value;           /* 0..1 */
    double knob_width;
    int dragging;
    uint32_t magic;
};
```

| 函数 | 返回 | 说明 |
|---|---|---|
| `my_slider_new(name, width, height, knob_width, knob_height)` | `my_slider*` | 创建轨道 + 滑块；`value` 默认 0.5 |
| `my_slider_valid(self)` | `int` | magic 检查 |
| `my_slider_set_value(self, value)` | `void` | 设置值并移动滑块，clamp 到 `0..1` |
| `my_slider_value(self)` | `double` | 当前值 |
| `my_slider_dragging(self)` | `int` | 是否正在拖动 |

几何关系：

```text
knob.x = (value - 0.5) * (width - knob_width)
```

`knob.x` 是局部坐标（轨道中心为 0，锚点默认 0.5）。`knob` 是 slider 的子节点，
由 slider 拥有；不要把它 `del_child` 或单独 `destroy`。

交互：

- 左键在**轨道矩形**内按下 → 开始拖动，立即把值更新到指针位置；
- 点在 knob 上时事件会从 knob 冒泡到 slider，但 slider 仍用轨道矩形做包含
  判断：knob 超出轨道高度的部分（如果 `knob_height > height`）点不到；
- 按住移动 → 持续更新；指针移出轨道也继续跟手，因为派发器的指针捕获把
  `MOUSE_MOVE` 送到按下时的对象（knob），再冒泡到 slider；
- 左键抬起 → 最后更新一次并结束拖动；
- 点击轨道空白处会直接跳到该位置；
- 控件**不发出“值改变”事件**；每帧读 `my_slider_value()` 即可，或者自己
  在监听器里比较前后值。

`knob_width` 应不大于轨道 `width`；否则 `width - knob_width` 为负，滑块会
反向移动。构造函数不做这个校验。

---

## 12. my_font / my_text：屏幕文字

### 12.1 模块关系

```text
TTF 文件 ── my_font（引用计数）
                │ 强引用
                ▼
字符串 ────── my_text（my_game_obj 派生）
                │ 生成白色 RGBA 纹理
                ▼
           my_texture ── my_renderer 当普通四边形绘制
```

文字纹理是**白色**的，颜色用 `my_game_obj_set_color()` 染；透明度用
`my_game_obj_set_alpha()`。改颜色不需要重新渲染文字。

### 12.2 my_font

```c
struct my_font {
    my_object base;
    TTF_Font* ttf;
    int point_size;
    uint32_t magic;
};
```

| 函数 | 返回 | 说明 |
|---|---|---|
| `my_font_load(path, point_size)` | `my_font*` | 加载 TTF/TTC；引用计数 1 |
| `my_font_get(self)` / `my_font_put(self)` | `void` | 引用计数，NULL 安全 |
| `my_font_valid(self)` | `int` | magic 检查 |
| `my_font_point_size(self)` | `int` | 字号（pt） |
| `my_font_height(self)` | `int` | `TTF_FontHeight`，像素 |
| `my_font_ttf(self)` | `TTF_Font*` | 借用句柄；不要 Close |

- 首次 `my_font_load` 会调用 `TTF_Init()`；失败返回 `NULL`，原因在
  `SDL_GetError()`；
- 引擎**不调用 `TTF_Quit()`**。如果业务自己管理 SDL_ttf，必须在所有
  `my_font` 释放之后再 Quit；
- 字体对象用引用计数：`my_text` 持有一份，调用者创建后要 `my_font_put`
  放掉自己的那份。

### 12.3 my_text

```c
struct my_text {
    my_game_obj base;       /* 场景节点 */
    my_font* font;          /* 强引用 */
    char* text;             /* UTF-8，本对象独占 */
    int pixel_width;        /* 渲染后的像素尺寸 */
    int pixel_height;
    double ppm;             /* 像素/米 */
    uint32_t magic;
};
```

| 函数 | 返回 | 说明 |
|---|---|---|
| `my_text_new(font, text)` | `my_text*` | 创建并渲染；失败返回 `NULL` |
| `my_text_valid(self)` | `int` | magic 检查 |
| `my_text_set_text(self, text)` | `int` | 改字符串并重新渲染；失败保留原内容 |
| `my_text_set_font(self, font)` | `int` | 换字体并重新渲染；失败保留原内容 |
| `my_text_set_ppm(self, ppm)` | `void` | 改像素/米，只重算世界尺寸 |
| `my_text_place_screen(self, win, px, py)` | `int` | 按窗口 ppm 放到屏幕像素坐标 |
| `my_text_string(self)` | `const char*` | 借用当前字符串 |
| `my_text_font(self)` | `my_font*` | 借用字体 |
| `my_text_pixel_width/height(self)` | `int` | 渲染后的像素尺寸 |

典型 HUD 用法：

```c
my_font* font = my_font_load("C:/Windows/Fonts/arial.ttf", 16);
my_text* hud = my_text_new(font, "WASD move   R reset   ESC quit");

my_font_put(font);                      /* 文本已持有一份 */
my_game_obj_set_z(&hud->base, 100.0);   /* 画在最上面 */
my_game_obj_add_child((my_game_obj*)win, &hud->base);

/* 每帧或 resize 后调用；内部发现尺寸/坐标没变就不会标脏 */
my_text_place_screen(hud, win, 12.0, 8.0);
```

布局约定：

- `my_text_new` 默认把锚点设为**左上角** `(0, 1)`，所以
  `my_text_place_screen(hud, win, 12, 8)` 让文字左上角落在像素 `(12, 8)`；
- 想居中就先 `my_game_obj_set_anchor(&hud->base, 0.5, 0.5)`，再
  `my_text_place_screen` 到中心像素；
- `my_text_place_screen` 假设文本是**窗口的直接子节点**（HUD 场景）；
  如果父节点有旋转/缩放，位置会被父变换影响；
- 世界文字不用 `place_screen`，用 `my_text_set_ppm()` 决定“多少像素算一米”，
  再正常设置位置；默认 ppm 是 100（`MY_TEXT_DEFAULT_PPM`）；
- 文本对象的 `width/height` 由像素尺寸自动算成米，窗口 resize 后
  `place_screen` 会重算，所以像素字号保持不变。

重建与资源：

- `my_text_new` / `my_text_set_text` / `my_text_set_font` 会走
  `TTF_RenderUTF8_Blended` + `my_texture_from_surface`，**要求当前有 GL
  上下文**；
- 字符串为空时清空纹理并把尺寸置 0，不报错；
- 重新渲染失败时旧字符串/旧纹理保持不变（`set_*` 返回 `MY_EINVAL`）；
- 文本纹理走正常的 `my_texture` 引用计数，文本对象销毁时释放；
- 文本对象是普通 `my_game_obj`，会被拾取命中；HUD 文字如果不想挡鼠标，
  放到不交互的区域，或后续给 `my_game_obj` 加 `pickable` 标志。

字体文件路径由业务决定；Demo 用 `find_font_path()` 在
`C:/Windows/Fonts/` 和常见 POSIX 字体目录里找，找不到就跳过 HUD。

---

## 13. my_ui：像素坐标 UI 套件

前面的 `my_button` / `my_slider` 是**世界坐标**控件（米）。这一节是给 HUD、
菜单、设置面板用的**屏幕坐标**套件：所有控件用像素矩形布局，由 `my_ui`
在每帧换算成米制位置/尺寸，再复用同一套渲染和事件系统。

### 13.1 坐标与布局

```c
struct my_ui_rect {
    double x, y;        /* 相对锚点的像素偏移 */
    double w, h;        /* 像素尺寸 */
    double ax, ay;      /* 0=左/上，0.5=中，1=右/下 */
};
```

布局公式：

```text
left = (window_pixel_w - w) * ax + x
top  = (window_pixel_h - h) * ay + y
```

所以：

| 需求 | 写法 |
|---|---|
| 左上角，距左 12、上 8 | `x=12, y=8, ax=0, ay=0` |
| 右上角，距右 12 | `x=-12, y=8, ax=1, ay=0` |
| 底部居中 | `x=0, y=-12, ax=0.5, ay=1` |
| 屏幕正中 | `x=0, y=0, ax=0.5, ay=0.5` |

- `x/y` 是**像素**，不是米；
- 窗口 resize 时，锚点会自动保持相对位置；
- 文字标签的 `w/h` 可以传 0，改用文字实际像素尺寸。

`my_ui` 是挂在窗口下的零尺寸节点，`z` 默认 1000。控件是它的子节点，
因此会盖在世界对象上面，命中测试也优先命中 UI。

### 13.2 根节点、矩形和公共控件

| 函数 | 返回 | 说明 |
|---|---|---|
| `my_ui_new(window)` | `my_ui*` | 创建 UI 根并挂到窗口 |
| `my_ui_destroy(self)` | `void` | 销毁 UI 及所有控件 |
| `my_ui_valid(self)` | `int` | magic 检查 |
| `my_ui_update(self)` | `void` | 每帧按窗口 ppm 同步所有控件 |
| `my_ui_rect_init(self, x, y, w, h)` | `void` | 初始化像素矩形（锚点 0,0） |
| `my_ui_rect_set_pos(self, x, y)` | `void` | 改偏移 |
| `my_ui_rect_set_size(self, w, h)` | `void` | 改像素尺寸 |
| `my_ui_rect_set_anchor(self, ax, ay)` | `void` | 改锚点 |
| `my_ui_widget_set_rect(self, x, y, w, h)` | `void` | 改控件矩形并立即刷新 |
| `my_ui_widget_set_anchor(self, ax, ay)` | `void` | 改控件锚点并立即刷新 |
| `my_ui_widget_refresh(self)` | `void` | 手动重新布局 |
| `my_ui_widget_gamely(self, pixel_w, pixel_h)` | `int` | 内部：按显式像素尺寸布局 |

所有控件都派生自 `my_ui_widget`，它的第一个成员是 `my_game_obj base`，
所以可以直接使用 `my_game_obj_set_z()` / `my_game_obj_set_pickable()` 等，
但布局请用 `my_ui_widget_set_rect()`，不要直接写 `base.x/width`。

### 13.3 面板、标签、按钮、滑块

#### 面板

```c
my_ui_panel* my_ui_panel_new(my_ui* ui, double x, double y,
                             double w, double h,
                             double r, double g, double b, double a);
void my_ui_panel_set_color(my_ui_panel* self, r, g, b, a);
```

- 纯色矩形，默认 `pickable=0`，不挡下层 UI/世界；
- 适合做背景板、分隔线。

#### 标签

```c
my_ui_label* my_ui_label_new(my_ui* ui, my_font* font,
                             const char* text, double x, double y);
int  my_ui_label_set_text(my_ui_label* self, const char* text);
int  my_ui_label_set_font(my_ui_label* self, my_font* font);
void my_ui_label_set_color(my_ui_label* self, r, g, b, a);
const char* my_ui_label_string(const my_ui_label* self);
```

- 标签是透明容器 + `my_text` 子节点；文字尺寸由字体决定；
- 标签和文字都默认不参与拾取；
- `my_ui_label_new` 要求当前有 GL 上下文（创建文字纹理）。

#### 按钮

```c
my_ui_button* my_ui_button_new(my_ui* ui, double x, double y,
                               double w, double h,
                               my_font* font, const char* label,
                               double r, double g, double b);
void my_ui_button_set_color(my_ui_button* self, r, g, b);
int  my_ui_button_set_text(my_ui_button* self, const char* text);
unsigned int my_ui_button_clicks(const my_ui_button* self);
```

- 行为与 `my_button` 一致：悬停变亮、按下变暗、完整点击置
  `MY_EVF_CLICKED` 并 `clicks++`；
- `font` 为 `NULL` 时创建无文字按钮；
- 文字是按钮的子节点，默认不参与拾取，所以点击标签也会落到按钮上；
- 业务通过实例监听器处理点击：

```c
static int on_reset(my_object* self, my_event* ev, void* userdata)
{
    (void)self;
    if (ev->type == MY_EV_MOUSE_UP && (ev->flags & MY_EVF_CLICKED) != 0) {
        /* 重置逻辑 */
        return MY_EV_CONSUMED;
    }
    return MY_EV_CONTINUE;
}

my_ui_button* reset = my_ui_button_new(ui, -12, 8, 96, 32,
                                       font, "Reset", 0.82, 0.25, 0.25);
my_ui_widget_set_anchor(&reset->base, 1.0, 0.0);   /* 右上角 */
my_object_listen(&reset->base.base.base,
                 MY_EV_MASK(MY_EV_MOUSE_UP), 10, on_reset, NULL);
```

#### 滑块

```c
my_ui_slider* my_ui_slider_new(my_ui* ui, double x, double y,
                               double w, double h,
                               double knob_w, double knob_h);
void my_ui_slider_set_value(my_ui_slider* self, double value);
double my_ui_slider_value(const my_ui_slider* self);
int my_ui_slider_dragging(const my_ui_slider* self);
void my_ui_slider_set_colors(my_ui_slider* self,
                             double track_r, double track_g, double track_b,
                             double knob_r, double knob_g, double knob_b);
```

- 轨道是控件自身，knob 是子节点；拖动使用派发器的指针捕获；
- `w/h`、`knob_w/knob_h` 都是像素；
- 点击轨道/knob 都会开始拖动（knob 不参与拾取，命中落到轨道）；
- 不发出“值改变”事件，每帧读 `my_ui_slider_value()` 即可。

### 13.4 典型 HUD

```c
my_ui* ui = my_ui_new(win);
my_font* font = my_font_load("C:/Windows/Fonts/arial.ttf", 16);

my_ui_panel_new(ui, 12, 8, 420, 64, 0.06, 0.07, 0.10, 0.82);
my_ui_label_new(ui, font, "WASD move   LMB buttons", 20, 14);
my_ui_label_new(ui, font, "R reset   ESC quit", 20, 38);

my_ui_button* reset = my_ui_button_new(ui, -12, 8, 96, 32,
                                       font, "Reset", 0.82, 0.25, 0.25);
my_ui_widget_set_anchor(&reset->base, 1.0, 0.0);

my_ui_slider* speed = my_ui_slider_new(ui, -12, 48, 160, 12, 14, 24);
my_ui_widget_set_anchor(&speed->base, 1.0, 0.0);

my_font_put(font);                  /* 标签/按钮已经各自持有一份 */

while (!my_window_should_close(win)) {
    my_window_pump(win);
    my_ui_update(ui);               /* 必须在绘制前 */
    /* ... draw ... */
}
```

### 13.5 注意

- `my_ui_update()` 每帧调用；resize 后不需要额外处理；
- UI 控件的位置/尺寸是像素，但底层仍是 `my_game_obj`，所以
  `my_game_obj_world_x()` 等返回的是米制值；
- UI 根默认 `z=1000`；单个控件可以用 `my_game_obj_set_z(&widget->base, ...)`
  调整同层顺序；
- 面板、标签、按钮文字、滑块 knob 默认 `pickable=0`；按钮和滑块轨道
  `pickable=1`；
- UI 只做绝对像素布局，没有自动换行、flex/grid、滚动容器；
- 不要手动修改 UI 控件的 `base.x/base.width`；用 `my_ui_widget_set_rect()`；
- UI 控件由 `my_ui` 根管理，不要单独 `my_object_del_child`；销毁请用
  `my_ui_destroy()` 或随窗口一起销毁；
- `my_ui` 的生命周期跟着窗口：窗口销毁会销毁整棵 UI 子树；
- Demo 的菜单/HUD/暂停分别用**独立 `my_ui` 根**，由场景 `enter/leave`
  显示/隐藏；暂停根用全屏 `pickable=1` 背景挡住下层 UI，真正的暂停逻辑由
  `MODAL` 场景负责。可以参考 `test/demo/main.c` 的 `demo_build_ui` /
  `pause_enter`；
- `my_camera_view` 也是 UI 控件（默认 `z=-1000`、`alpha=0`、`pickable=1`）：
  它不画自己，只负责接住指针并把事件转发给 scene。世界对象不在 UI 树里，
  UI 永远画在相机区域之后。

---

## 14. 生命周期与销毁顺序

### 14.1 推荐的关闭顺序

```c
/* 1. 输入映射先摘链 */
if (input_node != NULL) {
    my_input_detach(input_node);
    input_node = NULL;
}
my_input_free(input);

/* 2. 相机/场景：先销毁 camera_view（放掉它强引用的 camera/scene），
 *    再销毁 scene 和 camera。scene 的销毁会递归销毁世界对象。 */
my_camera_clear_follow(cam);
my_camera_view_destroy(view);
my_scene_destroy(world);
my_camera_destroy(cam);

/* 3. 渲染器先于窗口销毁（它持有 window 指针） */
my_renderer_free(renderer);

/* 4. 自己持有的纹理/文本/字体在窗口仍有效时释放
 *    （删除 GL 纹理需要上下文；TTF 字体本身不依赖 GL，但文本会） */
my_texture_put(extra_texture);
my_object_destroy(&extra_text->base.base);
my_font_put(extra_font);

/* 5. 音频：先释放业务持有的音效/音乐，再关闭设备 */
my_sound_put(sound);
my_music_put(music);
my_audio_free(audio);

/* 6. 销毁窗口：递归销毁整棵 UI 场景树，再删 GL 上下文 / SDL 窗口 */
my_window_destroy(window);
```

为什么是这个顺序：

- `my_dispatcher_free` 会释放剩下的通知器节点；如果 `my_input` 还挂着，
  节点被释放后 `input_node` 就悬垂了；
- `my_renderer_free` 会访问 `self->window`，窗口销毁后再 free 是 use-after-free；
- 纹理的 `release` 调 `glDeleteTextures`，必须在 GL 上下文还存在时执行；
- `my_text` 的纹理和 `my_texture` 的释放同理；字体对象（`my_font`）不依赖
  GL，但应在使用它的 `my_text` 之后释放；
- 场景树里的纹理/文本在 `my_window_destroy` 递归销毁子节点时释放，此时
  上下文仍然有效（窗口自身的 GL 资源最后才删），所以不需要手动清场景。
- `my_camera_view` 强引用 camera/scene；先销毁 view 会放掉最后两份引用，
  再销毁 scene/camera 最直观。反过来先 `my_scene_destroy` 也安全（view 的
  引用会让 scene 活到 view 销毁），但世界子对象会被提前清空。
- `my_scene` 内嵌派发器，派发器里存了 `window` 弱指针；scene 应在窗口销毁前
  销毁。若 view 还持有 scene，scene 的最终释放会延后到 view 销毁，而 view 是
  窗口子节点，所以窗口销毁过程中仍然安全；
- `my_music` 必须在 `my_audio_free` 之前释放；音乐设备关闭后解码器可能已经
  卸载，音乐析构会跳过 `Mix_FreeMusic` 以避免崩溃。`my_sound` 的 `Mix_Chunk`
  不依赖解码器，可以在音频关闭后释放。

### 14.2 对象销毁

```c
/* 未挂载的对象：直接销毁 */
my_object_destroy(&obj->base);

/* 已挂载的对象：destroy 会先销毁子树，再 del_child（放掉父节点那份引用） */
my_object_destroy(&child->base);

/* 想保留对象、只从树上摘下：del_child 会把树持有的引用放掉 */
my_object_del_child(&child->base);
/* 如果之后还要用 child，必须自己先 get 一份，否则可能已被释放 */
```

不要在事件回调、`flush` 回调、渲染遍历中销毁正在遍历的对象。派发栈/遍历
栈上还有指向它的指针，销毁后继续访问是未定义行为。需要删除时：

- 在回调里置 `dead` 标志；
- 在 `my_window_pump` 返回后、下一帧更新前统一 `destroy`；
- 或者用 `my_window_request_close` 让主循环退出。

### 14.3 引用计数示例

```c
my_game_obj* obj = my_game_obj_new("obj", 1.0, 1.0);   /* count = 1 */

my_object_get(&obj->base);                             /* count = 2，自己留一份 */
my_game_obj_add_child(parent, obj);                    /* 所有权转移，count 仍是 2 */
/* 父节点持有 1 份，自己持有 1 份 */

my_object_destroy(&obj->base);                         /* 父节点那份被放掉，count = 1 */
/* 对象仍然有效（调用者持有一份引用），可以继续使用；最后： */
my_object_put(&obj->base);                             /* count = 0，释放 */
```

如果未调用 `get` 而直接调用 `add_child`，之后不得再调用 `put`：树已经拥有该对象。

---

## 15. 完整示例

下面是一个可运行的**旧式窗口内场景**示例，仅用于说明底层控件和事件：
WASD/左摇杆移动、按钮改色、滑块缩放、R/Y 重置。它把世界对象直接挂在窗口下，
仍然兼容，但没有相机/多机位，也不使用场景栈。

新项目请先看 [scene.md](scene.md) 和 [camera.md](camera.md)：`test/demo/main.c`
现在使用 `my_scene + my_scene_ops + my_game` 的场景栈结构。

```c
#include "microYoukai.h"

#include <stdio.h>

static int on_button_up(my_object* self, my_event* ev, void* userdata)
{
    my_game_obj* player = (my_game_obj*)userdata;

    (void)self;
    if (ev->type != MY_EV_MOUSE_UP || (ev->flags & MY_EVF_CLICKED) == 0) {
        return MY_EV_CONTINUE;
    }
    my_game_obj_set_color(player, 0.30, 0.75, 0.35, 1.0);
    printf("button clicked -> player is green\n");
    return MY_EV_CONSUMED;
}

int main(int argc, char* argv[])
{
    my_window* win = NULL;
    my_renderer* renderer = NULL;
    my_input* input = NULL;
    my_notifier* input_node = NULL;
    my_game_obj* player = NULL;
    my_button* button = NULL;
    my_slider* slider = NULL;
    Uint32 last;
    int failed = 0;

    (void)argc;
    (void)argv;

    win = my_window_new("microYoukai example", 800, 600);
    if (win == NULL) {
        fprintf(stderr, "window: %s\n", SDL_GetError());
        return 1;
    }
    renderer = my_renderer_new(win);
    if (renderer == NULL) {
        fprintf(stderr, "renderer: %s\n", SDL_GetError());
        my_window_destroy(win);
        return 1;
    }

    input = my_input_new();
    if (input == NULL) {
        failed = 1;
        goto done;
    }
    my_input_bind_key_pair(input, "move_x", SDLK_a, SDLK_d);
    my_input_bind_key_pair(input, "move_y", SDLK_s, SDLK_w);
    my_input_bind_key(input, "reset", SDLK_r);
    my_input_bind_gamepad_axis(input, "move_x", SDL_CONTROLLER_AXIS_LEFTX, 0);
    my_input_bind_gamepad_axis(input, "move_y", SDL_CONTROLLER_AXIS_LEFTY, 1);
    my_input_bind_gamepad_button(input, "reset", SDL_CONTROLLER_BUTTON_Y);
    input_node = my_input_attach(input, my_window_dispatcher(win));

    player = my_game_obj_new("player", 1.2, 1.2);
    if (player == NULL) {
        failed = 1;
        goto done;
    }
    my_game_obj_set_position(player, 10.0, 2.0);
    my_game_obj_set_color(player, 0.90, 0.40, 0.20, 1.0);
    if (my_game_obj_add_child((my_game_obj*)win, player) != MY_OK) {
        my_object_destroy(&player->base);
        player = NULL;
        failed = 1;
        goto done;
    }

    button = my_button_new("button", 2.0, 1.0, 0.85, 0.25, 0.25);
    if (button == NULL) {
        failed = 1;
        goto done;
    }
    my_game_obj_set_position(&button->base, 3.0, 8.0);
    if (my_game_obj_add_child((my_game_obj*)win, &button->base) != MY_OK) {
        my_object_destroy(&button->base.base);
        button = NULL;
        failed = 1;
        goto done;
    }
    (void)my_object_listen(&button->base.base, MY_EV_MASK(MY_EV_MOUSE_UP),
                           10, on_button_up, player);

    slider = my_slider_new("slider", 6.0, 0.6, 0.7, 1.0);
    if (slider == NULL) {
        failed = 1;
        goto done;
    }
    my_game_obj_set_position(&slider->base, 4.5, 1.2);
    if (my_game_obj_add_child((my_game_obj*)win, &slider->base) != MY_OK) {
        my_object_destroy(&slider->base.base);
        slider = NULL;
        failed = 1;
        goto done;
    }
    my_slider_set_value(slider, 0.5);

    last = SDL_GetTicks();
    while (!my_window_should_close(win)) {
        Uint32 now = SDL_GetTicks();
        double dt = (double)(now - last) / 1000.0;
        double ax;
        double ay;
        double scale;
        double px;
        double py;
        double half;

        last = now;
        if (dt > 0.1) {
            dt = 0.1;
        }

        my_input_begin_frame(input);
        my_window_pump(win);

        if (my_input_pressed(input, "reset")) {
            my_game_obj_set_position(player, 10.0, 2.0);
            my_game_obj_set_color(player, 0.90, 0.40, 0.20, 1.0);
            my_slider_set_value(slider, 0.5);
        }

        scale = 0.5 + 1.5 * my_slider_value(slider);
        ax = my_input_axis(input, "move_x");
        ay = my_input_axis(input, "move_y");
        px = my_game_obj_world_x(player) + ax * 4.0 * dt;
        py = my_game_obj_world_y(player) + ay * 4.0 * dt;
        half = 0.6 * scale;

        if (px < half) px = half;
        if (px > win->view_width - half) px = win->view_width - half;
        if (py < half) py = half;
        if (py > my_window_view_height(win) - half) {
            py = my_window_view_height(win) - half;
        }
        my_game_obj_set_position(player, px, py);
        my_game_obj_set_scale(player, scale, scale);

        if (my_renderer_begin(renderer, 1) == MY_OK) {
            my_renderer_draw_children(renderer, (my_game_obj*)win);
            my_renderer_end(renderer);
        }
        my_window_present(win);
        SDL_Delay(16);
    }

done:
    if (input_node != NULL) {
        my_input_detach(input_node);
    }
    my_input_free(input);
    my_renderer_free(renderer);
    my_window_destroy(win);

    return failed ? 1 : 0;
}
```

几个值得注意的点：

- `player`、`button`、`slider` 在 `add_child` 之后是**借用指针**，仍然有效，
  但不能 `put`；
- 失败路径统一走 `done`，窗口销毁会清理已经挂上去的对象；
- 没挂上去的按钮/滑块在失败分支里单独 `destroy`，避免泄漏；
- `goto done` 之前 `renderer`、`win` 一定有效；`my_renderer_free(NULL)` 和
  `my_window_destroy(NULL)` 本身也安全。

---

## 16. 常见问题

### 16.1 窗口一闪而过

- 确认 `DEFAULT_FRAMES`：当前 demo 默认 `0`（一直运行），`--frames N` 才会自动退出；
- 检查是否按到了 `ESC`，或焦点对象消费了 `ESC` 之外的退出事件；
- 程序崩溃也会“闪退”，Debug 版有控制台，先看输出。

### 16.2 `my_renderer_new` 返回 NULL

`SDL_GetError()` 会说明原因：

- `OpenGL 1.4+ is required...`：驱动只有 GL 1.1（常见于 XP 无厂商驱动、
  远程桌面、虚拟机）；
- `cannot make the GL context current`：窗口/上下文创建失败；
- `failed to create the white texture`：驱动无法创建基础纹理；
- `surface is too large for a POT texture`：图片尺寸超出可转换范围。

不是代码问题，先装/更新显卡驱动。引擎不做软件回退；如果 `my_window_new`
报告 `OpenGL 1.4 or newer is required`，需要软件渲染时按 README 的
“软件渲染（由部署者选择）”手动放置 Mesa `opengl32.dll`（Windows）或设置
Mesa 环境变量（类 Unix），再重启程序。

### 16.3 画面什么都没有

按顺序检查：

1. `my_renderer_begin` 是否返回 `MY_OK`，`end` 是否调用；
2. **新结构**：对象是否 `add_child` 到 `my_scene`，是否有 `my_camera_view`
   引用了正确的 camera/scene，是否在 `begin` 之后调用了相机 pass；
3. **旧结构**：对象是否 `add_child` 到窗口；
4. `visible` 是否为 1，`width/height` 是否大于 0，`render.a` 是否大于 0；
5. 相机中心/`view_height` 是否覆盖对象；旧结构看屏幕空间视口；
6. 用的是 `draw_children` 还是 `draw_tree`，UI 是否在相机之后画；
7. 纹理是否加载成功、是否在 GL 上下文有效时创建；
8. z 是否被其他对象盖住（z 小的先画）。

### 16.4 对象加进树后就崩 / 双重释放

最常见的原因是：

```c
my_game_obj_add_child(parent, obj);   /* 所有权已转移 */
my_object_put(&obj->base);            /* 又放一次 -> 双重释放 */
```

或者是：

```c
my_object_destroy(&obj->base);        /* 已经销毁 */
my_object_destroy(&obj->base);        /* 再次销毁 -> 访问已释放内存 */
```

记住：`add_child` 之后只有父节点（或显式 `get` 的那份引用）拥有对象。
销毁后指针立即失效，不要复用。

### 16.5 按钮点了没反应

- 只有鼠标左键（`button == 1`）有效；
- 命中测试是矩形，透明像素也会挡住/被挡住；
- 检查是否有更高 z 的对象盖在按钮上；
- 监听器是否注册在按钮的 `my_object` 上，mask 是否包含 `MY_EV_MOUSE_UP`；
- 是否在按下后移出按钮再松手（这不算点击）；
- 按钮的 `ops->event` 会消费事件，但监听器仍会收到；如果监听器返回
  `CONTINUE`，事件会继续冒泡，可能触发其他逻辑。

### 16.6 键盘没反应

- 键盘事件发给 `focus` 对象；点击一个对象会把它设为焦点；
- 没有焦点时事件直接发给窗口，窗口默认只处理 `ESC`；
- 用 `my_dispatcher_set_focus(dispatcher, obj)` 主动设焦点；
- 输入映射不受焦点影响，但要看 `my_input_begin_frame` 是否在 pump 之前调用；
- 窗口失焦会清空输入状态，重新获得焦点后需要重新按键。

### 16.7 输入“卡住”

- 失焦/鼠标离开窗口时输入层会清空按键，正常不会卡；
- 如果自己维护按键状态，记得处理 `MY_EV_FOCUS_OUT` / `MY_EV_WINDOW_LEAVE`；
- `my_input_pressed/released` 是边沿，必须每帧 `begin_frame`，否则会一直为真。

### 16.8 事件被丢弃

`my_dispatcher_dropped()` 大于 0 说明一次 `pump` 里 SDL 事件超过队列容量 64，
最旧的被丢掉。正常交互很难达到；如果出现，检查是否在单帧里注入了大量
合成事件，或把 `pump` 拆成多次。

### 16.9 纹理是白的 / 方向反了

- 纹理必须在 GL 上下文有效时加载；`my_window_new` 之后、`my_window_destroy` 之前；
- 图片路径相对**当前工作目录**，不是 exe 所在目录；
- UV 的 `v=0` 是图片底部；如果图片上下颠倒，用 `my_game_obj_set_flip(obj, 0, 1)`；
- 无纹理对象默认是白色 1×1 纹理乘颜色，所以“白块”也可能是没设置纹理。

### 16.10 窗口大小变了，对象位置不对

分两种情况：

- **UI**：屏幕空间宽度固定 12.8m，窗口变高/变宽只会改变可见高度和 `ppm`，
  像素布局本身不变；贴边控件用 `ax/ay` 锚点。
- **相机世界**：`my_camera.view_height` 固定，窗口/显示区域变宽时横向看到
  更多世界，物体在屏幕上的位置会变。这是预期行为。需要世界布局跟随
  显示区域时，用 `my_camera_view_visible_rect()` 或相机中心/高度重新布局，
  不要用 `my_window_view_height()` 直接当世界边界。

### 16.11 手柄没反应

- 先用 `my_window_gamepad_count()` / `my_window_gamepad_name()` 确认窗口实际
  打开了几个手柄；Demo 启动日志也会打印 `gamepads: N [slot] name`；
- Windows 构建会关闭 SDL 的 RAWINPUT 手柄驱动。SDL 2.0.22 的 RAWINPUT 在
  Windows XP 上无法枚举设备（SDL issue #6400）；关闭后走 DirectInput/XInput；
- 部分第三方手柄需要 `gamecontrollerdb.txt`。引擎会自动加载当前目录下的
  该文件；也可以在 `my_window_new` 前自行调用
  `SDL_GameControllerAddMappingsFromFile()`；
- 名称含 Xbox/XInput/360 但 SDL 没有映射的设备，引擎会补一个标准
  DirectInput 布局的兜底映射（左摇杆、面键、肩键、D-pad、Start/Back）；
- 窗口创建时自动打开已连接手柄，热插拔由 `MY_EV_GAMEPAD_ADDED/REMOVED` 处理；
- 检查绑定用的是 `SDL_CONTROLLER_BUTTON_*` / `SDL_CONTROLLER_AXIS_*`，
  不是老式 `SDL_Joystick` 的编号；
- 左摇杆 Y 向上是 `-1`，`move_y` 绑定记得 `invert=1`；
- 轴值在死区内会被当成 0（默认 `0.2`）；`my_input_down` 对轴动作也按死区判断；
- `--autotest` 会用合成 `SDL_CONTROLLERAXISMOTION` /
  `SDL_CONTROLLERBUTTONDOWN` 事件验证 SDL → `my_event` → `my_input` 链路。

### 16.12 屏幕文字不显示

- `my_font_load()` 返回 `NULL` 时看 `SDL_GetError()`：路径不存在、不是
  TTF/TTC、字号非法；
- `my_text_new()` / `set_text()` 需要当前 GL 上下文（纹理上传）；
- 文本是否为空、`visible` 是否为 1、`render.a` 是否大于 0；
- HUD 要用 `my_text_place_screen()` 按窗口 ppm 排版；世界文字用
  `my_text_set_ppm()`；
- 文字是普通场景节点，会被 z 更高的对象盖住；HUD 一般设 `z = 100`；
- 裸 `my_text` 默认参与拾取；UI 标签/按钮文字会自动设 `pickable=0`。

### 16.13 UI 控件点不到 / 位置不对

- 确认 `my_ui_update(ui)` 在绘制前调用；控件构造后会先同步一次，
  但窗口 resize 或 `my_ui_widget_set_rect()` 之后需要再更新；
- UI 控件是 `my_game_obj`，命中需要 `pickable != 0`、`visible != 0`、
  `width/height > 0`；
- 面板、标签、按钮文字默认 `pickable=0`，不会挡住按钮/滑块；
- 检查锚点和像素矩形：`x/y` 是相对锚点的偏移，不是绝对坐标；
- UI 根默认 `z=1000`；若为控件设置更高 z，需要确认是否会覆盖其他控件；
- 不要直接写 `widget->base.base.x`，用 `my_ui_widget_set_rect()`；
- 窗口 resize 后要贴边，给控件设 `ax/ay`（例如右上角 `ax=1, ay=0`）。

### 16.14 UI 文字不显示

- `my_ui_label_new()` / `my_ui_button_new()` 传了有效字体吗？字体加载
  失败时按钮会没有文字；
- 创建标签/按钮文字需要当前 GL 上下文；
- 标签颜色是 `my_ui_label_set_color()`，不是容器颜色；
- 文字被面板/按钮覆盖时检查 z；标签默认 `z=2`，面板 `z=0`；
- 文字太长会超出按钮/面板，没有自动裁剪或换行。

### 16.15 世界对象看不见 / 相机点不中

- 世界对象必须挂在 `my_scene` 下，不是 `my_window` 下；
- 必须有 `my_camera_view`，且它引用正确的 camera 和 scene；
- 绘制要 `my_renderer_begin` → `my_camera_view_begin_render` →
  `my_renderer_draw_children(scene)` → `my_camera_view_end_render` →
  `my_renderer_draw_ui`；
- 相机中心/可见高度是否覆盖对象；`view_height` 越小看得越近；
- 点不中时检查 `pickable`、UI 是否盖住、是否用错了坐标（scene 只认世界坐标）；
- 详见 [camera.md](camera.md)。

---

## 17. 内部 API 与当前边界

### 17.1 不属于用户 API 的接口

这些函数在头文件中可见，主要用于引擎内部；除扩展引擎外不应调用：

| 接口 | 说明 |
|---|---|
| `my_dispatcher_init` / `my_dispatcher_free` | `my_window` / `my_scene` 内嵌派发器的初始化/销毁；引擎维护所有活派发器的链表 |
| `my_dispatcher_push` / `my_dispatcher_flush` | 正常由 `my_window_pump` 调用；手动入队属于高级用法 |
| `my_dispatcher_dispatch_now` | 跳过队列立即派发；不要在事件回调里递归使用 |
| `my_event_target_gone` | 对象销毁时由 `my_object_free` 调用，清派发器弱引用 |
| `my_event_pick_invalidate` | 场景/变换变化时让拾取缓存失效；由 setter 和树操作调用 |
| `my_ui_widget_init` / `gamely` / `unlink` | UI 派生控件的挂载、像素布局和链表管理 |
| `my_object_activate` | `add_child` 内部调用；手动调用只影响 `ops->init` 的幂等状态 |
| `my_object_flush` / `my_object_render` | 回调分发辅助；当前渲染器不依赖它们 |
| `my_window_make_current` | 渲染器自动调用；手动切上下文时才需要 |
| `my_renderer_draw_object` | 立即绘制、不排序；特殊用途 |
| `my_list_*` / `my_ref` / `my_object_ops` 字段 | 底层容器与行为表；派生类型需要，业务不需要 |

`my_input_handle_event` 已改为文件内 `static`，不属于公开 API。

### 17.2 当前边界（尚未实现）

- 捕获/目标/冒泡已实现；没有 DOM 的 `stopImmediatePropagation()` 等更细控制，
  返回 `MY_EV_CONSUMED` 就是拦截；
- 命中测试按矩形，不做逐像素 alpha；
- 有 TTF 文本节点和像素 UI，但 UI 只有绝对像素矩形 + 锚点，没有 flex/grid、
  自动换行、滚动容器或焦点导航；
- 没有文本输入控件/IME 编辑器；`MY_EV_TEXT` 已翻译，但要自己
  `SDL_StartTextInput()`；
- 手柄支持按钮/轴/热插拔（最多 4 个），但输入映射把多个手柄合并成一套状态；
  没有震动、触摸板、陀螺仪和自定义映射数据库；
- 音频只支持整段循环，不支持任意循环点、3D 定位、双音乐交叉淡化或设备热插拔；
- 渲染按连续纹理段合批，并在相机 pass 内做包围圆裁剪；多纹理交错时仍会
  拆成多个批次，没有纹理图集、VBO 或实例化；
- 拾取缓存按根子树局部失效，位置/旋转/缩放变化不再触发重建；z、可见性、
  可拾取性和树结构变化仍会重建整棵根子树；
- 没有内置 update/动画循环；`ops->flush` 与 `my_object_flush` 需要自己遍历调用；
- 单窗口、单线程、单音频设备；`my_ref` 非原子；
- 没有资源管理器/热重载；纹理/字体手动加载、手动引用计数；
- 没有场景序列化、动画、物理、粒子等更高层设施。

这些是后续扩展点，不是当前 API 的隐含承诺。对象数量、draw call、拾取缓存
和内存的实测数据见 [performance.md](performance.md)。

---

## 18. my_audio：音频

音频的完整说明、场景用法与格式建议见 [audio.md](audio.md)。本节只列出
API 入口与硬性约束。

### 18.1 生命周期

```c
my_game* game = my_game_new(...);
my_audio* audio = my_game_audio(game);

/* 设备不可用时，audio 仍然有效，但 my_audio_available 返回 0。 */
if (my_audio_available(audio)) {
    my_sound* sound = my_audio_load_sound(audio, "assets/click.wav");
    if (sound != NULL) {
        int channel = my_audio_play(audio, sound, 0, 0.8f);
        (void)channel;
        my_sound_put(sound);
    }
}
```

`my_game_free` 的顺序是：场景栈 -> UI -> 音频 -> camera/input -> renderer ->
window。场景 `leave` 回调可以停止声音；业务持有的 `my_music` 必须在
`my_game_free` 之前释放，`my_sound` 可以在音频关闭后释放。

独立使用时：

```c
my_audio* audio = my_audio_new(NULL);
/* 每帧 */ my_audio_update(audio);
/* 关闭 */ my_audio_free(audio);
```

### 18.2 资源

| 接口 | 说明 |
|---|---|
| `my_audio_load_sound(path)` | 加载音效，返回引用计数 1；失败返回 `NULL` |
| `my_audio_load_sound_rw(src, freesrc)` | 从 `SDL_RWops` 加载音效 |
| `my_audio_load_music(path)` | 加载音乐，返回引用计数 1；失败返回 `NULL` |
| `my_audio_load_music_rw(src, freesrc)` | 从 `SDL_RWops` 加载音乐 |
| `my_sound_get` / `my_sound_put` | 音效引用计数 |
| `my_music_get` / `my_music_put` | 音乐引用计数 |
| `my_sound_duration` | 音效时长，秒 |
| `my_sound_name` / `my_music_name` | 加载名称，借用指针 |

### 18.3 播放与控制

| 接口 | 说明 |
|---|---|
| `my_audio_play` | SFX 总线播放，返回通道下标 |
| `my_audio_play_bus` | 指定总线播放；MASTER 非法 |
| `my_audio_play_fade` | SFX 总线淡入播放 |
| `my_audio_stop` | 停止或淡出通道 |
| `my_audio_pause` / `my_audio_resume` | 暂停/恢复通道 |
| `my_audio_stop_all` / `my_audio_pause_all` / `my_audio_resume_all` | 全体音效通道 |
| `my_audio_channel_playing` / `my_audio_channel_paused` | 通道状态 |
| `my_audio_channel_bus` / `my_audio_channel_volume` / `my_audio_channel_effective_volume` | 通道信息 |
| `my_audio_set_channel_volume` | 修改通道基础音量 |
| `my_audio_playing_channels` | 当前活动通道数 |

### 18.4 音乐

| 接口 | 说明 |
|---|---|
| `my_audio_play_music` | 播放音乐；同一时间只有一条音乐流 |
| `my_audio_stop_music` | 停止或淡出音乐 |
| `my_audio_pause_music` / `my_audio_resume_music` | 暂停/恢复音乐 |
| `my_audio_music_playing` / `my_audio_music_paused` | 音乐状态 |
| `my_audio_set_music_volume` / `my_audio_music_volume` | 音乐基础音量 |
| `my_audio_current_music` | 当前音乐，借用指针 |

### 18.5 音量总线

```c
my_audio_set_master_volume(audio, 0.8f);
my_audio_set_bus_volume(audio, MY_AUDIO_BUS_MUSIC, 0.5f);
my_audio_set_bus_volume(audio, MY_AUDIO_BUS_SFX, 0.9f);
my_audio_set_bus_volume(audio, MY_AUDIO_BUS_UI, 0.7f);
```

最终音量 = 资源/通道音量 × 所属总线音量 × MASTER 音量。`MY_AUDIO_BUS_MASTER`
只能用于音量控制，不能传给 `my_audio_play_bus`。

### 18.6 错误与降级

- 设备不可用：`my_audio_available` 返回 0，播放返回 `MY_ENODEV`；
- 加载失败：返回 `NULL`，原因在 `my_audio_error`；
- 没有空闲通道：`my_audio_play` 返回 `MY_EBUSY`；
- 非法参数或 MASTER 播放总线：`MY_EINVAL`；
- `my_audio_new` 仅在内存不足或已有另一个 `my_audio` 时返回 `NULL`。

### 18.7 当前限制

- 只有一条音乐流，不能双音乐交叉淡化；
- 循环只能循环整段音频，不支持任意采样点循环；
- 不支持 3D 定位、距离衰减、声像或多 listener；
- 不支持设备热插拔；
- 音频对象不随场景树自动销毁，场景需要显式停止/释放自己的资源；
- 所有音频接口只在主线程调用。

---

## 附录：按头文件速查

| 头文件 | 函数 |
|---|---|
| `my_object.h` | `my_object_new` `my_object_init` `my_object_get` `my_object_put` `my_object_destroy` `my_object_free` `my_object_valid` `my_object_add_child` `my_object_del_child` `my_object_activate` `my_object_first_child` `my_object_next_sibling` `my_object_child_count` `my_object_set_name` `my_object_name` `my_object_parent` `my_object_set_private` `my_object_private` `my_object_flush` `my_object_render` |
| `my_game_obj.h` | `my_game_obj_new` `my_game_obj_init` `my_game_obj_valid` `my_game_obj_ops` `my_game_obj_set_position` `my_game_obj_set_z` `my_game_obj_set_rotation` `my_game_obj_set_scale` `my_game_obj_set_size` `my_game_obj_set_anchor` `my_game_obj_set_texture` `my_game_obj_texture` `my_game_obj_set_color` `my_game_obj_set_uv` `my_game_obj_set_flip` `my_game_obj_set_alpha` `my_game_obj_set_visible` `my_game_obj_visible` `my_game_obj_set_pickable` `my_game_obj_pickable` `my_game_obj_mark_dirty` `my_game_obj_world_matrix` `my_game_obj_world_x` `my_game_obj_world_y` `my_game_obj_world_z` `my_game_obj_world_rotation` `my_game_obj_world_scale` `my_game_obj_world_to_local` `my_game_obj_contains` `my_game_obj_parent` `my_game_obj_first_child` `my_game_obj_next_sibling` `my_game_obj_add_child` |
| `my_window.h` | `my_window_new` `my_window_destroy` `my_window_valid` `my_window_pump` `my_window_dispatcher` `my_window_should_close` `my_window_request_close` `my_window_make_current` `my_window_present` `my_window_set_fullscreen` `my_window_msaa_samples` `my_window_vsync` `my_window_gamepad_count` `my_window_gamepad_name` `my_window_set_view_width` `my_window_ppm` `my_window_view_height` `my_window_pixel_to_world` `my_window_world_to_pixel` `my_window_sdl` |
| `my_scene.h` | `my_scene_new` `my_scene_destroy` `my_scene_valid` `my_scene_get` `my_scene_put` `my_scene_dispatcher` `my_scene_dispatch` `my_scene_set_ops` `my_scene_get_ops` `my_scene_userdata` `my_scene_enter` `my_scene_leave` `my_scene_pause` `my_scene_resume` `my_scene_update` `my_scene_entered` `my_scene_paused` `my_scene_active` `my_scene_get_mode` `my_scene_update_count` |
| `my_camera.h` | `my_camera_new` `my_camera_destroy` `my_camera_valid` `my_camera_get` `my_camera_put` `my_camera_set_position` `my_camera_set_rotation` `my_camera_set_view_height` `my_camera_view_height` `my_camera_zoom_by` `my_camera_set_clear_color` `my_camera_view_matrix` `my_camera_world_to_view` `my_camera_view_to_world` `my_camera_world_x` `my_camera_world_y` `my_camera_world_rotation` `my_camera_follow` `my_camera_clear_follow` `my_camera_set_follow_offset` `my_camera_set_deadzone` `my_camera_set_bounds` `my_camera_clear_bounds` `my_camera_update` |
| `my_renderer.h` | `my_renderer_new` `my_renderer_free` `my_renderer_begin` `my_renderer_end` `my_renderer_draw_tree` `my_renderer_draw_children` `my_renderer_draw_object` `my_renderer_draw_lines` `my_renderer_begin_camera` `my_renderer_end_camera` `my_renderer_draw_scene` `my_renderer_draw_camera` `my_renderer_draw_ui` `my_renderer_screenshot` `my_renderer_object_count` `my_renderer_draw_calls` `my_renderer_gl_version` `my_renderer_gl_renderer` |
| `my_texture.h` | `my_texture_load` `my_texture_from_surface` `my_texture_get` `my_texture_put` `my_texture_valid` `my_texture_id` `my_texture_width` `my_texture_height` `my_texture_tex_width` `my_texture_tex_height` |
| `my_sound.h` | `my_sound_get` `my_sound_put` `my_sound_valid` `my_sound_duration` `my_sound_name` |
| `my_music.h` | `my_music_get` `my_music_put` `my_music_valid` `my_music_name` |
| `my_audio.h` | `my_audio_options_default` `my_audio_new` `my_audio_free` `my_audio_valid` `my_audio_available` `my_audio_error` `my_audio_frequency` `my_audio_channels` `my_audio_chunk_size` `my_audio_channel_count` `my_audio_decoder_flags` `my_audio_load_sound` `my_audio_load_sound_rw` `my_audio_load_music` `my_audio_load_music_rw` `my_audio_set_bus_volume` `my_audio_bus_volume` `my_audio_set_master_volume` `my_audio_master_volume` `my_audio_play` `my_audio_play_bus` `my_audio_play_fade` `my_audio_stop` `my_audio_pause` `my_audio_resume` `my_audio_channel_playing` `my_audio_channel_paused` `my_audio_set_channel_volume` `my_audio_channel_volume` `my_audio_channel_effective_volume` `my_audio_channel_bus` `my_audio_playing_channels` `my_audio_stop_all` `my_audio_pause_all` `my_audio_resume_all` `my_audio_play_music` `my_audio_stop_music` `my_audio_pause_music` `my_audio_resume_music` `my_audio_music_playing` `my_audio_music_paused` `my_audio_set_music_volume` `my_audio_music_volume` `my_audio_current_music` `my_audio_update` |
| `my_font.h` | `my_font_load` `my_font_get` `my_font_put` `my_font_valid` `my_font_point_size` `my_font_height` `my_font_ttf` |
| `my_text.h` | `my_text_new` `my_text_valid` `my_text_set_text` `my_text_set_font` `my_text_set_ppm` `my_text_place_screen` `my_text_string` `my_text_font` `my_text_pixel_width` `my_text_pixel_height` |
| `my_ui.h` | `my_ui_new` `my_ui_destroy` `my_ui_valid` `my_ui_update` `my_ui_rect_init` `my_ui_rect_set_pos` `my_ui_rect_set_size` `my_ui_rect_set_anchor` `my_ui_widget_set_rect` `my_ui_widget_set_anchor` `my_ui_widget_refresh` `my_ui_panel_new` `my_ui_panel_valid` `my_ui_panel_set_color` |
| `my_ui_label.h` | `my_ui_label_new` `my_ui_label_valid` `my_ui_label_set_text` `my_ui_label_set_font` `my_ui_label_set_color` `my_ui_label_string` |
| `my_ui_button.h` | `my_ui_button_new` `my_ui_button_valid` `my_ui_button_set_color` `my_ui_button_set_text` `my_ui_button_clicks` `my_ui_button_hovered` `my_ui_button_pressed` |
| `my_ui_slider.h` | `my_ui_slider_new` `my_ui_slider_valid` `my_ui_slider_set_value` `my_ui_slider_value` `my_ui_slider_dragging` `my_ui_slider_set_colors` |
| `my_camera_view.h` | `my_camera_view_new` `my_camera_view_new_fullscreen` `my_camera_view_destroy` `my_camera_view_valid` `my_camera_view_camera` `my_camera_view_scene` `my_camera_view_set_camera` `my_camera_view_set_scene` `my_camera_view_set_event_fn` `my_camera_view_get_event_fn` `my_camera_view_set_rect` `my_camera_view_set_anchor` `my_camera_view_set_fullscreen` `my_camera_view_refresh` `my_camera_view_pixel_rect` `my_camera_view_pixel_to_world` `my_camera_view_world_to_pixel` `my_camera_view_visible_rect` `my_camera_view_draw_grid` `my_camera_view_draw_axes` `my_camera_view_begin_render` `my_camera_view_draw_scene` `my_camera_view_end_render` `my_camera_view_draw` |
| `my_game.h` | `my_game_new` `my_game_free` `my_game_valid` `my_game_window` `my_game_renderer` `my_game_audio` `my_game_scene` `my_game_top_scene` `my_game_scene_count` `my_game_scene_at` `my_game_camera` `my_game_input` `my_game_ui` `my_game_view` `my_game_create_ui` `my_game_push_scene` `my_game_pop_scene` `my_game_replace_scene` `my_game_apply_scene_changes` `my_game_dispatch_event` `my_game_set_update` `my_game_set_world_draw` `my_game_set_before_present` `my_game_mainloop` `my_game_run_frames` `my_game_step` `my_game_draw` `my_game_quit` `my_game_should_close` `my_game_frame_count` `my_game_dt` `my_game_elapsed` `my_game_set_frame_delay` |
| `my_version.h` | `my_version_string` `my_version_number` |
| `my_event.h` | `my_object_listen` `my_object_listen_capture` `my_object_unlisten` `my_dispatcher_notifier_add` `my_dispatcher_notifier_del` `my_dispatcher_init` `my_dispatcher_free` `my_dispatcher_set_root` `my_dispatcher_push` `my_dispatcher_flush` `my_dispatcher_dispatch_now` `my_dispatcher_focus` `my_dispatcher_hover` `my_dispatcher_pressed` `my_dispatcher_set_focus` `my_dispatcher_clear_hover` `my_dispatcher_clear_pointer` `my_dispatcher_pick` `my_dispatcher_pick_rebuilds` `my_dispatcher_dropped` `my_event_target_gone` |
| `my_input.h` | `my_input_new` `my_input_free` `my_input_bind_key` `my_input_bind_key_pair` `my_input_bind_mouse` `my_input_bind_gamepad_button` `my_input_bind_gamepad_axis` `my_input_set_deadzone` `my_input_deadzone` `my_input_attach` `my_input_detach` `my_input_begin_frame` `my_input_down` `my_input_pressed` `my_input_released` `my_input_axis` `my_input_action_count` `my_input_action_name` |
| `my_button.h` | `my_button_new` `my_button_valid` `my_button_set_color` `my_button_clicks` `my_button_hovered` `my_button_pressed` |
| `my_slider.h` | `my_slider_new` `my_slider_valid` `my_slider_set_value` `my_slider_value` `my_slider_dragging` |

---

*本文随 `include/` 下的公开头文件维护。接口有变动时，先改头文件，再同步本文。*
