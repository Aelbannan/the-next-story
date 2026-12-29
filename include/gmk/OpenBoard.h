#pragma once
#ifndef GMK_OPENBOARD_H
#define GMK_OPENBOARD_H

#include "GimmickCommon.h"
#include "atn/ColliObject.h"
#include "atn/EfpFile.h"

namespace gmk {

// sizeof 0x580 (allocation in OpenBoard::SetTask). Vtable 0x8078E770.
// Names of members and nested types: a word of the csv file or of the debug menu is real,
// every other one is descriptive.
// The same is true for the functions, apart from those that the RSO names.
class OpenBoard : public GimmickCommon {
public:
    // Values of mState. Names descriptive, from Execute and ScriptTrigger.
    enum {
        STATE_INIT = 0,    // Execute calls Start
        STATE_ACTIVE = 1,
        STATE_STOPPED = 2
    };
    // Linear interpolator (0x8042B60C, 0x8042B898, 0x8042BBA4), same layout as SongManager::Interpolator.
    // The name is descriptive.
    template <typename T>
    struct Interpolator {
        explicit Interpolator(const T& value, float speed = 1.0f)
            : mTime(0.0f), mDuration(0.0f), mSpeed(speed), mActive(false), mStart(value), mEnd(value), mValue(value),
              mMove(mEnd - mStart) {}

        void Reset(const T& value, float speed = 1.0f) {
            mTime = 0.0f;
            mDuration = 0.0f;
            mSpeed = speed;
            mActive = false;
            mStart = value;
            mEnd = value;
            mValue = value;
            mMove = mEnd - mStart;
        }

        void Start(const T& end, float duration, float speed = 1.0f) {
            mTime = 0.0f;
            mDuration = duration;
            mSpeed = speed;
            mActive = true;
            mStart = mValue;
            mEnd = end;
            mMove = mValue - mStart;
            if (mDuration <= 0.0f) {
                Finish();
            }
        }

        void Finish() {
            if (mSpeed >= 0.0f) {
                mValue = mEnd;
                mTime = mDuration;
            } else {
                mValue = mStart;
                mTime = 0.0f;
            }
            mActive = false;
        }

        void Update() {
            if (!mActive) {
                return;
            }
            mTime += mSpeed;
            if (mSpeed >= 0.0f) {
                if (mTime < 0.0f) {
                    mValue = mStart;
                    mTime = 0.0f;
                } else if (mTime < mDuration) {
                    Interpolate();
                } else {
                    Finish();
                }
            } else {
                if (mTime < 0.0f) {
                    Finish();
                } else if (mTime < mDuration) {
                    Interpolate();
                } else {
                    mValue = mEnd;
                    mTime = mDuration;
                }
            }
        }

        void Interpolate() {
            T offset;
            offset = (mTime / mDuration) * (mEnd - mStart);
            T value = mStart + offset;
            mMove = value - mValue;
            mValue = value;
        }

        float mTime;      // +0x00
        float mDuration;  // +0x04
        float mSpeed;     // +0x08
        bool mActive;     // +0x0C
        T mStart;         // +0x10
        T mEnd;           // +0x14
        T mValue;         // +0x18
        T mMove;          // +0x1C
    };

    OpenBoard(atn::Task* parent, int id, int no)
        : GimmickCommon(parent, id, no),
          mModel(8, 0x20),
          mOpenDistance(50.0f),
          mOpenFrame(0.0f),
          mUnk57C(0.0f) {
        mState = STATE_INIT;
    }
    virtual ~OpenBoard();
    virtual bool Query();
    virtual void Execute();
    virtual void Draw();
    virtual bool IsLoadingResource();
    virtual void ParseFile();
    virtual void Start();
    virtual atn::Model* GetCurrentModel();
    virtual int ScriptTrigger(ScriptParam* param);
    virtual bool IsActive();
    virtual void SetMindows(atn::MindowsFolder* folder);
    virtual void SetGimmickState(int state);

    static OpenBoard* SetTask(atn::Task* parent, int id, int no);  // 0x8042B56C

private:
    atn::Model mModel;               // +0xF4
    atn::ColliObject mColli;         // +0x4C4
    atn::EfpFile mEfp;               // +0x54C
    float mOpenDistance;             // +0x558
    Interpolator<float> mOpenFrame;  // +0x55C
    float mUnk57C;                   // +0x57C, only set by the constructor
};

}  // namespace gmk

#endif  // GMK_OPENBOARD_H
