// Event::Sequence: atn::Task and Event::Node (+0x48) are its bases in the RTTI (0x80794408).
#pragma once
#ifndef EVENT_SEQUENCE_H
#define EVENT_SEQUENCE_H

#include "boost/shared_ptr.h"

#include "Event/CommonData.h"

#include "Event/Action.h"
#include "Event/AnimationData.h"
#include "Event/CameraData.h"
#include "Event/DummyData.h"
#include "Event/EffectData.h"
#include "Event/ModelData.h"
#include "Event/MotionData.h"
#include "Event/MovieData.h"
#include "Event/Node.h"
#include "Event/Path.h"
#include "Event/PoseData.h"
#include "Event/StringData.h"
#include "GameMessage.h"
#include "atn/BezierCubicCurve.h"
#include "atn/MathConstant.h"
#include "atn/LoadMotionSet.h"
#include "atn/SimpleArray.h"
#include "atn/SoundHandle.h"
#include "atn/Task.h"
#include "atn/Vector3.h"
#include "atn/static_string.h"
#include "std/basic_string.h"
#include "std/vector.h"

class GameMessageWindow;
struct GameMessage;

namespace Event {

class Actor;
class Dialog;
class Label;

class Section;

// sizeof 0x4C.
class Cut : public Node {
public:
    // Values of mSkip. Names from GetSkipTypeName.
    enum { SKIP_NONE = 0, SKIP_NEXT = 1, SKIP_ALL = 2, SKIP_FAST = 3 };
    // Values of mInEffect and mOutEffect. Names descriptive, from Sequence::UpdateFade.
    enum { EFFECT_NONE = 0, EFFECT_BLACK = 1, EFFECT_WHITE = 2, EFFECT_CAPTURE = 3 };
    // Values of mId that the code asks for. The numbers in the names are those of the names in the event files, like
    // "Cut08" for 7.
    enum {
        CUT_EMBRACE_08 = 7,       // db::EVENT_EMBRACE, the last two cuts
        CUT_EMBRACE_09 = 8,
        CUT_LAST_COMBO_15 = 14,   // db::EVENT_LAST_COMBO
        CUT_LEAD_FRIENDS_01 = 0,  // db::EVENT_LEAD_FRIENDS
        CUT_STAFF_ROLL_04 = 3     // db::EVENT_STAFF_ROLL
    };
    Cut(Sequence* sequence, int id);  // 0x8053AFBC
    int GetNextCutId() const;              // 0x8053B02C, name descriptive: number of the next cut, -1 if there is none
    Label* AddLabel(int id);               // 0x8053B034: adds a label, -1 takes the next free number
    Section* AddSection(int type);         // 0x8053B82C, name descriptive
    const char* GetSkipTypeName(int type) const;  // 0x8053C128, name descriptive: name of a kind of skipping

    // Turns off parts of the automatic light (0x8048F9B0). The name is in LastWorld_tools.rso, assigned by elimination.
    struct LightCommandInfo {
        LightCommandInfo(unsigned char sun, unsigned char point, unsigned char spot, unsigned char ambient)
            : mSun(sun), mPoint(point), mSpot(spot), mAmbient(ambient) {}

        unsigned char mSun;      // +0x00, "light.sun": the first three belong to the first light
        unsigned char mPoint;    // +0x01, "light.point"
        unsigned char mSpot;     // +0x02, "light.spot"
        unsigned char mAmbient;  // +0x03, "light.ambient": ambient light
    };
    const LightCommandInfo& GetLightCommandInfo() const { return mLightCommandInfo; }  // 0x8048FC30, name descriptive

