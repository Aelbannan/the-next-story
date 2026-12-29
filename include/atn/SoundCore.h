#pragma once
#ifndef ATN_SOUNDCORE_H
#define ATN_SOUNDCORE_H

#include "atn/Vector3.h"

#include <nw4r/math.h>
#include <nw4r/snd/snd_Sound3DActor.h>
#include <nw4r/snd/snd_SoundHandle.h>
#include <nw4r/snd/snd_SoundStartable.h>

namespace atn {

class Task;

// Settings that several sounds share. SoundManager has them for each player, category and scope and shows them in the
// debug menu (0x800D1430), which has the names of the members. The class name is in LastWorld_tools.rso, whose
// debug symbols have PlayerParam, ParamBase, CategoryParam and ScopeParam one behind the other in SoundCore.
// sizeof 0x18.
class ParamBase {
public:
    ParamBase() : mId(-1), mMute(0), mVolume(1.0f), mPitch(1.0f), mLpf(0.0f), mFxSend(1.0f) {}
    explicit ParamBase(int id) : mId(id), mMute(0), mVolume(1.0f), mPitch(1.0f), mLpf(0.0f), mFxSend(1.0f) {}

    // Inlined in SoundCore::UpdateVolume; the name is descriptive.
    float GetVolume() const { return mMute == 0 ? mVolume : 0.0f; }

    int mId;        // +0x00
    int mMute;      // +0x04
    float mVolume;  // +0x08
    float mPitch;   // +0x0C
    float mLpf;     // +0x10
    float mFxSend;  // +0x14: "FxSendA"
};

// The size of their records in the debug symbols leaves room for the base class only.
class PlayerParam : public ParamBase {
public:
    PlayerParam() {}
    explicit PlayerParam(int id) : ParamBase(id) {}
};

class CategoryParam : public ParamBase {
public:
    CategoryParam() {}
    explicit CategoryParam(int id) : ParamBase(id) {}
};

class ScopeParam : public ParamBase {
public:
    ScopeParam() {}
    explicit ScopeParam(int id) : ParamBase(id) {}
};

// Source of a 3D sound, sizeof 0x88. The names of the methods are descriptive: they are inlined in SoundCore.
class Sound3dActor {
public:
    Sound3dActor();
    virtual ~Sound3dActor();  // 0x800C801C

    nw4r::snd::SoundStartable::StartResult StartSound(nw4r::snd::SoundHandle* handle, unsigned int sound);
    nw4r::snd::SoundStartable::StartResult PrepareSound(nw4r::snd::SoundHandle* handle, unsigned int sound);

    const Vector3& GetPosition() const { return (const Vector3&)mActor.GetPosition(); }

    nw4r::snd::Sound3DActor mActor;  // +0x04
    int GetStartOffset() const { return mStartOffset; }

    int mStartOffset;                // +0x84: in ms
};

// Position and range of a sound for Sound3dEngine, which gets it as the user parameter of the actor. The name is in
// LastWorld_tools.rso, assigned by elimination. sizeof 0x14.
struct Calc3dParam {
    Calc3dParam() : mRangeMode(0), mPosition(0.0f, 0.0f, 0.0f), mDistance(0.0f) {}

    int mRangeMode;     // +0x00: 0: the volume of the library, 1: that of mDistance, 2: both multiplied
    Vector3 mPosition;  // +0x04
    float mDistance;    // +0x10: from here on it is silent, 0 for no limit
};

// Value that moves to another one within some frames, sizeof 0x20. The name is in LastWorld_tools.rso, whose debug
// symbols have FadingParam<f> behind Calc3dParam. The names of the members are descriptive.
template <typename T>
class FadingParam {
public:
    explicit FadingParam(const T& value)
        : mTime(0.0f), mDuration(0.0f), mSpeed(1.0f), mIsActive(false), mStart(value), mEnd(value), mValue(value),
          mDelta(mEnd - mStart) {}

    void Start(T end, float duration) {
        mTime = 0.0f;
        mDuration = duration;
        mSpeed = 1.0f;
        mIsActive = true;
        mStart = mValue;
        mEnd = end;
        mDelta = mValue - mStart;
        if (mDuration <= 0.0f) {
            Finish();
        }
    }

    // A negative speed goes back to the start.
    void Finish() {
        if (mSpeed >= 0.0f) {
            mValue = mEnd;
            mTime = mDuration;
        } else {
            mValue = mStart;
            mTime = 0.0f;
        }
        mIsActive = false;
    }

