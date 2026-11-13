/* ===========================================================================
 * src/my_renderer.c - OpenGL 1.4+ 渲染器实现
 *
 * 只使用 OpenGL 1.4 核心功能：
 *   - 固定管线：投影/模型视图矩阵 + glTexEnvi(GL_MODULATE)；
 *   - 顶点用客户端数组（glVertexPointer/glTexCoordPointer/glColorPointer），
 *     不要求 VBO/VAO/GLSL；
 *   - 所有纹理都是 2 的幂（POT），由 my_texture 在加载时保证；
 *   - 对象顶点在 CPU 侧变换到世界空间，按连续纹理段合批。
 * =========================================================================== */
#include "core/my_renderer.h"

#include "core/my_camera.h"
#include "core/my_texture.h"

#include <SDL2/SDL_opengl.h>
#include <SDL2/SDL_image.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* 个别老 glext 没有定义；值来自 OpenGL 1.2/1.3 核心。 */
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif
#ifndef GL_MULTISAMPLE
#define GL_MULTISAMPLE 0x809D
#endif

typedef struct my_draw_item {
    my_game_obj* obj;
    double z;
    int seq;
} my_draw_item;

typedef struct my_ui_draw_item {
    my_ui_node* node;
    double z;
    int seq;
} my_ui_draw_item;

/* 批处理顶点：位置已经变换到世界空间，颜色逐顶点上传。 */
typedef struct my_batch_vertex {
    float x;
    float y;
    float u;
    float v;
    float r;
    float g;
    float b;
    float a;
} my_batch_vertex;

static int draw_subtree(my_renderer* self, my_game_obj* root, int include_self);
static void batch_flush(my_renderer* self, GLenum mode);
static int batch_append(my_renderer* self, my_game_obj* obj);
static int ui_collect(my_renderer* self, my_ui_node* node, int include_self);
static int ui_compare_items(const void* lhs, const void* rhs);
static int ui_batch_append(my_renderer* self, my_ui_node* node);

struct my_renderer {
    my_window* window;

    unsigned int white;             /* 1x1 白纹理：无纹理对象也走同一条固定管线 */

    my_draw_item* items;
    int item_count;
    int item_capacity;

    my_ui_draw_item* ui_items;
    int ui_item_count;
    int ui_item_capacity;

    my_batch_vertex* verts;         /* 当前纹理批次的顶点 */
    int vert_count;
    int vert_capacity;
    unsigned int batch_texture;     /* 0 表示批次为空 */

    /* 当前相机 pass 的可见区域；UI pass 与低层直接绘制时关闭。 */
    int cull_enabled;
    double cull_cx;
    double cull_cy;
    double cull_c;
    double cull_s;
    double cull_half_w;
    double cull_half_h;

    int objects;                    /* 本帧已画对象数 */
    int calls;                      /* 本帧 draw call 数 */

    char version[64];
    char renderer[64];
};

/* --------------------------------------------------------------------------
 * 工具
 * -------------------------------------------------------------------------- */
static int gl_is_1_4_or_newer(const char* text) {
    int major = 0;
    int minor = 0;

    if (text == NULL) {
        return 0;
    }
    if (sscanf(text, "%d.%d", &major, &minor) != 2) {
        return 0;
    }
    return major > 1 || (major == 1 && minor >= 4);
}

static unsigned int create_white_texture(void) {
    static const unsigned char pixel[4] = { 255u, 255u, 255u, 255u };
    unsigned int id = 0;

    glGenTextures(1, &id);
    if (id == 0) {
        return 0;
    }
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
    return id;
}

/* --------------------------------------------------------------------------
 * 创建 / 销毁
 * -------------------------------------------------------------------------- */
