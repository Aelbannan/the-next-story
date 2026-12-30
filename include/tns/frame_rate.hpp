#pragma once

// The setting "frame_rate": more pictures than the 30 a second of the Wii version, with the speed of the Wii version.
//
// The game counts in frames everywhere, so it still makes exactly 30 updates a second, which stay for two retraces of
// the display each. With Sixty and Uncapped atn::RenderManager::Render draws the last update more than once: first
// with everything on its way there from the update before (atn/PictureMotion.h), then as it is, with the picture and
// all side effects of the Wii version. The game never notices. What it shows comes up to one retrace (17 ms) later.
//
//   Sixty     one picture halfway, on the retrace that repeats the last picture otherwise
//   Uncapped  as many as there is time for, each where things are at the moment it is shown. With vsync the screen
//             is the limit.
//
// A PC that is too slow for more pictures would slow the game down, though it may be fast enough for one of each
// update. PicturePace notices that and goes back to 30 for a while.
//
// The first part of this file is only arithmetic, for the unit test too.

#include "tns/config.hpp"
#include "tns/retrace.hpp"

namespace tns {
namespace frame_rate {

constexpr double UPDATE_PERIOD = 2.0 * RETRACE_PERIOD / 1e9; // in seconds

// Decides whether there is time to draw updates more than once. As in MonadoPC.
class PicturePace {
public:
    static constexpr double LIMIT = 1.07 * UPDATE_PERIOD;
    static constexpr int SHORTEST_REST = 60; // updates
    static constexpr int LONGEST_REST = 1920;
    static constexpr int GOOD_UPDATES = 600;

    // Once per update, with the time in seconds.
    bool update(double now) {
        double elapsed = now - mLast;
        mLast = now;
        if (mRest > 0) {
            mRest--;
            mAverage = UPDATE_PERIOD;
            mGood = 0;
            return mRest == 0;
        }
        // A single long one, like for loading, is not enough
        elapsed = elapsed < 0.0 ? 0.0 : elapsed > 2.0 * UPDATE_PERIOD ? 2.0 * UPDATE_PERIOD : elapsed;
        mAverage += 0.03 * (elapsed - mAverage);
        if (mAverage > LIMIT) {
            mRest = mNextRest;
            // Each try that fails is seen, so they become rare
            mNextRest = 2 * mNextRest < LONGEST_REST ? 2 * mNextRest : LONGEST_REST;
            return false;
        }
        if (++mGood >= GOOD_UPDATES) {
            mNextRest = SHORTEST_REST;
        }
        return true;
    }

    void reset() { *this = PicturePace(); }

private:
    double mLast = 0.0;
    double mAverage = UPDATE_PERIOD;
    int mRest = 0; // updates left that are drawn once
    int mNextRest = SHORTEST_REST;
    int mGood = 0;
};

// Places the pictures of Uncapped between two updates. All times in seconds.
class PicturePlan {
public:
    static constexpr float LAST_RATE = 0.97f; // later ones look like the update itself

    // The update itself is shown at `finalTime`, the one before was a period earlier.
    void begin(double finalTime) {
        if (mPictures == 0) {
            mCost *= 0.99; // tries again some time
        }
        mFinalTime = finalTime;
        mRate = 0.0f;
        mPictures = 0;
    }

    // Whether a picture that is begun now is done early enough for the update itself to follow in time, and how far
    // from the last update (0) to this one (1) it is.
    bool next(double now, float& rate) {
        const double shown = now + mCost;
        if (shown + mCost > mFinalTime) {
            return false;
        }
        const double wanted = 1.0 - (mFinalTime - shown) / UPDATE_PERIOD;
        if (wanted > LAST_RATE) {
            return false;
        }
        if (wanted > mRate) { // never back
            mRate = static_cast<float>(wanted);
        }
        rate = mRate;
        mStart = now;
        return true;
    }

    // The picture is shown.
    void finish(double now) {
        double cost = now - mStart;
        cost = cost < MIN_COST ? MIN_COST : cost > UPDATE_PERIOD ? UPDATE_PERIOD : cost;
        // One that leaves no time for the update itself slows the game down, so the next try has to wait
        mCost += (now + cost > mFinalTime ? 0.5 : 0.1) * (cost - mCost);
        mPictures++;
    }

private:
    static constexpr double MIN_COST = 0.0005;

    double mFinalTime = 0.0;
    double mStart = 0.0;
    double mCost = 0.004; // of a picture until it is shown, on average
    float mRate = 0.0f;
    int mPictures = 1;
};

// Whether something is elsewhere now, and not on its way there: `step` is how far it came with an update, `last` how
// far with the one before. Something fast has a large step every time.
constexpr bool isJump(float step, float last, float allowed) { return step > allowed + 3.0f * last; }

// What counts as `last` with the next update. Not all of a jump, or a second one would pass for a movement. But not
// nothing either: the camera of the menu flies from page to page, and that begins like a jump.
constexpr float getLastStep(float step, float last, float allowed) {
    return isJump(step, last, allowed) ? allowed : step;
}

// --- For the game's thread. Of the display: vi_aurora.cpp and vi_headless.cpp. ---

// Once per update, before it is drawn. False if it is to be drawn once, as on the Wii.
bool beginUpdate();
// Whether there is time for another picture before the update itself. Gives its place between the updates.
bool nextPicture(float& rate);
// Shows what is drawn so far, like GXCopyDisp, but without the queue of atn::GraphicsDevice.
void showPicture(void* frameBuffer);

// Whether the picture that is being drawn is one of the additional ones. What changes something for the next picture
// must not do it then.
inline bool gIsBetween = false;
inline bool isBetween() { return gIsBetween; }

} // namespace frame_rate
} // namespace tns
