#pragma once
#ifndef EVENT_MANAGER_H
#define EVENT_MANAGER_H

#include "Event/Actor.h"
#include "Event/Camera.h"
#include "Event/DebugDisplay.h"
#include "atn/CoverageMap.h"
#include "Event/Path.h"
#include "Event/Sequence.h"
#include "atn/Bgm.h"
#include "atn/Camera.h"
#include "atn/Curve.h"
#include "atn/Light.h"
#include "atn/MindowsScopePtr.h"
#include "atn/RenderConfig.h"
#include "atn/Scene.h"
#include "atn/SoundHandle.h"
#include "atn/Task.h"
#include "atn/Vector2.h"
#include "atn/Vector3.h"
#include "atn/Vector4.h"
#include "atn/static_deque.h"
#include "atn/static_string.h"
#include "atn/static_vector.h"
#include "std/basic_string.h"
#include "std/list.h"
#include "std/vector.h"

class CharaTask;
class GameBgm;
class GameScene;
class MapManager;
class MapTask;
struct MapArea;
class NewStaffRoll;

namespace atn {
class D2A_Task;
class FadeCapture;
class FadeColor;
class VideoTHP;
}  // namespace atn

namespace Event {

class Action;
class Cut;
class Sequence;

// The folder AutoLightFix of the debug menu.
struct AutoLightFix {
    // Values of mType. Names from the words of the column 「#自動ライト タイプ」 of event_id_table.csv.
    enum { TYPE_NONE = 0, TYPE_CAMERA = 1, TYPE_ADD = 2 };
    AutoLightFix() : mType(TYPE_NONE), mRatio(0.5f), mKeyIntensity(1.0f), mAmbientIntensity(1.0f) {}

    int mType;                // +0x00: 0 to 3
    float mRatio;             // +0x04: 0.5
    float mKeyIntensity;      // +0x08: 1
    float mAmbientIntensity;  // +0x0C: 1
};

// Vtable 0x807900C8. The members follow the constructor (0x8047CF7C) and the destructor; the constructor gives some
// of them to the debug menu, and those have the names of the menu. A quoted word in a comment is one of the parameter
// tables of the actions, of a file name or of the debug texts; the other member names are descriptive.
class Manager : public atn::Task {
public:
    // Commands of AddCommand. Names descriptive, from ExecCommands.
    enum {
        COMMAND_SKIP = 0,         // what Cut::mSkip says
        COMMAND_END_SKIP = 1,     // ends StartSkip
        COMMAND_SKIP_SEQUENCE = 2  // nothing sends it
    };
    // Flags of RequestMap and CreateMap. Names descriptive, from what each of them does. The game only asks for 0.
    enum {
        CREATE_SCENE = 0x10,
        CREATE_MAP = 0x100,
        CREATE_NO_MAP = 0x200,           // wins over CREATE_MAP
        CREATE_CHARAS = 0x1000,          // those of the scene
        CREATE_ONLY_ACTORS = 0x2000,     // with CREATE_CHARAS: only those that the sequence uses
        CREATE_PLAYER = 0x4000,
        CREATE_KEEP_MAP = 0x10000000     // the map is the same as before; set by RequestMap
    };
    // Values of mFlashEndState. Names descriptive.
    enum { FLASH_END_NONE = 0, FLASH_END_WAIT = 1, FLASH_END_RUN = 2 };
    // Bits of mPausedSounds. Names descriptive, from PauseSounds.
    enum {
        PAUSED_BGM = 1,
        PAUSED_ENV_MUSIC = 2,
        PAUSED_ENV_SOUND = 4,
        PAUSED_ACTORS = 8,
        PAUSED_CHARAS = 0x10,
        PAUSED_BY_ACTION = 0x200000,  // they come back more slowly
        PAUSED_ANY = 0x80000000       // set together with the others
    };
    // Values of mFadeCaptureState. Names descriptive, from what each value does.
    enum {
        FADE_CAPTURE_NONE = 0,
        FADE_CAPTURE_REQUESTED = 1,
        FADE_CAPTURE_READY = 2,      // the picture is taken
        FADE_CAPTURE_START = 3,
        FADE_CAPTURE_FADING = 4
    };
    // Curve for the movement of an actor or a camera, sizeof 0x10. The name is in LastWorld_tools.rso.
    struct MoveCurve {
        // Values for SetType, also of the curves in the event files. Names descriptive: the speed over the time.
        enum {
            TYPE_LINEAR = 0,
            TYPE_EASE_IN_OUT = 1,       // slow at both ends
            TYPE_EASE_IN_OUT_SOFT = 2,  // the same, but never quite still
            TYPE_SLOW_MIDDLE = 3,
            TYPE_EASE_IN_SMOOTH = 4,    // 1 - cos over half a circle
            TYPE_EASE_OUT = 5,          // cos over a quarter of a circle
            TYPE_EASE_IN = 6,           // sin over a quarter of a circle
            TYPE_EASE_OUT_SMOOTH = 7,   // 1 + cos over half a circle
            TYPE_SEQUENCE = 8           // this and more: curve type - 8 of the sequence
        };
        MoveCurve(int id) : mId(id), mCurve(0), mCurve2(0), mPoints(0) {}

