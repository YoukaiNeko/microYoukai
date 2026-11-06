# 相机、场景与多机位

> Version: alpha4.0
> Status: alpha

相关头文件：

- [`core/my_scene.h`](../include/core/my_scene.h)
- [`core/my_camera.h`](../include/core/my_camera.h)
- [`game/my_camera_view.h`](../include/game/my_camera_view.h)

相关实现：`src/my_scene.c`、`src/my_camera.c`、`src/my_camera_view.c`。

---

## 1. 世界与屏幕分层

将世界对象直接挂在 `my_window` 下，并由相机修改每个对象的矩阵，会产生
以下问题：

1. 窗口树里同时有世界对象和 UI，UI 很容易被相机一起移动；
2. 多机位只能靠全局状态切换，一个相机没法同时显示在两个矩形里。

这里的拆分是：

```text
虚拟世界                         现实/屏幕
─────────                       ─────────
my_scene                        my_window
  ├─ player                       └─ my_ui
  ├─ button                           ├─ my_camera_view  ← 一个像素矩形
  └─ slider                           │    ├─ my_camera（机位）
                                      │    └─ my_scene（看哪个世界）
                                      ├─ HUD 面板/文字
                                      └─ 设置菜单
```

- `my_scene` 是世界根，不挂在窗口下；
- `my_camera` 是虚拟世界里的机位（位置、旋转、可见高度）；
- `my_camera_view` 是窗口里的 UI 控件，负责“把哪个相机画在哪个像素矩形里”；
- 窗口树下只有 UI（相机显示区域也是 UI），所以 UI 和世界彻底分离。

默认一个 `my_camera_view` 全屏显示；多个 view 可以是左右分屏、画中画、小地图。

---

## 2. 最小可用代码

```c
#include "microYoukai.h"

my_window* win = my_window_new("camera", 800, 600);
my_renderer* r = my_renderer_new(win);

/* 1. 虚拟世界：世界对象挂在 scene 下，不是 window 下 */
my_scene* world = my_scene_new(win, "world");
my_game_obj* player = my_game_obj_new("player", 1.2, 1.2);
my_game_obj_set_position(player, 6.4, 4.8);
my_game_obj_set_color(player, 0.9, 0.4, 0.2, 1.0);
my_game_obj_add_child((my_game_obj*)world, player);

/* 2. 机位：默认可见高度 9.6m，位置是可见区域中心 */
my_camera* cam = my_camera_new("main");
my_camera_set_position(cam, 6.4, 4.8);
my_camera_set_view_height(cam, 9.6);

/* 3. 屏幕显示区域：UI 控件，默认铺满窗口 */
my_ui* ui = my_ui_new(win);
my_camera_view* view = my_camera_view_new_fullscreen(ui, cam, world);

/* 4. 每帧 */
my_input_begin_frame(input);
my_window_pump(win);
my_camera_update(cam, dt);
my_ui_update(ui);

if (my_renderer_begin(r, 1) == MY_OK) {
    my_camera_view_begin_render(view, r, 1);
    my_renderer_draw_children(r, (my_game_obj*)world);
    my_camera_view_end_render(view, r);

    my_renderer_draw_ui(r, (my_game_obj*)ui);
    my_renderer_end(r);
}
my_window_present(win);
```

> 用 `my_game` 时这些默认对象和每帧顺序都由库完成，业务只需要
> `my_camera_follow()` 指定目标；`my_game` 会在 update 之后自动调用
> `my_camera_update()`。见 [game.md](game.md)。

清理顺序：

```c
my_camera_clear_follow(cam);
my_camera_view_destroy(view);   /* 放掉 view 对 camera/scene 的强引用 */
my_scene_destroy(world);        /* 世界对象一起走 */
my_camera_destroy(cam);
/* 其余 UI 由 my_window_destroy 统一销毁 */
```

> `my_camera_view` 强引用 camera 和 scene，因此 view 存在期间两者不会被提前释放。
> 但为了行为清晰，推荐先销毁 view，再销毁 scene/camera。

---

## 3. my_scene

