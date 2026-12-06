/* ===========================================================================
 * include/my/font.hpp - TTF 字体
 *
 * 共享所有权：std::shared_ptr<Font>；文本节点持有共享引用。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_FONT_HPP
#define MICRO_YOUKAI_MY_FONT_HPP

#include <memory>
#include <string>

struct _TTF_Font;
typedef struct _TTF_Font TTF_Font;

namespace my {

class Font {
public:
    static std::shared_ptr<Font> load(const std::string& path, int pointSize);

    ~Font();

    Font(const Font&) = delete;
    Font& operator=(const Font&) = delete;

    TTF_Font* ttf() const { return ttf_; }
    int pointSize() const { return pointSize_; }
    int height() const;
    const std::string& name() const { return name_; }

private:
    Font(TTF_Font* ttf, std::string name, int pointSize);

    TTF_Font* ttf_;
    std::string name_;
    int pointSize_;
};

} /* namespace my */

#endif /* MICRO_YOUKAI_MY_FONT_HPP */
