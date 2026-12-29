#pragma once
#ifndef ATN_SOUNDMANAGER_H
#define ATN_SOUNDMANAGER_H

#include <stdlib.h>

#include <boost/function.hpp>

#include "atn/MindowsScopePtr.h"
#include "atn/Sound3dListener.h"
#include "atn/SoundCore.h"
#include "atn/static_string.h"
#include "atn/static_vector.h"

namespace atn {

// All sounds that are playing, sizeof 0x46E8. The names of SetPauseAll, StopAll, StopCategory, StopSoundStream,
// SetPlayerMute, SetCategoryMute and SoundLog are in LastWorld_tools.rso with these parameters; the inline setters
// without an address are named like them.
// Member names without a source in their comment are descriptive.
class SoundManager {
public:
    // Players of the sounds, for SetPlayerVolume. Names from the volumes of SetConfig::SoundConfig.
    enum { PLAYER_BGM = 0, PLAYER_SE = 1, PLAYER_VOICE = 2 };
    // Values of mNextCategory. Names descriptive, from the classes that set them.
    enum {
        CATEGORY_NORMAL = 0,
        CATEGORY_BGM = 1,
        CATEGORY_ENV = 2,
        CATEGORY_EVENT = 3,
        CATEGORY_EVENT_MULTI = 4,  // Event::Manager::mMultiAudio
        CATEGORY_SYSTEM = 5,       // menus and messages
        CATEGORY_GIMMICK = 7,      // from the motions
        CATEGORY_VOICE = 8
    };
    // Flags of SetPauseAll and the functions like it (SoundCore::mPaused): who pauses; a sound goes on when nobody
    // does any more. Names descriptive, from the callers.
    enum {
        PAUSE_HOME_MENU = 1,
        PAUSE_VIEW = 2,          // TacView, the battle view and the tutorials
        PAUSE_EVENT = 4,         // events, and the shops, the save menu and the choice of the members
        PAUSE_ERROR = 8,         // ErrorManager
        PAUSE_SCENE_CHANGE = 0x10,
        PAUSE_CAMP_MENU = 0x20
    };
    // Values of mNextScope. Names descriptive, from GameTask, which makes the first one quiet during the second.
    enum {
        SCOPE_NONE = 0,
        SCOPE_GAME = 1,
        SCOPE_MENU = 2  // the shops, the save menu and the choice of the members
    };
    typedef boost::function<void(SoundCore&)> Function;

    enum {
        PLAYER_MAX = 8,
        CATEGORY_MAX = 32,
        SCOPE_MAX = 16,
        SOUND_MAX = 32
    };

    // One line of the debug output: a sound that was started not long ago.
    class SoundLog {
    public:
        SoundLog() {}

        static_string<128, char> mText;  // +0x00
        unsigned int mSoundId;           // +0x80
        int mFrame;                      // +0x84: frames since the start
        float mVolume;                   // +0x88
        SoundCore* mCore;                // +0x8C
    };

    static void Create();     // 0x800CCBA4, name descriptive
    SoundManager();           // 0x800CCBF8
    virtual ~SoundManager();  // 0x800CDD8C

    // 0x800CDF84, name in LastWorld_tools.rso, likely this one: stops all sounds and keeps the parameters
    void Start();
    // 0x800CE368, name in LastWorld_tools.rso, likely this one: stops all sounds and restores the parameters
    void End();
    void Update();       // 0x800CE6E0, name descriptive: each frame
    void DrawDebug();    // 0x800CECF0, name descriptive: draws the debug output

    void StopAll(int fadeFrames, int keep);                               // 0x800CF45C
    void StopCategory(int category, int fadeFrames, int keep);            // 0x800CF680
    void SetPauseAll(int pause, unsigned int flags, int fadeFrames);      // 0x800CF7DC
    void SetPausePlayer(int player, int pause, unsigned int flags, int fadeFrames);  // 0x800CFA28, name descriptive
    void SetPauseCategory(int category, int pause, unsigned int flags, int fadeFrames);  // 0x800CFBA0, name descriptive
    void StopOwner(const void* owner, int fadeFrames);  // 0x800CFD18, name descriptive: stops the sounds of one owner

