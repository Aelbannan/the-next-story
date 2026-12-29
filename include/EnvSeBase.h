#pragma once
#ifndef ENVSEBASE_H
#define ENVSEBASE_H

#include "EnvSeManager.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Task.h"

// Base of the environment sounds, sizeof 0x68, the last word is alignment padding that the derived classes use.
// The constructor is inlined in EnvSePoint::SetTask and in the four functions like it. Primary vtable 0x80789E58.
// The names of the members are descriptive, unless a comment says something else.
class EnvSeBase : public atn::Task {
public:
    EnvSeBase(atn::Task* parent, int index, EnvSeParam::ENVSE_TYPE type)
        : atn::Task(parent), mIndex(index), mNumber(0), mParam(0), mActive(0), mPlaying(0), mWait(0) {
        mParam = &EnvSeManager::instance_->mSounds[index].mParam;
        mParam->mType = type;
    }
    virtual ~EnvSeBase();                 // slot 0 0x80360C5C
    // slot 5 0x80360EA0, reads the cells that depend on the class, name descriptive
    virtual void ParseParam(atn::Csv* csv);
    // slot 6 0x8036103C, true if the listener is inside mDistance, name descriptive
    virtual bool IsHearable();

    void Load(atn::Csv* csv);      // 0x80360CDC, name descriptive: reads the common cells, then calls slot 5
    void UpdatePlaying();          // 0x80360EA4, name descriptive: starts or stops the sound
    void SetPlaying(int playing);  // 0x8036102C, name descriptive
    // debug text at a position, inlined in the Draw functions; descriptive name
    void DrawName(const atn::Vector3& position);
    int IsPlaying() const { return mPlaying; }  // inlined in EnvSeManager::SaveToFlags, name descriptive
    EnvSeParam* GetParam() { return mParam; }  // inlined in EnvSeLine, name descriptive

    static void OnChangeParam(void* listener, void* value);  // 0x80361100, name descriptive

protected:
    int mIndex;                     // +0x48, index into EnvSeManager::mSounds
    int mNumber;                    // +0x4C, first cell of the entry
    EnvSeParam* mParam;               // +0x50
    int mActive;                    // +0x54, the sound should play now
    int mPlaying;                   // +0x58, the sound was started
    int mWait;                      // +0x5C, frames until mActive is looked at again
    atn::MindowsScopePtr mMindows;  // +0x60
};

#endif  // ENVSEBASE_H