my_renderer* my_renderer_new(my_window* window) {
    my_renderer* self;
    const GLubyte* version;
    const GLubyte* renderer;

    if (!my_window_valid(window)) {
        SDL_SetError("my_renderer_new: invalid window");
        return NULL;
    }
    if (my_window_make_current(window) != MY_OK) {
        SDL_SetError("my_renderer_new: cannot make the GL context current");
        return NULL;
    }

    version = glGetString(GL_VERSION);
    renderer = glGetString(GL_RENDERER);
    if (version == NULL) {
        SDL_SetError("my_renderer_new: OpenGL is not available (no GL context)");
        return NULL;
    }
    if (!gl_is_1_4_or_newer((const char*)version)) {
        SDL_SetError("my_renderer_new: OpenGL 1.4+ is required, but the driver "
                     "reports '%s' (%s). Install or update the graphics driver.",
                     (const char*)version,
                     renderer != NULL ? (const char*)renderer : "unknown");
        return NULL;
    }

    self = (my_renderer*)calloc(1, sizeof(*self));
    if (self == NULL) {
        SDL_SetError("my_renderer_new: out of memory");
        return NULL;
    }
    self->window = window;
    strncpy(self->version, (const char*)version, sizeof(self->version) - 1u);
    if (renderer != NULL) {
        strncpy(self->renderer, (const char*)renderer, sizeof(self->renderer) - 1u);
    }

    self->white = create_white_texture();
    if (self->white == 0) {
        SDL_SetError("my_renderer: failed to create the white texture");
        free(self);
        return NULL;
    }

    return self;
}

void my_renderer_free(my_renderer* self) {
    if (self == NULL) {
        return;
    }
    if (my_window_valid(self->window)) {
        (void)my_window_make_current(self->window);
    }
    if (self->white != 0) {
        glDeleteTextures(1, &self->white);
    }
    free(self->items);
    free(self->ui_items);
    free(self->verts);
    free(self);
}

/* --------------------------------------------------------------------------
 * 矩阵上传
 * -------------------------------------------------------------------------- */
static void upload_window_projection(my_renderer* self) {
    float vw = (float)self->window->view_width;
    float vh = (float)my_window_view_height(self->window);
    float proj[16];

    memset(proj, 0, sizeof(proj));
    proj[0] = 2.0f / vw;
    proj[5] = 2.0f / vh;
    proj[10] = 1.0f;
    proj[12] = -1.0f;
    proj[13] = -1.0f;
    proj[15] = 1.0f;

    glMatrixMode(GL_PROJECTION);
    glLoadMatrixf(proj);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
}

static void upload_ui_projection(my_renderer* self) {
    float w = (float)self->window->pixel_width;
    float h = (float)self->window->pixel_height;
    float proj[16];

    memset(proj, 0, sizeof(proj));
    proj[0] = 2.0f / w;
    proj[5] = -2.0f / h;
    proj[10] = 1.0f;
    proj[12] = -1.0f;
    proj[13] = 1.0f;
    proj[15] = 1.0f;

    glMatrixMode(GL_PROJECTION);
    glLoadMatrixf(proj);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
}

/* 相机投影：view 坐标以相机中心为原点，范围是
 *   [-visible_width/2, +visible_width/2] x [-view_height/2, +view_height/2]
 * 所以 proj 里没有平移项。 */
static void upload_camera_projection(my_camera* camera,
                                     int pixel_w, int pixel_h) {
    float visible_h = (float)my_camera_view_height(camera);
    float visible_w = visible_h * (float)pixel_w / (float)pixel_h;
    float proj[16];

    memset(proj, 0, sizeof(proj));
    proj[0] = 2.0f / visible_w;
    proj[5] = 2.0f / visible_h;
    proj[10] = 1.0f;
    proj[15] = 1.0f;

    glMatrixMode(GL_PROJECTION);
    glLoadMatrixf(proj);
    glMatrixMode(GL_MODELVIEW);
}

static void upload_camera_view(my_camera* camera) {
    my_mat2x3 view;
    float transform[16];

    my_camera_view_matrix(camera, &view);
    memset(transform, 0, sizeof(transform));
    transform[0] = (float)view.a;
    transform[1] = (float)view.b;
    transform[4] = (float)view.c;
    transform[5] = (float)view.d;
    transform[10] = 1.0f;
    transform[12] = (float)view.e;
    transform[13] = (float)view.f;
    transform[15] = 1.0f;

    glMatrixMode(GL_MODELVIEW);
    glLoadMatrixf(transform);
}

