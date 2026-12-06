/* ===========================================================================
 * src/audio.cpp - SDL2_mixer 音频子系统、音效与音乐资源
 * =========================================================================== */
#include "my/audio.hpp"

#include "my/window.hpp"

#include <SDL2/SDL.h>
#include <SDL2/SDL_mixer.h>

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>

namespace my {

namespace {

Audio* gAudio = nullptr;
unsigned int gGeneration = 1u;

float clamp01(float value) {
    if (!(value > 0.0f)) {
        return 0.0f;
    }
    if (value > 1.0f) {
        return 1.0f;
    }
    return value;
}

bool busValid(AudioBus bus) {
    return bus >= AudioBus::Master && bus < AudioBus::Count;
}

bool playBusValid(AudioBus bus) {
    return bus > AudioBus::Master && bus < AudioBus::Count;
}

int volumeInt(float gain) {
    int value = static_cast<int>(clamp01(gain) *
                                     static_cast<float>(MIX_MAX_VOLUME) +
                                 0.5f);
    if (value < 0) value = 0;
    if (value > MIX_MAX_VOLUME) value = MIX_MAX_VOLUME;
    return value;
}

std::string mixError(const char* prefix) {
    std::string out(prefix != nullptr ? prefix : "");
    const char* detail = Mix_GetError();
    if (detail != nullptr && detail[0] != '\0') {
        out += ": ";
        out += detail;
    }
    return out;
}

} /* namespace */

namespace detail {

bool canFreeMusic(unsigned int generation) {
    return gAudio != nullptr && gGeneration == generation;
}

unsigned int audioGeneration() {
    return gGeneration;
}

} /* namespace detail */

/* ==========================================================================
 * Sound / Music
 * ========================================================================== */
Sound::Sound(Mix_Chunk* chunk, std::string name, double duration,
             unsigned int generation)
    : chunk_(chunk), name_(std::move(name)), duration_(duration),
      generation_(generation) {}

Sound::~Sound() {
    if (chunk_ != nullptr) {
        Mix_FreeChunk(chunk_);
        chunk_ = nullptr;
    }
}

Music::Music(Mix_Music* music, std::string name, unsigned int generation)
    : music_(music), name_(std::move(name)), generation_(generation) {}

Music::~Music() {
    if (music_ != nullptr && detail::canFreeMusic(generation_)) {
        Mix_FreeMusic(music_);
    }
    music_ = nullptr;
}

/* ==========================================================================
 * Audio
 * ========================================================================== */
Audio::Audio()
    : available_(false), opened_(false), mixerInitialized_(false),
      subsystemInitialized_(false), frequency_(44100), channels_(2),
      chunkSize_(2048), channelCount_(0), decoderFlags_(0), voices_(),
      busVolume_(), music_(), musicGain_(1.0f), generation_(0u), error_() {
    for (int i = 0; i < static_cast<int>(AudioBus::Count); ++i) {
        busVolume_[i] = 1.0f;
    }
}

Audio::~Audio() {
    cleanup();
    if (gAudio == this) {
        gAudio = nullptr;
        ++gGeneration;
    }
}

std::unique_ptr<Audio> Audio::create(const AudioOptions& options) {
    if (gAudio != nullptr) {
        SDL_SetError("my::Audio: only one audio subsystem is supported");
        return std::unique_ptr<Audio>();
    }
    std::unique_ptr<Audio> audio(new Audio());
    (void)audio->initialize(options);
    return audio;
}

void Audio::setError(const std::string& text) {
    error_ = text;
}

bool Audio::initialize(const AudioOptions& options) {
    int frequency = options.frequency > 0 ? options.frequency : 44100;
    int channels = options.channels > 0 ? options.channels : 2;
    int chunkSize = options.chunkSize > 0 ? options.chunkSize : 2048;
    int mixChannels = options.mixChannels > 0 ? options.mixChannels : 32;

    if (frequency < 8000 || frequency > 192000) frequency = 44100;
    if (channels != 1 && channels != 2) channels = 2;
    if (chunkSize < 256 || chunkSize > 65536) chunkSize = 2048;
    if (mixChannels > 64) mixChannels = 64;

    frequency_ = frequency;
    channels_ = channels;
    chunkSize_ = chunkSize;
    channelCount_ = mixChannels;
    generation_ = ++gGeneration;
    gAudio = this;
    gGeneration = generation_;

    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        setError(std::string("audio subsystem: ") + SDL_GetError());
        return true;
    }
    subsystemInitialized_ = true;

