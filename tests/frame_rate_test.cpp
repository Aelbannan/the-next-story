// The setting "frame_rate": its names, the arithmetic of tns/frame_rate.hpp, and that of tns/motion_math.hpp.

#include "test.hpp"

#include <tns/config.hpp>
#include <tns/frame_rate.hpp>
#include <tns/motion_math.hpp>

#include <cmath>
#include <string>

using namespace tns::config;
using namespace tns::motion;
using tns::frame_rate::getLastStep;
using tns::frame_rate::isJump;
using tns::frame_rate::PicturePace;
using tns::frame_rate::PicturePlan;
using tns::frame_rate::UPDATE_PERIOD;
using Rate = tns::config::FrameRate;

namespace {

bool isNear(float a, float b, float allowed = 1e-4f) { return std::fabs(a - b) <= allowed; }

void testNames() {
    const struct {
        const char* text;
        Applied applied;
        Rate value;
    } NAMES[] = {
        {"vanilla", Applied::Yes, Rate::Vanilla}, {"30", Applied::Yes, Rate::Vanilla},
        {"60", Applied::Yes, Rate::Sixty},        {"Sixty", Applied::Yes, Rate::Sixty},
        {"uncapped", Applied::Yes, Rate::Uncapped}, {"UNCAPPED", Applied::Yes, Rate::Uncapped},
        {"120", Applied::BadValue, Rate::Vanilla}, {"", Applied::BadValue, Rate::Vanilla},
    };
    for (const auto& name : NAMES) {
        Config config;
        CHECK(applySetting(config, "frame_rate", name.text) == name.applied);
        CHECK(config.frameRate == name.value);
        Config again;
        Warnings warnings;
        applyIni(again, toIni(config), warnings);
        CHECK(warnings.empty() && again.frameRate == name.value);
    }

    const char* const argv[] = {"TheNextStory", "--frame-rate", "60", "--recording-height=720",
                                "--recording-quality", "high"};
    Warnings warnings;
    const auto lookUp = [](const char* name) {
        return std::string(name) == "TNS_FRAME_RATE" ? std::string("uncapped") : std::string();
    };
    CHECK(load("", {}, lookUp, warnings).frameRate == Rate::Uncapped);
    const Config config = load("", parseCommandLine(6, argv), lookUp, warnings); // which wins
    CHECK(config.frameRate == Rate::Sixty);
    CHECK(config.recordingHeight == 720 && config.recordingQuality == RecordingQuality::High);
    CHECK(warnings.empty());

    Config other;
    CHECK(applySetting(other, "recording_height", "1000") == Applied::BadValue);
    CHECK(applySetting(other, "recording_height", "tall") == Applied::BadValue);
    CHECK(other.recordingHeight == 1080);

    CHECK(getFrameRate() == Rate::Vanilla);
    set(config);
    CHECK(getFrameRate() == Rate::Sixty);
    CHECK(!isVanilla());
    resetToVanilla();
    CHECK(getFrameRate() == Rate::Vanilla);
    CHECK(isVanilla());
}

// Returns after how many updates of `period` the pace gives up, or -1.
int runPace(PicturePace& pace, double& now, double period, int updates) {
    for (int i = 0; i < updates; i++) {
        now += period;
        if (!pace.update(now)) {
            return i;
        }
    }
    return -1;
}

void testPace() {
    PicturePace pace;
    double now = 100.0;
    pace.update(now);
    CHECK(runPace(pace, now, UPDATE_PERIOD, 5000) == -1);
    // Loading once is no reason to give up
    CHECK(runPace(pace, now, 2.0, 1) == -1);
    CHECK(runPace(pace, now, UPDATE_PERIOD, 200) == -1);
    // The clock of the retraces is not exact
    CHECK(runPace(pace, now, UPDATE_PERIOD * 1.03, 5000) == -1);
    // A slow PC is noticed within seconds, and each rest is longer than the one before
    int last = 0;
    for (int i = 0; i < 4; i++) {
        CHECK(runPace(pace, now, UPDATE_PERIOD * 1.3, 200) >= 0);
        int rest = 1;
        while (!pace.update(now += UPDATE_PERIOD)) {
            rest++;
        }
        CHECK(rest >= PicturePace::SHORTEST_REST && rest > last && rest <= PicturePace::LONGEST_REST);
        last = rest;
    }
    // A clock that goes back does no harm
    PicturePace other;
    CHECK(other.update(5.0) && other.update(1.0));
}

// Pictures that take `cost` seconds are in order, and done before the update itself has to follow. If they take too
// long for that, trying it again may make `late` of 200 updates late.
void testPlan(double cost, int wantedMin, int wantedMax, int late = 0) {
    PicturePlan plan;
    int lateUpdates = 0;
    double now = 10.0;
    for (int i = 0; i < 300; i++) {
        const double finalTime = now + UPDATE_PERIOD;
        plan.begin(finalTime);
        float last = 0.0f;
        float rate;
        int pictures = 0;
        while (plan.next(now, rate)) {
            CHECK(rate >= last && rate >= 0.0f && rate <= PicturePlan::LAST_RATE);
            now += cost;
            plan.finish(now);
            // Where things are when it is shown
            if (i > 100 && late == 0) {
                const double exact = 1.0 - (finalTime - now) / UPDATE_PERIOD;
                CHECK(std::abs(rate - exact) < 0.05);
            }
            last = rate;
            pictures++;
        }
        if (i > 100) {
            lateUpdates += now + cost > finalTime + 0.001;
            CHECK(pictures >= wantedMin && pictures <= wantedMax);
        }
        now = finalTime;
    }
    CHECK(lateUpdates <= late);
}

void testJump() {
    CHECK(!isJump(1.0f, 0.0f, 2.0f));
    CHECK(isJump(3.0f, 0.0f, 2.0f));
    CHECK(!isJump(30.0f, 28.0f, 2.0f)); // just fast
    CHECK(isJump(300.0f, 28.0f, 2.0f));

    // Two cuts in a row, the second one shorter: both are cuts
    float last = getLastStep(1.0f, 0.0f, 15.0f);
    CHECK(last == 1.0f);
    for (const float step : {400.0f, 300.0f, 400.0f}) {
        CHECK(isJump(step, last, 15.0f));
        last = getLastStep(step, last, 15.0f);
        CHECK(last == 15.0f);
    }
    // A flight that is fast at once is only a jump at first
    last = getLastStep(0.0f, 0.0f, 15.0f);
    CHECK(isJump(32.0f, last, 15.0f));
    last = getLastStep(32.0f, last, 15.0f);
    for (const float step : {40.0f, 60.0f, 50.0f, 20.0f, 5.0f}) {
        CHECK(!isJump(step, last, 15.0f));
        last = getLastStep(step, last, 15.0f);
    }
    // What gets faster by and by stays a movement
    last = 0.0f;
    for (const float step : {10.0f, 40.0f, 130.0f, 400.0f}) {
        CHECK(!isJump(step, last, 15.0f));
        last = getLastStep(step, last, 15.0f);
        CHECK(last == step);
    }
}

void rotationY(float angle, float scale, float x, Mtx& out) {
    const Mtx m = {{std::cos(angle) * scale, 0.0f, std::sin(angle) * scale, x},
                   {0.0f, scale, 0.0f, 2.0f},
                   {-std::sin(angle) * scale, 0.0f, std::cos(angle) * scale, 3.0f}};
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 4; j++) {
            out[i][j] = m[i][j];
        }
    }
}

