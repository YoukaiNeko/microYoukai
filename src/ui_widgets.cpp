/* ===========================================================================
 * src/ui_widgets.cpp - 标签、按钮与滑块
 * =========================================================================== */
#include "my/ui_widgets.hpp"

#include "my_detail.hpp"

#include <cmath>

namespace my {

namespace {

double clamp01(double v) {
    if (v < 0.0) return 0.0;
    if (v > 1.0) return 1.0;
    return v;
}

} /* namespace */

/* ==========================================================================
 * UiLabel
 * ========================================================================== */
UiLabel::UiLabel(Ui& ui, std::shared_ptr<Font> font, std::string text,
                 double x, double y)
    : UiWidget(ui, "ui.label"), text_(nullptr) {
    setRect(x, y, 0.0, 0.0);
    setPickable(false);
    setAlpha(0.0);

    std::unique_ptr<Text> node(new Text(std::move(font), std::move(text)));
    text_ = node.get();
    addChild(std::move(node));
    sync();
    layout();
}

void UiLabel::sync() {
    if (text_ == nullptr) {
        return;
    }
    text_->setPosition(0.0, 0.0);
    const double w = static_cast<double>(text_->pixelWidth());
    const double h = static_cast<double>(text_->pixelHeight());
    if (rect().w != w || rect().h != h) {
        setSize(w, h);
    }
}

bool UiLabel::setText(const std::string& text) {
    if (text_ == nullptr) {
        return false;
    }
    if (!text_->setText(text)) {
        return false;
    }
    sync();
    layout();
    return true;
}

bool UiLabel::setFont(std::shared_ptr<Font> font) {
    if (text_ == nullptr) {
        return false;
    }
    if (!text_->setFont(std::move(font))) {
        return false;
    }
    sync();
    layout();
    return true;
}

void UiLabel::setColor(double r, double g, double b, double a) {
    if (text_ != nullptr) {
        text_->setColor(r, g, b, a);
    }
}

const std::string& UiLabel::string() const {
    static const std::string empty;
    return text_ != nullptr ? text_->string() : empty;
}

/* ==========================================================================
 * UiButton
 * ========================================================================== */
UiButton::UiButton(Ui& ui, double x, double y, double w, double h,
                   std::shared_ptr<Font> font, std::string label,
                   double r, double g, double b)
    : UiWidget(ui, "ui.button"),
      label_(nullptr),
      baseR_(clamp01(r)),
      baseG_(clamp01(g)),
      baseB_(clamp01(b)),
      hovered_(false),
      pressed_(false),
      clicks_(0u) {
    setRect(x, y, w, h);
    setZ(1.0);
    setPickable(true);
    refreshColor();

    if (font && !label.empty()) {
        std::unique_ptr<Text> node(new Text(std::move(font), std::move(label)));
        label_ = node.get();
        addChild(std::move(node));
        labelColor();
    }
    sync();
    layout();
}

void UiButton::refreshColor() {
    double factor = 1.0;
    double lift = 0.0;
    if (pressed_) {
        factor = 0.70;
    } else if (hovered_) {
        factor = 1.0;
        lift = 0.12;
    }
    UiNode::setColor(clamp01(baseR_ * factor + lift),
                     clamp01(baseG_ * factor + lift),
                     clamp01(baseB_ * factor + lift), 1.0);
}

void UiButton::labelColor() {
    if (label_ == nullptr) {
        return;
    }
    const double lum = 0.299 * baseR_ + 0.587 * baseG_ + 0.114 * baseB_;
    if (lum > 0.55) {
        label_->setColor(0.08, 0.09, 0.12, 1.0);
    } else {
        label_->setColor(0.96, 0.97, 1.0, 1.0);
    }
}

void UiButton::sync() {
    if (label_ == nullptr) {
        return;
    }
    const double textW = static_cast<double>(label_->pixelWidth());
    const double textH = static_cast<double>(label_->pixelHeight());
    label_->setPosition((rect().w - textW) * 0.5, (rect().h - textH) * 0.5);
}

bool UiButton::onEvent(Event& ev) {
    switch (ev.type) {
    case EventType::MouseEnter:
        hovered_ = true;
        refreshColor();
        return true;

    case EventType::MouseLeave:
        hovered_ = false;
        refreshColor();
        return true;

    case EventType::MouseDown:
        if (ev.button == 1 && contains(ev.px, ev.py)) {
            pressed_ = true;
            refreshColor();
            return true;
        }
        return false;

    case EventType::MouseUp:
        if (ev.button == 1 && pressed_) {
            const bool inside = contains(ev.px, ev.py);
            pressed_ = false;
            if (inside) {
                ++clicks_;
                ev.flags |= EventClicked;
            }
            refreshColor();
            return true;
        }
        return false;

    default:
        return false;
    }
}

void UiButton::setColor(double r, double g, double b) {
    baseR_ = clamp01(r);
    baseG_ = clamp01(g);
    baseB_ = clamp01(b);
    refreshColor();
    labelColor();
}

bool UiButton::setText(const std::string& text) {
    if (label_ == nullptr) {
        return false;
    }
    if (!label_->setText(text)) {
        return false;
    }
    sync();
    layout();
    return true;
}

/* ==========================================================================
 * UiSlider
 * ========================================================================== */
UiSlider::UiSlider(Ui& ui, double x, double y, double w, double h,
                   double knobW, double knobH)
    : UiWidget(ui, "ui.slider"),
      knob_(nullptr),
      value_(0.5),
      knobWidth_(knobW),
      knobHeight_(knobH),
      dragging_(false),
      trackR_(0.18),
      trackG_(0.22),
      trackB_(0.30),
      knobR_(0.82),
      knobG_(0.86),
      knobB_(0.94) {
    setRect(x, y, w, h);
    setZ(1.0);
    setPickable(true);
    refreshColor();

    std::unique_ptr<UiNode> knob(new UiNode("ui.knob"));
    knob_ = knob.get();
    knob_->setPickable(false);
    knob_->setZ(1.0);
    addChild(std::move(knob));
    refreshColor();
    sync();
    layout();
}

void UiSlider::refreshColor() {
    setColor(trackR_, trackG_, trackB_, 1.0);
    if (knob_ != nullptr) {
        if (dragging_) {
            knob_->setColor(0.98, 0.80, 0.40, 1.0);
        } else {
            knob_->setColor(knobR_, knobG_, knobB_, 1.0);
        }
    }
}

void UiSlider::placeKnob() {
    if (knob_ == nullptr) {
        return;
    }
    const double span = rect().w - knobWidth_;
    const double x = value_ * (span > 0.0 ? span : 0.0);
    const double y = (rect().h - knobHeight_) * 0.5;
    knob_->setRect(x, y, knobWidth_, knobHeight_);
}

void UiSlider::sync() {
    placeKnob();
}

void UiSlider::updateFromPointer(double px) {
    if (pw() <= 0.0) {
        return;
    }
    setValue((px - this->px()) / pw());
}

bool UiSlider::onEvent(Event& ev) {
    switch (ev.type) {
    case EventType::MouseDown:
        if (ev.button == 1 && contains(ev.px, ev.py)) {
            dragging_ = true;
            refreshColor();
            updateFromPointer(ev.px);
            return true;
        }
        return false;

    case EventType::MouseMove:
        if (dragging_) {
            updateFromPointer(ev.px);
            return true;
        }
        return false;

    case EventType::MouseUp:
        if (ev.button == 1 && dragging_) {
            updateFromPointer(ev.px);
            dragging_ = false;
            refreshColor();
            return true;
        }
        return false;

    default:
        return false;
    }
}

void UiSlider::setValue(double value) {
    value_ = clamp01(value);
    placeKnob();
}

void UiSlider::setColors(double trackR, double trackG, double trackB,
                         double knobR, double knobG, double knobB) {
    trackR_ = trackR;
    trackG_ = trackG;
    trackB_ = trackB;
    knobR_ = knobR;
    knobG_ = knobG;
    knobB_ = knobB;
    refreshColor();
}

} /* namespace my */
