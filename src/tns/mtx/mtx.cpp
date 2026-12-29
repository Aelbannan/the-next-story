// Portable replacement for the paired-single 3x4 / 4x4 matrix part of RVL MTX
// (mtx.h, mtx44.h, mtxvec.h).
//
// Matrices are row-major, column-vector (dst = m * v), as on the Wii. Every
// function reads its inputs completely before it writes an output, so any
// output may alias any input. The functions for arrays do so for the matrix and
// for each element: src and dst may be the same array, but not overlap at an
// offset.

// First: the SDK headers would include it inside extern "C"
#include <types.h>

#include <revolution/MTX.h>

#include <tns/config.hpp>

#include <cmath>
#include <cstring>

namespace {

constexpr f32 kDegToRad = 0.01745329252f;

void concat(const Mtx a, const Mtx b, Mtx out) {
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 4; j++) {
            out[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j];
        }
        out[i][3] += a[i][3];
    }
}

f32 dot(const Vec& a, const Vec& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

} // namespace

extern "C" {

void PSMTXIdentity(Mtx m) {
    PSMTXScale(m, 1.0f, 1.0f, 1.0f);
}

void PSMTXCopy(const Mtx src, Mtx dst) {
    if (src != dst) {
        std::memmove(dst, src, sizeof(Mtx));
    }
}

void PSMTXConcat(const Mtx a, const Mtx b, Mtx ab) {
    Mtx tmp;
    concat(a, b, tmp);
    std::memcpy(ab, tmp, sizeof(Mtx));
}

// dst[i] = a * src[i]
void PSMTXConcatArray(const Mtx a, const Mtx src, Mtx dst, u32 count) {
    // `a` may be an element of dst
    Mtx lhs;
    std::memcpy(lhs, a, sizeof(Mtx));

    for (u32 i = 0; i < count; i++) {
        PSMTXConcat(lhs, src + i * 3, dst + i * 3);
    }
}

// Transposes the 3x3 part; the translation is cleared.
void PSMTXTranspose(const Mtx src, Mtx dst) {
    Mtx tmp;
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            tmp[i][j] = src[j][i];
        }
        tmp[i][3] = 0.0f;
    }
    std::memcpy(dst, tmp, sizeof(Mtx));
}

// Returns 0 and leaves inv alone if src is singular.
u32 PSMTXInverse(const Mtx src, Mtx inv) {
    const f32 a = src[0][0], b = src[0][1], c = src[0][2], tx = src[0][3];
    const f32 d = src[1][0], e = src[1][1], f = src[1][2], ty = src[1][3];
    const f32 g = src[2][0], h = src[2][1], i = src[2][2], tz = src[2][3];

    const f32 c00 = e * i - f * h;
    const f32 c10 = f * g - d * i;
    const f32 c20 = d * h - e * g;

    const f32 det = a * c00 + b * c10 + c * c20;
    if (det == 0.0f) {
        return 0;
    }

    const f32 s = 1.0f / det;
    const f32 r[3][3] = {
        {c00 * s, (c * h - b * i) * s, (b * f - c * e) * s},
        {c10 * s, (a * i - c * g) * s, (c * d - a * f) * s},
        {c20 * s, (b * g - a * h) * s, (a * e - b * d) * s},
    };

    for (int row = 0; row < 3; row++) {
        inv[row][0] = r[row][0];
        inv[row][1] = r[row][1];
        inv[row][2] = r[row][2];
        inv[row][3] = -(r[row][0] * tx + r[row][1] * ty + r[row][2] * tz);
    }
    return 1;
}

// The transposed inverse, for normals; the translation is cleared.
u32 PSMTXInvXpose(const Mtx src, Mtx invX) {
    Mtx inv;
    if (PSMTXInverse(src, inv) == 0) {
        return 0;
    }
    PSMTXTranspose(inv, invX);
    return 1;
}

void PSMTXRotRad(Mtx m, char axis, f32 rad) {
    PSMTXRotTrig(m, std::sin(rad), std::cos(rad), axis);
}

// An axis other than x, y or z leaves m alone, as on the Wii.
void PSMTXRotTrig(Mtx m, f32 s, f32 c, char axis) {
    switch (axis | 0x20) {
    case 'x':
        PSMTXScale(m, 1.0f, c, c);
        m[1][2] = -s;
        m[2][1] = s;
        break;
    case 'y':
        PSMTXScale(m, c, 1.0f, c);
        m[0][2] = s;
        m[2][0] = -s;
        break;
    case 'z':
        PSMTXScale(m, c, c, 1.0f);
        m[0][1] = -s;
        m[1][0] = s;
        break;
    default:
        break;
    }
}

