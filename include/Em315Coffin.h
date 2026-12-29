#pragma once
#ifndef EM315COFFIN_H
#define EM315COFFIN_H

#include "SpecialEnemyBase.h"
#include "atn/Color.h"
#include "atn/EffFile.h"
#include "atn/EfpFile.h"
#include "atn/Matrix3x4.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Vector3.h"
#include "db/CharaParam.h"

namespace atn {
class Material;
}

namespace gs {
struct NpcSetPoint;
}

// sizeof 0x1660 (operator new before 0x805A5B88). Constructor 0x80313544, destructor 0x80313848, vtable 0x807885D0.
// Addresses name one access.
// Member names: a word of the csv file, the debug menu or the user data is real, every other name is descriptive. An
// effect has the name of its file.
class Em315Coffin : public SpecialEnemyBase {
public:
    // Values of mActionMode from 6 on. Names descriptive, from the functions that update them and the words of the csv
    // file in the comments.
    enum {
        ACTION_MODE_IDLE = 6,
        ACTION_MODE_APPROACH = 7,
        ACTION_MODE_BATTLE_MOVE = 8,  // ACT_BATTLE_MOVE
        ACTION_MODE_WIDE_ATTACK = 9,  // WideSkillId, also as drain attack; DrainSkillId is not used
        ACTION_MODE_SHADE_RAY = 10,   // ShadeRaySkillId
        ACTION_MODE_CONTROL = 11,     // only follows mPointMove, never set
        ACTION_MODE_STABLE = 12,      // StableStart
        ACTION_MODE_STABLE_END = 13
    };
    // sizeof 0x10. The names of the struct, of mTimer and of Update are descriptive.
    struct Attack {
        Attack() : mSkillId(0), mUnk04(0), mCoolTime(0), mTimer(0) {}

        void StartCoolTime() { mTimer = mCoolTime; }  // weak at 0x803140B4, name descriptive
        void Update() {
            if (mTimer > 0) {
                mTimer--;
            }
        }

        int mSkillId;   // +0x00
        int mUnk04;     // +0x04, only set by the constructor
        int mCoolTime;  // +0x08
        int mTimer;     // +0x0C, the attack is ready at 0
    };

    // Value that goes from one number to another, sizeof 0x20. The names are descriptive. The numbers are given as
    // references: 0.0f and 1.0f are in .sdata (0x8087DC40), where the compiler puts the temporary objects.
    struct LinearValue {
        explicit LinearValue(const float& value)
            : mTime(0.0f), mLength(0.0f), mStep(1.0f), mIsActive(false), mStart(value), mEnd(value), mValue(value),
              mDifference(mEnd - mStart) {}

        void Start(const float& end, float length, float step) {
            mTime = 0.0f;
            mLength = length;
            mStep = step;
            mIsActive = true;
            mStart = mValue;
            mEnd = end;
            mDifference = mValue - mStart;
            if (mLength <= 0.0f) {
                Finish();
            }
        }

        bool IsActive() const { return mIsActive; }

        void Finish() {
            if (mStep >= 0.0f) {
                mValue = mEnd;
                mTime = mLength;
            } else {
                mValue = mStart;
                mTime = 0.0f;
            }
            mIsActive = false;
        }

        void Calc() {
            float offset = mTime / mLength * (mEnd - mStart);
            float value = mStart + offset;
            mDifference = value - mValue;
            mValue = value;
        }

        void Update() {
            if (mIsActive) {
                mTime += mStep;
                if (mStep >= 0.0f) {
                    if (mTime < 0.0f) {
                        mValue = mStart;
                        mTime = 0.0f;
                    } else if (mTime < mLength) {
                        Calc();
                    } else {
                        Finish();
                    }
                } else {
                    if (mTime < 0.0f) {
                        Finish();
                    } else if (mTime < mLength) {
                        Calc();
                    } else {
                        mValue = mEnd;
                        mTime = mLength;
                    }
                }
            }
        }

        float mTime;        // +0x00
        float mLength;      // +0x04
        float mStep;        // +0x08
        bool mIsActive;     // +0x0C
        float mStart;       // +0x10
        float mEnd;         // +0x14
        float mValue;       // +0x18
        float mDifference;  // +0x1C
    };

    Em315Coffin(atn::Task* parent, const gs::NpcSetPoint* point);

    virtual ~Em315Coffin();                               // slot 0  0x80313848
    virtual bool Query();                                 // slot 1  0x8031393C
    virtual void Execute();                               // slot 2  0x80313E44
    virtual void Draw();                                  // slot 3  0x80313FC4
    virtual void UpdateMotionCallback();                  // slot 8  0x80313FC0
    virtual void SetMindows(atn::MindowsFolder* folder);  // slot 10 0x80316034
    virtual void DamagedSub(AttackInfo& info);            // slot 14 0x80313FE8
    virtual float GetSurroundZocAngle() const { return atn::math::DegreeToRadian(210.0f); }  // slot 38 0x803161F0
    virtual void StartIdle();                             // slot 61 0x803140C0
    virtual void SetActionMode(int mode);                 // slot 62 0x80314130
    virtual void UpdateActionMode();                      // slot 63 0x80314384
    virtual void UpdateAction();                          // slot 64 0x80314BD8
    virtual int PreDamaged(AttackInfo& info);             // slot 65 0x80313FC8

    void ReadParameter(const char* data, unsigned int size);  // 0x80313AAC, name descriptive
    void UpdateColliCapsule();  // 0x80315654, name descriptive: moves the collision capsule
    void StartRayEffect();      // 0x80315964, name descriptive
    void StopRayEffect();       // 0x80315FE0, name descriptive: stops them

    db::AITable mCoffinAITable;     // +0x14D4, copy of the parameters of its type (0x80313690)
    atn::EfpFile mBs023aEfp;        // +0x1564, constructed at 0x80313578
    atn::EffFile mBs023bEff;        // +0x1570, constructed at 0x80313580
    atn::EfpFile mBs023dEfp;        // +0x157C, constructed at 0x80313588
    atn::Matrix3x4 mEffectMatrix;   // +0x1588, copied at 0x80315B80
    int mFrame;                     // +0x15B8, debug label "Frame", time that the target is held by the ray
    unsigned char mUnk15BC[0xC];    // +0x15BC, never used
    Attack mDrainAttack;            // +0x15C8, debug label "DrainAttack"
    Attack mWideAttack;             // +0x15D8, debug label "WideAttack"
    Attack mRayAttack;              // +0x15E8, debug label "RayAttack"
    atn::Vector3 mJumpEnd;          // +0x15F8, 0x8031425C
    atn::Vector3 mJumpRotation;     // +0x1604, 0x803150A0
    atn::Vector3 mJumpStart;        // +0x1610, 0x80315120
    CharaTask* mJumpTarget;         // +0x161C, 0x8031424C
    atn::EfpFile mCm007Efp;         // +0x1620, constructed at 0x803135CC
    EventFlag mCatchNotifyFlag;     // +0x162C, "CatchNotifyFlag"
    int mStableStart;               // +0x1634, "StableStart", it is invisible until it finds a target
    LinearValue mAlpha;             // +0x1638, 0x803135F4, opacity of mMaterial, the name is descriptive
    atn::Material* mMaterial;       // +0x1658, 0x80313D2C
    atn::MindowsScopePtr mMindows;  // +0x165C, destroyed at 0x80313890
};

#endif  // EM315COFFIN_H
