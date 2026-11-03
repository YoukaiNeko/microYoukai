# 事件与输入

本文对应 `include/my_event.h`、`src/my_event.c`、`include/my_input.h`、`src/my_input.c`。

## 1. 分层

```text
SDL_Event
   │  my_window_pump()：翻译 + 像素/世界坐标换算 + 入队 + 派发
   ▼
my_event（栈上 POD，不拥有资源）
   │  my_dispatcher
   │    ├─ 通知链：场景派发之前调用（输入映射、日志）
   │    └─ 场景派发：命中测试 → 目标 → 冒泡到窗口
   ▼
ops->event（类行为） / my_object 实例监听器（业务）
```

窗口不再持有 `on_key/on_mouse` 之类的函数指针；旧的回调字段已删除。

## 2. 事件结构

```c
struct my_event {
    int type;               /* MY_EV_* */
    unsigned int flags;     /* MY_EVF_HANDLED / MY_EVF_CLICKED */
    int phase;              /* TARGET / BUBBLE */
    double time_ms;
    struct my_window* window;

    double px, py;          /* 像素（左上原点） */
    double wx, wy;          /* 世界（米，左下原点） */

    int button, pressed;
    int key, scancode, repeat, mods;
    double wheel_x, wheel_y;
    char text[64];

    my_game_obj* target;    /* 当前接收者 */
};
```

- 事件是**值语义**：入队/合成时整体拷贝，`text` 也在结构体里，不存在借用指针。
- 处理函数返回 `MY_EV_CONSUMED` 表示已处理，派发器会置 `MY_EVF_HANDLED` 并停止冒泡；返回 `MY_EV_CONTINUE` 继续。

## 3. 派发规则

| 事件 | 目标 | 说明 |
|---|---|---|
| MOUSE_MOVE | hover 或 pressed | 有捕获时发给 pressed，否则发最上层命中对象 |
| MOUSE_DOWN | 命中对象 | 同时设置 focus 和 pressed（指针捕获） |
| MOUSE_UP | pressed | 抬起后释放捕获，重新计算 hover |
| MOUSE_ENTER/LEAVE | 目标 | 派发器合成的，用来看 hover 变化 |
| KEY_DOWN/UP/TEXT | focus，否则窗口 | 从焦点对象冒泡到窗口 |
| WHEEL | hover，否则窗口 | |
| RESIZE/FOCUS/QUIT | 窗口 | 窗口默认监听器处理 ESC/退出 |
| WINDOW_LEAVE | 窗口 | 清 hover |
| FOCUS_OUT | 窗口 | 取消指针捕获、清空按键（输入层） |

命中测试与渲染共用规则：收集可见对象、按 `world_z` 排序、从最上层往下用 `my_game_obj_contains()` 判断（逆变换 + 锚点矩形）。透明像素不做逐像素测试。

冒泡链：`target → parent → ... → window`。窗口是最外层，`my_window` 自己在 `my_window_new` 里注册了一个优先级 `-1000` 的默认监听器：

- `MY_EV_QUIT` → `request_close`
- `KEY_DOWN + ESC` → `request_close`

业务只要在更里层消费事件，就不会触发默认动作。

## 4. 三种处理者

| 机制 | 用途 | 生命周期 |
|---|---|---|
| `ops->event` | 类型行为（按钮、滑块） | 静态 ops 表 |
| `my_object_listen` | 实例级业务回调 | 节点由对象拥有，`my_object_free` 统一释放 |
| 通知链 `my_dispatcher_notifier_add` | 全局旁观者（输入映射） | 调用者持有节点，dispatcher 销毁前摘链 |

监听器按 `priority` 从大到小调用；同一个对象的 `ops->event` 先于监听器执行。

对象销毁时会调用 `my_event_target_gone()`，把 `focus/hover/pressed` 里指向它的弱引用清掉，避免悬垂。

## 5. 输入映射

```c
my_input* in = my_input_new();

my_input_bind_key_pair(in, "move_x", SDLK_a, SDLK_d);
my_input_bind_key_pair(in, "move_y", SDLK_s, SDLK_w);
my_input_bind_key(in, "jump", SDLK_SPACE);
my_input_bind_mouse(in, "fire", 1);

my_notifier* node = my_input_attach(in, my_window_dispatcher(win));

每帧：
my_input_begin_frame(in);      /* 清 pressed/released 边沿 */
my_window_pump(win);           /* 事件经通知链喂给 input */

double ax = my_input_axis(in, "move_x");   /* -1..1 */
int down = my_input_down(in, "move_x");
int hit  = my_input_pressed(in, "jump");
```

- 动作按名字注册/查找，最多 32 个；绑定最多 64 条。
- 失焦/鼠标离开窗口时清空按键和鼠标状态，避免“按键卡住”。
- 手柄轴留了扩展位（`MY_BIND_AXIS` 目前由一对按键驱动）。

## 6. Demo（默认运行）

场景：

- 玩家：棋盘贴图方块，`WASD`/方向键移动，点击时打印日志并拿焦点；
- 三个按钮：鼠标悬停变亮、按下变暗、完整点击后改变玩家颜色（实例监听器）；
- 滑块：拖动修改玩家缩放；拖动使用指针捕获，移出轨道仍然跟手；
- `R` 重置，`ESC` 退出。

## 7. 自动测试

```bat
bin\Debug\microYoukai.exe --autotest
```

用 `SDL_PushEvent` 注入鼠标/键盘，覆盖：

- hover 进入/离开；
- 按下/抬起算点击，拖出后抬起不算点击；
- 按钮监听器改玩家颜色、焦点转移；
- `D` 键映射到 `move_x`、边沿/持续状态、玩家实际移动；
- 滑块拖动（指针捕获）与释放；
- 点击玩家拿焦点、实例监听器触发；
- 焦点对象销毁后弱引用清空；
- ESC 请求关闭、队列无丢弃。

最后存一张 `obj/autotest.png`，退出码非 0 表示有失败。

## 8. 已知限制

- 只实现了 target + bubble，capture 阶段留了 phase 字段但未启用。
- 命中测试按矩形，不做逐像素 alpha。
- 没有文本输入控件/IME 的示例；`MY_EV_TEXT` 已经翻译并派发。
- 手柄映射未接（结构已留）。
- 每个对象一次 draw call，拾取每次指针事件重排一遍；对象很多时需要缓存/分帧。
