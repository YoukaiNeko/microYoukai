/* ===========================================================================
 * src/my_audio_internal.h - 音频子系统内部定义
 *
 * 公共头文件只暴露不透明类型；本文件集中定义 my_audio、my_sound、my_music
 * 的存储布局，供 my_audio.c、my_sound.c、my_music.c 共享。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_AUDIO_INTERNAL_H
#define MICRO_YOUKAI_MY_AUDIO_INTERNAL_H

#include "core/my_audio.h"

#include <SDL2/SDL_mixer.h>

#include <stdint.h>

#define MY_AUDIO_ERROR_CAPACITY 256

struct my_sound {
    my_object base;                 /* R1：首成员 */
    Mix_Chunk* chunk;               /* SDL_mixer 音效数据 */
    double duration;                /* 秒；未知时为 0 */
    unsigned int generation;        /* 创建它的音频子系统代号 */
    uint32_t magic;
};

struct my_music {
    my_object base;                 /* R1：首成员 */
    Mix_Music* music;               /* SDL_mixer 音乐流 */
    unsigned int generation;        /* 创建它的音频子系统代号 */
    uint32_t magic;
};

typedef struct my_audio_channel {
    my_sound* sound;                /* 播放期间持有的强引用 */
    my_audio_bus bus;
    float gain;                     /* 调用者音量，不含总线倍率 */
    int fade_in;                    /* 非零表示淡入尚未完成 */
    Uint32 fade_start;
    Uint32 fade_duration;
} my_audio_channel;

struct my_audio {
    int available;                  /* 设备与混音器均可用 */
    int opened;                     /* Mix_OpenAudio 成功 */
    int mixer_initialized;          /* Mix_Init 已调用 */
    int subsystem_initialized;      /* SDL_INIT_AUDIO 已初始化 */

    int frequency;
    int channels;
    int chunk_size;
    int channel_count;
    int decoder_flags;

    my_audio_channel voices[MY_AUDIO_MAX_CHANNELS];
    float bus_volume[MY_AUDIO_BUS_COUNT];

    my_music* music;                /* 当前音乐持有的强引用 */
    float music_gain;

    unsigned int generation;
    char error[MY_AUDIO_ERROR_CAPACITY];
    uint32_t magic;
};

/* 当前音频子系统。供资源对象在释放时判断设备是否仍然有效。 */
my_audio* my_audio_current(void);

/* 写入错误文本；format 为 NULL 时清空。 */
void my_audio_set_error(my_audio* self, const char* format, ...);

/* 资源构造函数：接管 chunk/music 的所有权。失败返回 NULL。 */
my_sound* my_sound_create(Mix_Chunk* chunk, const char* name, double duration,
                          unsigned int generation);
my_music* my_music_create(Mix_Music* music, const char* name,
                          unsigned int generation);

#endif /* MICRO_YOUKAI_MY_AUDIO_INTERNAL_H */
