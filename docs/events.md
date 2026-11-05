# 事件与输入

本文对应 `include/core/my_event.h`、`src/my_event.c`、`include/core/my_input.h`、`src/my_input.c`，
以及它们在 `my_window` 里的 SDL 翻译层。

> 用户 API 手册见 [api.md](api.md)；返回文档索引 [README.md](../README.md)。

## 1. 分层

```text
SDL_Event
   │  my_window_pump()：翻译（键鼠/手柄/热插拔）+ 像素/屏幕坐标换算 + 入队
   ▼
my_event（栈上 POD，不拥有资源）
   │
   ├─ 窗口 dispatcher（根 = my_window）
   │    ├─ 通知链：输入映射、日志
   │    └─ UI 命中：HUD / 设置菜单 / my_camera_view
   │          │
   │          └─ 命中 camera_view：像素 -> 相机世界坐标
   │                ▼
   │              scene dispatcher（根 = my_scene）
   │                 └─ 世界命中 → 捕获 → 目标 → 冒泡
   ▼
ops->event（类行为） / 捕获监听器 / 普通实例监听器
```

窗口不再持有 `on_key/on_mouse` 之类的函数指针；旧的回调字段已删除。
世界对象不在窗口树下，由 `my_camera_view` 把事件转发给独立的 scene 派发器。

## 2. 事件结构

```c
struct my_event {
    int type;               /* MY_EV_* */
    unsigned int flags;     /* MY_EVF_HANDLED / MY_EVF_CLICKED */
    int phase;              /* CAPTURE / TARGET / BUBBLE */
    double time_ms;
    struct my_window* window;

    double px, py;          /* 像素（左上原点） */
    double wx, wy;          /* 米；窗口事件是屏幕空间，scene 事件是相机世界 */

    int button, pressed;
    int key, scancode, repeat, mods;
    double wheel_x, wheel_y;

    int gamepad;            /* 手柄槽位 0..3；-1 = 未知 */
    int gamepad_button;     /* SDL_CONTROLLER_BUTTON_* */
    int gamepad_axis;       /* SDL_CONTROLLER_AXIS_* */
    double gamepad_value;   /* -1..1 */

    char text[64];

    my_game_obj* target;    /* 当前接收者 */
};
```

- 事件是**值语义**：入队/合成时整体拷贝，`text` 也在结构体里，不存在借用指针。
- 处理函数返回 `MY_EV_CONSUMED` 表示已处理，派发器会置 `MY_EVF_HANDLED` 并停止
  后续阶段；返回 `MY_EV_CONTINUE` 继续。
- 阶段常量是 `CAPTURE=1`、`TARGET=2`、`BUBBLE=3`；业务应使用宏，不要写死数字。

## 3. 派发规则

每个经过派发器的事件走三段（根可以是窗口，也可以是 scene）：

```text
root ─→ ... ─→ parent ─→ target ─→ parent ─→ ... ─→ root
        capture            target            bubble
```

- **捕获**：从根沿父链向下，到目标的父节点为止；只调用捕获监听器，
  **不调用 `ops->event`**，所以祖先控件不会在捕获阶段抢事件；
- **目标**：调用 `ops->event`，然后调用该对象的全部监听器（捕获 + 普通）；
- **冒泡**：从目标父节点向上到根；调用 `ops->event` 和普通监听器，跳过
  捕获监听器；
- 任意一步返回 `MY_EV_CONSUMED` 都会停止后续阶段。

