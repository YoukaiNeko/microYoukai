/* ===========================================================================
 * include/game/my_ui.h - 像素 UI 层与控件基类
 *
 * my_ui        窗口根 UI 或场景 UI 层（my_ui_node）；
 * my_ui_widget 控件基类（my_ui_node），带像素 rect 与 sync 回调。
 *
 * UI 树不包含世界对象，也不做像素/米换算。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_UI_H
#define MICRO_YOUKAI_MY_UI_H

#include "core/my_ui_node.h"

#define MY_UI_MAGIC         0x4D595549u   /* 'MYUI' */
#define MY_UI_WIDGET_MAGIC  0x4D595557u   /* 'MYUW' */
#define MY_UI_PANEL_MAGIC   0x4D595550u   /* 'MYUP' */
#define MY_UI_LABEL_MAGIC   0x4D59554Cu   /* 'MYUL' */
#define MY_UI_BUTTON_MAGIC  0x4D595542u   /* 'MYUB' */
#define MY_UI_SLIDER_MAGIC  0x4D595553u   /* 'MYUS' */

typedef struct my_ui        my_ui;
typedef struct my_ui_widget my_ui_widget;
typedef struct my_ui_panel  my_ui_panel;
struct my_window;

struct my_ui {
    my_ui_node base;
    struct my_window* window;   /* 弱引用 */
    int attached;               /* 是否已挂到窗口 UI 根 */
    uint32_t magic;
};

struct my_ui_widget {
    my_ui_node base;
    my_ui* ui;                  /* 弱引用 */
    void (*sync)(my_ui_widget* self);
    uint32_t magic;
};

_Static_assert(offsetof(my_ui, base) == 0,
               "my_ui: base must be the first member");
_Static_assert(offsetof(my_ui_widget, base) == 0,
               "my_ui_widget: base must be the first member");

/* 创建一个 UI 层；默认 z=1000，不自动挂到窗口。 */
my_ui* my_ui_new(struct my_window* window);
void my_ui_destroy(my_ui* self);
int my_ui_valid(const my_ui* self);

/* 场景进入/离开时由 my_scene 调用。attach 会额外持有一份引用。 */
int my_ui_attach(my_ui* parent, my_ui* layer);
int my_ui_detach(my_ui* layer);

/* 布局整棵 UI 树。传入窗口根或某个场景层均可。 */
void my_ui_update(my_ui* self);

/* 内部：派生控件构造时使用 */
int my_ui_widget_init(my_ui_widget* self, my_ui* ui,
                      const my_ui_node_ops* ops, const char* name,
                      void (*sync)(my_ui_widget* self));
int my_ui_widget_valid(const my_ui_widget* self);
void my_ui_widget_layout_node(my_ui_node* node);
void my_ui_widget_set_rect(my_ui_widget* self, double x, double y,
                           double w, double h);
void my_ui_widget_set_anchor(my_ui_widget* self, double ax, double ay);
void my_ui_widget_refresh(my_ui_widget* self);

/* 面板 */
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
