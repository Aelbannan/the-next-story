#ifndef ATN_AUDIODEVICE_H
#define ATN_AUDIODEVICE_H

#include "atn/SimpleVector.h"
#include "atn/Sound3dEngine.h"
#include "atn/Sound3dListener.h"
#include "std/basic_string.h"
#include "std/map.h"

#include <nw4r/snd/snd_AxManager.h>
#include <nw4r/snd/snd_BasicSound.h>
#include <nw4r/snd/snd_DvdSoundArchive.h>
#include <nw4r/snd/snd_FxChorusDpl2.h>
#include <nw4r/snd/snd_FxDelayDpl2.h>
#include <nw4r/snd/snd_FxReverbStdDpl2.h>
#include <nw4r/snd/snd_Sound3DManager.h>
#include <nw4r/snd/snd_SoundArchivePlayer.h>
#include <nw4r/snd/snd_SoundHeap.h>
#include <nw4r/ut/ut_LinkList.h>
#include <revolution/DVD.h>

#include <atomic>

namespace db {
struct ReverbPresetParam;
}

namespace atn {

class SoundCore;

// Sound archive, its player and the effects, sizeof 0x92C. SetSoundHeap__Q23atn11AudioDeviceFUi and
// instance___Q23atn11AudioDevice are listed in LastWorld_tools.rso. Vtable 0x80777520.
// Member names without a source in their comment are descriptive.
class AudioDevice {
public:
    // Group of the sound archive that is loaded into a heap, sizeof 0x54. The type name is in LastWorld_tools.rso
    // (SimpleVector<>), those of the members are descriptive.
    struct LoadBankQueue {
        // Values of mState. Names descriptive: what is being loaded.
        enum { STATE_NEW = 0, STATE_DATA = 1, STATE_WAVE_DATA = 2, STATE_FINISHED = 3, STATE_ERROR = 4 };
        // 0x800465E8
        LoadBankQueue() : mId(0), mRefCount(1), mHeapLevel(0), mState(STATE_NEW), mIsReading(0), mData(0),
            mWaveData(0) {}

        char mName[0x20];                            // +0x00
        unsigned int mId;                            // +0x20: one more than the number in the archive
        int mRefCount;                               // +0x24
        int mHeapLevel;                              // +0x28: state of the heap behind this group
        int mState;                                  // +0x2C: STATE_
        int mIsReading;                              // +0x30
        nw4r::snd::SoundArchive::GroupInfo mInfo;    // +0x34
        unsigned char* mData;                                 // +0x4C
        unsigned char* mWaveData;                             // +0x50
    };

    // Row of the table with the sounds, "rsid.csv", with the crc32 of the name as key. The type name is in
    // LastWorld_tools.rso (std::map<unsigned int,>), those of the members are descriptive.
    struct SoundInfo {
        unsigned int mId;  // +0x00: number of the sound or group in the archive
        int mIsFxSendOff;  // +0x04: last column
    };

    AudioDevice();           // 0x800463FC
    virtual ~AudioDevice();  // 0x800467E4

    static void Create();  // 0x800463A8, the name is descriptive

    int Open(const char* name);         // 0x80046EE0, name descriptive: opens the archive
    void Close();                       // 0x80047628, name descriptive: closes it
    void SetSoundHeap(unsigned int size);  // 0x80047B54
    // 0x80047C74, name descriptive: starts the reverb and the speaker of the remote control
    void StartEffects();
    void StopEffects();                 // 0x80047D20, name descriptive: stops them
    void Update();                      // 0x80047DCC, name descriptive

    // Groups that stay loaded.
    int LoadBankStatic(const char** names, unsigned int num);  // 0x8004829C
    void ReleaseBankStatic();                               // 0x8004895C

    // Groups in the heap of SetSoundHeap.
    int LoadBank(const char* name);      // 0x800489F4: loads one
    int IsLoadingBank(const char* name);  // 0x80048F8C: 1 while the group is loading, without a name any group
    int IsLoadedBank(const char* name);  // 0x80049268: 1 if the group is in the list
    void ReleaseBank(const char* name);  // 0x8004937C: releases one
    void ReleaseBankAll();               // 0x80049654: releases all

