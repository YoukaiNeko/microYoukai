/* ===========================================================================
 * include/my/sound.hpp - 已解码音效资源（共享所有权）
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_SOUND_HPP
#define MICRO_YOUKAI_MY_SOUND_HPP

#include <memory>
#include <string>

struct Mix_Chunk;

namespace my {

class Audio;

class Sound {
public:
    ~Sound();

    Sound(const Sound&) = delete;
    Sound& operator=(const Sound&) = delete;

    double duration() const { return duration_; }
    const std::string& name() const { return name_; }
    unsigned int generation() const { return generation_; }

private:
    friend class Audio;
    friend class Music;

    Sound(Mix_Chunk* chunk, std::string name, double duration,
          unsigned int generation);

    Mix_Chunk* chunk_;
    std::string name_;
    double duration_;
    unsigned int generation_;
};

} /* namespace my */

#endif /* MICRO_YOUKAI_MY_SOUND_HPP */
