# my_game：高层应用运行时

> Version: alpha4.1
> Status: alpha

`my_game` 统一管理以下运行时职责：

- 创建窗口、OpenGL 渲染器、根 `my_scene`、`my_camera`、默认 UI、全屏
  相机显示区域与音频子系统；
- 创建并挂接 `my_input`；
- 维护场景栈：根场景替换、additive/modal 叠加、暂停/恢复与延迟切换；
- 执行主循环：事件泵、场景 update、dt、相机跟随、UI 布局、场景栈与 UI
  绘制、present、帧率限制；
- 按确定顺序销毁全部对象。

业务代码负责创建场景、设置 `my_scene_ops`、绑定输入并实现场景 update。
场景切换在帧尾统一应用，事件或 update 回调中不会销毁正在使用的场景。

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
| `my_scene` | `my_game_scene` | 栈底根场景；`my_game_top_scene` 是栈顶 |
| `my_camera` | `my_game_camera` | 正交相机；初始中心是默认视口中心，可见高度=窗口高度 |
| `my_input` | `my_game_input` | 已挂接到窗口事件链，可直接绑定动作 |
| `my_ui` | `my_game_ui` | 主像素 UI 根节点，默认 `z=1000` |
| `my_camera_view` | `my_game_view` | 全屏相机显示区域，属于主 UI |
| `my_audio` | `my_game_audio` | 音频设备与混音器；设备失败时静音降级 |

默认世界坐标原点在窗口左下角：800×600 对应 12.8×9.6m，相机中心
`(6.4, 4.8)`。需要其他取景时，设置 `my_game_camera(game)`。

根场景创建时尚未 `enter`，第一次 `my_game_step()` / `my_game_draw()` 之前会
自动 enter。这样业务可以在 `my_game_new` 之后给默认根场景设置
`my_scene_ops`，不会错过 `enter` 回调。

窗口与音频设备都是单例，所以一个进程只能有一个 `my_game`。需要完全自定义
这些对象时，继续用底层 API（见 [api.md](api.md)）即可。

窗口创建会自动尝试 4x / 2x MSAA；vsync 成功时 `my_game` 的默认帧间隔是 0，
而不是再叠加 16ms sleep。`my_window_msaa_samples()` / `my_window_vsync()` 可查。

---

## 3. 主循环顺序

`my_game_step()` 一帧的顺序：

```text
my_input_begin_frame
my_window_pump           事件翻译 + UI/scene 派发
计算 dt（上限 0.1s）
全局 update 回调         可选；业务全局状态
场景栈 update            底 -> 顶；被 modal 暂停的场景跳过
my_audio_update          回收结束的音效/音乐，推进淡入
my_camera_update         跟随、平滑、死区、边界
UI 布局                  my_ui_update
renderer_begin           清屏 + GL 状态
  camera pass            camera_view
  world_draw 回调        画网格等背景（在场景对象之前）
  场景栈                  底 -> 顶；modal 下层仍然渲染
  UI pass                my_game 拥有的所有 UI 根节点
renderer_end
before_present 回调      截图等（此时后缓冲仍然有效）
present
frame_count++
应用场景切换              push/pop/replace 在这里生效
帧率限制                 my_game_set_frame_delay，有 vsync 时为 0，否则 16ms
```

关键点：

- **场景 update 在相机更新之前**，所以玩家移动后相机才跟，避免一帧延迟；
- 场景 update 从栈底到栈顶；遇到 modal 时，它下面的场景暂停（不 update、
  不收输入），但仍然渲染；
- 输入从栈顶向下派发，遇到 modal 层停止；additive 层可以消费事件后再传给
  下层；
- `my_camera_update` 是自动的，不需要在业务 update 里再调；
- 场景切换在帧尾应用，回调里不会销毁当前场景；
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

## 4.5 场景栈：菜单、世界、暂停、叠加层

场景自己的生命周期回调放在 `my_scene_ops`，和 `my_object_ops` 分开：

```c
typedef struct my_scene_ops {
    void (*enter)(my_scene* self);
    void (*leave)(my_scene* self);
    void (*pause)(my_scene* self);
    void (*resume)(my_scene* self);
    void (*update)(my_scene* self, double dt);
} my_scene_ops;
```

设置：

```c
static const my_scene_ops world_ops = {
    world_enter, world_leave, world_pause, world_resume, world_update
};

my_scene* world = my_scene_new(my_game_window(game), "world");
my_scene_set_ops(world, &world_ops, state);
```