| 事件 | 目标 | 说明 |
|---|---|---|
| MOUSE_MOVE | hover 或 pressed | 有捕获时发给 pressed，否则发最上层命中对象 |
| MOUSE_DOWN | 命中对象 | 同时设置 focus 和 pressed（指针捕获） |
| MOUSE_UP | pressed | 抬起后释放捕获，重新计算 hover |
| MOUSE_ENTER/LEAVE | 目标 | 派发器合成的，用来看 hover 变化 |
| KEY_DOWN/UP/TEXT | focus，否则窗口 | 从焦点对象冒泡到窗口；scene 里根是 scene |
| GAMEPAD_BUTTON_*/AXIS | focus，否则窗口 | 和键盘一样走焦点链 |
| GAMEPAD_ADDED/REMOVED | 窗口 | 热插拔通知 |
| WHEEL | hover，否则窗口 | |
| RESIZE/FOCUS/QUIT | 窗口 | 窗口默认监听器处理 ESC/退出 |
| WINDOW_LEAVE | 窗口 | 清 hover |
| FOCUS_OUT | 窗口 | 取消指针捕获、清空键鼠/手柄状态（输入层） |

窗口是最外层，`my_window_new` 注册了一个优先级 `-1000` 的默认监听器：

- `MY_EV_QUIT` → `request_close`
- `KEY_DOWN + ESC` → `request_close`

它**不在捕获阶段处理**，所以焦点对象可以先消费 `ESC`；业务只要在更里层消费
事件，就不会触发默认动作。

### 3.1 窗口 UI 与 scene 世界

相机/场景把事件分成两棵独立的树：

```text
窗口 dispatcher（根 = my_window）
  ├─ HUD / 设置菜单
  └─ my_camera_view
        │  命中后：像素 -> 相机世界
        ▼
      scene dispatcher（根 = my_scene）
        └─ 世界对象
```

- 窗口树里没有世界对象；`my_camera_view` 是唯一入口；
- 窗口派发器先按 UI 的 `world_z` 命中：普通 UI 控件优先于相机区域；
- 命中 `my_camera_view` 时，view 用 `my_camera_view_pixel_to_world` 换算
  `wx/wy`，复制事件后调用 `my_scene_dispatch`；
- view 对指针事件返回 `MY_EV_CONSUMED`，所以窗口 UI 不会重复处理；
- 键盘/文字/手柄事件在相机 view 获得窗口焦点时转发给 scene，
  但返回 `MY_EV_CONTINUE`，让 `ESC` 等全局键继续冒泡到窗口；
- scene 的 `focus/hover/pressed` 是独立的，不会和 UI 的焦点混在一起；
- 窗口失焦 / 指针离开窗口时，view 的窗口 listener 会清掉 scene 的
  hover/pressed，避免拖拽卡死。

因此 `ev.wx/wy` 的含义取决于它来自哪棵派发器：

| 派发器 | `wx/wy` |
|---|---|
| 窗口（UI） | 屏幕空间米数，`my_window_pixel_to_world` |
| scene（世界） | 相机世界坐标，`my_camera_view_pixel_to_world` |

详细架构见 [camera.md](camera.md)。

## 4. 四种处理者

| 机制 | 用途 | 调用阶段 | 生命周期 |
|---|---|---|---|
| `ops->event` | 类型行为（按钮、滑块） | 目标 + 冒泡 | 静态 ops 表 |
| `my_object_listen` | 实例级业务回调 | 目标 + 冒泡 | 节点由对象拥有，`my_object_free` 统一释放 |
| `my_object_listen_capture` | 捕获拦截（窗口快捷键、容器） | 捕获 + 目标 | 同上 |
| 通知链 `my_dispatcher_notifier_add` | 全局旁观者（输入映射） | 场景派发之前 | 调用者持有节点，dispatcher 销毁前摘链 |

监听器按 `priority` 从大到小调用；同一个对象在目标/冒泡阶段先执行
`ops->event`，再执行监听器。

- 捕获监听器在祖先上先于目标看到事件；返回 `MY_EV_CONSUMED` 可以完全拦截。
- 捕获监听器在目标阶段也会调用一次（`phase == TARGET`），此时 `ops->event`
  已经先执行；它主要用于观察，不建议在目标阶段依赖“先于 ops”。
- `ops->event` 消费事件不会跳过同一对象的监听器，但会阻止继续冒泡。
- 对象销毁时会调用 `my_event_target_gone()`，把 `focus/hover/pressed` 里指向
  它的弱引用清掉，避免悬垂。

