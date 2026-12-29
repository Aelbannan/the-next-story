#pragma once
#ifndef ENVSEMANAGER_H
#define ENVSEMANAGER_H

#include "atn/Bgm.h"
#include "atn/ColliBox.h"
#include "atn/LH_Binary.h"
#include "atn/Matrix3x4.h"
#include "atn/MindowsScopePtr.h"
#include "atn/SimpleArray.h"
#include "atn/SoundHandle.h"
#include "atn/Task.h"
#include "atn/Vector3.h"

#include <string.h>

class EnvSeBase;
class EnvSePoint;
struct GameSaveData;

namespace db {
struct LoadingEnvSe;
}

namespace atn {
class Csv;
}

// Game flag that a sound depends on. The name is in LastWorld_tools.rso, whose debug symbols have it directly behind
// EnvSeParam; the sizes of both records fit these members, whose names are descriptive.
struct EnvSeCondition {
    EnvSeCondition() : mIsUsed(0), mIsGlobal(0), mIndex(0), mValue(0) {}

    int mIsUsed;    // +0x00, the sound depends on the flag (0x80360F60)
    int mIsGlobal;  // +0x04, 1: GameTask::GetGlobalFlag, otherwise GetLocalFlag
    int mIndex;     // +0x08
    int mValue;     // +0x0C, value the flag must have
};

// Settings of a sound in the csv file, sizeof 0x54 (constructor inlined in EnvSeManager::EnvSe::EnvSe and
// EnvSeArea::EnvSeArea). The names EnvSeParam and ENVSE_TYPE are in LastWorld_tools.rso, whose debug
// symbols list both behind EnvSe.
struct EnvSeParam {
    // Set by the constructors of the classes and used as index into the names "Point", "Line", "Sphere",
    // "Box", "Global" and "Area" (0x8074B658).
    enum ENVSE_TYPE {
        ENV_SE_TYPE_POINT = 0,
        ENV_SE_TYPE_LINE = 1,
        ENV_SE_TYPE_SPHERE = 2,
        ENV_SE_TYPE_BOX = 3,
        ENV_SE_TYPE_GLOBAL = 4,
        ENV_SE_TYPE_AREA = 5,
        ENV_SE_TYPE_NONE = 6
    };

    explicit EnvSeParam(int type)
        : mType(type),
          mSoundId(0),
          mVolume(1.0f),
          mPosition(0.0f, 0.0f, 0.0f),
          mDistance(0.0f),
          mLpf(0.0f),
          mIsVoice(0) {
        memset(mName, 0, sizeof(mName));
    }

    void Load(atn::Csv* csv);  // 0x80360B40, name descriptive

    int mType;               // +0x00, ENVSE_TYPE
    char mName[0x20];        // +0x04
    unsigned int mSoundId;   // +0x24, looked up from mName (0x80049B74)
    float mVolume;           // +0x28, "Volume"
    atn::Vector3 mPosition;  // +0x2C, "Position"; where the sound is heard, updated by the line, sphere and box
    float mDistance;         // +0x38, "Distance"; the sound plays inside this radius (0x803610C4)
    float mLpf;              // +0x3C, "LPF"
    int mIsVoice;            // +0x40, 1: not played during events, uses the GameVoice (0x8036105C, 0x80360308)
    EnvSeCondition mCondition;  // +0x44
};

// "EnvSeArea" entry of the csv file: a box with its own music, sizeof 0xA8 (constructor 0x8035FDE4, destructor
// 0x8035E2A0, loaded by EnvSeArea::Load). It has no RTTI; the name is the tag in the file.
struct EnvSeArea {
    EnvSeArea()
        : mId(0), mSoundId(0), mParam(EnvSeParam::ENV_SE_TYPE_AREA), mActive(0), mReverbParamId(0), mReverbArg(1.0f) {}