    Sequence* mSequence;     // +0x08
    int mId;                 // +0x0C, "id"
    int mSkip;               // +0x10, "skip": 0 to 3, what a skip does (Event::Manager::ExecCommands)
    int mCinematic;          // +0x14, "cinematic": shows the black mask (Event::Manager::UpdateBlackMask)
    int mInEffect;           // +0x18, "in_effect"
    int mInDuration;         // +0x1C, "in_duration"
    int mOutEffect;          // +0x20, "out_effect"
    int mOutDuration;        // +0x24, "out_duration"
    int mNextCut;            // +0x28, "next_cut"
    int mLength;             // +0x2C, "length": length in frames
    std::vector<boost::shared_ptr<Label> > mLabels;      // +0x30
    std::vector<boost::shared_ptr<Section> > mSections;  // +0x3C
    LightCommandInfo mLightCommandInfo;                  // +0x48: from the actions TYPE_LIGHT_ of ActionType

    int GetLength() const { return mLength; }
    // Inlined twice in DebugDisplay::DrawCuts, the name is descriptive.
    const char* GetSkipName() const { return GetSkipTypeName(mSkip); }
    int GetId() const { return mId; }  // weak at 0x80221E00, name descriptive
    int GetLabelCount() const { return mLabels.size(); }
    Label* GetLabel(int index) const { return HasLabel(index) ? mLabels[index].get() : 0; }
    bool HasLabel(int index) const { return index >= 0 && index < (int)mLabels.size(); }
    int GetSectionCount() const { return mSections.size(); }
    Section* GetSection(int index) const { return HasSection(index) ? mSections[index].get() : 0; }
    bool HasSection(int index) const { return index >= 0 && index < (int)mSections.size(); }
};

// Named place of a Cut, sizeof 0x14 (0x8053C6A8).
class Label : public Node {
public:
    Label(Cut* cut, int id);  // 0x8053C6A8

    Cut* mCut;   // +0x08
    int mId;     // +0x0C, "id"
    int mFrame;  // +0x10, "frame"
};

// The resources of one kind in a sequence, sizeof 0x10. The class name is in LastWorld_tools.rso.
template <typename T>
class DataManager {
public:
    DataManager() : mSequence(0) {}

    // Inlined in ReadMotionId.
    T* Add(const char* name, int id);
    void SetSequence(Sequence* sequence);
    // Inlined in Event::Sequence::LoadResources, ReleaseResources and IsPrepareComplete; the names are descriptive.
    void Load() {
        for (int i = 0; i < (int)mData.size(); i++) {
            mData[i].load();
        }
    }
    void Release() {
        for (int i = 0; i < (int)mData.size(); i++) {
            mData[i].release();
        }
    }
    int Check() const {
        for (int i = 0; i < (int)mData.size(); i++) {
            if (!mData[i].check()) {
                return 0;
            }
        }
        return 1;
    }
    T* Find(int id);

    const T* Find(int id) const;

    // Not in the game, see Sequence::ReserveData.
    void Reserve(int count) { mData.reserve(count); }
    void Resize(int count);  // not in the game, see Sequence::ResizePaths
    int GetCount() const { return mData.size(); }
    T& operator[](int index) { return mData[index]; }

private:
    std::vector<T> mData;  // +0x00
    Sequence* mSequence;   // +0x0C: set at the end of the constructor of Sequence (0x805436FC)
};

template <typename T>
T* DataManager<T>::Find(int id) {
    for (int i = 0; i < (int)mData.size(); i++) {
        if (id == mData[i].GetId()) {
            return &mData[i];
        }
    }
    return 0;
}

template <typename T>
const T* DataManager<T>::Find(int id) const {
    for (int i = 0; i < (int)mData.size(); i++) {
        if (id == mData[i].GetId()) {
            return &mData[i];
        }
    }
    return 0;
}

// These are outside of the class: SetSequence and Add are at the end of Sequence.cpp in reversed order (0x8054310C to
// 0x805436FC), Find is the last function of ActionActor.cpp (0x8055A404) and
// the const one of DebugDisplay.cpp (0x802249EC).
template <typename T>
T* DataManager<T>::Add(const char* name, int id) {
    mData.push_back(T(mSequence, name, id));
    return &mData.back();
}

template <typename T>
void DataManager<T>::Resize(int count) {
    mData.resize(count);
}

template <typename T>
void DataManager<T>::SetSequence(Sequence* sequence) {
    mSequence = sequence;
}

// The members follow the constructor 0x8053D0F8 and the destructor; sizeof 0x2C8. In the member comments of this file a
// quoted word is one of the parameter tables or of the debug texts; the other names are descriptive.
class Sequence : public atn::Task, public Node {
public:
    // Bit of the ids that Jump gets: the number of a cut and not that of a label. The name is descriptive.
    enum { ID_CUT = 0x8000 };
    // Values of mType. Names from GetTypeName.
    enum { TYPE_MAIN = 1, TYPE_BACKGROUND = 2, TYPE_IN_GAME = 3 };
    // Element of mCurves, sizeof 0x24. The name is in LastWorld_tools.rso; the size of its record in the debug symbols
    // is that of two members "id" and "curve".
    struct BezierCurve {
        int mId;                       // +0x00
        atn::BezierCubicCurve mCurve;  // +0x04
    };

