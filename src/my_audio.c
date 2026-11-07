/* ===========================================================================
 * src/my_audio.c - SDL2_mixer 音频子系统
 *
 * 设备打开失败时保留 my_audio 对象并进入静音降级状态，使 my_game 仍能启动。
 * 播放通道在每帧 my_audio_update 中回收，资源引用不会在音频线程释放。
 * =========================================================================== */
#include "my_audio_internal.h"

#include <SDL2/SDL.h>

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static my_audio* g_audio = NULL;
static unsigned int g_generation = 1u;

/* --------------------------------------------------------------------------
 * 基础工具
 * -------------------------------------------------------------------------- */
static float audio_clamp01(float value) {
    if (!(value > 0.0f)) {
        return 0.0f;
    }
    if (value > 1.0f) {
        return 1.0f;
    }
    return value;
}

static int audio_bus_valid(my_audio_bus bus) {
    return bus >= MY_AUDIO_BUS_MASTER && bus < MY_AUDIO_BUS_COUNT;
}

static int audio_play_bus_valid(my_audio_bus bus) {
    return bus > MY_AUDIO_BUS_MASTER && bus < MY_AUDIO_BUS_COUNT;
}

static int audio_volume_i(float gain) {
    int value = (int)(audio_clamp01(gain) * (float)MIX_MAX_VOLUME + 0.5f);

    if (value < 0) {
        value = 0;
    }
    if (value > MIX_MAX_VOLUME) {
        value = MIX_MAX_VOLUME;
    }
    return value;
}

static float audio_effective_gain(const my_audio* self, my_audio_bus bus,
                                  float gain) {
    float value;

    if (self == NULL || !audio_bus_valid(bus)) {
        return 0.0f;
    }
    value = audio_clamp01(gain) * self->bus_volume[bus];
    if (bus != MY_AUDIO_BUS_MASTER) {
        value *= self->bus_volume[MY_AUDIO_BUS_MASTER];
    }
    return audio_clamp01(value);
}

my_audio* my_audio_current(void) {
    return g_audio;
}

void my_audio_set_error(my_audio* self, const char* format, ...) {
    va_list args;

    if (self == NULL) {
        return;
    }
    if (format == NULL) {
        self->error[0] = '\0';
        return;
    }
    va_start(args, format);
    vsnprintf(self->error, sizeof(self->error), format, args);
    va_end(args);
}

static void audio_clear_error(my_audio* self) {
    if (self != NULL) {
        self->error[0] = '\0';
    }
}

/* --------------------------------------------------------------------------
 * 生命周期
 * -------------------------------------------------------------------------- */
void my_audio_options_default(my_audio_options* options) {
    if (options == NULL) {
        return;
    }
    options->frequency = 44100;
    options->channels = 2;
    options->chunk_size = 2048;
    options->mix_channels = 32;
}

static void audio_cleanup(my_audio* self) {
    int i;

    if (self == NULL) {
        return;
    }

    if (self->opened) {
        Mix_HaltChannel(-1);
        Mix_HaltMusic();
    }

    for (i = 0; i < MY_AUDIO_MAX_CHANNELS; i++) {
        if (self->voices[i].sound != NULL) {
            my_sound_put(self->voices[i].sound);
            memset(&self->voices[i], 0, sizeof(self->voices[i]));
        }
    }
    if (self->music != NULL) {
        my_music_put(self->music);
        self->music = NULL;
    }

    if (self->opened) {
        Mix_CloseAudio();
        self->opened = 0;
    }
    if (self->mixer_initialized) {
        Mix_Quit();
        self->mixer_initialized = 0;
    }
    if (self->subsystem_initialized) {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        self->subsystem_initialized = 0;
    }

    self->available = 0;
    self->channel_count = 0;
}