        // 0x80489D08, name descriptive
        void SetType(int type);

        int mId;               // +0x00
        atn::Curve* mCurve;    // +0x04: speed
        atn::Curve* mCurve2;   // +0x08: added to it
        atn::BezierCubicCurve* mPoints;  // +0x0C: used without mCurve
    };

    // The mark that is shown once when the player has found the target of a "check" action, sizeof 0x1C. The name is
    // in LastWorld_tools.rso, whose debug symbols have it before the vector of the sequences; which members belong
    // to it is inferred.
    struct EventAcceptAnimeSet {
        atn::D2A_Task* mAnime;         // +0x00: ui_aspect_event
        atn::Vector3 mTargetPosition;  // +0x04, "target"
        float mTargetRadius;           // +0x10, "target": radius of the sphere at mTargetPosition (0x8055E720)
        float mScale;                  // +0x14, "AcceptAnimeScale" of the debug folder: 5
        float mSpeed;                  // +0x18, "AcceptAnimeSpeed" of the debug folder: 2
    };

    // Map that a sequence asked for, sizeof 0x18. The name is in LastWorld_tools.rso, whose debug symbols have it at
    // this place; which members belong to it is inferred.
    struct SceneRequest {
        int mFrames;          // +0x00: -1, frames until the map is made
        Sequence* mSequence;  // +0x04: 0, sequence that asked for the map
        int mMapNo[3];        // +0x08: 0, type, id and sub number of the map that was made last
        unsigned int mFlags;  // +0x14: 0, CREATE_
    };

    // Values of a scene, sizeof 0x194. The name is in LastWorld_tools.rso, also as the element of the vector below.
    struct SceneBackup {
        void Get(atn::Scene* scene);                // inlined, name descriptive
        void Set(atn::Scene* scene);                // 0x8047C88C, name descriptive
        void SetLerp(atn::Scene* scene, float rate);  // 0x8047CB74, name descriptive

        atn::FogSettings mFog;                   // +0x000
        atn::Color mAmbient;              // +0x01C
        atn::Color mSurround;             // +0x02C, "light.surround"
        atn::Color mEffectColor;          // +0x03C
        atn::RenderConfig::GodRay mGodRay;       // +0x04C
        atn::RenderConfig::ShadowParam mShadow;       // +0x094
        atn::RenderConfig::ColorMatrix mColorMatrix;    // +0x0BC
        atn::RenderConfig::Haze mHaze;       // +0x10C
        int mReflect;                     // +0x148
        atn::Light mLight;                // +0x14C
        unsigned int mArea;               // +0x190: MapArea::mNameCrc, not set for the main scene
    };

