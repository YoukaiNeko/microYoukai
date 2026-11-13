/* ===========================================================================
 * include/core/my_ui_node.h - 像素空间 UI 节点的纯几何/渲染基类
 *
 * 坐标：
 *   - rect 是相对父节点可用区域的像素矩形；
 *   - px/py/pw/ph 是布局后的窗口绝对像素矩形（左上原点）；
 *   - 不再经过“像素/米”换算。
 *
 * UI 树只包含 my_ui_node 派生类型；世界树只包含 my_game_obj 派生类型。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_UI_NODE_H
#define MICRO_YOUKAI_MY_UI_NODE_H

#include "my_object.h"
#include "my_render_types.h"

#define MY_UI_NODE_MAGIC 0x4D59554Eu /* 'MYUN' */

typedef struct my_ui_node      my_ui_node;
typedef struct my_ui_node_ops  my_ui_node_ops;
typedef struct my_ui_rect      my_ui_rect;

struct my_ui_rect {
    double x, y;        /* 相对父节点可用区域的像素偏移 */
    double w, h;        /* 像素尺寸 */
    double ax, ay;      /* 0=左/上，0.5=中，1=右/下 */
};

void my_ui_rect_init(my_ui_rect* self, double x, double y, double w, double h);
void my_ui_rect_set_pos(my_ui_rect* self, double x, double y);
void my_ui_rect_set_size(my_ui_rect* self, double w, double h);
void my_ui_rect_set_anchor(my_ui_rect* self, double ax, double ay);

/* UI 节点行为表；render 由渲染器按通用矩形处理，不需要每个控件重复。 */
struct my_ui_node_ops {
    const my_object_type* type;     /* 必须非空；type->release 负责整块内存 */
    int  (*init)(my_ui_node* self);
    void (*layout)(my_ui_node* self);
    int  (*event)(my_ui_node* self, struct my_event* ev);
};

struct my_ui_node {
    my_object base;                 /* R1：首成员 */
    const my_ui_node_ops* ops;

    my_ui_rect rect;                /* 局部像素布局 */
    double px, py, pw, ph;          /* 绝对像素矩形，布局后有效 */
    double z;                       /* 相对父节点的排序值 */
    double world_z;                 /* 布局后的绝对排序值 */

    my_render_props render;
    int visible;
    int pickable;

    uint32_t magic;
};

_Static_assert(offsetof(my_ui_node, base) == 0,
               "my_ui_node: base must be the first member");

/* ==========================================================================
 * 构造/生命周期
 * ========================================================================== */
my_ui_node* my_ui_node_new(const my_ui_node_ops* ops, const char* name);
int my_ui_node_init(my_ui_node* self, const my_ui_node_ops* ops,
                    const char* name);
int my_ui_node_valid(const my_ui_node* self);
const my_ui_node_ops* my_ui_node_ops_default(void);

/* 派生 release 的公共尾部：纹理、事件弱引用、对象本体。 */
void my_ui_node_free(my_ui_node* self);

/* ==========================================================================
 * 树与布局
 * ========================================================================== */
my_ui_node* my_ui_node_parent(const my_ui_node* self);
my_ui_node* my_ui_node_first_child(const my_ui_node* self);
my_ui_node* my_ui_node_next_sibling(const my_ui_node* self);
int my_ui_node_add_child(my_ui_node* parent, my_ui_node* child);
int my_ui_node_del_child(my_ui_node* child);

/* 深度优先布局：先让自身 ops->layout 更新 rect，再换算绝对矩形，最后子节点。 */
void my_ui_node_layout(my_ui_node* self);
void my_ui_node_layout_children(my_ui_node* self);

/* ==========================================================================
 * 属性
 * ========================================================================== */
void my_ui_node_set_rect(my_ui_node* self, double x, double y, double w, double h);
void my_ui_node_set_position(my_ui_node* self, double x, double y);
void my_ui_node_set_size(my_ui_node* self, double w, double h);
void my_ui_node_set_anchor(my_ui_node* self, double ax, double ay);
void my_ui_node_set_z(my_ui_node* self, double z);
void my_ui_node_set_visible(my_ui_node* self, int visible);
int  my_ui_node_visible(const my_ui_node* self);
void my_ui_node_set_pickable(my_ui_node* self, int pickable);
int  my_ui_node_pickable(const my_ui_node* self);

void my_ui_node_set_texture(my_ui_node* self, my_texture* texture);
my_texture* my_ui_node_texture(const my_ui_node* self);
void my_ui_node_set_color(my_ui_node* self, double r, double g, double b, double a);
void my_ui_node_set_alpha(my_ui_node* self, double alpha);
void my_ui_node_set_uv(my_ui_node* self, double u0, double v0, double u1, double v1);
void my_ui_node_set_flip(my_ui_node* self, int flip_x, int flip_y);

/* 绝对像素矩形/命中测试 */
void my_ui_node_pixel_rect(const my_ui_node* self, double* px, double* py,
                           double* pw, double* ph);
int  my_ui_node_contains(const my_ui_node* self, double px, double py);
double my_ui_node_world_z(const my_ui_node* self);
int  my_ui_node_event(my_ui_node* self, struct my_event* ev);

#endif /* MICRO_YOUKAI_MY_UI_NODE_H */