```c
my_scene* my_scene_new(my_window* window, const char* name);
void my_scene_destroy(my_scene* self);
int  my_scene_valid(const my_scene* self);

void my_scene_get(my_scene* self);
void my_scene_put(my_scene* self);

my_dispatcher* my_scene_dispatcher(my_scene* self);
int my_scene_dispatch(my_scene* self, my_event* ev);
```

- `my_scene` 继承 `my_game_obj`，世界对象用 `my_game_obj_add_child((my_game_obj*)scene, obj)` 挂进来；
- scene 自己 `visible=1` 但不画自己，只画子节点；
- 内嵌一个 `my_dispatcher`，根是 scene，因此 `focus/hover/pressed` 是 per-scene 的；
- `window` 只用于事件里的 `ev->window` 回填和坐标查询；
- 场景的销毁会递归销毁子对象；view 的强引用能保证“先 destroy scene、view 还在”时不会悬垂。

`my_scene_dispatch` 收到的事件必须是**世界坐标**（`wx/wy` 已是米）。屏幕坐标到世界坐标的换算由 `my_camera_view` 完成。

### 场景生命周期

`my_scene` 还能挂一组场景栈回调：

```c
typedef struct my_scene_ops {
    void (*enter)(my_scene* self);
    void (*leave)(my_scene* self);
    void (*pause)(my_scene* self);
    void (*resume)(my_scene* self);
    void (*update)(my_scene* self, double dt);
} my_scene_ops;

void my_scene_set_ops(my_scene*, const my_scene_ops*, void* userdata);
```

`my_game` 用这些回调管理根场景、modal 和 additive 叠加层。底层用户也可以
直接调 `my_scene_enter/leave/pause/resume/update`，它们都是幂等的。
完整栈规则见 [scene.md](scene.md)。

---

## 4. my_camera

```c
my_camera* my_camera_new(const char* name);
void my_camera_destroy(my_camera* self);
int  my_camera_valid(const my_camera* self);

void my_camera_set_position(my_camera* self, double x, double y);
void my_camera_set_rotation(my_camera* self, double degrees);
void my_camera_set_view_height(my_camera* self, double metres);
double my_camera_view_height(const my_camera* self);
void my_camera_zoom_by(my_camera* self, double factor);
void my_camera_set_clear_color(my_camera* self, double r, double g, double b,
                               double a);
```

### 4.1 位置与可见高度

`my_camera` 的 `base.x/base.y` 是**可见区域中心**，不是左上角。

`view_height` 是**可见高度（米）**，宽度由显示区域的宽高比推导：

```text
visible_width = view_height * viewport_pixel_width / viewport_pixel_height
```

例如：

| view 像素矩形 | view_height | 可见世界 |
|---|---:|---|
| 800×600 | 9.6m | 12.8 × 9.6m |
| 800×600 | 4.8m | 6.4 × 4.8m（拉近） |
| 2048×1152 | 9.6m | 17.07 × 9.6m（16:9 横向更多） |
| 400×600 | 9.6m | 6.4 × 9.6m（竖屏） |

> 注意：这跟旧版“固定视口宽度 12.8m”不同。相机高度固定时，窗口变宽会看到更多世界，
> 而不是把世界拉高。多个 view 各自用自己矩形的宽高比。

`my_camera_zoom_by(cam, 2.0)` 等价于 `view_height /= 2.0`，即拉近两倍。

### 4.2 旋转

`my_camera_set_rotation(cam, 90.0)` 让相机滚转 90°（逆时针）。旋转只影响
`my_camera_view` 的像素映射和相机 pass 的 view 矩阵，不影响 UI。

### 4.3 世界 <-> 相机局部

```c
void my_camera_view_matrix(my_camera* self, my_mat2x3* out);
void my_camera_world_to_view(my_camera* self, double wx, double wy,
                             double* vx, double* vy);
void my_camera_view_to_world(my_camera* self, double vx, double vy,
                             double* wx, double* wy);
```

- view 坐标以相机中心为原点，单位米，y 向上，已经反向旋转；
- view 坐标的范围由 `my_camera_view` 的矩形和 `view_height` 决定；
- `my_camera_view_matrix` 只包含旋转和平移，不包含 `view_height` 的缩放；
  缩放由相机 pass 的投影矩阵处理。