    // Values of the renderer. sizeof 0x2C0. The name is in LastWorld_tools.rso, just before SceneBackup.
    struct BackupData {
        unsigned char mIsSaved;                     // +0x000: 0, set while the values are saved
        unsigned char mIsBlending;                  // +0x001: 0, set while the values come back step by step
        float mBlendRate;                           // +0x004: rate of SetLerp
        atn::RenderConfig::Bloom mBloom;            // +0x008
        atn::RenderConfig::Dof mDof;                // +0x088
        atn::RenderConfig::MBlur mMotionBlur;       // +0x0B8
        atn::RenderConfig::DamageEffect mDamage;    // +0x0DC
        atn::RenderConfig::Rain mRain;              // +0x100
        std::vector<SceneBackup> mAreas;            // +0x110: of the map areas
        atn::CoverageMap* mCoverageMap;             // +0x11C
        SceneBackup mMainScene;                     // +0x120
        int mBgmNumber;                             // +0x2B4: number of the music
        float mBgmVolume;                           // +0x2B8
        int mBrightness;                            // +0x2BC: brightness of the map
    };

    // Voice that an action plays. The name is in LastWorld_tools.rso.
    struct VoiceAction {
        VoiceAction() : mAction(0), mFrame(0) {}
        VoiceAction(Action* action, int frame) : mAction(action), mFrame(frame) {}

        Action* mAction;  // +0x00
        int mFrame;       // +0x04: frame in the sequence
    };

    // Call of Prepare that waits for the next update. The name is in LastWorld_tools.rso.
    struct PrepareData {
        PrepareData() : mId(0), mFrames(0) {}
        explicit PrepareData(int id) : mId(id), mFrames(0) {}

        int mId;      // +0x00
        int mFrames;  // +0x04
    };

    static Manager* Create(atn::Task* parent);   // 0x8047E4BC: creates the instance

    Manager(atn::Task* parent);  // 0x8047CF7C
    virtual ~Manager();          // 0x8047DF70
    virtual bool Query();        // 0x80487184
    virtual void Execute();  // 0x80487490
    virtual void Draw();         // 0x80487FA0