    // The name is in LastWorld_tools.rso, whose debug symbols have it at this place.
    union Flag {
        struct {
            unsigned int mReadAtOnce : 1;             // the file is read at once into mFileBuffer
            unsigned int mIsLoaded : 1;               // the resources are requested
            unsigned int mPauseRequested : 1;         // 0x8054FAD8 has to be called (0x80487C3C)
            unsigned int mEmptyHands : 1;             // "emptyHands": starts as 1
            unsigned int mCustomFov : 1;              // "customFov": starts as 1
            unsigned int mDeleteTasks : 1;            // the resources delete their tasks
            unsigned int mReleaseRequested : 1;       // the resources are released in the next Draw
            unsigned int mBgm : 1;                    // "bgm"
            unsigned int mCEvent : 1;                 // "c-event": the speaking actor is taken from mDialog
            unsigned int mBackupLoc : 1;              // "backup_loc"
            unsigned int mPrepareWhenLoaded : 1;      // the resources are requested as soon as the file is loaded
            unsigned int mPlayWhenReady : 1;          // plays as soon as it is ready
            unsigned int mIsPackLoading : 1;          // mPack is being loaded
            unsigned int mIsCameraFree : 1;           // cleared while ActionCheck waits
            unsigned int mSoundPrepared : 1;          // the sounds are prepared (0x8047EA34)
            unsigned int mKeepActors : 1;             // the actors are kept at the end
            unsigned int mActorReleaseRequested : 1;  // the kept actors are released in the next Draw
            unsigned int mRest : 15;
        };
        unsigned int mAll;  // all of them
    };

    // Map of the event, sizeof 4. The name is in LastWorld_tools.rso, assigned by elimination.
    struct MapInfo {
        MapInfo() : mId(0), mType(0), mSub(0) {}  // 0x8053D3FC
        MapInfo(unsigned short id, unsigned char type, unsigned char sub) : mId(id), mType(type), mSub(sub) {}

        unsigned short mId;    // +0x00
        unsigned char mType;   // +0x02
        unsigned char mSub;    // +0x03
    };

    // Effect that goes on after its action, sizeof 8. The class name is in LastWorld_tools.rso.
    struct ContinueEffectData {
        int mEffectId;  // +0x00
        int mGroup;     // +0x04
    };

    // Text on the screen, sizeof 0x24. The class name is in LastWorld_tools.rso.
    struct Text {
        // Bits of mFlags. Names descriptive.
        enum {
            FLAG_OUTLINE = 1,
            FLAG_SHADOW = 2,
            FLAG_STAY = 0x01000000,       // until the next text
            FLAG_NO_FADE_IN = 0x02000000  // after a text with FLAG_STAY
        };
        void Clear() {  // 0x8053D488
            mMessage = 0;
            mStart = mLength = mY = 0.0f;
            mX = 0.5f;
            mLayout = 0;
            mAlign = 0;
            mColor = 0xFFFFFFFF;
            mFlags = 0;
        }