    void Load(atn::Csv* csv);                       // 0x80362FA4, name descriptive
    void CreateMindows(atn::MindowsFolder* parent);  // 0x80363108, name descriptive: folder in the debug menu
    static void OnChangeArea(void* listener, void* value);  // 0x8036324C, name descriptive

    int mId;                          // +0x00
    int mSoundId;                     // +0x04, looked up from the name of mParam (0x8035F3D4)
    EnvSeParam mParam;                // +0x08, mType is ENV_SE_TYPE_AREA
    int mActive;                      // +0x5C, 0 if the game flag of mParam has another value (UpdateArea)
    atn::Box mBox;                    // +0x60, half size, rotation about y and centre
    int mReverbParamId;               // +0x9C, "ReverbParamId"
    float mReverbArg;                 // +0xA0, 1.0f; ChangeReverb does not use it
    atn::MindowsScopePtr mMindows;    // +0xA4
};

// End points of a line: two indices into EnvSeManager::mSounds (0x80361DF4). The name is in
// LastWorld_tools.rso, as the element of a SimpleArray behind that of EnvSeArea, like in EnvSeManager.
struct EnvSeConnection {
    EnvSeConnection() : mStart(0), mEnd(0) {}

    int mStart;  // +0x00
    int mEnd;    // +0x04
};

// Environment sounds, sizeof 0x1B0 (0x8035DF48). Primary vtable 0x80789CB8.
// The names of the members are descriptive, unless a comment says something else.
class EnvSeManager : public atn::Task {
public:
    // Values of mState. Names descriptive, from what each value does.
    enum {
        STATE_NONE = 0, STATE_FADED_OUT = 1, STATE_LOADING_FILE = 2, STATE_LOADING_TASKS = 3, STATE_READY = 4,
        STATE_RUNNING = 5
    };
    // Values of mMusicState. Names descriptive, from what each value does.
    enum {
        MUSIC_NONE = 0, MUSIC_REQUESTED = 1, MUSIC_LOADING = 2, MUSIC_FADE_OUT = 3, MUSIC_FADE_IN = 4,
        MUSIC_CROSS_FADE = 5, MUSIC_DONE = 6
    };
    // State of the area music, three copies (0x8035FF94 fills the last one). sizeof 0x40. The name is in
    // LastWorld_tools.rso, whose debug symbols have it at this place among the types of the members.
    struct EnvSeCommand {
        EnvSeCommand()
            : mSoundId(0), mVolume(1.0f), mLpf(0.0f), mUnk2C(0), mReverbParamId(0), mReverbArg(1.0f), mFrame(0),
              mCrossFade(1) {
            memset(mName, 0, sizeof(mName));
        }

        char mName[0x20];       // +0x00
        int mSoundId;           // +0x20
        float mVolume;          // +0x24
        float mLpf;             // +0x28
        int mUnk2C;             // +0x2C, only set by the constructor
        int mReverbParamId;     // +0x30
        float mReverbArg;       // +0x34, copy of EnvSeArea::mReverbArg
        int mFrame;             // +0x38, frames of the change
        int mCrossFade;         // +0x3C, start the new music while the old one ends
    };

    // Element of mSounds, sizeof 0x5C (0x8035FCB4). LastWorld_tools.rso has SimpleArray<EnvSeManager::EnvSe>.
    struct EnvSe {
        EnvSe() : mTask(0), mParam(EnvSeParam::ENV_SE_TYPE_NONE) {}

        EnvSeBase* mTask;         // +0x00
        EnvSeParam mParam;        // +0x04
        atn::SoundHandle mSound;  // +0x58
    };

    explicit EnvSeManager(atn::Task* parent);  // 0x8035DFB8
    virtual ~EnvSeManager();                   // slot 0 0x8035E314
    virtual bool Query();                      // slot 1 0x8035E524
    virtual void Execute();                    // slot 2 0x8035E550
    virtual void Draw();                       // slot 3 0x8035E5B8

