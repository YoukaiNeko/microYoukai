/* ===========================================================================
 * include/core/my_music.h - 流式音乐资源
 *
 * my_music 封装一个 SDL_mixer Mix_Music。音乐由 SDL_mixer 按格式解码，
 * OGG/MP3 等格式可以流式读取，适合背景音乐；短音效应使用 my_sound。
 *
 * 引用计数规则与 my_sound 相同：
 *   - my_audio_load_music / my_audio_load_music_rw 返回时引用计数为 1；
 *   - my_audio_play_music 在音乐播放期间额外持有一个引用；
 *   - 调用者可以在开始播放后立即 my_music_put。
 *
 * 约束：
 *   - my_music 不是场景树节点；
 *   - 必须在创建它的 my_audio 释放前释放；
 *   - 所有 my_music_* 接口仅在主线程调用。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_MUSIC_H
#define MICRO_YOUKAI_MY_MUSIC_H

#include "my_object.h"

#define MY_MUSIC_MAGIC 0x4D594D55u /* 'MYMU' */

typedef struct my_music my_music;

/* 增加引用。self 为 NULL 时无操作。 */
void my_music_get(my_music* self);

/* 减少引用。最后一个引用释放时销毁底层 Mix_Music 与对象。 */
void my_music_put(my_music* self);

int my_music_valid(const my_music* self);

/* 加载时使用的名称，可能为 NULL。所有权归 my_music。 */
const char* my_music_name(const my_music* self);

#endif /* MICRO_YOUKAI_MY_MUSIC_H */
