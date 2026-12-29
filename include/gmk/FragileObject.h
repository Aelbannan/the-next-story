#pragma once
#ifndef GMK_FRAGILEOBJECT_H
#define GMK_FRAGILEOBJECT_H

#include "GimmickCommon.h"
#include "atn/ColliObject.h"
#include "atn/ColliSphere.h"
#include "atn/EfpFile.h"
#include "atn/SimpleArray.h"
#include "atn/static_string.h"
#include "gmk/ModelAnimeRow.h"

namespace gmk {

// sizeof 0xAC8 (allocation in FragileObject::SetTask). Vtable 0x8078CB98.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class FragileObject : public GimmickCommon {
public:
    // Values of mState. Names descriptive, from Execute and ScriptTrigger. The last two are only orders to
    // ScriptTrigger.
    enum {
        STATE_INIT = 0,                      // Execute calls Start
        STATE_NORMAL = 1,
        STATE_CRACK_REQUEST = 2,
        STATE_CRACKED = 3,                   // the crush follows after mCrushParam frames
        STATE_CRUSHING = 4,
        STATE_CRUSHING_OPEN = 5,             // the collision before the crush is off
        STATE_CRUSHED = 6,
        STATE_REMOVED = 7,                   // neither drawn nor hit
        STATE_NORMAL_2 = 8,                  // no difference to STATE_NORMAL found
        COMMAND_BLEND_LIGHT_MAP = 1000,
        COMMAND_STOP_BLEND_LIGHT_MAP = 1001
    };
    // Fades the light map of a model in or out, "LIGHTMAP_BLEND" of the CSV file. sizeof 0x10. The names are
    // descriptive.
    struct LightMapBlend {
        LightMapBlend() : mModel(0), mIsActive(0), mDuration(0), mTimer(0) {}

        void Set(atn::Model* model, int duration) {
            mModel = model;
            mDuration = duration;
        }
        void Update();

        atn::Model* mModel;  // +0x00
        int mIsActive;       // +0x04
        int mDuration;       // +0x08, frames
        int mTimer;          // +0x0C
    };

    // "TARGET_COLLISION" of the CSV file, cleared as a whole by the constructor. sizeof 0x28. The name is descriptive.
    struct TargetParam {
        atn::Vector3 mOffset;      // +0x00, debug label "offset"
        unsigned char mUnk0C[0xc];  // +0x0C, never used
        float mSize;               // +0x18, debug label "size"
        int mHP;                   // +0x1C, debug label "HP"
        int mValidDamage;          // +0x20, debug label "ValidDamage"
        int mIsNoneActive;         // +0x24, "NONE_ACTIVE" of the CSV file
    };

    // Bits of mFlags.
    enum { FLAG_NO_AUTO_CRUSH = 1, FLAG_AUTO_DRAW_OFF = 2, FLAG_LOOP_CRUSH = 4 };

    FragileObject(atn::Task* parent, int id, int no);  // 0x803F1C38
    virtual ~FragileObject();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void ParseFileAfterLoad();
    virtual void Start();
    virtual atn::Model* GetCurrentModel();
    virtual void SetScene(atn::Scene* scene);
    virtual int ScriptTrigger(ScriptParam* param);
    virtual int Damaged(GimmickDamageParam* param);
    virtual const atn::ColliBase* GetDamageColli() const;
    virtual atn::Vector3 GetCenterPosition() const;
    virtual float GetRadius() const;
    virtual int IsDamageable() const;
    virtual void SetMindows(atn::MindowsFolder* folder);
    virtual void SetGimmickState(int state);

    static FragileObject* SetTask(atn::Task* parent, int id, int no);  // 0x803F1BB4

private:
    // Inlined in GetCurrentModel; the name is descriptive.
    bool IsBroken(int state) const { return 4 <= state && state <= 6; }
    // Moves the collisions to the model. Inlined in Start and Execute; the name is descriptive.
    void UpdateCollision();
    // Change the materials and nodes for the current frame. Each is inlined twice in Execute; the names are
    // descriptive.
    void UpdateGlow();
    void UpdateAnime();

    atn::ColliObject mCollisionBefore;              // +0xF4
    atn::ColliObject mCollisionAfter;               // +0x17C
    float mCollisionBeforeFrame;                    // +0x204, frame from which mCollisionBefore is off, csv
                                                    // COLLISION_BEFORE
    float mCollisionAfterFrame;                     // +0x208, frame from which mCollisionAfter is on, csv
                                                    // COLLISION_AFTER
    int mHasCollisionBefore;                        // +0x20C, does the CSV file have mCollisionBefore
    int mHasCollisionAfter;                         // +0x210, does the CSV file have mCollisionAfter
    atn::ColliSphere mTargetCollision;              // +0x214, what the characters aim at, csv TARGET_COLLISION
    TargetParam mTarget;                            // +0x260
    int mHasTarget;                                 // +0x288, does the CSV file have mTarget
    atn::Model mModelAfter;                         // +0x28C, "MODEL_AFTER" of the CSV file
    atn::Model mModelBefore;                        // +0x65C, "MODEL_BEFORE"
    atn::EfpFile mEfp;                              // +0xA2C, "EFP"
    atn::EfpFile mEfpBefore;                        // +0xA38, "EFP_BEFORE"
    atn::EfpFile mEfpWait;                          // +0xA44, "EFP_WAIT"
    int mExplodeSkill;                              // +0xA50, skill number of the explosion, "EXPLODE_PARAM", csv
                                                    // EXPLODE_PARAM
    float mExplodeRadius;                           // +0xA54, 0.01, its radius, csv EXPLODE_PARAM
    int mExplodeByElza;                             // +0xA58, "ELZA": the first player causes it, csv ELZA
    int mCrushParam;                                // +0xA5C, frames of STATE_CRACKED, "CRUSH_PARAM"
    int mCrushTimer;                                // +0xA60, counter
    float mDrawOffTimer;                            // +0xA64, frames until the broken model disappears
    unsigned int mFlags;                            // +0xA68, FLAG_ bits
    atn::SimpleArray<MaterialAlphaRow> mMatAlpha;   // +0xA6C, "MATALPHA"
    atn::SimpleArray<NodeVisibleRow> mNodeVis;      // +0xA74, "NODEVIS"
    atn::SimpleArray<MaterialGlowRow> mMatGlow;     // +0xA7C, "MATGLOW"
    LightMapBlend mLightMapBlendAfter;              // +0xA84, of mModelAfter, csv LIGHTMAP_BLEND
    LightMapBlend mLightMapBlendBefore;             // +0xA94, of mModelBefore, csv LIGHTMAP_BLEND
    atn::static_string<32, char> mBoundCenterNode;  // +0xAA4, "BOUND_CENTER_NODE"
    unsigned char mUnkAC4[4];                       // +0xAC4, never used
};

}  // namespace gmk

#endif  // GMK_FRAGILEOBJECT_H