/* --------------------------------------------------------------------------
 * 帧开始：视口 + 投影 + 状态
 * -------------------------------------------------------------------------- */
int my_renderer_begin(my_renderer* self, int clear) {
    if (self == NULL || !my_window_valid(self->window)) {
        return MY_EINVAL;
    }
    if (my_window_make_current(self->window) != MY_OK) {
        return MY_EINVAL;
    }

    glDisable(GL_SCISSOR_TEST);
    glViewport(0, 0, self->window->pixel_width, self->window->pixel_height);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_LIGHTING);
    glDisable(GL_ALPHA_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_MULTISAMPLE);       /* 有 MSAA 缓冲时平滑几何边缘 */

    glEnable(GL_TEXTURE_2D);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glShadeModel(GL_SMOOTH);
    glBindTexture(GL_TEXTURE_2D, self->white);
    upload_window_projection(self);

    self->objects = 0;
    self->calls = 0;
    self->vert_count = 0;
    self->batch_texture = 0;
    self->cull_enabled = 0;

    if (clear) {
        glClearColor(0.07f, 0.08f, 0.10f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
    }
    return MY_OK;
}

void my_renderer_end(my_renderer* self) {
    if (self == NULL) {
        return;
    }
    /* 正常路径在 draw_subtree / draw_lines 内已经 flush；这里兜底。 */
    batch_flush(self, GL_TRIANGLES);
    self->cull_enabled = 0;
    glDisable(GL_SCISSOR_TEST);
    glDisableClientState(GL_VERTEX_ARRAY);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_COLOR_ARRAY);
    glDisable(GL_TEXTURE_2D);
}

/* --------------------------------------------------------------------------
 * 相机 pass
 * -------------------------------------------------------------------------- */
int my_renderer_begin_camera(my_renderer* self, my_camera* camera,
                             double px, double py, double pw, double ph,
                             int clear) {
    double x0;
    double y0;
    double x1;
    double y1;
    int vx;
    int vy;
    int vw;
    int vh;

    if (self == NULL || !my_window_valid(self->window) ||
        !my_camera_valid(camera) || pw <= 0.0 || ph <= 0.0) {
        return MY_EINVAL;
    }
    if (my_window_make_current(self->window) != MY_OK) {
        return MY_EINVAL;
    }

    x0 = px;
    y0 = py;
    x1 = px + pw;
    y1 = py + ph;
    if (x0 < 0.0) x0 = 0.0;
    if (y0 < 0.0) y0 = 0.0;
    if (x1 > (double)self->window->pixel_width) {
        x1 = (double)self->window->pixel_width;
    }
    if (y1 > (double)self->window->pixel_height) {
        y1 = (double)self->window->pixel_height;
    }
    if (x1 <= x0 || y1 <= y0) {
        return MY_EINVAL;
    }

    vx = (int)floor(x0);
    vy = (int)floor(y0);
    vw = (int)ceil(x1) - vx;
    vh = (int)ceil(y1) - vy;
    if (vw <= 0 || vh <= 0) {
        return MY_EINVAL;
    }

    glViewport(vx, self->window->pixel_height - (vy + vh), vw, vh);
    glEnable(GL_SCISSOR_TEST);
    glScissor(vx, self->window->pixel_height - (vy + vh), vw, vh);

    if (clear) {
        glClearColor((float)camera->clear_r, (float)camera->clear_g,
                     (float)camera->clear_b, (float)camera->clear_a);
        glClear(GL_COLOR_BUFFER_BIT);
    }

    upload_camera_projection(camera, vw, vh);
    upload_camera_view(camera);

    {
        my_mat2x3 camera_world;
        double length;

        my_game_obj_world_matrix(&camera->base, &camera_world);
        length = hypot(camera_world.a, camera_world.b);
        self->cull_cx = camera_world.e;
        self->cull_cy = camera_world.f;
        if (length > 1e-12) {
            self->cull_c = camera_world.a / length;
            self->cull_s = camera_world.b / length;
        } else {
            self->cull_c = 1.0;
            self->cull_s = 0.0;
        }
        self->cull_half_h = camera->view_height * 0.5;
        self->cull_half_w = self->cull_half_h * (double)vw / (double)vh;
        self->cull_enabled = 1;
    }
    return MY_OK;
}

