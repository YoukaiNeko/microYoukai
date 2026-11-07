/* ===========================================================================
 * include/my_renderer.h —— OpenGL 2.0+ 渲染器
 *
 * 职责：
 *   - 创建/销毁 GLSL 程序、1x1 白纹理、顶点属性状态；
 *   - 遍历场景树，收集可见对象，按 world_z 稳定排序后按连续纹理段合批；
 *   - 相机 pass 内按世界包围圆裁剪屏幕外对象；
 *   - 提供调试线段（网格/坐标轴）绘制。
 *
 * 依赖：
 *   - 当前 GL 上下文必须至少是 OpenGL 2.0（GLSL 1.10）；
 *     只有 1.1（微软 GDI Generic）时 my_renderer_new 返回 NULL，
 *     SDL_GetError() 里是"缺少显卡驱动"的说明。
 *   - 所有 GL 2.0 入口点通过 SDL_GL_GetProcAddress 加载，不依赖 GLEW。
 *
 * 坐标：顶点在局部空间（米），着色器用 u_proj * u_world 送到 NDC；
 *       u_proj 由窗口的视口宽高（米）生成，y 向上、原点左下。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_RENDERER_H
#define MICRO_YOUKAI_MY_RENDERER_H

#include "my_window.h"

typedef struct my_renderer my_renderer;
typedef struct my_camera my_camera;
typedef struct my_scene my_scene;

/* 创建渲染器：要求窗口有效、GL 上下文已 current、GL >= 2.0 */
my_renderer* my_renderer_new(my_window* window);
void my_renderer_free(my_renderer* self);

/* 一帧：begin 设置视口/投影/混合状态，end 解绑程序 */
int  my_renderer_begin(my_renderer* self, int clear);
void my_renderer_end(my_renderer* self);

/* 遍历绘制：draw_children 不画 root 自己（窗口/场景当根时用它）。
 * 返回实际进入批次的对象数；批次数由 my_renderer_draw_calls 查询。 */
int my_renderer_draw_tree(my_renderer* self, my_game_obj* root);
int my_renderer_draw_children(my_renderer* self, my_game_obj* root);

/* --------------------------------------------------------------------------
 * 相机 pass：把虚拟世界画到一个像素矩形里
 *
 *   begin_camera(renderer, camera, px, py, pw, ph, clear)
 *       - px/py 是窗口左上角原点的像素坐标；
 *       - 设置 glViewport + glScissor，投影用 camera->view_height 和
 *         矩形宽高比；clear != 0 时先清空这个矩形；
 *       - 之后可以 draw_lines / draw_children(scene)。
 *   end_camera()
 *       - 恢复整窗口视口、关闭 scissor、切回 UI 投影和 identity view。
 *
 * draw_camera 是 begin + draw_scene + end 的便捷版本。
 * UI 永远在相机 pass 之后画（my_renderer_draw_ui），所以菜单可以盖住世界。
 * -------------------------------------------------------------------------- */
int  my_renderer_begin_camera(my_renderer* self, my_camera* camera,
                              double px, double py, double pw, double ph,
                              int clear);
void my_renderer_end_camera(my_renderer* self);
int  my_renderer_draw_scene(my_renderer* self, my_scene* scene);
int  my_renderer_draw_camera(my_renderer* self, my_camera* camera,
                             my_scene* scene, double px, double py,
                             double pw, double ph);
int  my_renderer_draw_ui(my_renderer* self, my_game_obj* ui_root);

/* 立即画一个对象（不排序），供特殊用途 */
void my_renderer_draw_object(my_renderer* self, my_game_obj* obj);

/* 调试线段：points 是 count 个世界坐标 (x,y)，用 GL_LINES 画 */
void my_renderer_draw_lines(my_renderer* self, const double* points, int count,
                            double r, double g, double b, double a);

/* 把当前后缓冲保存为 PNG（窗口像素尺寸）。要在 present 之前调用，
 * 失败返回负 errno（原因在 SDL_GetError()）。 */
int my_renderer_screenshot(my_renderer* self, const char* path);

/* 统计与信息 */
int my_renderer_object_count(const my_renderer* self);
int my_renderer_draw_calls(const my_renderer* self);
const char* my_renderer_gl_version(const my_renderer* self);
const char* my_renderer_gl_renderer(const my_renderer* self);

#endif /* MICRO_YOUKAI_MY_RENDERER_H */
