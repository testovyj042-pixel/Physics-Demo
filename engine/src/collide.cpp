// Узкая фаза: шар-шар, шар-бокс, бокс-бокс (SAT + отсечение граней).
#include "world.hpp"

namespace phys {
namespace {

void addPoint(Manifold& m, const Vec3& pos, float sep) {
    if (m.count >= 4) return;
    ContactPoint& c = m.p[m.count++];
    c = ContactPoint();
    c.pos = pos;
    c.sep = sep;
}

bool sphereSphere(const Body& a, const Body& b, float margin, Manifold& m) {
    Vec3 d = b.pos - a.pos;
    float dist = length(d);
    float sep = dist - a.half.x - b.half.x;
    if (sep > margin) return false;
    m.n = dist > 1e-6f ? d * (1.0f / dist) : Vec3(0, 1, 0);
    addPoint(m, a.pos + m.n * (a.half.x + sep * 0.5f), sep);
    return true;
}

// Нормаль результата направлена от бокса к шару.
bool boxSphere(const Body& box, const Body& s, float margin, Vec3& n, Vec3& pos, float& sep) {
    Vec3 p = box.R.tmul(s.pos - box.pos);
    Vec3 q(std::clamp(p.x, -box.half.x, box.half.x),
           std::clamp(p.y, -box.half.y, box.half.y),
           std::clamp(p.z, -box.half.z, box.half.z));
    Vec3 d = p - q;
    float d2 = dot(d, d);
    float r = s.half.x;
    Vec3 nl;
    if (d2 > 1e-10f) {
        float dist = std::sqrt(d2);
        sep = dist - r;
        if (sep > margin) return false;
        nl = d * (1.0f / dist);
    } else {  // центр шара внутри бокса
        int axis = 0;
        float best = 1e9f;
        for (int i = 0; i < 3; ++i) {
            float depth = box.half[i] - std::fabs(p[i]);
            if (depth < best) { best = depth; axis = i; }
        }
        nl = Vec3();
        nl[axis] = p[axis] >= 0 ? 1.0f : -1.0f;
        q = p;
        q[axis] = nl[axis] * box.half[axis];
        sep = -best - r;
    }
    n = box.R * nl;
    pos = box.pos + box.R * q + n * (sep * 0.5f);
    return true;
}

int clipPlane(const Vec3* in, int n, const Vec3& normal, float offset, Vec3* out) {
    int k = 0;
    for (int i = 0; i < n; ++i) {
        const Vec3& a = in[i];
        const Vec3& b = in[(i + 1) % n];
        float da = dot(normal, a) - offset, db = dot(normal, b) - offset;
        if (da <= 0) out[k++] = a;
        if (da * db < 0) out[k++] = a + (b - a) * (da / (da - db));
    }
    return k;
}

void faceContact(const Body& ref, const Body& inc, int axis, const Vec3& n, float margin,
                 Manifold& m) {
    // Грань incident-бокса, сильнее всего смотрящая навстречу нормали.
    int k = 0;
    float best = -1;
    for (int i = 0; i < 3; ++i) {
        float d = std::fabs(dot(n, inc.R.c[i]));
        if (d > best) { best = d; k = i; }
    }
    float s = dot(n, inc.R.c[k]) > 0 ? -1.0f : 1.0f;
    int u = (k + 1) % 3, v = (k + 2) % 3;
    Vec3 fc = inc.pos + inc.R.c[k] * (s * inc.half[k]);
    Vec3 eu = inc.R.c[u] * inc.half[u], ev = inc.R.c[v] * inc.half[v];
    Vec3 poly[16] = {fc + eu + ev, fc - eu + ev, fc - eu - ev, fc + eu - ev};
    Vec3 tmp[16];
    int count = 4;
    for (int side = 1; side <= 2 && count > 0; ++side) {
        int t = (axis + side) % 3;
        Vec3 e = ref.R.c[t];
        float c = dot(e, ref.pos);
        count = clipPlane(poly, count, e, c + ref.half[t], tmp);
        count = clipPlane(tmp, count, -e, -c + ref.half[t], poly);
    }
    float face = dot(n, ref.pos) + ref.half[axis];
    Vec3 pts[16];
    float seps[16];
    int np = 0;
    for (int i = 0; i < count; ++i) {
        float sep = dot(n, poly[i]) - face;
        if (sep <= margin) { pts[np] = poly[i] - n * (sep * 0.5f); seps[np++] = sep; }
    }
    if (np <= 4) {
        for (int i = 0; i < np; ++i) addPoint(m, pts[i], seps[i]);
        return;
    }
    // Оставляем 4 точки: самую глубокую, самую дальнюю и две по бокам от этой диагонали.
    int i0 = 0;
    for (int i = 1; i < np; ++i) if (seps[i] < seps[i0]) i0 = i;
    int i1 = i0;
    float far2 = -1;
    for (int i = 0; i < np; ++i) {
        Vec3 d = pts[i] - pts[i0];
        if (dot(d, d) > far2) { far2 = dot(d, d); i1 = i; }
    }
    int i2 = -1, i3 = -1;
    float hi = 1e-8f, lo = -1e-8f;
    Vec3 diag = pts[i1] - pts[i0];
    for (int i = 0; i < np; ++i) {
        float area = dot(cross(diag, pts[i] - pts[i0]), n);
        if (area > hi) { hi = area; i2 = i; }
        if (area < lo) { lo = area; i3 = i; }
    }
    addPoint(m, pts[i0], seps[i0]);
    if (i1 != i0) addPoint(m, pts[i1], seps[i1]);
    if (i2 >= 0) addPoint(m, pts[i2], seps[i2]);
    if (i3 >= 0) addPoint(m, pts[i3], seps[i3]);
}

bool boxBox(const Body& a, const Body& b, float margin, Manifold& m) {
    Vec3 d = b.pos - a.pos;
    float ab[3][3];
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) ab[i][j] = std::fabs(dot(a.R.c[i], b.R.c[j])) + 1e-6f;

