// C-интерфейс поверх C++ ядра.
#include "phys/phys.h"
#include "world.hpp"

using phys::Body;
using phys::Joint;
using phys::Vec3;

struct phys_world {
    phys::World w;
};

static Body* body(phys_world* w, phys_body b) {
    if (!w || b < 0 || b >= (int)w->w.bodies.size()) return nullptr;
    return &w->w.bodies[b];
}

static phys_body addBody(phys_world* w, Body& b) {
    b.refresh();
    w->w.bodies.push_back(b);
    return (phys_body)w->w.bodies.size() - 1;
}

extern "C" {

phys_world* phys_world_create(void) { return new phys_world(); }
void phys_world_destroy(phys_world* w) { delete w; }
void phys_world_clear(phys_world* w) { w->w.clear(); }
void phys_world_set_gravity(phys_world* w, float x, float y, float z) {
    w->w.gravity = Vec3(x, y, z);
    w->w.wakeAll();
}
void phys_world_get_gravity(const phys_world* w, float out[3]) {
    out[0] = w->w.gravity.x; out[1] = w->w.gravity.y; out[2] = w->w.gravity.z;
}
void phys_world_step(phys_world* w, float dt) { w->w.step(dt); }

phys_body phys_add_box(phys_world* w, float x, float y, float z,
                       float hx, float hy, float hz, float mass) {
    Body b;
    b.shape = PHYS_BOX;
    b.pos = Vec3(x, y, z);
    b.half = Vec3(hx, hy, hz);
    if (mass > 0) {
        b.invMass = 1.0f / mass;
        float k = 3.0f / mass;
        b.invIlocal = Vec3(k / (hy * hy + hz * hz), k / (hx * hx + hz * hz),
                           k / (hx * hx + hy * hy));
    }
    return addBody(w, b);
}

phys_body phys_add_sphere(phys_world* w, float x, float y, float z, float radius, float mass) {
    Body b;
    b.shape = PHYS_SPHERE;
    b.pos = Vec3(x, y, z);
    b.half = Vec3(radius, radius, radius);
    b.angDamp = 0.3f;  // сопротивление качению
    if (mass > 0) {
        b.invMass = 1.0f / mass;
        float i = 2.5f / (mass * radius * radius);
        b.invIlocal = Vec3(i, i, i);
    }
    return addBody(w, b);
}

void phys_body_set_position(phys_world* w, phys_body id, float x, float y, float z) {
    if (Body* b = body(w, id)) { b->pos = Vec3(x, y, z); b->wake(); b->refresh(); }
}
void phys_body_set_rotation(phys_world* w, phys_body id, float ax, float ay, float az, float angle) {
    if (Body* b = body(w, id)) {
        Vec3 a = phys::normalize(Vec3(ax, ay, az));
        float s = std::sin(angle * 0.5f);
        b->q.x = a.x * s; b->q.y = a.y * s; b->q.z = a.z * s;
        b->q.w = std::cos(angle * 0.5f);
        b->wake();
        b->refresh();
    }
}
void phys_body_set_velocity(phys_world* w, phys_body id, float x, float y, float z) {
    if (Body* b = body(w, id)) { b->vel = Vec3(x, y, z); b->wake(); }
}
void phys_body_set_angular_velocity(phys_world* w, phys_body id, float x, float y, float z) {
    if (Body* b = body(w, id)) { b->omega = Vec3(x, y, z); b->wake(); }
}
void phys_body_set_material(phys_world* w, phys_body id, float friction, float restitution) {
    if (Body* b = body(w, id)) { b->friction = friction; b->restitution = restitution; }
}
void phys_body_set_damping(phys_world* w, phys_body id, float linear, float angular) {
    if (Body* b = body(w, id)) { b->linDamp = linear; b->angDamp = angular; }
}
void phys_body_set_color(phys_world* w, phys_body id, uint32_t rgb) {
    if (Body* b = body(w, id)) b->color = rgb;
}
void phys_body_set_flags(phys_world* w, phys_body id, int flags) {
    if (Body* b = body(w, id)) b->flags = flags;
}
void phys_body_set_group(phys_world* w, phys_body id, int group) {
    if (Body* b = body(w, id)) b->group = group;
}
void phys_body_apply_impulse(phys_world* w, phys_body id, float x, float y, float z) {
    if (Body* b = body(w, id)) { b->vel += Vec3(x, y, z) * b->invMass; b->wake(); }
}
void phys_body_apply_force(phys_world* w, phys_body id, float x, float y, float z) {
    if (Body* b = body(w, id)) { b->force += Vec3(x, y, z); b->wake(); }
}
void phys_explode(phys_world* w, float x, float y, float z, float radius, float impulse) {
    w->w.explode(Vec3(x, y, z), radius, impulse);
}

static void toLocal(phys_world* w, int id, const Vec3& p, Vec3& local) {
    Body* b = body(w, id);
    local = b ? b->R.tmul(p - b->pos) : p;
}

int phys_add_ball_joint(phys_world* w, phys_body a, phys_body b,
                        float x, float y, float z, int style) {
    Joint j;
    j.type = 0;
    j.a = a;
    j.b = b;
    j.style = style;
    toLocal(w, a, Vec3(x, y, z), j.la);
    toLocal(w, b, Vec3(x, y, z), j.lb);
    w->w.joints.push_back(j);
    return (int)w->w.joints.size() - 1;
}

int phys_add_distance_joint(phys_world* w, phys_body a, phys_body b,
                            float ax, float ay, float az, float bx, float by, float bz,
                            float hz, float damping_ratio, int style) {
    Joint j;
    j.type = 1;
    j.a = a;
    j.b = b;
    j.style = style;
    j.hz = hz;
    j.zeta = damping_ratio;
    j.rest = phys::length(Vec3(bx, by, bz) - Vec3(ax, ay, az));
    toLocal(w, a, Vec3(ax, ay, az), j.la);
    toLocal(w, b, Vec3(bx, by, bz), j.lb);
    w->w.joints.push_back(j);
    return (int)w->w.joints.size() - 1;
}

int phys_body_count(const phys_world* w) { return (int)w->w.bodies.size(); }

void phys_body_get(const phys_world* w, phys_body id, phys_body_info* o) {
    const Body& b = w->w.bodies[id];
    o->pos[0] = b.pos.x; o->pos[1] = b.pos.y; o->pos[2] = b.pos.z;
    o->rot[0] = b.q.x; o->rot[1] = b.q.y; o->rot[2] = b.q.z; o->rot[3] = b.q.w;
    o->half[0] = b.half.x; o->half[1] = b.half.y; o->half[2] = b.half.z;
    o->vel[0] = b.vel.x; o->vel[1] = b.vel.y; o->vel[2] = b.vel.z;
    o->shape = b.shape;
    o->flags = b.flags;
    o->sleeping = b.sleeping;
    o->is_static = b.isStatic();
    o->color = b.color;
}

int phys_joint_count(const phys_world* w) { return (int)w->w.joints.size(); }

int phys_joint_get(const phys_world* w, int i, float a[3], float b[3]) {
    const Joint& j = w->w.joints[i];
    Vec3 pa = w->w.anchorWorld(j.a, j.la), pb = w->w.anchorWorld(j.b, j.lb);
    a[0] = pa.x; a[1] = pa.y; a[2] = pa.z;
    b[0] = pb.x; b[1] = pb.y; b[2] = pb.z;
    return j.style;
}

int phys_contact_count(const phys_world* w) { return w->w.contactCount(); }

}  // extern "C"