my_audio* my_audio_new(const my_audio_options* options) {
    my_audio* self;
    my_audio_options defaults;
    int frequency;
    int channels;
    int chunk_size;
    int mix_channels;
    int allocated;
    int actual_frequency = 0;
    int actual_channels = 0;
    Uint16 actual_format = 0;
    int i;

    if (g_audio != NULL) {
        SDL_SetError("my_audio: only one audio subsystem is supported");
        return NULL;
    }

    my_audio_options_default(&defaults);
    if (options != NULL) {
        defaults = *options;
    }

    frequency = defaults.frequency > 0 ? defaults.frequency : 44100;
    channels = defaults.channels > 0 ? defaults.channels : 2;
    chunk_size = defaults.chunk_size > 0 ? defaults.chunk_size : 2048;
    mix_channels = defaults.mix_channels > 0
                       ? defaults.mix_channels
                       : 32;

    if (frequency < 8000 || frequency > 192000) {
        frequency = 44100;
    }
    if (channels != 1 && channels != 2) {
        channels = 2;
    }
    if (chunk_size < 256 || chunk_size > 65536) {
        chunk_size = 2048;
    }
    if (mix_channels > MY_AUDIO_MAX_CHANNELS) {
        mix_channels = MY_AUDIO_MAX_CHANNELS;
    }

    self = (my_audio*)calloc(1, sizeof(*self));
    if (self == NULL) {
        return NULL;
    }
    self->magic = MY_AUDIO_MAGIC;
    self->generation = ++g_generation;
    self->frequency = frequency;
    self->channels = channels;
    self->chunk_size = chunk_size;
    self->channel_count = mix_channels;
    self->music_gain = 1.0f;
    for (i = 0; i < MY_AUDIO_BUS_COUNT; i++) {
        self->bus_volume[i] = 1.0f;
    }

    /* 先登记单例，失败路径仍可通过 my_audio_free 统一清理。 */
    g_audio = self;

    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        my_audio_set_error(self, "audio subsystem: %s", SDL_GetError());
        return self;
    }
    self->subsystem_initialized = 1;

    self->mixer_initialized = 1;
    self->decoder_flags = Mix_Init(MIX_INIT_OGG | MIX_INIT_MP3);
    if (self->decoder_flags == 0) {
        my_audio_set_error(self, "audio decoders: %s", Mix_GetError());
        audio_cleanup(self);
        return self;
    }

    if (Mix_OpenAudio(frequency, AUDIO_S16SYS, channels, chunk_size) != 0) {
        my_audio_set_error(self, "audio device: %s", Mix_GetError());
        audio_cleanup(self);
        return self;
    }
    self->opened = 1;

    if (Mix_QuerySpec(&actual_frequency, &actual_format, &actual_channels)) {
        self->frequency = actual_frequency;
        self->channels = actual_channels;
    } else {
        self->frequency = frequency;
        self->channels = channels;
    }

    allocated = Mix_AllocateChannels(mix_channels);
    if (allocated <= 0) {
        my_audio_set_error(self, "audio channels: %s", Mix_GetError());
        audio_cleanup(self);
        return self;
    }
    if (allocated > MY_AUDIO_MAX_CHANNELS) {
        allocated = MY_AUDIO_MAX_CHANNELS;
    }
    self->channel_count = allocated;
    self->available = 1;
    Mix_VolumeMusic(MIX_MAX_VOLUME);
    audio_clear_error(self);
    return self;
}

void my_audio_free(my_audio* self) {
    if (!my_audio_valid(self)) {
        return;
    }
    audio_cleanup(self);

    if (g_audio == self) {
        g_audio = NULL;
    }
    /* 让仍然存活的 my_sound / my_music 在释放时跳过 Mix_Free*。 */
    g_generation++;
    self->magic = 0;
    free(self);
}

int my_audio_valid(const my_audio* self) {
    return self != NULL && self->magic == MY_AUDIO_MAGIC;
}

int my_audio_available(const my_audio* self) {
    return my_audio_valid(self) && self->available;
}

const char* my_audio_error(const my_audio* self) {
    return my_audio_valid(self) ? self->error : "";
}

int my_audio_frequency(const my_audio* self) {
    return my_audio_available(self) ? self->frequency : 0;
}

int my_audio_channels(const my_audio* self) {
    return my_audio_available(self) ? self->channels : 0;
}

int my_audio_chunk_size(const my_audio* self) {
    return my_audio_available(self) ? self->chunk_size : 0;
}

int my_audio_channel_count(const my_audio* self) {
    return my_audio_available(self) ? self->channel_count : 0;
}

int my_audio_decoder_flags(const my_audio* self) {
    return my_audio_valid(self) ? self->decoder_flags : 0;
}

