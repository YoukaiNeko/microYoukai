# microYoukai

> Version: alpha5.0
> Status: alpha
> Target: Windows XP+ / POSIX

microYoukai 是一个使用 C 编写的 2D 游戏引擎，采用内核风格的对象模型，基于
SDL2 与 OpenGL 1.4+。alpha5.0 的核心变化是把**交互/UI 系统**与**2D 世界**从
运行时中彻底拆开。

## 设计约束

- 基类使用首成员继承，类型转换使用 `MY_CONTAINER_OF`；
- `my_object` 只负责类型系统、引用计数和对象图，不携带玩法回调；
- 世界对象继承 `my_game_obj`，UI 节点继承 `my_ui_node`；
- 生命周期由引用计数管理；
- 多态使用 `const my_game_obj_ops` / `const my_ui_node_ops` 行为表；
- 失败路径统一返回 `MY_OK` 或负 errno；
- 对象、场景、窗口与输入均为单线程模型。

## 目标结构

```text
my_object                      纯类型系统 + 对象图
├── my_game_obj                2D 世界对象（米制）
│   └── my_world               世界根
│       ├── my_camera
│       └── player / world objects
│
├── my_ui_node                 像素 UI 节点
│   ├── my_ui                  UI 根 / 场景层
│   ├── my_ui_widget           panel / label / button / slider
│   └── my_camera_view         相机显示区域（UI 桥）
│
├── my_window                  窗口 + GL + 像素 UI 输入泵 + 私有 ui_root
├── my_scene                   场景上下文
└── my_stage                   场景栈管理器
```

运行时关系：

```text
my_stage
└── my_scene (my_object)
    ├── my_world*              世界根（my_game_obj）
    ├── my_ui*                 场景 UI 层
    ├── my_camera*             场景相机
    ├── my_camera_view*        UI 显示区域
    └── my_dispatcher          世界事件派发器
```

- `my_scene` 不继承 `my_game_obj`，也不把 world/UI 作为自己的对象子节点；
- 场景进入时把 UI 层 attach 到 `window->ui_root`，离开时 detach；
- 每个 world 场景拥有自己的 camera 与 camera_view；
- modal 场景允许 `world == NULL`，只提供 UI 层；
- 下层场景在 modal 下继续渲染，但暂停 update 并阻断输入；
- additive 场景拥有自己的 world/camera/view，绘制时 `clear = 0` 叠加。

## 核心模块

- **对象系统**：`my_object`，magic 校验、引用计数、对象图、实例监听器；
- **世界对象**：`my_game_obj`，米制坐标、锚点、旋转/缩放、世界矩阵缓存、
  矩形命中测试；
- **像素 UI**：`my_ui_node`，绝对像素矩形、像素 z、纹理/颜色/UV；
- **窗口**：`my_window` 继承 `my_object`，拥有 SDL 窗口、GL 上下文、像素输入泵
  和私有 `my_ui* ui_root`；
- **事件**：世界派发器与 UI 派发器分离；`my_camera_view` 负责把 UI 像素事件
  换算成世界事件并交给场景栈；
- **渲染**：`my_renderer` 的 world pass 绘制 `my_game_obj`，UI pass 绘制
  `my_ui_node`；
- **场景**：`my_scene` 生命周期；`my_stage` 负责 push/pop/replace、modal/additive
  和延迟切换；
- **文本**：`my_text` 是像素 UI 节点，尺寸直接使用 TTF 像素尺寸；
- **音频**：`my_audio` + `my_sound` / `my_music`；
- **输入**：`my_input` 把键鼠/手柄映射为具名动作，挂在窗口 UI 派发器通知链上。

## API 分层

| 头文件 | 内容 | 使用场景 |
|---|---|---|
| [`microYoukai.h`](include/microYoukai.h) | `core.h` + `game.h` | 一次引入全部 |
| [`core.h`](include/core.h) | 对象、世界、UI 节点、窗口、场景/舞台、渲染、音频、文字、事件、输入 | 只依赖底层 |
| [`game.h`](include/game.h) | 像素 UI 控件、相机显示区域 | 玩法/UI 层 |

```c
#include "microYoukai.h"   /* 全部 */
/* 或 */
#include "core.h"          /* 只用底层 */
```

版本信息：

```c
printf("%s (%#x)\n", my_version_string(), my_version_number());
/* alpha5.0 (0x50000) */
```

## 最小手动运行时

alpha5.0 不再提供 `my_game`。应用自己组装 window、renderer、stage、scene 与
主循环：

