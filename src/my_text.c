/* ===========================================================================
 * src/my_text.c - 像素文本节点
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

static void text_release(my_object* self) {
    my_text* text = MY_CONTAINER_OF(self, my_text, base.base);

    my_font_put(text->font);
    text->font = NULL;
    free(text->text);
    text->text = NULL;
    my_ui_node_free(&text->base);
}

static const my_object_type g_text_type = {
    "my_text", text_release
};

static const my_ui_node_ops g_text_ops = {
    &g_text_type, NULL, NULL, NULL
};

int my_text_valid(const my_text* self) {
    return self != NULL && self->magic == MY_TEXT_MAGIC;
}

static void text_update_size(my_text* self) {
    double w = self->pixel_width > 0 ? (double)self->pixel_width : 0.0;
    double h = self->pixel_height > 0 ? (double)self->pixel_height : 0.0;

    if (self->base.rect.w != w || self->base.rect.h != h) {
        self->base.rect.w = w;
        self->base.rect.h = h;
        my_ui_node_layout(&self->base);
    }
}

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
        my_ui_node_set_texture(&self->base, NULL);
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
        return MY_EINVAL;
    }

    my_ui_node_set_texture(&self->base, texture);
    my_texture_put(texture);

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
        return NULL;
    }
    if (my_ui_node_init(&self->base, &g_text_ops, "text") != MY_OK) {
        free(self);
        return NULL;
    }
    self->font = font;
    my_font_get(font);
    self->text = text_strdup(text);
    self->ppm = MY_TEXT_DEFAULT_PPM;
    self->magic = MY_TEXT_MAGIC;
    my_ui_node_set_pickable(&self->base, 0);
    my_ui_node_set_anchor(&self->base, 0.0, 0.0);

    if (self->text == NULL) {
        my_object_destroy(&self->base.base);
        SDL_SetError("my_text_new: out of memory");
        return NULL;
    }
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
        self->text = old;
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
    if (my_text_valid(self) && ppm > 0.0) {
        self->ppm = ppm;    /* 像素 UI 不参与布局，仅保留兼容字段 */
    }
}

int my_text_place_screen(my_text* self, my_window* window,
                         double px, double py) {
    if (!my_text_valid(self) || !my_window_valid(window)) {
        return MY_EINVAL;
    }
    self->base.rect.x = px;
    self->base.rect.y = py;
    self->base.rect.ax = 0.0;
    self->base.rect.ay = 0.0;
    my_ui_node_layout(&self->base);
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
