#pragma once

// The setting "hud_scale" for the code of the game: the displays over the field and the battle get another size
// about a point that stays, their corner of the picture or what they point at. Menus, messages, titles and fades
// have no such point (HudAnchor::NONE), so they are never touched. Everything is in units of the layouts.

#include "tns/config.hpp"

namespace tns {
namespace hud {

// The point of a layout that stays.
struct HudAnchor {
    enum Type {
        NONE,     // the layout keeps its size
        FIXED,    // mX and mY
        VARIABLE  // the position variable mVariable of the layout, which the game moves
    };
    Type mType = NONE;
    float mX = 0.0f;
    float mY = 0.0f;
    const char* mVariable = nullptr; // a literal
    float mMaxScale = 100.0f;
};

// Exactly 1 for the size of the Wii version.
inline float getScale() { return config::getHudScale(); }

// Moves `value` away from `anchor`, or closer to it.
constexpr float scaleAbout(float value, float anchor, float scale) { return anchor + (value - anchor) * scale; }

struct Rect {
    float x, y, width, height;
};

constexpr Rect scaleRect(const Rect& rect, float anchorX, float anchorY, float scale) {
    return {scaleAbout(rect.x, anchorX, scale), scaleAbout(rect.y, anchorY, scale), rect.width * scale,
            rect.height * scale};
}

// The panels of the party hang below each other from here on: the leader and up to six others. The full party just
// ends above the button help in the lower left corner, so it gets no larger, and one of six only a little.
constexpr float PARTY_X = 25.0f, PARTY_Y = 17.0f;
constexpr float PARTY_FULL_HEIGHT = 350.0f, PARTY_MEMBER_HEIGHT = 45.0f;
constexpr int PARTY_MAX_FRIENDS = 6;

constexpr float getPartyMaxScale(int friends) {
    const int count = friends < 0 ? 0 : friends > PARTY_MAX_FRIENDS ? PARTY_MAX_FRIENDS : friends;
    return PARTY_FULL_HEIGHT /
           (PARTY_FULL_HEIGHT - PARTY_MEMBER_HEIGHT * static_cast<float>(PARTY_MAX_FRIENDS - count));
}

} // namespace hud
} // namespace tns