void my_renderer_end_camera(my_renderer* self) {
    if (self == NULL || !my_window_valid(self->window)) {
        return;
    }
    if (self->vert_count > 0) {
        /* 相机 pass 结束时不应有未提交的对象批次；如有则先提交。 */
        batch_flush(self, GL_TRIANGLES);
    }
    self->cull_enabled = 0;
    glDisable(GL_SCISSOR_TEST);
    glViewport(0, 0, self->window->pixel_width, self->window->pixel_height);
    upload_window_projection(self);
}

int my_renderer_draw_world(my_renderer* self, my_game_obj* world) {
    if (!my_game_obj_valid(world)) {
        return -MY_EINVAL;
    }
    return draw_subtree(self, world, 0);
}

int my_renderer_draw_camera(my_renderer* self, my_camera* camera,
                            my_game_obj* world, double px, double py,
                            double pw, double ph) {
    int count;

    if (my_renderer_begin_camera(self, camera, px, py, pw, ph, 1) != MY_OK) {
        return -MY_EINVAL;
    }
    count = my_renderer_draw_world(self, world);
    my_renderer_end_camera(self);
    return count;
}

int my_renderer_draw_ui(my_renderer* self, my_ui_node* root) {
    my_ui_draw_item* items;
    int count;
    int i;
    int drawn = 0;

    if (self == NULL || !my_window_valid(self->window) ||
        !my_ui_node_valid(root)) {
        return -MY_EINVAL;
    }
    if (my_window_make_current(self->window) != MY_OK) {
        return -MY_EINVAL;
    }
    self->cull_enabled = 0;
    glDisable(GL_SCISSOR_TEST);
    glViewport(0, 0, self->window->pixel_width, self->window->pixel_height);
    upload_ui_projection(self);

    self->ui_item_count = 0;
    if (!ui_collect(self, root, 0)) {
        return -MY_ENOMEM;
    }
    items = self->ui_items;
    count = self->ui_item_count;
    if (count > 1) {
        qsort(items, (size_t)count, sizeof(items[0]), ui_compare_items);
    }
    for (i = 0; i < count; i++) {
        int appended = ui_batch_append(self, items[i].node);

        if (appended < 0) {
            batch_flush(self, GL_TRIANGLES);
            return -MY_ENOMEM;
        }
        if (appended > 0) {
            drawn++;
        }
    }
    batch_flush(self, GL_TRIANGLES);
    return drawn;
}

/* --------------------------------------------------------------------------
 * 批处理：顶点先变换到世界空间，按连续纹理段提交
 * -------------------------------------------------------------------------- */
static int batch_reserve(my_renderer* self, int extra) {
    int needed;
    int capacity;
    my_batch_vertex* grown;

    needed = self->vert_count + extra;
    if (needed <= self->vert_capacity) {
        return 1;
    }
    capacity = self->vert_capacity > 0 ? self->vert_capacity * 2 : 1024;
    if (capacity < needed) {
        capacity = needed;
    }
    grown = (my_batch_vertex*)realloc(
        self->verts, (size_t)capacity * sizeof(*grown));
    if (grown == NULL) {
        return 0;
    }
    self->verts = grown;
    self->vert_capacity = capacity;
    return 1;
}

static void batch_flush(my_renderer* self, GLenum mode) {
    if (self->vert_count <= 0) {
        return;
    }
    glBindTexture(GL_TEXTURE_2D, self->batch_texture != 0
                                     ? self->batch_texture
                                     : self->white);
    glEnableClientState(GL_VERTEX_ARRAY);
    glVertexPointer(2, GL_FLOAT, (GLsizei)sizeof(my_batch_vertex),
                    &self->verts[0].x);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glTexCoordPointer(2, GL_FLOAT, (GLsizei)sizeof(my_batch_vertex),
                      &self->verts[0].u);
    glEnableClientState(GL_COLOR_ARRAY);
    glColorPointer(4, GL_FLOAT, (GLsizei)sizeof(my_batch_vertex),
                   &self->verts[0].r);
    glDrawArrays(mode, 0, self->vert_count);
    glDisableClientState(GL_VERTEX_ARRAY);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_COLOR_ARRAY);
    self->calls++;
    self->vert_count = 0;
    self->batch_texture = 0;
}

