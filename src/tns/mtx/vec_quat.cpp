// Portable replacement for the vector and quaternion part of RVL MTX (vec.h,
// quat.h).
// Outputs may alias inputs.

// First: the SDK headers would include it inside extern "C"
#include <types.h>

#include <revolution/MTX.h>

#include <cmath>

namespace {

constexpr f32 kQuatEpsilon = 1e-5f;

} // namespace

extern "C" {

void PSVECAdd(const Vec* a, const Vec* b, Vec* sum) {
    sum->x = a->x + b->x;
    sum->y = a->y + b->y;
    sum->z = a->z + b->z;
}

void PSVECScale(const Vec* in, Vec* out, f32 scale) {
    out->x = in->x * scale;
    out->y = in->y * scale;
    out->z = in->z * scale;
}

// A zero vector gives NaN, like the Wii's reciprocal square root estimate.
void PSVECNormalize(const Vec* in, Vec* out) {
    const f32 x = in->x, y = in->y, z = in->z;
    const f32 scale = 1.0f / std::sqrt(x * x + y * y + z * z);
    out->x = x * scale;
    out->y = y * scale;
    out->z = z * scale;
}

f32 PSVECDotProduct(const Vec* a, const Vec* b) {
    return a->x * b->x + a->y * b->y + a->z * b->z;
}

f32 PSVECSquareMag(const Vec* v) { return PSVECDotProduct(v, v); }

f32 PSVECMag(const Vec* v) { return std::sqrt(PSVECSquareMag(v)); }

f32 PSVECSquareDistance(const Vec* a, const Vec* b) {
    const Vec d = {a->x - b->x, a->y - b->y, a->z - b->z};
    return PSVECSquareMag(&d);
}

void PSVECCrossProduct(const Vec* a, const Vec* b, Vec* prod) {
    Vec r;
    r.x = a->y * b->z - a->z * b->y;
    r.y = a->z * b->x - a->x * b->z;
    r.z = a->x * b->y - a->y * b->x;
    *prod = r;
}

// Half vector between two directions that point towards the surface.
void C_VECHalfAngle(const Vec* a, const Vec* b, Vec* half) {
    Vec na = {-a->x, -a->y, -a->z};
    Vec nb = {-b->x, -b->y, -b->z};

    PSVECNormalize(&na, &na);
    PSVECNormalize(&nb, &nb);

    Vec sum = {na.x + nb.x, na.y + nb.y, na.z + nb.z};
    if (sum.x * sum.x + sum.y * sum.y + sum.z * sum.z > 0.0f) {
        PSVECNormalize(&sum, half);
    } else {
        *half = sum;
    }
}

void PSQUATAdd(const Quaternion* a, const Quaternion* b, Quaternion* sum) {
    sum->x = a->x + b->x;
    sum->y = a->y + b->y;
    sum->z = a->z + b->z;
    sum->w = a->w + b->w;
}

// Hamilton product a * b
void PSQUATMultiply(const Quaternion* a, const Quaternion* b, Quaternion* prod) {
    Quaternion r;
    r.x = a->w * b->x + a->x * b->w + a->y * b->z - a->z * b->y;
    r.y = a->w * b->y + a->y * b->w + a->z * b->x - a->x * b->z;
    r.z = a->w * b->z + a->z * b->w + a->x * b->y - a->y * b->x;
    r.w = a->w * b->w - a->x * b->x - a->y * b->y - a->z * b->z;
    *prod = r;
}

void PSQUATScale(const Quaternion* in, Quaternion* out, f32 scale) {
    out->x = in->x * scale;
    out->y = in->y * scale;
    out->z = in->z * scale;
    out->w = in->w * scale;
}

f32 PSQUATDotProduct(const Quaternion* a, const Quaternion* b) {
    return a->x * b->x + a->y * b->y + a->z * b->z + a->w * b->w;
}

// Quaternions that are too short become zero.
void PSQUATNormalize(const Quaternion* in, Quaternion* out) {
    const f32 sq = PSQUATDotProduct(in, in);
    PSQUATScale(in, out, sq >= kQuatEpsilon ? 1.0f / std::sqrt(sq) : 0.0f);
}

// The inverse of zero is zero.
void PSQUATInverse(const Quaternion* in, Quaternion* out) {
    const f32 sq = PSQUATDotProduct(in, in);
    const f32 scale = sq != 0.0f ? 1.0f / sq : 1.0f;
    out->x = -in->x * scale;
    out->y = -in->y * scale;
    out->z = -in->z * scale;
    out->w = in->w * scale;
}

void C_QUATRotAxisRad(Quaternion* quat, const Vec* axis, f32 rad) {
    Vec n;
    PSVECNormalize(axis, &n);

    const f32 s = std::sin(rad * 0.5f);
    quat->x = s * n.x;
    quat->y = s * n.y;
    quat->z = s * n.z;
    quat->w = std::cos(rad * 0.5f);
}

void C_QUATMtx(Quaternion* quat, const Mtx m) {
    const f32 trace = m[0][0] + m[1][1] + m[2][2];

    if (trace > 0.0f) {
        f32 root = std::sqrt(trace + 1.0f);
        quat->w = root * 0.5f;
        root = 0.5f / root;
        quat->x = root * (m[2][1] - m[1][2]);
        quat->y = root * (m[0][2] - m[2][0]);
        quat->z = root * (m[1][0] - m[0][1]);
        return;
    }

    // Start from the largest diagonal element
    int i = 0;
    if (m[1][1] > m[0][0]) {
        i = 1;
    }
    if (m[2][2] > m[i][i]) {
        i = 2;
    }
    const int j = (i + 1) % 3;
    const int k = (j + 1) % 3;

    f32 v[3];
    f32 root = std::sqrt(m[i][i] - (m[j][j] + m[k][k]) + 1.0f);
    v[i] = root * 0.5f;
    if (root != 0.0f) {
        root = 0.5f / root;
    }
    quat->w = root * (m[k][j] - m[j][k]);
    v[j] = root * (m[i][j] + m[j][i]);
    v[k] = root * (m[i][k] + m[k][i]);

    quat->x = v[0];
    quat->y = v[1];
    quat->z = v[2];
}

void C_QUATLerp(const Quaternion* a, const Quaternion* b, Quaternion* out, f32 t) {
    out->x = a->x + t * (b->x - a->x);
    out->y = a->y + t * (b->y - a->y);
    out->z = a->z + t * (b->z - a->z);
    out->w = a->w + t * (b->w - a->w);
}

void C_QUATSlerp(const Quaternion* a, const Quaternion* b, Quaternion* out, f32 t) {
    f32 cosTheta = PSQUATDotProduct(a, b);
    f32 sign = 1.0f;

    // Take the short way around
    if (cosTheta < 0.0f) {
        cosTheta = -cosTheta;
        sign = -1.0f;
    }

    f32 ca = 1.0f - t;
    f32 cb = t;
    if (cosTheta <= 1.0f - kQuatEpsilon) {
        const f32 theta = std::acos(cosTheta);
        const f32 sinTheta = std::sin(theta);
        ca = std::sin(ca * theta) / sinTheta;
        cb = std::sin(cb * theta) / sinTheta;
    }
    cb *= sign;

    out->x = ca * a->x + cb * b->x;
    out->y = ca * a->y + cb * b->y;
    out->z = ca * a->z + cb * b->z;
    out->w = ca * a->w + cb * b->w;
}

} // extern "C"
