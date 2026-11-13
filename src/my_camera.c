/* ===========================================================================
 * src/my_camera.c - 2D 正交机位：位置、旋转、可见高度、跟随
 *
 * 相机不知道窗口，也不持有显示矩形；像素映射在 my_camera_view 里做。
 * =========================================================================== */
#include "core/my_camera.h"

#include "core/my_event.h"

#include <math.h>
#include <stdlib.h>

#define MY_PI 3.14159265358979323846
#define MY_RAD2DEG (180.0 / MY_PI)

static double clamp_value(double value, double lo, double hi) {
    if (value < lo) return lo;
    if (value > hi) return hi;
    return value;
}

static void camera_put_target(my_camera* self) {
    if (self->target != NULL) {
        my_object_put(&self->target->base);
        self->target = NULL;
    }
}

static void camera_release(my_object* self) {
    my_camera* camera = MY_CONTAINER_OF(self, my_camera, base.base);

    camera_put_target(camera);
    my_event_object_cleanup(self);
    my_object_free(self);
}

static const my_object_type g_camera_type = {
    "my_camera", camera_release
};

static const my_game_obj_ops g_camera_ops = {
    &g_camera_type,
    NULL,               /* init */
    NULL,               /* flush */
    NULL,               /* render */
    NULL                /* event */
};

int my_camera_valid(const my_camera* self) {
    return self != NULL && self->magic == MY_CAMERA_MAGIC;
}

my_camera* my_camera_new(const char* name) {
    my_camera* self;

    self = (my_camera*)calloc(1, sizeof(*self));
    if (self == NULL) {
        return NULL;
    }
    if (my_game_obj_init(&self->base, &g_camera_ops, name, 0.0, 0.0) != MY_OK) {
        free(self);
        return NULL;
    }

    self->view_height = MY_CAMERA_DEFAULT_VIEW_HEIGHT;
    self->clear_r = 0.07;
    self->clear_g = 0.08;
    self->clear_b = 0.10;
    self->clear_a = 1.0;
    self->follow_speed = 0.0;
    self->follow_offset_x = 0.0;
    self->follow_offset_y = 0.0;
    self->deadzone_w = 0.0;
    self->deadzone_h = 0.0;
    self->bounds_enabled = 0;
    self->target = NULL;
    self->magic = MY_CAMERA_MAGIC;

    /* 相机不是可见矩形，也不参与窗口/场景的绘制和点击 */
    my_game_obj_set_visible(&self->base, 0);
    my_game_obj_set_pickable(&self->base, 0);
    my_game_obj_set_color(&self->base, 0.0, 0.0, 0.0, 0.0);
    return self;
}

void my_camera_destroy(my_camera* self) {
    if (my_camera_valid(self)) {
        my_object_destroy(&self->base.base);
    }
}

void my_camera_get(my_camera* self) {
    if (my_camera_valid(self)) {
        my_object_get(&self->base.base);
    }
}

void my_camera_put(my_camera* self) {
    if (my_camera_valid(self)) {
        my_object_put(&self->base.base);
    }
}

/* --------------------------------------------------------------------------
 * 机位属性
 * -------------------------------------------------------------------------- */
void my_camera_set_position(my_camera* self, double x, double y) {
    if (my_camera_valid(self)) {
        my_game_obj_set_position(&self->base, x, y);
    }
}

void my_camera_set_rotation(my_camera* self, double degrees) {
    if (my_camera_valid(self)) {
        my_game_obj_set_rotation(&self->base, degrees);
    }
}

void my_camera_set_view_height(my_camera* self, double metres) {
    if (!my_camera_valid(self)) {
        return;
    }
    self->view_height = clamp_value(metres, MY_CAMERA_MIN_VIEW_HEIGHT,
                                    MY_CAMERA_MAX_VIEW_HEIGHT);
}

double my_camera_view_height(const my_camera* self) {
    return my_camera_valid(self) ? self->view_height : 0.0;
}