        const GameMessage* mMessage;  // +0x00
        float mStart;           // +0x04: frames
        float mLength;          // +0x08
        float mX;               // +0x0C: part of the screen
        float mY;               // +0x10
        int mLayout;            // +0x14, "layout": if it and mAlign are 0, the text depends on SetConfig +0x78
        int mAlign;             // +0x18: atn::TextAnimation::ALIGN_
        unsigned int mColor;    // +0x1C
        unsigned int mFlags;    // +0x20: 1 outline, 2 shadow, and the FLAG_ bits
    };

    // Jump that the next update makes. The class name is in LastWorld_tools.rso, the members are descriptive.
    struct Transition {
        // Values of mType. Names descriptive, from what each value does.
        enum {
            TYPE_NONE = 0,
            TYPE_JUMP = 1,  // goes to the frame at once
            TYPE_SKIP = 2   // carries out what lies between
        };
        int mType;   // +0x00
        int mCut;    // +0x04
        int mFrame;  // +0x08
    };

    // The names are those of GetStateName.
    enum State {
        STATE_ERROR = 0,
        STATE_CREATED = 1,
        STATE_LOADING_XML = 2,
        STATE_LOADING_BIN = 3,
        STATE_LOADED = 4,
        STATE_UNPREPARED = 5,
        STATE_PREPARING = 6,
        STATE_STOP = 7,
        STATE_READY = 8,
        STATE_PLAY = 9,
        STATE_PLAYING = 10,
        STATE_PAUSE = 11,
        STATE_PAUSED = 12,
        STATE_FINISH = 13,
        STATE_FINISHED = 14
    };

    // Kinds of resources, in the order of the members. Not proven, see ReserveData.
    enum DataKind {
        DATA_MOTION,
        DATA_ANIMATION,
        DATA_EFFECT,
        DATA_MODEL,
        DATA_DUMMY,
        DATA_STRING,
        DATA_CAMERA,
        DATA_POSE,
        DATA_MOVIE,
        DATA_PATH,
        DATA_ACTOR
    };

    Sequence(atn::Task* parent);  // 0x8053D0F8
    virtual ~Sequence();          // 0x8053E6E4
    virtual bool Query();         // 0x8053E8C4
    virtual void Execute();       // 0x8053F114
    virtual void Draw();          // 0x8053F4F4

    static Sequence* SetTask(atn::Task* parent);  // 0x8053E870

    void SetState(int state);               // 0x8053E8CC
    void StartEvent();  // 0x8053E8D4, name descriptive: prepares the game for the start of the event
    void EndEvent();                        // 0x8053ED50, name descriptive: takes that back
    void RestoreActors();  // 0x8053EF74, name descriptive: lets the actors and the other characters go on
    void UpdateState();                     // 0x8053F1B8, name descriptive: updates the state
    void Prepare();                         // 0x8053F6F0, name descriptive: begins to load the resources
    void LoadResources();                   // 0x8053F81C, name descriptive: requests them
    int IsPrepareComplete();                // 0x80540120: are all of them ready
    void RequestRelease(int keepActors);    // 0x80540668, name descriptive: releases them in the next Draw
    void RequestActorRelease();             // 0x805406A4, name descriptive: releases the kept actors in the next Draw
    void ReleaseResources(int deleteTasks);  // 0x805406C0, name descriptive: releases the resources
    Cut* AddCut();                          // 0x80540A0C
    void ReserveData(DataKind kind, int count);  // removed by the linker: asks for the memory of the resources
    int GetCutIndex(const Cut* cut) const;  // 0x8054119C: -1 if it is not in the list
    // Goes to the last frame of the current cut. Inlined in Event::Manager::ExecCommands and SkipDialogCut,
    // the name is descriptive.
    void SkipCurrentCut() {
        Cut* cut = GetCurrentCut();
        if (cut != 0) {
            SkipToFrame(GetCutIndex(cut), cut->mLength);
        }
    }
    // The version for a const sequence, which DebugDisplay uses, and the other one.
    const Cut* GetCurrentCut() const;       // 0x805411E0, name descriptive
    Cut* GetCurrentCut();                   // 0x80541214
    void SetCurrentCutIndex(int cut);       // 0x80541248
    Label* FindLabel(int id) const;         // 0x805412AC
    void Jump(int id);                      // 0x80541370, name descriptive: jumps to a label, or to a cut with ID_CUT
    void JumpToLabel(const Label* label);    // inlined in Event::Sequence::Jump, the name is descriptive
    void JumpToCut(int cut, int frame);     // 0x80541524, name descriptive
    void SkipToFrame(int cut, int frame);   // 0x80541538, name descriptive: runs the actions in between
    void SetText(int index, const GameMessage* message, int layout, int align, unsigned int color, unsigned int flags,
                 float start, float length, float x, float y);  // 0x8054154C
    void DrawText(const wchar_t* text, float x, float y, float alpha, int layout, int align, unsigned int color,
                  unsigned int flags);                      // 0x8054158C
    // 0x80541BDC, name descriptive: position in the world
    atn::Vector3 ToWorldPosition(const atn::Vector3& position) const;
    // 0x80541C98, name descriptive: direction in the world
    atn::Vector3 ToWorldDirection(const atn::Vector3& direction) const;
    float ToWorldAngle(float angle) const;  // 0x80541CF4, name descriptive
    // 0x80541D00, name descriptive: has it an actor of a character; 1 npc, 2 enemy, 3 friend
    int HasCharaActor(int kind, int id);
    void MarkUnusedActors();                // 0x80541F1C, name descriptive: marks the actors without a section
    void AddCurve(int id, const atn::BezierCubicCurve& curve);  // 0x80542050
    atn::BezierCubicCurve* FindCurve(int id);         // 0x80543064
    void SetContinueEffect(unsigned int index, int effectId, int group);  // 0x805430A4
    int GetContinueEffect(unsigned int index, int effectId);              // 0x805430C0: -1 if it has another effect
    void ResizePaths(int count);  // removed by the linker