    static EnvSeManager* SetTask(atn::Task* parent);  // 0x8035DF48, creates instance_ when needed
    bool IsLoading();                                 // 0x8035E730, also parses the file
    void Start();                                     // 0x8035E7CC
    // 0x8035E858, name descriptive: fades all sounds and the music out
    void FadeOutAll();
    void LoadRequest(const char* name);               // 0x8035F33C, deletes the old sounds
    EnvSePoint* FindPoint(int number);                  // 0x8035FF44, name descriptive: counts only the points
    void SetMusic(int areaId, int frame, int crossFade);  // 0x8035FF94, name descriptive
    // 0x803601E4, name descriptive: changes the reverb, the second argument is not used
    void ChangeReverb(int reverbParamId, float reverbArg);
    int Play(int index);                              // 0x80360230, name descriptive
    void Stop(int index, int fadeFrames);             // 0x80360504, name descriptive
    void UpdatePosition(int index);                   // 0x8036055C, name descriptive
    void UpdateSound(int index);                      // 0x80360574, name descriptive
    void ChangeVolume(float volume, int frame);       // 0x803605EC, name descriptive, sets mNormalVolume and mVolume
    // 0x803606CC, name descriptive, changes mSoundStopFlags and stops the sounds
    void SetSoundStopFlags(int clear, unsigned int bits, int frame);
    // 0x80360780, name descriptive, changes mMusicStopFlags and stops or starts the music
    void SetMusicStopFlags(int clear, unsigned int bits, int frame);
    // 0x80360848, name descriptive, changes mStreamStopFlags and stops or starts the music
    void SetStreamStopFlags(int clear, unsigned int bits, int frame);
    // 0x803608A4, name descriptive after SaveToFlags: empty, called after a game is loaded
    void LoadFromFlags();
    // 0x803608A8, name descriptive: saves the number of the sound in the global flags
    void SaveToFlags();
    // 0x8036097C, name descriptive: chooses the sound of the loading screen and loads its group
    void LoadLoadingSe(int mapType, int mapId, int mapSubId, int pointId, GameSaveData* data);
    // 0x80360A2C, name descriptive: starts that sound; 1 while its group is loading
    int StartLoadingSe();
    void StopLoadingSe();                             // 0x80360B00, name descriptive: stops that sound

    // Inlined in GameTask::OpenCampMenu and CloseFieldMenu; the name is descriptive.
    void SetAreaState(int areaState) {
        mPrevAreaState = mAreaState;
        mAreaState = areaState;
    }

    // Inlined in EnvSeManager::SetMusic; the names are descriptive.
    int GetAreaId() const { return mAreaId; }
    void SetAreaId(int areaId) {
        mPreviousAreaId = mAreaId;
        mAreaId = areaId;
    }

    // Inlined in GameBgm::Execute; the names are descriptive.
    void ReduceVolumeNow(int frame) {
        mIsVolumeReduced = 1;
        ChangeVolume(mReduceVolume, frame);
    }
    void RestoreVolumeNow(int frame) {
        mIsVolumeReduced = 0;
        ChangeVolume(mNormalVolume, frame);
    }
    int IsVolumeReduced() const { return mIsVolumeReduced; }  // inlined in 0x805A380C, the name is descriptive
    bool IsMusicIdle() const { return mMusicState == MUSIC_NONE; }  // inlined in EnvSeManager::UpdateArea
    bool IsMusicChanging() const {
        bool changing = false;
        if (mMusicState == MUSIC_REQUESTED || mMusicState == MUSIC_LOADING) {
            changing = true;
        }
        return changing;
    }

private:
    // Whether the sound may start now; inlined in EnvSeManager::Play. The name is descriptive.
    int CanPlay(EnvSe& slot);

    // Task of the sound with that number among the sounds of one type. Inlined in EnvSeManager::FindPoint;
    // the name is descriptive.
    EnvSeBase* FindSound(int type, int number) {
        int count = 0;
        for (unsigned int i = 0; i < mSounds.size(); i++) {
            EnvSe& slot = mSounds[i];
            if (slot.mParam.mType == type) {
                if (count == number) {
                    return slot.mTask;
                }
                count++;
            }
        }
        return 0;
    }

