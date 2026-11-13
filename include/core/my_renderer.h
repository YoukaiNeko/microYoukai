/* ===========================================================================
 * include/core/my_renderer.h - OpenGL 1.4+ 渲染器
 *
 * 世界 pass：my_game_obj 树，米制，按 world_z 排序；
 * UI pass  ：my_ui_node 树，像素矩形，按 world_z 排序。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_RENDERER_H
#define MICRO_YOUKAI_MY_RENDERER_H

#include "my_ui_node.h"
#include "my_window.h"

typedef struct my_renderer my_renderer;
typedef struct my_camera my_camera;

my_renderer* my_renderer_new(my_window* window);
void my_renderer_free(my_renderer* self);

int  my_renderer_begin(my_renderer* self, int clear);
void my_renderer_end(my_renderer* self);

int my_renderer_draw_tree(my_renderer* self, my_game_obj* root);
int my_renderer_draw_children(my_renderer* self, my_game_obj* root);

/* 相机 pass：把世界画到一个像素矩形里 */
int  my_renderer_begin_camera(my_renderer* self, my_camera* camera,
                              double px, double py, double pw, double ph,
                              int clear);
void my_renderer_end_camera(my_renderer* self);
int  my_renderer_draw_world(my_renderer* self, my_game_obj* world);
int  my_renderer_draw_camera(my_renderer* self, my_camera* camera,
                             my_game_obj* world, double px, double py,
                             double pw, double ph);

/* 像素 UI pass：绘制 UI 树中所有可见、非透明节点。 */
int  my_renderer_draw_ui(my_renderer* self, my_ui_node* root);

void my_renderer_draw_object(my_renderer* self, my_game_obj* obj);
void my_renderer_draw_lines(my_renderer* self, const double* points, int count,
                            double r, double g, double b, double a);

int my_renderer_screenshot(my_renderer* self, const char* path);
int my_renderer_object_count(const my_renderer* self);
int my_renderer_draw_calls(const my_renderer* self);
const char* my_renderer_gl_version(const my_renderer* self);
const char* my_renderer_gl_renderer(const my_renderer* self);

#endif /* MICRO_YOUKAI_MY_RENDERER_H */
