/* ===========================================================================
 * include/my_text.h —— 文本节点：字体 + 字符串 -> 纹理 -> 场景四边形
 *
 * my_text 是 my_game_obj 派生类型，渲染完全复用 my_renderer：
 *   字符串用 SDL_ttf 渲染成白色 RGBA 纹理，再用 my_game_obj_set_color 染色。
 *
 * 尺寸：
 *   - 像素尺寸由字体和字号决定（pixel_width / pixel_height）；
 *   - 世界尺寸 = 像素尺寸 / ppm（像素每米）；
 *   - 默认 ppm = 100；屏幕文字请用 my_text_place_screen()，它会按窗口
 *     当前 ppm 重算尺寸，并把锚点放在像素坐标上（默认锚点左上角 0,1）。
 *
 * 要求：创建/改文字/释放都要求当前有 GL 上下文（纹理上传/删除）。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_TEXT_H
#define MICRO_YOUKAI_MY_TEXT_H

#include "my_font.h"
#include "my_game_obj.h"

#define MY_TEXT_MAGIC 0x4D595445u        /* 'MYTE' */
#define MY_TEXT_DEFAULT_PPM 100.0

typedef struct my_text my_text;
struct my_window;

struct my_text {
    my_game_obj base;           /* R1：首成员 */
    my_font* font;              /* 强引用 */
    char* text;                 /* 本对象独占的 UTF-8 字符串 */
    int pixel_width;            /* 渲染后的像素宽 */
    int pixel_height;           /* 渲染后的像素高 */
    double ppm;                 /* 像素/米，用于换算世界尺寸 */
    uint32_t magic;
};

/* 创建一个文本节点；text 可为 NULL（等同空串）。失败返回 NULL */
my_text* my_text_new(my_font* font, const char* text);
int my_text_valid(const my_text* self);

/* 改字符串/字体；成功返回 MY_OK，失败保留原内容。
 * 空串表示清空纹理并把尺寸置 0。 */
int my_text_set_text(my_text* self, const char* text);
int my_text_set_font(my_text* self, my_font* font);

/* 设置像素/米；只改世界尺寸，不重新渲染文字 */
void my_text_set_ppm(my_text* self, double ppm);

/* 屏幕文字布局：把锚点放到窗口像素坐标 (px, py)。
 * 默认锚点是左上角 (0,1)；需要居中就先 my_game_obj_set_anchor(0.5, 0.5)。
 * 文本节点应当是窗口的直接子节点（HUD 场景）。 */
int my_text_place_screen(my_text* self, struct my_window* window,
                         double px, double py);

const char* my_text_string(const my_text* self);
my_font* my_text_font(const my_text* self);
int my_text_pixel_width(const my_text* self);
int my_text_pixel_height(const my_text* self);

#endif /* MICRO_YOUKAI_MY_TEXT_H */
