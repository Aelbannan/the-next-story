#pragma once
#ifndef GMK_CHICKENMANAGER_H
#define GMK_CHICKENMANAGER_H

#include "GimmickCommon.h"
#include "atn/SimpleArray.h"
#include "atn/SoundHandle.h"
#include "atn/Sphere.h"
#include "gs/GimmickPoint.h"

class CharaTask;

namespace gmk {

// sizeof 0x648 (allocation in ChickenManager::SetTask). Vtable 0x8078D500.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class ChickenManager : public GimmickCommon {
public:
    // One chicken. sizeof 0x434. Constructor 0x8040B560, destructor 0x8040B60C.
    struct Unit {
        // Values of mState, the names are descriptive.
        enum { STATE_WAIT = 1, STATE_WALK = 2, STATE_RUN = 3, STATE_FLY = 4 };

        Unit();
        ~Unit();

        void Update();                            // 0x8040B668, name descriptive: moves and calculates the model
        void PlaceRandom();                       // 0x8040BC38, name descriptive: places it at random
        void UpdateWait();                        // 0x8040BE88, name descriptive: STATE_WAIT
        void UpdateWalk();                        // 0x8040C058, name descriptive: STATE_WALK and STATE_RUN
        void UpdateFly();                         // 0x8040C610, name descriptive: STATE_FLY
        void RunAway(const CharaTask* chara);  // 0x8040CD2C, name descriptive: runs away from the character
        // The next ones are inlined, the names are descriptive.
        bool Place();
        void UpdateDirection();
        void Turn(int range);
        void StartTimer();
        void SetArea(atn::Vector3 center, float radius) {
            mArea.mCenter = center;
            mArea.mRadius = radius;
        }
        atn::Vector3 GetPosition() const { return mPosition; }
        int GetState() const { return mState; }
        float GetDistance(const atn::Vector3& position) const { return (position - mArea.mCenter).GetLength(); }

        ChickenManager* mManager;    // +0x00
        atn::Model mModel;           // +0x04
        atn::Vector3 mPosition;      // +0x3D4
        atn::Vector3 mRotation;      // +0x3E0
        atn::Vector3 mDirection;     // +0x3EC
        atn::Vector3 mPrevPosition;  // +0x3F8, position before the last step
        atn::Sphere mArea;           // +0x404, it stays in here
        float mSpeed;                // +0x414
        int mFrameCount;             // +0x418, meant as the number of the frame, stays 0
        int mTimer;                  // +0x41C, frames until it does something else
        int mTurn;                   // +0x420, 1: to the right
        int mState;                  // +0x424, STATE_ value
        int mTryNum;                 // +0x428, how often it is placed again when it is too near to another one, 3
        int mNearTime;               // +0x42C, frames that a character was near
        bool mMotionStarted;         // +0x430
        bool mIsPlaced;              // +0x431
        unsigned char mUnk432[2];    // +0x432, never used
    };

    ChickenManager(atn::Task* parent, const gs::GimmickPoint* point);  // 0x8040D244
    virtual ~ChickenManager();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual void ParseFile();

    static ChickenManager* SetTask(atn::Task* parent, const gs::GimmickPoint* point);  // 0x8040D1D0

    // Inlined in UpdateWalk, UpdateFly and Query: the first chicken near the position. The names are descriptive.
    Unit* FindNear(const Unit* unit);

    void Reset() {  // inlined in Execute, the name is descriptive
        for (int i = 0; i < mUnitNum; i++) {
            mUnits[i].PlaceRandom();
        }
    }

private:
    // Values of mState2, the names are descriptive.
    enum { STATE_ACTIVE = 0, STATE_FAR = 1, STATE_RESET = 2 };

    void PlaySE(const char* name);  // inlined in Execute, the name is descriptive

    bool mModelRequested;            // +0xF4, are the models requested
    char mModelName[256];            // +0xF5
    char mMotionName[4][256];        // +0x1F5
    int mMotionNo[4];                // +0x5F8
    atn::SimpleArray<Unit> mUnits;   // +0x608
    int mUnitNum;                    // +0x610
    atn::Vector3 mNearPosition;      // +0x614, position of the unit that FindNear looks at
    atn::Sphere mArea;               // +0x620
    const gs::GimmickPoint* mPoint;  // +0x630
    int mState2;                     // +0x634, STATE_ value
    atn::SoundHandle mSound;         // +0x638
    float mSoundDistance;            // +0x63C
    int mRunSoundOn;                 // +0x640, does the sound of the running chickens play
    int mRunSoundTimer;              // +0x644, frames until it stops
};

}  // namespace gmk

#endif  // GMK_CHICKENMANAGER_H
