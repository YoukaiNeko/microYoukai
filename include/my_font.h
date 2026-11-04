/* ===========================================================================
 * include/my_font.h —— 字体：TTF 文件 + 字号
 *
 * 继承 my_object，用引用计数管理；my_text 持有一份强引用。
 *
 * 生命周期：
 *   - my_font_load() 首次调用会执行 TTF_Init()（失败返回 NULL）；
 *   - 引擎不调用 TTF_Quit()；如果业务自己管理 SDL_ttf，注意不要在所有
 *     my_font 释放前 TTF_Quit()；
 *   - my_font_put() 归零时 TTF_CloseFont()。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_FONT_H
#define MICRO_YOUKAI_MY_FONT_H

#include "my_object.h"

#include <SDL2/SDL_ttf.h>

#define MY_FONT_MAGIC 0x4D59464Eu        /* 'MYFN' */

typedef struct my_font my_font;

struct my_font {
    my_object base;             /* R1：首成员 */
    TTF_Font* ttf;              /* SDL_ttf 句柄，归本对象所有 */
    int point_size;             /* 字号（pt） */
    uint32_t magic;
};

/* 从文件加载；point_size <= 0 或路径无效时返回 NULL，原因在 SDL_GetError() */
my_font* my_font_load(const char* path, int point_size);

/* 引用计数（NULL 安全） */
void my_font_get(my_font* self);
void my_font_put(my_font* self);

int my_font_valid(const my_font* self);
int my_font_point_size(const my_font* self);
int my_font_height(const my_font* self);   /* TTF_FontHeight，像素 */
TTF_Font* my_font_ttf(const my_font* self); /* 借用，不要 Close */

#endif /* MICRO_YOUKAI_MY_FONT_H */
