#pragma once
#ifndef GAMEVOICE_H
#define GAMEVOICE_H

#include "atn/LH_Binary.h"
#include "atn/LipSyncControl.h"
#include "atn/SoundHandle.h"
#include "atn/Task.h"
#include "atn/Vector3.h"
#include "atn/static_string.h"
#include "atn/static_vector.h"
#include "db/VoiceTable.h"

class CharaTask;

// Character voices, sizeof 0x1F98. Primary vtable 0x8078C690. SetTask and the names of the nested classes are in
// LastWorld_tools.rso; the names of the inlined functions are descriptive.
// The names of the members are descriptive, unless a comment says something else.
class GameVoice : public atn::Task {
public:
    enum { VOICE_MAX = 4 };

    // One sound with the data for the lips of the speaker, sizeof 0x30.
    class Voice {
    public:
        Voice() { Reset(); }  // 0x803E8698

        // Stops the sound. Without keepOwner the lips of the speaker stop as well.
        void Reset(int fadeFrames = 0, int keepOwner = 0);

        atn::SoundHandle mHandle;   // +0x00
        atn::LipSyncData mLipSync;  // +0x04
        atn::LH_Binary mBinary;     // +0x10, file of the lip data
        CharaTask* mOwner;          // +0x18
        atn::Vector3 mPosition;     // +0x1C
        int mFrame;                 // +0x28, frames since the start
        bool mIsPrepared;           // +0x2C, set by GameVoice::PrepareVoice, cleared when the sound is used
        bool mIsLipSyncRequested;   // +0x2D
    };

    // Voice of a battle that waits for its turn, sizeof 0x28.
    class BattleVoice {
    public:
        BattleVoice()
            : mChara(0), mUnk04(0), mVoice(-1), mName(0), mVolume(1.0f), mPriority(0.0f), mIs3D(1), mReplace(0),
              mDelay(0), mFrame(0) {}

        CharaTask* mChara;  // +0x00
        int mUnk04;         // +0x04, only set by the constructor
        int mVoice;         // +0x08, number in the VoiceTable
        const char* mName;  // +0x0C
        float mVolume;      // +0x10
        float mPriority;    // +0x14, never read
        int mIs3D;          // +0x18, the sound has the position of the character
        int mReplace;       // +0x1C, may replace the oldest voice
        int mDelay;         // +0x20, in frames
        int mFrame;         // +0x24
    };

    // Work for a Voice, sizeof 0xE0.
    class Command {
    public:
        enum STATE {
            STATE_NONE,
            STATE_LOAD,
            STATE_RELEASE,
            STATE_PLAY
        };

        // Not used in the game, sizeof 0x38. The type is unknown.
        struct Unk28 {
            Unk28() : mUnk00(0), mUnk04(0), mUnk08(0), mUnk0C(0), mUnk30(0), mUnk34(0) {}

            int mUnk00;                           // +0x00, only set by the constructor
            int mUnk04;                           // +0x04, only set by the constructor
            int mUnk08;                           // +0x08, only set by the constructor
            int mUnk0C;                           // +0x0C, only set by the constructor
            atn::static_string<32, char> mUnk10;  // +0x10, never used
            int mUnk30;                           // +0x30, only set by the constructor
            int mUnk34;                           // +0x34, only set by the constructor
        };

        Command() : mUnk00(0), mVoice(0) { Reset(); }  // 0x803E8820

        void Reset() {
            mState = STATE_NONE;
            mChara = 0;
            mUnk0C = 0;
            mUnk10 = -1;
            mUnk14 = 0.0f;
            mUnk18 = 1;
            mLength = 0;
            mFrame = 0;
            if (mVoice != 0) {
                mVoice->Reset();
                mVoice = 0;
            }
        }

        int mUnk00;         // +0x00, only set by the constructor
        STATE mState;       // +0x04
        CharaTask* mChara;  // +0x08
        int mUnk0C;         // +0x0C, only cleared
        int mUnk10;         // +0x10, never read
        float mUnk14;       // +0x14, only cleared
        int mUnk18;         // +0x18, never read
        int mLength;        // +0x1C, in frames, 0: until the sound ends
        int mFrame;         // +0x20
        Voice* mVoice;      // +0x24
        Unk28 mUnk28;       // +0x28, never used
        int mUnk60[32];     // +0x60, never used
    };

