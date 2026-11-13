/* ===========================================================================
 * src/my_game_obj.c - 2D 世界对象的几何、渲染属性与行为分发
 * =========================================================================== */
#include "core/my_game_obj.h"

#include "core/my_event.h"
#include "core/my_texture.h"

#include <math.h>
#include <stdlib.h>

#define MY_DEG2RAD (3.14159265358979323846 / 180.0)
#define MY_GO_F_INITED 0x0001u

static void game_obj_release_base(my_game_obj* game) {
    my_texture_put(game->render.texture);
    game->render.texture = NULL;
    my_event_object_cleanup(&game->base);
    my_object_free(&game->base);
}

static void game_obj_release(my_object* self) {
    my_game_obj* game = MY_CONTAINER_OF(self, my_game_obj, base);
    game_obj_release_base(game);
}

static void world_release(my_object* self) {
    my_world* world = MY_CONTAINER_OF(self, my_world, base.base);
    my_texture_put(world->base.render.texture);
    world->base.render.texture = NULL;
    my_event_object_cleanup(&world->base.base);
    my_object_free(&world->base.base);
}

static const my_object_type g_game_obj_type = {
    "my_game_obj", game_obj_release
};

static const my_object_type g_world_type = {
    "my_world", world_release
};

static const my_game_obj_ops g_game_obj_ops = {
    &g_game_obj_type,
    NULL,       /* init */
    NULL,       /* flush */
    NULL,       /* render */
    NULL        /* event */
};

static const my_game_obj_ops g_world_ops = {
    &g_world_type,
    NULL,
    NULL,
    NULL,
    NULL
};

int my_game_obj_valid(const my_game_obj* self) {
    return self != NULL && self->magic == MY_GAME_OBJ_MAGIC;
}

const my_game_obj_ops* my_game_obj_default_ops(void) {
    return &g_game_obj_ops;
}

/* --------------------------------------------------------------------------
 * 脏标记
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
    if (my_game_obj_valid(self)) {
        mark_dirty_tree(self);
    }
}

/* --------------------------------------------------------------------------
 * 父子关系
 * -------------------------------------------------------------------------- */
my_game_obj* my_game_obj_parent(const my_game_obj* self) {
    my_object* parent;

    if (!my_game_obj_valid(self)) {
        return NULL;
    }
    parent = my_object_parent(&self->base);
    return parent != NULL ? MY_CONTAINER_OF(parent, my_game_obj, base) : NULL;
}

my_game_obj* my_game_obj_first_child(const my_game_obj* self) {
    my_object* child;

    if (!my_game_obj_valid(self)) {
        return NULL;
    }
    child = my_object_first_child(&self->base);
    return child != NULL ? MY_CONTAINER_OF(child, my_game_obj, base) : NULL;
}

my_game_obj* my_game_obj_next_sibling(const my_game_obj* self) {
    my_object* sibling;

    if (!my_game_obj_valid(self)) {
        return NULL;
    }
    sibling = my_object_next_sibling(&self->base);
    return sibling != NULL ? MY_CONTAINER_OF(sibling, my_game_obj, base) : NULL;
}

int my_game_obj_activate(my_game_obj* self) {
    int ret;

    if (!my_game_obj_valid(self)) {
        return MY_EINVAL;
    }
    if (self->base.flags & MY_GO_F_INITED) {
        return MY_OK;
    }
    if (self->ops == NULL || self->ops->init == NULL) {
        self->base.flags |= MY_GO_F_INITED;
        return MY_OK;
    }
    self->base.flags |= MY_GO_F_INITED;
    ret = self->ops->init(self);
    if (ret != MY_OK) {
        self->base.flags &= ~MY_GO_F_INITED;
        return ret;
    }
    my_event_pick_invalidate();
    return MY_OK;
}