    // In the file that runs the actions (0x8054E578).
    void Play();                            // 0x8054F9E0: plays
    void Pause();                           // 0x8054FAD8: pauses
    void Stop(int keepActors);              // 0x8054FB14: stops
    void RestoreKeptActors();               // 0x8054FBCC, name descriptive: lets the kept actors go on
    void ExecTransition(int stopActions);   // 0x8054FBE4, name descriptive: makes the jump of mTransition
    void UpdateFade();                      // 0x8054FFE4, name descriptive: fades of the current cut
    // 0x805501E0, name descriptive: sets the action that stops the time, or null
    void SetWaitingAction(Action* action);
    void UpdateActions();                   // 0x80550258, name descriptive: runs the actions of the current frame
    void StopActions();                     // 0x80550A7C, name descriptive: stops the actions of the current frame
    void SkipToEnd();                       // 0x80550CE4, name descriptive
    int RunWaitingAction();
    // Is the frame one of those between the last update and this one. Inlined in Event::Sequence::UpdateActions,
    // the name is descriptive.
    bool IsPassed(float frame) const { return frame >= mLastFrame - 0.00001f && frame < mFrame; }

    MapInfo GetMapInfo() const { return mMapInfo; }
    int GetState() const { return mState; }  // inlined; the name is descriptive
    int GetId() const { return mId; }  // 0x8047E5D4, name descriptive
    // 0x8047F400, name descriptive: has it ended
    bool IsFinished() const { return GetState() == 13 || GetState() == 14; }

    // Inlined in Event::PostSequence::Execute; the name is descriptive.
    bool IsPaused() const { return GetState() == 11 || GetState() == 12; }

