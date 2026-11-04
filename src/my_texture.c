/* ===========================================================================
 * src/my_texture.c —— 纹理加载与 GL 上传
 *
 * 只用 OpenGL 1.1 的纹理接口（glGenTextures/glTexImage2D/...），
 * 所以本文件不依赖任何 GL 2.0 函数指针表。
 * =========================================================================== */
#include "core/my_texture.h"

#include <SDL2/SDL_image.h>
#include <SDL2/SDL_opengl.h>

#include <stdlib.h>
#include <string.h>

/* 个别老 glext 没定义（值是 GL 1.2 的） */
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

/* --------------------------------------------------------------------------
 * R6：引用归零 -> 删除 GL 纹理 -> 释放对象内存
 * -------------------------------------------------------------------------- */
static void texture_release(my_object* self) {
    my_texture* tex = MY_CONTAINER_OF(self, my_texture, base);

    if (tex->id != 0) {
        glDeleteTextures(1, &tex->id);
        tex->id = 0;
    }
    my_object_free(self);
}

static const my_object_ops g_texture_ops = {
    "my_texture",
    NULL,               /* init */
    NULL,               /* flush */
    NULL,               /* render */
    texture_release,
    NULL,               /* event */
};

int my_texture_valid(const my_texture* self) {
    return self != NULL && self->magic == MY_TEXTURE_MAGIC;
}

unsigned int my_texture_id(const my_texture* self) {
    return my_texture_valid(self) ? self->id : 0;
}

int my_texture_width(const my_texture* self) {
    return my_texture_valid(self) ? self->width : 0;
}

int my_texture_height(const my_texture* self) {
    return my_texture_valid(self) ? self->height : 0;
}

void my_texture_get(my_texture* self) {
    if (my_texture_valid(self)) {
        my_object_get(&self->base);
    }
}

void my_texture_put(my_texture* self) {
    if (my_texture_valid(self)) {
        my_object_put(&self->base);
    }
}

/* --------------------------------------------------------------------------
 * 从"已转成 RGBA32"的表面创建纹理：
 *   - RGBA32 在小端机器上内存字节序是 R,G,B,A，正好对应 GL_RGBA；
 *   - 逐行倒序拷贝，让 GL 纹理第 0 行 = 图片最下面一行。
 * -------------------------------------------------------------------------- */
static my_texture* texture_create(SDL_Surface* surface) {
    my_texture* self;
    unsigned char* src;
    unsigned char* flipped;
    size_t row_bytes;
    int w;
    int h;
    int y;
    int locked = 0;

    if (surface == NULL || surface->w <= 0 || surface->h <= 0) {
        SDL_SetError("my_texture: empty surface");
        return NULL;
    }
    if (surface->format == NULL || surface->format->BytesPerPixel != 4 ||
        surface->format->format != SDL_PIXELFORMAT_RGBA32) {
        SDL_SetError("my_texture: surface must be 32-bit RGBA32");
        return NULL;
    }

    w = surface->w;
    h = surface->h;
    row_bytes = (size_t)w * 4u;

    self = (my_texture*)calloc(1, sizeof(*self));
    if (self == NULL) {
        SDL_SetError("my_texture: out of memory");
        return NULL;
    }
    if (my_object_init(&self->base, &g_texture_ops, NULL) != MY_OK) {
        free(self);
        SDL_SetError("my_texture: out of memory");
        return NULL;
    }
    self->width = w;
    self->height = h;

    flipped = (unsigned char*)malloc(row_bytes * (size_t)h);
    if (flipped == NULL) {
        my_object_free(&self->base);
        SDL_SetError("my_texture: out of memory");
        return NULL;
    }

    if (SDL_MUSTLOCK(surface)) {
        if (SDL_LockSurface(surface) != 0) {
            free(flipped);
            my_object_free(&self->base);
            return NULL;
        }
        locked = 1;
    }
    src = (unsigned char*)surface->pixels;
    for (y = 0; y < h; y++) {
        memcpy(flipped + (size_t)y * row_bytes,
               src + (size_t)(h - 1 - y) * (size_t)surface->pitch,
               row_bytes);
    }
    if (locked) {
        SDL_UnlockSurface(surface);
    }

    glGenTextures(1, &self->id);
    if (self->id == 0) {
        free(flipped);
        my_object_free(&self->base);
        SDL_SetError("my_texture: glGenTextures failed");
        return NULL;
    }

    while (glGetError() != GL_NO_ERROR) {
        /* 清掉之前遗留的错误 */
    }

    glBindTexture(GL_TEXTURE_2D, self->id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                 flipped);
    free(flipped);

    if (glGetError() != GL_NO_ERROR) {
        glDeleteTextures(1, &self->id);
        self->id = 0;
        my_object_free(&self->base);
        SDL_SetError("my_texture: glTexImage2D failed");
        return NULL;
    }

    self->magic = MY_TEXTURE_MAGIC;
    return self;
}

my_texture* my_texture_from_surface(struct SDL_Surface* surface) {
    SDL_Surface* converted;
    my_texture* tex;

    if (surface == NULL) {
        SDL_SetError("my_texture_from_surface: NULL surface");
        return NULL;
    }

    converted = SDL_ConvertSurfaceFormat(surface, SDL_PIXELFORMAT_RGBA32, 0);
    if (converted == NULL) {
        return NULL;                    /* SDL 已经设了错误信息 */
    }

    tex = texture_create(converted);
    SDL_FreeSurface(converted);
    return tex;
}

my_texture* my_texture_load(const char* path) {
    SDL_Surface* raw;
    SDL_Surface* converted;
    my_texture* tex;

    if (path == NULL) {
        SDL_SetError("my_texture_load: NULL path");
        return NULL;
    }
    if (IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG) == 0) {
        SDL_SetError("my_texture_load: IMG_Init failed: %s", IMG_GetError());
        return NULL;
    }

    raw = IMG_Load(path);
    if (raw == NULL) {
        SDL_SetError("my_texture_load: %s: %s", path, IMG_GetError());
        return NULL;
    }

    converted = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA32, 0);
    SDL_FreeSurface(raw);
    if (converted == NULL) {
        return NULL;
    }

    tex = texture_create(converted);
    SDL_FreeSurface(converted);
    if (tex != NULL) {
        (void)my_object_set_name(&tex->base, path);
    }
    return tex;
}