void my_camera_zoom_by(my_camera* self, double factor) {
    if (!my_camera_valid(self) || factor <= 0.0) {
        return;
    }
    my_camera_set_view_height(self, self->view_height / factor);
}

void my_camera_set_clear_color(my_camera* self, double r, double g, double b,
                               double a) {
    if (!my_camera_valid(self)) {
        return;
    }
    self->clear_r = clamp_value(r, 0.0, 1.0);
    self->clear_g = clamp_value(g, 0.0, 1.0);
    self->clear_b = clamp_value(b, 0.0, 1.0);
    self->clear_a = clamp_value(a, 0.0, 1.0);
}

/* --------------------------------------------------------------------------
 * 世界 <-> 相机局部
 * -------------------------------------------------------------------------- */
static double camera_angle_rad(my_camera* self) {
    my_mat2x3 world;

    my_game_obj_world_matrix(&self->base, &world);
    return atan2(world.b, world.a);
}

void my_camera_view_matrix(my_camera* self, my_mat2x3* out) {
    my_mat2x3 world;
    double angle;
    double c;
    double s;

    if (!my_camera_valid(self) || out == NULL) {
        if (out != NULL) {
            out->a = 1.0; out->b = 0.0;
            out->c = 0.0; out->d = 1.0;
            out->e = 0.0; out->f = 0.0;
        }
        return;
    }

    my_game_obj_world_matrix(&self->base, &world);
    angle = atan2(world.b, world.a);
    c = cos(angle);
    s = sin(angle);

    /* view = R(-angle) * T(-center)，只保留旋转和平移；
     * 可见高度由投影矩阵控制，不把相机父节点的缩放叠进来。 */
    out->a = c;
    out->b = -s;
    out->c = s;
    out->d = c;
    out->e = -(c * world.e + s * world.f);
    out->f = -(-s * world.e + c * world.f);
}

void my_camera_world_to_view(my_camera* self, double wx, double wy,
                             double* vx, double* vy) {
    my_mat2x3 world;
    double angle;
    double c;
    double s;
    double dx;
    double dy;

    if (!my_camera_valid(self)) {
        if (vx != NULL) *vx = 0.0;
        if (vy != NULL) *vy = 0.0;
        return;
    }
    my_game_obj_world_matrix(&self->base, &world);
    angle = atan2(world.b, world.a);
    c = cos(angle);
    s = sin(angle);
    dx = wx - world.e;
    dy = wy - world.f;

    if (vx != NULL) {
        *vx = c * dx + s * dy;
    }
    if (vy != NULL) {
        *vy = -s * dx + c * dy;
    }
}

void my_camera_view_to_world(my_camera* self, double vx, double vy,
                             double* wx, double* wy) {
    my_mat2x3 world;
    double angle;
    double c;
    double s;

    if (!my_camera_valid(self)) {
        if (wx != NULL) *wx = 0.0;
        if (wy != NULL) *wy = 0.0;
        return;
    }
    my_game_obj_world_matrix(&self->base, &world);
    angle = atan2(world.b, world.a);
    c = cos(angle);
    s = sin(angle);

    if (wx != NULL) {
        *wx = world.e + c * vx - s * vy;
    }
    if (wy != NULL) {
        *wy = world.f + s * vx + c * vy;
    }
}

double my_camera_world_x(my_camera* self) {
    return my_camera_valid(self) ? my_game_obj_world_x(&self->base) : 0.0;
}

double my_camera_world_y(my_camera* self) {
    return my_camera_valid(self) ? my_game_obj_world_y(&self->base) : 0.0;
}

double my_camera_world_rotation(my_camera* self) {
    return my_camera_valid(self)
               ? camera_angle_rad(self) * MY_RAD2DEG
               : 0.0;
}

/* --------------------------------------------------------------------------
 * 跟随 / 死区 / 中心边界
 * -------------------------------------------------------------------------- */
