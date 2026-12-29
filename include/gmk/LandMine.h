#pragma once
#ifndef GMK_LANDMINE_H
#define GMK_LANDMINE_H

#include "GimmickCommon.h"
#include "atn/ColliSphere.h"
#include "atn/EfpFile.h"
#include "gs/GimmickPoint.h"

namespace gmk {

// sizeof 0x540 (allocation in LandMine::SetTask). Vtable 0x8078E0E8.
// States: 1 off, 2 waits for a player, 3 exploded and waiting to come back.
class LandMine : public GimmickCommon {
public:
    // Values of mState. Names descriptive, from Execute and ScriptTrigger.
    enum {
        STATE_INIT = 0,
        STATE_OFF = 1,
        STATE_READY = 2,
        STATE_EXPLODED = 3  // comes back after the time of the scene point
    };
    LandMine(atn::Task* parent, const gs::GimmickPoint* point)
        : GimmickCommon(parent, point->mGimmickId, point->mNo), mModel(8, 0x20), mPoint(point), mSkillId(0),
          mTriggerRadius(30.0f), mTimer(0), mHasModel(0), mColliRadius(0.001f) {
        mColli.SetAttributeFlags(atn::ColliAttribute::FLAG_PASS_CAMERA | atn::ColliAttribute::FLAG_PASS_SIGHT |
                            atn::ColliAttribute::FLAG_PASS_PLAYER | atn::ColliAttribute::FLAG_PASS_FRIEND |
                            atn::ColliAttribute::FLAG_PASS_ENEMY | atn::ColliAttribute::FLAG_PASS_CIRCLE);
        mState = STATE_INIT;
    }
    virtual ~LandMine();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void Start();
    virtual atn::Model* GetCurrentModel();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual int Damaged(GimmickDamageParam* param);
    virtual atn::Vector3 GetCenterPosition() const;
    virtual bool IsActive();

    static LandMine* SetTask(atn::Task* parent, const gs::GimmickPoint* point);  // 0x80420ADC

private:
    atn::Model mModel;               // +0xF4
    const gs::GimmickPoint* mPoint;  // +0x4C4
    atn::EfpFile mEfp;               // +0x4C8
    int mSkillId;                    // +0x4D4, skill of the explosion
    atn::EfpFile mWaitEfp;           // +0x4D8, "EFP_WAIT", plays while the mine waits
    float mTriggerRadius;            // +0x4E4
    int mTimer;                      // +0x4E8, frames since the explosion
    int mHasModel;                   // +0x4EC
    float mColliRadius;              // +0x4F0, "COLLI_RADIUS"
    atn::ColliSphere mColli;         // +0x4F4
};

}  // namespace gmk

#endif  // GMK_LANDMINE_H
