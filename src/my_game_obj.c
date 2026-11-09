/* ===========================================================================
 * src/my_game_obj.c —— 场景节点的几何/变换实现
 *
 * 只做数学：局部→世界变换、尺寸、渲染属性、脏标记传播。
 * 不含任何 SDL / OpenGL 依赖，渲染器将来直接吃 my_mat2x3。
 * =========================================================================== */
#include "core/my_game_obj.h"

#include "core/my_event.h"
#include "core/my_texture.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define MY_DEG2RAD (3.14159265358979323846 / 180.0)

/* --------------------------------------------------------------------------
 * 行为表：release 先把纹理引用放掉，再释放整块对象（R6/R8）
 * -------------------------------------------------------------------------- */
static void game_obj_release(my_object* self) {
    my_game_obj* game = MY_CONTAINER_OF(self, my_game_obj, base);

    my_texture_put(game->render.texture);
    game->render.texture = NULL;
    my_object_free(self);
}

static const my_object_ops g_game_obj_ops = {
    "my_game_obj",
    NULL,               /* init：无额外初始化 */
    NULL,               /* flush：渲染器/业务自己挂 */
    NULL,               /* render */
    game_obj_release,
    NULL,               /* event */
};

const my_object_ops* my_game_obj_ops(void) {
    return &g_game_obj_ops;
}

/* --------------------------------------------------------------------------
 * 有效性
 * -------------------------------------------------------------------------- */
int my_game_obj_valid(const my_game_obj* self) {
    return self != NULL && self->magic == MY_GAME_OBJ_MAGIC;
}

/* --------------------------------------------------------------------------
 * 脏标记：自身 + 整棵子树（父变换变了，后代的世界坐标都失效）
 * 约定：场景树里的节点都是 my_game_obj 派生类型，所以这里直接 container_of。
 * -------------------------------------------------------------------------- */
static void mark_dirty_tree(my_game_obj* self) {
    my_object* child;

    if (!my_game_obj_valid(self)) {
        return;
    }
    self->world_dirty = 1;
    for (child = my_object_first_child(&self->base); child != NULL;
         child = my_object_next_sibling(child)) {
        mark_dirty_tree(MY_CONTAINER_OF(child, my_game_obj, base));
    }
}

void my_game_obj_mark_dirty(my_game_obj* self) {
    if (!my_game_obj_valid(self)) {
        return;
    }
    /* 位置/旋转/缩放只影响世界矩阵；拾取查询使用实时 transform，
     * 因此不需要废弃拾取缓存。z 排序变化由 set_z 单独处理。 */
    mark_dirty_tree(self);
}

/* --------------------------------------------------------------------------
 * 父子关系（带类型）
 * -------------------------------------------------------------------------- */
my_game_obj* my_game_obj_parent(const my_game_obj* self) {
    my_object* parent;

    if (!my_game_obj_valid(self)) {
        return NULL;
    }
    parent = my_object_parent(&self->base);
    if (parent == NULL) {
        return NULL;
    }
    return MY_CONTAINER_OF(parent, my_game_obj, base);
}

my_game_obj* my_game_obj_first_child(const my_game_obj* self) {
    my_object* child;

    if (!my_game_obj_valid(self)) {
        return NULL;
    }
    child = my_object_first_child(&self->base);
    if (child == NULL) {
        return NULL;
    }
    return MY_CONTAINER_OF(child, my_game_obj, base);
}

my_game_obj* my_game_obj_next_sibling(const my_game_obj* self) {
    my_object* sibling;

    if (!my_game_obj_valid(self)) {
        return NULL;
    }
    sibling = my_object_next_sibling(&self->base);
    if (sibling == NULL) {
        return NULL;
    }
    return MY_CONTAINER_OF(sibling, my_game_obj, base);
}

int my_game_obj_add_child(my_game_obj* parent, my_game_obj* child) {
    int ret;

    if (!my_game_obj_valid(parent) || !my_game_obj_valid(child)) {
        return MY_EINVAL;
    }
    ret = my_object_add_child(&parent->base, &child->base);
    if (ret == MY_OK) {
        my_game_obj_mark_dirty(child);
    }
    return ret;
}

