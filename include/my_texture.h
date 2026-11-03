/* ===========================================================================
 * include/my_texture.h —— 纹理：图片文件 -> GL 纹理对象
 *
 * 继承 my_object：
 *   - 生命周期由引用计数管理（get/put），my_game_obj 持有一份强引用；
 *   - release 时删除 GL 纹理 —— 因此**创建/释放都要求当前有 GL 上下文**
 *     （渲染器活着、窗口还没销毁）。
 *
 * 加载约定：
 *   - PNG（SDL_image）先转成 RGBA32，再上下翻转后上传，
 *     于是 GL 纹理的 v=0 对应图片底部，和"世界坐标 y 向上"一致；
 *   - 非 2 次幂尺寸在 OpenGL 2.0+ 是合法的（只用 CLAMP + LINEAR）。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_TEXTURE_H
#define MICRO_YOUKAI_MY_TEXTURE_H

#include "my_object.h"

#define MY_TEXTURE_MAGIC 0x4D595458u        /* 'MYTX' */

typedef struct my_texture my_texture;

/* 前向声明：避免头文件把整个 SDL 拖进来 */
struct SDL_Surface;

struct my_texture {
    my_object base;                 /* R1：首成员 */
    unsigned int id;                /* GL 纹理名；0 = 无效 */
    int width;                      /* 像素 */
    int height;                     /* 像素 */
    uint32_t magic;
};

/* 从文件加载（需要当前 GL 上下文）。失败返回 NULL，原因在 SDL_GetError() */
my_texture* my_texture_load(const char* path);

/* 从 SDL 表面创建（会做格式转换 + 垂直翻转；调用者保留 surface 所有权） */
my_texture* my_texture_from_surface(struct SDL_Surface* surface);

/* 引用计数（NULL 安全） */
void my_texture_get(my_texture* self);
void my_texture_put(my_texture* self);

int my_texture_valid(const my_texture* self);
unsigned int my_texture_id(const my_texture* self);
int my_texture_width(const my_texture* self);
int my_texture_height(const my_texture* self);

#endif /* MICRO_YOUKAI_MY_TEXTURE_H */