    // The names without a remark are in LastWorld_tools.rso.
    void DeleteSequences();                   // 0x8047E528, name descriptive: deletes all sequences
    int Request(int id);                      // 0x8047E5DC: loads a sequence, 0 if there is no such event
    int Prepare(int id, int wait);            // 0x8047E964: prepares a sequence, now or in the next update
    int Play(int id, atn::Vector3 position, float rotation, int notifyFlag);  // 0x8047EA34
    int Stop(int id, int keepActors);         // 0x8047EFD8
    int IsPrepared(int id);                   // 0x8047F268
    int IsPlaying(int id);                    // 0x8047F2EC, name descriptive: is it in Sequence::STATE_PLAYING
    int IsFinished(int id);                   // 0x8047F364
    int IsMain(int id);                       // 0x8047F420, name descriptive: has it Sequence::TYPE_MAIN
    int IsInGame(int id);                     // 0x8047F498, name descriptive: has it Sequence::TYPE_IN_GAME
    int IsCEvent(int id);                     // 0x8047F510, name descriptive
    int EndStoppedSequence();                 // 0x8047F580, name descriptive: ends the sequence in mStoppedId
    int AdvanceFadeCapture(int frame);        // 0x8047F6B0, name descriptive: starts or ends the fade
    void StartScheduledCapture();             // 0x8047F6E4, name descriptive
    void UpdateFadeCapture();                 // 0x8047F730, name descriptive: updates the captured fade
    // 0x8047F850, name descriptive: starts mFadeColor
    void StartFadeColor(int duration, unsigned int colorStart, unsigned int colorEnd);
    void ScheduleCapture(int frame);          // 0x8047F88C, name descriptive
    void SetFadeColorDepth(float depth);      // 0x8047F8A4, name descriptive
    void EndFadeColor();                      // 0x8047F8B0, name descriptive: ends mFadeColor
    void PauseFades(int pause);               // 0x8047F8C0, name descriptive: pauses both fades
    void SkipSequence();                      // 0x8047F91C, name descriptive: ends the current sequence
    void SetSpeed(float speed);               // 0x8047F984
    void AddCommand(int command, int now);    // 0x8047F994, name descriptive: adds a command to mCommands
    void StartSkip();                         // 0x8047FAD0, name descriptive: starts to skip
    void ExecCommands();                      // 0x8047FCC0: runs the commands in mCommands
    // 0x8047FF70, name descriptive: kind is CharaTask::TYPE_PLAYER, _NPC, _ENEMY or _FRIEND
    CharaTask* CreateChara(int kind, int charaId, const atn::Vector3& position, float rotation);
    int IsSceneReady();  // 0x804803A4, likely the name in LastWorld_tools.rso: is the map of the event ready
    MapTask* GetMap();                        // 0x80480438, name descriptive: map of the event, or the current one
    void RequestMap(Sequence* sequence, unsigned int flags);  // 0x80480468, name descriptive: asks for another map
    void Clear();                       // 0x804805B4, name descriptive
    // 0x804805F0, name descriptive: creates the map and the characters
    void CreateMap(Sequence* sequence, unsigned int flags);
    void UpdateBlackMask();                   // 0x804814F8, name descriptive: updates the black mask
    int IsBlackMaskActive();                  // 0x80481654, name descriptive: is the black mask running
    int IsBlackMaskShown();                   // 0x80481668, name descriptive: is it running and not going away
    void EndBlackMask(int now);               // 0x8048169C, name descriptive
    void StartFlash();                        // 0x804816F4, name descriptive: starts the flash of the event start
    void EndFlash();                          // 0x804817D4, name descriptive
    void ShowSeek(int value);                 // 0x80481800, name descriptive
    void StartFlashEnd();                     // 0x80481818, name descriptive
    void UpdateFlashEnd();                    // 0x80481A20, name descriptive
    void SaveBackup();                        // 0x80482ED8, name descriptive: saves the values in mBackup
    void RestoreBackup(int changeBgm, int keep);  // 0x80483714, name descriptive: restores them
    void RestoreSounds(int changeBgm);        // 0x80483E94, name descriptive: restores the sounds
    // 0x80483F70, name descriptive: color matrix at the target of the camera
    atn::RenderConfig::ColorMatrix* GetCurrentColorMatrix();
    // Inlined in Event::ActionColorMatrix::Notify, descriptive.
    void SetColorMatrix(const atn::RenderConfig::ColorMatrix& matrix) { mColorMatrix = matrix; }
    BackupData& GetBackup() { return mBackup; }   // inlined in Event::Manager::SaveBackup, descriptive
    Camera* GetCamera(int index) { return &mCameras[index]; }  // inlined in 0x8055A4A0, descriptive
    float GetFrameStep() const { return mFrameStep; }  // inlined in Event::Manager::UpdateFadeCapture, descriptive
    int GetPreCamIndex() const { return mPreCamIndex; }  // inlined at 0x80222D24, descriptive
    float GetFps() const { return mFps; }                        // inlined at 0x802228CC, descriptive
    float GetMultiAudioTime() const { return mMultiAudioTime; }  // inlined at 0x802227F4, descriptive
    float GetEventTime() const { return mEventTime; }            // inlined at 0x802227F4, descriptive
    Camera* GetActiveCamera() { return &mCameras[mActiveCamera]; }  // 0x80484074, name descriptive
    // 0x80484088, name descriptive: mixes it into all areas
    void BlendColorMatrix(atn::RenderConfig::ColorMatrix& param, float rate);
    // 0x804846FC, name descriptive: sets the first light
    void SetSunLight(const atn::Vector3& direction, unsigned int argb);
    atn::Light* GetSunLight();                // removed by the linker, name descriptive
    atn::Light GetCurrentLight();             // 0x804848D0, name descriptive: light at the target of the camera
    void SetAmbientLight(unsigned int argb);  // 0x80484A78, name descriptive: sets the ambient light of all areas
    void StartCloudMap();                     // 0x80484BF4, name descriptive: gives mCloudMap to all scenes
    void SetCloudMap(atn::Vector2 size, atn::Vector2 center, float rate);  // 0x80484D40, name descriptive
    void UpdateCloudMap(atn::Vector2 size, atn::Vector2 center);           // 0x80484D64, name descriptive
    void EndCloudMap();                       // 0x80484E88, name descriptive: takes mCloudMap back
    void RemoveLights();                      // 0x80484FBC, name descriptive: removes the lights
    // 0x80485028, name descriptive
    void AddPointLight(int id, const atn::Vector3& position, float radius, unsigned int argb);
    // 0x80485964, name descriptive
    void AddSpotLight(const atn::Vector3& position, const atn::Vector3& direction, float length, float angle,
                      unsigned int argb);
    void RemoveDirectionalLight();  // inlined in 0x804862C4 and 0x8048FC7C, the name is descriptive
    void AddDirectionalLight(const atn::Vector3& direction, unsigned int argb);  // 0x804862C4, name descriptive
    void SetGodRay(unsigned int argb, float blur);  // 0x80486BEC, name descriptive
    void SetSurroundLight(unsigned int argb);  // 0x80486DAC, name descriptive
    void RestoreSurroundLight();               // 0x80486F50, name descriptive
    void SetBrightness(unsigned int brightness);  // 0x80487064, name descriptive: 0 to 3
    void RestoreBrightness();                  // 0x804870F4, name descriptive: restores the brightness of the map

