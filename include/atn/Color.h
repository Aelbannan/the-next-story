#pragma once
#ifndef ATN_COLOR_H
#define ATN_COLOR_H

#include "atn/MathUtil.h"

#include <revolution/GX.h>

namespace atn {

// sizeof 0x10. The assignment comes from the compiler: four words inside of a struct (0x8047C850).
class Color {
public:
    Color() {}
    // Copied as four single floats (0x80042108, 0x800BFB70, 0x80482E28), unlike Vector4.
    Color(const Color& other) : r(other.r), g(other.g), b(other.b), a(other.a) {}
    Color(float r_, float g_, float b_, float a_) : r(r_), g(g_), b(b_), a(a_) {}
    // From 0xAARRGGBB.
    explicit Color(unsigned int argb)  // 0x800F8014
        : r(1.0f / 255.0f * (argb >> 16 & 0xFF)), g(1.0f / 255.0f * (argb >> 8 & 0xFF)),
          b(1.0f / 255.0f * (argb & 0xFF)), a(1.0f / 255.0f * (argb >> 24)) {}

    Color(const GXColor& color)  // 0x8000DD14
        : r(color.r / 255.0f), g(color.g / 255.0f), b(color.b / 255.0f), a(color.a / 255.0f) {}

    operator GXColor() const {  // 0x804A88C8; as an argument in LayerShadow::Begin
        GXColor color;
        color.r = 255.0f * r;
        color.g = 255.0f * g;
        color.b = 255.0f * b;
        color.a = 255.0f * a;
        return color;
    }

    // Weak function in the game, name descriptive.
    void Set(float r_, float g_, float b_, float a_) {  // 0x8030B408
        r = r_;
        g = g_;
        b = b_;
        a = a_;
    }
    // From 0xAARRGGBB, inlined in MenuCommonTask::ColorTaskText.
    void Set(unsigned int argb) {
        r = 1.0f / 255.0f * (argb >> 16 & 0xFF);
        g = 1.0f / 255.0f * (argb >> 8 & 0xFF);
        b = 1.0f / 255.0f * (argb & 0xFF);
        a = 1.0f / 255.0f * (argb >> 24);
    }

    // Inlined in Em204MulueMp::Draw.
    Color operator+(const Color& other) const { return Color(r + other.r, g + other.g, b + other.b, a + other.a); }
    Color operator-(const Color& other) const { return Color(r - other.r, g - other.g, b - other.b, a - other.a); }
    Color operator*(float scale) const { return Color(r * scale, g * scale, b * scale, a * scale); }
    // 0x8009BF3C has it as paired singles, together with the conversion to GXColor.
    Color operator*(const Color& other) const { return Color(r * other.r, g * other.g, b * other.b, a * other.a); }
    // 0xAARRGGBB, each component rounded and clamped. Inlined in ColliAttrManager::PlayEff and Config::Config;
    // the names are descriptive.
    unsigned int ToArgb() const {
        unsigned int red = ToByte(r);
        unsigned int green = ToByte(g);
        unsigned int blue = ToByte(b);
        unsigned int alpha = ToByte(a);
        return alpha << 24 | red << 16 | green << 8 | blue;
    }

    // Weak at 0x801FF778, a second function with the code of ToArgb (0x800F8348): D2A_Window::Draw calls both. Its own
    // name is unknown.
    unsigned int ToArgbSecond() const {
        unsigned int red = ToByte(r);
        unsigned int green = ToByte(g);
        unsigned int blue = ToByte(b);
        unsigned int alpha = ToByte(a);
        return alpha << 24 | red << 16 | green << 8 | blue;
    }

    static unsigned int ToByte(const float& value) {
        return value >= 1.0f ? 255 : value <= 0.0f ? 0 : (unsigned int)(value * 255.0f + 0.5f);
    }

    float r;  // +0x00
    float g;  // +0x04
    float b;  // +0x08
    float a;  // +0x0C
};

// The names of these two are descriptive.
inline GXColor MakeGXColor(unsigned char r, unsigned char g, unsigned char b, unsigned char a) {
    GXColor color;
    color.r = r;
    color.g = g;
    color.b = b;
    color.a = a;
    return color;
}

// From 0xAARRGGBB.
inline GXColor ArgbToGXColor(unsigned int argb) {
    GXColor color;
    color.r = argb >> 16;
    color.g = argb >> 8;
    color.b = argb;
    color.a = argb >> 24;
    return color;
}

}  // namespace atn

#endif  // ATN_COLOR_H