    // Inlined in EnvSeManager::SetMusic; the name is descriptive.
    EnvSeArea* FindArea(int id) {
        for (unsigned int i = 0; i < mAreas.size(); i++) {
            EnvSeArea& area = mAreas[i];
            if (area.mId == id) {
                return &area;
            }
        }
        return 0;
    }

    // Inlined in EnvSeManager::LoadRequest; the name is descriptive.
    void DeleteSounds();

    // Inlined in the constructor and in EnvSeManager::UpdateBgm; the name is descriptive.
    void SwapPlayers() {
        mCurrentPlayer = &mPlayers[mNextPlayerIndex];
        mNextPlayerIndex = (mNextPlayerIndex + 1) % 2;
        mNextPlayer = &mPlayers[mNextPlayerIndex];
    }

    void UpdateArea();   // 0x8035EA2C, name descriptive: looks for the area of the listener and changes the music
    void UpdateBgm();    // 0x8035ECCC, name descriptive: runs the change of the music
    void ReadEnvSeFile();  // 0x8035F3D4, name descriptive: reads the csv file and creates the sounds

public:
    static EnvSeManager* instance_;  // 0x8087F418

    atn::LH_Binary mFile;                         // +0x048, csv file
    int mState;                                   // +0x050, STATE_
    atn::SimpleArray<EnvSe> mSounds;              // +0x054
    atn::SimpleArray<EnvSeArea> mAreas;           // +0x05C
    atn::SimpleArray<EnvSeConnection> mLines;     // +0x064
    int mAreaState;                               // +0x06C, UpdateArea chooses the music at 1; the menu sets 4
    int mPrevAreaState;                           // +0x070, value before SetAreaState, never read
    int mMusicWaitFrame;                          // +0x074, frames until the area music is looked at again
    int mSoundStopFlags;                          // +0x078, no sound starts while this is set (0x80360EDC)
    int mMusicStopFlags;                          // +0x07C, reasons to stop all music
    int mStreamStopFlags;                         // +0x080, reasons to stop the streamed music
    int mAreaId;                                  // +0x084, EnvSeArea::mId of the current music
    int mPreviousAreaId;                          // +0x088, previous value of mAreaId
    atn::Bgm mPlayers[2];                         // +0x08C
    atn::Bgm* mCurrentPlayer;                     // +0x0B4, one of the two players
    atn::Bgm* mNextPlayer;                        // +0x0B8, the other one
    int mNextPlayerIndex;                         // +0x0BC, index 0 or 1 of the player in mNextPlayer
    EnvSeCommand mPrevious;                       // +0x0C0
    EnvSeCommand mCurrent;                        // +0x100
    EnvSeCommand mNext;                           // +0x140
    int mMusicState;                              // +0x180, state of the music change
    float mVolume;                                // +0x184, 1.0f
    float mNormalVolume;                          // +0x188, 1.0f
    int mIsVolumeReduced;                         // +0x18C, the volume is mReduceVolume
    float mReduceVolume;                          // +0x190, "ReduceVolume"
    atn::SoundHandle mLoadingSound;               // +0x194, sound of the loading screen
    int mIsLoadingSoundStarted;                   // +0x198, mLoadingSound was started
    int mIsLoadingSoundStopping;                  // +0x19C, set when mLoadingSound is stopped (StopLoadingSe)
    const db::LoadingEnvSe* mLoadingEnvSe;        // +0x1A0, sound of the loading screen, 0 if there is none
    int mDebugLevel;                              // +0x1A4, "DebugLevel"; the sounds are drawn from 1 on
    atn::MindowsScopePtr mMindows;                // +0x1A8
    atn::MindowsFolder* mFolder;                  // +0x1AC, folder "EnvSE", parent of the folders of the sounds
};

#endif  // ENVSEMANAGER_H