    void ResumeSounds(Sequence* sequence, int frame);  // 0x80488534, name descriptive: ends a pause of the sounds
    void PrepareMultiAudio(Sequence* sequence, const char* name, int frame, int startTime);  // 0x8048871C
    void PrepareResumeMultiAudio(int frame);  // 0x80488B5C: after a skip
    void CreateVoiceList(const Sequence* sequence);                   // 0x80488E00
    // 0x80488050, name descriptive: pauses the sounds of an action
    void PauseSoundsForAction(Sequence* sequence, Action* action);
    // 0x804881B8, name descriptive: pauses the sounds with a number and starts a new one
    void PauseSounds(Sequence* sequence, const char* name, float volume, int frame, int stopBgm, int stop2d,
                     int stop3d, int stopStep, int charas, unsigned int flags);
    // 0x80488A74, name descriptive: starts mMultiAudio
    void StartMultiAudio(const char* name, int frame, float volume);
    void ResumeMultiAudio();                  // 0x80488D6C, name descriptive: ends its pause
    void StopMultiAudio(int frame);           // 0x80488D80
    void UpdateMultiAudio();  // 0x80488DB8, name descriptive: ends its pause after mMultiAudioStartDelay
    void CancelPreloadedVoice();              // 0x80489A2C, name descriptive: stops the prepared voices
    // 0x80489A50, name descriptive: loads the voice after that of an action
    void PreloadNextVoice(Action* action, int now);
    void SkipDialogCut();                     // 0x80489C98, name descriptive: goes to the end of the current cut
    int AddMoveCurve(int type);  // 0x8048B048, name descriptive: adds a curve to mMoveCurves, returns its number
    int AddTransCurve(int type);              // 0x8048B3B8, name descriptive: adds a curve to mTransCurves
    float GetCurveValue(MoveCurve& curve, float rate);  // 0x8048B720, name descriptive: way at a rate of the time
    float GetTransCurveValue(int id, float rate);  // 0x8048BD04, name descriptive: value of a curve in mTransCurves
    void RemoveMoveCurve(int id);             // 0x8048BD64, name descriptive: removes a curve of mMoveCurves
    void RemoveTransCurve(int id);            // 0x8048C884, name descriptive: removes a curve of mTransCurves
    void ClearCurves();                       // 0x8048E904, name descriptive: removes all curves
    void SetMovie(atn::VideoTHP* movie, int frame);  // 0x8048E9A4, name descriptive: starts a movie after some frames
    void StartMovie();                        // 0x8048E9E0, name descriptive: stops the tasks of the game for a movie
    // 0x8048EE78, name descriptive: shows a gradation
    void ShowGradation(int index, unsigned int argb, float x, float y, float width, float height, float rotation,
                       float ratio);
    void HideGradation(int index);            // 0x8048F184, name descriptive: hides it
    // 0x8048F9B0, name descriptive: turns the light to the camera (mAutoLightFix)
    void ApplyAutoLightFix(const Cut* cut);
    void ResetAutoLightFix();                 // 0x8048FC7C, name descriptive: takes that back
    void CreateStaffRoll();                   // 0x8048FE88, name descriptive: starts the staff roll
    void DeleteStaffRoll();                   // 0x8048FEF0, name descriptive: ends it
    int IsStaffRollLoading();                 // 0x8048FF34, name descriptive: is it still loading
    float GetMoveCurveValue(int id, float rate);   // 0x8048BCA4, name descriptive: value of a curve in mMoveCurves
    void EndMovie();                          // 0x8048EC7C, name descriptive: lets them run again
    void DeleteMoveCurve(int index);   // 0x8048D3A4, name descriptive: frees an element of mMoveCurves
    void DeleteTransCurve(int index);  // 0x8048DE54, name descriptive: frees an element of mTransCurves