/* --------------------------------------------------------------------------
 * 世界变换：局部矩阵 -> 世界矩阵
 * -------------------------------------------------------------------------- */
static void compose_world(my_game_obj* self, const my_game_obj* parent) {
    double rad = self->rz * MY_DEG2RAD;
    double cs = cos(rad);
    double sn = sin(rad);
    my_mat2x3 local;

    /* 局部矩阵 L = T(x,y) * R(rz) * S(sx,sy) */
    local.a = cs * self->sx;
    local.b = sn * self->sx;
    local.c = -sn * self->sy;
    local.d = cs * self->sy;
    local.e = self->x;
    local.f = self->y;

    if (parent == NULL) {
        self->world = local;
        self->world_z = self->z;
        return;
    }

    /* 世界矩阵 W = P * L */
    self->world.a = parent->world.a * local.a + parent->world.c * local.b;
    self->world.b = parent->world.b * local.a + parent->world.d * local.b;
    self->world.c = parent->world.a * local.c + parent->world.c * local.d;
    self->world.d = parent->world.b * local.c + parent->world.d * local.d;
    self->world.e = parent->world.a * local.e + parent->world.c * local.f + parent->world.e;
    self->world.f = parent->world.b * local.e + parent->world.d * local.f + parent->world.f;
    self->world_z = parent->world_z + self->z;
}

/* 保证自身（含祖先）的世界变换是最新的 */
static void ensure_world(my_game_obj* self) {
    my_game_obj* parent;

    if (!self->world_dirty) {
        return;
    }
    parent = my_game_obj_parent(self);
    if (parent != NULL) {
        ensure_world(parent);
    }
    compose_world(self, parent);
    self->world_dirty = 0;
}

void my_game_obj_world_matrix(my_game_obj* self, my_mat2x3* out) {
    if (!my_game_obj_valid(self) || out == NULL) {
        return;
    }
    ensure_world(self);
    *out = self->world;
}

double my_game_obj_world_x(my_game_obj* self) {
    if (!my_game_obj_valid(self)) {
        return 0.0;
    }
    ensure_world(self);
    return self->world.e;
}

double my_game_obj_world_y(my_game_obj* self) {
    if (!my_game_obj_valid(self)) {
        return 0.0;
    }
    ensure_world(self);
    return self->world.f;
}

double my_game_obj_world_z(my_game_obj* self) {
    if (!my_game_obj_valid(self)) {
        return 0.0;
    }
    ensure_world(self);
    return self->world_z;
}

double my_game_obj_world_rotation(my_game_obj* self) {
    if (!my_game_obj_valid(self)) {
        return 0.0;
    }
    ensure_world(self);
    return atan2(self->world.b, self->world.a) / MY_DEG2RAD;
}

void my_game_obj_world_scale(my_game_obj* self, double* sx, double* sy) {
    if (!my_game_obj_valid(self)) {
        if (sx != NULL) *sx = 0.0;
        if (sy != NULL) *sy = 0.0;
        return;
    }
    ensure_world(self);
    if (sx != NULL) {
        *sx = sqrt(self->world.a * self->world.a + self->world.b * self->world.b);
    }
    if (sy != NULL) {
        *sy = sqrt(self->world.c * self->world.c + self->world.d * self->world.d);
    }
}

void my_game_obj_world_to_local(my_game_obj* self, double wx, double wy,
                                double* lx, double* ly) {
    double det;
    double dx;
    double dy;

    if (!my_game_obj_valid(self)) {
        if (lx != NULL) *lx = 0.0;
        if (ly != NULL) *ly = 0.0;
        return;
    }
    ensure_world(self);

    det = self->world.a * self->world.d - self->world.b * self->world.c;
    if (fabs(det) < 1e-12) {
        if (lx != NULL) *lx = 0.0;
        if (ly != NULL) *ly = 0.0;
        return;
    }
    dx = wx - self->world.e;
    dy = wy - self->world.f;

    if (lx != NULL) {
        *lx = (self->world.d * dx - self->world.c * dy) / det;
    }
    if (ly != NULL) {
        *ly = (-self->world.b * dx + self->world.a * dy) / det;
    }
}

