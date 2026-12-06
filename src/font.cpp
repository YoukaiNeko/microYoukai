/* ===========================================================================
 * src/font.cpp - TTF 字体加载
 * =========================================================================== */
#include "my/font.hpp"

#include <SDL2/SDL_ttf.h>

namespace my {

namespace {
bool gTtfReady = false;
} /* namespace */

Font::Font(TTF_Font* ttf, std::string name, int pointSize)
    : ttf_(ttf), name_(std::move(name)), pointSize_(pointSize) {}

Font::~Font() {
    if (ttf_ != nullptr) {
        TTF_CloseFont(ttf_);
        ttf_ = nullptr;
    }
}

std::shared_ptr<Font> Font::load(const std::string& path, int pointSize) {
    if (path.empty() || pointSize <= 0) {
        SDL_SetError("my::Font::load: invalid path or point size");
        return std::shared_ptr<Font>();
    }
    if (!gTtfReady) {
        if (TTF_Init() != 0) {
            SDL_SetError("my::Font::load: TTF_Init failed: %s", TTF_GetError());
            return std::shared_ptr<Font>();
        }
        gTtfReady = true;
    }
    TTF_Font* ttf = TTF_OpenFont(path.c_str(), pointSize);
    if (ttf == nullptr) {
        SDL_SetError("my::Font::load: %s: %s", path.c_str(), TTF_GetError());
        return std::shared_ptr<Font>();
    }
    return std::shared_ptr<Font>(new Font(ttf, path, pointSize));
}

int Font::height() const {
    return ttf_ != nullptr ? TTF_FontHeight(ttf_) : 0;
}

} /* namespace my */