    static Manager* GetInstance() { return s_Instance; }  // weak at 0x8000DB1C
    Sequence* GetCurrentSequence() const { return mSequence; }  // weak at 0x80112F54, name descriptive
    int IsSkipping() const { return mSkip; }                               // weak at 0x801130F4, name descriptive
    std::string GetPlayingAudioName() const { return mPlayingAudioName; }  // weak at 0x80222A38, name descriptive

    static Manager* s_Instance;  // 0x8087F540

    Sequence* GetSequence(int id);  // inlined everywhere; the name is in LastWorld_tools.rso
    Sequence* AddSequence();        // inlined in Request; the name is in LastWorld_tools.rso

    // The next two are inlined in Play and Stop, the names are descriptive.
    void AddRunningSequence(Sequence* sequence) {
        for (int i = 0; i < 16; i++) {
            if (mRunningSequences[i] == 0) {
                mRunningSequences[i] = sequence;
                break;
            }
        }
    }
    void RemoveRunningSequence(Sequence* sequence) {
        for (int i = 0; i < 16; i++) {
            if (mRunningSequences[i] == sequence) {
                mRunningSequences[i] = 0;
                break;
            }
        }
    }

    void SetActiveCamera(int index) { mActiveCamera = index < 0 ? 0 : index; }
    // Inlined; the names are in LastWorld_tools.rso.
    void PrepareSound(int id);
    void StartPreloadVoice();
    void EndPreloadVoice();
    void ClearVoiceList() {
        mVoiceActions.clear();
        mVoiceIndex = -1;
    }
    // The next ones are inlined in Event::ActionCloudMap::Notify, Event::ActionColorMatrix::Notify and
    // Event::ActionCameraEffect::Notify; the names are descriptive.
    void SetCloudMapFadeIn(int fadeIn) { mCloudMapFadeIn = fadeIn; }
    void SaveMotionBlur() { mLastMotionBlur = atn::RenderConfig::instance_->GetMotionBlur(); }
    void RestoreMotionBlur() {
        if (atn::RenderConfig::instance_ != 0) {
            atn::RenderConfig::instance_->SetMotionBlur(mBackup.mMotionBlur);
        }
    }

    void SetTargetPosition(atn::Vector3 center) { mAcceptAnime.mTargetPosition = center; }  // inlined in 0x8055E720
    // The next four are inlined in Event::Sequence::ExecTransition, the names are descriptive.
    void ClearCommands() { mCommands.clear(); }
    int GetMultiAudioResumeDelayed() const { return mMultiAudioResumeDelayed; }
    void SetMultiAudioResumeDelayed(int delayed) { mMultiAudioResumeDelayed = delayed; }
    bool HasSoundFlags(unsigned int flags) const { return (mPausedSounds & flags) == flags; }

    bool IsMovieWaiting() const { return mMovieDelay > 0.0f; }
    bool IsMultiAudioLoading() { return mMultiAudioPrepared != 0 && mMultiAudio.IsPreparing(); }

