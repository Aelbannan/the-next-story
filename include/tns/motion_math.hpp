#pragma once

// Matrices on their way from one update of the game to the next, for the setting "frame_rate". Three rows of four,
// like atn::Matrix3x4, with the translation in the last column. Only arithmetic, for the unit test too.

#include <math.h>

namespace tns {
namespace motion {

typedef float Mtx[3][4];

constexpr float lerp(float a, float b, float rate) { return a + (b - a) * rate; }

// The short way around.
inline float lerpAngle(float a, float b, float rate) { return a + remainderf(b - a, 6.28318531f) * rate; }

// Of 0xAARRGGBB, byte by byte
inline unsigned int lerpColor(unsigned int a, unsigned int b, float rate) {
    unsigned int result = 0;
    for (int shift = 0; shift < 32; shift += 8) {
        const float from = static_cast<float>(a >> shift & 0xFF);
        const float to = static_cast<float>(b >> shift & 0xFF);
        result |= static_cast<unsigned int>(lerp(from, to, rate) + 0.5f) << shift;
    }
    return result;
}

// a * b. `out` may be one of them.
inline void concat(const Mtx& a, const Mtx& b, Mtx& out) {
    Mtx result;
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 4; j++) {
            result[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j] + (j == 3 ? a[i][3] : 0.0f);
        }
    }
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 4; j++) {
            out[i][j] = result[i][j];
        }
    }
}

// False if the matrix is flat.
inline bool invert(const Mtx& m, Mtx& out) {
    const float c0 = m[1][1] * m[2][2] - m[1][2] * m[2][1];
    const float c1 = m[1][2] * m[2][0] - m[1][0] * m[2][2];
    const float c2 = m[1][0] * m[2][1] - m[1][1] * m[2][0];
    const float determinant = m[0][0] * c0 + m[0][1] * c1 + m[0][2] * c2;
    if (!(fabsf(determinant) > 1e-12f)) {
        return false;
    }
    const float d = 1.0f / determinant;
    out[0][0] = c0 * d;
    out[1][0] = c1 * d;
    out[2][0] = c2 * d;
    out[0][1] = (m[0][2] * m[2][1] - m[0][1] * m[2][2]) * d;
    out[1][1] = (m[0][0] * m[2][2] - m[0][2] * m[2][0]) * d;
    out[2][1] = (m[0][1] * m[2][0] - m[0][0] * m[2][1]) * d;
    out[0][2] = (m[0][1] * m[1][2] - m[0][2] * m[1][1]) * d;
    out[1][2] = (m[0][2] * m[1][0] - m[0][0] * m[1][2]) * d;
    out[2][2] = (m[0][0] * m[1][1] - m[0][1] * m[1][0]) * d;
    for (int i = 0; i < 3; i++) {
        out[i][3] = -(out[i][0] * m[0][3] + out[i][1] * m[1][3] + out[i][2] * m[2][3]);
    }
    return true;
}

inline float getDistance(const Mtx& a, const Mtx& b) {
    const float x = a[0][3] - b[0][3];
    const float y = a[1][3] - b[1][3];
    const float z = a[2][3] - b[2][3];
    return sqrtf(x * x + y * y + z * z);
}

// One matrix on its way. Turns instead of going straight, which would make things smaller in the middle.
class MatrixPath {
public:
    void set(const Mtx& from, const Mtx& to) {
        for (int i = 0; i < 3; i++) {
            for (int j = 0; j < 4; j++) {
                mFrom[i][j] = from[i][j];
                mTo[i][j] = to[i][j];
            }
        }
        mTurns = split(from, mFromScale, mFromRotation) && split(to, mToScale, mToRotation);
        if (mTurns) {
            float dot = 0.0f;
            for (int i = 0; i < 4; i++) {
                dot += mFromRotation[i] * mToRotation[i];
            }
            if (dot < 0.0f) { // the short way around
                for (int i = 0; i < 4; i++) {
                    mToRotation[i] = -mToRotation[i];
                }
                dot = -dot;
            }
            mAngle = dot < 0.9995f ? acosf(dot) : 0.0f;
        }
    }