    // The first cut of a sequence that may be missing. Inlined in Event::FindMultiAudioAction,
    // Event::Manager::PrepareMultiAudio and PrepareResumeMultiAudio; the name is descriptive.
    static Cut* GetFirstCut(Sequence* sequence) { return sequence != 0 ? sequence->FindCut(sequence->mStartCut) : 0; }
    // Inlined in Event::Manager::Play; null outside of the list.
    Cut* GetCut(int index) const {
        return 0 <= index && index < (int)mCuts.size() ? mCuts[index].get() : 0;
    }
    Cut* FindCut(int id) const {
        for (int i = 0; i < (int)mCuts.size(); i++) {
            if (id == mCuts[i]->GetId()) {
                return mCuts[i].get();
            }
        }
        return 0;
    }
    // The next six are inlined in ReadSequence and ReadMessageFile.
    void SetMessageFile(const char* text) { mMessageFile = text; }
    void SetBackupLoc(int on) { mFlag.mBackupLoc = on != 0; }
    void SetCEvent(int on) { mFlag.mCEvent = on != 0; }
    void SetBgm(int on) { mFlag.mBgm = on != 0; }
    void SetCustomFov(int on) { mFlag.mCustomFov = on != 0; }
    void SetEmptyHands(int on) { mFlag.mEmptyHands = on != 0; }
    bool IsPlayWhenReady() const { return mFlag.mPlayWhenReady == 1; }
    int GetKeepActors() const { return mFlag.mKeepActors; }
    int GetCutNum() const { return mCuts.size(); }
    unsigned int GetFileSize() const;  // 0x80575F10, name descriptive: size of the file, 0 while it is loaded
    const char* GetFileData();                                  // 0x80575F70, name descriptive
    void FreeFile();                                            // 0x80575FD0, name descriptive: frees the file
    // 0x80576034: reads the file with the name "event2/x.event"; direct also goes to Manager::RequestMap.
    void Import(const char* name, unsigned long direct);
    std::string GetXmlName(const char* name) const;             // removed by the linker
    void SetLightCommandInfos();  // 0x8057625C, name descriptive: sets the LightCommandInfo of all cuts
    void CreateFromBinary(const char* name, unsigned long direct);  // reads the file of the sequence
    // name descriptive: makes the sequence from the loaded file
    bool CreateFromFileData();
    // The texts of the state and the kind, names descriptive.
    const char* GetTypeName() const {
        switch (mType) {
        case TYPE_MAIN:
            return "main";
        case TYPE_BACKGROUND:
            return "background";
        case TYPE_IN_GAME:
            return "in_game";
        }
        return 0;
    }
    const char* GetStateName() const {
        switch (mState) {
        case STATE_ERROR:
            return "error";
        case STATE_CREATED:
            return "created";
        case STATE_LOADING_XML:
            return "loading xml";
        case STATE_LOADING_BIN:
            return "loading bin";
        case STATE_LOADED:
            return "loaded";
        case STATE_UNPREPARED:
            return "unprepared";
        case STATE_PREPARING:
            return "preparing";
        case STATE_STOP:
            return "stop";
        case STATE_READY:
            return "ready";
        case STATE_PLAY:
            return "play";
        case STATE_PLAYING:
            return "playing";
        case STATE_PAUSE:
            return "pause";
        case STATE_PAUSED:
            return "paused";
        case STATE_FINISH:
            return "finish";
        case STATE_FINISHED:
            return "finished";
        }
        return 0;
    }
    int IsCameraFree() const { return mFlag.mIsCameraFree; }  // weak at 0x80116B98, name descriptive
    float GetFrame() const { return mFrame; }
    int GetWaitMode() const { return mWaitMode; }
    atn::Vector3 GetOrigin() const { return mOrigin; }
    atn::Vector3 GetPos() const { return mPos; }
    atn::SoundHandle* GetEnvSound(unsigned int index) { return index <= 3 ? &mEnvSounds[index] : 0; }

