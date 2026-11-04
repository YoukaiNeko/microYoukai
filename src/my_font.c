/* ===========================================================================
 * src/my_font.c —— TTF 字体加载
 * =========================================================================== */
#include "core/my_font.h"

#include <stdlib.h>

/* TTF_Init 进程内只做一次；引擎不负责 TTF_Quit。 */
static int g_ttf_ready = 0;

static void font_release(my_object* self) {
    my_font* font = MY_CONTAINER_OF(self, my_font, base);

    if (font->ttf != NULL) {
        TTF_CloseFont(font->ttf);
        font->ttf = NULL;
    }
    my_object_free(self);
}

static const my_object_ops g_font_ops = {
    "my_font",
    NULL,               /* init */
    NULL,               /* flush */
    NULL,               /* render */
    font_release,
    NULL,               /* event */
};

int my_font_valid(const my_font* self) {
    return self != NULL && self->magic == MY_FONT_MAGIC;
}

my_font* my_font_load(const char* path, int point_size) {
    my_font* self;
    TTF_Font* ttf;

    if (path == NULL || point_size <= 0) {
        SDL_SetError("my_font_load: invalid path or point size");
        return NULL;
    }
    if (!g_ttf_ready) {
        if (TTF_Init() != 0) {
            SDL_SetError("my_font_load: TTF_Init failed: %s", TTF_GetError());
            return NULL;
        }
        g_ttf_ready = 1;
    }

    ttf = TTF_OpenFont(path, point_size);
    if (ttf == NULL) {
        SDL_SetError("my_font_load: %s: %s", path, TTF_GetError());
        return NULL;
    }

    self = (my_font*)calloc(1, sizeof(*self));
    if (self == NULL) {
        TTF_CloseFont(ttf);
        SDL_SetError("my_font_load: out of memory");
        return NULL;
    }
    if (my_object_init(&self->base, &g_font_ops, path) != MY_OK) {
        TTF_CloseFont(ttf);
        free(self);
        SDL_SetError("my_font_load: out of memory");
        return NULL;
    }

    self->ttf = ttf;
    self->point_size = point_size;
    self->magic = MY_FONT_MAGIC;
    return self;
}

void my_font_get(my_font* self) {
    if (my_font_valid(self)) {
        my_object_get(&self->base);
    }
}

void my_font_put(my_font* self) {
    if (my_font_valid(self)) {
        my_object_put(&self->base);
    }
}

int my_font_point_size(const my_font* self) {
    return my_font_valid(self) ? self->point_size : 0;
}

int my_font_height(const my_font* self) {
    if (!my_font_valid(self) || self->ttf == NULL) {
        return 0;
    }
    return TTF_FontHeight(self->ttf);
}

TTF_Font* my_font_ttf(const my_font* self) {
    return my_font_valid(self) ? self->ttf : NULL;
}
