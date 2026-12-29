#pragma once
#ifndef ATN_BGM_H
#define ATN_BGM_H

#include "atn/SoundHandle.h"

namespace atn {

class Vector3;

// Loader and player of a music stream, sizeof 0x14 (array element in GameBgm). Vtable 0x80777570.
// Member names without a source in their comment are descriptive.
class Bgm {
public:
    // Values of mPrepareState. Names descriptive.
    enum { PREPARE_NONE = 0, PREPARE_PREPARING = 1, PREPARE_READY = 2 };
    Bgm();           // 0x8004AD9C
    virtual ~Bgm();  // 0x8004ADF4

    // The names below are descriptive. Both load functions return whether the stream is being prepared.
    bool Load(const char* name, int startTime);  // 0x8004AE84, startTime in ms
    bool Prepare(const char* name, const Vector3& position, int startTime);  // 0x8004AFAC, name descriptive: 3D
    bool IsPreparing();  // 0x8004B0E4, name descriptive: is the stream being prepared
    bool Start(float volume, int frame);         // 0x8004B158: fades the prepared stream in
    void Stop(int frame);                       // 0x8004B1EC

    // Inlined in GameBgm::Execute and LoadBgm. The names are descriptive.
    bool HasFlag(unsigned int flag) const { return (mFlags & flag) == flag; }
    void ClearFlag(unsigned int flag) { mFlags &= ~flag; }

    // Inlined in EnvSeManager::UpdateBgm; the names are descriptive.
    void SetVolume(float volume, int frame) { mHandle.SetVolume(volume, frame); }
    void SetLpf(float value, int frame) { mHandle.SetLpf(value, frame); }

    unsigned int GetSound() const { return mHandle.GetSoundId(); }  // descriptive name, inlined in 0x80488A74

    SoundHandle& GetHandle() { return mHandle; }  // descriptive name, inlined in SongManager::Execute

    int mPrepareState;   // +0x04: PREPARE_ (0x8004B0E4)
    SoundHandle mHandle;  // +0x08
    int mPlayer;         // +0x0C: for SoundManager::GetPlayerParam
    unsigned int mFlags;  // +0x10: bit 0: GameBgm keeps the position when this music stops
};

}  // namespace atn

#endif  // ATN_BGM_H
