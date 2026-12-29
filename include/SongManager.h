#pragma once
#ifndef SONGMANAGER_H
#define SONGMANAGER_H

#include "atn/Bgm.h"
#include "atn/Task.h"
#include "atn/Vector3.h"

// Player of the song scene: moves the sound source and its distance and volume. sizeof 0x100, created by
// 0x805A2244 with the constructor inlined, primary vtable 0x80797330.
// The names of the members are descriptive, unless a comment says something else.
class SongManager : public atn::Task {
public:
    // Value that goes from one end to the other in a given time (0x805A2510). The name is descriptive.
    template <typename T>
    struct Interpolator {
        // Written like this in SongManager::SetTask (register use).
        explicit Interpolator(const T& value) { Reset(value); }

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
                    T value = T((mTime / mDuration) * (mEnd - mStart)) + mStart;
                    mMove = value - mValue;
                    mValue = value;
                } else {
                    Finish();
                }
            } else {
                if (mTime < 0.0f) {
                    Finish();
                } else if (mTime < mDuration) {
                    T value = T((mTime / mDuration) * (mEnd - mStart)) + mStart;
                    mMove = value - mValue;
                    mValue = value;
                } else {
                    mValue = mEnd;
                    mTime = mDuration;
                }
            }
        }

        float mTime;      // +0x00
        float mDuration;  // +0x04
        float mSpeed;     // +0x08: added to mTime for every frame, may be negative
        bool mActive;     // +0x0C
        T mStart;         // +0x10
        T mEnd;
        T mValue;
        T mMove;          // change of mValue in the last frame
    };

    static SongManager* SetTask(atn::Task* parent);  // 0x805A2244, creates the instance when needed
    static int IsSongMap(int mapType, int mapId, int mapSubId);   // 0x805A2408, name descriptive

    explicit SongManager(atn::Task* parent);
    virtual ~SongManager();      // slot 0, 0x805A2438
    virtual void Execute();  // slot 2, 0x805A2510
    virtual void Draw();         // slot 3, 0x805A2FD4, empty

    void SetState(int state);  // 0x805A2FD8, name descriptive
    void SetSongNo(int value);  // 0x805A32CC, name descriptive
    void SetPosition(const atn::Vector3& position);  // 0x805A344C, name descriptive
    void SetDistance(float value);  // 0x805A3590, name descriptive
    void SetMinVolume(float value);  // 0x805A3664, name descriptive
    void SetMaxVolume(float value);  // 0x805A3738, name descriptive
    void SetReduceEnvSe(int value);  // 0x805A380C, name descriptive

    static SongManager* instance_;  // 0x8087F9F0

    // Inlined in GameEventScript::ExecComGetSongControl; the names are descriptive.
    float GetMinVolume() const { return mMinVolume.mEnd; }
    float GetMaxVolume() const { return mMaxVolume.mEnd; }

    bool IsPlaying() const {
        bool playing = false;
        if (mState == 1 && mLoading == 0) {
            playing = true;
        }
        return playing;
    }

    int GetFadeFrame() const {
        if (mFadeFrame > 0) {
            return mFadeFrame;
        }
        return IsPlaying() ? 60 : 0;
    }

    int mState;                            // +0x48: 1 while the song is playing
    int mSongNo;                           // +0x4C, index of the song
    Interpolator<atn::Vector3> mPosition;  // +0x50: position of the sound
    Interpolator<float> mDistance;         // +0x90: 300
    Interpolator<float> mMinVolume;        // +0xB0: 0.1
    Interpolator<float> mMaxVolume;        // +0xD0: 1
    int mReduceEnvSe;                      // +0xF0: the environment sounds are quieter during the song
    int mFadeFrame;                        // +0xF4
    atn::Bgm* mBgm;                        // +0xF8
    int mLoading;                          // +0xFC: 1 until the stream is ready
};

#endif  // SONGMANAGER_H