void PSMTXRotAxisRad(Mtx m, const Vec* axis, f32 rad) {
    const f32 s = std::sin(rad);
    const f32 c = std::cos(rad);
    const f32 t = 1.0f - c;

    Vec n;
    PSVECNormalize(axis, &n);

    m[0][0] = t * n.x * n.x + c;
    m[0][1] = t * n.x * n.y - s * n.z;
    m[0][2] = t * n.x * n.z + s * n.y;
    m[0][3] = 0.0f;
    m[1][0] = t * n.x * n.y + s * n.z;
    m[1][1] = t * n.y * n.y + c;
    m[1][2] = t * n.y * n.z - s * n.x;
    m[1][3] = 0.0f;
    m[2][0] = t * n.x * n.z - s * n.y;
    m[2][1] = t * n.y * n.z + s * n.x;
    m[2][2] = t * n.z * n.z + c;
    m[2][3] = 0.0f;
}

void PSMTXTrans(Mtx m, f32 x, f32 y, f32 z) {
    PSMTXScale(m, 1.0f, 1.0f, 1.0f);
    m[0][3] = x;
    m[1][3] = y;
    m[2][3] = z;
}

void PSMTXTransApply(const Mtx src, Mtx dst, f32 x, f32 y, f32 z) {
    PSMTXCopy(src, dst);
    dst[0][3] += x;
    dst[1][3] += y;
    dst[2][3] += z;
}

void PSMTXScale(Mtx m, f32 x, f32 y, f32 z) {
    std::memset(m, 0, sizeof(Mtx));
    m[0][0] = x;
    m[1][1] = y;
    m[2][2] = z;
}

void PSMTXScaleApply(const Mtx src, Mtx dst, f32 x, f32 y, f32 z) {
    for (int j = 0; j < 4; j++) {
        dst[0][j] = src[0][j] * x;
        dst[1][j] = src[1][j] * y;
        dst[2][j] = src[2][j] * z;
    }
}

// Note: the NONMATCHING scalar PSMTXQuat in libs/RVL_SDK's mtx.c is not a
// valid rotation (it mixes up w and z terms). This follows the retail assembly.
void PSMTXQuat(Mtx m, const Quaternion* q) {
    const f32 x = q->x, y = q->y, z = q->z, w = q->w;
    const f32 s = 2.0f / (x * x + y * y + z * z + w * w);

    m[0][0] = 1.0f - s * (y * y + z * z);
    m[0][1] = s * (x * y - z * w);
    m[0][2] = s * (x * z + y * w);
    m[0][3] = 0.0f;
    m[1][0] = s * (x * y + z * w);
    m[1][1] = 1.0f - s * (x * x + z * z);
    m[1][2] = s * (y * z - x * w);
    m[1][3] = 0.0f;
    m[2][0] = s * (x * z - y * w);
    m[2][1] = s * (y * z + x * w);
    m[2][2] = 1.0f - s * (x * x + y * y);
    m[2][3] = 0.0f;
}

void PSMTXMultVec(const Mtx m, const Vec* v, Vec* out) {
    const f32 x = v->x, y = v->y, z = v->z;
    Vec r;
    r.x = m[0][0] * x + m[0][1] * y + m[0][2] * z + m[0][3];
    r.y = m[1][0] * x + m[1][1] * y + m[1][2] * z + m[1][3];
    r.z = m[2][0] * x + m[2][1] * y + m[2][2] * z + m[2][3];
    *out = r;
}

void PSMTXMultVecArray(const Mtx m, const Vec* src, Vec* dst, u32 count) {
    // Like the Wii, read the matrix once: dst may overlap it
    Mtx lhs;
    std::memcpy(lhs, m, sizeof(Mtx));

    for (u32 i = 0; i < count; i++) {
        PSMTXMultVec(lhs, &src[i], &dst[i]);
    }
}

// Only the 3x3 part, for directions.
void PSMTXMultVecSR(const Mtx m, const Vec* v, Vec* out) {
    const f32 x = v->x, y = v->y, z = v->z;
    Vec r;
    r.x = m[0][0] * x + m[0][1] * y + m[0][2] * z;
    r.y = m[1][0] * x + m[1][1] * y + m[1][2] * z;
    r.z = m[2][0] * x + m[2][1] * y + m[2][2] * z;
    *out = r;
}

void PSMTX44Copy(Mtx44 src, Mtx44 dst) {
    if (src != dst) {
        std::memmove(dst, src, sizeof(Mtx44));
    }
}

void PSMTX44Concat(const Mtx44 a, const Mtx44 b, Mtx44 ab) {
    Mtx44 tmp;
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            tmp[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] +
                        a[i][2] * b[2][j] + a[i][3] * b[3][j];
        }
    }
    std::memcpy(ab, tmp, sizeof(Mtx44));
}

// With the division by w.
void PSMTX44MultVec(const Mtx44 m, const Vec* v, Vec* out) {
    const f32 x = v->x, y = v->y, z = v->z;
    const f32 scale =
        1.0f / (m[3][0] * x + m[3][1] * y + m[3][2] * z + m[3][3]);
    Vec r;
    r.x = (m[0][0] * x + m[0][1] * y + m[0][2] * z + m[0][3]) * scale;
    r.y = (m[1][0] * x + m[1][1] * y + m[1][2] * z + m[1][3]) * scale;
    r.z = (m[2][0] * x + m[2][1] * y + m[2][2] * z + m[2][3]) * scale;
    *out = r;
}