bool isNear(const Mtx& a, const Mtx& b) {
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 4; j++) {
            if (!isNear(a[i][j], b[i][j], 1e-3f)) {
                return false;
            }
        }
    }
    return true;
}

void testMath() {
    CHECK(isNear(lerp(2.0f, 4.0f, 0.5f), 3.0f));
    CHECK(isNear(lerpAngle(3.0f, -3.0f, 0.5f), 3.14159f)); // over the seam, not through 0
    CHECK(isNear(lerpAngle(0.0f, 1.0f, 0.25f), 0.25f));
    CHECK(lerpColor(0x00FF8000u, 0xFF0080FFu, 0.0f) == 0x00FF8000u);
    CHECK(lerpColor(0x00FF8000u, 0xFF0080FFu, 1.0f) == 0xFF0080FFu);
    CHECK(lerpColor(0x00000000u, 0xFF000064u, 0.5f) == 0x80000032u);

    Mtx a, b, middle, wanted, inverse, product;
    rotationY(0.2f, 1.5f, 0.0f, a);
    rotationY(1.8f, 1.5f, 10.0f, b);
    MatrixPath path;
    path.set(a, b);
    path.get(0.0f, middle);
    CHECK(isNear(middle, a));
    path.get(1.0f, middle);
    CHECK(isNear(middle, b));
    path.get(0.5f, middle);
    rotationY(1.0f, 1.5f, 5.0f, wanted); // keeps its size
    CHECK(isNear(middle, wanted));
    rotationY(3.0f, 1.0f, 0.0f, a);
    rotationY(-3.0f, 1.0f, 0.0f, b);
    path.set(a, b);
    path.get(0.5f, middle);
    rotationY(3.14159265f, 1.0f, 0.0f, wanted);
    CHECK(isNear(middle, wanted));
    CHECK(isNear(getDistance(a, b), 0.0f));

    // Mirrored and flat ones go straight, without a NaN
    const Mtx mirrored = {{-1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}};
    const Mtx flat = {{0, 0, 0, 4}, {0, 0, 0, 0}, {0, 0, 0, 0}};
    path.set(mirrored, mirrored);
    path.get(0.5f, middle);
    CHECK(isNear(middle, mirrored));
    path.set(mirrored, flat);
    path.get(0.5f, middle);
    CHECK(isNear(middle[0][0], -0.5f) && isNear(middle[0][3], 2.0f));
    CHECK(!invert(flat, inverse));

    rotationY(0.7f, 2.0f, 5.0f, a);
    CHECK(invert(a, inverse));
    concat(a, inverse, product);
    const Mtx identity = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}};
    CHECK(isNear(product, identity));
    concat(a, inverse, a); // onto itself
    CHECK(isNear(a, identity));
}

} // namespace

void tns_tests::testFrameRate() {
    testNames();
    testPace();
    testPlan(0.002, 12, 17);
    testPlan(0.007, 2, 4);
    testPlan(0.016, 0, 2);
    testPlan(0.020, 0, 1, 20);
    testPlan(0.030, 0, 1, 10);
    testJump();
    testMath();
}