    int mType;                                   // +0x050, "type"
    int mWaitMode;                               // +0x054, "wait_mode": 0
    MapInfo mMapInfo;                            // +0x058: 0
    std::vector<int> mTownBlocks;                // +0x05C: pairs of numbers of town blocks (Event::Manager::CreateMap)
    std::string mMessageFile;                    // +0x068, "messageFile"
    char mSoundBank[0x20];                       // +0x074: a name, the constructor copies the string 0x8075E148
    int mStartCut;                               // +0x094, "start_cut": 0
    Flag mFlag;                                  // +0x098
    atn::Vector3 mOrigin;                        // +0x09C, "origin_xyz": subtracted from positions of the event data
    atn::Vector3 mPos;                           // +0x0A8, "pos_xyz": added after the rotation
    float mOrientation;                          // +0x0B4, "angle_y": rotation about Y
    std::vector<boost::shared_ptr<Cut> > mCuts;  // +0x0B8
    DataManager<MotionData> mMotions;            // +0x0C4
    DataManager<AnimationData> mAnimations;        // +0x0D4
    DataManager<EffectData> mEffects;            // +0x0E4
    DataManager<ModelData> mModels;              // +0x0F4
    DataManager<DummyData> mDummies;             // +0x104
    DataManager<StringData> mStrings;            // +0x114: names of sounds and of locators
    DataManager<CameraData> mCameras;            // +0x124
    DataManager<PoseData> mPoses;                // +0x134
    DataManager<MovieData> mMovies;                // +0x144
    DataManager<Path> mPaths;                    // +0x154
    DataManager<Actor> mActors;                    // +0x164
    atn::SoundHandle mEnvSounds[4];              // +0x174
    std::vector<BezierCurve> mCurves;            // +0x184
    int mId;                                     // +0x190, "id": number of the event
    int mState;                                  // +0x194, "state"
    float mFrame;                                // +0x198, "Frame: cur": current frame
    float mLastFrame;                            // +0x19C
    int mCurrentCutIndex;                        // +0x1A0
    int mLastCutIndex;                           // +0x1A4: -1
    int mMaxLabelId;                             // +0x1A8: highest number of a label
    int mNotifyFlag;                             // +0x1AC
    Transition mTransition;                      // +0x1B0
    Actor* mCurrentActor;                        // +0x1BC: 0, actor of the section whose actions run
    Action* mWaitingAction;                      // +0x1C0: 0, action that stops the time (0x805501E0)
    atn::LH_Binary mFile;                        // +0x1C4
    unsigned int mFileSize;                      // +0x1CC: 0
    char* mFileBuffer;                           // +0x1D0: 0
    GameMessageList mMessages;                       // +0x1D4
    GameMessageWindow* mMessageWindow;           // +0x1EC
    Text mTexts[4];                              // +0x1F0
    Dialog* mDialog;                             // +0x280
    int mFreeMemory;                             // +0x284: free memory before the resources are loaded
    int mMem;                                    // +0x288, "mem": memory of the resources
    int mUnk28C;                                 // +0x28C: 0
    int mUnk290;                                 // +0x290: 0
    atn::SimpleArray<ContinueEffectData> mContinueEffects;  // +0x294: 4
    atn::MotionSetRefHolder mPack;               // +0x29C: the file of all resources, /eventpacks
    atn::static_string<32, char> mPackName;      // +0x2A0: name of that file
    atn::D2A_Task* mDemoEnd;                     // +0x2C0: ui_demo_end
    int mDemoEndFrames;                          // +0x2C4: frames of the fade after it

    DataManager<Path>& GetPaths() { return mPaths; }           // inlined in 0x8055A4A0, descriptive
    const DataManager<StringData>& GetStrings() const { return mStrings; }  // inlined in 0x80488E00, descriptive
    DataManager<StringData>& GetStrings() { return mStrings; }  // inlined in 0x8055F690, descriptive
    // Two weak functions: DebugDisplay.cpp has the const one, which calls the const DataManager::Find.
    const DataManager<Actor>& GetActors() const { return mActors; }  // 0x80224620
    DataManager<Actor>& GetActors() { return mActors; }  // 0x80551D24, name descriptive
};

// The actor whose section runs the action. Inlined in three behaviors, the name is descriptive.
inline Actor* FindActor(Action* action) {
    Section* section = action->GetSection();
    Sequence* sequence = action->GetSequence();
    return sequence->GetActors().Find(section->GetId());
}

}  // namespace Event

// The functions of DataManager<Actor> need the whole class. Not at the top, because Actor.h may include this file.
#include "Event/Actor.h"

#endif  // EVENT_SEQUENCE_H
