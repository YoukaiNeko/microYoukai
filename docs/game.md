# 应用运行时：window + renderer + stage + scene

> Version: alpha5.0

alpha5.0 移除了 `my_game`。运行时由应用显式组装：

```text
my_window        SDL 窗口、GL 上下文、像素 UI 输入泵
my_renderer      OpenGL 1.4 固定管线
my_stage         场景栈
my_scene         场景上下文（world + UI 层 + camera + view）
my_input         键鼠/手柄 -> 具名动作
my_audio         音频设备与混音器
```

这样做的好处是所有权清晰：库不再隐藏全局运行时，也不再规定唯一的 update/draw
顺序。demo 的 `test/demo/demo_app.c` 就是一个完整的手动运行时示例。

## 1. 创建顺序

```c
my_window* window = my_window_new("game", 800, 600);
my_renderer* renderer = my_renderer_new(window);
my_stage* stage = my_stage_new(window);
my_input* input = my_input_new();
my_notifier* input_node =
    my_input_attach(input, my_window_ui_dispatcher(window));
my_audio* audio = my_audio_new(NULL);

my_scene* scene = my_scene_new(window, "main");
my_scene_set_ops(scene, &scene_ops, app);
my_stage_replace(stage, scene);   /* 成功即接管 scene 引用 */
my_stage_apply(stage);
```

注意：

- `my_window` 私有持有 `ui_root`，场景 UI 层 enter 时 attach、leave 时 detach；
- `my_stage_replace/push` 成功时接管调用者持有的 scene 引用；失败时调用者仍需
  `my_scene_destroy()`；
- `my_stage_apply()` 之前不会修改栈，因此 UI/输入/渲染看到的仍是旧场景。

## 2. 场景内容

`my_scene_new()` 自动创建：

| 对象 | 访问器 | 说明 |
|---|---|---|
| `my_world` | `my_scene_world` | 世界根；挂 player/coin 等 |
| `my_ui` | `my_scene_ui` | 场景 UI 层 |
| `my_camera` | `my_scene_camera` | 场景相机 |
| `my_camera_view` | `my_scene_view` | 全屏显示区域，属于 UI 层 |
| `my_dispatcher` | `my_scene_dispatcher` | 世界事件派发器 |

```c
my_world* world = my_scene_world(scene);
my_game_obj* player = my_game_obj_new("player", 1.2, 1.2);
my_game_obj_add_child(&world->base, player);

my_ui* ui = my_scene_ui(scene);
my_ui_label* label = my_ui_label_new(ui, font, "HUD", 12.0, 10.0);
```

scene 不把 world/UI 作为 `my_object` 子节点：world 是 `my_game_obj`，它的父链只能
是 `my_game_obj`；UI 是 `my_ui_node` 树。scene 通过强引用拥有它们，销毁时按
UI -> world -> camera 的顺序释放。

## 3. 每帧顺序

推荐顺序：

```text
my_input_begin_frame
my_window_pump
demo_update(dt)              // 应用遍历 active scene：scene update + camera update
my_audio_update
my_ui_update(window->ui_root)
for each active scene (bottom -> top):
    if scene->world && scene->view:
        my_camera_view_begin_render(clear = first)
        draw grid (optional)
        my_renderer_draw_world(scene->world)
        my_camera_view_end_render
my_renderer_draw_ui(window->ui_root)
my_window_present
my_stage_apply               // 帧末应用切换
```

应用遍历 stage，对 active scene 调用 `my_scene_update()`，随后调用各自
`my_camera_update()`；暂停场景跳过。

## 4. 绘制世界与 UI

```c
my_renderer_begin(renderer, 1);

int first = 1;
for (int i = 0; i < my_stage_scene_count(stage); i++) {
    my_scene* s = my_stage_scene_at(stage, i);
    my_camera_view* view = my_scene_view(s);
    my_world* world = my_scene_world(s);

    if (view == NULL || world == NULL) {
        continue;
    }
    my_camera_view_begin_render(view, renderer, first ? 1 : 0);
    my_renderer_draw_world(renderer, &world->base);
    my_camera_view_end_render(view, renderer);
    first = 0;
}

my_renderer_draw_ui(renderer, &my_window_ui_root(window)->base);
my_renderer_end(renderer);
my_window_present(window);
```

- 第一个 world pass `clear = 1`；additive 层 `clear = 0`；
- UI pass 在所有 world pass 之后；
- UI 节点按 `world_z` 排序，`my_camera_view` 默认 z=-1000，普通控件 z>=0；
- 相机 pass 使用显示区域的像素矩形，世界投影按米计算。

## 5. 输入

`my_input` 挂在窗口 UI 派发器通知链上，在 UI/场景派发之前更新动作：

```c
my_input_bind_key_pair(input, "move_x", SDLK_a, SDLK_d);
my_input_bind_key_pair(input, "move_y", SDLK_s, SDLK_w);
my_input_bind_key(input, "pause", SDLK_ESCAPE);
```

每个场景相机显示区域把 UI 指针事件换算成世界坐标，再交给 `my_stage`：

- UI 命中优先（菜单/HUD/按钮）；
- 命中 `my_camera_view` 时，view 调用应用层事件路由；
- stage 从栈顶向下派发，遇到 modal 停止；
- additive 下层可以继续接收未被消费的事件；
- 键盘事件由 UI 焦点（通常是栈顶 view）转发到 stage。

## 6. UI 层

每个场景拥有自己的 `my_ui` 层：

```c
my_ui* ui = my_scene_ui(scene);
my_ui_panel* panel = my_ui_panel_new(ui, 0, 0, 800, 600, 0.05, 0.06, 0.08, 0.9);
my_ui_button* button = my_ui_button_new(ui, 0, 0, 220, 44, font, "Start",
                                        0.24, 0.56, 0.82);
my_ui_widget_set_anchor(&button->base, 0.5, 0.5);
```

- 场景 enter 时 UI 层 attach 到 `window->ui_root`；
- leave 时 detach，图层本身仍由 scene 持有；
- modal 场景可以只有 UI 层，`world == NULL`；
- 下层 UI 在 modal 下保持 attached，继续渲染；
- 输入到 modal 层停止，不会穿透到下层。

## 7. 相机

每个 world 场景有自己的 camera：

```c
my_camera* camera = my_scene_camera(scene);
my_camera_set_position(camera, 6.4, 4.8);
my_camera_set_view_height(camera, my_window_view_height(window));
my_camera_follow(camera, player, 6.0);
my_camera_set_deadzone(camera, 1.5, 1.0);
```

应用在 scene update 之后调用 `my_camera_update()`，因此跟随目标在 update 中
移动后，相机会在同一帧跟上。

## 8. 退出与释放

```c
my_stage_free(stage);        // 销毁场景，detach UI 层
my_input_detach(input_node); // 在窗口派发器销毁前摘链
my_input_free(input);
my_audio_free(audio);
my_renderer_free(renderer);
my_window_destroy(window);   // 最后销毁窗口与私有 UI 根
```

顺序不能反：`window` 销毁会销毁私有 UI 根，场景若仍 attach 会留下悬垂指针。
