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
int my_game_obj_valid(const my_game_obj* obj) {
    return obj != NULL && obj->magic == MY_GAME_OBJ_MAGIC;
}

/* --------------------------------------------------------------------------
 * 脏标记：自身 + 整棵子树（父变换变了，后代的世界坐标都失效）
 * 约定：场景树里的节点都是 my_game_obj 派生类型，所以这里直接 container_of。
 * -------------------------------------------------------------------------- */
void my_game_obj_mark_dirty(my_game_obj* obj) {
    my_object* child;

    if (!my_game_obj_valid(obj)) {
        return;
    }
    obj->world_dirty = 1;

    for (child = my_object_first_child(&obj->base); child != NULL;
         child = my_object_next_sibling(child)) {
        my_game_obj_mark_dirty(MY_CONTAINER_OF(child, my_game_obj, base));
    }
}

/* --------------------------------------------------------------------------
 * 父子关系（带类型）
 * -------------------------------------------------------------------------- */
my_game_obj* my_game_obj_parent(const my_game_obj* obj) {
    my_object* parent;

    if (!my_game_obj_valid(obj)) {
        return NULL;
    }
    parent = my_object_parent(&obj->base);
    if (parent == NULL) {
        return NULL;
    }
    return MY_CONTAINER_OF(parent, my_game_obj, base);
}

my_game_obj* my_game_obj_first_child(const my_game_obj* obj) {
    my_object* child;

    if (!my_game_obj_valid(obj)) {
        return NULL;
    }
    child = my_object_first_child(&obj->base);
    if (child == NULL) {
        return NULL;
    }
    return MY_CONTAINER_OF(child, my_game_obj, base);
}

