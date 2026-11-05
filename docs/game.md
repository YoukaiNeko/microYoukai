# my_game：高层应用运行时

`my_game` 把每个游戏都会重复写的样板代码收进库：

- 创建窗口、OpenGL 渲染器、`my_scene`、`my_camera`、默认 UI 和全屏相机显示区域；
- 创建并挂好 `my_input`；
- 跑主循环：事件泵、输入边沿、dt、相机跟随、UI 布局、相机/UI 绘制、present、帧率限制；
- 按正确顺序销毁所有对象。

业务代码只需要：往 scene 挂对象、绑定输入、写一个 update 回调。

对应头文件：[`include/game/my_game.h`](../include/game/my_game.h)。

---

## 1. 最小可运行程序

```c
#include "microYoukai.h"

#include <stdio.h>

typedef struct game_state {
    my_game_obj* player;
} game_state;

static void update(my_game* game, double dt, void* userdata)
{
    game_state* g = (game_state*)userdata;
    my_input* in = my_game_input(game);
    double ax = my_input_axis(in, "move_x");
    double ay = my_input_axis(in, "move_y");
    double x = my_game_obj_world_x(g->player);
    double y = my_game_obj_world_y(g->player);

    x += ax * 4.0 * dt;
    y += ay * 4.0 * dt;
    my_game_obj_set_position(g->player, x, y);
}

int main(int argc, char* argv[])
{
    my_game* game;
    my_scene* scene;
    game_state g = { 0 };

    (void)argc;
    (void)argv;

    game = my_game_new("hello microYoukai", 800, 600);
    if (game == NULL) {
        fprintf(stderr, "game: %s\n", SDL_GetError());
        return 1;
    }

    scene = my_game_scene(game);
    g.player = my_game_obj_new("player", 1.2, 1.2);
    if (g.player == NULL ||
        my_game_obj_add_child((my_game_obj*)scene, g.player) != MY_OK) {
        if (g.player != NULL) {
            my_object_destroy(&g.player->base);
        }
        my_game_free(game);
        return 1;
    }
    my_game_obj_set_position(g.player, 6.4, 4.8);
    my_game_obj_set_color(g.player, 0.90, 0.40, 0.20, 1.0);

    my_input_bind_key_pair(my_game_input(game), "move_x", SDLK_a, SDLK_d);
    my_input_bind_key_pair(my_game_input(game), "move_y", SDLK_s, SDLK_w);

    /* 跟随是库功能：game 每帧在 update 之后自动调用 my_camera_update。 */
    my_camera_follow(my_game_camera(game), g.player, 6.0);
    my_camera_set_deadzone(my_game_camera(game), 1.5, 1.0);

    my_game_set_update(game, update, &g);
    if (my_game_mainloop(game) != MY_OK) {
        fprintf(stderr, "run: %s\n", SDL_GetError());
        my_game_free(game);
        return 1;
    }

    my_game_free(game);   /* 窗口、scene、player、UI 全部一起释放 */
    return 0;
}
```

对比底层的 `my_window + my_renderer + my_scene + my_camera + my_camera_view +
my_input + while (...) { ... }`，业务侧不再接触主循环、viewport、相机更新顺序
和销毁顺序。

---

## 2. 默认对象

`my_game_new(title, pixel_width, pixel_height)` 创建：

| 对象 | 访问函数 | 说明 |
|---|---|---|
| `my_window` | `my_game_window` | 像素窗口 + GL 上下文 |
| `my_renderer` | `my_game_renderer` | OpenGL 2.0 / GLSL 1.10 |
| `my_scene` | `my_game_scene` | 虚拟世界根，世界对象挂这里 |
| `my_camera` | `my_game_camera` | 正交相机；初始中心是默认视口中心，可见高度=窗口高度 |
| `my_input` | `my_game_input` | 已挂到窗口事件链，直接 bind 即可 |
| `my_ui` | `my_game_ui` | 主像素 UI 根节点，默认 `z=1000` |
| `my_camera_view` | `my_game_view` | 全屏相机显示区域，属于主 UI |

默认世界坐标原点在窗口左下角：800×600 对应 12.8×9.6m，相机中心
`(6.4, 4.8)`。需要别的取景时直接设置 `my_game_camera(game)`。

窗口是单例，所以一个进程只能有一个 `my_game`。需要完全自定义这些对象时，
继续用底层 API（见 [api.md](api.md)）即可。