    mixerInitialized_ = true;
    decoderFlags_ = Mix_Init(MIX_INIT_OGG | MIX_INIT_MP3);
    if (decoderFlags_ == 0) {
        setError(mixError("audio decoders"));
        cleanup();
        return true;
    }

    if (Mix_OpenAudio(frequency_, AUDIO_S16SYS, channels_, chunkSize_) != 0) {
        setError(mixError("audio device"));
        cleanup();
        return true;
    }
    opened_ = true;

    int actualFrequency = 0;
    int actualChannels = 0;
    Uint16 actualFormat = 0;
    if (Mix_QuerySpec(&actualFrequency, &actualFormat, &actualChannels)) {
        frequency_ = actualFrequency;
        channels_ = actualChannels;
    }

    const int allocated = Mix_AllocateChannels(mixChannels);
    if (allocated <= 0) {
        setError(mixError("audio channels"));
        cleanup();
        return true;
    }
    channelCount_ = allocated > 64 ? 64 : allocated;
    voices_.assign(static_cast<std::size_t>(channelCount_), Voice());
    available_ = true;
    Mix_VolumeMusic(MIX_MAX_VOLUME);
    error_.clear();
    return true;
}

void Audio::cleanup() {
    if (opened_) {
        Mix_HaltChannel(-1);
        Mix_HaltMusic();
    }
    voices_.clear();
    music_.reset();

    if (opened_) {
        Mix_CloseAudio();
        opened_ = false;
    }
    if (mixerInitialized_) {
        Mix_Quit();
        mixerInitialized_ = false;
    }
    if (subsystemInitialized_) {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        subsystemInitialized_ = false;
    }
    available_ = false;
    channelCount_ = 0;
}

/* --------------------------------------------------------------------------
 * 资源加载
 * -------------------------------------------------------------------------- */
std::shared_ptr<Sound> Audio::loadSound(const std::string& path) {
    if (!available_) {
        setError("audio device is not available");
        return std::shared_ptr<Sound>();
    }
    Mix_Chunk* chunk = Mix_LoadWAV(path.c_str());
    if (chunk == nullptr) {
        setError(mixError(("sound '" + path + "'").c_str()));
        return std::shared_ptr<Sound>();
    }

    int frequency = 0;
    int channels = 0;
    Uint16 format = 0;
    double duration = 0.0;
    if (Mix_QuerySpec(&frequency, &format, &channels) && frequency > 0 &&
        channels > 0) {
        const int bytesPerSample = SDL_AUDIO_BITSIZE(format) / 8;
        if (bytesPerSample > 0) {
            duration = static_cast<double>(chunk->alen) /
                       (static_cast<double>(frequency) *
                        static_cast<double>(channels) *
                        static_cast<double>(bytesPerSample));
        }
    }
    std::shared_ptr<Sound> sound(new Sound(chunk, path, duration,
                                           generation_));
    if (!sound) {
        Mix_FreeChunk(chunk);
        setError("sound allocation failed");
        return std::shared_ptr<Sound>();
    }
    return sound;
}

std::shared_ptr<Sound> Audio::loadSound(SDL_RWops* src, bool freesrc) {
    if (!available_) {
        setError("audio device is not available");
        return std::shared_ptr<Sound>();
    }
    if (src == nullptr) {
        setError("sound RWops is NULL");
        return std::shared_ptr<Sound>();
    }
    Mix_Chunk* chunk = Mix_LoadWAV_RW(src, freesrc ? 1 : 0);
    if (chunk == nullptr) {
        setError(mixError("sound stream"));
        return std::shared_ptr<Sound>();
    }
    std::shared_ptr<Sound> sound(
        new Sound(chunk, "sound", 0.0, generation_));
    if (!sound) {
        Mix_FreeChunk(chunk);
        setError("sound allocation failed");
        return std::shared_ptr<Sound>();
    }
    return sound;
}