int my_game_obj_add_child(my_game_obj* parent, my_game_obj* child) {
    int ret;

    if (!my_game_obj_valid(parent) || !my_game_obj_valid(child)) {
        return MY_EINVAL;
    }
    ret = my_object_add_child(&parent->base, &child->base);
    if (ret != MY_OK) {
        return ret;
    }
    ret = my_game_obj_activate(child);
    if (ret != MY_OK) {
        /* 回滚链接，但保留调用者持有的引用。 */
        my_object_get(&child->base);
        (void)my_object_del_child(&child->base);
        return ret;
    }
    my_game_obj_mark_dirty(child);
    my_event_pick_invalidate();
    return MY_OK;
}

int my_game_obj_del_child(my_game_obj* child) {
    int ret;

    if (!my_game_obj_valid(child)) {
        return MY_EINVAL;
    }
    ret = my_object_del_child(&child->base);
    if (ret == MY_OK) {
        my_event_pick_invalidate();
    }
    return ret;
}

int my_game_obj_flush(my_game_obj* self, float delta) {
    if (!my_game_obj_valid(self) || self->ops == NULL ||
        self->ops->flush == NULL) {
        return MY_OK;
    }
    return self->ops->flush(self, delta);
}

void my_game_obj_render(my_game_obj* self) {
    if (my_game_obj_valid(self) && self->ops != NULL &&
        self->ops->render != NULL) {
        self->ops->render(self);
    }
}

int my_game_obj_event(my_game_obj* self, my_event* ev) {
    if (!my_game_obj_valid(self) || self->ops == NULL ||
        self->ops->event == NULL) {
        return MY_EV_CONTINUE;
    }
    return self->ops->event(self, ev);
}

/* --------------------------------------------------------------------------
 * 世界变换
 * -------------------------------------------------------------------------- */
static void compose_world(my_game_obj* self, const my_game_obj* parent) {
    double rad = self->rz * MY_DEG2RAD;
    double cs = cos(rad);
    double sn = sin(rad);
    my_mat2x3 local;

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

    self->world.a = parent->world.a * local.a + parent->world.c * local.b;
    self->world.b = parent->world.b * local.a + parent->world.d * local.b;
    self->world.c = parent->world.a * local.c + parent->world.c * local.d;
    self->world.d = parent->world.b * local.c + parent->world.d * local.d;
    self->world.e = parent->world.a * local.e + parent->world.c * local.f + parent->world.e;
    self->world.f = parent->world.b * local.e + parent->world.d * local.f + parent->world.f;
    self->world_z = parent->world_z + self->z;
}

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
    if (!my_game_obj_valid(self)) return 0.0;
    ensure_world(self);
    return self->world.e;
}

double my_game_obj_world_y(my_game_obj* self) {
    if (!my_game_obj_valid(self)) return 0.0;
    ensure_world(self);
    return self->world.f;
}

double my_game_obj_world_z(my_game_obj* self) {
    if (!my_game_obj_valid(self)) return 0.0;
    ensure_world(self);
    return self->world_z;
}

