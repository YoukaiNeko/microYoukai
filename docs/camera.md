# 相机与相机显示区域

> Version: alpha5.0
> Status: alpha

相关头文件：

- [`core/my_camera.h`](../include/core/my_camera.h)
- [`game/my_camera_view.h`](../include/game/my_camera_view.h)
- [`core/my_scene.h`](../include/core/my_scene.h)

---

## 1. 分工

```text
my_camera        世界中的观察位置（米）
my_camera_view   像素 UI 中的显示矩形（my_ui_widget）
my_scene         拥有 camera + view
```

- `my_camera` 是 `my_game_obj`，有位置/旋转/可见高度；
- `my_camera_view` 是 UI 节点，负责像素矩形、像素<->世界换算、事件桥；
- `my_camera_view` 不自己绘制世界；渲染循环显式调用
  `my_camera_view_begin_render` + `my_renderer_draw_world` + `end_render`。

## 2. 创建

每个完整场景自动创建 camera + fullscreen view：

```c
my_scene* scene = my_scene_new(window, "level");
my_camera* camera = my_scene_camera(scene);
my_camera_view* view = my_scene_view(scene);
```

也可以手动创建：

```c
my_camera* camera = my_camera_new("camera");
my_camera_view* view = my_camera_view_new_fullscreen(
    my_scene_ui(scene), camera, my_scene_world(scene));
```

## 3. 相机属性

```c
void my_camera_set_position(my_camera*, double x, double y);
void my_camera_set_rotation(my_camera*, double degrees);
void my_camera_set_view_height(my_camera*, double metres);
void my_camera_zoom_by(my_camera*, double factor);
void my_camera_set_clear_color(my_camera*, r, g, b, a);
```

- 相机位置是可见区域中心，单位米；
- `view_height` 是可见高度；宽度由 view 的像素宽高比推导；
- 相机不依赖窗口，坐标换算只使用 world/view 坐标。

## 4. 跟随/死区/边界

```c
my_camera_follow(camera, player, 6.0);
my_camera_set_deadzone(camera, 1.5, 1.0);
my_camera_set_follow_offset(camera, 0.0, 0.5);
my_camera_set_bounds(camera, 0.0, 0.0, 12.8, 9.6);
my_camera_update(camera, dt);
```

- `follow_speed = 0` 立即吸附；
- 死区是相机中心附近的矩形；
- 边界限制的是相机中心，不是可见矩形；
- 应用在 active scene update 之后调用 camera update。

## 5. 坐标换算

```c
my_camera_view_pixel_to_world(view, px, py, &wx, &wy);
my_camera_view_world_to_pixel(view, wx, wy, &px, &py);
my_camera_view_visible_rect(view, &x0, &y0, &x1, &y1);
```

像素原点是窗口左上角，y 向下；世界原点是左下角，y 向上。

## 6. 像素矩形

`my_camera_view` 默认全屏：

```c
my_camera_view_new_fullscreen(ui, camera, world);
```

自定义矩形：

```c
my_camera_view_new(ui, camera, world, x, y, w, h);
my_camera_view_set_rect(view, x, y, w, h);
my_camera_view_set_anchor(view, ax, ay);
```

全屏 view 在窗口 resize 时自动铺满窗口。

## 7. 渲染

```c
my_camera_view_begin_render(view, renderer, clear);
my_camera_view_draw_grid(view, renderer, 1.0, 0.2, 0.2, 0.2, 1.0);
my_renderer_draw_world(renderer, &my_scene_world(scene)->base);
my_camera_view_end_render(view, renderer);
```

- `clear = 1` 用于最底层世界；
- additive 层使用 `clear = 0`；
- `begin_render` 设置 viewport/scissor/投影；
- `end_render` 恢复整窗口投影。

## 8. 多机位

同一个 camera 可以被多个 view 引用：

```c
my_camera_view* main = my_camera_view_new_fullscreen(ui, camera, world);
my_camera_view* minimap = my_camera_view_new(ui, camera, world,
                                             600, 20, 180, 120);
```

- 每个 view 自己保存像素矩形；
- 一个 view 拥有一份 camera/world 强引用；
- 多个 view 的命中按 UI z 排序；
- 相机跟随只更新一次，所有 view 共享。

## 9. 事件

view 是 UI 节点：

- 指针命中 view 后，view 把像素坐标换算成世界坐标；
- 调用 `event_fn`（stage 安装）或 `world_input` 派发器；
- 键盘/手柄事件默认转发到世界；
- ESC 等全局键仍可冒泡到窗口监听器。

## 10. 释放

- scene 拥有 camera；view 也持有 camera/world 强引用；
- scene 销毁时先销毁 UI 层（view 释放 camera/world 引用），再销毁 world/camera；
- 手动创建时确保 view 在 world/camera 之前销毁，或使用引用计数。
