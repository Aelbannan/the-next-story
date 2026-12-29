#pragma once
#ifndef GMK_WAITOBJECT_H
#define GMK_WAITOBJECT_H

#include "GimmickCommon.h"
#include "atn/ColliObject.h"
#include "atn/ColliSphere.h"
#include "atn/EfpFile.h"
#include "atn/static_vector.h"
#include "boost/scoped_ptr.hpp"
#include "gs/GimmickPoint.h"

#include <string.h>

template <typename T>
class CharaManager;

namespace gmk {

// sizeof 0x818 (allocation in WaitObject::SetTask). Vtable 0x8078DC88.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class WaitObject : public GimmickCommon {
public:
    // What the object does in one state, "STATE" of the CSV file. sizeof 0x28. The name is descriptive.
    struct State {
        // Bits of mFlags, from the column names.
        enum {
            FLAG_COLLI = 0x1,
            FLAG_DRAWOFF = 0x2,
            FLAG_NOMOTION = 0x4,
            FLAG_TRANS = 0x8,
            FLAG_TRANSINV = 0x10,
            FLAG_PLAYERONLY = 0x20,
            FLAG_ATTENTION = 0x40
        };

        State()
            : mMotionNo(0),
              mBlend(0.0f),
              mLoop(1),
              mForce(1),
              mStartFrame(0.0f),
              mFlags(0),
              mColli(0),
              mMove(0.0f, 0.0f, 0.0f),
              mMoveTime(0.0f) {}

        int mMotionNo;             // +0x00
        float mBlend;              // +0x04, start of the blend with the last motion
        bool mLoop;                // +0x08
        bool mForce;               // +0x09
        float mStartFrame;         // +0x0C, frame at which the motion starts
        unsigned int mFlags;       // +0x10, FLAG_ bits
        atn::ColliSphere* mColli;  // +0x14, owned
        atn::Vector3 mMove;        // +0x18, the object moves by this
        float mMoveTime;           // +0x24, frames
    };

    // Condition for the change to another state, "TRIGGER" of the CSV file. sizeof 0x1C. The name is descriptive.
    struct Trigger {
        // Values of mType, the names are descriptive.
        enum { TYPE_TIME = 1, TYPE_NEAR = 2, TYPE_NEAR_2 = 3, TYPE_TOUCH = 4, TYPE_DAMAGE = 5, TYPE_FAR = 6 };

        Trigger() : mState(0), mNextState(0), mType(0) { memset(mValues, 0, sizeof(mValues)); }

        char mState;       // +0x00, state the row belongs to
        char mNextState;   // +0x01, state that it starts
        int mType;         // +0x04, TYPE_ value
        float mValues[5];  // +0x08, the meaning depends on the type
    };

    WaitObject(atn::Task* parent, int id, int no);  // 0x80419010
    virtual ~WaitObject();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void Start();
    virtual atn::Model* GetCurrentModel();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual int Damaged(GimmickDamageParam* param);
    virtual bool CanOperate(const atn::Vector3& position, const atn::Vector3& direction, int isDisabled);
    virtual void Operate(CharaTask* chara);
    virtual const atn::ColliBase* GetDamageColli() const;
    virtual atn::Vector3 GetCenterPosition() const;
    virtual float GetRadius() const;
    virtual int IsDamageable() const;
    virtual bool IsActive();
    virtual void SetMindows(atn::MindowsFolder* folder);
    virtual void SetGimmickState(int state);

    static WaitObject* SetTask(atn::Task* parent, int id, int no);  // 0x80418EAC
    static WaitObject* SetTask(atn::Task* parent, const gs::GimmickPoint* point);  // 0x80418F30

    // Inlined at 0x80176070, the names are descriptive.
    bool IsStateIndex(int state) const { return 0 <= state && state < 7; }
    int IsAttention() const {
        return IsStateIndex(mState) ? (mStateParam[mState].mFlags & State::FLAG_ATTENTION) != 0 : 0;
    }

private:
    // Weak, one instance for each of the three managers: 0x8041B28C, 0x8041B4D8 and 0x8041B724. Is a character in front
    // of the object and near it?
    template <typename T>
    bool IsCharaNear(CharaManager<T>* manager, const Trigger& row) const;  // 0x8041B28C, name descriptive

    // Moves the collision to the model. Inlined in Start and Execute; the name is descriptive.
    void UpdateCollision();
    // 0x8041AAC0, name descriptive: number of the row whose condition is true, -1 if there is none
    int FindActiveRow();

    atn::Model mModel;                             // +0xF4
    boost::scoped_ptr<atn::ColliObject> mColli;    // +0x4C4
    atn::EfpFile mEfp[7];                          // +0x4C8, one per state, csv EFP
    State mStateParam[7];                          // +0x51C, one per state, csv STATE
    atn::static_vector<Trigger, 16> mTrigger;      // +0x634
    int mStateFrame;                               // +0x7F8, frames since the start of the state
    atn::Vector3 mStartPosition;                   // +0x7FC, position at the start
    atn::Vector3 mStartRotation;                   // +0x808, rotation at the start
    const gs::GimmickPoint* mPoint;                // +0x814, only set by the SetTask that takes a point
};

}  // namespace gmk

#endif  // GMK_WAITOBJECT_H