std::shared_ptr<Music> Audio::loadMusic(const std::string& path) {
    if (!available_) {
        setError("audio device is not available");
        return std::shared_ptr<Music>();
    }
    Mix_Music* music = Mix_LoadMUS(path.c_str());
    if (music == nullptr) {
        setError(mixError(("music '" + path + "'").c_str()));
        return std::shared_ptr<Music>();
    }
    std::shared_ptr<Music> wrapped(
        new Music(music, path, generation_));
    if (!wrapped) {
        Mix_FreeMusic(music);
        setError("music allocation failed");
        return std::shared_ptr<Music>();
    }
    return wrapped;
}

std::shared_ptr<Music> Audio::loadMusic(SDL_RWops* src, bool freesrc) {
    if (!available_) {
        setError("audio device is not available");
        return std::shared_ptr<Music>();
    }
    if (src == nullptr) {
        setError("music RWops is NULL");
        return std::shared_ptr<Music>();
    }
    Mix_Music* music = Mix_LoadMUS_RW(src, freesrc ? 1 : 0);
    if (music == nullptr) {
        setError(mixError("music stream"));
        return std::shared_ptr<Music>();
    }
    std::shared_ptr<Music> wrapped(
        new Music(music, "music", generation_));
    if (!wrapped) {
        Mix_FreeMusic(music);
        setError("music allocation failed");
        return std::shared_ptr<Music>();
    }
    return wrapped;
}

/* --------------------------------------------------------------------------
 * 音量
 * -------------------------------------------------------------------------- */
float Audio::busVolume(AudioBus bus) const {
    if (!busValid(bus)) {
        return 0.0f;
    }
    return busVolume_[static_cast<int>(bus)];
}

void Audio::setBusVolume(AudioBus bus, float volume) {
    if (!busValid(bus)) {
        return;
    }
    busVolume_[static_cast<int>(bus)] = clamp01(volume);
    applyVolumes();
}

void Audio::setMasterVolume(float volume) {
    setBusVolume(AudioBus::Master, volume);
}

float Audio::masterVolume() const {
    return busVolume(AudioBus::Master);
}

void Audio::applyChannelVolume(int channel) {
    if (!available_ || channel < 0 ||
        channel >= static_cast<int>(voices_.size())) {
        return;
    }
    Voice& voice = voices_[static_cast<std::size_t>(channel)];
    if (!voice.sound || voice.fadeIn) {
        return;
    }
    const float gain = clamp01(voice.gain) *
                       busVolume_[static_cast<int>(voice.bus)] *
                       busVolume_[static_cast<int>(AudioBus::Master)];
    Mix_Volume(channel, volumeInt(gain));
}

void Audio::applyMusicVolume() {
    if (music_) {
        const float gain = clamp01(musicGain_) *
                           busVolume_[static_cast<int>(AudioBus::Music)] *
                           busVolume_[static_cast<int>(AudioBus::Master)];
        Mix_VolumeMusic(volumeInt(gain));
    }
}

void Audio::applyVolumes() {
    for (int i = 0; i < static_cast<int>(voices_.size()); ++i) {
        applyChannelVolume(i);
    }
    applyMusicVolume();
}

/* --------------------------------------------------------------------------
 * 音效通道
 * -------------------------------------------------------------------------- */
bool Audio::reclaimChannels() {
    bool changed = false;
    for (int i = 0; i < static_cast<int>(voices_.size()); ++i) {
        Voice& voice = voices_[static_cast<std::size_t>(i)];
        if (voice.sound && !Mix_Playing(i) && !Mix_Paused(i)) {
            voice = Voice();
            changed = true;
        }
    }
    return changed;
}