static void batch_vertex(my_batch_vertex* v, double x, double y,
                         double u, double vv, const my_render_props* props) {
    v->x = (float)x;
    v->y = (float)y;
    v->u = (float)u;
    v->v = (float)vv;
    v->r = (float)props->r;
    v->g = (float)props->g;
    v->b = (float)props->b;
    v->a = (float)props->a;
}

/* 返回 1 = 已加入批次，0 = 按条件跳过，-1 = 内存不足。 */
static int batch_append(my_renderer* self, my_game_obj* obj) {
    my_mat2x3 world;
    my_render_props* props;
    my_batch_vertex* v;
    double x0;
    double x1;
    double y0;
    double y1;
    double u0;
    double u1;
    double v0;
    double v1;
    double p[4][2];
    unsigned int texture;

    if (self == NULL || !my_game_obj_valid(obj)) {
        return 0;
    }
    if (obj->visible == 0 || obj->width <= 0.0 || obj->height <= 0.0) {
        return 0;
    }
    props = &obj->render;
    if (props->a <= 0.0) {
        return 0;
    }

    texture = self->white;
    if (props->texture != NULL) {
        unsigned int id = my_texture_id(props->texture);
        if (id != 0) {
            texture = id;
        }
    }
    if (self->vert_count > 0 && self->batch_texture != texture) {
        batch_flush(self, GL_TRIANGLES);
    }
    if (!batch_reserve(self, 6)) {
        return -1;
    }

    x0 = -obj->anchor_x * obj->width;
    y0 = -obj->anchor_y * obj->height;
    x1 = x0 + obj->width;
    y1 = y0 + obj->height;

    u0 = props->u0;
    u1 = props->u1;
    v0 = props->v0;
    v1 = props->v1;
    if ((props->flags & MY_RF_FLIP_X) != 0u) {
        double tmp = u0;
        u0 = u1;
        u1 = tmp;
    }
    if ((props->flags & MY_RF_FLIP_Y) != 0u) {
        double tmp = v0;
        v0 = v1;
        v1 = tmp;
    }

    my_game_obj_world_matrix(obj, &world);
    p[0][0] = world.a * x0 + world.c * y0 + world.e;
    p[0][1] = world.b * x0 + world.d * y0 + world.f;
    p[1][0] = world.a * x1 + world.c * y0 + world.e;
    p[1][1] = world.b * x1 + world.d * y0 + world.f;
    p[2][0] = world.a * x0 + world.c * y1 + world.e;
    p[2][1] = world.b * x0 + world.d * y1 + world.f;
    p[3][0] = world.a * x1 + world.c * y1 + world.e;
    p[3][1] = world.b * x1 + world.d * y1 + world.f;

    v = &self->verts[self->vert_count];
    batch_vertex(&v[0], p[0][0], p[0][1], u0, v0, props);
    batch_vertex(&v[1], p[1][0], p[1][1], u1, v0, props);
    batch_vertex(&v[2], p[2][0], p[2][1], u0, v1, props);
    batch_vertex(&v[3], p[1][0], p[1][1], u1, v0, props);
    batch_vertex(&v[4], p[2][0], p[2][1], u0, v1, props);
    batch_vertex(&v[5], p[3][0], p[3][1], u1, v1, props);
    self->vert_count += 6;
    self->batch_texture = texture;
    self->objects++;
    return 1;
}

void my_renderer_draw_object(my_renderer* self, my_game_obj* obj) {
    int appended;

    if (self == NULL || !my_game_obj_valid(obj)) {
        return;
    }
    batch_flush(self, GL_TRIANGLES);
    appended = batch_append(self, obj);
    if (appended > 0) {
        batch_flush(self, GL_TRIANGLES);
    }
}

/* --------------------------------------------------------------------------
 * UI 收集与绘制（像素坐标，左上原点，y 向下）
 * -------------------------------------------------------------------------- */
