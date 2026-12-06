/* ===========================================================================
 * src/game_object.cpp - 2D 世界对象的变换、世界树与命中测试
 * =========================================================================== */
#include "my/game_object.hpp"

#include "my/texture.hpp"

#include "my_detail.hpp"

#include <cassert>
#include <cmath>

namespace my {

namespace {

const double kPi = 3.14159265358979323846;
const double kDegToRad = kPi / 180.0;

double clamp01(double v) {
    if (v < 0.0) return 0.0;
    if (v > 1.0) return 1.0;
    return v;
}

} /* namespace */

namespace detail {

unsigned int gWorldPickGeneration = 1u;

void invalidateWorldPick() {
    ++gWorldPickGeneration;
    if (gWorldPickGeneration == 0u) {
        gWorldPickGeneration = 1u;
    }
}

unsigned int worldPickGeneration() {
    return gWorldPickGeneration;
}

} /* namespace detail */

GameObject::GameObject(std::string name, double width, double height)
    : EventTarget(std::move(name)),
      children_(),
      parent_(nullptr),
      input_(nullptr),
      x_(0.0), y_(0.0), z_(0.0), rz_(0.0),
      sx_(1.0), sy_(1.0),
      width_(width), height_(height),
      anchorX_(0.5), anchorY_(0.5),
      render_(),
      visible_(true), pickable_(true), enabled_(true),
      world_(), worldZ_(0.0), worldDirty_(true) {}

GameObject& GameObject::addChild(std::unique_ptr<GameObject> child) {
    assert(child != nullptr);
    assert(child.get() != this);
    assert(child->parent_ == nullptr);
    if (!child || child.get() == this || child->parent_ != nullptr) {
        return *this;
    }
    GameObject* raw = child.get();
    raw->parent_ = this;
    raw->input_ = input_;
    children_.push_back(std::move(child));
    raw->markDirty();
    detail::invalidateWorldPick();
    return *raw;
}

std::unique_ptr<GameObject> GameObject::detachChild(GameObject& child) {
    for (std::vector<std::unique_ptr<GameObject>>::iterator it =
             children_.begin();
         it != children_.end(); ++it) {
        if (it->get() == &child) {
            std::unique_ptr<GameObject> out = std::move(*it);
            children_.erase(it);
            out->parent_ = nullptr;
            out->markDirty();
            detail::invalidateWorldPick();
            return out;
        }
    }
    return std::unique_ptr<GameObject>();
}

GameObject& GameObject::setPosition(double x, double y) {
    x_ = x;
    y_ = y;
    markDirty();
    return *this;
}

GameObject& GameObject::setZ(double z) {
    z_ = z;
    markDirty();
    detail::invalidateWorldPick();
    return *this;
}

GameObject& GameObject::setRotation(double degrees) {
    rz_ = degrees;
    markDirty();
    return *this;
}

GameObject& GameObject::setScale(double sx, double sy) {
    sx_ = sx;
    sy_ = sy;
    markDirty();
    return *this;
}

GameObject& GameObject::setSize(double width, double height) {
    width_ = width;
    height_ = height;
    detail::invalidateWorldPick();
    return *this;
}

GameObject& GameObject::setAnchor(double ax, double ay) {
    anchorX_ = ax;
    anchorY_ = ay;
    detail::invalidateWorldPick();
    return *this;
}

GameObject& GameObject::setTexture(std::shared_ptr<Texture> texture) {
    if (render_.texture == texture) {
        return *this;
    }
    render_.texture = std::move(texture);
    render_.resetUv();
    if (!render_.texture) {
        return *this;
    }
    const int tw = render_.texture->texWidth();
    const int th = render_.texture->texHeight();
    if (tw > 0 && th > 0) {
        render_.u1 = static_cast<double>(render_.texture->width()) /
                     static_cast<double>(tw);
        render_.v1 = static_cast<double>(render_.texture->height()) /
                     static_cast<double>(th);
        if (render_.u1 > 1.0) render_.u1 = 1.0;
        if (render_.v1 > 1.0) render_.v1 = 1.0;
    }
    return *this;
}

GameObject& GameObject::setColor(double r, double g, double b, double a) {
    render_.color = Color(clamp01(r), clamp01(g), clamp01(b), clamp01(a));
    return *this;
}

GameObject& GameObject::setColor(const Color& color) {
    render_.color = Color(clamp01(color.r), clamp01(color.g),
                          clamp01(color.b), clamp01(color.a));
    return *this;
}

GameObject& GameObject::setAlpha(double alpha) {
    render_.color.a = clamp01(alpha);
    return *this;
}

GameObject& GameObject::setUv(double u0, double v0, double u1, double v1) {
    render_.u0 = u0;
    render_.v0 = v0;
    render_.u1 = u1;
    render_.v1 = v1;
    return *this;
}

GameObject& GameObject::setFlip(bool flipX, bool flipY) {
    if (flipX) render_.flags |= RenderFlipX;
    else render_.flags &= ~RenderFlipX;
    if (flipY) render_.flags |= RenderFlipY;
    else render_.flags &= ~RenderFlipY;
    return *this;
}

GameObject& GameObject::setVisible(bool visible) {
    visible_ = visible;
    detail::invalidateWorldPick();
    return *this;
}

GameObject& GameObject::setPickable(bool pickable) {
    pickable_ = pickable;
    detail::invalidateWorldPick();
    return *this;
}

GameObject& GameObject::setEnabled(bool enabled) {
    enabled_ = enabled;
    return *this;
}

void GameObject::bindInput(Input* input) {
    input_ = input;
    for (std::size_t i = 0; i < children_.size(); ++i) {
        children_[i]->bindInput(input);
    }
}

void GameObject::onFlush(double dt, EventBus& events) {
    (void)events;
    onUpdate(static_cast<float>(dt));
}

void GameObject::flushTree(double dt, EventBus& events) {
    if (!enabled_) {
        return;
    }
    onFlush(dt, events);
    for (std::size_t i = 0; i < children_.size(); ++i) {
        children_[i]->flushTree(dt, events);
    }
}

void GameObject::setWorldDirtyTree() {
    markDirty();
}

void GameObject::markDirty() {
    worldDirty_ = true;
    for (std::size_t i = 0; i < children_.size(); ++i) {
        children_[i]->markDirty();
    }
}

const Mat2x3& GameObject::worldMatrix() {
    if (!worldDirty_) {
        return world_;
    }

    GameObject* parent = parentGameObject();
    if (parent != nullptr) {
        (void)parent->worldMatrix();
    }

    const double rad = rz_ * kDegToRad;
    const double cs = std::cos(rad);
    const double sn = std::sin(rad);

    Mat2x3 local;
    local.a = cs * sx_;
    local.b = sn * sx_;
    local.c = -sn * sy_;
    local.d = cs * sy_;
    local.e = x_;
    local.f = y_;

    if (parent == nullptr) {
        world_ = local;
        worldZ_ = z_;
    } else {
        const Mat2x3& pw = parent->world_;
        world_.a = pw.a * local.a + pw.c * local.b;
        world_.b = pw.b * local.a + pw.d * local.b;
        world_.c = pw.a * local.c + pw.c * local.d;
        world_.d = pw.b * local.c + pw.d * local.d;
        world_.e = pw.a * local.e + pw.c * local.f + pw.e;
        world_.f = pw.b * local.e + pw.d * local.f + pw.f;
        worldZ_ = parent->worldZ_ + z_;
    }
    worldDirty_ = false;
    return world_;
}

double GameObject::worldX() {
    return worldMatrix().e;
}

double GameObject::worldY() {
    return worldMatrix().f;
}

double GameObject::worldZ() {
    (void)worldMatrix();
    return worldZ_;
}

double GameObject::worldRotation() {
    const Mat2x3& w = worldMatrix();
    return std::atan2(w.b, w.a) / kDegToRad;
}

void GameObject::worldScale(double* sx, double* sy) {
    const Mat2x3& w = worldMatrix();
    if (sx) *sx = std::sqrt(w.a * w.a + w.b * w.b);
    if (sy) *sy = std::sqrt(w.c * w.c + w.d * w.d);
}

void GameObject::worldToLocal(double wx, double wy, double* lx, double* ly) {
    const Mat2x3& w = worldMatrix();
    const double det = w.a * w.d - w.b * w.c;
    if (std::fabs(det) < 1e-12) {
        if (lx) *lx = 0.0;
        if (ly) *ly = 0.0;
        return;
    }
    const double dx = wx - w.e;
    const double dy = wy - w.f;
    if (lx) *lx = (w.d * dx - w.c * dy) / det;
    if (ly) *ly = (-w.b * dx + w.a * dy) / det;
}

bool GameObject::contains(double wx, double wy) {
    double lx = 0.0;
    double ly = 0.0;
    worldToLocal(wx, wy, &lx, &ly);
    const double x0 = -anchorX_ * width_;
    const double y0 = -anchorY_ * height_;
    return lx >= x0 && lx <= x0 + width_ &&
           ly >= y0 && ly <= y0 + height_;
}

World::World(std::string name)
    : GameObject(std::move(name), 0.0, 0.0) {
    setVisible(true);
    setPickable(false);
    setColor(0.0, 0.0, 0.0, 0.0);
}

void World::flush(double dt, EventBus& events) {
    flushTree(dt, events);
}

} /* namespace my */
