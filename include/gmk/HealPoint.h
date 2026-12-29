#pragma once
#ifndef GMK_HEALPOINT_H
#define GMK_HEALPOINT_H

#include "GimmickCommon.h"
#include "atn/ColliObject.h"
#include "atn/EfpFile.h"
#include "gs/GimmickPoint.h"

namespace db {
struct Skill;
}  // namespace db

struct SkillEffect;

namespace gmk {

// sizeof 0x568 (allocation in HealPoint::SetTask). Vtable 0x8078D650.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class HealPoint : public GimmickCommon {
public:
    // Values of mState. Names descriptive, from Execute and ScriptTrigger.
    enum { STATE_INIT = 0, STATE_OFF = 1, STATE_ON = 2 };
    HealPoint(atn::Task* parent, int id, int no)
        : GimmickCommon(parent, id, no), mModel(8, 0x20), mSkill(0), mSkillEffect(0) {
        mState = STATE_INIT;
    }
    HealPoint(atn::Task* parent, const gs::GimmickPoint* point)
        : GimmickCommon(parent, point->mGimmickId, point->mNo), mModel(8, 0x20), mSkill(0), mSkillEffect(0),
          mRestartTimer(0) {
        mState = STATE_INIT;
        mPosition = point->mPosition;
        mRotation = atn::Vector3(0.0f, point->mRotationY, 0.0f);
    }
    virtual ~HealPoint();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void Start();
    virtual atn::Model* GetCurrentModel();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual bool IsActive();

    static HealPoint* SetTask(atn::Task* parent, int id, int no);  // 0x8040EC30
    static HealPoint* SetTask(atn::Task* parent, const gs::GimmickPoint* point);  // 0x8040ED00

private:
    // Inlined in Execute and ScriptTrigger; the names are descriptive.
    void StartSkillEffect();
    void StopSkillEffect();
    void OnEndSkillEffect(SkillEffect* effect);  // 0x8040FAA4, name descriptive

    atn::Model mModel;          // +0xF4
    atn::ColliObject mColli;    // +0x4C4
    atn::EfpFile mEfp;          // +0x54C
    const db::Skill* mSkill;    // +0x558
    SkillEffect* mSkillEffect;  // +0x55C
    int mRestartTimer;          // +0x560
    unsigned char mUnk564[4];   // +0x564, never used
};

}  // namespace gmk

#endif  // GMK_HEALPOINT_H
