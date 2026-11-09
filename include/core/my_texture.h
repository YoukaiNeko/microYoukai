/* ===========================================================================
 * include/my_texture.h - 纹理：图片文件到 GL 纹理对象
 *
 * 继承 my_object：
 *   - 生命周期由引用计数管理（get/put），my_game_obj 持有强引用；
 *   - release 时删除 GL 纹理，因此**创建与释放均要求当前存在 GL 上下文**
 *     （渲染器有效且窗口尚未销毁）。
 *
 * 加载约定：
 *   - PNG（SDL_image）先转换为 RGBA32，再上下翻转后上传；因此 GL 纹理的
 *     v=0 对应图片底部，与世界坐标 y 向上的约定一致；
 *   - 所有 GL 纹理都是 2 的幂（POT）。非 2 次幂的图片会放在透明的 POT
 *     画布左下角，不缩放原图像素；width/height 保留原始内容尺寸，
 *     tex_width/tex_height 是实际 GL 纹理尺寸；
 *   - my_game_obj_set_texture 会把默认 UV 设为内容矩形，避免显示透明留白。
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
    int width;                      /* 内容像素宽（原图） */
    int height;                     /* 内容像素高（原图） */
    int tex_width;                  /* GL 纹理宽，2 的幂 */
    int tex_height;                 /* GL 纹理高，2 的幂 */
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
int my_texture_width(const my_texture* self);      /* 内容宽 */
int my_texture_height(const my_texture* self);     /* 内容高 */
int my_texture_tex_width(const my_texture* self);  /* POT 纹理宽 */
int my_texture_tex_height(const my_texture* self); /* POT 纹理高 */

#endif /* MICRO_YOUKAI_MY_TEXTURE_H */