### 4.4 跟随 / 死区 / 边界

```c
void my_camera_follow(my_camera* self, my_game_obj* target, double speed);
void my_camera_clear_follow(my_camera* self);
void my_camera_set_follow_offset(my_camera* self, double x, double y);
void my_camera_set_deadzone(my_camera* self, double width, double height);
void my_camera_set_bounds(my_camera* self, double x0, double y0,
                          double x1, double y1);
void my_camera_clear_bounds(my_camera* self);
void my_camera_update(my_camera* self, double dt);
```

- `target` 是**强引用**：相机存在期间，目标不会被释放；
- `speed == 0` 表示立即吸附；`speed > 0` 用指数平滑
  `1 - exp(-speed * dt)`，与帧率无关；
- `deadzone_w/h` 是中心死区（米）：目标在死区内时相机不动；
- `bounds_*` 是**相机中心边界**，不是“可见矩形边界”。这样同一台相机被不同
  宽高比的 view 显示时，边界行为一致；
- 每帧在“玩家移动之后”调用 `my_camera_update`。用 `my_game` 时这一步是自动的；
  在底层循环里才需要自己调。

示例：

```c
my_camera_follow(cam, player, 5.0);
my_camera_set_follow_offset(cam, 0.0, 1.0); /* 看向玩家上方一点 */
my_camera_set_deadzone(cam, 2.0, 1.0);
my_camera_set_bounds(cam, 0.0, 0.0, 12.8, 9.6);

/* 每帧（my_game 会自动做；底层循环才需要手写） */
my_camera_update(cam, dt);
```

---

## 5. my_camera_view

```c
my_camera_view* my_camera_view_new(my_ui* ui, my_camera* camera,
                                   my_scene* scene,
                                   double x, double y, double w, double h);
my_camera_view* my_camera_view_new_fullscreen(my_ui* ui, my_camera* camera,
                                              my_scene* scene);

void my_camera_view_destroy(my_camera_view* self);
int  my_camera_view_valid(const my_camera_view* self);

my_camera* my_camera_view_camera(my_camera_view* self);
my_scene*  my_camera_view_scene(my_camera_view* self);
void my_camera_view_set_camera(my_camera_view* self, my_camera* camera);
void my_camera_view_set_scene(my_camera_view* self, my_scene* scene);
/* scene 为 NULL 时清除场景引用；view 随后不渲染世界，也不转发世界事件。 */

/* 可选：替换世界事件出口。NULL 恢复“直接转发给 scene”。 */
void my_camera_view_set_event_fn(my_camera_view* self,
                                 my_camera_view_event_fn fn, void* userdata);
```

`my_camera_view` 是 `my_ui_widget` 派生类型，所以：

- 有像素矩形 `rect` 和锚点 `ax/ay`；
- 用 `my_ui_widget_set_rect` / `my_ui_widget_set_anchor` 布局；
- 用 `my_ui_update` 在 resize/全屏后同步；
- 自己 `alpha=0`、`pickable=1`、`z=-1000`：不画自己，但负责接住指针。

### 5.1 默认全屏

```c
my_camera_view* view = my_camera_view_new_fullscreen(ui, cam, world);
```

`fullscreen=1` 时忽略 rect，每帧 `my_ui_update` 按窗口像素尺寸重算。
窗口 resize/全屏后，view 自动铺满。

### 5.2 分屏

```c
my_camera* left_cam  = my_camera_new("left");
my_camera* right_cam = my_camera_new("right");
my_camera_set_position(left_cam, 4.0, 4.8);
my_camera_set_position(right_cam, 8.0, 4.8);

my_camera_view* left = my_camera_view_new(
    ui, left_cam, world, 0.0, 0.0, 400.0, 600.0);
my_camera_view* right = my_camera_view_new(
    ui, right_cam, world, 400.0, 0.0, 400.0, 600.0);
```

- `x/y` 默认相对左上角；`w/h` 是像素；
- 两个 view 可以看同一个 `world`，各自有相机；
- 绘制顺序就是调用顺序；命中顺序按 `world_z`（view 默认 `-1000`），
  后创建的同 z view 在重叠区域优先。

