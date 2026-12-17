#pragma once
#include <cmath>
#include <algorithm>

namespace phys {

struct Vec3 {
    float x = 0, y = 0, z = 0;
    Vec3() = default;
    Vec3(float a, float b, float c) : x(a), y(b), z(c) {}
    float operator[](int i) const { return (&x)[i]; }
    float& operator[](int i) { return (&x)[i]; }
    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator-() const { return {-x, -y, -z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    Vec3& operator-=(const Vec3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    Vec3& operator*=(float s) { x *= s; y *= s; z *= s; return *this; }
};

inline float dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(const Vec3& a, const Vec3& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float length(const Vec3& a) { return std::sqrt(dot(a, a)); }
inline Vec3 normalize(const Vec3& a) {
    float l = length(a);
    return l > 1e-9f ? a * (1.0f / l) : Vec3(0, 1, 0);
}

/* Матрица 3x3, хранится по столбцам. */
struct Mat3 {
    Vec3 c[3];
    Vec3 operator*(const Vec3& v) const { return c[0] * v.x + c[1] * v.y + c[2] * v.z; }
    Vec3 tmul(const Vec3& v) const { return {dot(c[0], v), dot(c[1], v), dot(c[2], v)}; }
};

inline Mat3 inverse(const Mat3& m) {
    Vec3 r0 = cross(m.c[1], m.c[2]), r1 = cross(m.c[2], m.c[0]), r2 = cross(m.c[0], m.c[1]);
    float det = dot(m.c[0], r0);
    float inv = std::fabs(det) > 1e-12f ? 1.0f / det : 0.0f;
    Mat3 o;
    o.c[0] = Vec3(r0.x, r1.x, r2.x) * inv;
    o.c[1] = Vec3(r0.y, r1.y, r2.y) * inv;
    o.c[2] = Vec3(r0.z, r1.z, r2.z) * inv;
    return o;
}

struct Quat {
    float x = 0, y = 0, z = 0, w = 1;
    Mat3 matrix() const {
        Mat3 m;
        m.c[0] = {1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w)};
        m.c[1] = {2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w)};
        m.c[2] = {2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y)};
        return m;
    }
    void normalize() {
        float l = std::sqrt(x * x + y * y + z * z + w * w);
        if (l > 1e-9f) { x /= l; y /= l; z /= l; w /= l; }
    }
    void integrate(const Vec3& om, float h) {
        float hh = 0.5f * h;
        Quat d;
        d.x = hh * ( om.x * w + om.y * z - om.z * y);
        d.y = hh * ( om.y * w + om.z * x - om.x * z);
        d.z = hh * ( om.z * w + om.x * y - om.y * x);
        d.w = hh * (-om.x * x - om.y * y - om.z * z);
        x += d.x; y += d.y; z += d.z; w += d.w;
        normalize();
    }
};

}  // namespace phys
