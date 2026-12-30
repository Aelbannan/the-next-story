// The size of the displays over the field (tns/hud_scale.hpp).

#include "test.hpp"

#include <tns/hud_scale.hpp>

#include <cmath>

using namespace tns::hud;

namespace {

bool isNear(float a, float b) { return std::abs(a - b) < 0.001f; }

} // namespace

void tns_tests::testHudScale() {
    CHECK(getScale() == 1.0f);
    tns::config::Config config;
    config.hudScale = 75;
    tns::config::set(config);
    CHECK(getScale() == 0.75f);
    tns::config::set(tns::config::Config());
    CHECK(getScale() == 1.0f); // exactly, so that the game draws as it did before

    CHECK(HudAnchor().mType == HudAnchor::NONE);
    CHECK(scaleAbout(30.0f, 30.0f, 1.25f) == 30.0f);
    CHECK(isNear(scaleAbout(100.0f, 20.0f, 0.5f), 60.0f));
    CHECK(isNear(scaleAbout(0.0f, 20.0f, 1.25f), -5.0f));

    // The upper right corner of the map stays
    for (float scale : {0.5f, 0.75f, 1.0f, 1.25f}) {
        const Rect rect = scaleRect({472.0f, 20.0f, 140.0f, 112.0f}, 612.0f, 20.0f, scale);
        CHECK(isNear(rect.x + rect.width, 612.0f));
        CHECK(isNear(rect.y, 20.0f));
        CHECK(isNear(rect.width, 140.0f * scale));
        CHECK(isNear(rect.height, 112.0f * scale));
    }

    // The panels of the party end above the button help, however many there are
    CHECK(getPartyMaxScale(PARTY_MAX_FRIENDS) == 1.0f);
    CHECK(getPartyMaxScale(4) > 1.25f);
    CHECK(getPartyMaxScale(PARTY_MAX_FRIENDS + 1) == 1.0f);
    CHECK(getPartyMaxScale(100) == 1.0f);
    CHECK(getPartyMaxScale(-1) == getPartyMaxScale(0));
    for (int friends = 0; friends <= PARTY_MAX_FRIENDS; friends++) {
        const float height =
            PARTY_FULL_HEIGHT - PARTY_MEMBER_HEIGHT * static_cast<float>(PARTY_MAX_FRIENDS - friends);
        CHECK(isNear(height * getPartyMaxScale(friends), PARTY_FULL_HEIGHT));
    }
}
