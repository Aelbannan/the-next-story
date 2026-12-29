#pragma once
#ifndef GMK_MOTIONOBJECT_H
#define GMK_MOTIONOBJECT_H

#include "GimmickCommon.h"
#include "atn/ColliObject.h"
#include "atn/ColliSphere.h"
#include "atn/EfpFile.h"
#include "atn/SimpleArray.h"
#include "atn/static_string.h"
#include "gmk/ModelAnimeRow.h"

namespace gmk {

// sizeof 0x2348 (allocation in MotionObject::SetTask). Vtable 0x8078D8B0.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class MotionObject : public GimmickCommon {
public:
    // Motion of one state, a line MOTION of the file. sizeof 0x14. The name is descriptive.
    struct MotionParam {
        MotionParam() : mMotionNo(-1), mBlend(0.0f), mLoop(0), mForce(0), mStartFrame(0.0f), mUnk10(1.0f) {}

        int mMotionNo;      // +0x00, -1, csv MOTION
        float mBlend;       // +0x04, csv MOTION, start of the blend with the last motion
        bool mLoop;         // +0x08, csv MOTION
        bool mForce;        // +0x09, csv MOTION
        float mStartFrame;  // +0x0C, csv MOTION
        float mUnk10;       // +0x10, 1, only set by the constructor
    };

    // Collision of one state, the lines COLLI_OBJECT and TARGET_COLLI of the file. sizeof 0x0C. Constructor 0x80412D94,
    // destructor 0x80412DA8. The name is descriptive.
    struct ColliParam {
        // A line TARGET_COLLI, sizeof 0x5C. The name is descriptive.
        struct TargetColli {
            atn::ColliSphere mColli;  // +0x00
            atn::Sphere mBase;        // +0x4C
        };

        ColliParam() : mObject(0), mNodeMatrix(0), mColli(0) {}
        ~ColliParam() {
            if (mObject != 0) {
                delete mObject;
                mObject = 0;
            }
            if (mColli != 0) {
                delete mColli;
                mColli = 0;
            }
        }

        atn::ColliObject* mObject;          // +0x00, owned, csv COLLI_OBJECT
        const atn::Matrix3x4* mNodeMatrix;  // +0x04
        TargetColli* mColli;                // +0x08, owned, csv TARGET_COLLI
    };

    // Effect of one state, a line EFP of the file. sizeof 0x10. Constructor 0x80412E5C, destructor 0x80412EA0.
    // The name is descriptive.
    struct EfpParam {
        // Bits of mFlags, names from the words of the line EFP (0x80752DEE and 0x80752E02).
        enum { FLAG_EFF_CLEAR_IMMEDIATE = 1, FLAG_EFF_REFLECT = 2 };

        EfpParam() : mFlags(0) {}

        atn::EfpFile mEfp;    // +0x00, csv EFP
        unsigned int mFlags;  // +0x0C
    };

    // A line STATE_SETTING of the file. sizeof 0x08. The name is descriptive.
    struct StateSetting {
        StateSetting() : mNextState(-1), mChangeFrame(0) {}

        int mNextState;    // +0x00, -1, csv STATE_SETTING
        int mChangeFrame;  // +0x04, csv STATE_SETTING
    };

    // A line PLAYER_ACTION of the file. sizeof 0x24. The name is descriptive.
    struct PlayerAction {
        PlayerAction() : mIsValid(0) {}

        int mIsValid;          // +0x00, csv PLAYER_ACTION
        float mUnk04;          // +0x04, never read
        float mUnk08;          // +0x08, never read
        float mUnk0C;          // +0x0C, never read
        float mUnk10;          // +0x10, never read
        atn::Vector3 mOffset;  // +0x14, csv PLAYER_ACTION
        float mRotationY;      // +0x20, csv PLAYER_ACTION
    };

    MotionObject(atn::Task* parent, int id, int no);  // 0x80412B80
    virtual ~MotionObject();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void ParseFileAfterLoad();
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
    virtual void SetGimmickState(int state);

    static MotionObject* SetTask(atn::Task* parent, int id, int no);  // 0x80412AFC

private:
    void UpdateCollision();  // 0x804137F4
    void UpdateAnime();      // 0x804139D8

    int mPrevState;                                   // +0xF4
    int mStateFrame;                                  // +0xF8
    atn::Model mModels[8];                            // +0xFC
    int mHasModel[8];                                 // +0x1F7C
    MotionParam mMotion[8];                           // +0x1F9C
    ColliParam mCollisions[8];                        // +0x203C, csv COLLI_OBJECT
    EfpParam mEfp[8];                                 // +0x209C
    StateSetting mStateSetting[8];                    // +0x211C
    int mIsStateEnd;                                  // +0x215C
    PlayerAction mPlayerAction[8];                    // +0x2160
    int mInitState;                                   // +0x2280, -1
    atn::static_string<32, char> mBoundCenterNode;    // +0x2284
    int mMovePlayer[8];                               // +0x22A4, csv COLLI_OBJECT
    atn::SimpleArray<MaterialAlphaRow> mMatAlpha[8];  // +0x22C4
    atn::SimpleArray<NodeVisibleRow> mNodeVis[8];     // +0x2304
    unsigned char mUnk2344[4];                        // +0x2344, never used
};

}  // namespace gmk

#endif  // GMK_MOTIONOBJECT_H