    explicit GameVoice(atn::Task* parent) : atn::Task(parent), mVoiceNum(1) {}
    virtual ~GameVoice();        // slot 0 0x803E8948
    virtual bool Query();        // slot 1 0x803E8A24
    virtual void Execute();  // slot 2 0x803E8A50

    static GameVoice* SetTask(atn::Task* parent);  // 0x803E836C, creates instance_

    // 0x803E907C, name descriptive: sound at a position
    atn::SoundHandle Play(const char* name, const atn::Vector3& position, float volume, int startOffset,
                          int replace);
    // 0x803E9608, name descriptive
    atn::SoundHandle Play(const char* name, float volume, int startOffset, int replace);
    // 0x803E9B7C, name descriptive
    atn::SoundHandle Play(int id, float volume, int startOffset, int replace);
    // 0x803EA09C, name descriptive: voice of a character with moving lips
    atn::SoundHandle PlayCharaVoice(CharaTask* chara, const char* name, int is3D, int replace, int startOffset,
                                    float volume);

    // Plays a voice of a character. The name is descriptive.
    void PlayBattleVoice(CharaTask* chara, int voice, int delay, float volume, float priority);  // 0x803EA77C
    // 0x803EAA7C, name descriptive: another table of voices
    void OpenVoiceMessage(CharaTask* chara, int voice, float priority);
    CharaTask* GetSpeaker();  // 0x803EAC20, name descriptive: the character that speaks a voice of OpenVoiceMessage

    // 0x803EAC3C, name descriptive, called when a TownTpcLoader deletes the character
    void RemoveChara(CharaTask* chara);
    // 0x803EAF60, name descriptive: removes the waiting voices of the character, 0 for all
    void RemoveBattleVoices(CharaTask* chara);

    int PrepareVoice(const char* name, int startOffset);  // 0x803EB038, name descriptive: prepares a voice
    int IsLoading();                                     // 0x803EB234, name descriptive: is a voice loading
    int IsPrepared(const char* name);                    // 0x803EB2A4, name descriptive: is the voice prepared
    int HasPreparedVoice();                              // 0x803EB338, name descriptive: is any voice prepared
    void StopPreparedVoice(const char* name);            // 0x803EB394, name descriptive

    void CancelVoices(int keepOwner, int keepCommands);  // 0x803EB4A8, name descriptive: stops the voices

    Voice* GetCharaVoice(CharaTask* chara, const char* name, int replace);  // 0x803EB668, name descriptive
    // 0x803EB7E4, name descriptive: a voice that is free or has this sound
    Voice* GetFreeVoice(unsigned int id, int replace);

    bool HasFreeVoice();  // 0x803EBA54, name descriptive: can a voice be played

    // 0x803EBAC8, name in LastWorld_tools.rso, likely this one: stops a voice
    void StopAll(int fadeFrames, int keepPrepared);

    bool HasSound(const char* name);     // 0x803EBC04, name descriptive, does the sound exist
    void ClearCommandChara(CharaTask* chara);  // 0x803EBBCC, name descriptive, called when the character is destroyed

    int GetVoiceNum() const { return mVoiceNum; }  // inlined in CanPlaySound; the name is descriptive
    static int GetMax() { return instance_ != 0 ? instance_->GetVoiceNum() : 1; }

    static GameVoice* instance_;  // 0x8087F498

    Voice mVoices[VOICE_MAX];                          // +0x48
    int mUnk108;                                       // +0x108, not set by the constructor, never used
    int mVoiceNum;                                     // +0x10C, 2 in towns, 3 in the multiplayer (0x804D123C), else 1
    atn::static_vector<BattleVoice, 16> mBattleVoices;  // +0x110
    atn::static_vector<Command, 32> mCommands;         // +0x394
};

#endif  // GAMEVOICE_H
