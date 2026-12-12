/* ===========================================================================
 * include/my/types.hpp - 世界与 UI 共用的值类型
 *
 * 这里只放不拥有资源的 POD 风格值类型，方便在栈上传递。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_TYPES_HPP
#define MICRO_YOUKAI_MY_TYPES_HPP

#include <memory>

namespace my {

class Texture;

/* 2D 标量向量，用于输入轴等；不参与世界变换。 */
struct Vec2 {
    double x, y;

    Vec2() : x(0.0), y(0.0) {}
    Vec2(double vx, double vy) : x(vx), y(vy) {}

    Vec2& operator+=(const Vec2& rhs) {
        x += rhs.x;
        y += rhs.y;
        return *this;
    }
    Vec2& operator*=(double scalar) {
        x *= scalar;
        y *= scalar;
        return *this;
    }

    double lengthSquared() const { return x * x + y * y; }
};

// Vec2 向量加法
inline Vec2 operator+(Vec2 lhs, const Vec2& rhs) {
    lhs += rhs;
    return lhs;
}

// Vec2 向量數乘
inline Vec2 operator*(Vec2 vec, double scalar) {
    vec *= scalar;
    return vec;
}
inline Vec2 operator*(double scalar, Vec2 vec) {
    vec *= scalar;
    return vec;
}

// Vec2 向量點積
inline double operator*(const Vec2& lhs, const Vec2& rhs) {
    return lhs.x * rhs.x + lhs.y * rhs.y;
}


struct Vec3 {
    double x, y, z;

    Vec3() : x(0.0), y(0.0), z(0.0) {}
    Vec3(double vx, double vy, double vz) : x(vx), y(vy), z(vz) {}

    Vec3& operator+=(const Vec3& rhs) {
        x += rhs.x;
        y += rhs.y;
        z += rhs.z;
        return *this;
    }
    Vec3& operator*=(double scalar) {
        x *= scalar;
        y *= scalar;
        z *= scalar;
        return *this;
    }
};

// Vec3 向量加法
inline Vec3 operator+(Vec3 lhs, const Vec3& rhs) {
    lhs += rhs;
    return lhs;
}

// Vec3 向量數乘
inline Vec3 operator*(Vec3 vec, double scalar) {
    vec *= scalar;
    return vec;
}
inline Vec3 operator*(double scalar, Vec3 vec) {
    vec *= scalar;
    return vec;
}

// Vec3 向量點積
inline double operator*(const Vec3& lhs, const Vec3& rhs) {
    return lhs.x * rhs.x + lhs.y * rhs.y + lhs.z * rhs.z;
}


/* 2D 仿射矩阵：x' = a*x + c*y + e，y' = b*x + d*y + f。 */
struct Mat2x3 {
    double a, b;
    double c, d;
    double e, f;

    Mat2x3() : a(1.0), b(0.0), c(0.0), d(1.0), e(0.0), f(0.0) {}

    static Mat2x3 identity() { return Mat2x3(); }
};

/* 颜色分量范围 0..1。 */
struct Color {
    double r, g, b, a;

    Color() : r(1.0), g(1.0), b(1.0), a(1.0) {}
    Color(double red, double green, double blue, double alpha)
        : r(red), g(green), b(blue), a(alpha) {}
};

/* UI 像素矩形（相对父节点）与锚点（0..1）。 */
struct UiRect {
    double x, y;
    double w, h;
    double ax, ay;

    UiRect() : x(0.0), y(0.0), w(0.0), h(0.0), ax(0.0), ay(0.0) {}
    UiRect(double px, double py, double pw, double ph)
        : x(px), y(py), w(pw), h(ph), ax(0.0), ay(0.0) {}
};

/* 世界对象与 UI 节点共用的外观参数；纹理为共享所有权。 */
struct RenderProps {
    std::shared_ptr<Texture> texture; /* 空 = 纯色矩形 */
    Color color;
    double u0, v0, u1, v1;
    unsigned int flags;

    RenderProps()
        : color(1.0, 1.0, 1.0, 1.0),
          u0(0.0), v0(0.0), u1(1.0), v1(1.0), flags(0u) {}

    void resetUv() {
        u0 = 0.0;
        v0 = 0.0;
        u1 = 1.0;
        v1 = 1.0;
    }
};

enum RenderFlags : unsigned int {
    RenderFlipX = 1u << 0,
    RenderFlipY = 1u << 1
};

} /* namespace my */

#endif /* MICRO_YOUKAI_MY_TYPES_HPP */
