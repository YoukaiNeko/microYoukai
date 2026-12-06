/* ===========================================================================
 * src/texture.cpp - 纹理加载、POT 转换与 GL 上传
 * =========================================================================== */
#include "my/texture.hpp"

#include <SDL2/SDL_image.h>
#include <SDL2/SDL_opengl.h>

#include <cstdlib>
#include <cstring>
#include <limits>

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

namespace my {

namespace {

int nextPot(int value) {
    int pot = 1;
    if (value <= 0) {
        return 0;
    }
    while (pot < value) {
        if (pot >= (1 << 30)) {
            return 0;
        }
        pot <<= 1;
    }
    return pot;
}

} /* namespace */

Texture::Texture()
    : id_(0u), width_(0), height_(0), texWidth_(0), texHeight_(0), name_() {}

Texture::~Texture() {
    if (id_ != 0u) {
        GLuint id = id_;
        glDeleteTextures(1, &id);
        id_ = 0u;
    }
}

std::shared_ptr<Texture> Texture::fromSurface(SDL_Surface* surface) {
    if (surface == nullptr) {
        SDL_SetError("my::Texture: NULL surface");
        return std::shared_ptr<Texture>();
    }

    SDL_Surface* converted =
        SDL_ConvertSurfaceFormat(surface, SDL_PIXELFORMAT_RGBA32, 0);
    if (converted == nullptr) {
        return std::shared_ptr<Texture>();
    }

    const int w = converted->w;
    const int h = converted->h;
    const int texW = nextPot(w);
    const int texH = nextPot(h);
    if (w <= 0 || h <= 0 || texW <= 0 || texH <= 0 ||
        static_cast<std::size_t>(texW) >
            std::numeric_limits<std::size_t>::max() / 4u /
                static_cast<std::size_t>(texH)) {
        SDL_FreeSurface(converted);
        SDL_SetError("my::Texture: surface is too large for a POT texture");
        return std::shared_ptr<Texture>();
    }

    const std::size_t rowBytes = static_cast<std::size_t>(w) * 4u;
    const std::size_t flippedSize =
        static_cast<std::size_t>(texW) * static_cast<std::size_t>(texH) * 4u;
    unsigned char* flipped =
        static_cast<unsigned char*>(std::calloc(1, flippedSize));
    if (flipped == nullptr) {
        SDL_FreeSurface(converted);
        SDL_SetError("my::Texture: out of memory");
        return std::shared_ptr<Texture>();
    }

    bool locked = false;
    if (SDL_MUSTLOCK(converted)) {
        if (SDL_LockSurface(converted) != 0) {
            std::free(flipped);
            SDL_FreeSurface(converted);
            return std::shared_ptr<Texture>();
        }
        locked = true;
    }
    const unsigned char* src =
        static_cast<const unsigned char*>(converted->pixels);
    for (int y = 0; y < h; ++y) {
        std::memcpy(flipped + static_cast<std::size_t>(y) *
                                  static_cast<std::size_t>(texW) * 4u,
                    src + static_cast<std::size_t>(h - 1 - y) *
                              static_cast<std::size_t>(converted->pitch),
                    rowBytes);
    }
    if (locked) {
        SDL_UnlockSurface(converted);
    }
    SDL_FreeSurface(converted);

    std::shared_ptr<Texture> tex(new Texture());
    tex->width_ = w;
    tex->height_ = h;
    tex->texWidth_ = texW;
    tex->texHeight_ = texH;

    GLuint id = 0;
    glGenTextures(1, &id);
    if (id == 0u) {
        std::free(flipped);
        SDL_SetError("my::Texture: glGenTextures failed");
        return std::shared_ptr<Texture>();
    }
    tex->id_ = id;

    while (glGetError() != GL_NO_ERROR) {
        /* 清掉之前遗留的错误 */
    }

    glBindTexture(GL_TEXTURE_2D, id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, texW, texH, 0, GL_RGBA,
                 GL_UNSIGNED_BYTE, flipped);
    std::free(flipped);

    if (glGetError() != GL_NO_ERROR) {
        tex.reset();
        SDL_SetError("my::Texture: glTexImage2D failed");
        return std::shared_ptr<Texture>();
    }
    return tex;
}

std::shared_ptr<Texture> Texture::load(const std::string& path) {
    if (IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG) == 0) {
        SDL_SetError("my::Texture::load: IMG_Init failed: %s", IMG_GetError());
        return std::shared_ptr<Texture>();
    }
    SDL_Surface* raw = IMG_Load(path.c_str());
    if (raw == nullptr) {
        SDL_SetError("my::Texture::load: %s: %s", path.c_str(),
                     IMG_GetError());
        return std::shared_ptr<Texture>();
    }
    std::shared_ptr<Texture> tex = fromSurface(raw);
    SDL_FreeSurface(raw);
    if (tex) {
        tex->name_ = path;
    }
    return tex;
}

} /* namespace my */
