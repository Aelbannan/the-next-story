#include <string.h>

#include "Config.h"
#include "atn/Csv.h"
#include "atn/File.h"
#include "atn/Loader.h"
#include "atn/MatrixUtil.h"
#include "atn/StringUtil.h"

// Reads /boot/chase_param.csv into Config. The file name is descriptive.
void LoadChaseParam() {
    int size = 0;
    char* data = atn::Loader::sInstance->ReadFile("/boot/chase_param.csv", &size, 0x20);
    atn::Csv csv(data, size);
    while (csv.NextLine()) {
        const char* name = csv.GetNextCell();
        if (strcmp(name, "visSearchDistance") == 0) {
            Config::Order()->GetChase().mVisSearchDistance = atn::atof(csv.GetNextCell());
        } else if (strcmp(name, "visChaseDistance") == 0) {
            Config::Order()->GetChase().mVisChaseDistance = atn::atof(csv.GetNextCell());
        } else if (strcmp(name, "visAngle") == 0) {
            Config::Order()->GetChase().mVisAngle = atn::math::DegreeToRadian(atn::atof(csv.GetNextCell()));
        }
        if (strcmp(name, "hearWalk") == 0) {
            Config::Order()->GetChase().mHearWalk = atn::atof(csv.GetNextCell());
        }
        if (strcmp(name, "hearRun") == 0) {
            Config::Order()->GetChase().mHearRun = atn::atof(csv.GetNextCell());
        } else if (strcmp(name, "catchDistance") == 0) {
            Config::Order()->GetChase().mCatchDistance = atn::atof(csv.GetNextCell());
        } else if (strcmp(name, "scanRate") == 0) {
            Config::Order()->GetChase().mScanRate = atn::math::DegreeToRadian(atn::atof(csv.GetNextCell()));
        } else if (strcmp(name, "walkSpeed") == 0) {
            Config::Order()->GetChase().mWalkSpeed = atn::atof(csv.GetNextCell());
        } else if (strcmp(name, "runSpeed") == 0) {
            Config::Order()->GetChase().mRunSpeed = atn::atof(csv.GetNextCell());
        } else if (strcmp(name, "lostSpeed") == 0) {
            Config::Order()->GetChase().mLostSpeed = atn::atof(csv.GetNextCell());
        } else if (strcmp(name, "returnSpeed") == 0) {
            Config::Order()->GetChase().mReturnSpeed = atn::atof(csv.GetNextCell());
        } else if (strcmp(name, "chaseDelay") == 0) {
            Config::Order()->GetChase().mChaseDelay = atn::atoi(csv.GetNextCell());
        } else if (strcmp(name, "loseTime") == 0) {
            Config::Order()->GetChase().mLoseTime = atn::atoi(csv.GetNextCell());
        } else if (strcmp(name, "findTime") == 0) {
            Config::Order()->GetChase().mFindTime = atn::atoi(csv.GetNextCell());
        } else if (strcmp(name, "waitTime") == 0) {
            Config::Order()->GetChase().mWaitTime = atn::atoi(csv.GetNextCell());
        } else if (strcmp(name, "catchDelay") == 0) {
            Config::Order()->GetChase().mCatchDelay = atn::atoi(csv.GetNextCell());
        } else if (strcmp(name, "catchDamage") == 0) {
            Config::Order()->GetChase().mCatchDamage = atn::atof(csv.GetNextCell());
        } else if (strcmp(name, "releaseSwingCount") == 0) {
            Config::Order()->GetChase().mReleaseSwingCount = atn::atoi(csv.GetNextCell());
        } else if (strcmp(name, "capturedTime") == 0) {
            Config::Order()->GetChase().mCapturedTime = atn::atoi(csv.GetNextCell());
        } else if (strcmp(name, "chWalkSpeed") == 0) {
            Config::Order()->GetChaseNpc().walkSpeed = atn::atof(csv.GetNextCell());
        } else if (strcmp(name, "chMinSpeed") == 0) {
            Config::Order()->GetChaseNpc().minSpeed = atn::atof(csv.GetNextCell());
        } else if (strcmp(name, "chMaxSpeed") == 0) {
            Config::Order()->GetChaseNpc().maxSpeed = atn::atof(csv.GetNextCell());
        } else if (strcmp(name, "chRunToWalkFrames") == 0) {
            Config::Order()->GetChaseNpc().runToWalkFrames = atn::atoi(csv.GetNextCell());
        } else if (strcmp(name, "chRunToWalkDistance") == 0) {
            Config::Order()->GetChaseNpc().runToWalkDistance = atn::atof(csv.GetNextCell());
        } else if (strcmp(name, "chSeeRunDistance") == 0) {
            Config::Order()->GetChaseNpc().seeRunDistance = atn::atof(csv.GetNextCell());
        } else if (strcmp(name, "chMinRunDistance") == 0) {
            Config::Order()->GetChaseNpc().minRunDistance = atn::atof(csv.GetNextCell());
        } else if (strcmp(name, "chRunStopDistance") == 0) {
            Config::Order()->GetChaseNpc().runStopDistance = atn::atof(csv.GetNextCell());
        } else if (strcmp(name, "chCatchDistance") == 0) {
            Config::Order()->GetChaseNpc().catchDistance = atn::atof(csv.GetNextCell());
        } else if (strcmp(name, "chCatchRest") == 0) {
            Config::Order()->GetChaseNpc().catchRest = atn::atoi(csv.GetNextCell());
        } else if (strcmp(name, "chAcceleration") == 0) {
            Config::Order()->GetChaseNpc().acceleration = atn::atof(csv.GetNextCell());
        } else if (strcmp(name, "chDeceleration") == 0) {
            Config::Order()->GetChaseNpc().deceleration = atn::atof(csv.GetNextCell());
        } else if (strcmp(name, "chDecelerationFrames") == 0) {
            Config::Order()->GetChaseNpc().decelerationFrames = atn::atoi(csv.GetNextCell());
        } else if (strcmp(name, "chRunnerHit") == 0) {
            Config::Order()->GetChaseNpc().runnerHit = atn::atoi(csv.GetNextCell());
        } else if (strcmp(name, "chPlayerHit") == 0) {
            Config::Order()->GetChaseNpc().playerHit = atn::atoi(csv.GetNextCell());
        }
    }
    atn::FileFreeBuffer(data, false);
}
