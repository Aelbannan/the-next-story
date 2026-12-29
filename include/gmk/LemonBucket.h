#pragma once
#ifndef GMK_LEMONBUCKET_H
#define GMK_LEMONBUCKET_H

#include "GimmickCommon.h"
#include "atn/SimpleArray.h"
#include "gmk/ModelAnimeRow.h"
#include "gs/GimmickPoint.h"

namespace gmk {

class Lemon;

// sizeof 0x8D8 (allocation in LemonBucket::SetTask). Vtable 0x8078EC08.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class LemonBucket : public GimmickCommon {
public:
    // Values of mState. Names descriptive, from Execute and ScriptTrigger.
    enum {
        STATE_INIT = 0,             // Execute calls Start
        STATE_FULL = 1,
        STATE_SCATTER_REQUEST = 2,
        STATE_SCATTER = 3,
        STATE_EMPTY = 4,
        STATE_REMOVED = 5           // not drawn
    };
    LemonBucket(atn::Task* parent, const gs::GimmickPoint* point);  // 0x8042F860
    virtual ~LemonBucket();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void ParseFileAfterLoad();
    virtual void Start();
    virtual atn::Model* GetCurrentModel();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual bool CanOperate(const atn::Vector3& position, const atn::Vector3& direction, int isDisabled);
    virtual void Operate(CharaTask* chara);
    virtual bool IsActive();
    virtual void SetMindows(atn::MindowsFolder* folder);
    virtual void SetGimmickState(int state);

    static LemonBucket* SetTask(atn::Task* parent, const gs::GimmickPoint* point);  // 0x8042F7EC

private:
    void ScatterLemons();  // 0x8042FDBC, name descriptive: throws mLemons, once
    void UpdateAnime();
    void ResetLemons();

    const gs::GimmickPoint* mPoint;                // +0xF4
    atn::Vector3 mDirection;                       // +0xF8
    atn::Model mModel;                             // +0x104
    atn::Model mModelAfter;                        // +0x4D4
    atn::SimpleArray<MaterialAlphaRow> mMatAlpha;  // +0x8A4
    atn::SimpleArray<NodeVisibleRow> mNodeVis;     // +0x8AC
    atn::SimpleArray<Lemon*> mLemons;              // +0x8B4
    float mPositionRand;                           // +0x8BC, debug label "positionRand"
    float mRotationRand;                           // +0x8C0, debug label "rotationRand"
    float mSpeedRand;                              // +0x8C4, debug label "speedRand"
    float mSpeedBase;                              // +0x8C8, debug label "speedBase"
    int mIsScattered;                              // +0x8CC
    float mScatterFrame;                           // +0x8D0, csv SCATTER
    float mActiveDistance;                         // +0x8D4, csv SCATTER
};

}  // namespace gmk

#endif  // GMK_LEMONBUCKET_H
