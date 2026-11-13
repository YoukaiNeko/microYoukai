/* ===========================================================================
 * include/game/my_camera_view.h - 相机在像素 UI 中的显示区域
 *
 * my_camera_view 是 my_ui_widget（像素矩形、z、命中测试），引用：
 *   - my_camera*      强引用，决定世界可见范围；
 *   - my_world*       强引用，决定绘制哪个世界；
 *   - my_dispatcher*  弱引用，默认把世界事件转给该世界的派发器。
 *
 * 它不自己渲染世界；my_stage / 应用在相机 pass 中显式调用 draw_world。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_CAMERA_VIEW_H
#define MICRO_YOUKAI_MY_CAMERA_VIEW_H

#include "core/my_camera.h"
#include "core/my_scene.h"
#include "game/my_ui.h"

#define MY_CAMERA_VIEW_MAGIC 0x4D594356u /* 'MYCV' */

typedef struct my_camera_view my_camera_view;
typedef struct my_renderer my_renderer;

typedef int (*my_camera_view_event_fn)(my_camera_view* self, my_event* ev,
                                        void* userdata);

struct my_camera_view {
    my_ui_widget base;              /* R1：像素矩形与 UI 命中 */
    my_camera* camera;              /* 强引用 */
    my_world* world;                /* 强引用，可为 NULL */
    my_dispatcher* world_input;     /* 弱引用，可为 NULL */
    my_listener* window_listener;
    my_camera_view_event_fn event_fn;
    void* event_userdata;
    int fullscreen;
    uint32_t magic;
};

my_camera_view* my_camera_view_new(my_ui* ui, my_camera* camera,
                                   my_world* world,
                                   double x, double y, double w, double h);
my_camera_view* my_camera_view_new_fullscreen(my_ui* ui, my_camera* camera,
                                               my_world* world);
void my_camera_view_destroy(my_camera_view* self);
int my_camera_view_valid(const my_camera_view* self);

my_camera* my_camera_view_camera(my_camera_view* self);
my_world* my_camera_view_world(my_camera_view* self);
void my_camera_view_set_camera(my_camera_view* self, my_camera* camera);
void my_camera_view_set_world(my_camera_view* self, my_world* world);
void my_camera_view_set_world_input(my_camera_view* self,
                                    my_dispatcher* dispatcher);
void my_camera_view_set_event_fn(my_camera_view* self,
                                 my_camera_view_event_fn fn, void* userdata);
my_camera_view_event_fn my_camera_view_get_event_fn(const my_camera_view* self);

void my_camera_view_set_rect(my_camera_view* self, double x, double y,
                             double w, double h);
void my_camera_view_set_anchor(my_camera_view* self, double ax, double ay);
void my_camera_view_set_fullscreen(my_camera_view* self, int on);
void my_camera_view_refresh(my_camera_view* self);
void my_camera_view_pixel_rect(my_camera_view* self, double* px, double* py,
                               double* pw, double* ph);

void my_camera_view_pixel_to_world(my_camera_view* self, double px, double py,
                                   double* wx, double* wy);
void my_camera_view_world_to_pixel(my_camera_view* self, double wx, double wy,
                                   double* px, double* py);
void my_camera_view_visible_rect(my_camera_view* self, double* x0, double* y0,
                                 double* x1, double* y1);

void my_camera_view_draw_grid(my_camera_view* self, my_renderer* renderer,
                              double spacing, double r, double g, double b,
                              double a);
void my_camera_view_draw_axes(my_camera_view* self, my_renderer* renderer);

int  my_camera_view_begin_render(my_camera_view* self, my_renderer* renderer,
                                 int clear);
int  my_camera_view_draw_world(my_camera_view* self, my_renderer* renderer);
void my_camera_view_end_render(my_camera_view* self, my_renderer* renderer);
int  my_camera_view_draw(my_camera_view* self, my_renderer* renderer);

#endif /* MICRO_YOUKAI_MY_CAMERA_VIEW_H */