int Audio::startChannel(const std::shared_ptr<Sound>& sound, AudioBus bus,
                        int loops, float volume, int fadeMs) {
    if (!available_) {
        setError("audio device is not available");
        return -1;
    }
    if (!sound) {
        setError("invalid Sound");
        return -1;
    }
    if (!playBusValid(bus)) {
        setError("invalid audio bus");
        return -1;
    }
    if (loops < -1) loops = -1;

    reclaimChannels();
    const int channel = Mix_PlayChannel(-1, sound->chunk_, loops);
    if (channel < 0) {
        setError(mixError("no free audio channel"));
        return -1;
    }
    if (channel >= static_cast<int>(voices_.size())) {
        Mix_HaltChannel(channel);
        setError("audio channel index out of range");
        return -1;
    }

    Voice& voice = voices_[static_cast<std::size_t>(channel)];
    voice.sound = sound;
    voice.bus = bus;
    voice.gain = clamp01(volume);
    voice.fadeIn = false;
    voice.fadeStart = 0;
    voice.fadeDuration = 0;

    if (fadeMs > 0) {
        voice.fadeIn = true;
        voice.fadeStart = SDL_GetTicks();
        voice.fadeDuration = static_cast<Uint32>(fadeMs);
        Mix_Volume(channel, 0);
    } else {
        applyChannelVolume(channel);
    }
    return channel;
}

int Audio::play(const std::shared_ptr<Sound>& sound, int loops,
                float volume) {
    return startChannel(sound, AudioBus::Sfx, loops, volume, 0);
}

int Audio::playBus(const std::shared_ptr<Sound>& sound, AudioBus bus,
                   int loops, float volume) {
    return startChannel(sound, bus, loops, volume, 0);
}

int Audio::playFade(const std::shared_ptr<Sound>& sound, int loops,
                    float volume, int fadeMs) {
    return startChannel(sound, AudioBus::Sfx, loops, volume, fadeMs);
}

bool Audio::stop(int channel, int fadeMs) {
    if (!available_) {
        return true;
    }
    if (channel < 0 || channel >= static_cast<int>(voices_.size())) {
        return false;
    }
    if (fadeMs > 0) {
        if (Mix_Paused(channel)) {
            Mix_Resume(channel);
        }
        Mix_FadeOutChannel(channel, fadeMs);
    } else {
        Mix_HaltChannel(channel);
    }
    return true;
}

void Audio::pause(int channel) {
    if (available_ && channel >= 0 &&
        channel < static_cast<int>(voices_.size())) {
        Mix_Pause(channel);
    }
}

void Audio::resume(int channel) {
    if (available_ && channel >= 0 &&
        channel < static_cast<int>(voices_.size())) {
        Mix_Resume(channel);
    }
}

bool Audio::channelPlaying(int channel) const {
    return available_ && channel >= 0 &&
           channel < static_cast<int>(voices_.size()) &&
           Mix_Playing(channel) != 0;
}

bool Audio::channelPaused(int channel) const {
    return available_ && channel >= 0 &&
           channel < static_cast<int>(voices_.size()) &&
           Mix_Paused(channel) != 0;
}

bool Audio::setChannelVolume(int channel, float volume) {
    if (!available_) {
        return false;
    }
    if (channel < 0 || channel >= static_cast<int>(voices_.size())) {
        return false;
    }
    voices_[static_cast<std::size_t>(channel)].gain = clamp01(volume);
    applyChannelVolume(channel);
    return true;
}

float Audio::channelVolume(int channel) const {
    if (channel < 0 || channel >= static_cast<int>(voices_.size())) {
        return 0.0f;
    }
    return voices_[static_cast<std::size_t>(channel)].gain;
}

float Audio::channelEffectiveVolume(int channel) const {
    if (!available_ || channel < 0 ||
        channel >= static_cast<int>(voices_.size())) {
        return 0.0f;
    }
    const Voice& voice = voices_[static_cast<std::size_t>(channel)];
    if (!voice.sound) {
        return 0.0f;
    }
    return clamp01(voice.gain) * busVolume_[static_cast<int>(voice.bus)] *
           busVolume_[static_cast<int>(AudioBus::Master)];
}