double my_game_obj_world_rotation(my_game_obj* self) {
    if (!my_game_obj_valid(self)) return 0.0;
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
int my_game_obj_init(my_game_obj* self, const my_game_obj_ops* ops,
                     const char* name, double width, double height) {
    int ret;

    if (self == NULL) {
        return MY_EINVAL;
    }
    if (ops == NULL) {
        ops = &g_game_obj_ops;
    }
    ret = my_object_init(&self->base,
                         ops->type != NULL ? ops->type : &g_game_obj_type,
                         name);
    if (ret != MY_OK) {
        return ret;
    }

    self->ops = ops;
    self->x = self->y = self->z = 0.0;
    self->rz = 0.0;
    self->sx = self->sy = 1.0;
    self->width = width;
    self->height = height;
    self->anchor_x = self->anchor_y = 0.5;

    self->render.texture = NULL;
    self->render.r = self->render.g = self->render.b = self->render.a = 1.0;
    self->render.u0 = 0.0;
    self->render.v0 = 0.0;
    self->render.u1 = 1.0;
    self->render.v1 = 1.0;
    self->render.flags = 0;
    self->visible = 1;
    self->pickable = 1;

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
    my_game_obj* self = (my_game_obj*)calloc(1, sizeof(*self));

    if (self == NULL) {
        return NULL;
    }
    if (my_game_obj_init(self, &g_game_obj_ops, name, width, height) != MY_OK) {
        free(self);
        return NULL;
    }
    return self;
}

int my_world_valid(const my_world* self) {
    return self != NULL && self->magic == MY_WORLD_MAGIC;
}

my_world* my_world_from_game_obj(my_game_obj* obj) {
    if (!my_game_obj_valid(obj) || obj->base.type != &g_world_type) {
        return NULL;
    }
    return MY_CONTAINER_OF(obj, my_world, base);
}

my_world* my_world_new(const char* name) {
    my_world* self = (my_world*)calloc(1, sizeof(*self));

    if (self == NULL) {
        return NULL;
    }
    if (my_game_obj_init(&self->base, &g_world_ops, name, 0.0, 0.0) != MY_OK) {
        free(self);
        return NULL;
    }
    self->magic = MY_WORLD_MAGIC;
    my_game_obj_set_visible(&self->base, 1);
    my_game_obj_set_pickable(&self->base, 0);
    my_game_obj_set_color(&self->base, 0.0, 0.0, 0.0, 0.0);
    return self;
}

void my_world_destroy(my_world* self) {
    if (my_world_valid(self)) {
        my_object_destroy(&self->base.base);
    }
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
    my_event_pick_invalidate();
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
    my_event_pick_invalidate();
}

void my_game_obj_set_anchor(my_game_obj* self, double anchor_x, double anchor_y) {
    if (!my_game_obj_valid(self)) return;
    self->anchor_x = anchor_x;
    self->anchor_y = anchor_y;
    my_event_pick_invalidate();
}

void my_game_obj_set_texture(my_game_obj* self, my_texture* texture) {
    int tex_w;
    int tex_h;

    if (!my_game_obj_valid(self) || self->render.texture == texture) return;
    my_texture_get(texture);
    my_texture_put(self->render.texture);
    self->render.texture = texture;

    self->render.u0 = 0.0;
    self->render.v0 = 0.0;
    self->render.u1 = 1.0;
    self->render.v1 = 1.0;
    if (texture == NULL) return;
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

static double clamp01(double v) {
    if (v < 0.0) return 0.0;
    if (v > 1.0) return 1.0;
    return v;
}

void my_game_obj_set_color(my_game_obj* self, double r, double g, double b, double a) {
    if (!my_game_obj_valid(self)) return;
    self->render.r = clamp01(r);
    self->render.g = clamp01(g);
    self->render.b = clamp01(b);
    self->render.a = clamp01(a);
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
    if (flip_x) self->render.flags |= MY_RF_FLIP_X;
    else self->render.flags &= ~MY_RF_FLIP_X;
    if (flip_y) self->render.flags |= MY_RF_FLIP_Y;
    else self->render.flags &= ~MY_RF_FLIP_Y;
}

void my_game_obj_set_alpha(my_game_obj* self, double alpha) {
    if (my_game_obj_valid(self)) {
        self->render.a = clamp01(alpha);
    }
}

void my_game_obj_set_visible(my_game_obj* self, int visible) {
    if (!my_game_obj_valid(self)) return;
    self->visible = visible != 0;
    my_event_pick_invalidate();
}

int my_game_obj_visible(const my_game_obj* self) {
    return my_game_obj_valid(self) ? self->visible : 0;
}

void my_game_obj_set_pickable(my_game_obj* self, int pickable) {
    if (!my_game_obj_valid(self)) return;
    if (self->pickable == (pickable != 0)) return;
    self->pickable = pickable != 0;
    my_event_pick_invalidate();
}

int my_game_obj_pickable(const my_game_obj* self) {
    return my_game_obj_valid(self) ? self->pickable : 0;
}
