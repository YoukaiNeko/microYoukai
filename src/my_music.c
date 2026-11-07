/* ===========================================================================
 * src/my_music.c - my_music 引用计数与 Mix_Music 释放
 * =========================================================================== */
#include "my_audio_internal.h"

#include <stdlib.h>

static void music_release(my_object* base) {
    my_music* self = MY_CONTAINER_OF(base, my_music, base);

    /* 与 my_sound 相同：资源必须先于音频子系统释放。违反契约时跳过
     * Mix_FreeMusic，避免访问已经卸载的解码器。 */
    if (self->music != NULL && my_audio_current() != NULL &&
        my_audio_current()->generation == self->generation) {
        Mix_FreeMusic(self->music);
    }
    self->music = NULL;
    self->magic = 0;
    my_object_free(base);
}

static const my_object_ops g_music_ops = {
    "my_music",
    NULL,               /* init */
    NULL,               /* flush */
    NULL,               /* render */
    music_release,
    NULL,               /* event */
};

my_music* my_music_create(Mix_Music* music, const char* name,
                          unsigned int generation) {
    my_music* self;

    if (music == NULL) {
        return NULL;
    }
    self = (my_music*)calloc(1, sizeof(*self));
    if (self == NULL) {
        return NULL;
    }
    if (my_object_init(&self->base, &g_music_ops, name) != MY_OK) {
        free(self);
        return NULL;
    }
    self->music = music;
    self->generation = generation;
    self->magic = MY_MUSIC_MAGIC;
    return self;
}

int my_music_valid(const my_music* self) {
    return self != NULL && self->magic == MY_MUSIC_MAGIC &&
           my_object_valid(&self->base);
}

void my_music_get(my_music* self) {
    if (my_music_valid(self)) {
        my_object_get(&self->base);
    }
}

void my_music_put(my_music* self) {
    if (my_music_valid(self)) {
        my_object_put(&self->base);
    }
}

const char* my_music_name(const my_music* self) {
    return my_music_valid(self) ? my_object_name(&self->base) : NULL;
}
