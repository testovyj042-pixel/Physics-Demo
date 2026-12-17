#pragma once
#include <cstdint>
#include <unordered_map>
#include <vector>
#include "math.hpp"

namespace phys {

struct Body {
    Vec3 pos, vel, omega;
    Vec3 pvel, pomega;      // "псевдоскорости" для выталкивания из проникновения
    Vec3 force;
    Quat q;
    Mat3 R;                 // q в виде матрицы
    Mat3 invI;              // обратный тензор инерции в мировых осях
    Vec3 invIlocal;
    Vec3 half;
    Vec3 lo, hi;            // AABB
    float invMass = 0;
    float friction = 0.6f, restitution = 0.15f;
    float linDamp = 0.02f, angDamp = 0.05f;
    float sleepTimer = 0;
    int shape = 0, flags = 0, group = 0;
    uint32_t color = 0xcccccc;
    bool sleeping = false;
    bool isStatic() const { return invMass == 0.0f; }
    bool active() const { return !isStatic() && !sleeping; }
    void wake() { sleeping = false; sleepTimer = 0; }
    void refresh();
};

struct ContactPoint {
    Vec3 pos;               // точка контакта в мире
    Vec3 localA;            // та же точка в системе тела A (для warm starting)
    Vec3 rA, rB;
    float sep = 0;          // < 0 — проникновение
    float pn = 0, pp = 0;
    Vec3 pt;                // накопленный импульс трения
    float massN = 0, massT1 = 0, massT2 = 0;
    float target = 0, push = 0;
};

struct Manifold {
    int a = 0, b = 0;
    Vec3 n;                 // нормаль от A к B
    Vec3 t1, t2;
    int count = 0;
    ContactPoint p[4];
    float friction = 0, restitution = 0;
    float imA = 0, imB = 0;
    Mat3 iiA{}, iiB{};
};

struct Joint {
    int type = 0;           // 0 — шарнир, 1 — расстояние
    int a = -1, b = -1;
    int style = 0;
    Vec3 la, lb;            // якоря в локальных системах (или в мире, если тело -1)
    float rest = 0, hz = 0, zeta = 0;
    Vec3 impulse;
    float lambda = 0;
    // кэш на подшаг
    Vec3 rA, rB, axis, bias3;
    Mat3 K;
    float mass = 0, bias = 0, gamma = 0;
};

// Находит контакты двух тел. margin — на каком расстоянии уже заводить контакт.
bool collide(const Body& a, const Body& b, float margin, Manifold& out);

class World {
public:
    std::vector<Body> bodies;
    std::vector<Joint> joints;
    Vec3 gravity{0, -9.81f, 0};

    void clear();
    void step(float dt);
    void explode(const Vec3& c, float radius, float impulse);
    void wakeAll();
    Vec3 anchorWorld(int body, const Vec3& local) const;
    int contactCount() const { return contacts_; }

private:
    std::vector<Manifold> manifolds_;
    std::unordered_map<uint64_t, Manifold> cache_;
    std::vector<int> order_;
    int contacts_ = 0;

    void substep(float h);
    void findContacts(float h);
    void prepareContacts(float h);
    void prepareJoints(float h);
    void solveContacts();
    void solveJoints();
    void solvePush();
};

}  // namespace phys
