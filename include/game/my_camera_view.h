/* ===========================================================================
 * include/game/my_camera_view.h - 相机在屏幕上的显示矩形（UI 控件）
 *
 * 对象关系：
 *   my_scene       虚拟世界；可以被多个显示区域共享。
 *   my_camera      世界中的观察位置，包含位置、旋转与可见高度。
 *   my_camera_view 屏幕上的像素矩形，引用 camera 与 scene，并负责：
 *                    - 像素矩形与锚点布局；
 *                    - 屏幕像素坐标与世界坐标互转；
 *                    - 将指针事件转换为世界事件后交给场景栈；
 *                    - 渲染时设置 viewport 与 scissor。
 *
 * 窗口树只包含 UI 与相机显示区域，世界对象不在窗口树下：
 *
 *   window
 *   +- my_ui
 *       +- my_camera_view  (z = -1000，默认全屏，alpha = 0，仅用于显示与命中)
 *       +- HUD 面板、文字、按钮
 *       +- 菜单
 *
 * 相机显示区域位于普通 UI 下方。指针命中时，窗口派发器按 UI 的 z 序选择
 * 目标；只有命中 camera_view 时，事件才会转换为世界坐标并进入场景栈。
 * 因此 UI 覆盖世界区域时，世界对象不会收到指针事件。
 *
 * 多个 camera_view 可以引用同一台相机和同一个场景，实现分屏或小地图。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_CAMERA_VIEW_H
#define MICRO_YOUKAI_MY_CAMERA_VIEW_H

#include "core/my_camera.h"
#include "core/my_scene.h"
#include "game/my_ui.h"

#define MY_CAMERA_VIEW_MAGIC 0x4D594356u /* 'MYCV' */

typedef struct my_camera_view my_camera_view;
typedef struct my_renderer my_renderer;

/* 可替换的世界事件出口。
 *
 * 未设置时，camera_view 将世界事件直接转发给 view->scene，适用于单场景。
 * my_game 会安装自己的出口，将同一个世界坐标事件按场景栈从顶向下派发，
 * 从而实现 modal 输入屏障。
 *
 * 指针事件在进入回调前已完成屏幕像素到世界坐标的转换；MOUSE_ENTER 会转换为
 * MOUSE_MOVE。返回值遵循 my_event 的 MY_EV_CONSUMED / MY_EV_CONTINUE 约定。
 */
typedef int (*my_camera_view_event_fn)(my_camera_view* self, my_event* ev,
                                        void* userdata);

struct my_camera_view {
    my_ui_widget base;              /* R1：像素矩形与 UI 命中 */
    my_camera* camera;              /* 强引用 */
    my_scene* scene;                /* 强引用，可为 NULL */
    my_listener* window_listener;   /* 窗口失焦或离开时清理场景指针状态 */
    my_camera_view_event_fn event_fn; /* 可为 NULL；NULL 表示直接转发给 scene */
    void* event_userdata;
    int fullscreen;                 /* 非零表示跟随窗口像素尺寸 */

    /* 每帧同步得到的屏幕像素矩形，原点为左上角。 */
    double px, py, pw, ph;
    uint32_t magic;
};

/* 创建自定义像素矩形。x/y 为相对锚点的偏移，w/h 为像素尺寸。 */
my_camera_view* my_camera_view_new(my_ui* ui, my_camera* camera,
                                   my_scene* scene,
                                   double x, double y, double w, double h);

/* 创建全屏显示区域，并随窗口 resize 或全屏切换自动调整。 */
my_camera_view* my_camera_view_new_fullscreen(my_ui* ui, my_camera* camera,
                                               my_scene* scene);

void my_camera_view_destroy(my_camera_view* self);
int my_camera_view_valid(const my_camera_view* self);

my_camera* my_camera_view_camera(my_camera_view* self);
my_scene* my_camera_view_scene(my_camera_view* self);
void my_camera_view_set_camera(my_camera_view* self, my_camera* camera);

/* 传入 NULL 清除场景引用。清除后该 view 不渲染世界，也不转发世界事件，
 * 直到重新绑定有效场景。 */
void my_camera_view_set_scene(my_camera_view* self, my_scene* scene);

/* 替换或恢复世界事件出口。fn 为 NULL 时恢复默认行为。
 * 仅保存 userdata 指针，不接管其生命周期。 */
void my_camera_view_set_event_fn(my_camera_view* self,
                                 my_camera_view_event_fn fn, void* userdata);
my_camera_view_event_fn my_camera_view_get_event_fn(const my_camera_view* self);

/* 布局：set_rect 会关闭 fullscreen；set_fullscreen 会忽略 rect。 */
void my_camera_view_set_rect(my_camera_view* self, double x, double y,
                             double w, double h);
void my_camera_view_set_anchor(my_camera_view* self, double ax, double ay);
void my_camera_view_set_fullscreen(my_camera_view* self, int on);
void my_camera_view_refresh(my_camera_view* self);

void my_camera_view_pixel_rect(my_camera_view* self, double* px, double* py,
                               double* pw, double* ph);

/* 屏幕像素（左上原点）与世界坐标（米）互转。 */
void my_camera_view_pixel_to_world(my_camera_view* self, double px, double py,
                                   double* wx, double* wy);
void my_camera_view_world_to_pixel(my_camera_view* self, double wx, double wy,
                                   double* px, double* py);

/* 当前可见世界范围的轴对齐包围盒，用于网格或裁剪。 */
void my_camera_view_visible_rect(my_camera_view* self, double* x0, double* y0,
                                 double* x1, double* y1);

/* 在相机 pass 内绘制米制网格。spacing 会自动倍增，使可见范围不超过约
 * 48 条线。必须在 begin_render 之后调用。 */
void my_camera_view_draw_grid(my_camera_view* self, my_renderer* renderer,
                              double spacing, double r, double g, double b,
                              double a);
void my_camera_view_draw_axes(my_camera_view* self, my_renderer* renderer);

/* 相机 pass 的便捷包装。也可以直接使用 renderer 的 begin_camera、
 * draw_scene 与 end_camera。 */
int my_camera_view_begin_render(my_camera_view* self, my_renderer* renderer,
                                int clear);
int my_camera_view_draw_scene(my_camera_view* self, my_renderer* renderer);
void my_camera_view_end_render(my_camera_view* self, my_renderer* renderer);
int my_camera_view_draw(my_camera_view* self, my_renderer* renderer);

#endif /* MICRO_YOUKAI_MY_CAMERA_VIEW_H */
