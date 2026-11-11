# microYoukai

> Version: alpha4.3
> Status: alpha
> Target: Windows XP+ / POSIX

microYoukai 是一个使用 C 编写的 2D 游戏引擎，采用内核风格的对象模型，基于
SDL2 与 OpenGL 1.4+。引擎以显式生命周期、引用计数和表驱动行为为核心，
目标是在保持 C 语言可移植性的同时提供可预测的资源管理。

设计约束：

- 基类使用首成员继承，类型转换使用 `MY_CONTAINER_OF`；
- 对象生命周期由引用计数管理；
- 树结构使用侵入式双向链表；
- 多态使用 `const my_object_ops` 行为表；
- 失败路径统一返回 `MY_OK` 或负 errno；
- 对象、场景、窗口与输入均为单线程模型。

## 特性

- **对象系统**：`my_object` 根对象，magic 校验、引用计数、场景树、每实例监听器；
- **几何节点**：`my_game_obj`，米制坐标、锚点、旋转/缩放、世界矩阵缓存、
  矩形命中测试；
- **窗口**：`my_window`，SDL 窗口 + GL 上下文 + 事件泵 + 屏幕空间坐标换算，
  固定 UI 视口宽度（默认 12.8m）；
- **渲染**：`my_renderer`，OpenGL 1.4 固定管线，按 `world_z` 稳定排序，
  相机包围圆裁剪，按连续纹理段合批绘制；纹理/纯色、UV 子矩形、翻转、
  透明度、调试线段；
- **纹理**：`my_texture`，PNG/JPG 加载、引用计数、自动垂直翻转，
  非 2 次幂图片转换为 POT 内容纹理并保留默认 UV；
- **音频**：`my_audio` + `my_sound` / `my_music`，SDL2_mixer 后端，WAV/OGG/MP3，
  多通道音效、单音乐流、主/音乐/音效/UI 音量总线、暂停/恢复、淡入淡出、
  播放期引用计数与设备不可用时的静音降级；
- **事件**：命中测试 → 捕获 → 目标 → 冒泡，捕获监听器、hover/focus/指针捕获，
  合成 ENTER/LEAVE、FOCUS_IN/OUT，拾取结果按根子树版本缓存；
- **输入映射**：`my_input`，键盘/鼠标/手柄 → 具名动作，轴、边沿、按住状态；
- **屏幕文字**：`my_font` + `my_text`，TTF 渲染、HUD 像素定位、颜色染色；
- **像素 UI**：`my_ui` 像素坐标布局，面板、标签、按钮、滑块，支持锚点、
  resize 自动对齐、非拾取装饰层；
- **手柄**：窗口自动打开最多 4 个 SDL GameController，支持热插拔、按钮、
  摇杆/扳机轴和死区；Windows 上关闭 SDL RAWINPUT 以兼容 XP，未映射的
  Xbox 兼容设备会补标准 DirectInput 兜底映射；
- **世界控件**：`my_button`、`my_slider`（米制，拖动使用指针捕获）；
- **场景与相机**：`my_scene` 独立于窗口的虚拟世界；`my_camera` 正交机位
  （中心/旋转/可见高度、跟随、死区、中心边界）；`my_camera_view` 是像素
  矩形 UI 控件，支持一个世界多机位、分屏/画中画，UI 固定屏幕空间；
- **场景栈**：`my_scene_ops` 生命周期（enter/leave/pause/resume/update），
  根场景替换、`ADDITIVE` 并行层、`MODAL` 暂停/输入屏障、帧尾延迟切换；
- **应用运行时**：`my_game` 自动创建窗口/渲染器/根场景/camera/UI/input/audio，
  管理场景栈，跑主循环（事件、场景 update、dt、相机跟随、音频维护、UI 布局、
  场景栈 pass、UI pass、present），业务只写场景回调和内容；
- **渲染辅助**：`my_renderer_screenshot` 存 PNG；`my_camera_view_draw_grid`
  / `draw_axes` 画米制网格和坐标轴；
- **平滑显示**：窗口优先请求 4x MSAA（失败回退 2x/关闭），启用 vsync 时不再
  叠加固定 sleep，避免 60Hz 被拖到约 30Hz；
- **场景 Demo**：开始菜单、游戏世界、暂停 modal 与 F3 additive 调试层；
  场景 enter/leave 控制各自 UI，共用相机与主显示区域；
- **自动测试**：`--autotest` 覆盖场景生命周期、延迟替换、modal 暂停与输入
  屏障、additive 并行更新、输入派发、UI 按钮、ESC/F3、相机跟随、音频资源/
  通道/音乐、同纹理合批、相机裁剪、拾取缓存与截图；
