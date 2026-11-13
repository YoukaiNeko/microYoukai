/* ===========================================================================
 * src/my_ui_node.c - 像素 UI 节点的布局、渲染属性与树操作
 * =========================================================================== */
#include "core/my_ui_node.h"

#include "core/my_event.h"
#include "core/my_texture.h"

#include <stdlib.h>

static void ui_node_release(my_object* self) {
    my_ui_node* node = MY_CONTAINER_OF(self, my_ui_node, base);
    my_ui_node_free(node);
}

static const my_object_type g_ui_node_type = {
    "my_ui_node", ui_node_release
};

static const my_ui_node_ops g_ui_node_ops = {
    &g_ui_node_type,
    NULL,
    NULL,
    NULL
};

static double clamp01(double v) {
    if (v < 0.0) return 0.0;
    if (v > 1.0) return 1.0;
    return v;
}

void my_ui_rect_init(my_ui_rect* self, double x, double y, double w, double h) {
    if (self == NULL) return;
    self->x = x;
    self->y = y;
    self->w = w;
    self->h = h;
    self->ax = 0.0;
    self->ay = 0.0;
}

void my_ui_rect_set_pos(my_ui_rect* self, double x, double y) {
    if (self == NULL) return;
    self->x = x;
    self->y = y;
}

void my_ui_rect_set_size(my_ui_rect* self, double w, double h) {
    if (self == NULL) return;
    self->w = w;
    self->h = h;
}

void my_ui_rect_set_anchor(my_ui_rect* self, double ax, double ay) {
    if (self == NULL) return;
    self->ax = ax;
    self->ay = ay;
}

int my_ui_node_valid(const my_ui_node* self) {
    return self != NULL && self->magic == MY_UI_NODE_MAGIC;
}

const my_ui_node_ops* my_ui_node_ops_default(void) {
    return &g_ui_node_ops;
}

int my_ui_node_init(my_ui_node* self, const my_ui_node_ops* ops,
                    const char* name) {
    int ret;

    if (self == NULL) {
        return MY_EINVAL;
    }
    if (ops == NULL) {
        ops = &g_ui_node_ops;
    }
    ret = my_object_init(&self->base,
                         ops->type != NULL ? ops->type : &g_ui_node_type,
                         name);
    if (ret != MY_OK) {
        return ret;
    }
    self->ops = ops;
    my_ui_rect_init(&self->rect, 0.0, 0.0, 0.0, 0.0);
    self->px = self->py = self->pw = self->ph = 0.0;
    self->z = 0.0;
    self->world_z = 0.0;
    self->render.texture = NULL;
    self->render.r = self->render.g = self->render.b = self->render.a = 1.0;
    self->render.u0 = 0.0;
    self->render.v0 = 0.0;
    self->render.u1 = 1.0;
    self->render.v1 = 1.0;
    self->render.flags = 0;
    self->visible = 1;
    self->pickable = 1;
    self->magic = MY_UI_NODE_MAGIC;
    return MY_OK;
}

my_ui_node* my_ui_node_new(const my_ui_node_ops* ops, const char* name) {
    my_ui_node* self = (my_ui_node*)calloc(1, sizeof(*self));

    if (self == NULL) {
        return NULL;
    }
    if (my_ui_node_init(self, ops, name) != MY_OK) {
        free(self);
        return NULL;
    }
    return self;
}

void my_ui_node_free(my_ui_node* self) {
    if (self == NULL) {
        return;
    }
    my_texture_put(self->render.texture);
    self->render.texture = NULL;
    my_event_object_cleanup(&self->base);
    my_object_free(&self->base);
}

/* --------------------------------------------------------------------------
 * 树
 * -------------------------------------------------------------------------- */
my_ui_node* my_ui_node_parent(const my_ui_node* self) {
    my_object* parent;

    if (!my_ui_node_valid(self)) {
        return NULL;
    }
    parent = my_object_parent(&self->base);
    return parent != NULL ? MY_CONTAINER_OF(parent, my_ui_node, base) : NULL;
}

