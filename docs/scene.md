# 场景与场景栈

> Version: alpha5.0
> Status: alpha

alpha5.0 把“场景”定义为**游戏状态上下文**，而不是世界根：

```text
my_scene (my_object)
├── my_world*        世界根（my_game_obj）
├── my_ui*           场景 UI 层
├── my_camera*       场景相机
├── my_camera_view*  场景显示区域（UI 节点）
└── my_dispatcher    世界事件派发器
```

对应头文件：

- [`include/core/my_scene.h`](../include/core/my_scene.h)
- [`include/core/my_stage.h`](../include/core/my_stage.h)

---

## 1. 为什么 scene 不再是 world 根

旧设计中 `my_scene` 同时是世界树根和生命周期对象，导致：

- 世界对象的父链被迫接受一个非 `my_game_obj` 的根；
- UI 控件也被迫挂在世界树上，需要像素/米换算；
- 相机显示区域、场景栈和世界根耦合在一起。

alpha5.0 的规则：

- `my_world` 是独立的 `my_game_obj` 根；
- `my_scene` 只是上下文，强引用 world/ui/camera；
- world/ui/camera 不是 scene 的 `my_object` 子节点；
- scene 销毁时显式释放它们。

因此 `my_object_child_count(&scene->base) == 0` 是正常状态。

## 2. 创建

```c
my_scene* scene = my_scene_new(window, "level");
```

自动创建：

| 对象 | 默认 |
|---|---|
| `my_world` | 0 尺寸、不绘制自身、不参与拾取 |
| `my_ui` | z=1000，未 attach |
| `my_camera` | 视口中心，可见高度=窗口高度 |
| `my_camera_view` | 全屏，属于场景 UI 层 |

纯 UI modal：

```c
my_scene* pause = my_scene_new_ui(window, "pause");
/* world == NULL, camera == NULL, view == NULL */
```

## 3. 生命周期

`my_scene_ops`：

```c
struct my_scene_ops {
    void (*enter)(my_scene* self);
    void (*leave)(my_scene* self);
    void (*pause)(my_scene* self);
    void (*resume)(my_scene* self);
    void (*update)(my_scene* self, double dt);
};
```

规则：

- enter/leave 在进入/离开栈时各一次；
- modal 覆盖时下层 scene 进入 pause，恢复时 resume；
- update 只在 `entered && !paused` 时调用；
- enter 时 UI 层 attach 到 `window->ui_root`；
- leave 时 UI 层 detach；
- pause 不 detach UI：modal 下方的 UI 仍要渲染。

## 4. 场景栈

`my_stage` 是轻量栈管理器：

```c
my_stage* stage = my_stage_new(window);
my_stage_replace(stage, menu);    /* NORMAL 根 */
my_stage_push(stage, pause, MY_SCENE_MODE_MODAL);
my_stage_push(stage, debug, MY_SCENE_MODE_ADDITIVE);
my_stage_pop(stage);
my_stage_apply(stage);            /* 帧末统一应用 */
```

| 模式 | 下层 update | 下层渲染 | 下层输入 |
|---|---|---|---|
| NORMAL | - | - | - |
| ADDITIVE | 继续 | 继续 | 继续（未被消费时） |
| MODAL | 暂停 | 继续 | 阻断 |

- `push` 只接受 ADDITIVE / MODAL；
- 根场景用 `replace` 创建/替换；
- 根场景不能 `pop`（`MY_EBUSY`）；
- `push/replace` 成功即接管调用者持有的 scene 引用；
- 切换在 `my_stage_apply()` 时生效，避免回调中销毁正在使用的场景。

## 5. modal 与 world == NULL

modal 场景可以只有 UI：

```c
my_scene* pause = my_scene_new_ui(window, "pause");
my_ui* ui = my_scene_ui(pause);
my_ui_panel* backdrop = my_ui_panel_new(ui, 0, 0, w, h, 0, 0, 0, 0.6);
my_ui_node_set_pickable(&backdrop->base.base, 1);
my_stage_push(stage, pause, MY_SCENE_MODE_MODAL);
```

运行时：

- 下层 play scene 保持 entered；
- play 被 pause，update 跳过；
- play 的 world 继续绘制；
- play 的 UI 层保持 attached；
- 应用层输入路由从栈顶向下，遇到 modal 停止；
- pause 场景销毁时只 detach 自己的 UI 层。

## 6. additive 与多相机

每个拥有 world 的 scene 自己持有 camera/view：

```text
play scene    world + camera + fullscreen view   (clear=1)
debug scene   world + camera + fullscreen view   (clear=0)
```

绘制循环：

```c
int first = 1;
for (i = 0; i < my_stage_scene_count(stage); i++) {
    my_scene* s = my_stage_scene_at(stage, i);
    if (my_scene_world(s) == NULL || my_scene_view(s) == NULL) {
        continue;
    }
    my_camera_view_begin_render(my_scene_view(s), renderer, first ? 1 : 0);
    my_renderer_draw_world(renderer, &my_scene_world(s)->base);
    my_camera_view_end_render(my_scene_view(s), renderer);
    first = 0;
}
```

- additive 场景的 view 与下层重叠，但 `clear=0`，因此只叠加自己的世界；
- 应用层按 z 序命中栈顶 view；事件从栈顶向下派发；
- additive 场景可以用自己的 camera 跟随同一玩家，保证世界对齐。

## 7. UI 层 z

`my_stage` 在栈变化时设置：

```text
scene[0].ui.z = 1000
scene[1].ui.z = 1100
scene[2].ui.z = 1200
```

`my_camera_view` 在层内 z=-1000，普通控件 z>=0，因此：

- 世界显示区域在层底部；
- HUD/按钮在 world 上方；
- 更高层的 UI 在低层 UI 上方；
- modal backdrop 可以覆盖下层 HUD。

## 8. 释放顺序

```c
my_stage_free(stage);      /* 销毁所有 scene；scene leave 时 detach UI */
my_window_destroy(window); /* 销毁私有 UI 根 */
```

必须先销毁 stage，再销毁 window。反过来会让已 attach 的 scene UI 层悬垂。
