/* ===========================================================================
 * include/my_game_obj.h - my_game_obj：场景树中的几何节点
 *
 * 坐标约定（全引擎统一）：
 *   - 局部坐标：相对父节点，单位**米**，double
 *   - 世界坐标：全局，单位**米**，double，由父链缓动计算
 *   - 像素坐标：只在渲染/鼠标交互时用 ppm = 像素/米 换算
 *   窗口像素尺寸变化不会改变任何对象的 width/height（它们是米）。
 *
 * 变换语义（2D 仿射矩阵，行向量约定）：
 *   x' = a*x + c*y + e
 *   y' = b*x + d*y + f
 * 局部矩阵由 (x, y, rz, sx, sy) 生成；世界矩阵 = 父世界矩阵 ∘ 局部矩阵。
 * 旋转单位是**度**（degree），逆时针为正。
 *
 * 继承：my_window 以本结构体为首成员，因此可直接向上转型。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_GAME_OBJ_H
#define MICRO_YOUKAI_MY_GAME_OBJ_H

#include "my_object.h"

#define MY_GAME_OBJ_MAGIC 0x4D59474Fu /* 'MYGO' */

typedef struct my_game_obj     my_game_obj;
typedef struct my_mat2x3      my_mat2x3;
typedef struct my_texture     my_texture;
typedef struct my_render_props my_render_props;

/* --------------------------------------------------------------------------
 * 2D 仿射矩阵：以数据形式表示变换，不引入 C++ 抽象
 * -------------------------------------------------------------------------- */
struct my_mat2x3 {
    double a, b;    /* x 轴的像 */
    double c, d;    /* y 轴的像 */
    double e, f;    /* 平移（米） */
};

/* --------------------------------------------------------------------------
 * 渲染属性：渲染器需要的全部"外观"数据，值嵌入 my_game_obj
 *   - texture：强引用（渲染器用 my_texture_id 取 GL 句柄）；NULL = 无纹理
 *   - r/g/b/a：染色与透明度，默认 1；无纹理时表示纯色矩形
 *   - u0..v1：UV 矩形；设置纹理时默认覆盖内容矩形（POT 留白除外），
 *     图集/精灵表可用 my_game_obj_set_uv 覆盖
 *   - flags：MY_RF_FLIP_X / MY_RF_FLIP_Y，只翻转 UV，不改变顶点
 * -------------------------------------------------------------------------- */
struct my_render_props {
    my_texture* texture;
    double r, g, b, a;
    double u0, v0, u1, v1;
    unsigned int flags;
};

#define MY_RF_FLIP_X (1u << 0)
#define MY_RF_FLIP_Y (1u << 1)

struct my_game_obj {
    my_object base;                 /* R1：必须是首成员 */

    /* ---- 局部变换（相对父节点，单位米/度）---- */
    double x, y, z;                 /* z 只参与同层排序，单位米 */
    double rz;                      /* 旋转，单位度 */
    double sx, sy;                  /* 缩放，默认 1.0 */

    /* ---- 尺寸（米）---- */
    double width, height;

    /* ---- 锚点（0..1，默认中心 0.5/0.5）---- */
    double anchor_x, anchor_y;

    /* ---- 渲染属性 ---- */
    my_render_props render;         /* 纹理/颜色/UV/翻转 */
    int visible;                    /* 0 = 连同子树跳过渲染 */
    int pickable;                   /* 0 = 不参与命中测试（UI 文字/装饰） */

    /* ---- 世界变换缓存（R：脏标记 + 父链递归标脏）---- */
    my_mat2x3 world;
    double world_z;
    int world_dirty;

    uint32_t magic;
};

/* R1 的编译期保证：基类必须位于偏移 0。若 base 被移动到其他偏移，
 * 此处会产生编译错误，而不是在运行期得到错误地址。 */
_Static_assert(offsetof(my_game_obj, base) == 0,
               "my_game_obj: base must be the first member");

/* ==========================================================================
 * 构造与销毁
 * ========================================================================== */

/* 创建一个 game_obj；width/height 单位米。失败返回 NULL */
my_game_obj* my_game_obj_new(const char* name, double width, double height);

/* 两阶段构造的第一步：供派生类（my_window 等）初始化内嵌的基类部分。
 * ops 由派生类传入自己的表；本函数只填字段，不调用 ops->init */
int my_game_obj_init(my_game_obj* self, const my_object_ops* ops, const char* name,
                     double width, double height);

/* 有效性检查（magic） */
int my_game_obj_valid(const my_game_obj* self);

/* 默认行为表，派生类可以拿来"继承"（复制后改掉自己关心的项） */
const my_object_ops* my_game_obj_ops(void);

/* ==========================================================================
 * 局部变换（每次修改都会把自身及子树标脏）
 * ========================================================================== */
void my_game_obj_set_position(my_game_obj* self, double x, double y);
void my_game_obj_set_z(my_game_obj* self, double z);
void my_game_obj_set_rotation(my_game_obj* self, double degrees);
void my_game_obj_set_scale(my_game_obj* self, double sx, double sy);
void my_game_obj_set_size(my_game_obj* self, double width, double height);
void my_game_obj_set_anchor(my_game_obj* self, double anchor_x, double anchor_y);
/* 设置纹理；UV 重置为纹理内容矩形（POT 留白不显示）。
 * 图集子矩形请在调用后用 my_game_obj_set_uv 覆盖。 */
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

/* 显式标脏（一般不用手动调，setter 会做） */
void my_game_obj_mark_dirty(my_game_obj* self);

/* ==========================================================================
 * 世界变换（米）：查询时按需刷新，O(深度)，刷新后 O(1)
 * ========================================================================== */
void   my_game_obj_world_matrix(my_game_obj* self, my_mat2x3* out);
double my_game_obj_world_x(my_game_obj* self);
double my_game_obj_world_y(my_game_obj* self);
double my_game_obj_world_z(my_game_obj* self);
double my_game_obj_world_rotation(my_game_obj* self);      /* 度 */
void   my_game_obj_world_scale(my_game_obj* self, double* sx, double* sy);

/* 把世界坐标（米）反变换回该对象的局部坐标（米） */
void my_game_obj_world_to_local(my_game_obj* self, double wx, double wy,
                                double* lx, double* ly);

/* 世界点是否落在该对象的矩形内（考虑锚点、父子变换、旋转/缩放） */
int my_game_obj_contains(my_game_obj* self, double wx, double wy);

/* ==========================================================================
 * 场景树（带类型，内部转调 my_object_*）
 * 约定：场景树里的节点都必须是 my_game_obj 派生类型。
 * ========================================================================== */
my_game_obj* my_game_obj_parent(const my_game_obj* self);
my_game_obj* my_game_obj_first_child(const my_game_obj* self);
my_game_obj* my_game_obj_next_sibling(const my_game_obj* self);

/* 挂载子节点；成功即转移所有权（R8）。内部会标脏 */
int my_game_obj_add_child(my_game_obj* parent, my_game_obj* child);

#endif /* MICRO_YOUKAI_MY_GAME_OBJ_H */