int my_game_obj_contains(my_game_obj* self, double wx, double wy) {
    double lx;
    double ly;
    double x0;
    double y0;

    if (!my_game_obj_valid(self)) {
        return 0;
    }
    my_game_obj_world_to_local(self, wx, wy, &lx, &ly);

    x0 = -self->anchor_x * self->width;
    y0 = -self->anchor_y * self->height;
    return lx >= x0 && lx <= x0 + self->width &&
           ly >= y0 && ly <= y0 + self->height;
}

/* --------------------------------------------------------------------------
 * 构造
 * -------------------------------------------------------------------------- */
int my_game_obj_init(my_game_obj* self, const my_object_ops* ops, const char* name,
                     double width, double height) {
    int ret;

    if (self == NULL) {
        return MY_EINVAL;
    }

    ret = my_object_init(&self->base, ops != NULL ? ops : &g_game_obj_ops, name);
    if (ret != MY_OK) {
        return ret;
    }

    self->x = 0.0;
    self->y = 0.0;
    self->z = 0.0;
    self->rz = 0.0;
    self->sx = 1.0;
    self->sy = 1.0;

    self->width = width;
    self->height = height;

    self->anchor_x = 0.5;
    self->anchor_y = 0.5;

    self->render.texture = NULL;
    self->render.r = 1.0;
    self->render.g = 1.0;
    self->render.b = 1.0;
    self->render.a = 1.0;
    self->render.u0 = 0.0;
    self->render.v0 = 0.0;
    self->render.u1 = 1.0;
    self->render.v1 = 1.0;
    self->render.flags = 0;
    self->visible = 1;
    self->pickable = 1;

    /* 世界矩阵先给单位阵，查询时会按脏标记重算 */
    self->world.a = 1.0;
    self->world.b = 0.0;
    self->world.c = 0.0;
    self->world.d = 1.0;
    self->world.e = 0.0;
    self->world.f = 0.0;
    self->world_z = 0.0;
    self->world_dirty = 1;

    self->magic = MY_GAME_OBJ_MAGIC;
    return MY_OK;
}

my_game_obj* my_game_obj_new(const char* name, double width, double height) {
    my_game_obj* self = (my_game_obj*)malloc(sizeof(*self));

    if (self == NULL) {
        return NULL;
    }
    if (my_game_obj_init(self, &g_game_obj_ops, name, width, height) != MY_OK) {
        free(self);
        return NULL;
    }
    return self;
}

/* --------------------------------------------------------------------------
 * 属性 setter
 * -------------------------------------------------------------------------- */
void my_game_obj_set_position(my_game_obj* self, double x, double y) {
    if (!my_game_obj_valid(self)) return;
    self->x = x;
    self->y = y;
    my_game_obj_mark_dirty(self);
}

void my_game_obj_set_z(my_game_obj* self, double z) {
    if (!my_game_obj_valid(self)) return;
    self->z = z;
    my_game_obj_mark_dirty(self);
    my_event_pick_invalidate_obj(&self->base); /* z 决定拾取排序 */
}

void my_game_obj_set_rotation(my_game_obj* self, double degrees) {
    if (!my_game_obj_valid(self)) return;
    self->rz = degrees;
    my_game_obj_mark_dirty(self);
}

void my_game_obj_set_scale(my_game_obj* self, double sx, double sy) {
    if (!my_game_obj_valid(self)) return;
    self->sx = sx;
    self->sy = sy;
    my_game_obj_mark_dirty(self);
}

void my_game_obj_set_size(my_game_obj* self, double width, double height) {
    if (!my_game_obj_valid(self)) return;
    self->width = width;
    self->height = height;
    my_event_pick_invalidate_obj(&self->base);
}

