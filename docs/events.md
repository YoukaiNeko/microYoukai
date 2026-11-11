# 事件与输入

> Version: alpha4.3
> Status: alpha

本文对应以下模块：

- `include/core/my_event.h`、`src/my_event.c`
- `include/core/my_input.h`、`src/my_input.c`
- `my_window` 中的 SDL 事件翻译层

相关文档：用户 API 手册见 [api.md](api.md)；文档索引见
[docs/README.md](README.md)。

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
- 阶段常量是 `CAPTURE=1`、`TARGET=2`、`BUBBLE=3`；业务代码应使用宏，不得硬编码数值。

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

场景演示里 `ESC` 是“暂停/恢复”，不是退出，所以 demo 在窗口上注册了一个
高优先级的 `demo_escape_gate` 监听器消费 `ESC`；输入通知链仍然会先看到这次
按键，场景 `update` 里的 `my_input_pressed("pause")` 照常工作。具体动作由
当前场景决定（菜单退出 / 世界暂停 / 暂停恢复）。窗口右上角关闭按钮仍然走
`MY_EV_QUIT`。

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
- 使用 `my_game` 时，view 的出口是场景栈路由器：从栈顶向下，additive 可以
  消费后继续传给下层，modal 处停止；场景在 `enter/leave` 时按键状态由
  `game_refresh_scene_states` 清理，避免切场景后卡住 hover/pressed；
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

`my_dispatcher_pick()` 不再每次指针事件都重新收集/排序。派发器按**根子树
版本**缓存排好序的可命中对象列表：

- 指针移动事件直接复用缓存，从后往前做矩形命中；
- 纯位置/旋转/缩放变化复用缓存，因为命中测试读取实时 transform；
- 以下操作会让根子树版本 +1，下一次拾取时重建：
  - `my_object_add_child` / `my_object_del_child` / 对象销毁；
  - `my_game_obj_set_z`（排序变化）；
  - `my_game_obj_set_size` / `set_anchor` / `set_visible` / `set_pickable`；
  - `ops->init` 执行、窗口 resize 导致的 UI 尺寸变化。
- `my_dispatcher_pick_rebuilds()` 返回重建次数，可用于性能观察。

**必须使用 setter 修改对象**。直接写 `obj->x = ...` 不会更新 world transform，
命中测试可能仍按旧位置判断。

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
- Windows 上引擎固定设置 `SDL_HINT_JOYSTICK_RAWINPUT=0`。SDL 2.0.22 的
  RAWINPUT 手柄驱动在 Windows XP 上无法枚举设备（SDL issue #6400），而
  引擎最多支持 4 个手柄，不需要 RAWINPUT；关闭后走 DirectInput/XInput；
- 引擎会尝试加载当前目录下的 `gamecontrollerdb.txt`；
- 名称含 Xbox/XInput/360 且 SDL 没有映射的设备，会补一个标准 DirectInput
  布局的兜底映射（左摇杆、面键、肩键、D-pad、Start/Back）；更完整的映射可放到
  `gamecontrollerdb.txt`，或在 `my_window_new` 前调用
  `SDL_GameControllerAddMappingsFromFile()`；
- `my_window_gamepad_count()` / `my_window_gamepad_name()` 可查询实际打开的
  设备和名称；
- 震动/触摸板/陀螺仪没有封装。

## 8. Demo（默认运行）

场景：

- 开始菜单是初始根场景；`Start Game` / `Enter` 用游戏世界替换根；
- 游戏世界：玩家、金币、HUD；`WASD` / 方向键 / 左摇杆移动；
- `ESC` / 手柄 `Start` 打开 `MODAL` 暂停场景：世界停止 update 和输入，
  但仍然渲染；场景根监听器消费 `ESC`，避免窗口默认关闭；
- `F3` 打开 `ADDITIVE` 调试层：世界和调试层并行 update/渲染，输入从栈顶
  向下派发；
- 暂停菜单的 `Main Menu` 从 modal 上替换整个栈，验证 leave 顺序；
- UI 分为菜单/HUD/暂停三个屏幕根，由场景 `enter/leave` 显示/隐藏。

## 9. 自动测试

```bat
test\demo\bin\Debug\microYoukai.exe --autotest
```

用 `SDL_PushEvent` 注入鼠标/键盘/手柄事件，覆盖：

- 场景生命周期：enter/update/pause/resume/leave、幂等、暂停跳过 update；
- 非法 push/pop、NORMAL 模式、重复 push、替换活动根；
- 根场景延迟替换；替换前旧场景仍可用；替换后 UI/view 重新绑定；
- modal 暂停下层 update、输入屏障、下层仍渲染；
- 两个 modal 叠加时的暂停区和输入屏障；
- additive 并行 update、输入从栈顶向下、消费后停止；
- F3/ESC 真实按键路径、暂停菜单按钮、`Main Menu` 全栈替换；
- 玩家移动、相机跟随、场景重启、截图；
- 合成手柄轴/按钮事件进入 `my_input`，释放后状态清零；
- Windows 构建确认 RAWINPUT 手柄驱动已关闭；
- 窗口事件无丢弃。

截图：`obj/scene-menu.png`、`scene-world.png`、`scene-modal.png`、
`scene-additive.png`。退出码非 0 表示有失败。

## 10. 已知限制

- 捕获阶段只对捕获监听器开放，`ops->event` 不参与捕获；没有
  `stopImmediatePropagation` 之类更细的控制。
- 命中测试按矩形，不做逐像素 alpha。
- 拾取缓存按根子树版本局部失效，位置/旋转/缩放变化不会重建；z、可见性、
  可拾取性和树结构变化仍会重建整棵根子树。
- 文本输入控件/IME 未实现；`MY_EV_TEXT` 已经翻译并派发，需要自己
  `SDL_StartTextInput()`。
- 手柄没有震动/触摸板/陀螺仪，也不加载自定义映射数据库。
- 渲染按连续纹理段合批并做相机裁剪；多纹理交错时批次会增加。
- 像素 UI 只有绝对矩形 + 锚点，没有布局容器、滚动或键盘焦点导航。
- 相机区域用 `glViewport + scissor` 直接画，不做 FBO 后处理；相机区域
  不能单独旋转/模糊/做圆角，也不能把 UI 夹在相机区域内部（UI 永远在其上）。