    float sepA = -1e9f, sepB = -1e9f, sepE = -1e9f;
    int axA = 0, axB = 0, ei = -1, ej = -1;
    Vec3 eAxis;
    for (int i = 0; i < 3; ++i) {
        float s = std::fabs(dot(d, a.R.c[i])) -
                  (a.half[i] + b.half.x * ab[i][0] + b.half.y * ab[i][1] + b.half.z * ab[i][2]);
        if (s > margin) return false;
        if (s > sepA) { sepA = s; axA = i; }
    }
    for (int j = 0; j < 3; ++j) {
        float s = std::fabs(dot(d, b.R.c[j])) -
                  (b.half[j] + a.half.x * ab[0][j] + a.half.y * ab[1][j] + a.half.z * ab[2][j]);
        if (s > margin) return false;
        if (s > sepB) { sepB = s; axB = j; }
    }
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            Vec3 ax = cross(a.R.c[i], b.R.c[j]);
            float len = length(ax);
            if (len < 1e-4f) continue;
            ax *= 1.0f / len;
            float ra = 0, rb = 0;
            for (int k = 0; k < 3; ++k) {
                ra += a.half[k] * std::fabs(dot(ax, a.R.c[k]));
                rb += b.half[k] * std::fabs(dot(ax, b.R.c[k]));
            }
            float s = std::fabs(dot(d, ax)) - ra - rb;
            if (s > margin) return false;
            if (s > sepE) { sepE = s; ei = i; ej = j; eAxis = ax; }
        }
    }

    if (ei >= 0 && sepE > std::max(sepA, sepB) + 0.005f) {  // ребро о ребро
        Vec3 n = dot(eAxis, d) < 0 ? -eAxis : eAxis;
        Vec3 pa = a.pos, pb = b.pos;
        for (int k = 0; k < 3; ++k) {
            if (k != ei) pa += a.R.c[k] * (dot(n, a.R.c[k]) > 0 ? a.half[k] : -a.half[k]);
            if (k != ej) pb += b.R.c[k] * (dot(n, b.R.c[k]) > 0 ? -b.half[k] : b.half[k]);
        }
        Vec3 da = a.R.c[ei], db = b.R.c[ej], r = pa - pb;
        float c = dot(da, db), f = dot(da, r), g = dot(db, r);
        float den = 1 - c * c;
        float s = den > 1e-6f ? (c * g - f) / den : 0;
        s = std::clamp(s, -a.half[ei], a.half[ei]);
        float t = std::clamp(c * s + g, -b.half[ej], b.half[ej]);
        m.n = n;
        addPoint(m, (pa + da * s + pb + db * t) * 0.5f, sepE);
        return true;
    }

    if (sepB > sepA + 0.002f) {  // опорная грань принадлежит B
        Vec3 n = dot(d, b.R.c[axB]) > 0 ? -b.R.c[axB] : b.R.c[axB];
        faceContact(b, a, axB, n, margin, m);
        m.n = -n;
    } else {
        Vec3 n = dot(d, a.R.c[axA]) < 0 ? -a.R.c[axA] : a.R.c[axA];
        faceContact(a, b, axA, n, margin, m);
        m.n = n;
    }
    return m.count > 0;
}

}  // namespace

bool collide(const Body& a, const Body& b, float margin, Manifold& m) {
    m.count = 0;
    if (a.shape == 0 && b.shape == 0) return sphereSphere(a, b, margin, m);
    if (a.shape == 1 && b.shape == 1) return boxBox(a, b, margin, m);
    Vec3 n, pos;
    float sep = 0;
    bool aIsBox = a.shape == 1;
    if (!boxSphere(aIsBox ? a : b, aIsBox ? b : a, margin, n, pos, sep)) return false;
    m.n = aIsBox ? n : -n;
    addPoint(m, pos, sep);
    return true;
}

}  // namespace phys
