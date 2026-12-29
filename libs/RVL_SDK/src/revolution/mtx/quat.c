#include <revolution/MTX.h>

#include <math.h>

#define MY_EPSILON 1e-5f

void PSQUATMultiply(register const Quaternion* a, register const Quaternion* b,
                    register Quaternion* prod) {
    register f32 axy, azw;
    register f32 bxy, bzw;
    register f32 naxay, naxy, nazw;
    register f32 work1, work2, work3, work4, work5;

    ASM (
        // Load qA components
        psq_l axy, Quaternion.x(a), 0, 0 // AX, AY
        psq_l azw, Quaternion.z(a), 0, 0 // AZ, AW
        // Load qB components
        psq_l bxy, Quaternion.x(b), 0, 0 // BX, BY
        psq_l bzw, Quaternion.z(b), 0, 0 // BZ, BW

        // Negate copy of qA components
        ps_neg naxy, axy // -AX, -AY
        ps_neg nazw, azw // -AZ, -AW

        // Compute parts of product
        ps_muls0   work1, azw,   bxy        //  AZ*BX,        AW*BX
        ps_merge01 naxay, naxy,  axy        // -AX,           AY
        ps_merge01 work2, nazw,  azw        // -AZ,           AW
        ps_muls0   work3, naxy,  bxy        // -AX*BX,       -AY*BX
        ps_muls1   work4, naxay, bxy        // -AX*BY,        AY*BY
        ps_madds0  work1, naxay, bzw, work1 // -AX*BZ+AZ*BX,  AY*BZ+AW*BX
        ps_muls1   work5, work2, bxy        // -AZ*BY,        AW*BY
        ps_madds0  work3, work2, bzw, work3 // -AZ*BZ-AX*BX,  AW*BZ-AY*BX
        ps_merge10 work1, work1, work1      //  AY*BZ+AW*BX, -AX*BZ+AZ*BX
        ps_madds1  work5, axy,   bzw, work5 // -AX*BW-AZ*BY, -AY*BW+AW*BY
        ps_merge10 work3, work3, work3      //  AW*BZ-AY*BX, -AZ*BZ-AX*BX
        ps_madds1  work4, nazw,  bzw, work4 // -AZ*BW-AX*BY, -AW*BW+AY*BY

        // Put everything together
        ps_add work1, work1, work5 // AY*BZ+AW*BX-AX*BW-AZ*BY, -AX*BZ+AZ*BX-AY*BW+AW*BY
        ps_sub work3, work3, work4 // AW*BZ-AY*BX+AZ*BW-AX*BY, -AZ*BZ-AX*BX+AW*BW+AY*BY

        // Store result
        psq_st work1, Quaternion.x(prod), 0, 0
        psq_st work3, Quaternion.z(prod), 0, 0
    )
}

void PSQUATInverse(const register Quaternion* src, register Quaternion* inv) {
    register f32 vv1, vv2, vv3, vv4;
    register f32 vv5, vv6, vv7, vv8, vv9, vvA, vvB;
    register f32 vvC = 1.0F;
    asm {
        psq_l vv1, 0(src), 0, 0;
        ps_mul vv5, vv1, vv1;
        ps_sub vvB, vvC, vvC;
        psq_l vv2, 8(src), 0, 0;
        ps_madd vv5, vv2, vv2, vv5;
        ps_add vvA, vvC, vvC;
        ps_sum0 vv5, vv5, vv5, vv5;
        fcmpu cr0, vv5, vvB;
        beq- loc0;
        fres vv7, vv5;
        ps_neg vv6, vv5;
        ps_nmsub vv9, vv5, vv7, vvA;
        ps_mul vv7, vv7, vv9;
        b loc1;
loc0:
        fmr vv7, vvC;
loc1:
        ps_neg vv8, vv7;
        ps_muls1 vv4, vv7, vv2;
        ps_muls0 vv1, vv1, vv8;
        psq_st vv4, 12(inv), 1, 0;
        ps_muls0 vv3, vv2, vv8;
        psq_st vv1, 0(inv), 0, 0;
        psq_st vv3, 8(inv), 1, 0;
    }
}

// Removed by the linker. Reconstructed from the constant 0.0f at 0x80888584, which stands between the 1.0f of
// PSQUATInverse and the 0.5f of C_QUATRotAxisRad, and from the order of the published quaternion library; the name and
// body are not proven.
void C_QUATMakeClosest(const Quaternion* q, const Quaternion* qto,
                       Quaternion* r) {
    f32 dot;

    dot = q->x * qto->x + q->y * qto->y + q->z * qto->z + q->w * qto->w;

    if (dot < 0.0f) {
        r->x = -q->x;
        r->y = -q->y;
        r->z = -q->z;
        r->w = -q->w;
    } else {
        *r = *q;
    }
}

void C_QUATRotAxisRad(register Quaternion* quat,
                      register const Vec* axis, register f32 rad) {
    Vec v;
    f32 s;
    f32 c;

    PSVECNormalize(axis, &v);
    rad = rad * 0.5f;
    s = sinf(rad);
    c = cosf(rad);
    quat->x = s * v.x;
    quat->y = s * v.y;
    quat->z = s * v.z;
    quat->w = c;
}

void C_QUATMtx(Quaternion* r, const Mtx m) {
    f32 vv0, vv1, inv;
    s32 i, j, k;
    s32 idx[3] = {1, 2, 0};
    f32 vec[3];
    vv0 = m[0][0] + m[1][1] + m[2][2];
    if (vv0 > 0.0f) {
        vv1 = (f32)sqrt(vv0 + 1.0f);
        r->w = vv1 * 0.5f;
        inv = 0.5f / vv1;
        r->x = (m[2][1] - m[1][2]) * inv;
        r->y = (m[0][2] - m[2][0]) * inv;
        r->z = (m[1][0] - m[0][1]) * inv;
    } else {
        i = 0;
        if (m[1][1] > m[0][0])
            i = 1;
        if (m[2][2] > m[i][i])
            i = 2;
        j = idx[i];
        k = idx[j];
        vv1 = (f32)sqrt((m[i][i] - (m[j][j] + m[k][k])) + 1.0f);
        vec[i] = vv1 * 0.5f;
        if (vv1 != 0.0f)
            vv1 = 0.5f / vv1;
        r->w = (m[k][j] - m[j][k]) * vv1;
        vec[j] = (m[i][j] + m[j][i]) * vv1;
        vec[k] = (m[i][k] + m[k][i]) * vv1;
        r->x = vec[0];
        r->y = vec[1];
        r->z = vec[2];
    }
}

void C_QUATSlerp(const Quaternion* a, const Quaternion* b, Quaternion* out,
                 f32 t) {
    f32 dot;
    f32 coeffa, coeffb;
    f32 theta, sintheta;

    dot = a->x * b->x + a->y * b->y + a->z * b->z + a->w * b->w;
    coeffb = 1.0f;

    if (dot < 0) {
        dot = -dot;
        coeffb = -coeffb;
    }

    if (dot <= 1.0f - MY_EPSILON) {
        theta = acosf(dot);
        sintheta = sinf(theta);

        coeffa = sinf((1.0f - t) * theta) / sintheta;
        coeffb *= sinf(t * theta) / sintheta;
    } else {
        coeffa = 1.0f - t;
        coeffb *= t;
    }

    out->x = coeffa * a->x + coeffb * b->x;
    out->y = coeffa * a->y + coeffb * b->y;
    out->z = coeffa * a->z + coeffb * b->z;
    out->w = coeffa * a->w + coeffb * b->w;
}
