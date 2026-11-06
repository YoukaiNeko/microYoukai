/* ===========================================================================
 * include/core/my_camera.h - my_camera：虚拟世界中的 2D 正交机位
 *
 * 继承：my_game_obj -> my_object（首成员，偏移 0）。
 *
 * 语义：
 *   - 相机位置是**可见区域的中心**，单位米；
 *   - base.rz 是相机滚转角，逆时针为正，单位度；
 *   - view_height 是可见高度（米），宽度由显示区域宽高比推导：
 *         view_width = view_height * pixel_width / pixel_height
 *     因此同一台相机用于 4:3 与 16:9 的 view 时，高度不变，横向可见范围
 *     变化；
 *   - view_height 越小表示拉近，越大表示拉远。
 *
 * 相机不属于窗口场景树：它是虚拟世界的机位，屏幕上的显示矩形由
 * my_camera_view（UI 控件）负责。一个相机可以被多个 view 同时显示。
 *
 * 坐标换算：
 *   世界 -> 相机局部（view）：以相机中心为原点、单位米、已反向旋转；
 *   再由 my_camera_view 按像素矩形映射到屏幕。相机不依赖窗口，因此
 *   world_to_view 与 view_to_world 不需要窗口参数。
 *
 * 跟随：
 *   - target 是强引用；相机存在期间，目标不会被释放；
 *   - follow_speed 是平滑速度，0 = 立即吸附；
 *   - deadzone_w/h 是中心死区（米），目标在死区内时相机不动；
 *   - 边界表示**相机中心边界**，并非可见矩形边界；因此与 view 的宽高比
 *     无关，多机位共享同一台相机时行为一致。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_CAMERA_H
#define MICRO_YOUKAI_MY_CAMERA_H

#include "my_game_obj.h"

#define MY_CAMERA_MAGIC 0x4D594341u /* 'MYCA' */
#define MY_CAMERA_DEFAULT_VIEW_HEIGHT 9.6
#define MY_CAMERA_MIN_VIEW_HEIGHT 0.05
#define MY_CAMERA_MAX_VIEW_HEIGHT 10000.0

typedef struct my_camera my_camera;

struct my_camera {
    my_game_obj base;               /* R1：位置/旋转/世界矩阵 */

    double view_height;             /* 可见高度（米），默认 9.6 */

    double clear_r;                 /* 相机区域清屏色 */
    double clear_g;
    double clear_b;
    double clear_a;

    my_game_obj* target;            /* 强引用；NULL = 不跟随 */
    double follow_speed;            /* 0 = 立即吸附；否则指数平滑 */
    double follow_offset_x;         /* 目标中心偏移（米） */
    double follow_offset_y;

    double deadzone_w;              /* 中心死区（米） */
    double deadzone_h;

    int bounds_enabled;
    double bounds_x0;
    double bounds_y0;
    double bounds_x1;
    double bounds_y1;

    uint32_t magic;
};

_Static_assert(offsetof(my_camera, base) == 0,
               "my_camera: base must be the first member");

/* ==========================================================================
 * 生命周期
 * ========================================================================== */
my_camera* my_camera_new(const char* name);
void my_camera_destroy(my_camera* self);
int my_camera_valid(const my_camera* self);

/* 强引用，供 my_camera_view 等长期持有 */
void my_camera_get(my_camera* self);
void my_camera_put(my_camera* self);

/* ==========================================================================
 * 机位属性
 * ========================================================================== */
/* 位置/旋转是相对父节点的局部值；相机通常没有父节点，此时就是世界值。
 * 跟随/边界用的是世界坐标，内部会换算。 */
void my_camera_set_position(my_camera* self, double x, double y);
void my_camera_set_rotation(my_camera* self, double degrees);
void my_camera_set_view_height(my_camera* self, double metres);
double my_camera_view_height(const my_camera* self);

/* 按比例缩放可见高度：factor > 1 拉近，factor < 1 拉远 */
void my_camera_zoom_by(my_camera* self, double factor);

void my_camera_set_clear_color(my_camera* self, double r, double g, double b,
                               double a);

/* ==========================================================================
 * 世界 <-> 相机局部（view）坐标
 *   view 坐标以相机中心为原点，单位米，已经反向旋转；y 向上。
 * ========================================================================== */
void my_camera_view_matrix(my_camera* self, my_mat2x3* out);
void my_camera_world_to_view(my_camera* self, double wx, double wy,
                             double* vx, double* vy);
void my_camera_view_to_world(my_camera* self, double vx, double vy,
                             double* wx, double* wy);

/* 相机中心的世界坐标/角度（不经过 view 的宽高比） */
double my_camera_world_x(my_camera* self);
double my_camera_world_y(my_camera* self);
double my_camera_world_rotation(my_camera* self);

/* ==========================================================================
 * 跟随 / 死区 / 中心边界
 * ========================================================================== */
void my_camera_follow(my_camera* self, my_game_obj* target, double speed);
void my_camera_clear_follow(my_camera* self);
void my_camera_set_follow_offset(my_camera* self, double x, double y);
void my_camera_set_deadzone(my_camera* self, double width, double height);

void my_camera_set_bounds(my_camera* self, double x0, double y0,
                          double x1, double y1);
void my_camera_clear_bounds(my_camera* self);

/* 每帧调用：跟随目标、平滑、死区、中心边界；不负责 view 布局 */
void my_camera_update(my_camera* self, double dt);

#endif /* MICRO_YOUKAI_MY_CAMERA_H */