void my_camera_follow(my_camera* self, my_game_obj* target, double speed) {
    if (!my_camera_valid(self)) {
        return;
    }
    if (target == &self->base) {
        return;
    }
    if (target != NULL && my_game_obj_valid(target)) {
        my_object_get(&target->base);
    } else {
        target = NULL;
    }
    camera_put_target(self);
    self->target = target;
    self->follow_speed = speed > 0.0 ? speed : 0.0;
}

void my_camera_clear_follow(my_camera* self) {
    if (!my_camera_valid(self)) {
        return;
    }
    camera_put_target(self);
    self->follow_speed = 0.0;
}

void my_camera_set_follow_offset(my_camera* self, double x, double y) {
    if (!my_camera_valid(self)) {
        return;
    }
    self->follow_offset_x = x;
    self->follow_offset_y = y;
}

void my_camera_set_deadzone(my_camera* self, double width, double height) {
    if (!my_camera_valid(self)) {
        return;
    }
    self->deadzone_w = width > 0.0 ? width : 0.0;
    self->deadzone_h = height > 0.0 ? height : 0.0;
}

void my_camera_set_bounds(my_camera* self, double x0, double y0,
                          double x1, double y1) {
    if (!my_camera_valid(self)) {
        return;
    }
    if (x0 > x1) {
        double tmp = x0;
        x0 = x1;
        x1 = tmp;
    }
    if (y0 > y1) {
        double tmp = y0;
        y0 = y1;
        y1 = tmp;
    }
    self->bounds_enabled = 1;
    self->bounds_x0 = x0;
    self->bounds_y0 = y0;
    self->bounds_x1 = x1;
    self->bounds_y1 = y1;
}

void my_camera_clear_bounds(my_camera* self) {
    if (my_camera_valid(self)) {
        self->bounds_enabled = 0;
    }
}

static void camera_set_world_center(my_camera* self, double wx, double wy) {
    my_game_obj* parent = my_game_obj_parent(&self->base);
    double lx = wx;
    double ly = wy;

    if (parent != NULL) {
        my_game_obj_world_to_local(parent, wx, wy, &lx, &ly);
    }
    if (self->base.x != lx || self->base.y != ly) {
        my_game_obj_set_position(&self->base, lx, ly);
    }
}

void my_camera_update(my_camera* self, double dt) {
    double cx;
    double cy;
    double nx;
    double ny;

    if (!my_camera_valid(self)) {
        return;
    }

    cx = my_game_obj_world_x(&self->base);
    cy = my_game_obj_world_y(&self->base);
    nx = cx;
    ny = cy;

    if (self->target != NULL && my_game_obj_valid(self->target)) {
        double tx = my_game_obj_world_x(self->target) + self->follow_offset_x;
        double ty = my_game_obj_world_y(self->target) + self->follow_offset_y;

        /* 死区：目标在中心附近时，相机不动 */
        if (self->deadzone_w > 0.0) {
            double dx = tx - cx;
            double half = self->deadzone_w * 0.5;
            if (dx > half) {
                tx = cx + dx - half;
            } else if (dx < -half) {
                tx = cx + dx + half;
            } else {
                tx = cx;
            }
        }
        if (self->deadzone_h > 0.0) {
            double dy = ty - cy;
            double half = self->deadzone_h * 0.5;
            if (dy > half) {
                ty = cy + dy - half;
            } else if (dy < -half) {
                ty = cy + dy + half;
            } else {
                ty = cy;
            }
        }

        if (self->follow_speed > 0.0 && dt > 0.0) {
            double t = 1.0 - exp(-self->follow_speed * dt);
            nx = cx + (tx - cx) * t;
            ny = cy + (ty - cy) * t;
        } else {
            nx = tx;
            ny = ty;
        }
    }

    if (self->bounds_enabled) {
        nx = clamp_value(nx, self->bounds_x0, self->bounds_x1);
        ny = clamp_value(ny, self->bounds_y0, self->bounds_y1);
    }

    camera_set_world_center(self, nx, ny);
}
