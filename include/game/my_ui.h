/* ===========================================================================
 * include/my_ui.h —— 像素坐标 UI 套件的基础
 *
 * 设计：
 *   - my_ui 是挂在窗口下的一个零尺寸节点，z 默认 1000，用来托管 UI；
 *   - 所有 UI 控件都派生自 my_ui_widget，使用**像素矩形**布局：
 *       x/y  相对锚点的像素偏移
 *       w/h  像素尺寸
 *       ax/ay 锚点：0=左/上，0.5=中，1=右/下
 *   - 每帧调用 my_ui_update()，它按窗口当前 ppm 把像素矩形换算成
 *     my_game_obj 的米制位置/尺寸，再走正常的渲染和事件命中。
 *
 * 坐标示例（800x600 窗口）：
 *   { 12, 8, 200, 32, 0, 0 }      左上角，距左边 12px、顶边 8px
 *   { -12, 8, 200, 32, 1, 0 }     右上角，距右边 12px
 *   { 0, 0, 200, 32, 0.5, 0.5 }   屏幕正中
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_UI_H
#define MICRO_YOUKAI_MY_UI_H

#include "../core/my_game_obj.h"

#define MY_UI_MAGIC         0x4D595549u   /* 'MYUI' */
#define MY_UI_WIDGET_MAGIC  0x4D595557u   /* 'MYUW' */
#define MY_UI_PANEL_MAGIC   0x4D595550u   /* 'MYUP' */
#define MY_UI_LABEL_MAGIC   0x4D59554Cu   /* 'MYUL' */
#define MY_UI_BUTTON_MAGIC  0x4D595542u   /* 'MYUB' */
#define MY_UI_SLIDER_MAGIC  0x4D595553u   /* 'MYUS' */

typedef struct my_ui my_ui;
typedef struct my_ui_widget my_ui_widget;
typedef struct my_ui_rect my_ui_rect;
typedef struct my_ui_panel my_ui_panel;

struct my_ui_rect {
    double x, y;        /* 相对锚点的像素偏移 */
    double w, h;        /* 像素尺寸；文字标签可传 0 表示用文字实际尺寸 */
    double ax, ay;      /* 0=左/上，0.5=中，1=右/下 */
};

/* 基础矩形操作 */
void my_ui_rect_init(my_ui_rect* self, double x, double y, double w, double h);
void my_ui_rect_set_pos(my_ui_rect* self, double x, double y);
void my_ui_rect_set_size(my_ui_rect* self, double w, double h);
void my_ui_rect_set_anchor(my_ui_rect* self, double ax, double ay);

/* 所有 UI 控件的公共基类（派生类型把 rect 放在这里） */
struct my_ui_widget {
    my_game_obj base;               /* R1：首成员 */
    my_ui* ui;                      /* 弱引用 */
    my_list_head link;              /* my_ui->widgets 链表 */
    my_ui_rect rect;                /* 像素布局 */
    void (*sync)(my_ui_widget* self);
    uint32_t magic;
};

struct my_ui {
    my_game_obj base;               /* 零尺寸；z=1000 */
    struct my_window* window;       /* 弱引用 */
    my_list_head widgets;
    uint32_t magic;
};

my_ui* my_ui_new(struct my_window* window);
void my_ui_destroy(my_ui* self);
int my_ui_valid(const my_ui* self);

/* 每帧调用；按窗口当前 ppm 同步所有控件 */
void my_ui_update(my_ui* self);

/* 内部：派生控件构造时使用 */
int  my_ui_widget_init(my_ui_widget* self, my_ui* ui,
                       const my_object_ops* ops, const char* name,
                       void (*sync)(my_ui_widget* self));
void my_ui_widget_unlink(my_ui_widget* self);
int  my_ui_widget_apply(my_ui_widget* self, double pixel_w, double pixel_h);
int  my_ui_widget_valid(const my_ui_widget* self);

/* 布局 setter；修改后立即刷新一次 */
void my_ui_widget_set_rect(my_ui_widget* self, double x, double y,
                           double w, double h);
void my_ui_widget_set_anchor(my_ui_widget* self, double ax, double ay);
void my_ui_widget_refresh(my_ui_widget* self);

/* 面板：纯色矩形，默认不参与拾取 */
struct my_ui_panel {
    my_ui_widget base;
    uint32_t magic;
};

my_ui_panel* my_ui_panel_new(my_ui* ui, double x, double y, double w, double h,
                             double r, double g, double b, double a);
int my_ui_panel_valid(const my_ui_panel* self);
void my_ui_panel_set_color(my_ui_panel* self, double r, double g, double b,
                           double a);

#endif /* MICRO_YOUKAI_MY_UI_H */