void PSMTX44MultVecArray(const Mtx44 m, const Vec* src, Vec* dst, u32 count) {
    Mtx44 lhs;
    std::memcpy(lhs, m, sizeof(Mtx44));

    for (u32 i = 0; i < count; i++) {
        PSMTX44MultVec(lhs, &src[i], &dst[i]);
    }
}

void C_MTXLookAt(Mtx m, const Vec* camPos, const Vec* camUp, const Vec* target) {
    const Vec pos = *camPos;
    Vec look = {pos.x - target->x, pos.y - target->y, pos.z - target->z};
    Vec right, up;

    PSVECNormalize(&look, &look);
    PSVECCrossProduct(camUp, &look, &right);
    PSVECNormalize(&right, &right);
    PSVECCrossProduct(&look, &right, &up);

    const Vec* rows[3] = {&right, &up, &look};
    for (int i = 0; i < 3; i++) {
        m[i][0] = rows[i]->x;
        m[i][1] = rows[i]->y;
        m[i][2] = rows[i]->z;
        m[i][3] = -dot(pos, *rows[i]);
    }
}

void C_MTXLightFrustum(Mtx m, f32 t, f32 b, f32 l, f32 r, f32 n, f32 scaleS,
                       f32 scaleT, f32 transS, f32 transT) {
    std::memset(m, 0, sizeof(Mtx));

    f32 inv = 1.0f / (r - l);
    m[0][0] = 2.0f * n * inv * scaleS;
    m[0][2] = (r + l) * inv * scaleS - transS;

    inv = 1.0f / (t - b);
    m[1][1] = 2.0f * n * inv * scaleT;
    m[1][2] = (t + b) * inv * scaleT - transT;

    m[2][2] = -1.0f;
}

void C_MTXLightPerspective(Mtx m, f32 fovY, f32 aspect, f32 scaleS, f32 scaleT,
                           f32 transS, f32 transT) {
    const f32 cot = 1.0f / std::tan(fovY * 0.5f * kDegToRad);

    std::memset(m, 0, sizeof(Mtx));
    m[0][0] = cot / aspect * scaleS;
    m[0][2] = -transS;
    m[1][1] = cot * scaleT;
    m[1][2] = -transT;
    m[2][2] = -1.0f;
}

void C_MTXLightOrtho(Mtx m, f32 t, f32 b, f32 l, f32 r, f32 scaleS, f32 scaleT,
                     f32 transS, f32 transT) {
    std::memset(m, 0, sizeof(Mtx));

    f32 inv = 1.0f / (r - l);
    m[0][0] = 2.0f * inv * scaleS;
    m[0][3] = -(r + l) * inv * scaleS + transS;

    inv = 1.0f / (t - b);
    m[1][1] = 2.0f * inv * scaleT;
    m[1][3] = -(t + b) * inv * scaleT + transT;

    m[2][3] = 1.0f;
}

// The projections map view-space z in [-n, -f] to clip z in [-w, 0].

void C_MTXFrustum(Mtx44 m, f32 t, f32 b, f32 l, f32 r, f32 n, f32 f) {
    std::memset(m, 0, sizeof(Mtx44));

    f32 inv = 1.0f / (r - l);
    m[0][0] = 2.0f * n * inv;
    m[0][2] = (r + l) * inv;

    inv = 1.0f / (t - b);
    m[1][1] = 2.0f * n * inv;
    m[1][2] = (t + b) * inv;

    inv = 1.0f / (f - n);
    m[2][2] = -n * inv;
    m[2][3] = -(f * n) * inv;

    m[3][2] = -1.0f;
}

void C_MTXPerspective(Mtx44 m, f32 fovY, f32 aspect, f32 n, f32 f) {
    const f32 cot = 1.0f / std::tan(fovY * 0.5f * kDegToRad);
    const f32 inv = 1.0f / (f - n);
    // More of the world on the sides, with the setting aspect. Only cameras use this function.
    const tns::config::ViewExtent extent = tns::config::getViewExtent();

    std::memset(m, 0, sizeof(Mtx44));
    m[0][0] = cot / aspect / extent.x;
    m[1][1] = cot / extent.y;
    m[2][2] = -n * inv;
    m[2][3] = -(f * n) * inv;
    m[3][2] = -1.0f;
}

void C_MTXOrtho(Mtx44 m, f32 t, f32 b, f32 l, f32 r, f32 n, f32 f) {
    std::memset(m, 0, sizeof(Mtx44));

    f32 inv = 1.0f / (r - l);
    m[0][0] = 2.0f * inv;
    m[0][3] = -(r + l) * inv;

    inv = 1.0f / (t - b);
    m[1][1] = 2.0f * inv;
    m[1][3] = -(t + b) * inv;

    inv = 1.0f / (f - n);
    m[2][2] = -inv;
    m[2][3] = -f * inv;

    m[3][3] = 1.0f;
}

} // extern "C"