/* --------------------------------------------------------------------------
 * 资源加载
 * -------------------------------------------------------------------------- */
static double audio_chunk_duration(const my_audio* self, const Mix_Chunk* chunk) {
    int frequency = 0;
    int channels = 0;
    Uint16 format = 0;
    int bytes_per_sample;

    if (self == NULL || chunk == NULL ||
        !Mix_QuerySpec(&frequency, &format, &channels)) {
        return 0.0;
    }
    bytes_per_sample = SDL_AUDIO_BITSIZE(format) / 8;
    if (frequency <= 0 || channels <= 0 || bytes_per_sample <= 0) {
        return 0.0;
    }
    return (double)chunk->alen /
           ((double)frequency * (double)channels * (double)bytes_per_sample);
}

static my_sound* audio_wrap_sound(my_audio* self, Mix_Chunk* chunk,
                                  const char* name) {
    my_sound* sound;
    double duration;

    duration = audio_chunk_duration(self, chunk);
    sound = my_sound_create(chunk, name, duration, self->generation);
    if (sound == NULL) {
        Mix_FreeChunk(chunk);
        my_audio_set_error(self, "sound '%s': out of memory",
                           name != NULL ? name : "(memory)");
        return NULL;
    }
    return sound;
}

static my_music* audio_wrap_music(my_audio* self, Mix_Music* music,
                                  const char* name) {
    my_music* wrapped;

    wrapped = my_music_create(music, name, self->generation);
    if (wrapped == NULL) {
        Mix_FreeMusic(music);
        my_audio_set_error(self, "music '%s': out of memory",
                           name != NULL ? name : "(memory)");
        return NULL;
    }
    return wrapped;
}

my_sound* my_audio_load_sound(my_audio* self, const char* path) {
    Mix_Chunk* chunk;

    if (!my_audio_valid(self)) {
        return NULL;
    }
    if (path == NULL) {
        my_audio_set_error(self, "sound path is NULL");
        return NULL;
    }
    if (!self->available) {
        my_audio_set_error(self, "audio device is not available");
        return NULL;
    }
    chunk = Mix_LoadWAV(path);
    if (chunk == NULL) {
        my_audio_set_error(self, "sound '%s': %s", path, Mix_GetError());
        return NULL;
    }
    return audio_wrap_sound(self, chunk, path);
}

my_sound* my_audio_load_sound_rw(my_audio* self, struct SDL_RWops* src,
                                 int freesrc) {
    Mix_Chunk* chunk;

    if (!my_audio_valid(self)) {
        return NULL;
    }
    if (src == NULL) {
        my_audio_set_error(self, "sound RWops is NULL");
        return NULL;
    }
    if (!self->available) {
        my_audio_set_error(self, "audio device is not available");
        return NULL;
    }
    chunk = Mix_LoadWAV_RW(src, freesrc);
    if (chunk == NULL) {
        my_audio_set_error(self, "sound stream: %s", Mix_GetError());
        return NULL;
    }
    return audio_wrap_sound(self, chunk, "sound");
}

my_music* my_audio_load_music(my_audio* self, const char* path) {
    Mix_Music* music;

    if (!my_audio_valid(self)) {
        return NULL;
    }
    if (path == NULL) {
        my_audio_set_error(self, "music path is NULL");
        return NULL;
    }
    if (!self->available) {
        my_audio_set_error(self, "audio device is not available");
        return NULL;
    }
    music = Mix_LoadMUS(path);
    if (music == NULL) {
        my_audio_set_error(self, "music '%s': %s", path, Mix_GetError());
        return NULL;
    }
    return audio_wrap_music(self, music, path);
}

my_music* my_audio_load_music_rw(my_audio* self, struct SDL_RWops* src,
                                 int freesrc) {
    Mix_Music* music;

    if (!my_audio_valid(self)) {
        return NULL;
    }
    if (src == NULL) {
        my_audio_set_error(self, "music RWops is NULL");
        return NULL;
    }
    if (!self->available) {
        my_audio_set_error(self, "audio device is not available");
        return NULL;
    }
    music = Mix_LoadMUS_RW(src, freesrc);
    if (music == NULL) {
        my_audio_set_error(self, "music stream: %s", Mix_GetError());
        return NULL;
    }
    return audio_wrap_music(self, music, "music");
}

