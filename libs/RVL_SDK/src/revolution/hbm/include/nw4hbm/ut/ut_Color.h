#ifndef NW4HBM_UT_COLOR_H
#define NW4HBM_UT_COLOR_H
#include <nw4hbm/types_nw4hbm.h>

#include <revolution/GX.h>

namespace nw4hbm {
namespace ut {

struct Color : public GXColor {
public:
    Color() {
        *this = WHITE;
    }
    Color(u32 color) {
        *this = color;
    }
    Color(int red, int green, int blue, int alpha) {
        Set(red, green, blue, alpha);
    }
    Color(const GXColor& rColor) {
        *this = rColor;
    }

    ~Color() {}

    void Set(int red, int green, int blue, int alpha) {
        r = red;
        g = green;
        b = blue;
        a = alpha;
    }

    Color& operator=(u32 color) {
        // The most significant byte is red, whatever the byte order of the host
        r = static_cast<u8>(color >> 24);
        g = static_cast<u8>(color >> 16);
        b = static_cast<u8>(color >> 8);
        a = static_cast<u8>(color);
        return *this;
    }
    Color& operator=(const GXColor& rColor) {
        r = rColor.r;
        g = rColor.g;
        b = rColor.b;
        a = rColor.a;
        return *this;
    }

    Color operator|(u32 color) const {
        return Color(ToU32() | color);
    }
    Color operator&(u32 color) const {
        return Color(ToU32() & color);
    }

    u32 ToU32() const {
        return static_cast<u32>(r) << 24 | static_cast<u32>(g) << 16 |
               static_cast<u32>(b) << 8 | static_cast<u32>(a);
    }

    operator u32() const {
        return ToU32();
    }

    // clang-format off
    static const u32 RED   = 0xFF0000FF;
    static const u32 GREEN = 0x00FF00FF;
    static const u32 BLUE  = 0x0000FFFF;

    static const u32 CYAN    = 0x00FFFFFF;
    static const u32 MAGENTA = 0xFF00FFFF;
    static const u32 YELLOW  = 0xFFFF00FF;

    static const u32 BLACK = 0x000000FF;
    static const u32 GRAY  = 0x808080FF;
    static const u32 WHITE = 0xFFFFFFFF;

    static const u32 ELEMENT_MIN = 0x00000000;
    static const u32 ELEMENT_MAX = 0xFFFFFFFF;
    // clang-format on
};

} // namespace ut
} // namespace nw4hbm

#endif