void my_game_obj_set_anchor(my_game_obj* self, double anchor_x, double anchor_y) {
    if (!my_game_obj_valid(self)) return;
    self->anchor_x = anchor_x;
    self->anchor_y = anchor_y;
    my_event_pick_invalidate_obj(&self->base);
}

/* 纹理是强引用：先 get 新的，再 put 旧的（同一个纹理时也不会提前释放）。
 * 设置纹理时把 UV 重置为该纹理的内容矩形；POT 留白不会进入默认绘制区域。
 * 需要图集子矩形时，在 set_texture 之后调用 my_game_obj_set_uv。 */
void my_game_obj_set_texture(my_game_obj* self, my_texture* texture) {
    int tex_w;
    int tex_h;

    if (!my_game_obj_valid(self)) return;
    if (self->render.texture == texture) return;
    my_texture_get(texture);
    my_texture_put(self->render.texture);
    self->render.texture = texture;

    self->render.u0 = 0.0;
    self->render.v0 = 0.0;
    self->render.u1 = 1.0;
    self->render.v1 = 1.0;
    if (texture == NULL) {
        return;
    }
    tex_w = my_texture_tex_width(texture);
    tex_h = my_texture_tex_height(texture);
    if (tex_w > 0 && tex_h > 0) {
        self->render.u1 = (double)my_texture_width(texture) / (double)tex_w;
        self->render.v1 = (double)my_texture_height(texture) / (double)tex_h;
        if (self->render.u1 > 1.0) self->render.u1 = 1.0;
        if (self->render.v1 > 1.0) self->render.v1 = 1.0;
    }
}

my_texture* my_game_obj_texture(const my_game_obj* self) {
    return my_game_obj_valid(self) ? self->render.texture : NULL;
}

void my_game_obj_set_color(my_game_obj* self, double r, double g, double b, double a) {
    if (!my_game_obj_valid(self)) return;
    if (r < 0.0) r = 0.0;
    if (r > 1.0) r = 1.0;
    if (g < 0.0) g = 0.0;
    if (g > 1.0) g = 1.0;
    if (b < 0.0) b = 0.0;
    if (b > 1.0) b = 1.0;
    if (a < 0.0) a = 0.0;
    if (a > 1.0) a = 1.0;
    self->render.r = r;
    self->render.g = g;
    self->render.b = b;
    self->render.a = a;
}

void my_game_obj_set_uv(my_game_obj* self, double u0, double v0, double u1, double v1) {
    if (!my_game_obj_valid(self)) return;
    self->render.u0 = u0;
    self->render.v0 = v0;
    self->render.u1 = u1;
    self->render.v1 = v1;
}

void my_game_obj_set_flip(my_game_obj* self, int flip_x, int flip_y) {
    if (!my_game_obj_valid(self)) return;
    if (flip_x) {
        self->render.flags |= MY_RF_FLIP_X;
    } else {
        self->render.flags &= ~MY_RF_FLIP_X;
    }
    if (flip_y) {
        self->render.flags |= MY_RF_FLIP_Y;
    } else {
        self->render.flags &= ~MY_RF_FLIP_Y;
    }
}

void my_game_obj_set_alpha(my_game_obj* self, double alpha) {
    if (!my_game_obj_valid(self)) return;
    if (alpha < 0.0) alpha = 0.0;
    if (alpha > 1.0) alpha = 1.0;
    self->render.a = alpha;
}

void my_game_obj_set_visible(my_game_obj* self, int visible) {
    if (!my_game_obj_valid(self)) return;
    self->visible = visible != 0;
    my_event_pick_invalidate_obj(&self->base);
}

int my_game_obj_visible(const my_game_obj* self) {
    return my_game_obj_valid(self) ? self->visible : 0;
}

void my_game_obj_set_pickable(my_game_obj* self, int pickable) {
    if (!my_game_obj_valid(self)) return;
    if (self->pickable == (pickable != 0)) return;
    self->pickable = pickable != 0;
    my_event_pick_invalidate_obj(&self->base);
}

int my_game_obj_pickable(const my_game_obj* self) {
    return my_game_obj_valid(self) ? self->pickable : 0;
}
