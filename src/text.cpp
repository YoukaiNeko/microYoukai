/* ===========================================================================
 * src/text.cpp - 像素文本节点
 * =========================================================================== */
#include "my/text.hpp"

#include "my/texture.hpp"
#include "my/window.hpp"

#include <SDL2/SDL_ttf.h>

namespace my {

Text::Text(std::shared_ptr<Font> font, std::string text)
    : UiNode("text"),
      font_(std::move(font)),
      content_(std::move(text)),
      pixelWidth_(0),
      pixelHeight_(0) {
    setPickable(false);
    setAnchor(0.0, 0.0);
    (void)rebuild();
}

bool Text::rebuild() {
    if (content_.empty()) {
        setTexture(std::shared_ptr<Texture>());
        pixelWidth_ = 0;
        pixelHeight_ = 0;
        updateSize();
        return true;
    }
    if (!font_ || font_->ttf() == nullptr) {
        SDL_SetError("my::Text: invalid font");
        return false;
    }

    SDL_Color white = {255u, 255u, 255u, 255u};
    SDL_Surface* surface = TTF_RenderUTF8_Blended(
        font_->ttf(), content_.c_str(), white);
    if (surface == nullptr) {
        SDL_SetError("my::Text: TTF_RenderUTF8_Blended: %s", TTF_GetError());
        return false;
    }
    const int width = surface->w;
    const int height = surface->h;
    std::shared_ptr<Texture> texture = Texture::fromSurface(surface);
    SDL_FreeSurface(surface);
    if (!texture) {
        return false;
    }
    setTexture(texture);
    pixelWidth_ = width;
    pixelHeight_ = height;
    updateSize();
    return true;
}

void Text::updateSize() {
    const double w = pixelWidth_ > 0 ? static_cast<double>(pixelWidth_) : 0.0;
    const double h =
        pixelHeight_ > 0 ? static_cast<double>(pixelHeight_) : 0.0;
    if (rect().w != w || rect().h != h) {
        setSize(w, h);
    }
}

bool Text::setText(const std::string& text) {
    if (content_ == text) {
        return true;
    }
    const std::string previous = content_;
    content_ = text;
    if (!rebuild()) {
        content_ = previous;
        return false;
    }
    return true;
}

bool Text::setFont(std::shared_ptr<Font> font) {
    if (!font) {
        return false;
    }
    if (font_ == font) {
        return true;
    }
    std::shared_ptr<Font> previous = font_;
    font_ = std::move(font);
    if (!rebuild()) {
        font_ = previous;
        return false;
    }
    return true;
}

void Text::placeScreen(Window& window, double px, double py) {
    (void)window;
    setRect(px, py, rect().w, rect().h);
}

} /* namespace my */
