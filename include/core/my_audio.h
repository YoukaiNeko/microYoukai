/* ===========================================================================
 * include/core/my_audio.h - 音频子系统：设备、音效、音乐与音量总线
 *
 * 后端为 SDL2_mixer。my_audio 负责：
 *   - 打开/关闭音频设备，初始化 OGG/MP3 解码器；
 *   - 加载并持有 my_sound / my_music 资源；
 *   - 分配混音通道，播放、停止、暂停与淡入淡出；
 *   - 主音量、音乐、音效、UI 四条音量总线；
 *   - 设备不可用时降级为静音，不阻止游戏启动。
 *
 * 单例约束：
 *   - 一个进程只能有一个 my_audio，与窗口的单例约束一致；
 *   - 应用显式创建并在每帧调用 my_audio_update；alpha5.0 不再有 my_game 单例；
 *   - 独立使用时必须自行调用 my_audio_update 回收已结束播放的引用。
 *
 * 线程模型：
 *   - 全部 my_audio_* / my_sound_* / my_music_* 接口仅在主线程调用；
 *   - SDL_mixer 在音频线程解码和混音，本模块不向调用者暴露音频线程回调。
 *
 * 所有权：
 *   - my_audio 拥有设备与当前音乐的一次强引用；
 *   - 音效/音乐资源由调用者持有；播放时音频子系统临时增加一次引用；
 *   - my_music 必须在 my_audio 释放前释放；my_sound 可在音频关闭后回收。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_AUDIO_H
#define MICRO_YOUKAI_MY_AUDIO_H

#include "my_music.h"
#include "my_sound.h"

#define MY_AUDIO_MAGIC        0x4D594155u /* 'MYAU' */
#define MY_AUDIO_MAX_CHANNELS 64

/* 前向声明：避免公共头文件依赖 SDL_mixer 的具体类型。 */
struct SDL_RWops;

typedef struct my_audio my_audio;

/* 音量总线。MASTER 只作为全局倍率，不能作为播放目标。 */
typedef enum my_audio_bus {
    MY_AUDIO_BUS_MASTER = 0,
    MY_AUDIO_BUS_MUSIC,
    MY_AUDIO_BUS_SFX,
    MY_AUDIO_BUS_UI,
    MY_AUDIO_BUS_COUNT
} my_audio_bus;

/* 设备参数。字段为 0 时使用默认值：
 *   frequency    44100 Hz
 *   channels     2（仅支持 1 或 2）
 *   chunk_size   2048 帧
 *   mix_channels 32（上限 MY_AUDIO_MAX_CHANNELS）
 */
typedef struct my_audio_options {
    int frequency;
    int channels;
    int chunk_size;
    int mix_channels;
} my_audio_options;

/* 把 options 填充为默认值。options 为 NULL 时无操作。 */
void my_audio_options_default(my_audio_options* options);

/* ==========================================================================
 * 生命周期与状态
 * ========================================================================== */

/* 创建音频子系统并尝试打开设备。options 为 NULL 时使用默认参数。
 *
 * 返回值：
 *   - 成功或设备不可用时返回有效对象；设备不可用时 my_audio_available
 *     返回 0，播放接口返回 MY_ENODEV，游戏仍可静音运行；
 *   - 仅当内存不足、参数无法修正或已存在另一个 my_audio 时返回 NULL，
 *     原因由 SDL_GetError() 提供。
 */
my_audio* my_audio_new(const my_audio_options* options);

/* 停止全部通道与音乐，释放当前音乐引用，关闭设备并销毁对象。
 * my_music 必须在调用前释放；my_sound 可以延后释放。 */
void my_audio_free(my_audio* self);

int my_audio_valid(const my_audio* self);

/* 设备是否可用。0 表示静音降级，所有播放接口返回 MY_ENODEV。 */
int my_audio_available(const my_audio* self);

/* 最近一次失败的原因；没有错误时返回空字符串。 */
const char* my_audio_error(const my_audio* self);

/* 设备实际参数。不可用时返回 0。 */
int my_audio_frequency(const my_audio* self);
int my_audio_channels(const my_audio* self);
int my_audio_chunk_size(const my_audio* self);

/* 分配的混音通道数量。不可用时返回 0。 */
int my_audio_channel_count(const my_audio* self);

/* SDL_mixer 成功初始化的解码器位掩码（MIX_INIT_*）。 */
int my_audio_decoder_flags(const my_audio* self);

/* ==========================================================================
 * 资源加载
 *
 * 文件路径使用当前工作目录解析。加载失败返回 NULL，原因写入
 * my_audio_error。_rw 版本遵循 SDL_RWops 所有权：
 *   - freesrc 非 0 时，无论成功失败都由 SDL_mixer 关闭 src；
 *   - freesrc 为 0 时，调用者保留 src 的所有权。
 * ========================================================================== */

