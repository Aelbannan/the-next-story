#ifndef GMK_INTERACTIONSPOT_H
#define GMK_INTERACTIONSPOT_H

#include "GimmickCommon.h"
#include "gs/GimmickPoint.h"

class CharaTask;

namespace gs {
struct InteractionPoint;
}  // namespace gs

namespace gmk {

// sizeof 0x120 (allocation in InteractionSpot::SetTask). Vtable 0x8078E5A8.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class InteractionSpot : public GimmickCommon {
public:
    InteractionSpot(atn::Task* parent, const gs::GimmickPoint* point)
        : GimmickCommon(parent, point->mGimmickId, point->mNo),
          mPoint(point),
          mMovePoint(0) {
        mState = 0;
        mLoadState = LOAD_STATE_FILE;
        for (int i = 0; i < 2; i++) {
            mChara[i] = 0;
            mLastChara[i] = 0;
        }
    }
    virtual ~InteractionSpot();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual void Start();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual bool IsActive();

    static InteractionSpot* SetTask(atn::Task* parent, const gs::GimmickPoint* point);  // 0x80428B0C

private:
    int GetNearestPoint(const CharaTask* chara) const;
    void SetCharaMotion(int index, int motionNo, float blend, int loop);  // removed by the linker, see the source
    CharaTask* FindNpc(CharaTask* exclude);      // 0x8042917C, name descriptive
    void SetState(int state);                    // 0x8042952C, name descriptive

    const gs::GimmickPoint* mPoint;         // +0xF4
    CharaTask* mChara[2];                   // +0xF8
    CharaTask* mLastChara[2];               // +0x100
    int mActionState;                       // +0x108
    int mMovePoint;                         // +0x10C
    int mStateTimer;                        // +0x110
    const gs::InteractionPoint* mInteractionPoints[2]; // +0x114
    int mPointIndex;                        // +0x11C
};

} // namespace gmk

#endif // GMK_INTERACTIONSPOT_H
