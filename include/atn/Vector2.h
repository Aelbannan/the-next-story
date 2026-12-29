#pragma once
#ifndef ATN_VECTOR2_H
#define ATN_VECTOR2_H

#include "atn/MathUtil.h"

#include <math.h>

namespace atn {

// sizeof 0x08.
class Vector2 {
public:
    Vector2() {}
    Vector2(float x_, float y_) : x(x_), y(y_) {}

    // Inline asm like the one of operator=, not a call of it: std::allocator<Event::Manager::SceneBackup>::construct
    // copies four of them with one node less each.
    Vector2(const Vector2& other) {
        register const float* src = &other.x;
        register float* dst = &x;
        asm {
            psq_l f1, 0(src), 0, 0
            psq_st f1, 0(dst), 0, 0
        }
    }

    // Inline asm: copies in the game use these fixed registers whatever code surrounds them.
    Vector2& operator=(const Vector2& other) {
        register const float* src = &other.x;
        register float* dst = &x;
        asm {
            psq_l f1, 0(src), 0, 0
            psq_st f1, 0(dst), 0, 0
        }
        return *this;
    }

    void Set(float x_, float y_) {
        x = x_;
        y = y_;
    }

    Vector2 operator+(const Vector2& other) const { return Vector2(x + other.x, y + other.y); }
    Vector2 operator-(const Vector2& other) const { return Vector2(x - other.x, y - other.y); }
    Vector2 operator*(float scale) const { return Vector2(x * scale, y * scale); }  // 0x80484E6C

    Vector2 operator/(float divisor) const {  // inlined in Scene::GetCoverageMap
        float scale = 1.0f / divisor;
        return Vector2(x * scale, y * scale);
    }

    // Inlined in Event::Manager::UpdateCloudMap.
    Vector2& operator+=(const Vector2& other) {
        x += other.x;
        y += other.y;
        return *this;
    }
    Vector2& operator-=(const Vector2& other) {
        x -= other.x;
        y -= other.y;
        return *this;
    }

    // The next three are inlined in GameCamera::UpdateDefault; the names are descriptive.
    float Dot(const Vector2& other) const { return x * other.x + y * other.y; }
    // Inlined in Em206EggMonster and Em309Ghoul, the name is descriptive.
    float Cross(const Vector2& other) const { return x * other.y - y * other.x; }
    float GetLength() const { return sqrt(x * x + y * y); }
    void Normalize() {
        if (0.0f != GetLength()) {
            float scale = 1.0f / GetLength();
            x *= scale;
            y *= scale;
        }
    }


    float x;  // +0x00
    float y;  // +0x04
};

}  // namespace atn

#endif  // ATN_VECTOR2_H