- **XP 兼容**：PE 子系统 5.01、静态链接 gcc/C++ 运行时、DLL 随构建复制。

## API 分层

| 头文件 | 内容 | 使用场景 |
|---|---|---|
| [`microYoukai.h`](include/microYoukai.h) | `core.h` + `game.h` | 普通游戏/工具，一次引入全部 |
| [`core.h`](include/core.h) | 对象、几何、窗口、渲染、场景/相机、纹理、音频、字体/文字、事件、输入 | 只依赖底层，不引入控件/UI |
| [`game.h`](include/game.h) | `my_button`、`my_slider`、`my_ui`、`my_camera_view`、`my_game` | 玩法/UI 层（会自动带进 core） |

```c
#include "microYoukai.h"   /* 全部 */
/* 或 */
#include "core.h"          /* 只用底层 */
```

`microYoukai.h` 是品牌名，保留 CamelCase；其余类型与函数使用 `my_*`
小写命名。

版本信息：

```c
#include "microYoukai.h"

printf("%s (%#x)\n", my_version_string(), my_version_number());
/* alpha4.3 (0x40300) */
```

## 最小程序

`my_game` 统一创建窗口、渲染器、场景、相机、UI、输入与主循环：

```c
#include "microYoukai.h"

#include <stdio.h>

static void update(my_game* game, double dt, void* userdata)
{
    my_game_obj* player = (my_game_obj*)userdata;
    double x = my_game_obj_world_x(player);
    double y = my_game_obj_world_y(player);

    x += my_input_axis(my_game_input(game), "move_x") * 4.0 * dt;
    y += my_input_axis(my_game_input(game), "move_y") * 4.0 * dt;
    my_game_obj_set_position(player, x, y);
}

int main(int argc, char* argv[])
{
    my_game* game;
    my_game_obj* player;

    (void)argc;
    (void)argv;

    game = my_game_new("hello microYoukai", 800, 600);
    if (game == NULL) {
        fprintf(stderr, "game: %s\n", SDL_GetError());
        return 1;
    }

    player = my_game_obj_new("player", 1.2, 1.2);
    if (player == NULL ||
        my_game_obj_add_child((my_game_obj*)my_game_scene(game), player) != MY_OK) {
        if (player != NULL) {
            my_object_destroy(&player->base);
        }
        my_game_free(game);
        return 1;
    }
    my_game_obj_set_position(player, 6.4, 4.8);
    my_game_obj_set_color(player, 0.90, 0.40, 0.20, 1.0);

    my_input_bind_key_pair(my_game_input(game), "move_x", SDLK_a, SDLK_d);
    my_input_bind_key_pair(my_game_input(game), "move_y", SDLK_s, SDLK_w);

    /* 跟随是相机功能；my_game 每帧在 update 之后自动调用 my_camera_update。 */
    my_camera_follow(my_game_camera(game), player, 6.0);
    my_camera_set_deadzone(my_game_camera(game), 1.5, 1.0);

    my_game_set_update(game, update, player);

    /* mainloop 是 my_game 的方法，不需要全局默认实例。 */
    int rc = my_game_mainloop(game);
    my_game_free(game);
    return rc == MY_OK ? 0 : 1;
}
```

完整的生命周期、回调顺序、额外 UI 和手动步进见
[docs/game.md](docs/game.md)。需要完全控制渲染/多机位时再用下面的底层 API。

## 构建

引擎本身编译成**静态库**：

```text
lib/Debug/libmicroYoukai.a
lib/Release/libmicroYoukai.a
```

可执行 Demo 是独立子项目 `test/demo`，链接上面的库。

Windows（仓库自带 MinGW 和 SDL2，无需配置 PATH）：

```bat
cd microYoukai
REM 只构建静态库
.\win32sdk\MinGW\bin\mingw32-make.exe all
REM 构建 Debug 库 + demo
.\win32sdk\MinGW\bin\mingw32-make.exe demo
test\demo\bin\Debug\microYoukai.exe
```

POSIX：

```sh
./configure
make                 # 只构建静态库
make demo            # 构建库 + Debug demo
./test/demo/bin/Debug/microYoukai
```

其他目标：