    const PlayerParam* GetPlayerParam(int player) const;  // 0x800CFDA0
    const CategoryParam* GetCategoryParam(int category) const;  // 0x800CFDC8, name descriptive: like GetPlayerParam
    // 0x800CFDF0, name descriptive: sets the parameters of the category param.mId
    void SetCategoryParam(const CategoryParam& param);
    void SetScopeParam(const ScopeParam& param);      // 0x800CFFB8, name descriptive: the same for a scope
    void SetPlayerVolume(int player, float volume, int fadeFrames);  // 0x800D0240, name descriptive
    void SetCategoryVolume(int category, float volume, int fadeFrames);  // 0x800D03AC, name descriptive
    void SetScopeVolume(int scope, float volume, int fadeFrames);  // 0x800D0518, name descriptive
    void SetPlayerFxSend(int player, float fxSend);                // 0x800D0684, name descriptive

    int GetStreamSoundNum(int category, int active) const;     // 0x800D089C, name descriptive: number of stream sounds
    void StopSoundStream(int category, int fadeFrames);        // 0x800D0974
    SoundCore* GetEmptySoundBuffer(unsigned int sound);        // 0x800D0AB0: new core for AudioDevice::GetSoundId
    // 0x800D0C1C, name descriptive: 0 if the sound shall not start
    int CanStart(SoundCore* core, float volume);
    void AddLog(SoundCore* core, float volume);                // 0x800D19FC, name descriptive: adds it to the log

    // Inlined in ColliAttrManager::PlaySe; the name is descriptive.
    float GetRandomPitch() const { return 1.0f + (mRandomPitch * ((rand() % 1001) / 1000.0f) - 0.5f * mRandomPitch); }

    const Sound3dListener& GetListener() const { return mListener; }  // inlined in 0x8036103C; the name is descriptive
    // weak at 0x80116E64, name in LastWorld_tools.rso, assigned by elimination
    static SoundManager* Order() { return instance_; }
    // Weak at 0x80116E74, name descriptive.
    void UpdateListener(const Vector3& position, const Vector3& rotation) { mListener.Update(position, rotation); }

    static SoundManager* instance_;  // 0x8087EFE8

private:
    static void OnChangePlayerParam(void* listener, void* value);    // 0x800CB800, name descriptive
    static void OnChangeCategoryParam(void* listener, void* value);  // 0x800CBE8C, name descriptive
    static void OnChangeScopeParam(void* listener, void* value);     // 0x800CC518, name descriptive

    // Inlined; GetPlayerParam and GetCategoryParam are the public versions. The names are descriptive.
    PlayerParam* FindPlayerParam(int player) {
        if (player < 0 || PLAYER_MAX <= player) {
            return 0;
        }
        return &mPlayerParam[player];
    }
    const PlayerParam* FindPlayerParam(int player) const {
        if (player < 0 || PLAYER_MAX <= player) {
            return 0;
        }
        return &mPlayerParam[player];
    }
    CategoryParam* FindCategoryParam(int category) {
        if (category < 0 || CATEGORY_MAX <= category) {
            return 0;
        }
        return &mCategoryParam[category];
    }
    const CategoryParam* FindCategoryParam(int category) const {
        if (category < 0 || CATEGORY_MAX <= category) {
            return 0;
        }
        return &mCategoryParam[category];
    }
    ScopeParam* GetScopeParam(int scope) {
        if (scope < 0 || SCOPE_MAX <= scope) {
            return 0;
        }
        return &mScopeParam[scope];
    }