    void Update() {
        if (!mIsActive) {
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

    T GetValue() const { return mValue; }

private:
    void Interpolate() {
        T offset = mTime / mDuration * (mEnd - mStart);
        T value = mStart + offset;
        mDelta = value - mValue;
        mValue = value;
    }

    float mTime;      // +0x00
    float mDuration;  // +0x04
    float mSpeed;     // +0x08: frames per update
    bool mIsActive;   // +0x0C
    T mStart;         // +0x10
    T mEnd;           // +0x14
    T mValue;         // +0x18
    T mDelta;         // +0x1C: change of the last update
};

// One playing sound. The class name and the names of the methods whose comment does not say something else are in
// LastWorld_tools.rso.
// sizeof 0x14C.
// Member names without a source in their comment are descriptive.
class SoundCore {
public:
    // Bits of mFlags. Names descriptive, from the functions that start a sound.
    enum {
        FLAG_3D = 2,     // it has a position
        FLAG_STREAM = 8  // AudioDevice::IsStreamSound
    };
    SoundCore();           // 0x800C8078
    virtual ~SoundCore();  // 0x800C81CC

    bool IsFree() const;                        // 0x800C8278, name descriptive
    void Destroy(bool release);                 // 0x800C82A0, name descriptive
    void Update();                              // 0x800C82FC, name descriptive: each frame
    void StartSound(const char* name);          // 0x800C8780, name descriptive: starts the sound with this name
    // 0x800C8BA4, name descriptive: starts it as a 3D sound
    void StartSound(const char* name, const Vector3& position);
    void StartSound(unsigned int sound);        // 0x800C9010, name descriptive: starts the sound with this number
    void PrepareSound(const char* name);        // 0x800C93D4
    // 0x800C97F8, name descriptive: prepares it as a 3D sound
    void PrepareSound(const char* name, const Vector3& position);
    void PrepareSound(unsigned int sound);      // 0x800C9C64, name descriptive: prepares the sound with this number
    int IsPreparing();                          // 0x800CA028, name descriptive: 1 while the sound is being prepared
    void StartPrepared();                       // 0x800CA098, name descriptive: starts the prepared sound
    void SetVolume(float volume, int frame);    // 0x800CA0AC
    void UpdateVolume(int frame);               // 0x800CA144, name descriptive: applies the volume again
    void SetPause(int pause, unsigned int flags, int fadeFrames);  // 0x800CA1D4, name descriptive
    void SetFxSend(float sendA, float sendB, float sendC);     // 0x800CA2FC
    void UpdateFxSend();                        // 0x800CA3D4, name descriptive: applies the FX send again
    void SetPitch(float pitch, int frame);      // 0x800CA42C, name descriptive
    void UpdatePitch(int frame);                // 0x800CA514, name descriptive: applies the pitch again
    void SetLpf(float value, int frame);        // 0x800CA5E8, name descriptive
    void UpdateLpf(int frame);                  // 0x800CA6C4, name descriptive: applies the LPF again
    void SetSoundRange(float distance, int rangeMode);  // 0x800CA798, name descriptive: see Calc3dParam
    int GetStartOffset() const { return mStartOffset; }  // inlined in SoundCore::StartSound, the name is descriptive
    void SetStartOffset(int offset);            // 0x800CA7D4, in ms
    void SetPosition(const Vector3& position);  // 0x800CA7E8, name descriptive
    const char* GetName() const;                // 0x800CA834: name
    float CalcVolume() const;                   // 0x800CA844, name descriptive
    float GetPan() const;                       // 0x800CA8B0, name descriptive
    float GetSurroundPan() const;               // 0x800CA8E0, name descriptive
    int GetPlayBufferEndPositionMsec() const;   // 0x800CA910
    int GetPlayBufferPositionMsec() const;      // 0x800CAA88

    void SetStreamTrackVolume(int track, float volume, int frame);  // 0x800CAC48: volume of a track of a stream
    float GetPlayBufferRate() const;  // 0x800CACEC, name descriptive: fill level of the play buffer, 0 to 1

    // Inlined in SoundManager (0x800CB718, 0x800CB788, 0x800CFD18); the name is descriptive.
    unsigned int GetSoundId() const { return mSoundId; }  // inlined in 0x800CF34C, name descriptive
    void Stop(int fadeFrames) {
        mHandle.Stop(fadeFrames);
        Destroy(fadeFrames <= 0);
    }

    // Inlined in SoundCore::CalcVolume, GetPan and GetSurroundPan; the name is descriptive. Set by Sound3dEngine.
    const nw4r::snd::SoundParam* GetAmbientParam() const {
        return mHandle.IsAttachedSound() ? &mHandle.detail_GetAttachedSound()->GetAmbientParam() : 0;
    }

    // Inlined where a sound starts (0x800C9010); the name is descriptive.
    void SetBiquadFilter(int type, float value, int frame) {
        mFilterType = type;
        mFilterValue = value;
        mFilterFader.Start(value, frame);
    }

    mutable nw4r::snd::SoundHandle mHandle;  // +0x04: mutable for the handles that const functions attach to the sound
    Sound3dActor mActor;             // +0x08
    int mStartResult;                // +0x90: StartResult of the library, 0 if the sound has been started or prepared
    int mUnk94;                      // +0x94: never used
    unsigned int mSoundId;           // +0x98
    unsigned int mFlags;             // +0x9C: FLAG_ bits, FLAG_STREAM for SoundHandle::IsStreamSound
    int mPaused;                     // +0xA0
    int mRefCount;                   // +0xA4: number of handles
    const PlayerParam* mPlayerParam;  // +0xA8
    const CategoryParam* mCategoryParam;  // +0xAC
    const ScopeParam* mScopeParam;   // +0xB0
    const void* mOwner;              // +0xB4: owner that stops all its sounds with SoundManager::StopOwner
    float mVolume;                   // +0xB8
    float mPitch;                    // +0xBC
    float mLpf;                      // +0xC0: not above 0
    float mFxSend;                   // +0xC4
    int mFilterType;                 // +0xC8
    float mFilterValue;              // +0xCC
    int mStartOffset;                // +0xD0: in ms
    Calc3dParam m3dParam;            // +0xD4
    int mAllowSilent;                // +0xE8: set if the sound may start without being heard (0x800D0AB0)
    FadingParam<float> mPitchFader;  // +0xEC
    FadingParam<float> mLpfFader;    // +0x10C
    FadingParam<float> mFilterFader;  // +0x12C
};

}  // namespace atn

#endif  // ATN_SOUNDCORE_H