## 5. 输入映射

```c
my_input* in = my_input_new();

my_input_bind_key_pair(in, "move_x", SDLK_a, SDLK_d);
my_input_bind_key_pair(in, "move_y", SDLK_s, SDLK_w);
my_input_bind_key(in, "jump", SDLK_SPACE);
my_input_bind_mouse(in, "fire", 1);
my_input_bind_gamepad_axis(in, "move_x", SDL_CONTROLLER_AXIS_LEFTX, 0);
my_input_bind_gamepad_axis(in, "move_y", SDL_CONTROLLER_AXIS_LEFTY, 1);
my_input_bind_gamepad_button(in, "reset", SDL_CONTROLLER_BUTTON_Y);

my_notifier* node = my_input_attach(in, my_window_dispatcher(win));

每帧：
my_input_begin_frame(in);      /* 清 pressed/released 边沿 */
my_window_pump(win);           /* 事件经通知链喂给 input */

double ax = my_input_axis(in, "move_x");   /* -1..1 */
int down = my_input_down(in, "move_x");
int hit  = my_input_pressed(in, "jump");
```

- 动作按名字注册/查找，最多 32 个；绑定最多 64 条。
- 轴可以同时由键对和手柄轴驱动，结果相加后 clamp 到 `-1..1`。
- 手柄轴先减死区再归一化；默认死区 `0.2`，可用
  `my_input_set_deadzone()` 调整。
- 失焦/鼠标离开窗口时清空按键、鼠标和手柄状态，避免“按键卡住”。
- 手柄拔掉时清空全部手柄状态；窗口会自动打开最多 4 个手柄。
- 多个手柄的按钮/轴会合并成同一份输入状态，不区分槽位；需要分玩家时直接
  监听 `MY_EV_GAMEPAD_*` 的 `gamepad` 字段。
- 输入映射是通知器，在场景派发之前运行，UI 消费事件不会影响它。

## 6. 拾取缓存

`my_dispatcher_pick()` 不再每次指针事件都重新收集/排序。派发器按一个全局
“场景版本”缓存排好序的可命中对象列表：

- 指针移动事件直接复用缓存，从后往前做矩形命中；
- 以下操作会让版本 +1，下一次拾取时重建：
  - `my_object_add_child` / `my_object_del_child` / 对象销毁；
  - `my_game_obj_mark_dirty`（位置、z、旋转、缩放）；
  - `my_game_obj_set_size` / `set_anchor` / `set_visible` / `set_color` /
    `set_alpha`；
  - `ops->init` 执行、窗口 resize。
- `my_dispatcher_pick_rebuilds()` 返回重建次数，可用于性能观察。

**必须使用 setter 修改对象**。直接写 `obj->x = ...`、`obj->visible = ...`
不会触发失效，缓存可能还按旧几何判断。

命中测试与渲染共用规则：收集可见对象、按 `world_z` 排序、从最上层往下用
`my_game_obj_contains()` 判断（逆变换 + 锚点矩形）。透明像素不做逐像素测试。

## 7. 手柄

`my_window_new` 会尝试初始化 SDL GameController 子系统并打开已连接手柄；
失败不影响窗口和键鼠。`my_window_pump` 把 SDL 的手柄事件翻译成：

| SDL 事件 | my_event | 字段 |
|---|---|---|
| `SDL_CONTROLLERBUTTONDOWN` | `MY_EV_GAMEPAD_BUTTON_DOWN` | `gamepad_button`、`pressed=1` |
| `SDL_CONTROLLERBUTTONUP` | `MY_EV_GAMEPAD_BUTTON_UP` | `gamepad_button`、`pressed=0` |
| `SDL_CONTROLLERAXISMOTION` | `MY_EV_GAMEPAD_AXIS` | `gamepad_axis`、`gamepad_value` |
| `SDL_CONTROLLERDEVICEADDED` | `MY_EV_GAMEPAD_ADDED` | `gamepad` = 槽位 |
| `SDL_CONTROLLERDEVICEREMOVED` | `MY_EV_GAMEPAD_REMOVED` | `gamepad` = 槽位 |