/* --------------------------------------------------------------------------
 * 通道回收与音量
 * -------------------------------------------------------------------------- */
static void audio_release_channel(my_audio* self, int channel) {
    if (self->voices[channel].sound != NULL) {
        my_sound_put(self->voices[channel].sound);
    }
    memset(&self->voices[channel], 0, sizeof(self->voices[channel]));
}

static void audio_reclaim_channels(my_audio* self) {
    int i;

    for (i = 0; i < self->channel_count; i++) {
        if (self->voices[i].sound != NULL &&
            !Mix_Playing(i) && !Mix_Paused(i)) {
            audio_release_channel(self, i);
        }
    }
}

static void audio_reclaim_music(my_audio* self) {
    if (self->music != NULL && !Mix_PlayingMusic() && !Mix_PausedMusic()) {
        my_music_put(self->music);
        self->music = NULL;
    }
}

static void audio_apply_channel_volume(my_audio* self, int channel) {
    my_audio_channel* state;

    if (!my_audio_valid(self) || channel < 0 ||
        channel >= self->channel_count) {
        return;
    }
    state = &self->voices[channel];
    if (state->sound == NULL || state->fade_in) {
        return;
    }
    Mix_Volume(channel, audio_volume_i(
                            audio_effective_gain(self, state->bus,
                                                 state->gain)));
}

static void audio_apply_music_volume(my_audio* self) {
    if (self->music != NULL) {
        Mix_VolumeMusic(audio_volume_i(
            audio_effective_gain(self, MY_AUDIO_BUS_MUSIC,
                                 self->music_gain)));
    }
}

static void audio_apply_volumes(my_audio* self) {
    int i;

    for (i = 0; i < self->channel_count; i++) {
        audio_apply_channel_volume(self, i);
    }
    audio_apply_music_volume(self);
}

/* --------------------------------------------------------------------------
 * 音量总线
 * -------------------------------------------------------------------------- */
void my_audio_set_bus_volume(my_audio* self, my_audio_bus bus, float volume) {
    if (!my_audio_valid(self) || !audio_bus_valid(bus)) {
        return;
    }
    self->bus_volume[bus] = audio_clamp01(volume);
    audio_apply_volumes(self);
}

float my_audio_bus_volume(const my_audio* self, my_audio_bus bus) {
    if (!my_audio_valid(self) || !audio_bus_valid(bus)) {
        return 0.0f;
    }
    return self->bus_volume[bus];
}

void my_audio_set_master_volume(my_audio* self, float volume) {
    my_audio_set_bus_volume(self, MY_AUDIO_BUS_MASTER, volume);
}

float my_audio_master_volume(const my_audio* self) {
    return my_audio_bus_volume(self, MY_AUDIO_BUS_MASTER);
}

/* --------------------------------------------------------------------------
 * 音效播放
 * -------------------------------------------------------------------------- */
static int audio_start_channel(my_audio* self, my_sound* sound,
                               my_audio_bus bus, int loops, float volume,
                               int fade_ms) {
    int channel;
    my_audio_channel* state;

    if (!my_audio_valid(self)) {
        return MY_EINVAL;
    }
    if (!self->available) {
        my_audio_set_error(self, "audio device is not available");
        return MY_ENODEV;
    }
    if (!my_sound_valid(sound)) {
        my_audio_set_error(self, "invalid my_sound");
        return MY_EINVAL;
    }
    if (!audio_play_bus_valid(bus)) {
        my_audio_set_error(self, "invalid audio bus");
        return MY_EINVAL;
    }
    if (loops < -1) {
        loops = -1;
    }

    audio_reclaim_channels(self);
    channel = Mix_PlayChannel(-1, sound->chunk, loops);
    if (channel < 0) {
        my_audio_set_error(self, "no free audio channel: %s", Mix_GetError());
        return MY_EBUSY;
    }
    if (channel >= MY_AUDIO_MAX_CHANNELS ||
        channel >= self->channel_count) {
        Mix_HaltChannel(channel);
        my_audio_set_error(self, "audio channel index out of range");
        return MY_EIO;
    }

    my_sound_get(sound);
    state = &self->voices[channel];
    state->sound = sound;
    state->bus = bus;
    state->gain = audio_clamp01(volume);
    state->fade_in = 0;
    state->fade_start = 0;
    state->fade_duration = 0;

    if (fade_ms > 0) {
        state->fade_in = 1;
        state->fade_start = SDL_GetTicks();
        state->fade_duration = (Uint32)fade_ms;
        Mix_Volume(channel, 0);
    } else {
        Mix_Volume(channel, audio_volume_i(
                               audio_effective_gain(self, bus, state->gain)));
    }
    return channel;
}

