/* ===========================================================================
 * src/my_text.c —— 文本节点实现
 *
 * 只在文本/字体变化时重新 TTF 渲染 + 上传纹理；颜色/透明度直接走
 * my_game_obj 的 render props，不需要重建。
 * =========================================================================== */
#include "core/my_text.h"

#include "core/my_texture.h"
#include "core/my_window.h"

#include <stdlib.h>
#include <string.h>

static char* text_strdup(const char* s) {
    size_t len;
    char* copy;

    if (s == NULL) {
        s = "";
    }
    len = strlen(s) + 1u;
    copy = (char*)malloc(len);
    if (copy != NULL) {
        memcpy(copy, s, len);
    }
    return copy;
}

/* 世界尺寸 = 像素尺寸 / ppm。只在变化时调用 setter，避免无谓地让拾取缓存失效。 */
static void text_update_size(my_text* self) {
    double width;
    double height;

    if (self->pixel_width <= 0 || self->pixel_height <= 0 || self->ppm <= 0.0) {
        width = 0.0;
        height = 0.0;
    } else {
        width = (double)self->pixel_width / self->ppm;
        height = (double)self->pixel_height / self->ppm;
    }
    if (self->base.width != width || self->base.height != height) {
        my_game_obj_set_size(&self->base, width, height);
    }
}

static void text_release(my_object* self) {
    my_text* text = MY_CONTAINER_OF(self, my_text, base);

    my_texture_put(text->base.render.texture);
    text->base.render.texture = NULL;
    my_font_put(text->font);
    text->font = NULL;
    free(text->text);
    text->text = NULL;
    my_object_free(self);
}

static const my_object_ops g_text_ops = {
    "my_text",
    NULL,               /* init */
    NULL,               /* flush */
    NULL,               /* render */
    text_release,
    NULL,               /* event */
};

int my_text_valid(const my_text* self) {
    return self != NULL && self->magic == MY_TEXT_MAGIC;
}

/* 用 self->text 重新生成纹理。失败时旧纹理保持不变。 */
static int text_rebuild(my_text* self) {
    SDL_Color white = { 255u, 255u, 255u, 255u };
    SDL_Surface* surface;
    my_texture* texture;
    int width;
    int height;

    if (!my_text_valid(self)) {
        return MY_EINVAL;
    }
    if (self->text == NULL || self->text[0] == '\0') {
        my_game_obj_set_texture(&self->base, NULL);
        self->pixel_width = 0;
        self->pixel_height = 0;
        text_update_size(self);
        return MY_OK;
    }
    if (!my_font_valid(self->font) || my_font_ttf(self->font) == NULL) {
        SDL_SetError("my_text: invalid font");
        return MY_EINVAL;
    }

    surface = TTF_RenderUTF8_Blended(my_font_ttf(self->font), self->text, white);
    if (surface == NULL) {
        SDL_SetError("my_text: TTF_RenderUTF8_Blended: %s", TTF_GetError());
        return MY_EINVAL;
    }

    width = surface->w;
    height = surface->h;
    texture = my_texture_from_surface(surface);
    SDL_FreeSurface(surface);
    if (texture == NULL) {
        return MY_EINVAL;               /* my_texture_from_surface 已设 SDL 错误 */
    }

    my_game_obj_set_texture(&self->base, texture);
    my_texture_put(texture);            /* 对象持有一份，调用者放掉本地一份 */

    self->pixel_width = width;
    self->pixel_height = height;
    text_update_size(self);
    return MY_OK;
}

my_text* my_text_new(my_font* font, const char* text) {
    my_text* self;

    if (!my_font_valid(font)) {
        SDL_SetError("my_text_new: invalid font");
        return NULL;
    }

    self = (my_text*)calloc(1, sizeof(*self));
    if (self == NULL) {
        SDL_SetError("my_text_new: out of memory");
        return NULL;
    }
    if (my_game_obj_init(&self->base, &g_text_ops, "text", 0.0, 0.0) != MY_OK) {
        free(self);
        SDL_SetError("my_text_new: out of memory");
        return NULL;
    }

    self->font = font;
    my_font_get(font);
    self->text = text_strdup(text);
    self->ppm = MY_TEXT_DEFAULT_PPM;
    self->magic = MY_TEXT_MAGIC;

    if (self->text == NULL) {
        my_object_destroy(&self->base.base);   /* 走 release，释放字体引用 */
        SDL_SetError("my_text_new: out of memory");
        return NULL;
    }

    /* 屏幕文字的默认锚点：左上角 */
    my_game_obj_set_anchor(&self->base, 0.0, 1.0);

    if (text_rebuild(self) != MY_OK) {
        my_object_destroy(&self->base.base);
        return NULL;
    }
    return self;
}

int my_text_set_text(my_text* self, const char* text) {
    const char* value = text != NULL ? text : "";
    char* copy;
    char* old;

    if (!my_text_valid(self)) {
        return MY_EINVAL;
    }
    if (self->text != NULL && strcmp(self->text, value) == 0) {
        return MY_OK;
    }

    copy = text_strdup(value);
    if (copy == NULL) {
        return MY_ENOMEM;
    }

    old = self->text;
    self->text = copy;
    if (text_rebuild(self) != MY_OK) {
        self->text = old;               /* 回滚，旧纹理也还在 */
        free(copy);
        return MY_EINVAL;
    }
    free(old);
    return MY_OK;
}

int my_text_set_font(my_text* self, my_font* font) {
    my_font* old;

    if (!my_text_valid(self) || !my_font_valid(font)) {
        return MY_EINVAL;
    }
    if (self->font == font) {
        return MY_OK;
    }

    my_font_get(font);
    old = self->font;
    self->font = font;
    if (text_rebuild(self) != MY_OK) {
        self->font = old;
        my_font_put(font);
        return MY_EINVAL;
    }
    my_font_put(old);
    return MY_OK;
}

void my_text_set_ppm(my_text* self, double ppm) {
    if (!my_text_valid(self) || ppm <= 0.0) {
        return;
    }
    if (self->ppm == ppm) {
        return;
    }
    self->ppm = ppm;
    text_update_size(self);
}

int my_text_place_screen(my_text* self, my_window* window,
                         double px, double py) {
    double ppm;
    double world_x;
    double world_y;

    if (!my_text_valid(self) || !my_window_valid(window)) {
        return MY_EINVAL;
    }
    ppm = my_window_ppm(window);
    if (ppm <= 0.0) {
        return MY_EINVAL;
    }

    self->ppm = ppm;
    text_update_size(self);

    world_x = px / ppm;
    world_y = ((double)window->pixel_height - py) / ppm;
    if (self->base.x != world_x || self->base.y != world_y) {
        my_game_obj_set_position(&self->base, world_x, world_y);
    }
    return MY_OK;
}

const char* my_text_string(const my_text* self) {
    return my_text_valid(self) ? self->text : NULL;
}

my_font* my_text_font(const my_text* self) {
    return my_text_valid(self) ? self->font : NULL;
}

int my_text_pixel_width(const my_text* self) {
    return my_text_valid(self) ? self->pixel_width : 0;
}

int my_text_pixel_height(const my_text* self) {
    return my_text_valid(self) ? self->pixel_height : 0;
}