```c
#include "microYoukai.h"

int main(int argc, char* argv[])
{
    my_window* window;
    my_renderer* renderer;
    my_stage* stage;
    my_scene* scene;
    my_world* world;
    my_ui* ui;
    my_game_obj* player;

    (void)argc;
    (void)argv;

    window = my_window_new("hello microYoukai", 800, 600);
    if (window == NULL) {
        return 1;
    }
    renderer = my_renderer_new(window);
    stage = my_stage_new(window);
    scene = my_scene_new(window, "main");
    if (renderer == NULL || stage == NULL || scene == NULL) {
        my_scene_destroy(scene);
        my_stage_free(stage);
        my_renderer_free(renderer);
        my_window_destroy(window);
        return 1;
    }

    world = my_scene_world(scene);
    ui = my_scene_ui(scene);
    player = my_game_obj_new("player", 1.2, 1.2);
    my_game_obj_set_position(player, 6.4, 4.8);
    my_game_obj_set_color(player, 0.90, 0.40, 0.20, 1.0);
    my_game_obj_add_child(&world->base, player);

    my_stage_replace(stage, scene);   /* 接管 scene 引用 */
    my_stage_apply(stage);

    while (!my_window_should_close(window)) {
        my_window_pump(window);
        /* 应用遍历 stage：my_scene_update + my_camera_update */
        my_ui_update(my_window_ui_root(window));

        my_renderer_begin(renderer, 1);
        if (my_camera_view_begin_render(my_scene_view(my_stage_top(stage)),
                                        renderer, 1) == MY_OK) {
            my_renderer_draw_world(renderer, &my_scene_world(
                my_stage_top(stage))->base);
            my_camera_view_end_render(my_scene_view(my_stage_top(stage)),
                                      renderer);
        }
        my_renderer_draw_ui(renderer,
                            &my_window_ui_root(window)->base);
        my_renderer_end(renderer);
        my_window_present(window);

        my_stage_apply(stage);
    }

    my_stage_free(stage);        /* 先销毁场景，UI 层会 detach */
    my_renderer_free(renderer);
    my_window_destroy(window);
    return 0;
}
```

`ui` 可用来创建像素控件：

```c
my_ui_button* start = my_ui_button_new(ui, 0.0, 40.0, 220.0, 44.0,
                                       font, "Start", 0.24, 0.56, 0.82);
my_ui_widget_set_anchor(&start->base, 0.5, 0.5);
my_object_listen(&start->base.base.base, MY_EV_MASK(MY_EV_MOUSE_UP), 10,
                 on_start, app);
```

## 场景栈与 UI 层

```c
my_stage_replace(stage, menu_scene);   /* NORMAL 根场景 */
my_stage_push(stage, pause_scene, MY_SCENE_MODE_MODAL);
my_stage_push(stage, debug_scene, MY_SCENE_MODE_ADDITIVE);
my_stage_pop(stage);
my_stage_apply(stage);                 /* 帧末统一应用 */
```

- `push` / `replace` 成功即接管调用者持有的 scene 引用；
- 根场景不能 `pop`，返回 `MY_EBUSY`；
- modal 下方的场景保持 entered，但进入 paused；
- modal 场景可以 `world == NULL`；
- additive 场景不暂停下层，事件从栈顶向下派发。

## 构建

Windows（仓库自带 MinGW 与 SDL2）：

```bat
cd microYoukai
.\win32sdk\MinGW\bin\mingw32-make.exe demo
test\demo\bin\Debug\microYoukai.exe
```

POSIX：

```sh
cd microYoukai
./configure
make demo
./test/demo/bin/Debug/microYoukai
```

常用目标：

```text
make debug / release       静态库
make demo / demo-release   可执行 demo
make autotest              自动测试
make selftest              SDL/GL/字体/音频自检
make clean
```

## 本次 alpha5.0 验证

- 干净构建：无 warning / error；
- `--autotest`：95 checks，0 failures；
- `--selftest`：PASS，0 fail / 0 warn；
- Release `--autotest`：95 checks，0 failures；
- 26 个公共头文件独立编译通过；
- demo 菜单、世界 HUD、modal 暂停层截图检查通过。

## 文档

| 文件 | 内容 |
|---|---|
| [docs/game.md](docs/game.md) | 应用运行时：window/renderer/stage/scene/UI 主循环 |
| [docs/scene.md](docs/scene.md) | 场景上下文、场景栈、modal/additive、UI 层 |
| [docs/api.md](docs/api.md) | alpha5.0 公共 API 速查 |
| [docs/my_object.md](docs/my_object.md) | 对象系统与类型系统 |
| [docs/events.md](docs/events.md) | 世界/UI 事件派发 |
| [docs/camera.md](docs/camera.md) | 相机与相机显示区域 |
| [docs/testing.md](docs/testing.md) | 构建矩阵与质量门禁 |
| [docs/versioning.md](docs/versioning.md) | 版本规则与 alpha5.0 状态 |
| [docs/performance.md](docs/performance.md) | 性能与内存 |
| [test/demo/README.md](test/demo/README.md) | demo 结构与操作 |

## 许可

见仓库根目录的许可文件。