int my_audio_play(my_audio* self, my_sound* sound, int loops, float volume) {
    return audio_start_channel(self, sound, MY_AUDIO_BUS_SFX, loops, volume,
                               0);
}

int my_audio_play_bus(my_audio* self, my_sound* sound, my_audio_bus bus,
                      int loops, float volume) {
    return audio_start_channel(self, sound, bus, loops, volume, 0);
}

int my_audio_play_fade(my_audio* self, my_sound* sound, int loops,
                       float volume, int fade_ms) {
    return audio_start_channel(self, sound, MY_AUDIO_BUS_SFX, loops, volume,
                               fade_ms);
}

int my_audio_stop(my_audio* self, int channel, int fade_ms) {
    if (!my_audio_valid(self)) {
        return MY_EINVAL;
    }
    if (!self->available) {
        return MY_OK;
    }
    if (channel < 0 || channel >= self->channel_count) {
        return MY_EINVAL;
    }
    if (fade_ms > 0) {
        if (Mix_Paused(channel)) {
            Mix_Resume(channel);
        }
        Mix_FadeOutChannel(channel, fade_ms);
    } else {
        Mix_HaltChannel(channel);
    }
    return MY_OK;
}

void my_audio_pause(my_audio* self, int channel) {
    if (my_audio_available(self) && channel >= 0 &&
        channel < self->channel_count) {
        Mix_Pause(channel);
    }
}

void my_audio_resume(my_audio* self, int channel) {
    if (my_audio_available(self) && channel >= 0 &&
        channel < self->channel_count) {
        Mix_Resume(channel);
    }
}

int my_audio_channel_playing(const my_audio* self, int channel) {
    if (!my_audio_available(self) || channel < 0 ||
        channel >= self->channel_count) {
        return 0;
    }
    return Mix_Playing(channel) != 0;
}

int my_audio_channel_paused(const my_audio* self, int channel) {
    if (!my_audio_available(self) || channel < 0 ||
        channel >= self->channel_count) {
        return 0;
    }
    return Mix_Paused(channel) != 0;
}

int my_audio_set_channel_volume(my_audio* self, int channel, float volume) {
    if (!my_audio_valid(self)) {
        return MY_EINVAL;
    }
    if (!self->available) {
        return MY_ENODEV;
    }
    if (channel < 0 || channel >= self->channel_count) {
        return MY_EINVAL;
    }
    self->voices[channel].gain = audio_clamp01(volume);
    audio_apply_channel_volume(self, channel);
    return MY_OK;
}

float my_audio_channel_volume(const my_audio* self, int channel) {
    if (!my_audio_valid(self) || channel < 0 ||
        channel >= self->channel_count) {
        return 0.0f;
    }
    return self->voices[channel].gain;
}

float my_audio_channel_effective_volume(const my_audio* self, int channel) {
    if (!my_audio_valid(self) || channel < 0 ||
        channel >= self->channel_count ||
        self->voices[channel].sound == NULL) {
        return 0.0f;
    }
    return audio_effective_gain(self, self->voices[channel].bus,
                                self->voices[channel].gain);
}

my_audio_bus my_audio_channel_bus(const my_audio* self, int channel) {
    if (!my_audio_valid(self) || channel < 0 ||
        channel >= self->channel_count ||
        self->voices[channel].sound == NULL) {
        return MY_AUDIO_BUS_COUNT;
    }
    return self->voices[channel].bus;
}

int my_audio_playing_channels(const my_audio* self) {
    int count = 0;
    int i;

    if (!my_audio_available(self)) {
        return 0;
    }
    for (i = 0; i < self->channel_count; i++) {
        if (self->voices[i].sound != NULL && Mix_Playing(i)) {
            count++;
        }
    }
    return count;
}

