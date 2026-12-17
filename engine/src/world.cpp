// Симуляция: широкая фаза (sweep and prune), солвер последовательных импульсов
// с warm starting и split impulse, соединения, засыпание тел.
#include "world.hpp"

#include <algorithm>

namespace phys {

namespace {
const int kSubsteps = 4;
const int kIterations = 8;
const int kPushIterations = 3;
const float kSlop = 0.005f;
const float kBounceThreshold = 0.6f;
const float kMaxSpeed = 60.0f;
const float kMaxSpin = 40.0f;

// Обратная эффективная масса вдоль направления d.
float invEffMass(float imA, const Mat3& iiA, const Vec3& rA,
                 float imB, const Mat3& iiB, const Vec3& rB, const Vec3& d) {
    Vec3 ca = cross(rA, d), cb = cross(rB, d);
    return imA + imB + dot(ca, iiA * ca) + dot(cb, iiB * cb);
}
}  // namespace

void Body::refresh() {
    R = q.matrix();
    if (isStatic()) {
        invI = Mat3();
    } else {
        Mat3 s;
        for (int i = 0; i < 3; ++i) s.c[i] = R.c[i] * invIlocal[i];
        for (int i = 0; i < 3; ++i)  // R * diag(invI) * R^T
            invI.c[i] = s.c[0] * R.c[0][i] + s.c[1] * R.c[1][i] + s.c[2] * R.c[2][i];
    }
    Vec3 e;
    if (shape == 0) {
        e = half;
    } else {
        for (int i = 0; i < 3; ++i)
            e[i] = std::fabs(R.c[0][i]) * half.x + std::fabs(R.c[1][i]) * half.y +
                   std::fabs(R.c[2][i]) * half.z;
    }
    lo = pos - e;
    hi = pos + e;
}

void World::clear() {
    bodies.clear();
    joints.clear();
    manifolds_.clear();
    cache_.clear();
    order_.clear();
    contacts_ = 0;
    gravity = Vec3(0, -9.81f, 0);
}

void World::wakeAll() {
    for (Body& b : bodies) b.wake();
}

Vec3 World::anchorWorld(int body, const Vec3& local) const {
    if (body < 0) return local;
    const Body& b = bodies[body];
    return b.pos + b.q.matrix() * local;
}

void World::explode(const Vec3& c, float radius, float impulse) {
    for (Body& b : bodies) {
        if (b.isStatic()) continue;
        Vec3 d = b.pos - c;
        float dist = length(d);
        if (dist > radius) continue;
        b.wake();
        float k = impulse * (1.0f - dist / radius) * b.invMass;
        Vec3 dir = normalize(d + Vec3(0, 0.35f, 0));
        b.vel += dir * k;
        b.omega += cross(Vec3(0, 1, 0), dir) * (k * 0.6f);
    }
}

void World::step(float dt) {
    if (dt <= 0) return;
    float h = dt / kSubsteps;
    for (int i = 0; i < kSubsteps; ++i) substep(h);
    for (Body& b : bodies) b.force = Vec3();
}

void World::substep(float h) {
    for (Body& b : bodies) {
        b.pvel = Vec3();
        b.pomega = Vec3();
        if (!b.active()) continue;
        b.vel += (gravity + b.force * b.invMass) * h;
        b.vel *= 1.0f / (1.0f + h * b.linDamp);
        b.omega *= 1.0f / (1.0f + h * b.angDamp);
    }
    for (Body& b : bodies) b.refresh();

    findContacts(h);
    prepareContacts(h);
    prepareJoints(h);
    for (int it = 0; it < kIterations; ++it) {
        solveJoints();
        solveContacts();
    }
    for (int it = 0; it < kPushIterations; ++it) solvePush();

    for (Body& b : bodies) {
        if (!b.active()) continue;
        float v = length(b.vel), w = length(b.omega);
        if (v > kMaxSpeed) b.vel *= kMaxSpeed / v;
        if (w > kMaxSpin) b.omega *= kMaxSpin / w;
        b.pos += (b.vel + b.pvel) * h;
        b.q.integrate(b.omega + b.pomega, h);

        // Долго почти не движется — засыпает и не тратит процессор.
        if (dot(b.vel, b.vel) < 0.01f && dot(b.omega, b.omega) < 0.03f) b.sleepTimer += h;
        else b.sleepTimer = 0;
        if (b.sleepTimer > 1.0f) {
            b.sleeping = true;
            b.vel = Vec3();
            b.omega = Vec3();
        }
    }

    cache_.clear();
    for (const Manifold& m : manifolds_)
        cache_[(uint64_t)m.a << 32 | (uint32_t)m.b] = m;
}

void World::findContacts(float h) {
    const int n = (int)bodies.size();
    if ((int)order_.size() != n) {
        order_.resize(n);
        for (int i = 0; i < n; ++i) order_[i] = i;
    }
    std::sort(order_.begin(), order_.end(),
              [this](int x, int y) { return bodies[x].lo.x < bodies[y].lo.x; });

    manifolds_.clear();
    contacts_ = 0;
    Manifold m;
    for (int i = 0; i < n; ++i) {
        for (int j = i + 1; j < n; ++j) {
            int ia = order_[i], ib = order_[j];
            if (bodies[ib].lo.x > bodies[ia].hi.x + 0.25f) break;
            if (ia > ib) std::swap(ia, ib);
            Body& a = bodies[ia];
            Body& b = bodies[ib];
            if (!a.active() && !b.active()) continue;
            if (a.group != 0 && a.group == b.group) continue;
            float margin = std::min(0.02f + length(a.vel - b.vel) * h, 0.25f);
            if (a.lo.y > b.hi.y + margin || b.lo.y > a.hi.y + margin) continue;
            if (a.lo.z > b.hi.z + margin || b.lo.z > a.hi.z + margin) continue;
            if (a.lo.x > b.hi.x + margin || b.lo.x > a.hi.x + margin) continue;
            if (!collide(a, b, margin, m)) continue;

            // Быстрое тело будит спящее.
            auto moving = [](const Body& x) {
                return x.active() && (dot(x.vel, x.vel) > 0.04f || dot(x.omega, x.omega) > 0.1f);
            };
            if (a.sleeping && moving(b)) a.wake();
            if (b.sleeping && moving(a)) b.wake();

            m.a = ia;
            m.b = ib;
            contacts_ += m.count;
            manifolds_.push_back(m);
        }
    }
    // Снизу вверх — так стопки получаются устойчивее.
    std::sort(manifolds_.begin(), manifolds_.end(), [](const Manifold& x, const Manifold& y) {
        return x.p[0].pos.y < y.p[0].pos.y;
    });
}

void World::prepareContacts(float h) {
    for (Manifold& m : manifolds_) {
        Body& a = bodies[m.a];
        Body& b = bodies[m.b];
        m.imA = a.active() ? a.invMass : 0;
        m.imB = b.active() ? b.invMass : 0;
        m.iiA = a.active() ? a.invI : Mat3();
        m.iiB = b.active() ? b.invI : Mat3();
        m.friction = std::sqrt(a.friction * b.friction);
        m.restitution = std::max(a.restitution, b.restitution);
        m.t1 = normalize(std::fabs(m.n.x) > 0.6f ? cross(m.n, Vec3(0, 1, 0))
                                                 : cross(m.n, Vec3(1, 0, 0)));
        m.t2 = cross(m.n, m.t1);

        for (int i = 0; i < m.count; ++i) {
            ContactPoint& c = m.p[i];
            c.rA = c.pos - a.pos;
            c.rB = c.pos - b.pos;
            c.localA = a.R.tmul(c.rA);
            auto k = [&](const Vec3& d) {
                float v = invEffMass(m.imA, m.iiA, c.rA, m.imB, m.iiB, c.rB, d);
                return v > 0 ? 1.0f / v : 0.0f;
            };
            c.massN = k(m.n);
            c.massT1 = k(m.t1);
            c.massT2 = k(m.t2);

            Vec3 dv = b.vel + cross(b.omega, c.rB) - a.vel - cross(a.omega, c.rA);
            float vn = dot(dv, m.n);
            bool hit = vn < -kBounceThreshold && -vn * h >= c.sep;
            if (hit) c.target = -m.restitution * vn;
            else c.target = c.sep > 0 ? -c.sep / h : 0.0f;
            c.push = std::min(0.2f * std::max(-c.sep - kSlop, 0.0f) / h, 3.0f);
        }
    }
    // Warm starting отдельным проходом, чтобы не исказить скорости для отскока.
    for (Manifold& m : manifolds_) {
        auto found = cache_.find((uint64_t)m.a << 32 | (uint32_t)m.b);
        if (found == cache_.end()) continue;
        const Manifold& old = found->second;
        if (dot(old.n, m.n) < 0.9f) continue;
        Body& a = bodies[m.a];
        Body& b = bodies[m.b];
        for (int i = 0; i < m.count; ++i) {
            ContactPoint& c = m.p[i];
            for (int j = 0; j < old.count; ++j) {
                Vec3 d = c.localA - old.p[j].localA;
                if (dot(d, d) > 0.03f * 0.03f) continue;
                c.pn = old.p[j].pn;
                c.pt = old.p[j].pt - m.n * dot(old.p[j].pt, m.n);
                Vec3 P = m.n * c.pn + c.pt;
                a.vel -= P * m.imA;
                a.omega -= m.iiA * cross(c.rA, P);
                b.vel += P * m.imB;
                b.omega += m.iiB * cross(c.rB, P);
                break;
            }
        }
    }
}

void World::solveContacts() {
    for (Manifold& m : manifolds_) {
        Body& a = bodies[m.a];
        Body& b = bodies[m.b];
        for (int i = 0; i < m.count; ++i) {
            ContactPoint& c = m.p[i];
            auto apply = [&](const Vec3& P) {
                a.vel -= P * m.imA;
                a.omega -= m.iiA * cross(c.rA, P);
                b.vel += P * m.imB;
                b.omega += m.iiB * cross(c.rB, P);
            };
            auto rel = [&]() {
                return b.vel + cross(b.omega, c.rB) - a.vel - cross(a.omega, c.rA);
            };
            // трение (кулоновский конус)
            Vec3 dv = rel();
            Vec3 pt = c.pt - m.t1 * (dot(dv, m.t1) * c.massT1) - m.t2 * (dot(dv, m.t2) * c.massT2);
            float maxF = m.friction * c.pn, len = length(pt);
            if (len > maxF) pt *= len > 1e-9f ? maxF / len : 0.0f;
            apply(pt - c.pt);
            c.pt = pt;
            // нормальный импульс: только расталкивает
            float vn = dot(rel(), m.n);
            float pn = std::max(c.pn + (c.target - vn) * c.massN, 0.0f);
            apply(m.n * (pn - c.pn));
            c.pn = pn;
        }
    }
}

void World::solvePush() {
    for (Manifold& m : manifolds_) {
        Body& a = bodies[m.a];
        Body& b = bodies[m.b];
        for (int i = 0; i < m.count; ++i) {
            ContactPoint& c = m.p[i];
            if (c.push <= 0) continue;
            Vec3 dv = b.pvel + cross(b.pomega, c.rB) - a.pvel - cross(a.pomega, c.rA);
            float pp = std::max(c.pp + (c.push - dot(dv, m.n)) * c.massN, 0.0f);
            Vec3 P = m.n * (pp - c.pp);
            c.pp = pp;
            a.pvel -= P * m.imA;
            a.pomega -= m.iiA * cross(c.rA, P);
            b.pvel += P * m.imB;
            b.pomega += m.iiB * cross(c.rB, P);
        }
    }
}

void World::prepareJoints(float h) {
    static Body world;  // неподвижная "точка мира"
    for (Joint& j : joints) {
        Body& a = j.a >= 0 ? bodies[j.a] : world;
        Body& b = j.b >= 0 ? bodies[j.b] : world;
        if (a.sleeping && b.active()) a.wake();
        if (b.sleeping && a.active()) b.wake();
        j.rA = j.a >= 0 ? a.R * j.la : Vec3();
        j.rB = j.b >= 0 ? b.R * j.lb : Vec3();
        Vec3 pa = j.a >= 0 ? a.pos + j.rA : j.la;
        Vec3 pb = j.b >= 0 ? b.pos + j.rB : j.lb;
        float imA = a.active() ? a.invMass : 0, imB = b.active() ? b.invMass : 0;
        Mat3 iiA = a.active() ? a.invI : Mat3(), iiB = b.active() ? b.invI : Mat3();
        Vec3 P;
        if (j.type == 0) {
            Mat3 K;
            for (int i = 0; i < 3; ++i) {
                Vec3 e;
                e[i] = 1;
                K.c[i] = e * (imA + imB) - cross(j.rA, iiA * cross(j.rA, e)) -
                         cross(j.rB, iiB * cross(j.rB, e));
            }
            j.K = inverse(K);
            j.bias3 = (pb - pa) * (0.2f / h);
            j.impulse *= 0.5f;   // полный warm start раскачивает избыточные шарниры
            P = j.impulse;
        } else {
            Vec3 d = pb - pa;
            float len = length(d);
            j.axis = normalize(d);
            float k = invEffMass(imA, iiA, j.rA, imB, iiB, j.rB, j.axis);
            float C = len - j.rest;
            j.gamma = 0;
            j.bias = 0.2f * C / h;
            if (j.hz > 0 && k > 0) {  // мягкая связь (пружина)
                float me = 1.0f / k, om = 6.2831853f * j.hz;
                float damp = 2 * me * j.zeta * om, stiff = me * om * om;
                float g = h * (damp + h * stiff);
                j.gamma = g > 0 ? 1.0f / g : 0;
                j.bias = C * h * stiff * j.gamma;
                k += j.gamma;
            }
            j.mass = k > 0 ? 1.0f / k : 0;
            P = j.axis * j.lambda;
        }
        a.vel -= P * imA;
        a.omega -= iiA * cross(j.rA, P);
        b.vel += P * imB;
        b.omega += iiB * cross(j.rB, P);
    }
}

void World::solveJoints() {
    static Body world;
    for (Joint& j : joints) {
        Body& a = j.a >= 0 ? bodies[j.a] : world;
        Body& b = j.b >= 0 ? bodies[j.b] : world;
        if (!a.active() && !b.active()) continue;
        Vec3 dv = b.vel + cross(b.omega, j.rB) - a.vel - cross(a.omega, j.rA);
        Vec3 P;
        if (j.type == 0) {
            P = j.K * -(dv + j.bias3);
            j.impulse += P;
        } else {
            float l = -j.mass * (dot(dv, j.axis) + j.bias + j.gamma * j.lambda);
            j.lambda += l;
            P = j.axis * l;
        }
        if (a.active()) {
            a.vel -= P * a.invMass;
            a.omega -= a.invI * cross(j.rA, P);
        }
        if (b.active()) {
            b.vel += P * b.invMass;
            b.omega += b.invI * cross(j.rB, P);
        }
    }
}

}  // namespace phys