### 5.3 画中画 / 小地图

```c
my_camera_view* pip = my_camera_view_new(
    ui, minimap_cam, world, -12.0, -12.0, 180.0, 140.0);
my_camera_view_set_anchor(pip, 1.0, 1.0); /* 右下角，留 12px */
```

`my_camera_view_set_anchor` 会关闭 fullscreen；之后 `my_ui_update` 负责布局。

### 5.4 屏幕 <-> 世界

```c
void my_camera_view_pixel_to_world(my_camera_view* self, double px, double py,
                                   double* wx, double* wy);
void my_camera_view_world_to_pixel(my_camera_view* self, double wx, double wy,
                                   double* px, double* py);
void my_camera_view_visible_rect(my_camera_view* self, double* x0, double* y0,
                                 double* x1, double* y1);
void my_camera_view_pixel_rect(my_camera_view* self, double* px, double* py,
                               double* pw, double* ph);
```

- `px/py` 是窗口左上角原点的像素；`wx/wy` 是米；
- `visible_rect` 返回当前可见世界的 AABB，旋转相机时是旋转矩形的外接框；
- 画网格、裁剪、鼠标拾取都用这些函数。

### 5.5 渲染

```c
int  my_camera_view_begin_render(my_camera_view* self, my_renderer* r, int clear);
int  my_camera_view_draw_scene(my_camera_view* self, my_renderer* r);
void my_camera_view_end_render(my_camera_view* self, my_renderer* r);
int  my_camera_view_draw(my_camera_view* self, my_renderer* r); /* 便捷版 */

/* 相机 pass 内画背景网格和世界坐标轴 */
void my_camera_view_draw_grid(my_camera_view* self, my_renderer* r,
                              double spacing, double red, double green,
                              double blue, double alpha);
void my_camera_view_draw_axes(my_camera_view* self, my_renderer* r);
```

网格的 `spacing` 会按可见范围自动倍增，避免缩放后线条数量爆炸；两个函数都
必须在 `begin_render` 之后、`end_render` 之前调用。

也可以直接用核心渲染器：

```c
int  my_renderer_begin_camera(my_renderer* self, my_camera* camera,
                              double px, double py, double pw, double ph,
                              int clear);
void my_renderer_end_camera(my_renderer* self);
int  my_renderer_draw_scene(my_renderer* self, my_scene* scene);
int  my_renderer_draw_camera(my_renderer* self, my_camera* camera,
                             my_scene* scene, double px, double py,
                             double pw, double ph);
int  my_renderer_draw_ui(my_renderer* self, my_game_obj* ui_root);
```

完整一帧：

```c
my_renderer_begin(r, 1);

for (i = 0; i < view_count; i++) {
    my_camera_view_begin_render(views[i], r, 1);
    if (show_grid) {
        draw_grid_for_view(r, views[i]);
    }
    my_camera_view_draw_scene(views[i], r);
    my_camera_view_end_render(views[i], r);
}

my_renderer_draw_ui(r, (my_game_obj*)main_ui);
my_renderer_draw_ui(r, (my_game_obj*)settings_ui); /* 可见时才画 */
my_renderer_end(r);
```

- 相机 pass 用 `glViewport + glScissor`，不会画到矩形外；
- `clear=1` 时先清空相机矩形；
- UI pass 恢复整窗口视口和 UI 投影，所以 UI 永远在相机区域上面；
- 相机 view 自己 `alpha=0`，UI pass 会跳过它，不会画出黑框。

---

## 6. 事件：屏幕和世界怎么分开

窗口派发器只认 UI 树：

```text
SDL 鼠标事件
  → my_window_pump：像素坐标，入窗口 dispatcher
  → 窗口 UI 命中：HUD 按钮 / 面板 / my_camera_view
```

- 如果命中的是普通 UI 控件：事件走 UI，世界完全收不到；
- 如果命中的是 `my_camera_view`：
  1. view 用 `px/py` 和相机做像素→世界换算；
  2. 复制事件，把 `wx/wy` 改成世界坐标；
  3. 调 `my_scene_dispatch`，由 scene 自己的 dispatcher 做世界命中、
     捕获、目标、冒泡；
  4. view 对指针事件返回 `MY_EV_CONSUMED`，所以窗口 UI 不会再处理。