static int ui_push_item(my_renderer* self, my_ui_node* node) {
    my_ui_draw_item* items;
    int capacity;

    if (self->ui_item_count == self->ui_item_capacity) {
        capacity = self->ui_item_capacity != 0 ? self->ui_item_capacity * 2 : 64;
        items = (my_ui_draw_item*)realloc(
            self->ui_items, (size_t)capacity * sizeof(*items));
        if (items == NULL) {
            return 0;
        }
        self->ui_items = items;
        self->ui_item_capacity = capacity;
    }
    self->ui_items[self->ui_item_count].node = node;
    self->ui_items[self->ui_item_count].z = node->world_z;
    self->ui_items[self->ui_item_count].seq = self->ui_item_count;
    self->ui_item_count++;
    return 1;
}

static int ui_collect(my_renderer* self, my_ui_node* node, int include_self) {
    my_ui_node* child;

    if (node == NULL || !my_ui_node_valid(node) || node->visible == 0) {
        return 1;
    }
    if (include_self != 0 && node->pw > 0.0 && node->ph > 0.0 &&
        node->render.a > 0.0) {
        if (!ui_push_item(self, node)) {
            return 0;
        }
    }
    for (child = my_ui_node_first_child(node); child != NULL;
         child = my_ui_node_next_sibling(child)) {
        if (!ui_collect(self, child, 1)) {
            return 0;
        }
    }
    return 1;
}

static int ui_compare_items(const void* lhs, const void* rhs) {
    const my_ui_draw_item* a = (const my_ui_draw_item*)lhs;
    const my_ui_draw_item* b = (const my_ui_draw_item*)rhs;

    if (a->z < b->z) return -1;
    if (a->z > b->z) return 1;
    return a->seq - b->seq;
}

static int ui_batch_append(my_renderer* self, my_ui_node* node) {
    my_render_props* props;
    my_batch_vertex* v;
    double x0;
    double y0;
    double x1;
    double y1;
    double u0;
    double u1;
    double v0;
    double v1;
    unsigned int texture;

    if (self == NULL || !my_ui_node_valid(node)) {
        return 0;
    }
    if (node->visible == 0 || node->pw <= 0.0 || node->ph <= 0.0) {
        return 0;
    }
    props = &node->render;
    if (props->a <= 0.0) {
        return 0;
    }

    texture = self->white;
    if (props->texture != NULL) {
        unsigned int id = my_texture_id(props->texture);

        if (id != 0) {
            texture = id;
        }
    }
    if (self->vert_count > 0 && self->batch_texture != texture) {
        batch_flush(self, GL_TRIANGLES);
    }
    if (!batch_reserve(self, 6)) {
        return -1;
    }

    x0 = node->px;
    y0 = node->py;
    x1 = node->px + node->pw;
    y1 = node->py + node->ph;
    u0 = props->u0;
    u1 = props->u1;
    v0 = props->v0;
    v1 = props->v1;
    if ((props->flags & MY_RF_FLIP_X) != 0u) {
        double tmp = u0;
        u0 = u1;
        u1 = tmp;
    }
    if ((props->flags & MY_RF_FLIP_Y) != 0u) {
        double tmp = v0;
        v0 = v1;
        v1 = tmp;
    }

    v = &self->verts[self->vert_count];
    /* y 向下：屏幕上边对应纹理 v1，下边对应 v0。 */
    batch_vertex(&v[0], x0, y0, u0, v1, props);
    batch_vertex(&v[1], x1, y0, u1, v1, props);
    batch_vertex(&v[2], x0, y1, u0, v0, props);
    batch_vertex(&v[3], x1, y0, u1, v1, props);
    batch_vertex(&v[4], x0, y1, u0, v0, props);
    batch_vertex(&v[5], x1, y1, u1, v0, props);
    self->vert_count += 6;
    self->batch_texture = texture;
    self->objects++;
    return 1;
}

/* --------------------------------------------------------------------------
 * 调试线段（世界坐标，不走对象变换）
 * -------------------------------------------------------------------------- */