my_game_obj* my_game_obj_next_sibling(const my_game_obj* obj) {
    my_object* sibling;

    if (!my_game_obj_valid(obj)) {
        return NULL;
    }
    sibling = my_object_next_sibling(&obj->base);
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
static void compose_world(my_game_obj* obj, const my_game_obj* parent) {
    double rad = obj->rz * MY_DEG2RAD;
    double cs = cos(rad);
    double sn = sin(rad);
    my_mat2x3 local;

    /* 局部矩阵 L = T(x,y) * R(rz) * S(sx,sy) */
    local.a = cs * obj->sx;
    local.b = sn * obj->sx;
    local.c = -sn * obj->sy;
    local.d = cs * obj->sy;
    local.e = obj->x;
    local.f = obj->y;

    if (parent == NULL) {
        obj->world = local;
        obj->world_z = obj->z;
        return;
    }

    /* 世界矩阵 W = P * L */
    obj->world.a = parent->world.a * local.a + parent->world.c * local.b;
    obj->world.b = parent->world.b * local.a + parent->world.d * local.b;
    obj->world.c = parent->world.a * local.c + parent->world.c * local.d;
    obj->world.d = parent->world.b * local.c + parent->world.d * local.d;
    obj->world.e = parent->world.a * local.e + parent->world.c * local.f + parent->world.e;
    obj->world.f = parent->world.b * local.e + parent->world.d * local.f + parent->world.f;
    obj->world_z = parent->world_z + obj->z;
}

/* 保证自身（含祖先）的世界变换是最新的 */
static void ensure_world(my_game_obj* obj) {
    my_game_obj* parent;

    if (!obj->world_dirty) {
        return;
    }
    parent = my_game_obj_parent(obj);
    if (parent != NULL) {
        ensure_world(parent);
    }
    compose_world(obj, parent);
    obj->world_dirty = 0;
}

void my_game_obj_world_matrix(my_game_obj* obj, my_mat2x3* out) {
    if (!my_game_obj_valid(obj) || out == NULL) {
        return;
    }
    ensure_world(obj);
    *out = obj->world;
}

double my_game_obj_world_x(my_game_obj* obj) {
    if (!my_game_obj_valid(obj)) {
        return 0.0;
    }
    ensure_world(obj);
    return obj->world.e;
}

double my_game_obj_world_y(my_game_obj* obj) {
    if (!my_game_obj_valid(obj)) {
        return 0.0;
    }
    ensure_world(obj);
    return obj->world.f;
}

double my_game_obj_world_z(my_game_obj* obj) {
    if (!my_game_obj_valid(obj)) {
        return 0.0;
    }
    ensure_world(obj);
    return obj->world_z;
}

double my_game_obj_world_rotation(my_game_obj* obj) {
    if (!my_game_obj_valid(obj)) {
        return 0.0;
    }
    ensure_world(obj);
    return atan2(obj->world.b, obj->world.a) / MY_DEG2RAD;
}

void my_game_obj_world_scale(my_game_obj* obj, double* sx, double* sy) {
    if (!my_game_obj_valid(obj)) {
        if (sx != NULL) *sx = 0.0;
        if (sy != NULL) *sy = 0.0;
        return;
    }
    ensure_world(obj);
    if (sx != NULL) {
        *sx = sqrt(obj->world.a * obj->world.a + obj->world.b * obj->world.b);
    }
    if (sy != NULL) {
        *sy = sqrt(obj->world.c * obj->world.c + obj->world.d * obj->world.d);
    }
}

void my_game_obj_world_to_local(my_game_obj* obj, double wx, double wy,
                                double* lx, double* ly) {
    double det;
    double dx;
    double dy;

    if (!my_game_obj_valid(obj)) {
        if (lx != NULL) *lx = 0.0;
        if (ly != NULL) *ly = 0.0;
        return;
    }
    ensure_world(obj);

    det = obj->world.a * obj->world.d - obj->world.b * obj->world.c;
    if (fabs(det) < 1e-12) {
        if (lx != NULL) *lx = 0.0;
        if (ly != NULL) *ly = 0.0;
        return;
    }
    dx = wx - obj->world.e;
    dy = wy - obj->world.f;

    if (lx != NULL) {
        *lx = (obj->world.d * dx - obj->world.c * dy) / det;
    }
    if (ly != NULL) {
        *ly = (-obj->world.b * dx + obj->world.a * dy) / det;
    }
}

/* --------------------------------------------------------------------------
 * 构造
 * -------------------------------------------------------------------------- */
int my_game_obj_init(my_game_obj* obj, const my_object_ops* ops, const char* name,
                     double width, double height) {
    int ret;

    if (obj == NULL) {
        return MY_EINVAL;
    }

    ret = my_object_init(&obj->base, ops != NULL ? ops : &g_game_obj_ops, name);
    if (ret != MY_OK) {
        return ret;
    }

    obj->x = 0.0;
    obj->y = 0.0;
    obj->z = 0.0;
    obj->rz = 0.0;
    obj->sx = 1.0;
    obj->sy = 1.0;

    obj->width = width;
    obj->height = height;

    obj->anchor_x = 0.5;
    obj->anchor_y = 0.5;

    obj->texture = 0;
    obj->alpha = 1.0;
    obj->visible = 1;

    /* 世界矩阵先给单位阵，查询时会按脏标记重算 */
    obj->world.a = 1.0;
    obj->world.b = 0.0;
    obj->world.c = 0.0;
    obj->world.d = 1.0;
    obj->world.e = 0.0;
    obj->world.f = 0.0;
    obj->world_z = 0.0;
    obj->world_dirty = 1;

    obj->magic = MY_GAME_OBJ_MAGIC;
    return MY_OK;
}

my_game_obj* my_game_obj_new(const char* name, double width, double height) {
    my_game_obj* obj = (my_game_obj*)malloc(sizeof(*obj));

    if (obj == NULL) {
        return NULL;
    }
    if (my_game_obj_init(obj, &g_game_obj_ops, name, width, height) != MY_OK) {
        free(obj);
        return NULL;
    }
    return obj;
}

/* --------------------------------------------------------------------------
 * 属性 setter
 * -------------------------------------------------------------------------- */
void my_game_obj_set_position(my_game_obj* obj, double x, double y) {
    if (!my_game_obj_valid(obj)) return;
    obj->x = x;
    obj->y = y;
    my_game_obj_mark_dirty(obj);
}

void my_game_obj_set_z(my_game_obj* obj, double z) {
    if (!my_game_obj_valid(obj)) return;
    obj->z = z;
    my_game_obj_mark_dirty(obj);
}

void my_game_obj_set_rotation(my_game_obj* obj, double degrees) {
    if (!my_game_obj_valid(obj)) return;
    obj->rz = degrees;
    my_game_obj_mark_dirty(obj);
}

void my_game_obj_set_scale(my_game_obj* obj, double sx, double sy) {
    if (!my_game_obj_valid(obj)) return;
    obj->sx = sx;
    obj->sy = sy;
    my_game_obj_mark_dirty(obj);
}

void my_game_obj_set_size(my_game_obj* obj, double width, double height) {
    if (!my_game_obj_valid(obj)) return;
    obj->width = width;
    obj->height = height;
}

void my_game_obj_set_anchor(my_game_obj* obj, double anchor_x, double anchor_y) {
    if (!my_game_obj_valid(obj)) return;
    obj->anchor_x = anchor_x;
    obj->anchor_y = anchor_y;
}

void my_game_obj_set_texture(my_game_obj* obj, unsigned int texture) {
    if (!my_game_obj_valid(obj)) return;
    obj->texture = texture;
}

void my_game_obj_set_alpha(my_game_obj* obj, double alpha) {
    if (!my_game_obj_valid(obj)) return;
    if (alpha < 0.0) alpha = 0.0;
    if (alpha > 1.0) alpha = 1.0;
    obj->alpha = alpha;
}

void my_game_obj_set_visible(my_game_obj* obj, int visible) {
    if (!my_game_obj_valid(obj)) return;
    obj->visible = visible != 0;
}
