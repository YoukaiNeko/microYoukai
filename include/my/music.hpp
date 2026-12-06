/* ===========================================================================
 * include/my/music.hpp - 流式音乐资源（共享所有权）
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_MUSIC_HPP
#define MICRO_YOUKAI_MY_MUSIC_HPP

#include <memory>
#include <string>

struct _Mix_Music;
typedef struct _Mix_Music Mix_Music;

namespace my {

class Audio;

class Music {
public:
    ~Music();

    Music(const Music&) = delete;
    Music& operator=(const Music&) = delete;

    const std::string& name() const { return name_; }
    unsigned int generation() const { return generation_; }

private:
    friend class Audio;

    Music(Mix_Music* music, std::string name, unsigned int generation);

    Mix_Music* music_;
    std::string name_;
    unsigned int generation_;
};

} /* namespace my */

#endif /* MICRO_YOUKAI_MY_MUSIC_HPP */