    EventAcceptAnimeSet mAcceptAnime;     // +0x0048
    std::vector<Sequence*> mSequences;    // +0x0064: the type is in LastWorld_tools.rso
    Sequence* mSequence;                  // +0x0070: current sequence
    Sequence* mRunningSequences[16];      // +0x0074: running sequences of the other types
    float mFrameStep;                     // +0x00B4: frames that pass in one update
    std::list<int> mCommands;             // +0x00B8: COMMAND_ (0x8047FCC0)
    int mSkip;                            // +0x00C4: set while the event is skipped
    Camera mCameras[4];                   // +0x00C8
    int mActiveCamera;                    // +0x1A38
    int mPreCamIndex;                     // +0x1A3C, "preCamIndex": 0
    int mDebugCamera;                     // +0x1A40
    int mDebugInfoDisplay;                // +0x1A44
    int mLastDebugInfoDisplay;            // +0x1A48: 0
    int mUnk1A4C;                         // +0x1A4C: 1
    int mUnk1A50;                         // +0x1A50: 0x3E
    int mUnk1A54;                         // +0x1A54: 0
    float mFastForwardSpeed;              // +0x1A58: 8
    atn::MindowsScopePtr mFolder;         // +0x1A5C: the folder Event of the debug menu
    std::vector<MapTask*> mMaps;          // +0x1A60: maps of the event
    GameScene* mScene;                    // +0x1A6C
    std::vector<CharaTask*> mCharas;      // +0x1A70, "charaNum": characters of the event
    atn::D2A_Task* mBlackMask;            // +0x1A7C, "ui_c_black_mask": ui_c_black_mask
    atn::D2A_Task* mStartFlash;           // +0x1A80, "ui_event_start_flash": ui_event_start_flash
    float mFlashEndFrame;                 // +0x1A84: 0
    int mFlashEndState;                   // +0x1A88: 0
    int mBlackMaskDelay;                  // +0x1A8C: 5
    int mBlackMaskEnds;                   // +0x1A90: 0
    atn::Camera* mOverrideCamera;         // +0x1A94: 0, copied over a camera of the event
    int mOverrideCameraIndex;             // +0x1A98: 0, index of that camera
    atn::FadeCapture* mFadeCapture;       // +0x1A9C: 0, used without a GameTask
    int mFadeCaptureState;                // +0x1AA0: FADE_CAPTURE_ value
    int mFadeCaptureFrames;               // +0x1AA4
    atn::FadeColor* mFadeColor;           // +0x1AA8
    int mCaptureScheduled;                // +0x1AAC: 0
    BackupData mBackup;                   // +0x1AB0
    atn::RenderConfig::ColorMatrix mColorMatrix;  // +0x1D70
    atn::RenderConfig::MBlur mLastMotionBlur;       // +0x1DC0
    SceneRequest mSceneRequest;           // +0x1DE4
    DebugDisplay mDebugInfo;              // +0x1DFC
    int mDebugInfoPage;                   // +0x1E74: 0, page of mDebugInfo
    int mHasMultiAudio;                   // +0x1E78, "MA": 0, set while other sounds are paused
    std::string mPlayingAudioName;        // +0x1E7C
    float mEventTime;                     // +0x1E88: 0
    float mMultiAudioTime;                // +0x1E8C, "MA Delay": 0
    int mDrawViewEventSphere;             // +0x1E90
    atn::Sphere mTargetSphere;            // +0x1E94, "target": sphere that is drawn and that ActionCheck looks for
    int mShowSeek;                        // +0x1EA4: 0, shows mSeek and mSeekArrow
    int mIsTargetSeen;                    // +0x1EA8: 0
    int mSeekFrames;                      // +0x1EAC: 0, frames that they are shown
    int mSeekEndFrames;                   // +0x1EB0
    float mFps;                           // +0x1EB4, "Fps": 30
    atn::CoverageMap mCloudMap;           // +0x1EB8: with the picture gm044_000a
    float mCloudMapRate;                  // +0x1F08
    int mCloudMapFadeIn;                  // +0x1F0C
    std::vector<int> mLightIds;           // +0x1F10: numbers of the lights that the event added
    unsigned int mPausedSounds;           // +0x1F1C: 0, sounds that are paused
    atn::Bgm mMultiAudio;                 // +0x1F20
    int mMultiAudioPrepared;              // +0x1F34
    atn::static_string<32, char> mMultiAudioName;  // +0x1F38: name of the music in mMultiAudio
    int mMultiAudioFrame;                 // +0x1F58: 0
    int mMultiAudioResumeDelayed;         // +0x1F5C: 0, the next change of the cut does not resume it
    int mMultiAudioStartOffset;           // +0x1F60: "MAStartOffset" in the debug menu
    int mMultiAudioStartDelay;            // +0x1F64: "MAStartDelay" in the debug menu, 2
    float mMultiAudioDelay;               // +0x1F68: 0
    float mMovieDelay;                    // +0x1F6C
    atn::VideoTHP* mMovie;                // +0x1F70: 0
    atn::static_vector<VoiceAction, 128> mVoiceActions;  // +0x1F74
    int mVoiceIndex;                      // +0x2378
    int mPreloadsVoice;                   // +0x237C: 0
    int mStoppedId;                       // +0x2380: 0, sequence that was stopped and has to end
    int mSimulateWave;                    // +0x2384
    int mFixEventDelay;                   // +0x2388: 1
    int mDraw2DMode;                      // +0x238C: 0 to 5; no messages are shown while this is positive
    int mDialogCutSkipped;                // +0x2390: the texts of the cut are shown at once
    std::vector<MoveCurve> mTransCurves;  // +0x2394: freed one by one with Event::Manager::DeleteTransCurve
    std::vector<MoveCurve> mMoveCurves;   // +0x23A0: freed one by one with Event::Manager::DeleteMoveCurve
    atn::D2A_Task* mGradations[2];        // +0x23AC: ev_gradation
    int mPlayAcceptAnime;                 // +0x23B4: 0
    atn::static_deque<PrepareData, 8> mPrepareRequests;  // +0x23B8
    NewStaffRoll* mStaffRoll;             // +0x2400: 0
    unsigned char mIsMoviePlaying : 1;    // +0x2404: set during a movie; the others are the flags of the tasks before
    unsigned char mMapFrozen : 1;
    unsigned char mPlayerFrozen : 1;
    unsigned char mEnemyFrozen : 1;
    unsigned char mNpcFrozen : 1;
    unsigned char mCrowdFrozen : 1;
    unsigned char mEffectFrozen : 1;
    unsigned char mGimmickFrozen : 1;
    unsigned char mSavedFilter : 1;      // +0x2405: RenderConfig::mFilter before the movie
    unsigned char mUnk2405Rest : 7;
    int mSavedGamma;                     // +0x2408: RenderConfig::DebugParam::mGamma before the movie
    // Both inlined in StartEventAtPoint, the names are descriptive.
    void SetAutoLightFix(int type, float ratio) {
        mAutoLightFix.mType = type;
        mAutoLightFix.mRatio = ratio;
    }
    void SetAutoLightFixIntensity(float key, float ambient) {
        mAutoLightFix.mKeyIntensity = key;
        mAutoLightFix.mAmbientIntensity = ambient;
    }
    AutoLightFix mAutoLightFix;          // +0x240C
    atn::D2A_Task* mSeek;                // +0x241C: ui_seek
    int mUnk2420;                        // +0x2420
    atn::Vector2 mSeekOffset;            // +0x2424: position of both
    atn::Vector2 mSeekOffsetGoal;        // +0x242C: its target
    float mArrowAlpha;                   // +0x2434: opacity of the arrow
    atn::D2A_Task* mSeekArrow;           // +0x2438: ui_seek_arow
    atn::Vector3 mArrowDirection;        // +0x243C: (0, 0, 1)
    int mForceInput;                     // +0x2448: 0, every check of the player's input succeeds
};

}  // namespace Event

// Places of the text of ActionMessagePrint (Event/Manager.cpp); the name is descriptive.
extern atn::Vector2 gMessagePositions[3];

#endif  // EVENT_MANAGER_H
