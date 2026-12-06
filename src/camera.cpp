/* ===========================================================================
 * src/camera.cpp - 2D 正交机位
 * =========================================================================== */
#include "my/camera.hpp"

#include "my_detail.hpp"

#include <cmath>

namespace my {

namespace {

const double kPi = 3.14159265358979323846;
const double kRadToDeg = 180.0 / kPi;

double clampValue(double value, double lo, double hi) {
    if (value < lo) return lo;
    if (value > hi) return hi;
    return value;
}

double cameraAngleRad(Camera& camera) {
    const Mat2x3& world = camera.worldMatrix();
    return std::atan2(world.b, world.a);
}

} /* namespace */

Camera::Camera(std::string name)
    : GameObject(std::move(name), 0.0, 0.0),
      viewHeight_(9.6),
      clearR_(0.07), clearG_(0.08), clearB_(0.10), clearA_(1.0),
      target_(nullptr),
      followSpeed_(0.0),
      followOffsetX_(0.0), followOffsetY_(0.0),
      deadzoneW_(0.0), deadzoneH_(0.0),
      boundsEnabled_(false),
      boundsX0_(0.0), boundsY0_(0.0), boundsX1_(0.0), boundsY1_(0.0) {
    setVisible(false);
    setPickable(false);
    setColor(0.0, 0.0, 0.0, 0.0);
}

Camera& Camera::setPosition(double x, double y) {
    GameObject::setPosition(x, y);
    return *this;
}

Camera& Camera::setRotation(double degrees) {
    GameObject::setRotation(degrees);
    return *this;
}

Camera& Camera::setViewHeight(double metres) {
    viewHeight_ = clampValue(metres, 0.05, 10000.0);
    return *this;
}

void Camera::zoomBy(double factor) {
    if (factor > 0.0) {
        setViewHeight(viewHeight_ / factor);
    }
}

Camera& Camera::setClearColor(double r, double g, double b, double a) {
    clearR_ = clampValue(r, 0.0, 1.0);
    clearG_ = clampValue(g, 0.0, 1.0);
    clearB_ = clampValue(b, 0.0, 1.0);
    clearA_ = clampValue(a, 0.0, 1.0);
    return *this;
}

void Camera::viewMatrix(Mat2x3* out) {
    if (out == nullptr) {
        return;
    }
    const Mat2x3& world = worldMatrix();
    const double angle = std::atan2(world.b, world.a);
    const double c = std::cos(angle);
    const double s = std::sin(angle);

    out->a = c;
    out->b = -s;
    out->c = s;
    out->d = c;
    out->e = -(c * world.e + s * world.f);
    out->f = -(-s * world.e + c * world.f);
}

void Camera::worldToView(double wx, double wy, double* vx, double* vy) {
    const Mat2x3& world = worldMatrix();
    const double angle = std::atan2(world.b, world.a);
    const double c = std::cos(angle);
    const double s = std::sin(angle);
    const double dx = wx - world.e;
    const double dy = wy - world.f;
    if (vx) *vx = c * dx + s * dy;
    if (vy) *vy = -s * dx + c * dy;
}

void Camera::viewToWorld(double vx, double vy, double* wx, double* wy) {
    const Mat2x3& world = worldMatrix();
    const double angle = std::atan2(world.b, world.a);
    const double c = std::cos(angle);
    const double s = std::sin(angle);
    if (wx) *wx = world.e + c * vx - s * vy;
    if (wy) *wy = world.f + s * vx + c * vy;
}

double Camera::worldX() {
    return GameObject::worldX();
}

double Camera::worldY() {
    return GameObject::worldY();
}

double Camera::worldRotation() {
    return cameraAngleRad(*this) * kRadToDeg;
}

void Camera::follow(GameObject* target, double speed) {
    if (target == this) {
        return;
    }
    target_ = target;
    followSpeed_ = speed > 0.0 ? speed : 0.0;
    detail::invalidateWorldPick();
}

void Camera::clearFollow() {
    target_ = nullptr;
    followSpeed_ = 0.0;
}

void Camera::setFollowOffset(double x, double y) {
    followOffsetX_ = x;
    followOffsetY_ = y;
}

void Camera::setDeadzone(double width, double height) {
    deadzoneW_ = width > 0.0 ? width : 0.0;
    deadzoneH_ = height > 0.0 ? height : 0.0;
}

void Camera::setBounds(double x0, double y0, double x1, double y1) {
    if (x0 > x1) {
        const double tmp = x0;
        x0 = x1;
        x1 = tmp;
    }
    if (y0 > y1) {
        const double tmp = y0;
        y0 = y1;
        y1 = tmp;
    }
    boundsEnabled_ = true;
    boundsX0_ = x0;
    boundsY0_ = y0;
    boundsX1_ = x1;
    boundsY1_ = y1;
}

void Camera::clearBounds() {
    boundsEnabled_ = false;
}

void Camera::update(double dt) {
    const double cx = GameObject::worldX();
    const double cy = GameObject::worldY();
    double nx = cx;
    double ny = cy;

    if (target_ != nullptr) {
        double tx = target_->worldX() + followOffsetX_;
        double ty = target_->worldY() + followOffsetY_;

        if (deadzoneW_ > 0.0) {
            const double dx = tx - cx;
            const double half = deadzoneW_ * 0.5;
            if (dx > half) {
                tx = cx + dx - half;
            } else if (dx < -half) {
                tx = cx + dx + half;
            } else {
                tx = cx;
            }
        }
        if (deadzoneH_ > 0.0) {
            const double dy = ty - cy;
            const double half = deadzoneH_ * 0.5;
            if (dy > half) {
                ty = cy + dy - half;
            } else if (dy < -half) {
                ty = cy + dy + half;
            } else {
                ty = cy;
            }
        }

        if (followSpeed_ > 0.0 && dt > 0.0) {
            const double t = 1.0 - std::exp(-followSpeed_ * dt);
            nx = cx + (tx - cx) * t;
            ny = cy + (ty - cy) * t;
        } else {
            nx = tx;
            ny = ty;
        }
    }

    if (boundsEnabled_) {
        nx = clampValue(nx, boundsX0_, boundsX1_);
        ny = clampValue(ny, boundsY0_, boundsY1_);
    }

    /* 相机通常没有父节点；有父节点时用父的逆变换写回局部位置。 */
    if (parentGameObject() != nullptr) {
        double lx = nx;
        double ly = ny;
        parentGameObject()->worldToLocal(nx, ny, &lx, &ly);
        GameObject::setPosition(lx, ly);
    } else {
        GameObject::setPosition(nx, ny);
    }
}

} /* namespace my */
