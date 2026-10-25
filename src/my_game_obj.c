/* ===========================================================================
 * src/my_game_obj.c —— 场景节点的几何/变换实现
 *
 * 只做数学：局部→世界变换、尺寸、渲染属性、脏标记传播。
 * 不含任何 SDL / OpenGL 依赖，渲染器将来直接吃 my_mat2x3。
 * =========================================================================== */
#include "my_game_obj.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define MY_DEG2RAD (3.14159265358979323846 / 180.0)

/* --------------------------------------------------------------------------
 * 行为表：目前只有 release 是必须的（R6：释放整块对象）
 * -------------------------------------------------------------------------- */
static void game_obj_release(my_object* self) {
    my_object_free(self);
}

static const my_object_ops g_game_obj_ops = {
    "my_game_obj",
    NULL,               /* init：无额外初始化 */
    NULL,               /* flush：渲染器/业务自己挂 */
    NULL,               /* render */
    game_obj_release,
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
void my_game_obj_mark_dirty(my_game_obj* self) {
    my_object* child;

    if (!my_game_obj_valid(self)) {
        return;
    }
    self->world_dirty = 1;

    for (child = my_object_first_child(&self->base); child != NULL;
         child = my_object_next_sibling(child)) {
        my_game_obj_mark_dirty(MY_CONTAINER_OF(child, my_game_obj, base));
    }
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

    self->texture = 0;
    self->alpha = 1.0;
    self->visible = 1;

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
}

void my_game_obj_set_anchor(my_game_obj* self, double anchor_x, double anchor_y) {
    if (!my_game_obj_valid(self)) return;
    self->anchor_x = anchor_x;
    self->anchor_y = anchor_y;
}

void my_game_obj_set_texture(my_game_obj* self, unsigned int texture) {
    if (!my_game_obj_valid(self)) return;
    self->texture = texture;
}

void my_game_obj_set_alpha(my_game_obj* self, double alpha) {
    if (!my_game_obj_valid(self)) return;
    if (alpha < 0.0) alpha = 0.0;
    if (alpha > 1.0) alpha = 1.0;
    self->alpha = alpha;
}

void my_game_obj_set_visible(my_game_obj* self, int visible) {
    if (!my_game_obj_valid(self)) return;
    self->visible = visible != 0;
}
