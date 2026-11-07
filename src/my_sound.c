/* ===========================================================================
 * src/my_sound.c - my_sound 引用计数与 Mix_Chunk 释放
 * =========================================================================== */
#include "my_audio_internal.h"

#include <stdlib.h>

static void sound_release(my_object* base) {
    my_sound* self = MY_CONTAINER_OF(base, my_sound, base);

    /* Mix_FreeChunk 只释放 Mix_Chunk 自身与 PCM 缓冲，不依赖解码器或设备；
     * 因此即使 my_audio 已经释放，仍然可以安全回收。 */
    if (self->chunk != NULL) {
        Mix_FreeChunk(self->chunk);
    }
    self->chunk = NULL;
    self->magic = 0;
    my_object_free(base);
}

static const my_object_ops g_sound_ops = {
    "my_sound",
    NULL,               /* init */
    NULL,               /* flush */
    NULL,               /* render */
    sound_release,
    NULL,               /* event */
};

my_sound* my_sound_create(Mix_Chunk* chunk, const char* name, double duration,
                          unsigned int generation) {
    my_sound* self;

    if (chunk == NULL) {
        return NULL;
    }
    self = (my_sound*)calloc(1, sizeof(*self));
    if (self == NULL) {
        return NULL;
    }
    if (my_object_init(&self->base, &g_sound_ops, name) != MY_OK) {
        free(self);
        return NULL;
    }
    self->chunk = chunk;
    self->duration = duration > 0.0 ? duration : 0.0;
    self->generation = generation;
    self->magic = MY_SOUND_MAGIC;
    return self;
}

int my_sound_valid(const my_sound* self) {
    return self != NULL && self->magic == MY_SOUND_MAGIC &&
           my_object_valid(&self->base);
}

void my_sound_get(my_sound* self) {
    if (my_sound_valid(self)) {
        my_object_get(&self->base);
    }
}

void my_sound_put(my_sound* self) {
    if (my_sound_valid(self)) {
        my_object_put(&self->base);
    }
}

double my_sound_duration(const my_sound* self) {
    return my_sound_valid(self) ? self->duration : 0.0;
}

const char* my_sound_name(const my_sound* self) {
    return my_sound_valid(self) ? my_object_name(&self->base) : NULL;
}
