/* ===========================================================================
 * include/core/my_sound.h - 已解码音效资源
 *
 * my_sound 封装一个 SDL_mixer Mix_Chunk，用于短音效和非流式音频。对象使用
 * 引用计数：
 *   - my_audio_load_sound / my_audio_load_sound_rw 返回时引用计数为 1；
 *   - my_audio_play 播放期间额外持有一个引用，播放结束或停止后释放；
 *   - 调用者可以在播放后立即 my_sound_put，资源由音频子系统保留到播放结束。
 *
 * 约束：
 *   - my_sound 不是场景树节点，不能传给 my_object_add_child；
 *   - my_sound 可以在创建它的 my_audio 释放后回收：Mix_FreeChunk 只释放
 *     PCM 缓冲，不依赖解码器；推荐仍在音频生命周期内释放，便于审计；
 *   - 音频子系统由应用显式释放；场景 leave 回调中释放音效时，调用者必须
 *     保证 my_audio 仍然有效；
 *   - 所有 my_sound_* 接口仅在主线程调用。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_SOUND_H
#define MICRO_YOUKAI_MY_SOUND_H

#include "my_object.h"

#define MY_SOUND_MAGIC 0x4D59534Eu /* 'MYSN' */

typedef struct my_sound my_sound;

/* 增加引用。self 为 NULL 时无操作。 */
void my_sound_get(my_sound* self);

/* 减少引用。最后一个引用释放时销毁底层 Mix_Chunk 与对象。 */
void my_sound_put(my_sound* self);

int my_sound_valid(const my_sound* self);

/* 以秒为单位的时长。格式不支持或对象无效时返回 0。 */
double my_sound_duration(const my_sound* self);

/* 加载时使用的名称，可能为 NULL。所有权归 my_sound。 */
const char* my_sound_name(const my_sound* self);

#endif /* MICRO_YOUKAI_MY_SOUND_H */
