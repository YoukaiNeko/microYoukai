/* ===========================================================================
 * include/my/ui_widgets.hpp - 像素控件：标签、按钮、滑块
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_UI_WIDGETS_HPP
#define MICRO_YOUKAI_MY_UI_WIDGETS_HPP

#include "my/text.hpp"
#include "my/ui.hpp"

#include <memory>
#include <string>

namespace my {

class UiLabel : public UiWidget {
public:
    UiLabel(Ui& ui, std::shared_ptr<Font> font, std::string text,
            double x, double y);

    bool setText(const std::string& text);
    bool setFont(std::shared_ptr<Font> font);
    void setColor(double r, double g, double b, double a);
    const std::string& string() const;

    void sync() override;

private:
    Text* text_;
};

class UiButton : public UiWidget {
public:
    UiButton(Ui& ui, double x, double y, double w, double h,
             std::shared_ptr<Font> font, std::string label,
             double r, double g, double b);

    void setColor(double r, double g, double b);
    bool setText(const std::string& text);
    unsigned int clicks() const { return clicks_; }
    bool hovered() const { return hovered_; }
    bool pressed() const { return pressed_; }

    void sync() override;
    bool onEvent(Event& ev) override;

private:
    void refreshColor();
    void labelColor();

    Text* label_;
    double baseR_, baseG_, baseB_;
    bool hovered_;
    bool pressed_;
    unsigned int clicks_;
};

class UiSlider : public UiWidget {
public:
    UiSlider(Ui& ui, double x, double y, double w, double h,
             double knobW, double knobH);

    void setValue(double value);
    double value() const { return value_; }
    bool dragging() const { return dragging_; }
    void setColors(double trackR, double trackG, double trackB,
                   double knobR, double knobG, double knobB);

    void sync() override;
    bool onEvent(Event& ev) override;

private:
    void refreshColor();
    void placeKnob();
    void updateFromPointer(double px);

    UiNode* knob_;
    double value_;
    double knobWidth_;
    double knobHeight_;
    bool dragging_;
    double trackR_, trackG_, trackB_;
    double knobR_, knobG_, knobB_;
};

} /* namespace my */

#endif /* MICRO_YOUKAI_MY_UI_WIDGETS_HPP */
