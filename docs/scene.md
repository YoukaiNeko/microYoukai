# 场景栈：根场景、模态层与叠加层

> Version: alpha4.1
> Status: alpha

`my_scene` 是独立的虚拟世界根。场景栈是 `my_game` 在其上提供的生命周期
管理层。两者相互独立：底层用户可以只使用 `my_scene`，不启用场景栈。

对应头文件：

- [`include/core/my_scene.h`](../include/core/my_scene.h)
- [`include/game/my_game.h`](../include/game/my_game.h)

---

## 1. 场景栈模型

菜单与游戏世界通常是互斥的根场景，而不是父子节点。暂停菜单需要覆盖世界，
同时要求世界继续渲染但停止计算。若用父子树表达，会产生以下问题：

- 替换根节点时整棵树被销毁，相机和显示区域引用可能悬垂；
- modal 需要沿父链判断哪些节点应暂停；
- 输入需要从根向下查找，但缺少明确的 barrier。

场景栈使用一维顺序表达这些关系：

```text
索引 0        1          2         3
      [根场景] [additive] [modal]  ...
       世界      调试 HUD    暂停
```

- 渲染：0 -> N，后画的在上；
- update：0 -> N，跳过被 modal 暂停的部分；
- 输入：N -> 0，遇到 modal 停止；
- 切换：帧尾统一应用。

---

## 2. 生命周期

```c
typedef struct my_scene_ops {
    void (*enter)(my_scene* self);
    void (*leave)(my_scene* self);
    void (*pause)(my_scene* self);
    void (*resume)(my_scene* self);
    void (*update)(my_scene* self, double dt);
} my_scene_ops;

void my_scene_set_ops(my_scene* self, const my_scene_ops* ops, void* userdata);
```

状态机：

```text
          push/enter                 modal 压上来
   [out] ───────────> [active] ─────────────────> [paused]
     ^                    │                            │
     │ pop/leave          │ pop/leave                  │ modal 弹走
     └────────────────────┴──────────── [active] <────┘
```

- `enter` / `leave`：进入或离开栈时各调用一次，幂等；
- `pause` / `resume`：被 modal 覆盖或恢复时各调用一次，幂等；
- `update`：仅在 `entered && !paused` 时调用；
- 回调中不得直接调用 `my_scene_destroy`；应使用栈 API 排队切换；
- 场景已 `enter` 后再调用 `my_scene_set_ops`，新的 `enter` 回调不会重放；
- 已暂停的场景被移除时直接调用 `leave`，不保证先调用 `resume`；`leave`
  必须完成全部清理。

`my_scene_update_count()` 记录实际执行次数，用于调试与测试。

`my_scene_ops` 与 `my_object_ops` 属于不同层次：

- `my_object_ops` 描述节点如何参与场景树；
- `my_scene_ops` 描述场景如何参与栈的生命周期。

场景里的对象仍然用 `my_object_ops` / 实例监听器，不受影响。

---

## 3. 三种模式

```c
typedef enum my_scene_mode {
    MY_SCENE_MODE_NORMAL = 0,   /* 根场景 */
    MY_SCENE_MODE_ADDITIVE = 1, /* 并行层 */
    MY_SCENE_MODE_MODAL = 2     /* 模态层 */
} my_scene_mode;
```

| 模式 | 下层 update | 下层 render | 下层输入 | 用途 |
|---|---|---|---|---|
| `ADDITIVE` | 是 | 是 | 是 | 小地图、调试 HUD、字幕层 |
| `MODAL` | 否 | 是 | 否 | 暂停菜单、确认框、背包 |
| `NORMAL` | 根专用 | 是 | 是 | 菜单/关卡世界 |

输入规则：

- 从栈顶向下；
- 某层消费 `MY_EV_CONSUMED` 就停止；
- 遇到第一个 modal 时，**不再向下**；
- modal 上方如果还有 additive 层，它们仍然先收事件。

暂停规则：

- 找最上面的 modal（最高索引）；
- 它下面的所有场景 `pause`，包括更低的 modal；
- 它自己以及它上面的场景继续 update。

---

## 4. API

