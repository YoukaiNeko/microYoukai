/* ===========================================================================
 * include/game/my_camera_view.h —— 相机在屏幕上的显示矩形（UI 控件）
 *
 * 关系：
 *   my_scene       虚拟世界（共享）
 *   my_camera      世界里的机位（位置/旋转/可见高度）
 *   my_camera_view 窗口里的 UI 矩形，引用 camera + scene，负责：
 *                    - 像素矩形/锚点布局；
 *                    - 屏幕像素 <-> 世界坐标；
 *                    - 把指针事件转发给 scene 的派发器；
 *                    - 渲染时设置 viewport/scissor。
 *
 * 窗口树里只有 UI 和 camera_view，世界对象不在窗口下面：
 *
 *   window
 *   └─ my_ui
 *       ├─ my_camera_view  (z = -1000，默认全屏，alpha=0 只负责显示/命中)
 *       ├─ HUD 面板/文字/按钮 ...
 *       └─ 设置菜单 ...
 *
 * 相机区域永远在普通 UI 下面；点击一个像素时，窗口派发器先按 UI 的 z 序
 * 命中，命中 camera_view 才把事件换算成世界坐标转发给 scene。这样 UI 菜单
 * 盖住世界时，世界不会误收点击。
 *
 * 多个 camera_view 可以引用同一台相机和同一个 scene，实现分屏/小地图。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_CAMERA_VIEW_H
#define MICRO_YOUKAI_MY_CAMERA_VIEW_H

#include "core/my_camera.h"
#include "core/my_scene.h"
#include "game/my_ui.h"

#define MY_CAMERA_VIEW_MAGIC 0x4D594356u /* 'MYCV' */

typedef struct my_camera_view my_camera_view;
typedef struct my_renderer my_renderer;

struct my_camera_view {
    my_ui_widget base;              /* R1：像素矩形 + UI 命中 */
    my_camera* camera;              /* 强引用 */
    my_scene* scene;                /* 强引用 */
    my_listener* window_listener;   /* 窗口失焦/离开时清理 scene 的指针状态 */
    int fullscreen;                 /* 1 = 跟随窗口像素尺寸 */

    /* 每帧 sync 出来的屏幕像素矩形（左上原点） */
    double px, py, pw, ph;
    uint32_t magic;
};

/* 自定义像素矩形；x/y 是相对锚点的偏移，w/h 是像素尺寸 */
my_camera_view* my_camera_view_new(my_ui* ui, my_camera* camera,
                                   my_scene* scene,
                                   double x, double y, double w, double h);

/* 默认占满窗口；resize/全屏后自动跟随 */
my_camera_view* my_camera_view_new_fullscreen(my_ui* ui, my_camera* camera,
                                               my_scene* scene);

void my_camera_view_destroy(my_camera_view* self);
int my_camera_view_valid(const my_camera_view* self);

my_camera* my_camera_view_camera(my_camera_view* self);
my_scene* my_camera_view_scene(my_camera_view* self);
void my_camera_view_set_camera(my_camera_view* self, my_camera* camera);
void my_camera_view_set_scene(my_camera_view* self, my_scene* scene);

/* 布局：set_rect 会关闭 fullscreen；set_fullscreen 会忽略 rect */
void my_camera_view_set_rect(my_camera_view* self, double x, double y,
                             double w, double h);
void my_camera_view_set_anchor(my_camera_view* self, double ax, double ay);
void my_camera_view_set_fullscreen(my_camera_view* self, int on);
void my_camera_view_refresh(my_camera_view* self);

void my_camera_view_pixel_rect(my_camera_view* self, double* px, double* py,
                               double* pw, double* ph);

/* 屏幕像素（左上原点）<-> 世界（米） */
void my_camera_view_pixel_to_world(my_camera_view* self, double px, double py,
                                   double* wx, double* wy);
void my_camera_view_world_to_pixel(my_camera_view* self, double wx, double wy,
                                   double* px, double* py);

/* 当前可见世界的 AABB（用于画网格/裁剪） */
void my_camera_view_visible_rect(my_camera_view* self, double* x0, double* y0,
                                 double* x1, double* y1);

/* 在相机 pass 内画米制网格/坐标轴（必须在 begin_render 之后调用）。
 * spacing 会自动倍增，保证可见范围不超过约 48 条线。 */
void my_camera_view_draw_grid(my_camera_view* self, my_renderer* renderer,
                              double spacing, double r, double g, double b,
                              double a);
void my_camera_view_draw_axes(my_camera_view* self, my_renderer* renderer);

/* 渲染便捷包装；也可以直接用 renderer 的 begin_camera/draw_scene/end_camera */
int my_camera_view_begin_render(my_camera_view* self, my_renderer* renderer,
                                int clear);
int my_camera_view_draw_scene(my_camera_view* self, my_renderer* renderer);
void my_camera_view_end_render(my_camera_view* self, my_renderer* renderer);
int my_camera_view_draw(my_camera_view* self, my_renderer* renderer);

#endif /* MICRO_YOUKAI_MY_CAMERA_VIEW_H */
