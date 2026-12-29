#pragma once
#ifndef ATN_SOUNDHANDLE_H
#define ATN_SOUNDHANDLE_H

namespace atn {

class SoundCore;
class Vector3;

// Counted reference to a playing sound, sizeof 0x04. All method names are in LastWorld_tools.rso.
class SoundHandle {
public:
    SoundHandle();                                     // 0x800CB360
    SoundHandle(const SoundHandle& other);             // 0x800CB36C
    ~SoundHandle();                                    // 0x800CB3A0, decrements the count at +0xA4 of the core
    SoundHandle& operator=(const SoundHandle& other) {  // weak at 0x803FAE08
        Copy(const_cast<SoundHandle&>(other));
        return *this;
    }

    void Set(SoundCore* core);                // 0x800CB404
    void Copy(SoundHandle& other);            // 0x800CB440, name in LastWorld_tools.rso
    void Release();                           // 0x800CB480, name descriptive: drops the core
    bool IsPaused() const;                    // 0x800CB4C4
    int IsLoading();                          // 0x800CB4EC: is the sound being prepared
    void StartPrepared();                     // 0x800CB504: starts the prepared sound
    void FadeIn(int frame);                   // 0x800CB518
    bool IsFading() const;                    // 0x800CB538, name descriptive: is the sound fading
    bool IsAttachedSound() const;             // 0x800CB58C, name descriptive: has the core a sound
    void SetVolume(float volume, int frame);  // 0x800CB5B4
    void Stop(int fadeFrames, int keep);      // 0x800CB5C8, drops the core unless keep is set
    void SetPause(int pause, unsigned int flags, int fadeFrames);  // 0x800CB640
    void SetFxSend(float sendA, float sendB, float sendC);  // 0x800CB654
    void SetOutputLine(int line);             // 0x800CB668
    void SetPitch(float pitch, int frame);    // 0x800CB688
    void SetLpf(float value, int frame);          // 0x800CB69C
    // 0x800CB6B0, name descriptive: gives a 3D sound a range of its own, see Calc3dParam (0x802B9234)
    void SetSoundRange(float distance, int rangeMode);
    // 0x800CB6C4, name descriptive: position, the zero vector without a core
    const Vector3& GetPosition() const;
    void SetPosition(const Vector3& position);    // 0x800CB6E4
    // 0x800CB6F8, name descriptive: number of the sound (word +0x98 of the core)
    unsigned int GetSoundId() const;

    int IsStreamSound() const;                    // 0x800CB4A4: SoundCore::FLAG_STREAM, 0 without a core

    // Inlined where a handle is tested; the name is descriptive.
    SoundCore* GetCore() const { return mCore; }
    bool HasCore() const { return mCore != 0; }  // weak at 0x803FADF4, name descriptive

private:
    SoundCore* mCore;  // +0x00
};

}  // namespace atn

#endif  // ATN_SOUNDHANDLE_H
