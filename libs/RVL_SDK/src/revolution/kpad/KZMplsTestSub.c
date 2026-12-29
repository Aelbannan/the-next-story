#include <revolution/KPAD.h>
#include <revolution/kpad/KMPLS.h>

#include <math.h>

KPADMPDir e_dir = {
    {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};

static inline f32 vec_length(Vec* v) {
    f32 length = v->x * v->x + v->y * v->y + v->z * v->z;

    return sqrt(length);
}

static inline void vec_cross(Vec* a, Vec* b, Vec* out) {
    out->x = a->y * b->z - a->z * b->y;
    out->y = a->z * b->x - a->x * b->z;
    out->z = a->x * b->y - a->y * b->x;
}

// Rounds to the nearest integer
s32 __KMPLS_f2i(f32 x) {
    if (x < 0.0f) {
        return x - 0.5f;
    }
    return x + 0.5f;
}

// Normalizes the vector and returns the length it had
f32 __KMPLS_normalize_Fxyz(Vec* v) {
    f32 length = vec_length(v);

    if (0.0f != length) {
        f32 scale = 1.0f / length;
        v->x *= scale;
        v->y *= scale;
        v->z *= scale;
    }
    return length;
}

// Makes the axes orthogonal again: every axis goes to the middle between
// itself and the cross product of the other two, until the lengths of the
// products reach the limit (3 for a perfect base)
void __KMPLS_normalize_directionXYZ(KPADMPDir* dir, f32 limit) {
    f32 length;
    f32 scale;
    f32 sum;
    KPADMPDir cross;

    do {
        scale = 1.0f / vec_length(&dir->X);
        dir->X.x *= scale;
        dir->X.y *= scale;
        dir->X.z *= scale;

        scale = 1.0f / vec_length(&dir->Y);
        dir->Y.x *= scale;
        dir->Y.y *= scale;
        dir->Y.z *= scale;

        scale = 1.0f / vec_length(&dir->Z);
        dir->Z.x *= scale;
        dir->Z.y *= scale;
        dir->Z.z *= scale;

        vec_cross(&dir->Y, &dir->Z, &cross.X);
        vec_cross(&dir->Z, &dir->X, &cross.Y);
        vec_cross(&dir->X, &dir->Y, &cross.Z);

        length = vec_length(&cross.X);
        sum = length;
        scale = 1.0f / length;
        dir->X.x = 0.5f * (dir->X.x + scale * cross.X.x);
        dir->X.y = 0.5f * (dir->X.y + scale * cross.X.y);
        dir->X.z = 0.5f * (dir->X.z + scale * cross.X.z);

        length = vec_length(&cross.Y);
        sum += length;
        scale = 1.0f / length;
        dir->Y.x = 0.5f * (dir->Y.x + scale * cross.Y.x);
        dir->Y.y = 0.5f * (dir->Y.y + scale * cross.Y.y);
        dir->Y.z = 0.5f * (dir->Y.z + scale * cross.Y.z);

        length = vec_length(&cross.Z);
        sum += length;
        scale = 1.0f / length;
        dir->Z.x = 0.5f * (dir->Z.x + scale * cross.Z.x);
        dir->Z.y = 0.5f * (dir->Z.y + scale * cross.Z.y);
        dir->Z.z = 0.5f * (dir->Z.z + scale * cross.Z.z);
    } while (sum < limit);
}

// Makes the rotation that turns one unit vector into another. The order of the products follows a
// published source of this library (github.com/robojumper/sdk_2009-12-11, KZMplsTestSub.c).
void __KMPLS_make_vec_dir(KPADMPDir* out, Vec* from, Vec* to) {
    Vec axis;
    Vec side_from;
    Vec side_to;
    f32 yz, zx, xy, zy, xz, yx;
    f32 axis_xy, axis_xz, axis_yz;
    f32 length;
    f32 scale;

    yz = from->y * to->z;
    zy = from->z * to->y;
    axis.x = yz - zy;

    zx = from->z * to->x;
    xz = from->x * to->z;
    axis.y = zx - xz;

    xy = from->x * to->y;
    yx = from->y * to->x;
    axis.z = xy - yx;

    length = vec_length(&axis);
    if (length == 0.0f) {
        *out = e_dir;
        return;
    }

    scale = 1.0f / length;
    axis.x *= scale;
    axis.y *= scale;
    axis.z *= scale;

    vec_cross(from, &axis, &side_from);
    vec_cross(to, &axis, &side_to);

    out->X.x = axis.x * axis.x + side_to.x * side_from.x + to->x * from->x;

    axis_xy = axis.y * axis.x;
    out->X.y = side_to.y * side_from.x + axis_xy + xy;

    axis_xz = axis.z * axis.x;
    out->X.z = side_to.z * side_from.x + axis_xz + xz;

    out->Y.x = side_to.x * side_from.y + axis_xy + yx;
    out->Y.y = axis.y * axis.y + side_to.y * side_from.y + to->y * from->y;

    axis_yz = axis.z * axis.y;
    out->Y.z = side_to.z * side_from.y + axis_yz + yz;

    out->Z.x = side_to.x * side_from.z + axis_xz + zx;
    out->Z.y = side_to.y * side_from.z + axis_yz + zy;
    out->Z.z = axis.z * axis.z + side_to.z * side_from.z + to->z * from->z;
}

// Turns the axes of the second direction by the first one
void __KMPLS_mult_dir(KPADMPDir* rot, KPADMPDir* in, KPADMPDir* out) {
    out->X.x = in->X.x * rot->X.x + in->X.y * rot->Y.x + in->X.z * rot->Z.x;
    out->X.y = in->X.x * rot->X.y + in->X.y * rot->Y.y + in->X.z * rot->Z.y;
    out->X.z = in->X.x * rot->X.z + in->X.y * rot->Y.z + in->X.z * rot->Z.z;

    out->Y.x = in->Y.x * rot->X.x + in->Y.y * rot->Y.x + in->Y.z * rot->Z.x;
    out->Y.y = in->Y.x * rot->X.y + in->Y.y * rot->Y.y + in->Y.z * rot->Z.y;
    out->Y.z = in->Y.x * rot->X.z + in->Y.y * rot->Y.z + in->Y.z * rot->Z.z;

    out->Z.x = in->Z.x * rot->X.x + in->Z.y * rot->Y.x + in->Z.z * rot->Z.x;
    out->Z.y = in->Z.x * rot->X.y + in->Z.y * rot->Y.y + in->Z.z * rot->Z.y;
    out->Z.z = in->Z.x * rot->X.z + in->Z.y * rot->Y.z + in->Z.z * rot->Z.z;
}

// Interpolates between two directions
void __KMPLS_linear_Direction(KPADMPDir* a, KPADMPDir* b, KPADMPDir* out,
                 f32 t) {
    out->X.x = a->X.x + t * (b->X.x - a->X.x);
    out->X.y = a->X.y + t * (b->X.y - a->X.y);
    out->X.z = a->X.z + t * (b->X.z - a->X.z);

    out->Y.x = a->Y.x + t * (b->Y.x - a->Y.x);
    out->Y.y = a->Y.y + t * (b->Y.y - a->Y.y);
    out->Y.z = a->Y.z + t * (b->Y.z - a->Y.z);

    out->Z.x = a->Z.x + t * (b->Z.x - a->Z.x);
    out->Z.y = a->Z.y + t * (b->Z.y - a->Z.y);
    out->Z.z = a->Z.z + t * (b->Z.z - a->Z.z);

    __KMPLS_normalize_directionXYZ(out, 2.999f);
}