窗口创建会自动尝试 4x / 2x MSAA；vsync 成功时 `my_game` 的默认帧间隔是 0，
而不是再叠加 16ms sleep。`my_window_msaa_samples()` / `my_window_vsync()` 可查。

---

## 3. 主循环顺序

`my_game_step()` 一帧的顺序：

```text
my_input_begin_frame
my_window_pump           事件翻译 + UI/scene 派发
计算 dt（上限 0.1s）
update 回调              业务移动、状态、输入读取
my_camera_update         跟随、平滑、死区、边界
UI 布局                  my_ui_update
renderer_begin           清屏 + GL 状态
  camera pass            默认 camera_view + scene
  world_draw 回调        画网格等背景（在 scene 对象之前）
  UI pass                my_game 拥有的所有 UI 根节点
renderer_end
before_present 回调      截图等（此时后缓冲仍然有效）
present
frame_count++
帧率限制                 my_game_set_frame_delay，有 vsync 时为 0，否则 16ms
```

关键点：

- **update 在相机更新之前**，所以玩家移动后相机才跟，避免一帧延迟；
- `my_camera_update` 是自动的，不需要在业务 update 里再调；
- `my_game_draw()` 只做 UI 布局 + 渲染，不泵事件、不更新、不 present；
- `my_game_run_frames(game, n)` 跑 n 帧；`n <= 0` 表示一直运行；
- `my_game_mainloop(game)` 等价于 `my_game_run_frames(game, 0)`；
- `my_game_quit(game)` 请求关闭；`my_game_should_close(game)` 可查询。

`my_game_step()` / `my_game_draw()` 返回 `MY_OK` 或负 errno。

---

## 4. 回调

```c
typedef void (*my_game_update_fn)(my_game* game, double dt, void* userdata);
typedef void (*my_game_draw_fn)(my_game* game, my_renderer* renderer,
                               void* userdata);

void my_game_set_update(my_game*, my_game_update_fn, void* userdata);
void my_game_set_world_draw(my_game*, my_game_draw_fn, void* userdata);
void my_game_set_before_present(my_game*, my_game_draw_fn, void* userdata);
```

### update

每帧在事件泵之后调用。读 `my_game_input(game)`、改对象、做游戏逻辑。

### world_draw

在相机 pass 内、scene 对象之前调用。此时 viewport、投影、view 矩阵都已经
是当前相机的，适合画背景网格、坐标轴、地面：

```c
static void draw_world(my_game* game, my_renderer* renderer, void* userdata)
{
    my_camera_view* view = my_game_view(game);

    (void)userdata;
    my_camera_view_draw_grid(view, renderer, 1.0, 0.18, 0.20, 0.24, 1.0);
    my_camera_view_draw_axes(view, renderer);
}
```

### before_present

渲染结束、交换缓冲之前调用。适合截图：

```c
static void before_present(my_game* game, my_renderer* renderer, void* userdata)
{
    if (my_game_frame_count(game) == 1) {   /* 第二帧 */
        (void)my_renderer_screenshot(renderer, (const char*)userdata);
    }
}
```

`my_game_draw()` 不调用这个回调，因为它不负责 present。

---

## 5. 相机跟随

跟随本身是 `my_camera` 的功能，`my_game` 负责每帧调用 `my_camera_update`：

```c
my_camera* cam = my_game_camera(game);

my_camera_follow(cam, player, 6.0);       /* 6.0 = 平滑速度，0 = 立刻吸附 */
my_camera_set_follow_offset(cam, 0.0, 1.0);
my_camera_set_deadzone(cam, 2.0, 1.5);    /* 中心死区，单位米 */
my_camera_set_bounds(cam, 0.0, 0.0, 12.8, 9.6); /* 相机中心边界 */
```

- 目标是强引用：相机活着时目标不会被释放；
- `my_camera_clear_follow(cam)` 停止跟随；
- 边界限制的是**相机中心**，不是可见矩形，和 view 的宽高比无关；
- 多个 view 可以共享同一台相机；
- 需要手动控制相机时，直接 `my_camera_set_position` / `zoom_by` /
  `set_rotation`，下一帧仍会自动做跟随/边界。

---

## 6. 额外 UI（设置菜单等）

`my_game_ui(game)` 是主 UI。需要第二个 UI 根节点时：

```c
my_ui* settings = my_game_create_ui(game);
my_game_obj_set_z(&settings->base, 2000.0);
my_game_obj_set_visible(&settings->base, 0);
```

`my_game_create_ui` 创建的 UI **归 my_game 所有**：