    // The single extra group.
    int LoadOneFileSync(const char* name);  // 0x800496C0, name in LastWorld_tools.rso, likely this one: loads it
    int IsLoadingOneFile();             // 0x800498A4, name descriptive: 1 while it is loading
    void ReleaseOneFile();              // 0x800498D4: releases it

    unsigned int GetOutputMode();                         // 0x800499D0, name descriptive
    void SetOutputMode(nw4r::snd::OutputMode mode);       // 0x800499F4, name descriptive
    float GetMasterVolume();                              // 0x80049A28, name descriptive: main volume
    void SetMasterVolume(float volume);                   // 0x80049AAC, name descriptive

    // 0x80049AE4, name descriptive
    int StartSound(nw4r::snd::SoundHandle* handle, unsigned int sound,
                   const nw4r::snd::SoundStartable::StartInfo* info);
    // 0x80049B08, name descriptive: only prepares the sound
    int PrepareSound(nw4r::snd::SoundHandle* handle, unsigned int sound,
                     const nw4r::snd::SoundStartable::StartInfo* info);
    bool IsStreamSound(unsigned int sound);  // 0x80049B2C, name descriptive: whether the sound is a stream

    // One more than the number of a sound, or 0 if there is none with this name. The name is descriptive.
    unsigned int GetSoundId(const char* name);  // 0x80049B74
    int IsFxSendOff(const char* name);  // 0x80049C3C, name descriptive: last column of the table
    const char* GetSoundName(unsigned int sound) const;  // 0x80049CDC: name of a sound
    // Not in the original. The largest number of a sound, as they start at 1. 0 without an archive.
    unsigned int GetSoundCount() const { return mIsOpen != 0 ? mArchive.GetSoundCount() : 0; }
    unsigned int GetBankId(const char* name);       // 0x80049D74, name descriptive: like GetSoundId for a group
    // 0x80049E3C, always 1; called before a sound starts, the result is not used
    int fn_80049E3C(unsigned int sound);
    float CalcVolume(SoundCore* core);              // 0x80049E44, name descriptive

    // 0x80049E54, name descriptive: adds settings of the reverb
    void AddReverbPreset(const db::ReverbPresetParam* info);
    void ClearReverbPresets();                      // 0x8004A03C, name descriptive: removes them
    void SetReverbPreset(int id);                   // 0x8004A1D4: uses the settings with this number, 0 for none
    // 0x8004A2CC: switches the reverb off and on, frame in 1/30 s
    void SetPauseSoundFx(int isOff, unsigned int mask, int frame);
    void SetCompressor(int isOn);                   // 0x8004A388, name descriptive
    void ReadSoundTable(const char* path);          // 0x8004A3FC, name descriptive
    // 0x8004A660, name in LastWorld_tools.rso, assigned by its use, empty in the game
    void CreateDebugSoundNameTable();

    // Inlined in Event::Manager::CreateVoiceList; the name is descriptive.
    bool HasSound(const char* name) { return GetSoundId(name) - 1 != -1; }

    // The same for a group, inlined in SE::LoadBank, ReleaseBank and LoadExtraBank; the name is descriptive.
    bool HasGroup(const char* name) { return GetBankId(name) - 1 != -1; }

    // Inlined in Bgm::Load; the name is descriptive.
    bool IsOpen() const { return mIsOpen != 0; }

    static AudioDevice* Order() { return instance_; }  // name in LastWorld_tools.rso, assigned by elimination

    // SoundManager and GameTask use some of the members below.
    typedef std::map<unsigned int, SoundInfo> SoundInfoMap;
    typedef std::map<unsigned int, const char*> NameMap;
    typedef std::map<int, nw4r::snd::detail::FxReverbStdParam> ReverbMap;

    // Inlined in AudioDevice::IsLoadingBank; the name is descriptive.
    int IsLoadingCommon() const {
        for (const LoadBankQueue* group = mCommonGroups.begin(); group != mCommonGroups.end(); ++group) {
            if (group->mState != LoadBankQueue::STATE_FINISHED && group->mState != LoadBankQueue::STATE_ERROR) {
                return 1;
            }
        }
        return 0;
    }