    void get(float rate, Mtx& out) const {
        for (int i = 0; i < 3; i++) {
            for (int j = 0; j < 4; j++) {
                out[i][j] = lerp(mFrom[i][j], mTo[i][j], rate);
            }
        }
        if (!mTurns) {
            return;
        }
        float a = 1.0f - rate, b = rate;
        if (mAngle != 0.0f) {
            const float s = 1.0f / sinf(mAngle);
            a = sinf(a * mAngle) * s;
            b = sinf(b * mAngle) * s;
        }
        float q[4];
        float length = 0.0f;
        for (int i = 0; i < 4; i++) {
            q[i] = a * mFromRotation[i] + b * mToRotation[i];
            length += q[i] * q[i];
        }
        const float s = 2.0f / length;
        const float x = q[0], y = q[1], z = q[2], w = q[3];
        const float rotation[3][3] = {
            {1.0f - s * (y * y + z * z), s * (x * y - w * z), s * (x * z + w * y)},
            {s * (x * y + w * z), 1.0f - s * (x * x + z * z), s * (y * z - w * x)},
            {s * (x * z - w * y), s * (y * z + w * x), 1.0f - s * (x * x + y * y)},
        };
        for (int j = 0; j < 3; j++) {
            const float scale = lerp(mFromScale[j], mToScale[j], rate);
            for (int i = 0; i < 3; i++) {
                out[i][j] = rotation[i][j] * scale;
            }
        }
    }

private:
    // Into the length of the columns and a quaternion. False if the matrix is more than that: flat, mirrored or
    // sheared.
    static bool split(const Mtx& m, float (&scale)[3], float (&q)[4]) {
        float r[3][3];
        for (int j = 0; j < 3; j++) {
            scale[j] = sqrtf(m[0][j] * m[0][j] + m[1][j] * m[1][j] + m[2][j] * m[2][j]);
            if (!(scale[j] > 1e-5f)) {
                return false;
            }
            for (int i = 0; i < 3; i++) {
                r[i][j] = m[i][j] / scale[j];
            }
        }
        for (int j = 0; j < 3; j++) {
            const int k = (j + 1) % 3;
            if (fabsf(r[0][j] * r[0][k] + r[1][j] * r[1][k] + r[2][j] * r[2][k]) > 0.01f) {
                return false;
            }
        }
        const float determinant = r[0][0] * (r[1][1] * r[2][2] - r[1][2] * r[2][1]) -
                                  r[0][1] * (r[1][0] * r[2][2] - r[1][2] * r[2][0]) +
                                  r[0][2] * (r[1][0] * r[2][1] - r[1][1] * r[2][0]);
        if (determinant < 0.0f) {
            return false;
        }
        const float trace = r[0][0] + r[1][1] + r[2][2];
        if (trace > 0.0f) {
            const float s = sqrtf(trace + 1.0f) * 2.0f;
            q[3] = 0.25f * s;
            q[0] = (r[2][1] - r[1][2]) / s;
            q[1] = (r[0][2] - r[2][0]) / s;
            q[2] = (r[1][0] - r[0][1]) / s;
        } else {
            const int i = r[0][0] >= r[1][1] && r[0][0] >= r[2][2] ? 0 : r[1][1] >= r[2][2] ? 1 : 2;
            const int j = (i + 1) % 3;
            const int k = (i + 2) % 3;
            const float square = 1.0f + r[i][i] - r[j][j] - r[k][k];
            const float s = sqrtf(square > 1e-12f ? square : 1e-12f) * 2.0f;
            q[i] = 0.25f * s;
            q[j] = (r[j][i] + r[i][j]) / s;
            q[k] = (r[k][i] + r[i][k]) / s;
            q[3] = (r[k][j] - r[j][k]) / s;
        }
        return true;
    }

    Mtx mFrom, mTo;
    float mFromScale[3], mToScale[3];
    float mFromRotation[4], mToRotation[4];
    float mAngle = 0.0f; // half of the turn, 0 if it is tiny
    bool mTurns = false;
};

} // namespace motion
} // namespace tns
