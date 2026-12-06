/* ===========================================================================
 * include/my/texture.hpp - 图片文件到 OpenGL 纹理
 *
 * 共享所有权：std::shared_ptr<Texture>。
 * 约束：创建与释放都要求当前存在 GL 上下文。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_TEXTURE_HPP
#define MICRO_YOUKAI_MY_TEXTURE_HPP

#include <memory>
#include <string>

struct SDL_Surface;

namespace my {

class Texture {
public:
    static std::shared_ptr<Texture> load(const std::string& path);
    static std::shared_ptr<Texture> fromSurface(SDL_Surface* surface);

    ~Texture();

    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;

    unsigned int id() const { return id_; }
    int width() const { return width_; }
    int height() const { return height_; }
    int texWidth() const { return texWidth_; }
    int texHeight() const { return texHeight_; }
    const std::string& name() const { return name_; }

private:
    Texture();

    unsigned int id_;
    int width_;
    int height_;
    int texWidth_;
    int texHeight_;
    std::string name_;
};

} /* namespace my */

#endif /* MICRO_YOUKAI_MY_TEXTURE_HPP */