    // Descriptive name.
    bool IsLoadingExtra() const { return mIsLoadingExtra != 0; }

    // Path and language of the open archive. The name is in LastWorld_tools.rso, assigned by elimination.
    struct InitData {
        InitData() : mLang(-1) {}

        int mLang;          // +0x00
        std::string mPath;  // +0x04
    };

    int mIsOpen;                           // +0x04: set once the sound archive is open (0x80049C08)
    nw4r::snd::DvdSoundArchive mArchive;          // +0x08
    unsigned char* mHeader;                       // +0x194
    unsigned char* mLabelData;                    // +0x198
    DVDFileInfo mFileInfo;                        // +0x19C: copy of that of the archive
    nw4r::snd::SoundArchivePlayer mPlayer;        // +0x1D8
    unsigned char* mPlayerBuffer;                 // +0x2C4
    unsigned char* mStreamBuffer;                 // +0x2C8
    nw4r::snd::SoundHeap mCommonHeap;             // +0x2CC
    unsigned char* mCommonHeapBuffer;             // +0x2F8
    unsigned int mCommonHeapSize;                 // +0x2FC
    nw4r::snd::SoundHeap mHeap;                   // +0x300
    unsigned char* mHeapBuffer;                   // +0x32C
    nw4r::snd::SoundHeap mExtraHeap;              // +0x330
    unsigned char* mExtraHeapBuffer;              // +0x35C
    unsigned int mExtraHeapSize;                  // +0x360
    nw4r::snd::Sound3DManager m3dManager;         // +0x364
    unsigned char* m3dManagerBuffer;              // +0x390
    SimpleVector<LoadBankQueue> mGroups;          // +0x394
    SimpleVector<LoadBankQueue> mCommonGroups;    // +0x3A0
    LoadBankQueue mExtraGroup;                    // +0x3AC
    int mIsLoadingCommon;                         // +0x400
    int mIsLoadingExtra;                          // +0x404
    int mReverbEnabled;                           // +0x408: the reverb is used
    int mReverbOffMask;                           // +0x40C: reasons for switching the reverb off
    nw4r::snd::FxReverbStdDpl2 mReverb;           // +0x410
    nw4r::snd::FxChorusDpl2 mChorus;              // +0x640
    nw4r::snd::FxDelayDpl2 mDelay;                // +0x7C4
    ReverbMap mReverbParams;                      // +0x8AC
    int mReverbId;                                // +0x8BC: settings in use
    int mLastReverbId;                            // +0x8C0: settings before the last change
    unsigned char* mReverbBuffer;                 // +0x8C4
    unsigned int mReverbBufferSize;               // +0x8C8
    int mIsCompressorOn;                          // +0x8CC
    SoundInfoMap mSoundInfos;                     // +0x8D0
    int mHasSoundInfos;                           // +0x8E0
    char* mUnk8E4;                                // +0x8E4: only deleted, never set
    NameMap mSoundNames;                          // +0x8E8: name of a sound
    NameMap mUnk8F4;                              // +0x8F4, never read
    Sound3dEngine mEngine;                        // +0x900
    InitData mInitData;                           // +0x91C

    static AudioDevice* instance_;  // 0x8087EE90
};

} // namespace atn

// For nw4r::snd::DvdSoundArchive and nw4r::snd::SoundArchive, which the game builds itself. The names are descriptive.
extern std::atomic<int> gArchiveReadDone;  // 0x8087EE80: a read of DvdSoundArchive has ended
extern int gArchiveReadResult;      // 0x8087EE84: its result
extern unsigned int* gStreamDirFlags;  // 0x8087EE88: one bit for each file whose fourth column is above 0
extern char* gStreamDirectory;      // 0x8087EE8C: "stream"

void WaitDvdRead();                               // 0x80046228, name descriptive: called while a read is not finished
void OnDvdRead(s32 result, DVDFileInfo* info);    // 0x80046398, name descriptive: a read is finished

#endif // ATN_AUDIODEVICE_H