void my_audio_stop_all(my_audio* self, int fade_ms) {
    if (!my_audio_available(self)) {
        return;
    }
    if (fade_ms > 0) {
        Mix_Resume(-1);
        Mix_FadeOutChannel(-1, fade_ms);
    } else {
        Mix_HaltChannel(-1);
    }
}

void my_audio_pause_all(my_audio* self) {
    if (my_audio_available(self)) {
        Mix_Pause(-1);
    }
}

void my_audio_resume_all(my_audio* self) {
    if (my_audio_available(self)) {
        Mix_Resume(-1);
    }
}

/* --------------------------------------------------------------------------
 * 音乐
 * -------------------------------------------------------------------------- */
int my_audio_play_music(my_audio* self, my_music* music, int loops,
                        int fade_ms) {
    int result;

    if (!my_audio_valid(self)) {
        return MY_EINVAL;
    }
    if (!self->available) {
        my_audio_set_error(self, "audio device is not available");
        return MY_ENODEV;
    }
    if (!my_music_valid(music)) {
        my_audio_set_error(self, "invalid my_music");
        return MY_EINVAL;
    }
    if (loops < -1) {
        loops = -1;
    }

    /* 先持有新引用：music 可能与当前音乐相同。 */
    my_music_get(music);
    if (self->music != NULL) {
        Mix_HaltMusic();
        my_music_put(self->music);
    }
    self->music = music;
    Mix_VolumeMusic(audio_volume_i(
        audio_effective_gain(self, MY_AUDIO_BUS_MUSIC, self->music_gain)));

    if (fade_ms > 0) {
        result = Mix_FadeInMusic(music->music, loops, fade_ms);
    } else {
        result = Mix_PlayMusic(music->music, loops);
    }
    if (result != 0) {
        Mix_HaltMusic();
        my_audio_set_error(self, "play music: %s", Mix_GetError());
        my_music_put(self->music);
        self->music = NULL;
        return MY_EIO;
    }
    return MY_OK;
}

void my_audio_stop_music(my_audio* self, int fade_ms) {
    if (!my_audio_available(self)) {
        return;
    }
    if (fade_ms > 0) {
        if (Mix_PausedMusic()) {
            Mix_ResumeMusic();
        }
        Mix_FadeOutMusic(fade_ms);
    } else {
        Mix_HaltMusic();
    }
}

void my_audio_pause_music(my_audio* self) {
    if (my_audio_available(self)) {
        Mix_PauseMusic();
    }
}

void my_audio_resume_music(my_audio* self) {
    if (my_audio_available(self)) {
        Mix_ResumeMusic();
    }
}

int my_audio_music_playing(const my_audio* self) {
    return my_audio_available(self) && Mix_PlayingMusic() != 0;
}

int my_audio_music_paused(const my_audio* self) {
    return my_audio_available(self) && Mix_PausedMusic() != 0;
}

void my_audio_set_music_volume(my_audio* self, float volume) {
    if (!my_audio_valid(self)) {
        return;
    }
    self->music_gain = audio_clamp01(volume);
    audio_apply_music_volume(self);
}

float my_audio_music_volume(const my_audio* self) {
    return my_audio_valid(self) ? self->music_gain : 0.0f;
}

my_music* my_audio_current_music(const my_audio* self) {
    return my_audio_valid(self) ? self->music : NULL;
}

/* --------------------------------------------------------------------------
 * 每帧维护
 * -------------------------------------------------------------------------- */
void my_audio_update(my_audio* self) {
    Uint32 now;
    int i;

    if (!my_audio_available(self)) {
        return;
    }

    audio_reclaim_channels(self);
    now = SDL_GetTicks();
    for (i = 0; i < self->channel_count; i++) {
        my_audio_channel* state = &self->voices[i];
        float target;

        if (state->sound == NULL || !state->fade_in) {
            continue;
        }
        target = audio_effective_gain(self, state->bus, state->gain);
        if (state->fade_duration == 0 ||
            now - state->fade_start >= state->fade_duration) {
            state->fade_in = 0;
            Mix_Volume(i, audio_volume_i(target));
        } else {
            float progress = (float)(now - state->fade_start) /
                             (float)state->fade_duration;

            Mix_Volume(i, audio_volume_i(target * progress));
        }
    }

    audio_reclaim_music(self);
}