切换：

```c
/* 开始菜单是默认根场景，用游戏世界替换它 */
my_game_replace_scene(game, world);     /* 成功即接管 world 的引用 */

/* 暂停菜单：MODAL */
my_scene* pause = my_scene_new(my_game_window(game), "pause");
my_scene_set_ops(pause, &pause_ops, state);
my_game_push_scene(game, pause, MY_SCENE_MODE_MODAL);

/* 调试 HUD / 小地图：ADDITIVE */
my_game_push_scene(game, debug_layer, MY_SCENE_MODE_ADDITIVE);

/* 恢复 */
my_game_pop_scene(game);
```

规则：

| 模式 | 下层 update | 下层 render | 下层输入 |
|---|---|---|---|
| `ADDITIVE` | 是 | 是 | 是（本层不消费时继续向下） |
| `MODAL` | 否（pause） | 是 | 否（本层构成输入屏障） |
| `NORMAL` | 根场景专用 | 是 | 是 |

- 最上面的 modal 及其上方场景是活动区；它下面的所有场景都 `pause`；
- 多个 modal 叠加时，低层 modal 也会被更高 modal 暂停；
- `enter/leave/pause/resume` 幂等；`update` 只对 `entered && !paused` 调用；
- `my_game_push_scene` / `my_game_pop_scene` / `my_game_replace_scene` 只排队，
  在 `my_game_step` 帧尾统一生效；
- push/replace 成功时，场景栈接管引用；失败时调用者仍然拥有该引用；
- `my_game_pop_scene` 不能弹出根场景（返回 `MY_EBUSY`）；
- `my_game_scene_count` / `my_game_scene_at` 查询已经生效的栈，不包含排队项；
- 测试/工具可以调用 `my_game_apply_scene_changes` 立即应用排队项。

场景 UI 仍然是屏幕空间：常用做法是 `my_game_create_ui` 为菜单/HUD/暂停各建
一个根，在场景 `enter/leave` 里显示/隐藏。`my_game` 每帧更新并绘制所有 UI
根；后创建的在上层。demo 的 `test/demo/main.c` 是完整例子。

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

- 目标是强引用：相机存在期间，目标不会被释放；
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
- 自动在场景栈之后绘制；
- 按创建顺序绘制，后创建的在上层；
- 不得由调用者执行 `my_ui_destroy`；`my_game_free` 会统一释放。

菜单/HUD/暂停界面通常各建一个 UI 根，用场景的 `enter/leave` 显示或隐藏：

```c
static void pause_enter(my_scene* self)
{
    state* s = (state*)my_scene_userdata(self);
    my_game_obj_set_visible(&s->pause_ui->base, 1);
}
```

设置菜单里的控件照常用 `my_ui_panel_new` / `my_ui_label_new` /
`my_ui_button_new` / `my_ui_slider_new` 创建。

---

## 7. 手动步进与测试

自动测试或工具需要精确控制每一帧时：

```c
my_game_set_frame_delay(game, 0);   /* 测试中禁止 sleep */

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

demo 的 `--autotest` 使用 `SDL_PushEvent` 注入事件并记录状态，必要时调用
`my_game_draw` 保存截图；正常运行路径由 `my_game_run_frames` 处理。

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
my_game_free(game);                /* 场景栈 leave/销毁 -> UI（view 放掉
                                    camera/scene）-> audio -> camera/input ->
                                    renderer -> window */
```

- 根场景和所有 overlay 场景由场景栈持有；pop/replace 时栈会 `leave` 并从
  栈顶向下销毁整棵世界树；
- 场景与 UI 销毁后音频仍然有效，因此 `leave` 回调可以停止声音或播放 UI
  提示音；音频最后关闭设备；
- 音频资源（`my_sound` / `my_music`）必须在 `my_game_free` 之前由业务释放；
- 不得在 `my_game_free` 之前单独销毁 `my_game_scene`、栈内场景、
  `my_game_camera`、`my_game_ui`、`my_game_view`、`my_game_audio`、
  `my_game_renderer` 或 `my_game_window`；
- 如需提前移除场景，应使用 `my_game_pop_scene` / `my_game_replace_scene`；
  不得对仍在栈中的场景调用 `my_scene_destroy`；
- `my_game_free(NULL)` 安全。构造失败时 `my_game_new` 返回 `NULL`，原因在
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

| 调用方伪代码 | 实际 API |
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
