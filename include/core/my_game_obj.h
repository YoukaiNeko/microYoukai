/* ===========================================================================
 * include/core/my_game_obj.h - my_game_obj：2D 世界树中的几何节点
 *
 * 坐标：局部/世界坐标单位均为米，double；像素只用于 UI 和相机显示区域。
 *
 * 行为回调（init/flush/render/event）在 my_game_obj_ops 里，不在 my_object。
 * 继承：派生类型把 my_game_obj 放在首成员，偏移 0。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_GAME_OBJ_H
#define MICRO_YOUKAI_MY_GAME_OBJ_H

#include "my_object.h"
#include "my_render_types.h"

#define MY_GAME_OBJ_MAGIC 0x4D59474Fu /* 'MYGO' */
#define MY_WORLD_MAGIC    0x4D59574Fu /* 'MYWD' */

typedef struct my_game_obj     my_game_obj;
typedef struct my_world        my_world;
typedef struct my_game_obj_ops my_game_obj_ops;

/* --------------------------------------------------------------------------
 * 世界对象行为表
 * -------------------------------------------------------------------------- */
struct my_game_obj_ops {
    const my_object_type* type;     /* 必须非空；type->release 负责整块内存 */
    int  (*init)(my_game_obj* self);
    int  (*flush)(my_game_obj* self, float delta);
    void (*render)(my_game_obj* self);
    int  (*event)(my_game_obj* self, struct my_event* ev);
};

struct my_game_obj {
    my_object base;                 /* R1：必须是首成员 */
    const my_game_obj_ops* ops;     /* 世界行为表 */

    /* 局部变换（相对父节点，米/度） */
    double x, y, z;
    double rz;
    double sx, sy;

    double width, height;           /* 米 */
    double anchor_x, anchor_y;      /* 0..1，默认 0.5/0.5 */

    my_render_props render;
    int visible;
    int pickable;

    my_mat2x3 world;
    double world_z;
    int world_dirty;

    uint32_t magic;
};

/* 世界根节点。语义上是 my_game_obj，但用独立类型名便于日志和文档。 */
struct my_world {
    my_game_obj base;
    uint32_t magic;
};

_Static_assert(offsetof(my_game_obj, base) == 0,
               "my_game_obj: base must be the first member");
_Static_assert(offsetof(my_world, base) == 0,
               "my_world: base must be the first member");

/* ==========================================================================
 * 构造与销毁
 * ========================================================================== */
my_game_obj* my_game_obj_new(const char* name, double width, double height);
int my_game_obj_init(my_game_obj* self, const my_game_obj_ops* ops,
                     const char* name, double width, double height);
int my_game_obj_valid(const my_game_obj* self);
const my_game_obj_ops* my_game_obj_default_ops(void);

/* 世界根：0 尺寸、不绘制自身、不参与拾取。 */
my_world* my_world_new(const char* name);
my_world* my_world_from_game_obj(my_game_obj* obj);
int my_world_valid(const my_world* self);
void my_world_destroy(my_world* self);

/* ==========================================================================
 * 分支行为
 * ========================================================================== */
int  my_game_obj_activate(my_game_obj* self);
int  my_game_obj_flush(my_game_obj* self, float delta);
void my_game_obj_render(my_game_obj* self);
int  my_game_obj_event(my_game_obj* self, struct my_event* ev);

/* ==========================================================================
 * 局部变换
 * ========================================================================== */
void my_game_obj_set_position(my_game_obj* self, double x, double y);
void my_game_obj_set_z(my_game_obj* self, double z);
void my_game_obj_set_rotation(my_game_obj* self, double degrees);
void my_game_obj_set_scale(my_game_obj* self, double sx, double sy);
void my_game_obj_set_size(my_game_obj* self, double width, double height);
void my_game_obj_set_anchor(my_game_obj* self, double anchor_x, double anchor_y);
void my_game_obj_set_texture(my_game_obj* self, my_texture* texture);
my_texture* my_game_obj_texture(const my_game_obj* self);
void my_game_obj_set_color(my_game_obj* self, double r, double g, double b, double a);
void my_game_obj_set_uv(my_game_obj* self, double u0, double v0, double u1, double v1);
void my_game_obj_set_flip(my_game_obj* self, int flip_x, int flip_y);
void my_game_obj_set_alpha(my_game_obj* self, double alpha);
void my_game_obj_set_visible(my_game_obj* self, int visible);
int  my_game_obj_visible(const my_game_obj* self);
void my_game_obj_set_pickable(my_game_obj* self, int pickable);
int  my_game_obj_pickable(const my_game_obj* self);
void my_game_obj_mark_dirty(my_game_obj* self);

/* ==========================================================================
 * 世界变换（米）
 * ========================================================================== */
void   my_game_obj_world_matrix(my_game_obj* self, my_mat2x3* out);
double my_game_obj_world_x(my_game_obj* self);
double my_game_obj_world_y(my_game_obj* self);
double my_game_obj_world_z(my_game_obj* self);
double my_game_obj_world_rotation(my_game_obj* self);
void   my_game_obj_world_scale(my_game_obj* self, double* sx, double* sy);
void   my_game_obj_world_to_local(my_game_obj* self, double wx, double wy,
                                  double* lx, double* ly);
int    my_game_obj_contains(my_game_obj* self, double wx, double wy);

/* ==========================================================================
 * 世界树（所有节点必须是 my_game_obj 派生）
 * ========================================================================== */
my_game_obj* my_game_obj_parent(const my_game_obj* self);
my_game_obj* my_game_obj_first_child(const my_game_obj* self);
my_game_obj* my_game_obj_next_sibling(const my_game_obj* self);
int my_game_obj_add_child(my_game_obj* parent, my_game_obj* child);
int my_game_obj_del_child(my_game_obj* child);

#endif /* MICRO_YOUKAI_MY_GAME_OBJ_H */