| 命令 | 说明 |
|---|---|
| `make` / `make all` | 构建 Debug/Release 静态库 |
| `make debug` | `lib/Debug/libmicroYoukai.a` |
| `make release` | `lib/Release/libmicroYoukai.a` |
| `make demo` | 构建 Debug 静态库 + `test/demo/bin/Debug/microYoukai` |
| `make demo-release` | Release 库 + Release demo |
| `make demo-all` | 两种配置的 demo |
| `make autotest` | 构建 Debug demo 并跑合成事件测试 |
| `make selftest` | 构建 Debug demo 并跑 SDL/GL 冒烟测试 |
| `make clean` | 删除 `obj/`、`lib/`、`test/demo/obj/`、`test/demo/bin/` |
| `make rebuild` | clean + 静态库 |
| `make help` | 列出目标 |

`build.bat` / `build.sh` 不带参数时构建静态库 + 两种配置的 demo。
Windows 上 demo 构建后会将运行期 DLL 复制到 `test/demo/bin/Debug` /
`test/demo/bin/Release`，可直接运行。

构建输出就是普通的一个 exe 和运行期 DLL，没有额外的软件渲染目录：

```text
test/demo/bin/Debug/
├── microYoukai.exe
├── SDL2.dll
├── SDL2_image.dll
├── SDL2_ttf.dll
├── SDL2_mixer.dll
└── ...
```

引擎只创建系统 OpenGL 上下文，不使用探针进程、不切换 GL 库，也不内置 Mesa
路径。需要软件渲染时，由部署者按后文的方法提供 DLL 或设置 Mesa 环境变量。

### 质量门禁

alpha4.3 的提交前检查：

```bat
win32sdk\MinGW\bin\mingw32-make.exe clean
win32sdk\MinGW\bin\mingw32-make.exe demo-all -j4
win32sdk\MinGW\bin\mingw32-make.exe autotest
win32sdk\MinGW\bin\mingw32-make.exe selftest
```

要求：

- Debug 与 Release 均无编译警告；
- `autotest` 返回 0，且输出 `PASS (0 failures)`；
- `selftest` 返回 0，且输出 `PASS (0 fail, 0 warn)`；
- 运行期不出现 `[my_object]` 生命周期告警。

测试分层与截图约定见 [docs/testing.md](docs/testing.md)。

### 作为静态库使用

公开头文件在 `include/`，库在 `lib/<cfg>/`：

```c
#include "microYoukai.h"
```

链接时需将本库置于 SDL 库之前，静态库的未解析符号由后续 SDL 库提供：

```text
-Iinclude -Llib/Debug -lmicroYoukai -lSDL2 -lSDL2_image -lSDL2_ttf \
-lSDL2_mixer -lopengl32 ...
```

POSIX 上把 `-lopengl32` 换成 `-lGL`。`test/demo/Makefile` 是完整示例，包含
MinGW/SDL2 路径和 XP 子系统设置。

Windows 的导入表按名字查找 `opengl32.dll`，应用程序目录优先于系统目录，因此
把 Mesa 的 `opengl32.dll` 放到 exe 旁边即可覆盖系统实现；不需要改链接参数或
增加引擎开关。详见“软件渲染（由部署者选择）”。

## 运行

```bat
test\demo\bin\Debug\microYoukai.exe                  :: 一直运行；开始菜单 ESC 退出
test\demo\bin\Debug\microYoukai.exe --frames 300     :: 跑 300 帧后退出
test\demo\bin\Debug\microYoukai.exe --shot out.png   :: 第二帧存 PNG
test\demo\bin\Debug\microYoukai.exe --autotest       :: 场景栈 + 合成事件 + 音频测试
test\demo\bin\Debug\microYoukai.exe --selftest       :: SDL/GL/图片/字体/音频加载自检
```

Demo 操作：

| 输入 | 行为 |
|---|---|
| `Enter` / `Start Game` | 用游戏世界替换开始菜单根场景 |
| `W A S D` / 方向键 / 左摇杆 | 移动玩家、收集金币 |
| `ESC` / 手柄 `Start` | 打开暂停 modal；再按一次恢复 |
| `F3` | 开关 additive 调试层（并行更新/渲染） |
| `R` / 手柄 `Y` | 重置玩家、金币、分数和相机 |
| `C` | 开关相机跟随玩家 |
| `Z` | 相机回到世界中心、1x、0° |
| `+` / `-` 或鼠标滚轮 | 相机拉近/拉远（改变可见高度） |
| `Q` / `E` | 相机滚转 |
| 暂停菜单 | Resume / Main Menu / Quit |

**硬件路径要求 OpenGL 1.4+**。只有 1.1（Windows 自带的 GDI Generic）时，
`my_window_new` 创建上下文后会检查 `GL_VERSION` 并返回 `NULL`，不会自动回退。
Windows XP 仍建议安装显卡厂商的 XP 驱动以走硬件路径。所有纹理必须是 2 的幂；
`my_texture` 会把非 2 次幂图片放进透明的 POT 画布，默认 UV 只覆盖内容区域。