AudioBus Audio::channelBus(int channel) const {
    if (channel < 0 || channel >= static_cast<int>(voices_.size()) ||
        !voices_[static_cast<std::size_t>(channel)].sound) {
        return AudioBus::Count;
    }
    return voices_[static_cast<std::size_t>(channel)].bus;
}

int Audio::playingChannels() const {
    int count = 0;
    if (!available_) {
        return 0;
    }
    for (int i = 0; i < static_cast<int>(voices_.size()); ++i) {
        if (voices_[static_cast<std::size_t>(i)].sound && Mix_Playing(i)) {
            ++count;
        }
    }
    return count;
}

void Audio::stopAll(int fadeMs) {
    if (!available_) {
        return;
    }
    if (fadeMs > 0) {
        Mix_Resume(-1);
        Mix_FadeOutChannel(-1, fadeMs);
    } else {
        Mix_HaltChannel(-1);
    }
}

void Audio::pauseAll() {
    if (available_) {
        Mix_Pause(-1);
    }
}

void Audio::resumeAll() {
    if (available_) {
        Mix_Resume(-1);
    }
}

/* --------------------------------------------------------------------------
 * 音乐
 * -------------------------------------------------------------------------- */
bool Audio::playMusic(const std::shared_ptr<Music>& music, int loops,
                      int fadeMs) {
    if (!available_) {
        setError("audio device is not available");
        return false;
    }
    if (!music) {
        setError("invalid Music");
        return false;
    }
    if (loops < -1) loops = -1;

    if (music_) {
        Mix_HaltMusic();
        music_.reset();
    }
    music_ = music;
    applyMusicVolume();

    const int result = fadeMs > 0
                           ? Mix_FadeInMusic(music->music_, loops, fadeMs)
                           : Mix_PlayMusic(music->music_, loops);
    if (result != 0) {
        Mix_HaltMusic();
        setError(mixError("play music"));
        music_.reset();
        return false;
    }
    return true;
}

void Audio::stopMusic(int fadeMs) {
    if (!available_) {
        return;
    }
    if (fadeMs > 0) {
        if (Mix_PausedMusic()) {
            Mix_ResumeMusic();
        }
        Mix_FadeOutMusic(fadeMs);
    } else {
        Mix_HaltMusic();
    }
}

void Audio::pauseMusic() {
    if (available_) {
        Mix_PauseMusic();
    }
}

void Audio::resumeMusic() {
    if (available_) {
        Mix_ResumeMusic();
    }
}

bool Audio::musicPlaying() const {
    return available_ && Mix_PlayingMusic() != 0;
}

bool Audio::musicPaused() const {
    return available_ && Mix_PausedMusic() != 0;
}

void Audio::setMusicVolume(float volume) {
    musicGain_ = clamp01(volume);
    applyMusicVolume();
}

void Audio::reclaimMusic() {
    if (music_ && !Mix_PlayingMusic() && !Mix_PausedMusic()) {
        music_.reset();
    }
}

void Audio::update() {
    if (!available_) {
        return;
    }
    reclaimChannels();
    const Uint32 now = SDL_GetTicks();
    for (int i = 0; i < static_cast<int>(voices_.size()); ++i) {
        Voice& voice = voices_[static_cast<std::size_t>(i)];
        if (!voice.sound || !voice.fadeIn) {
            continue;
        }
        const float target = clamp01(voice.gain) *
                             busVolume_[static_cast<int>(voice.bus)] *
                             busVolume_[static_cast<int>(AudioBus::Master)];
        if (voice.fadeDuration == 0 ||
            now - voice.fadeStart >= voice.fadeDuration) {
            voice.fadeIn = false;
            Mix_Volume(i, volumeInt(target));
        } else {
            const float progress =
                static_cast<float>(now - voice.fadeStart) /
                static_cast<float>(voice.fadeDuration);
            Mix_Volume(i, volumeInt(target * progress));
        }
    }
    reclaimMusic();
}

} /* namespace my */