- SDL 的左摇杆 Y 向上是 `-1`，世界坐标向上是 `+1`，所以 `move_y` 绑定
  时 `invert=1`；
- 扳机轴也是 `-1..1`（SDL 2.0.22 的 `TRIGGERLEFT/RIGHT`）；
- 自定义映射可以在 `my_window_new` 之前调用
  `SDL_GameControllerAddMappingsFromFile()`；引擎本身不加载映射数据库；
- 震动/触摸板/陀螺仪没有封装。

## 8. Demo（默认运行）

场景：

- 玩家：棋盘贴图方块，`WASD` / 方向键 / 左摇杆移动，点击时打印日志并拿焦点；
- 三个按钮：鼠标悬停变亮、按下变暗、完整点击后改变玩家颜色（实例监听器）；
- 滑块：拖动修改玩家缩放；拖动使用指针捕获，移出轨道仍然跟手；
- 屏幕左上角是像素 UI 面板 + TTF 标签，显示操作提示、点击数和缩放值；
- 右上角是像素 UI 的 `Reset` 和 `Settings` 按钮（锚定右边，resize 后仍贴边）；
- `Settings` 打开第二层模态设置菜单：Move speed / Player scale 滑块、
  Grid / Fullscreen 开关、Close；`ESC`/背景点击/Close 关闭，不影响主窗口；
- `R` / 手柄 `Y` 重置，`ESC` 在菜单关闭时退出。

## 9. 自动测试

```bat
test\demo\bin\Debug\microYoukai.exe --autotest
```

用 `SDL_PushEvent` 注入鼠标/键盘/手柄事件，覆盖：

- hover 进入/离开；
- 按下/抬起算点击，拖出后抬起不算点击；
- 按钮监听器改玩家颜色、焦点转移；
- `D` 键映射到 `move_x`、边沿/持续状态、玩家实际移动；
- 滑块拖动（指针捕获）与释放；
- 点击玩家拿焦点、实例监听器触发；
- 捕获监听器先于目标执行、阶段标志正确，消费后目标不执行；
- 拾取缓存复用、对象移动后失效；
- 左摇杆轴映射、手柄 `Y` 的按下/松开边沿；
- 像素 UI 按钮点击、UI 滑块拖动（像素矩形命中 + 指针捕获）；
- 相机 view 坐标换算后仍能点中世界按钮；相机移动时 UI 按钮位置不变；
- 旋转/缩放相机的像素↔世界往返；第二个 camera view 的独立矩形；
- 设置菜单打开、速度/缩放滑块、Grid 开关、Fullscreen 进入/退出、ESC 关闭、
  Close 按钮；
- HUD/UI 文本成功渲染出纹理（有字体时）；
- 焦点对象销毁后弱引用清空；
- ESC 请求关闭、队列无丢弃。

最后存一张 `obj/autotest.png`，退出码非 0 表示有失败。

## 10. 已知限制

- 捕获阶段只对捕获监听器开放，`ops->event` 不参与捕获；没有
  `stopImmediatePropagation` 之类更细的控制。
- 命中测试按矩形，不做逐像素 alpha。
- 拾取缓存按场景版本整体重建，单个对象移动会让整张表失效。
- 文本输入控件/IME 未实现；`MY_EV_TEXT` 已经翻译并派发，需要自己
  `SDL_StartTextInput()`。
- 手柄没有震动/触摸板/陀螺仪，也不加载自定义映射数据库。
- 每个对象一次 draw call；对象很多时需要合批或更细的拾取缓存。
- 像素 UI 只有绝对矩形 + 锚点，没有布局容器、滚动或键盘焦点导航。
- 相机区域用 `glViewport + scissor` 直接画，不做 FBO 后处理；相机区域
  不能单独旋转/模糊/做圆角，也不能把 UI 夹在相机区域内部（UI 永远在其上）。
