/* ===========================================================================
 * src/ui.cpp - UI 层、控件基类与面板
 * =========================================================================== */
#include "my/ui.hpp"

#include "my/window.hpp"

#include "my_detail.hpp"

namespace my {

/* --------------------------------------------------------------------------
 * UiNode 内部的绝对矩形写入入口（Ui 布局使用）
 * -------------------------------------------------------------------------- */
void UiNode::setAbsoluteRect(double x, double y, double w, double h) {
    px_ = x;
    py_ = y;
    pw_ = w > 0.0 ? w : 0.0;
    ph_ = h > 0.0 ? h : 0.0;
}

void UiNode::setRectDirect(double x, double y, double w, double h,
                           double ax, double ay) {
    rect_.x = x;
    rect_.y = y;
    rect_.w = w;
    rect_.h = h;
    rect_.ax = ax;
    rect_.ay = ay;
}

/* --------------------------------------------------------------------------
 * Ui
 * -------------------------------------------------------------------------- */
Ui::Ui(Window& window)
    : UiNode("ui.layer"),
      window_(&window),
      attached_(false),
      layers_() {
    setZ(1000.0);
    setAlpha(0.0);
    setPickable(false);
    fillWindow();
}

Ui::~Ui() {
    if (isRoot()) {
        /* 根不拥有场景层；窗口先销毁时断开观察关系，避免层析构回访。 */
        for (std::size_t i = 0; i < layers_.size(); ++i) {
            layers_[i]->attached_ = false;
            layers_[i]->setParentNode(nullptr);
        }
        layers_.clear();
        return;
    }
    if (attached_ && parentNode() != nullptr) {
        Ui* root = static_cast<Ui*>(parentNode());
        root->detach(*this);
    }
}

void Ui::fillWindow() {
    if (window_ == nullptr) {
        return;
    }
    const double w = static_cast<double>(window_->pixelWidth());
    const double h = static_cast<double>(window_->pixelHeight());
    setRectDirect(0.0, 0.0, w, h, 0.0, 0.0);
    setAbsoluteRect(0.0, 0.0, w, h);
}

bool Ui::attach(Ui& layer) {
    if (!isRoot() || layer.attached_ || layer.window_ != window_) {
        return false;
    }
    layers_.push_back(&layer);
    layer.attached_ = true;
    layer.setParentNode(this);
    detail::invalidateUiPick();
    layer.fillWindow();
    layer.layout();
    return true;
}

bool Ui::detach(Ui& layer) {
    if (!isRoot()) {
        return false;
    }
    for (std::vector<Ui*>::iterator it = layers_.begin(); it != layers_.end();
         ++it) {
        if (*it == &layer) {
            layers_.erase(it);
            layer.attached_ = false;
            layer.setParentNode(nullptr);
            detail::invalidateUiPick();
            return true;
        }
    }
    layer.attached_ = false;
    return false;
}

void Ui::update() {
    layout();
    detail::invalidateUiPick();
}

void Ui::collectChildren(std::vector<UiNode*>& out) const {
    for (std::size_t i = 0; i < layers_.size(); ++i) {
        out.push_back(layers_[i]);
    }
    UiNode::collectChildren(out);
}

void Ui::onLayout() {
    fillWindow();
    if (!isRoot()) {
        return;
    }
    for (std::size_t i = 0; i < layers_.size(); ++i) {
        layers_[i]->fillWindow();
    }
}

/* --------------------------------------------------------------------------
 * UiWidget
 * -------------------------------------------------------------------------- */
UiWidget::UiWidget(Ui& ui, std::string name)
    : UiNode(std::move(name)), ui_(&ui) {}

void UiWidget::onLayout() {
    sync();
}

void UiWidget::refresh() {
    sync();
    layout();
    detail::invalidateUiPick();
}

/* --------------------------------------------------------------------------
 * UiPanel
 * -------------------------------------------------------------------------- */
UiPanel::UiPanel(Ui& ui, double x, double y, double w, double h,
                 double r, double g, double b, double a)
    : UiWidget(ui, "ui.panel") {
    setRect(x, y, w, h);
    setColor(r, g, b, a);
    setPickable(false);
}

void UiPanel::setColor(double r, double g, double b, double a) {
    UiNode::setColor(r, g, b, a);
}

} /* namespace my */