### 软件渲染（由部署者选择）

引擎代码不包含软件渲染分支，也不规定 DLL 位置。需要时用操作系统的动态库
加载机制替换 OpenGL 实现：

**Windows**：把 Mesa 的 `opengl32.dll` 和它的依赖 `dxtn.dll` 放到
`microYoukai.exe` 同一目录。Windows 加载器优先使用应用程序目录，因此 exe
原本的 `opengl32.dll` 导入会解析到 Mesa，不需要环境变量或命令行参数。删除
这两个 DLL 就恢复系统显卡驱动。注意 32 位程序必须使用 32 位 Mesa；仓库不再
附带 Mesa，可使用发行包或自行编译的版本。

```text
test/demo/bin/Debug/
├── microYoukai.exe
├── opengl32.dll     Mesa llvmpipe（手动放入）
└── dxtn.dll         Mesa 依赖（手动放入）
```

**Linux / 其他 Mesa 平台**：程序正常链接 `libGL`，运行时让 Mesa 选择软件
驱动即可：

```sh
LIBGL_ALWAYS_SOFTWARE=1 ./microYoukai
# 或
MESA_LOADER_DRIVER_OVERRIDE=llvmpipe ./microYoukai
```

也可以把自编译的 Mesa 放进 `LD_LIBRARY_PATH`。这些都由用户或打包者控制，
引擎不读取任何相关环境变量。软件路径只保证可运行，llvmpipe 的帧率会明显
低于显卡驱动，不要用它做性能基准。

Windows 上引擎关闭了 SDL 2.0.22 默认启用的 RAWINPUT 手柄驱动（该驱动在
Windows XP 上无法枚举设备），改用 DirectInput/XInput。Demo 启动日志会打印
`gamepads: N [slot] name`；第三方手柄仍无反应时，可把
`gamecontrollerdb.txt` 放在当前工作目录（通常是 exe 所在目录），引擎会自动加载。

## 目录

```text
microYoukai/
├── include/
│   ├── microYoukai.h 统一入口（品牌名，CamelCase）
│   ├── core.h        底层 API 入口
│   ├── game.h        玩法层 API 入口
│   ├── core/         my_object / 窗口 / 渲染 / 场景 / 相机 / 音频 / 事件 / 输入 ...
│   └── game/         世界控件 / 像素 UI / my_camera_view / my_game
├── src/              引擎实现（编译进静态库，不含 main）
├── test/demo/        独立 demo 子项目：入口 / 场景 / 自动测试 / 自检
│   └── bin/          demo 可执行文件与运行期 DLL
├── docs/             README / game / scene / api / audio / camera / object / events / style / testing / versioning
├── CHANGELOG.md      版本变更记录
├── win32sdk/         内置 MinGW 与 SDL2/SDL2_image/ttf/mixer/gettext
├── obj/              引擎中间文件（按 Debug/Release 分目录）
├── lib/              静态库 libmicroYoukai.a（按 Debug/Release 分目录）
├── Makefile          跨平台静态库/demo 构建
├── configure         POSIX 构建配置
└── build.bat/.sh     进入目录并调用 make 的包装脚本
```

## 文档

文档索引与编写规范见 [docs/README.md](docs/README.md) 和
[docs/style.md](docs/style.md)。

| 文档 | 内容 |
|---|---|
| [docs/README.md](docs/README.md) | 文档索引、阅读路径与维护规则 |
| [docs/style.md](docs/style.md) | 代码注释、API 命名、Markdown 文档规范 |
| [docs/game.md](docs/game.md) | 高层运行时：`my_game` 默认对象、场景栈、主循环、回调、相机跟随、额外 UI、手动步进 |
| [docs/scene.md](docs/scene.md) | 场景栈：生命周期、根替换、modal/additive、输入屏障、延迟切换、demo 结构 |
| [docs/api.md](docs/api.md) | 用户 API 手册：公开函数、所有权、事件、输入、UI、完整示例、FAQ |
| [docs/camera.md](docs/camera.md) | 场景与相机：`my_scene`、`my_camera`、`my_camera_view`、多机位、分屏与坐标换算 |
| [docs/audio.md](docs/audio.md) | 音频：设备、`my_sound` / `my_music`、音量总线、淡入淡出、资源生命周期、静音降级 |
| [docs/performance.md](docs/performance.md) | 性能评估：对象数量、draw call、拾取缓存、内存、60 FPS 预算与优化优先级 |
| [docs/my_object.md](docs/my_object.md) | `my_object` 的设计约束、生命周期状态机与内核对照 |
| [docs/events.md](docs/events.md) | 事件与输入的分层、派发规则、通知链与测试覆盖 |
| [docs/testing.md](docs/testing.md) | 构建矩阵、测试分层、质量门禁与截图约定 |
| [docs/versioning.md](docs/versioning.md) | 版本号、兼容性策略与 alpha4.3 状态 |
| [CHANGELOG.md](CHANGELOG.md) | 版本变更记录 |
| [test/demo/README.md](test/demo/README.md) | demo 子项目的构建、链接方式与操作说明 |