void my_renderer_draw_lines(my_renderer* self, const double* points, int count,
                            double r, double g, double b, double a) {
    int i;

    if (self == NULL || points == NULL || count < 2) {
        return;
    }
    batch_flush(self, GL_TRIANGLES);
    if (!batch_reserve(self, count)) {
        return;
    }
    for (i = 0; i < count; i++) {
        my_batch_vertex* v = &self->verts[self->vert_count + i];
        v->x = (float)points[i * 2];
        v->y = (float)points[i * 2 + 1];
        v->u = 0.0f;
        v->v = 0.0f;
        v->r = (float)r;
        v->g = (float)g;
        v->b = (float)b;
        v->a = (float)a;
    }
    self->vert_count += count;
    self->batch_texture = self->white;
    batch_flush(self, GL_LINES);
}

/* --------------------------------------------------------------------------
 * 场景收集 + 排序 + 绘制
 * -------------------------------------------------------------------------- */
static int push_item(my_renderer* self, my_game_obj* obj) {
    my_draw_item* items;
    int capacity;

    if (self->item_count == self->item_capacity) {
        capacity = self->item_capacity != 0 ? self->item_capacity * 2 : 64;
        items = (my_draw_item*)realloc(self->items,
                                       (size_t)capacity * sizeof(*items));
        if (items == NULL) {
            return 0;
        }
        self->items = items;
        self->item_capacity = capacity;
    }

    self->items[self->item_count].obj = obj;
    self->items[self->item_count].z = obj->world_z;
    self->items[self->item_count].seq = self->item_count;
    self->item_count++;
    return 1;
}

static int object_in_view(my_renderer* self, my_game_obj* obj,
                          const my_mat2x3* world) {
    double lx;
    double ly;
    double wx;
    double wy;
    double dx;
    double dy;
    double vx;
    double vy;
    double sx2;
    double sy2;
    double scale2;
    double radius2;
    double ex;
    double ey;

    if (!self->cull_enabled) {
        return 1;
    }
    if (obj->visible == 0 || obj->width <= 0.0 || obj->height <= 0.0 ||
        obj->render.a <= 0.0) {
        return 0;
    }

    lx = obj->width * (0.5 - obj->anchor_x);
    ly = obj->height * (0.5 - obj->anchor_y);
    wx = world->a * lx + world->c * ly + world->e;
    wy = world->b * lx + world->d * ly + world->f;

    dx = wx - self->cull_cx;
    dy = wy - self->cull_cy;
    vx = self->cull_c * dx + self->cull_s * dy;
    vy = -self->cull_s * dx + self->cull_c * dy;

    /* 用平方半径比较，避免每个对象调用 sqrt/hypot。 */
    sx2 = world->a * world->a + world->b * world->b;
    sy2 = world->c * world->c + world->d * world->d;
    scale2 = sx2 > sy2 ? sx2 : sy2;
    radius2 = 0.25 * (obj->width * obj->width +
                      obj->height * obj->height) * scale2;
    ex = fabs(vx) - self->cull_half_w;
    if (ex > 0.0 && ex * ex > radius2) {
        return 0;
    }
    ey = fabs(vy) - self->cull_half_h;
    if (ey > 0.0 && ey * ey > radius2) {
        return 0;
    }
    return 1;
}

static int collect(my_renderer* self, my_game_obj* obj, int include_self) {
    my_object* child;

    if (obj == NULL || !my_game_obj_valid(obj)) {
        return MY_OK;
    }
    if (obj->visible == 0) {
        return MY_OK;
    }

    if (include_self != 0) {
        my_mat2x3 world;

        my_game_obj_world_matrix(obj, &world);
        if (object_in_view(self, obj, &world)) {
            if (!push_item(self, obj)) {
                return -MY_ENOMEM;
            }
        }
    }

    child = my_object_first_child(&obj->base);
    while (child != NULL) {
        int ret;
        my_game_obj* game = MY_CONTAINER_OF(child, my_game_obj, base);

        ret = collect(self, game, 1);
        if (ret != MY_OK) {
            return ret;
        }
        child = my_object_next_sibling(child);
    }
    return MY_OK;
}