    void StopCore(const SoundCore* core);  // inlined in SoundManager::CanStart, name descriptive
    void SetPlayerParam(const PlayerParam& param);
    void SetPlayerMute(int player, int mute);
    void SetPlayerPitch(int player, float pitch);
    void SetPlayerLpf(int player, float lpf);
    void SetCategoryMute(int category, int mute);
    void SetCategoryPitch(int category, float pitch);
    void SetCategoryLpf(int category, float lpf);
    void SetCategoryFxSend(int category, float fxSend);
    void SetScopeMute(int scope, int mute);
    void SetScopePitch(int scope, float pitch);
    void SetScopeLpf(int scope, float lpf);
    void SetScopeFxSend(int scope, float fxSend);

public:
    // Call the function for each sound with these parameters; -1 stands for all.
    void ForEachPlayerSound(Function function, int player);                     // 0x800D0DB0, name descriptive
    void ForEachCategorySound(Function function, int category);                 // 0x800D0F34, name descriptive
    void ForEachScopeSound(Function function, int scope);                       // 0x800D10B8, name descriptive
    void ForEachSound(Function function, int player, int category, int scope);  // 0x800D123C, name descriptive

private:
    void AddMindows();  // 0x800D1430, name descriptive: adds the folder "Sound" to the debug menu

public:
    SoundCore mSounds[SOUND_MAX];                  // +0x0004
    Sound3dListener mListener;                     // +0x2984
    int mLastCoreNo;                               // +0x2A0C: index of the core used last
    int mOutputMode;                               // +0x2A10: "OutputMode", also set by BootTask
    float mMasterVolume;                           // +0x2A14: "MasterVolume"
    PlayerParam mPlayerParam[PLAYER_MAX];          // +0x2A18
    PlayerParam mPlayerParamSave[PLAYER_MAX];      // +0x2AD8
    CategoryParam mCategoryParam[CATEGORY_MAX];    // +0x2B98
    CategoryParam mCategoryParamSave[CATEGORY_MAX];  // +0x2E98
    ScopeParam mScopeParam[SCOPE_MAX];             // +0x3198
    ScopeParam mScopeParamSave[SCOPE_MAX];         // +0x3318
    int mEnabled;                                  // +0x3498: "Enabled"
    int mStreamEnabled;                            // +0x349C: "StreamEnabled"
    int m3DSoundEnabled;                           // +0x34A0: "Enabled" of "3DSound", selects 0x800C97F8 in 0x8004AFAC
    float mMaxVolumeDistance;                      // +0x34A4: "MaxVolumeDistance"
    float mUnitDistance;                           // +0x34A8: "UnitDistance"
    float mInteriorSize;                           // +0x34AC: "InteriorSize"
    int mSoundFxEnabled;                           // +0x34B0: "Enabled" of "SoundFx"
    int mSoundFx2DEnabled;                         // +0x34B4: "2D Enabled", 1 while the field menu is open (0x8036E494)
    int mLoadBankEnabled;                          // +0x34B8
    int mCompressor;                               // +0x34BC: "Compressor"
    int mDupLimitFrame;                            // +0x34C0: "DupLimitFrame"
    float mMinimumVolume;                          // +0x34C4: "MinimumVolume"
    int mRefuseSilent;                             // +0x34C8: refuse sounds that are too quiet
    float mRandomPitch;                            // +0x34CC: "RandomPitch", width of the random spread (0x80184548)
    int mNextCategory;                             // +0x34D0: category of the next sound
    int mNextScope;                                // +0x34D4: SCOPE_, scope of the next sound
                                                   // (0x8037D274)
    const void* mNextOwner;                        // +0x34D8: owner of the next sound (0x803A47A4)
    int mDebugLevel;                               // +0x34DC: "DebugLevel"
    static_vector<SoundLog, 32> mSoundLogs;        // +0x34E0
    MindowsScopePtr mMindows;                      // +0x46E4
};

}  // namespace atn

#endif  // ATN_SOUNDMANAGER_H