- 自动每帧 `my_ui_update`；
- 自动在相机 pass 之后绘制；
- 按创建顺序绘制，后创建的在上层；
- 不要自己 `my_ui_destroy`，`my_game_free` 会统一释放。

设置菜单里的控件照常用 `my_ui_panel_new` / `my_ui_label_new` /
`my_ui_button_new` / `my_ui_slider_new` 创建。

---

## 7. 手动步进与测试

自动测试或工具需要精确控制每一帧时：

```c
my_game_set_frame_delay(game, 0);   /* 不要在测试里 sleep */

while (!my_game_should_close(game)) {
    /* 先注入合成事件，再让 game 跑完整一帧 */
    my_game_step(game);
}
```

只渲染、不推进时间：

```c
my_game_draw(game);
my_renderer_screenshot(my_game_renderer(game), "obj/frame.png");
```

demo 的 `--autotest` 就是这样：用 `SDL_PushEvent` 注入事件，记录状态，再偶尔
调用 `my_game_draw` 存图；正常运行时则完全交给 `my_game_run_frames`。

---

## 8. 与底层 API 的边界

`my_game` 是**便利层**，不是唯一入口。以下情况继续用底层：

- 需要多个窗口（引擎当前只支持一个）；
- 需要自定义 pass 顺序、多个相机 view 同屏、分屏/画中画；
- 需要自己的固定时间步/网络同步/离屏 FBO；
- 需要替换默认 scene/camera/UI 的创建方式。

`my_game` 只自动绘制默认 `my_game_view`。额外创建的 `my_camera_view` 仍然可以
接收输入（它本身是 UI 控件），但不会自动做相机 pass；多机位请在
`my_game_set_world_draw` 之外使用 `my_renderer_begin_camera` /
`my_camera_view_draw`，或直接参考 [camera.md](camera.md) 的底层循环。

---

## 9. 生命周期

```c
my_game* game = my_game_new(...);   /* 引用计数 1 的默认对象全部归 my_game */
/* ... 使用 ... */
my_game_free(game);                /* 逆序释放：UI -> camera -> scene ->
                                    input -> renderer -> window */
```

不要在 `my_game_free` 之前单独销毁 `my_game_scene` / `my_game_camera` /
`my_game_ui` / `my_game_view` / `my_game_renderer` / `my_game_window`。如果确实要
提前移除某个对象，请改为使用底层 API 自己管理生命周期。

`my_game_free(NULL)` 安全。构造失败时 `my_game_new` 返回 `NULL`，原因在
`SDL_GetError()`。

---

## 10. `my_game_mainloop(game)`：主循环是 game 的方法

主循环不再是无参全局函数，也不需要“默认实例”：

```c
int my_game_mainloop(my_game* game);
```

它接收 `my_game*`，一直运行到窗口关闭或 `my_game_quit()`，返回 `MY_OK`
或负 errno。这样生命周期和普通方法一致，不依赖隐藏的全局状态。

```c
int main(int argc, char* argv[])
{
    my_game* game = my_game_new("my game", 800, 600);

    (void)argc;
    (void)argv;
    if (game == NULL) {
        return 1;
    }

    /* 搭建 scene、绑定输入、设置相机 ... */
    my_game_set_update(game, update, NULL);

    if (my_game_mainloop(game) != MY_OK) {
        my_game_free(game);
        return 1;
    }

    my_game_free(game);
    return 0;
}
```

对应关系：

| 你的伪代码 | 实际 API |
|---|---|
| 创建窗口 | `my_game_new()` 创建窗口、渲染器和默认对象 |
| 创建默认根场景（自动设置相机等） | `my_game_scene(game)` + `my_game_camera(game)` |
| 搭建根场景，写游戏逻辑 | 往 scene 挂对象、`my_game_set_update()` |
| 自定义相机等 | `my_game_camera(game)` / `my_game_input(game)` / `my_game_ui(game)` |
| `main_loop()` | `my_game_mainloop(game)` |
| `return retcode` | 检查 `my_game_mainloop(game) == MY_OK` 后返回 |

需要跑固定帧数或手动步进时：

```c
my_game_run_frames(game, 300);  /* 300 帧 */
my_game_step(game);             /* 单帧 */
my_game_draw(game);             /* 只渲染，不泵事件/不 present */
```

`my_game_mainloop` 只运行，不释放 `my_game`；释放仍然显式调用
`my_game_free(game)`，避免主循环替用户释放造成双重释放。