my_sound* my_audio_load_sound(my_audio* self, const char* path);
my_sound* my_audio_load_sound_rw(my_audio* self, struct SDL_RWops* src,
                                 int freesrc);

my_music* my_audio_load_music(my_audio* self, const char* path);
my_music* my_audio_load_music_rw(my_audio* self, struct SDL_RWops* src,
                                 int freesrc);

/* ==========================================================================
 * 音量总线
 *
 * 最终音量 = 资源/通道音量 * 所属总线音量 * MY_AUDIO_BUS_MASTER。
 * 音量取值范围为 0.0 到 1.0，超出范围会被截断。
 * ========================================================================== */

void my_audio_set_bus_volume(my_audio* self, my_audio_bus bus, float volume);
float my_audio_bus_volume(const my_audio* self, my_audio_bus bus);

/* 便捷接口，等价于操作 MY_AUDIO_BUS_MASTER。 */
void my_audio_set_master_volume(my_audio* self, float volume);
float my_audio_master_volume(const my_audio* self);

/* ==========================================================================
 * 音效通道
 *
 * loops 语义与 SDL_mixer 一致：0 播放一次，1 播放两次，-1 无限循环。
 * 播放成功返回通道下标（>= 0）；失败返回负错误码：
 *   - MY_ENODEV 设备不可用；
 *   - MY_EINVAL 参数非法；
 *   - MY_EBUSY  没有空闲通道。
 *
 * 播放期间音频子系统持有 my_sound 的引用，调用者可以立即 my_sound_put。
 * ========================================================================== */

/* 在 MY_AUDIO_BUS_SFX 总线上播放。 */
int my_audio_play(my_audio* self, my_sound* sound, int loops, float volume);

/* 指定播放总线。bus 不能为 MY_AUDIO_BUS_MASTER。 */
int my_audio_play_bus(my_audio* self, my_sound* sound, my_audio_bus bus,
                      int loops, float volume);

/* 在 MY_AUDIO_BUS_SFX 总线上淡入播放；fade_ms <= 0 等价于 my_audio_play。 */
int my_audio_play_fade(my_audio* self, my_sound* sound, int loops,
                       float volume, int fade_ms);

/* 停止通道。fade_ms > 0 时淡出，否则立即停止。 */
int my_audio_stop(my_audio* self, int channel, int fade_ms);

void my_audio_pause(my_audio* self, int channel);
void my_audio_resume(my_audio* self, int channel);

int my_audio_channel_playing(const my_audio* self, int channel);
int my_audio_channel_paused(const my_audio* self, int channel);

/* 通道基础音量（不含总线倍率）。 */
int my_audio_set_channel_volume(my_audio* self, int channel, float volume);
float my_audio_channel_volume(const my_audio* self, int channel);
float my_audio_channel_effective_volume(const my_audio* self, int channel);
my_audio_bus my_audio_channel_bus(const my_audio* self, int channel);

/* 当前正在播放的通道数量（包含暂停中的通道）。 */
int my_audio_playing_channels(const my_audio* self);

/* 停止全部通道。fade_ms > 0 时统一淡出。 */
void my_audio_stop_all(my_audio* self, int fade_ms);

/* 暂停/恢复全部通道，不改变音乐状态。 */
void my_audio_pause_all(my_audio* self);
void my_audio_resume_all(my_audio* self);

/* ==========================================================================
 * 音乐
 *
 * 同一时间只有一条音乐流。开始新音乐时旧音乐立即停止并释放引用。
 * 音乐使用 MY_AUDIO_BUS_MUSIC 总线。
 * ========================================================================== */

/* 播放音乐。fade_ms > 0 时淡入。失败返回负错误码。 */
int my_audio_play_music(my_audio* self, my_music* music, int loops,
                        int fade_ms);

/* 停止音乐。fade_ms > 0 时淡出，淡出完成后自动释放引用。 */
void my_audio_stop_music(my_audio* self, int fade_ms);

void my_audio_pause_music(my_audio* self);
void my_audio_resume_music(my_audio* self);

int my_audio_music_playing(const my_audio* self);
int my_audio_music_paused(const my_audio* self);

/* 音乐基础音量（不含总线倍率）。 */
void my_audio_set_music_volume(my_audio* self, float volume);
float my_audio_music_volume(const my_audio* self);

/* 当前音乐；没有音乐时返回 NULL。返回值为借用指针。 */
my_music* my_audio_current_music(const my_audio* self);

/* ==========================================================================
 * 每帧维护
 * ========================================================================== */

/* 回收已结束播放的音效/音乐引用，并推进淡入状态。
 * my_game_step 每帧自动调用；独立使用 my_audio 时必须手动调用。 */
void my_audio_update(my_audio* self);

#endif /* MICRO_YOUKAI_MY_AUDIO_H */
