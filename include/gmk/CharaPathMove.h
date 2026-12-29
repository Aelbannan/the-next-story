#pragma once
#ifndef GMK_CHARAPATHMOVE_H
#define GMK_CHARAPATHMOVE_H

#include "GimmickCommon.h"
#include "atn/NaturalCubicCurve.h"
#include "Event/CommonData.h"
#include "gmk/GmkChara.h"
#include "std/vector.h"

namespace gmk {

// sizeof 0x1A0 (allocation in CharaPathMove::SetTask). Vtable 0x8078F178.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class CharaPathMove : public GimmickCommon {
public:
    // Values of mState. Names descriptive, from Execute and ScriptTrigger.
    enum { STATE_INIT = 0, STATE_ACTIVE = 1 };
    // Character on the path, a line CHARA of the file. sizeof 0x30 (allocation in 0x8043DE34). The name is descriptive.
    struct PathChara {
        PathChara(CharaPathMove* owner)
            : mOwner(owner), mIsMoving(0), mChara(0), mUnk0C(atn::constant::VEC3_ZERO),
              mUnk18(atn::constant::VEC3_ZERO), mSpeed(0.2f), mNextPoint(0), mUpperMotionTimer(0) {}

        // Descriptive name; inlined in Query (0x8043D940).
        bool IsLoading() {
            if (mChara != 0 && mChara->IsQueriedTask()) {
                mChara->SetTaskPause(0);
                return false;
            }
            return true;
        }

        void LoadMotions(const char* motionName, const std::vector<Event::String>& upperMotions, float speed);
        void Start();
        void Update(int isPreMove);

        CharaPathMove* mOwner;  // +0x00
        int mIsMoving;          // +0x04
        GmkChara* mChara;       // +0x08
        atn::Vector3 mUnk0C;    // +0x0C, only set by the constructor
        atn::Vector3 mUnk18;    // +0x18, only set by the constructor
        float mSpeed;           // +0x24
        int mNextPoint;         // +0x28
        int mUpperMotionTimer;  // +0x2C
    };

    CharaPathMove(atn::Task* parent, int id, int no);  // 0x8043D618
    virtual ~CharaPathMove();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void Start();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual bool IsActive();
    virtual void SetMindows(atn::MindowsFolder* parent);
    virtual void SetGimmickState(int state);

    static CharaPathMove* SetTask(atn::Task* parent, int id, int no);  // 0x8043D594

private:
    void UpdateCharas(int isPreMove);  // inlined in Start and Execute, name is descriptive

    int mIsLoop;                              // +0xF4, csv PARAM
    int mNoPreMove;                           // +0xF8, csv PARAM
    int mStartInterval;                       // +0xFC, csv PARAM
    int mStartTimer;                          // +0x100
    float mMoveSpeed;                         // +0x104, 0.2
    Event::String mMotion;                    // +0x108
    std::vector<Event::String> mUpperMotion;  // +0x114
    int mNextChara;                           // +0x120
    std::vector<PathChara*> mChara;           // +0x124, the objects are deleted by the destructor
    unsigned char mUnk130[4];                 // +0x130, never used
    std::vector<atn::Vector3> mPathPoint;     // +0x134
    atn::NaturalCubicCurve mPath;             // +0x140
    unsigned char mUnk190[4];                 // +0x190, never used
    int mUpperMotionInterval;                 // +0x194
    int mShowPath;                            // +0x198, debug label "ShowPath"
    unsigned char mUnk19C[4];                 // +0x19C, never used
};

}  // namespace gmk

#endif  // GMK_CHARAPATHMOVE_H