```c
/* 根场景 */
my_scene* my_game_scene(my_game* game);        /* 栈底 */
my_scene* my_game_top_scene(my_game* game);    /* 栈顶 */
int       my_game_scene_count(const my_game*);
my_scene* my_game_scene_at(const my_game*, int index);

/* 切换 */
int my_game_push_scene(my_game*, my_scene*, my_scene_mode mode);
int my_game_pop_scene(my_game*);
int my_game_replace_scene(my_game*, my_scene*);

/* 手动应用（测试/工具） */
int my_game_apply_scene_changes(my_game*);

/* 直接派发世界事件（相机 view 内部使用） */
int my_game_dispatch_event(my_game*, my_event*);
```

所有权：

- `my_scene_new` 返回引用计数 1；
- `push` / `replace` 成功时，栈接管这一份引用；
- 失败时调用者仍然拥有，需要自己 `my_scene_destroy`；
- `pop` / `replace` 会从栈顶向下 `leave` 并销毁整棵世界树；
- `my_game_pop_scene` 不能弹出根（返回 `MY_EBUSY`）；
- 同一个场景不能重复 push（返回 `MY_EBUSY`）。

---

## 5. 延迟切换

`push/pop/replace` **不会立即修改栈**，而是进入队列，在 `my_game_step` 帧尾
统一应用。这样从事件、update、UI 按钮回调里切换时，不会销毁正在遍历的场景。

```text
事件回调/update 里:
    my_game_replace_scene(game, next);

同一帧继续使用旧场景，安全；

present 之后:
    leave 旧栈顶向下
    enter 新场景
    重新计算 pause/resume
    相机 view 重新绑定栈顶
```

测试或工具需要同步检查时可以显式：

```c
my_game_replace_scene(game, next);
my_game_apply_scene_changes(game);
```

正常游戏循环不得手动调用；由 `my_game_step` 统一处理。

---

## 6. 相机和 UI

当前版本场景栈共享一台相机和一个全屏 camera_view：

- 相机 view 始终绑定栈顶（`my_camera_view_set_scene`）；
- 渲染时由 `my_game` 遍历整个栈，因此 modal 下层仍然绘制；
- 输入通过 camera_view 的自定义事件出口进入 `my_game_dispatch_event`，
  按栈规则派发。

UI 是屏幕空间，不属于世界：

- `my_game_ui(game)` 放 camera_view，保持可见；
- 菜单/HUD/暂停各建一个 `my_game_create_ui` 根；
- 场景 `enter/leave` 里显示/隐藏自己的 UI；
- `my_game` 自动更新和绘制所有 UI 根，后创建的在上层。

如果不想用共享 view，可以继续用底层 `my_camera_view` 多机位 API；场景栈
仍然独立可用。

---

## 7. Demo 结构

`test/demo/main.c`：

```text
初始根:  demo.menu    (NORMAL)
            │ Start / Enter
            ▼
根场景:  demo.play    (NORMAL)
            │ ESC / Pause 按钮
            ▼
栈顶:    demo.pause   (MODAL)   ---> 世界暂停、仍渲染
            │ F3
            ▼
栈顶:    demo.debug   (ADDITIVE) -> 世界和调试层并行
```

- 开始菜单、世界、暂停、调试分别有 `enter/leave`；
- 暂停 UI、HUD、菜单 UI 各一个根，由 enter/leave 控制可见性；
- `Main Menu` 从 modal 上直接 `replace` 整个栈，验证栈清空语义；
- `--autotest` 覆盖 enter/leave/pause/resume 幂等、延迟、栈查询、modal 输入
  屏障、additive 并行更新、自上而下派发、消费停止、F3/ESC、重启和替换。

---

## 8. 当前边界

- 当前版本共享一台相机和一个 camera_view，不支持每场景独立相机；
- UI 不采用 per-scene 树，仍由 `my_game_create_ui` 的屏幕根管理；
- 没有场景转场动画、异步加载或序列化；
- 没有 ECS；场景内对象仍为 `my_game_obj` 树；
- 场景切换在帧尾生效，因此存在一帧视觉延迟；该设计用于保证回调安全；
- 无离屏 FBO、场景纹理合成或可替换渲染管线。