这样：

- 设置菜单打开时，菜单在 `z=2000`，盖住相机 view，点击不会穿透到世界；
- 鼠标在 HUD 按钮上，世界不会收到 hover/click；
- 鼠标在世界里，世界对象收到来自 scene 的 `ENTER/LEAVE/DOWN/UP/WHEEL`；
- 世界对象的 `focus` 是 per-scene 的，键盘事件在相机 view 获得窗口焦点后转发给 scene；
- 使用 `my_game` 时，view 的出口被换成场景栈路由器：事件从栈顶向下，
  additive 可以消费，modal 处停止；底层单场景时仍默认直接转发给 `scene`；
- 窗口失焦 / 指针离开窗口时，窗口 listener 会清掉 scene 的 hover/pressed，
  不会出现“拖拽卡死”。

### 6.1 点击世界对象的调试

```c
my_scene_dispatch(world, &ev);  /* ev.wx/wy 必须是世界坐标 */
```

不得将窗口事件的 `ev.wx/wy` 直接传给 scene：该坐标属于屏幕空间，不是世界坐标。
用 `my_camera_view_pixel_to_world` 转换。

---

## 7. 生命周期与引用

- `my_camera_view` 对 `camera` 和 `scene` 都是**强引用**：
  - 创建时 `get`，销毁时 `put`；
  - `my_camera_view_set_camera/scene` 也是先 get 新的、再 put 旧的。
- 因此：
  - 先 `my_scene_destroy(world)` 再销毁 view 是安全的（scene 的引用还在，
    view 仍能用，但世界子对象已经被销毁）；
  - 推荐顺序还是 **view → scene/camera**，语义最清楚。
- `my_camera_follow` 对 target 是强引用；换目标/清跟随/销毁相机会 `put`。
- `my_camera_view` 在窗口上注册了一个 `MY_EV_FOCUS_OUT` /
  `MY_EV_WINDOW_LEAVE` listener；销毁 view 时会摘掉。

---

## 8. 常见问题

### 8.1 世界对象不显示

检查：

1. 对象是不是挂在 `my_scene` 下，而不是 `my_window` 下？
2. 有没有创建 `my_camera_view`，并且它引用了这个 scene/camera？
3. 有没有在 `my_renderer_begin` 后调用相机 pass？
4. 相机中心/可见高度是否覆盖对象？

### 8.2 世界能看见但点不中

- 必须用 `my_camera_view` 做屏幕→世界换算，scene 的 dispatcher 只认世界坐标；
- 对象 `pickable` 必须是 1，`visible` 必须是 1；
- 检查 UI 是否盖在上面（UI z 更大时先命中 UI，这是预期行为）。

### 8.3 UI 跟着相机动

UI 不在相机 pass 里，只在 `my_renderer_draw_ui` 画。如果 UI 动了，通常是
误把 UI 挂到了 scene 下，或者把相机 pass 的 projection 留给了 UI。

### 8.4 相机区域是黑框

`my_camera_view` 自己是 `alpha=0` 的透明命中面；如果看到黑框，说明
`my_renderer_draw_ui` 之前没有正确 `end_camera`，或者相机 pass 没画 scene。

### 8.5 全屏后世界位置变了

这是预期行为：`view_height` 固定，16:9 时可见宽度从 12.8m 变成 17.07m，
横向看到更多世界。若希望世界布局随窗口变化，用
`my_camera_view_visible_rect` 重新布局，而不是依赖旧的固定宽度。

---

## 9. 自动测试覆盖

`--autotest` 里与相机相关的检查：

- 相机中心 ↔ 屏幕中心往返；
- `view_height` 控制可见米数；
- 缩放后的像素映射；
- 相机平移后仍能点中世界按钮；
- 相机移动时 UI 按钮位置不变；
- 旋转相机的像素/世界往返；
- 跟随吸附、死区、中心边界；
- 同一 scene 的第二个 camera view（独立矩形/相机）；
- 全屏后 camera view 覆盖整个窗口，世界按钮仍在可见矩形内。
