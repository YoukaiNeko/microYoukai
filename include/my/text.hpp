/* ===========================================================================
 * include/my/text.hpp - 像素文本节点（UiNode）
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_TEXT_HPP
#define MICRO_YOUKAI_MY_TEXT_HPP

#include "my/font.hpp"
#include "my/ui_node.hpp"

#include <memory>
#include <string>

namespace my {

class Window;

class Text : public UiNode {
public:
    Text(std::shared_ptr<Font> font, std::string text);

    bool setText(const std::string& text);
    bool setFont(std::shared_ptr<Font> font);

    const std::string& string() const { return content_; }
    const std::shared_ptr<Font>& font() const { return font_; }
    int pixelWidth() const { return pixelWidth_; }
    int pixelHeight() const { return pixelHeight_; }

    /* 把节点放到窗口像素坐标 (px, py)，锚点为左上。 */
    void placeScreen(Window& window, double px, double py);

private:
    bool rebuild();
    void updateSize();

    std::shared_ptr<Font> font_;
    std::string content_;
    int pixelWidth_;
    int pixelHeight_;
};

} /* namespace my */

#endif /* MICRO_YOUKAI_MY_TEXT_HPP */