my_ui_node* my_ui_node_first_child(const my_ui_node* self) {
    my_object* child;

    if (!my_ui_node_valid(self)) {
        return NULL;
    }
    child = my_object_first_child(&self->base);
    return child != NULL ? MY_CONTAINER_OF(child, my_ui_node, base) : NULL;
}

my_ui_node* my_ui_node_next_sibling(const my_ui_node* self) {
    my_object* sibling;

    if (!my_ui_node_valid(self)) {
        return NULL;
    }
    sibling = my_object_next_sibling(&self->base);
    return sibling != NULL ? MY_CONTAINER_OF(sibling, my_ui_node, base) : NULL;
}

int my_ui_node_add_child(my_ui_node* parent, my_ui_node* child) {
    int ret;

    if (!my_ui_node_valid(parent) || !my_ui_node_valid(child)) {
        return MY_EINVAL;
    }
    ret = my_object_add_child(&parent->base, &child->base);
    if (ret != MY_OK) {
        return ret;
    }
    if (child->ops != NULL && child->ops->init != NULL &&
        (child->base.flags & 0x0001u) == 0u) {
        child->base.flags |= 0x0001u;
        ret = child->ops->init(child);
        if (ret != MY_OK) {
            child->base.flags &= ~0x0001u;
            my_object_get(&child->base);
            (void)my_object_del_child(&child->base);
            return ret;
        }
    }
    my_ui_event_pick_invalidate();
    my_ui_node_layout(child);
    return MY_OK;
}

int my_ui_node_del_child(my_ui_node* child) {
    int ret;

    if (!my_ui_node_valid(child)) {
        return MY_EINVAL;
    }
    ret = my_object_del_child(&child->base);
    if (ret == MY_OK) {
        my_ui_event_pick_invalidate();
    }
    return ret;
}

/* --------------------------------------------------------------------------
 * 布局
 * -------------------------------------------------------------------------- */
void my_ui_node_layout(my_ui_node* self) {
    my_ui_node* parent;
    double left;
    double top;

    if (!my_ui_node_valid(self)) {
        return;
    }
    if (self->ops != NULL && self->ops->layout != NULL) {
        self->ops->layout(self);
    }

    parent = my_ui_node_parent(self);
    if (parent != NULL) {
        left = (parent->pw - self->rect.w) * self->rect.ax + self->rect.x;
        top = (parent->ph - self->rect.h) * self->rect.ay + self->rect.y;
        self->px = parent->px + left;
        self->py = parent->py + top;
        self->world_z = parent->world_z + self->z;
    } else {
        self->px = self->rect.x;
        self->py = self->rect.y;
        self->world_z = self->z;
    }
    self->pw = self->rect.w > 0.0 ? self->rect.w : 0.0;
    self->ph = self->rect.h > 0.0 ? self->rect.h : 0.0;

    my_ui_node_layout_children(self);
}

void my_ui_node_layout_children(my_ui_node* self) {
    my_ui_node* child;

    if (!my_ui_node_valid(self)) {
        return;
    }
    for (child = my_ui_node_first_child(self); child != NULL;
         child = my_ui_node_next_sibling(child)) {
        my_ui_node_layout(child);
    }
}

/* --------------------------------------------------------------------------
 * 属性
 * -------------------------------------------------------------------------- */
void my_ui_node_set_rect(my_ui_node* self, double x, double y, double w, double h) {
    if (!my_ui_node_valid(self)) return;
    my_ui_rect_init(&self->rect, x, y, w, h);
    my_ui_event_pick_invalidate();
    my_ui_node_layout(self);
}

void my_ui_node_set_position(my_ui_node* self, double x, double y) {
    if (!my_ui_node_valid(self)) return;
    self->rect.x = x;
    self->rect.y = y;
    my_ui_event_pick_invalidate();
    my_ui_node_layout(self);
}

void my_ui_node_set_size(my_ui_node* self, double w, double h) {
    if (!my_ui_node_valid(self)) return;
    self->rect.w = w;
    self->rect.h = h;
    my_ui_event_pick_invalidate();
    my_ui_node_layout(self);
}

