#include "game/structures/BuildingDamage.h"

#include "core/Scalar.h"
#include "engine/spatial/Intersect.h"
#include "game/structures/BuildingMeshCut.h"

#include <utility>

namespace ma::game::building_damage {

namespace {

Vec3 scaled(const Vec3& p, const Vec3& s) {
    return Vec3{s.x * p.x, s.y * p.y, s.z * p.z};
}

// An edge's length: Math::SqrtClamped (MA 0x001f5c80) of float((x x + y y)
// + z z), stored as a float.
float edgeLength(const Vec3& v) {
    const X87 x = v.x;
    const X87 y = v.y;
    const X87 z = v.z;
    return static_cast<float>(math::sqrtClamped(static_cast<float>((x * x + y * y) + z * z)));
}

// Math::Abs (MA 0x001f5870) of the dot product stored as a float; the
// products are summed z, y, then x.
X87 absDot(const Vec3& a, const Vec3& b) {
    const X87 dot = (static_cast<X87>(a.z) * b.z + static_cast<X87>(a.y) * b.y) + static_cast<X87>(a.x) * b.x;
    return math::abs(static_cast<float>(dot));
}

// The other end of `e` from `v`'s side: e.a unless e.a differs from `v`
// (the original's "a, or b when a is not the vertex" picks).
std::uint16_t pick(const Edge& e, std::uint16_t v) {
    return e.a != v ? e.b : e.a;
}

} // namespace

// MA 0x001a2e00 BuildingDamage::EvalBasis3x4_SSE: packed single precision,
// so each product and sum is rounded to float (float arithmetic here, not
// X87).
void evalBasis3x4(const float st[2], const float base[12], const float tRows[12], const float sRows[12],
                  float out[12]) {
    const float s = st[0];
    const float t = st[1];
    for (int j = 0; j < 12; ++j) {
        const float withS = base[j] + s * sRows[j];
        out[j] = withS + t * tRows[j];
    }
}

// MA 0x001a8b00: x and y of the position and the normal are halved on the
// x87 stack; their z sums are stored as floats first. The normal's sums read
// b first (the same sum).
void midpoint(const CutVertex& a, const CutVertex& b, CutVertex& out) {
    const auto half = [](float x, float y) { return static_cast<float>((static_cast<X87>(x) + y) * 0.5f); };
    const auto halfOfStored = [](float x, float y) {
        return static_cast<float>(static_cast<X87>(static_cast<float>(static_cast<X87>(x) + y)) * 0.5f);
    };
    out.position = Vec3{half(a.position.x, b.position.x), half(a.position.y, b.position.y),
                        halfOfStored(a.position.z, b.position.z)};
    out.normal = Vec3{half(b.normal.x, a.normal.x), half(b.normal.y, a.normal.y),
                      halfOfStored(b.normal.z, a.normal.z)};
    out.uv0 = Vec2{half(a.uv0.x, b.uv0.x), half(a.uv0.y, b.uv0.y)};
    out.uv1 = Vec2{half(a.uv1.x, b.uv1.x), half(a.uv1.y, b.uv1.y)};
}

// MA 0x001a8c00: the position uses 1 - t as the x87 stack keeps it, the rest
// the float the original stores (FST) of it. In the position and the normal,
// x adds both products unrounded, y adds the stored first product to the
// unrounded second, z adds the two stored products.
void lerp(const CutVertex& a, const CutVertex& b, float t, CutVertex& out) {
    const X87 tt = t;
    const X87 oneMinusT = 1.0 - tt; // 1.0f (0x002e8dc0) - t
    const X87 u = static_cast<float>(oneMinusT);
    const auto mix3 = [tt](X87 w, const Vec3& p, const Vec3& q) {
        return Vec3{static_cast<float>(w * p.x + tt * q.x),
                    static_cast<float>(static_cast<X87>(static_cast<float>(w * p.y)) + tt * q.y),
                    static_cast<float>(static_cast<X87>(static_cast<float>(w * p.z)) +
                                       static_cast<X87>(static_cast<float>(tt * q.z)))};
    };
    const auto mix = [u, tt](float x, float y) { return static_cast<float>(u * x + tt * y); };
    out.position = mix3(oneMinusT, a.position, b.position);
    out.normal = mix3(u, a.normal, b.normal);
    out.uv0 = Vec2{mix(a.uv0.x, b.uv0.x), mix(a.uv0.y, b.uv0.y)};
    out.uv1 = Vec2{mix(a.uv1.x, b.uv1.x), mix(a.uv1.y, b.uv1.y)};
}

// The body of MA 0x001a8a30 and MA 0x001a3030 (the same code in both): half
// the FastLength3 (MA 0x001f5900) of (b - a) x (c - a), each part times the
// scale. The x87 code stores (b - a).z, all of c - a, (b - a).x times the
// scale, (c - a).y and .z times the scale and the three cross-product parts as
// floats; the other values stay on the stack.
X87 halfScaledCrossLength(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& scale) {
    const X87 bx = static_cast<X87>(b.x) - a.x;
    const X87 by = static_cast<X87>(b.y) - a.y;
    const float bz = static_cast<float>(static_cast<X87>(b.z) - a.z);
    const float cx = static_cast<float>(static_cast<X87>(c.x) - a.x);
    const float cy = static_cast<float>(static_cast<X87>(c.y) - a.y);
    const float cz = static_cast<float>(static_cast<X87>(c.z) - a.z);
    const X87 e1x = static_cast<float>(bx * scale.x);
    const X87 e1y = by * scale.y;
    const X87 e1z = static_cast<X87>(bz) * scale.z;
    const X87 e2x = static_cast<X87>(cx) * scale.x;
    const X87 e2y = static_cast<float>(static_cast<X87>(cy) * scale.y);
    const X87 e2z = static_cast<float>(static_cast<X87>(cz) * scale.z);
    const auto nx = static_cast<float>(e2z * e1y - e2y * e1z);
    const auto ny = static_cast<float>(e1z * e2x - e2z * e1x);
    const auto nz = static_cast<float>(e2y * e1x - e1y * e2x);
    return math::fastLength3(nx, ny, nz) * 0.5f; // 0.5f (0x002e9e64)
}

// MA 0x001a8a30
X87 Subdivider::area(const Vec3& a, const Vec3& b, const Vec3& c) const {
    return halfScaledCrossLength(a, b, c, scale);
}

void Subdivider::emit(std::uint32_t i0, std::uint32_t i1, std::uint32_t i2) {
    indices->push_back(static_cast<std::uint16_t>(i0));
    indices->push_back(static_cast<std::uint16_t>(i1));
    indices->push_back(static_cast<std::uint16_t>(i2));
}

// MA 0x001a43f0
void Subdivider::resizeVertices(std::uint32_t n) {
    vertices->resize(n);
}

// MA 0x001a9570
void Subdivider::split(std::uint32_t i0, std::uint32_t i1, std::uint32_t i2, float triangleArea) {
    // Below minArea (ordered) the triangle is emitted; a NaN area goes on.
    if (!(triangleArea < minArea)) {
        const std::vector<CutVertex>& v = *vertices;
        const Vec3 v2 = scaled(v[i2 & 0xffff].position, scale);
        const Vec3 v1 = scaled(v[i1 & 0xffff].position, scale);
        const Vec3 v0 = scaled(v[i0 & 0xffff].position, scale);
        const Vec3 c = scaled(centre, scale);
        const float distanceSq =
            static_cast<float>(engine::pointTriangleDistSq(c, v0, v1, v2, nullptr, nullptr));
        // (A debug break at a distance below 0.01 when 0x00389810 is set;
        // nothing sets it.)
        // Beyond the radius (ordered) the triangle is emitted; NaN is split.
        if (!(distanceSq > radiusSq)) {
            switch (shape(static_cast<std::uint16_t>(i0), static_cast<std::uint16_t>(i1),
                          static_cast<std::uint16_t>(i2))) {
            case 0:
                split4(i0, i1, i2, triangleArea);
                break;
            case 1:
                splitTwoMidpoints();
                break;
            case 2:
                splitSliver();
                break;
            default:
                break;
            }
            return;
        }
    }
    emit(i0, i1, i2);
}

// MA 0x001a8d70
int Subdivider::shape(std::uint16_t i0, std::uint16_t i1, std::uint16_t i2) {
    const std::vector<CutVertex>& v = *vertices;
    const Vec3& p0 = v[i0].position;
    const Vec3& p1 = v[i1].position;
    const Vec3& p2 = v[i2].position;
    // Each difference is an x87 FSUB stored as a float.
    const auto diff = [](const Vec3& p, const Vec3& q) {
        return Vec3{static_cast<float>(static_cast<X87>(p.x) - q.x),
                    static_cast<float>(static_cast<X87>(p.y) - q.y),
                    static_cast<float>(static_cast<X87>(p.z) - q.z)};
    };
    edges[0] = Edge{diff(p1, p0), i0, i1, 0.0f};
    edges[1] = Edge{diff(p2, p1), i1, i2, 0.0f};
    edges[2] = Edge{diff(p0, p2), i2, i0, 0.0f};
    for (Edge& e : edges)
        e.length = edgeLength(e.vector);
    longest = &edges[0];
    middle = &edges[1];
    shortest = &edges[2];
    if (edges[0].length < edges[1].length) {
        longest = &edges[1];
        middle = &edges[0];
    }
    if (longest->length < edges[2].length)
        std::swap(longest, shortest);
    if (middle->length < shortest->length)
        std::swap(middle, shortest);
    const X87 dot = absDot(middle->vector, shortest->vector);
    if (static_cast<X87>(middle->length) * shortest->length * 0.5 < dot)
        return 2;
    if (3.0 < static_cast<X87>(middle->length) / shortest->length)
        return 1;
    return 0;
}

// MA 0x001a9270
void Subdivider::split4(std::uint32_t i0, std::uint32_t i1, std::uint32_t i2, float triangleArea) {
    while (!(triangleArea < minArea)) { // NaN keeps splitting, as the original
        const std::vector<CutVertex>& v = *vertices;
        const Vec3 v2 = scaled(v[i2 & 0xffff].position, scale);
        const Vec3 v1 = scaled(v[i1 & 0xffff].position, scale);
        const Vec3 v0 = scaled(v[i0 & 0xffff].position, scale);
        const Vec3 c = scaled(centre, scale);
        const X87 distanceSq = engine::pointTriangleDistSq(c, v0, v1, v2, nullptr, nullptr);
        if (static_cast<X87>(radiusSq) < distanceSq)
            break;
        const auto n = static_cast<std::uint32_t>(vertices->size());
        const std::uint32_t n1 = n + 1;
        const std::uint32_t n2 = n + 2;
        resizeVertices((n2 & 0xffff) + 1);
        std::vector<CutVertex>& w = *vertices;
        CutVertex m01;
        CutVertex m12;
        CutVertex m20;
        midpoint(w[i0 & 0xffff], w[i1 & 0xffff], m01);
        midpoint(w[i1 & 0xffff], w[i2 & 0xffff], m12);
        midpoint(w[i2 & 0xffff], w[i0 & 0xffff], m20);
        w[n & 0xffff] = m01;
        w[n1 & 0xffff] = m12;
        w[n2 & 0xffff] = m20;
        triangleArea = static_cast<float>(static_cast<X87>(triangleArea) * 0.25);
        split4(i0, n, n2, triangleArea);
        split4(n, i1, n1, triangleArea);
        split4(n1, i2, n2, triangleArea);
        i0 = n;
        i1 = n1;
        i2 = n2;
    }
    emit(i0, i1, i2);
}

// MA 0x001a97b0
void Subdivider::splitTwoMidpoints() {
    const auto n = static_cast<std::uint32_t>(vertices->size());
    const std::uint32_t n1 = n + 1;
    resizeVertices((n1 & 0xffff) + 1);
    {
        std::vector<CutVertex>& w = *vertices;
        CutVertex a;
        CutVertex b;
        lerp(w[middle->b], w[middle->a], 0.5f, a);
        lerp(w[longest->a], w[longest->b], 0.5f, b);
        w[n & 0xffff] = a;
        w[n1 & 0xffff] = b;
    }
    const std::uint16_t far = pick(*middle, shortest->b);   // the middle edge's end the shortest meets
    const std::uint16_t shared = pick(*middle, longest->b); // the middle edge's end the longest meets
    const std::uint16_t other = pick(*shortest, longest->b);
    const std::vector<CutVertex>& w = *vertices;
    const auto areaOf = [&](std::uint32_t a, std::uint32_t b, std::uint32_t c) {
        return static_cast<float>(
            area(w[a & 0xffff].position, w[b & 0xffff].position, w[c & 0xffff].position));
    };
    if (shared == longest->b) {
        split(shared, n, n1, areaOf(shared, n, n1));
        split(far, other, n, areaOf(far, other, n));
        split(other, n1, n, areaOf(other, n1, n));
    } else {
        split(shared, n1, n, areaOf(shared, n, n1));
        split(far, n, other, areaOf(far, other, n));
        split(other, n, n1, areaOf(other, n1, n));
    }
}

// MA 0x001a8fe0
void Subdivider::splitSliver() {
    const auto n = static_cast<std::uint32_t>(vertices->size());
    const std::uint16_t far = pick(*middle, shortest->b);
    const std::uint16_t shared = pick(*middle, longest->b);
    const std::uint16_t other = pick(*shortest, longest->b);
    resizeVertices((n & 0xffff) + 1);
    const X87 longSq = static_cast<X87>(longest->length) * longest->length;
    float t1 = static_cast<float>(absDot(longest->vector, shortest->vector) / longSq);
    // Clamped to [0.25, 1]: below 0.25 (ordered) is 0.25, at or above 1 and
    // NaN are 1.
    if (t1 < 1.0f && t1 < 0.25f)
        t1 = 0.25f;
    else if (!(t1 < 1.0f))
        t1 = 1.0f;
    const X87 t2 = absDot(middle->vector, longest->vector) / longSq;
    const float t = static_cast<float>(static_cast<X87>(t1) / (t2 + t1));
    {
        std::vector<CutVertex>& w = *vertices;
        CutVertex p;
        lerp(w[other], w[shared], t, p);
        w[n & 0xffff] = p;
    }
    const std::vector<CutVertex>& w = *vertices;
    const auto areaOf = [&](std::uint32_t a, std::uint32_t b, std::uint32_t c) {
        return static_cast<float>(
            area(w[a & 0xffff].position, w[b & 0xffff].position, w[c & 0xffff].position));
    };
    if (shared == longest->b) {
        split(shared, far, n, areaOf(shared, far, n));
        split(far, other, n, areaOf(far, other, n));
    } else {
        split(shared, n, far, areaOf(shared, far, n));
        split(far, n, other, areaOf(far, other, n));
    }
}

} // namespace ma::game::building_damage
