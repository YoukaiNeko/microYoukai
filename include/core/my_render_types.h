/* ===========================================================================
 * include/core/my_render_types.h - 世界与 UI 共用的渲染数据类型
 *
 * 这些类型只描述“外观”，不带任何树/生命周期语义：
 *   - my_mat2x3：2D 仿射矩阵（世界对象使用）；
 *   - my_render_props：纹理、颜色、UV、翻转（世界对象与 UI 节点共用）。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_RENDER_TYPES_H
#define MICRO_YOUKAI_MY_RENDER_TYPES_H

typedef struct my_mat2x3      my_mat2x3;
typedef struct my_texture     my_texture;
typedef struct my_render_props my_render_props;

struct my_mat2x3 {
    double a, b;    /* x 轴的像 */
    double c, d;    /* y 轴的像 */
    double e, f;    /* 平移（米） */
};

struct my_render_props {
    my_texture* texture;    /* 强引用；NULL = 纯色矩形 */
    double r, g, b, a;
    double u0, v0, u1, v1;
    unsigned int flags;
};

#define MY_RF_FLIP_X (1u << 0)
#define MY_RF_FLIP_Y (1u << 1)

#endif /* MICRO_YOUKAI_MY_RENDER_TYPES_H */
