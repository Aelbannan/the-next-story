// The parts of the co-op mode that need no game (tns/coop.hpp), and the views of the halves of the screen.

#include "test.hpp"

#include <tns/coop.hpp>
#include <tns/hud_scale.hpp>

#include <cmath>
#include <initializer_list>

using namespace tns;
using config::Coop;
using config::CoopDevice;

namespace {

constexpr float WIDE = 16.0f / 9.0f;

bool isNear(float a, float b) { return std::abs(a - b) < 0.001f; }

bool isArea(const coop::Area& area, float x, float y, float width, float height) {
    return area.x == x && area.y == y && area.width == width && area.height == height;
}

void testAreas() {
    CHECK(isArea(coop::getArea(Coop::Off, 0), 0.0f, 0.0f, 1.0f, 1.0f));
    CHECK(isArea(coop::getArea(Coop::LeftRight, 0), 0.0f, 0.0f, 0.5f, 1.0f));
    CHECK(isArea(coop::getArea(Coop::LeftRight, 1), 0.5f, 0.0f, 0.5f, 1.0f));
    CHECK(isArea(coop::getArea(Coop::TopBottom, 0), 0.0f, 0.0f, 1.0f, 0.5f));
    CHECK(isArea(coop::getArea(Coop::TopBottom, 1), 0.0f, 0.5f, 1.0f, 0.5f));
}

void testViews() {
    CHECK(isNear(config::getHalfAspect(WIDE, Coop::Off), WIDE));
    CHECK(isNear(config::getHalfAspect(WIDE, Coop::LeftRight), 8.0f / 9.0f));
    CHECK(isNear(config::getHalfAspect(WIDE, Coop::TopBottom), 32.0f / 9.0f));

    // A half shows at least what the Wii version does, and more in one direction: nothing is stretched
    for (const float aspect : {4.0f / 3.0f, 16.0f / 10.0f, WIDE, 21.0f / 9.0f, 32.0f / 9.0f}) {
        for (const Coop split : {Coop::Off, Coop::LeftRight, Coop::TopBottom}) {
            const float half = config::getHalfAspect(aspect, split);
            const config::ViewExtent extent = config::getViewExtentOf(half);
            CHECK(extent.x >= 1.0f && extent.y >= 1.0f);
            CHECK(extent.x == 1.0f || extent.y == 1.0f);
            CHECK(std::abs(WIDE * extent.x / extent.y / half - 1.0f) < 0.006f);
        }
    }
    const config::ViewExtent side = config::getViewExtentOf(config::getHalfAspect(WIDE, Coop::LeftRight));
    CHECK(isNear(side.x, 1.0f) && isNear(side.y, 2.0f));
    const config::ViewExtent top = config::getViewExtentOf(config::getHalfAspect(WIDE, Coop::TopBottom));
    CHECK(isNear(top.x, 2.0f) && isNear(top.y, 1.0f));
}

void testHudEdges() {
    CHECK(config::getSplit() == Coop::Off);
    CHECK(hud::getEdgeOffset(25.0f, 17.0f).x == 0.0f && hud::getEdgeOffset(25.0f, 17.0f).y == 0.0f);

    // The corners go to the edges of the taller or wider half, what is in the middle stays
    CHECK(isNear(hud::getEdgeOffset(17.0f, hud::HALF_HEIGHT, 2.0f), -224.0f));
    CHECK(isNear(hud::getEdgeOffset(358.0f, hud::HALF_HEIGHT, 2.0f), 224.0f));
    CHECK(isNear(hud::getEdgeOffset(613.0f, hud::HALF_WIDTH, 2.0f), 320.0f));
    CHECK(hud::getEdgeOffset(320.0f, hud::HALF_WIDTH, 2.0f) == 0.0f);
    CHECK(hud::getEdgeOffset(25.0f, hud::HALF_WIDTH, 1.0f) == 0.0f);
}

void testCycling() {
    const auto everybody = [](int) { return true; };
    const auto nobody = [](int) { return false; };

    CHECK(coop::findNextMember(4, 1, 0, everybody) == 2);
    CHECK(coop::findNextMember(4, 3, 0, everybody) == 1); // around, over the other player
    CHECK(coop::findNextMember(4, 0, 1, everybody) == 2);
    CHECK(coop::findNextMember(4, 3, -1, everybody) == 0);
    CHECK(coop::findNextMember(4, -1, 0, everybody) == 1); // to begin with
    CHECK(coop::findNextMember(4, 1, 0, [](int i) { return i != 2; }) == 3); // knocked out

    // Nobody else is left
    CHECK(coop::findNextMember(2, 1, 0, everybody) == 1);
    CHECK(coop::findNextMember(4, 2, 0, nobody) == 2);
    CHECK(coop::findNextMember(1, -1, 0, everybody) == -1);
    CHECK(coop::findNextMember(4, -1, 0, nobody) == -1);
    CHECK(coop::findNextMember(0, -1, -1, everybody) == -1);

    // However the two of them press it, they never have the same one
    int members[2] = {0, 1};
    for (int i = 0; i < 100; i++) {
        const int player = (i * 7 / 3) % 2;
        const int before = members[player];
        members[player] = coop::findNextMember(5, before, members[1 - player], everybody);
        CHECK(members[0] != members[1]);
        CHECK(members[player] != before);
    }
    // Once around the party without the other one
    int member = 1;
    for (int i = 0; i < 4; i++) {
        member = coop::findNextMember(5, member, 0, everybody);
        CHECK(member == (i + 1) % 4 + 1);
    }
}

void testLeash() {
    coop::Leash leash;
    for (int i = 0; i < 1000; i++) {
        CHECK(!leash.update(coop::Leash::LIMIT));
    }
    CHECK(leash.update(coop::Leash::FAR_LIMIT + 1.0f));
    for (int i = 0; i < coop::Leash::PATIENCE - 1; i++) {
        CHECK(!leash.update(coop::Leash::LIMIT + 1.0f));
    }
    CHECK(!leash.update(0.0f)); // they came back in time
    for (int i = 0; i < coop::Leash::PATIENCE - 1; i++) {
        CHECK(!leash.update(coop::Leash::LIMIT + 1.0f));
    }
    CHECK(leash.update(coop::Leash::LIMIT + 1.0f));
    CHECK(!leash.update(coop::Leash::LIMIT + 1.0f));
}

void testDevices() {
    const auto areDevices = [](CoopDevice player1, CoopDevice player2, int gamepads, CoopDevice first,
                               CoopDevice second) {
        config::Config config;
        config.coopPlayer1 = player1;
        config.coopPlayer2 = player2;
        const config::CoopDevices devices = config::getCoopDevices(config, gamepads);
        return devices.first == first && devices.second == second;
    };
    using D = CoopDevice;
    CHECK(areDevices(D::Auto, D::Auto, 0, D::Keyboard, D::Gamepad1));
    CHECK(areDevices(D::Auto, D::Auto, 1, D::Keyboard, D::Gamepad1));
    CHECK(areDevices(D::Auto, D::Auto, 2, D::Gamepad1, D::Gamepad2));
    CHECK(areDevices(D::Gamepad1, D::Auto, 1, D::Gamepad1, D::Keyboard));
    CHECK(areDevices(D::Auto, D::Keyboard, 1, D::Gamepad1, D::Keyboard));
    CHECK(areDevices(D::Auto, D::Gamepad1, 2, D::Gamepad2, D::Gamepad1));
    CHECK(areDevices(D::Gamepad2, D::Gamepad1, 2, D::Gamepad2, D::Gamepad1));

    // Never the same one for both
    for (int gamepads = 0; gamepads <= 2; gamepads++) {
        for (int i = 0; i < 16; i++) {
            config::Config config;
            config.coopPlayer1 = static_cast<D>(i / 4);
            config.coopPlayer2 = static_cast<D>(i % 4);
            const config::CoopDevices devices = config::getCoopDevices(config, gamepads);
            CHECK(devices.first != devices.second);
            CHECK(devices.first != D::Auto && devices.second != D::Auto);
        }
    }
}

} // namespace

void tns_tests::testCoop() {
    testAreas();
    testViews();
    testHudEdges();
    testCycling();
    testLeash();
    testDevices();
}
