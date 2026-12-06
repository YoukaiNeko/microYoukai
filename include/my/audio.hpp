/* ===========================================================================
 * include/my/audio.hpp - SDL2_mixer 音频子系统
 *
 * 设备不可用时静音降级，create 仍返回有效对象。
 * 音效/音乐资源使用 shared_ptr；Audio 在播放期间持有共享引用。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_AUDIO_HPP
#define MICRO_YOUKAI_MY_AUDIO_HPP

#include "my/music.hpp"
#include "my/sound.hpp"

#include <memory>
#include <string>
#include <vector>

struct SDL_RWops;

namespace my {

enum class AudioBus : int {
    Master = 0,
    Music,
    Sfx,
    Ui,
    Count
};

struct AudioOptions {
    int frequency;
    int channels;
    int chunkSize;
    int mixChannels;

    AudioOptions() : frequency(44100), channels(2), chunkSize(2048),
                     mixChannels(32) {}
};

class Audio {
public:
    static std::unique_ptr<Audio> create(const AudioOptions& options =
                                             AudioOptions());
    ~Audio();

    Audio(const Audio&) = delete;
    Audio& operator=(const Audio&) = delete;

    bool available() const { return available_; }
    const std::string& error() const { return error_; }

    int frequency() const { return frequency_; }
    int channels() const { return channels_; }
    int chunkSize() const { return chunkSize_; }
    int channelCount() const { return channelCount_; }
    int decoderFlags() const { return decoderFlags_; }

    std::shared_ptr<Sound> loadSound(const std::string& path);
    std::shared_ptr<Sound> loadSound(SDL_RWops* src, bool freesrc);
    std::shared_ptr<Music> loadMusic(const std::string& path);
    std::shared_ptr<Music> loadMusic(SDL_RWops* src, bool freesrc);

    void setBusVolume(AudioBus bus, float volume);
    float busVolume(AudioBus bus) const;
    void setMasterVolume(float volume);
    float masterVolume() const;

    /* 播放成功返回通道下标（>= 0）；失败返回 -1，原因见 error()。 */
    int play(const std::shared_ptr<Sound>& sound, int loops = 0,
             float volume = 1.0f);
    int playBus(const std::shared_ptr<Sound>& sound, AudioBus bus, int loops,
                float volume);
    int playFade(const std::shared_ptr<Sound>& sound, int loops, float volume,
                 int fadeMs);

    bool stop(int channel, int fadeMs = 0);
    void pause(int channel);
    void resume(int channel);
    bool channelPlaying(int channel) const;
    bool channelPaused(int channel) const;

    bool setChannelVolume(int channel, float volume);
    float channelVolume(int channel) const;
    float channelEffectiveVolume(int channel) const;
    AudioBus channelBus(int channel) const;
    int playingChannels() const;

    void stopAll(int fadeMs = 0);
    void pauseAll();
    void resumeAll();

    bool playMusic(const std::shared_ptr<Music>& music, int loops = -1,
                   int fadeMs = 0);
    void stopMusic(int fadeMs = 0);
    void pauseMusic();
    void resumeMusic();
    bool musicPlaying() const;
    bool musicPaused() const;
    void setMusicVolume(float volume);
    float musicVolume() const { return musicGain_; }
    std::shared_ptr<Music> currentMusic() const { return music_; }

    void update();

private:
    struct Voice {
        std::shared_ptr<Sound> sound;
        AudioBus bus;
        float gain;
        bool fadeIn;
        unsigned int fadeStart;
        unsigned int fadeDuration;

        Voice() : sound(), bus(AudioBus::Sfx), gain(1.0f), fadeIn(false),
                  fadeStart(0), fadeDuration(0) {}
    };

    Audio();
    bool initialize(const AudioOptions& options);
    void cleanup();
    void setError(const std::string& text);
    void clearError() { error_.clear(); }

    bool reclaimChannels();
    void reclaimMusic();
    void applyChannelVolume(int channel);
    void applyMusicVolume();
    void applyVolumes();
    int startChannel(const std::shared_ptr<Sound>& sound, AudioBus bus,
                     int loops, float volume, int fadeMs);

    bool available_;
    bool opened_;
    bool mixerInitialized_;
    bool subsystemInitialized_;

    int frequency_;
    int channels_;
    int chunkSize_;
    int channelCount_;
    int decoderFlags_;

    std::vector<Voice> voices_;
    float busVolume_[static_cast<int>(AudioBus::Count)];
    std::shared_ptr<Music> music_;
    float musicGain_;

    unsigned int generation_;
    std::string error_;
};

} /* namespace my */

#endif /* MICRO_YOUKAI_MY_AUDIO_HPP */