static int compare_items(const void* lhs, const void* rhs) {
    const my_draw_item* a = (const my_draw_item*)lhs;
    const my_draw_item* b = (const my_draw_item*)rhs;

    if (a->z < b->z) {
        return -1;
    }
    if (a->z > b->z) {
        return 1;
    }
    return a->seq - b->seq;
}

static int draw_subtree(my_renderer* self, my_game_obj* root, int include_self) {
    int count;
    int i;
    int ret;
    int drawn = 0;

    if (self == NULL) {
        return -MY_EINVAL;
    }

    self->item_count = 0;
    ret = collect(self, root, include_self);
    if (ret != MY_OK) {
        return ret;
    }

    count = self->item_count;
    if (count > 1) {
        qsort(self->items, (size_t)count, sizeof(self->items[0]), compare_items);
    }
    for (i = 0; i < count; i++) {
        int appended = batch_append(self, self->items[i].obj);

        if (appended < 0) {
            batch_flush(self, GL_TRIANGLES);
            return -MY_ENOMEM;
        }
        if (appended > 0) {
            drawn++;
        }
    }
    batch_flush(self, GL_TRIANGLES);
    return drawn;
}

int my_renderer_draw_tree(my_renderer* self, my_game_obj* root) {
    return draw_subtree(self, root, 1);
}

int my_renderer_draw_children(my_renderer* self, my_game_obj* root) {
    return draw_subtree(self, root, 0);
}

/* --------------------------------------------------------------------------
 * 截图
 * -------------------------------------------------------------------------- */
int my_renderer_screenshot(my_renderer* self, const char* path) {
    unsigned char* pixels;
    SDL_Surface* surface;
    size_t row_bytes;
    int width;
    int height;
    int y;
    int saved;

    if (self == NULL || !my_window_valid(self->window) || path == NULL) {
        return MY_EINVAL;
    }
    width = self->window->pixel_width;
    height = self->window->pixel_height;
    if (width <= 0 || height <= 0) {
        return MY_EINVAL;
    }
    if (my_window_make_current(self->window) != MY_OK) {
        return MY_EINVAL;
    }

    row_bytes = (size_t)width * 3u;
    pixels = (unsigned char*)malloc(row_bytes * (size_t)height);
    if (pixels == NULL) {
        SDL_SetError("my_renderer_screenshot: out of memory");
        return MY_ENOMEM;
    }

    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    while (glGetError() != GL_NO_ERROR) {
        /* 清掉之前 pass 可能留下的错误，避免误判本次读取失败。 */
    }
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);

    if (glGetError() != GL_NO_ERROR) {
        SDL_SetError("my_renderer_screenshot: glReadPixels failed");
        free(pixels);
        return MY_EINVAL;
    }

    surface = SDL_CreateRGBSurfaceWithFormat(0, width, height, 24,
                                             SDL_PIXELFORMAT_RGB24);
    if (surface == NULL) {
        free(pixels);
        return MY_EINVAL;
    }
    if (SDL_LockSurface(surface) != 0) {
        SDL_FreeSurface(surface);
        free(pixels);
        return MY_EINVAL;
    }

    /* OpenGL 原点在左下，SDL 表面原点在左上，按行翻转。 */
    for (y = 0; y < height; y++) {
        memcpy((unsigned char*)surface->pixels + (size_t)y * surface->pitch,
               pixels + (size_t)(height - 1 - y) * row_bytes,
               row_bytes);
    }
    SDL_UnlockSurface(surface);

    saved = IMG_SavePNG(surface, path);
    SDL_FreeSurface(surface);
    free(pixels);
    return saved == 0 ? MY_OK : MY_EINVAL;
}

/* --------------------------------------------------------------------------
 * 查询
 * -------------------------------------------------------------------------- */
int my_renderer_object_count(const my_renderer* self) {
    return self != NULL ? self->objects : 0;
}

int my_renderer_draw_calls(const my_renderer* self) {
    return self != NULL ? self->calls : 0;
}

const char* my_renderer_gl_version(const my_renderer* self) {
    return self != NULL ? self->version : "";
}

const char* my_renderer_gl_renderer(const my_renderer* self) {
    return self != NULL ? self->renderer : "";
}
