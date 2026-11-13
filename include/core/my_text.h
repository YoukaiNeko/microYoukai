/* ===========================================================================
 * include/core/my_text.h - 像素文本节点（my_ui_node）
 *
 * TTF 渲染成纹理后作为普通 UI 节点绘制；尺寸直接是像素，不再换算成米。
 * 文本节点可作为 my_ui_label / my_ui_button 的子节点。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_TEXT_H
#define MICRO_YOUKAI_MY_TEXT_H

#include "my_font.h"
#include "my_ui_node.h"

#define MY_TEXT_MAGIC 0x4D595445u        /* 'MYTE' */
#define MY_TEXT_DEFAULT_PPM 100.0       /* 兼容旧 API；像素 UI 不再使用 */

typedef struct my_text my_text;
struct my_window;

struct my_text {
    my_ui_node base;            /* R1：首成员 */
    my_font* font;              /* 强引用 */
    char* text;
    int pixel_width;
    int pixel_height;
    double ppm;                 /* 兼容字段，不参与布局 */
    uint32_t magic;
};

my_text* my_text_new(my_font* font, const char* text);
int my_text_valid(const my_text* self);
int my_text_set_text(my_text* self, const char* text);
int my_text_set_font(my_text* self, my_font* font);

/* 兼容旧 API：像素 UI 下为空操作。 */
void my_text_set_ppm(my_text* self, double ppm);

/* 把节点放到窗口像素坐标 (px, py)；锚点为左上。 */
int my_text_place_screen(my_text* self, struct my_window* window,
                         double px, double py);

const char* my_text_string(const my_text* self);
my_font* my_text_font(const my_text* self);
int my_text_pixel_width(const my_text* self);
int my_text_pixel_height(const my_text* self);

#endif /* MICRO_YOUKAI_MY_TEXT_H */