## 底层写法（不用 my_game 时）

> 仅示意，省略了部分错误处理；完整可构建版在
> [`test/demo/main.c`](test/demo/main.c)，它链接静态库而不是重复编译引擎。
> 想少写样板代码时优先看 [docs/game.md](docs/game.md) 的 `my_game` 写法。

```c
#include "microYoukai.h"

int main(int argc, char* argv[])
{
    my_window* win;
    my_renderer* r;
    my_scene* world;
    my_camera* cam;
    my_ui* ui;
    my_camera_view* view;
    my_game_obj* box;

    (void)argc;
    (void)argv;

    win = my_window_new("hello", 800, 600);
    r = my_renderer_new(win);

    /* 世界：不挂在窗口下 */
    world = my_scene_new(win, "world");
    box = my_game_obj_new("box", 2.0, 2.0);
    my_game_obj_set_position(box, 6.4, 4.8);
    my_game_obj_set_color(box, 0.9, 0.4, 0.2, 1.0);
    my_game_obj_add_child((my_game_obj*)world, box);

    /* 机位 + 屏幕显示区域（UI 控件） */
    cam = my_camera_new("main");
    my_camera_set_position(cam, 6.4, 4.8);
    my_camera_set_view_height(cam, 9.6);

    ui = my_ui_new(win);
    view = my_camera_view_new_fullscreen(ui, cam, world);

    while (!my_window_should_close(win)) {
        my_window_pump(win);
        my_camera_update(cam, 1.0 / 60.0);
        my_ui_update(ui);

        if (my_renderer_begin(r, 1) == MY_OK) {
            my_camera_view_draw(view, r);
            my_renderer_draw_ui(r, (my_game_obj*)ui);
            my_renderer_end(r);
        }
        my_window_present(win);
        SDL_Delay(16);
    }

    my_camera_view_destroy(view);
    my_scene_destroy(world);
    my_camera_destroy(cam);
    my_renderer_free(r);
    my_window_destroy(win);
    return 0;
}
```

完整版（含错误处理、输入映射、按钮和滑块）见
[docs/api.md 第 15 节](docs/api.md#15-完整示例)。

## 状态与边界

alpha4.3 覆盖可运行的 2D 游戏闭环：窗口、渲染、场景栈与正交相机、纹理、
音频、事件捕获/目标/冒泡、键盘/鼠标/手柄输入、拾取缓存、TTF 屏幕文字、
像素 UI 以及世界空间控件。

当前限制：

- 单窗口、单线程、单音频设备；
- 渲染器使用 OpenGL 1.4 固定管线，没有自定义着色器、VBO/VAO 或可替换管线；
  所有纹理必须是 POT，非 2 次幂图片在加载时转换；
- 引擎不内置软件渲染回退；系统只有 OpenGL 1.1 时 `my_window_new` 返回
  `NULL`，需要软件渲染的用户自行把 Mesa `opengl32.dll` 放到 exe 旁；
- 每个对象先变换到世界空间，再按连续纹理段合批；多纹理交错时仍会拆成多个
  批次，没有纹理图集和实例化；
- 相机 pass 会按包围圆裁剪屏幕外对象；没有空间分区或层级裁剪；
- 拾取缓存按根子树版本局部失效，位置变化不触发重建；z、可见性和树结构变化
  仍会触发整棵根子树重建；
- 音频只支持整段循环，不支持任意循环点、3D 定位或双音乐交叉淡化；
- 无逐像素命中、文本输入/IME、震动/触摸板、统一资源管理；
- 无场景序列化、动画系统、物理系统；
- 无离屏 FBO、场景纹理合成或可替换渲染管线。

详细边界见 [docs/api.md 第 17 节](docs/api.md#17-内部-api-与当前边界)，
性能数据与优化优先级见 [docs/performance.md](docs/performance.md)。

## 许可

仓库当前未附带 `LICENSE` 文件。