void my_ui_node_set_anchor(my_ui_node* self, double ax, double ay) {
    if (!my_ui_node_valid(self)) return;
    self->rect.ax = ax;
    self->rect.ay = ay;
    my_ui_event_pick_invalidate();
    my_ui_node_layout(self);
}

void my_ui_node_set_z(my_ui_node* self, double z) {
    if (!my_ui_node_valid(self)) return;
    self->z = z;
    my_ui_event_pick_invalidate();
    my_ui_node_layout(self);
}

void my_ui_node_set_visible(my_ui_node* self, int visible) {
    if (!my_ui_node_valid(self)) return;
    self->visible = visible != 0;
    my_ui_event_pick_invalidate();
}

int my_ui_node_visible(const my_ui_node* self) {
    return my_ui_node_valid(self) ? self->visible : 0;
}

void my_ui_node_set_pickable(my_ui_node* self, int pickable) {
    if (!my_ui_node_valid(self)) return;
    self->pickable = pickable != 0;
    my_ui_event_pick_invalidate();
}

int my_ui_node_pickable(const my_ui_node* self) {
    return my_ui_node_valid(self) ? self->pickable : 0;
}

void my_ui_node_set_texture(my_ui_node* self, my_texture* texture) {
    int tex_w;
    int tex_h;

    if (!my_ui_node_valid(self) || self->render.texture == texture) return;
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

my_texture* my_ui_node_texture(const my_ui_node* self) {
    return my_ui_node_valid(self) ? self->render.texture : NULL;
}

void my_ui_node_set_color(my_ui_node* self, double r, double g, double b, double a) {
    if (!my_ui_node_valid(self)) return;
    self->render.r = clamp01(r);
    self->render.g = clamp01(g);
    self->render.b = clamp01(b);
    self->render.a = clamp01(a);
}

void my_ui_node_set_alpha(my_ui_node* self, double alpha) {
    if (my_ui_node_valid(self)) {
        self->render.a = clamp01(alpha);
    }
}

void my_ui_node_set_uv(my_ui_node* self, double u0, double v0, double u1, double v1) {
    if (!my_ui_node_valid(self)) return;
    self->render.u0 = u0;
    self->render.v0 = v0;
    self->render.u1 = u1;
    self->render.v1 = v1;
}

void my_ui_node_set_flip(my_ui_node* self, int flip_x, int flip_y) {
    if (!my_ui_node_valid(self)) return;
    if (flip_x) self->render.flags |= MY_RF_FLIP_X;
    else self->render.flags &= ~MY_RF_FLIP_X;
    if (flip_y) self->render.flags |= MY_RF_FLIP_Y;
    else self->render.flags &= ~MY_RF_FLIP_Y;
}

void my_ui_node_pixel_rect(const my_ui_node* self, double* px, double* py,
                           double* pw, double* ph) {
    if (!my_ui_node_valid(self)) {
        if (px != NULL) *px = 0.0;
        if (py != NULL) *py = 0.0;
        if (pw != NULL) *pw = 0.0;
        if (ph != NULL) *ph = 0.0;
        return;
    }
    if (px != NULL) *px = self->px;
    if (py != NULL) *py = self->py;
    if (pw != NULL) *pw = self->pw;
    if (ph != NULL) *ph = self->ph;
}

int my_ui_node_contains(const my_ui_node* self, double px, double py) {
    if (!my_ui_node_valid(self) || self->visible == 0 ||
        self->pw <= 0.0 || self->ph <= 0.0) {
        return 0;
    }
    return px >= self->px && px <= self->px + self->pw &&
           py >= self->py && py <= self->py + self->ph;
}

double my_ui_node_world_z(const my_ui_node* self) {
    return my_ui_node_valid(self) ? self->world_z : 0.0;
}

int my_ui_node_event(my_ui_node* self, my_event* ev) {
    if (!my_ui_node_valid(self) || self->ops == NULL ||
        self->ops->event == NULL) {
        return MY_EV_CONTINUE;
    }
    return self->ops->event(self, ev);
}
