# 事件与输入

> Version: alpha5.0
> Status: alpha

alpha5.0 把事件派发拆成两套：

```text
窗口泵（my_window_pump）
  └── my_ui_dispatcher      像素 UI 树（my_ui_node）
        ├── HUD / 菜单 / 按钮 / 滑块
        └── my_camera_view   （像素 -> 世界坐标）
              └── my_stage   （栈顶 -> 栈底，modal 停止）
                    └── my_dispatcher  世界树（my_game_obj）
```

对应模块：

- [`include/core/my_event.h`](../include/core/my_event.h)
- [`src/my_event.c`](../src/my_event.c)
- [`src/my_ui_event.c`](../src/my_ui_event.c)
- [`include/core/my_input.h`](../include/core/my_input.h)

---

## 1. `my_event`

```c
struct my_event {
    int type;
    unsigned int flags;
    int phase;
    double px, py;      /* 像素坐标，左上原点 */
    double wx, wy;      /* 世界坐标，米，左下原点 */
    my_object* target;
    /* key/button/gamepad/text ... */
};
```

- UI 派发器只读 `px/py`；
- 世界派发器只读 `wx/wy`；
- `my_camera_view` 负责把 `px/py` 换成 `wx/wy`。

## 2. 监听器

```c
my_listener* my_object_listen(my_object* self, unsigned int mask,
                              int priority,
                              int (*call)(my_object*, my_event*, void*),
                              void* userdata);
my_listener* my_object_listen_capture(...);
void my_object_unlisten(my_listener* listener);
```

- 优先级从大到小调用；
- 返回 `MY_EV_CONSUMED` 停止冒泡；
- 对象销毁时由 `my_event_object_cleanup()` 释放；
- 捕获监听器只在捕获阶段和目标阶段调用。

## 3. UI 派发器

```c
void my_ui_dispatcher_init(my_ui_dispatcher*, my_window*);
void my_ui_dispatcher_set_root(my_ui_dispatcher*, my_ui_node*);
int  my_ui_dispatcher_dispatch_now(my_ui_dispatcher*, my_event*);
```

流程：

1. 通知链（`my_input` 在此更新动作）；
2. 窗口捕获监听器；
3. 像素命中测试（`world_z` 最高且包含 `px/py`）；
4. 捕获 -> 目标 -> 冒泡（到 window UI root）；
5. 窗口普通监听器（ESC、关闭、resize）。

`my_window` 的默认关闭/ESC 监听器挂在 `my_window->base.listeners` 上，由 UI
派发器在根派发之后调用。

## 4. 世界派发器

```c
void my_dispatcher_init(my_dispatcher*, my_window*);
void my_dispatcher_set_root(my_dispatcher*, my_game_obj*);
int  my_dispatcher_dispatch_now(my_dispatcher*, my_event*);
```

- 根通常是 `scene->world`；
- 命中测试用 `my_game_obj_contains(wx, wy)`；
- 捕获/目标/冒泡沿 `my_game_obj` 父链；
- 场景自身监听器（例如滚轮缩放）由 `my_scene_dispatch()` 在 world 派发未消费后
  调用。

## 5. 相机显示区域桥

`my_camera_view`：

- 是 UI 节点，默认 z=-1000；
- 指针进入/移动/按下/抬起时，把 `px/py` 映射为 `wx/wy`；
- 调用 `event_fn`（stage 安装）或默认的 `world_input` 派发器；
- 键盘/手柄事件默认转发给世界，但返回 `CONTINUE`，允许 ESC 继续冒泡到窗口。

## 6. 应用层输入屏障

应用层事件路由（demo 的 `demo_dispatch_event()`）：

- 从栈顶向下遍历；
- 跳过未 entered 的场景；
- 遇到 modal 后停止，下方场景收不到输入；
- additive 下层在事件未被消费时仍可收到；
- mouse leave / window leave / focus out 会清理所有场景的 pointer 状态。

## 7. 输入映射

```c
my_input* input = my_input_new();
my_input_attach(input, my_window_ui_dispatcher(window));

my_input_bind_key_pair(input, "move_x", SDLK_a, SDLK_d);
my_input_bind_key(input, "pause", SDLK_ESCAPE);

my_input_begin_frame(input);
my_window_pump(window);
double x = my_input_axis(input, "move_x");
```

`my_input` 挂在 UI 派发器通知链上，在 UI/场景消费事件之前更新动作状态。

## 8. 拾取缓存

- 世界派发器按 `world_z` 排序缓存；
- UI 派发器按 `world_z` 排序缓存；
- `set_z/set_size/set_anchor/set_visible/set_pickable`、树结构变化、UI 布局都会
  使缓存失效；
- 纯位置/旋转/缩放变化不需要失效：命中测试读取实时变换。

## 9. 规则

- 事件是栈上 POD，不拥有资源；
- 回调中不得销毁正在遍历的对象；
- 需要销毁时置 DEAD，帧末统一回收；
- 世界/UI 派发器不共享 focus/hover/pressed；
- `my_event.target` 是 `my_object*`，回调按分支强转。
