#pragma once
#ifndef NEWTITLETASK_H
#define NEWTITLETASK_H

#include "atn/Bgm.h"
#include "atn/Camera.h"
#include "atn/EfpFile.h"
#include "atn/LH_Binary.h"
#include "atn/Light.h"
#include "atn/Task.h"
#include "atn/LoadMotionSet.h"
#include "atn/MindowsScopePtr.h"
#include "atn/RenderConfig.h"
#include "atn/Scene.h"
#include "atn/Vector3.h"
#include "std/vector.h"

class GameLoadBackground;
class GameLoadTask;
class GameSaveBackground;
class MapTask;

namespace atn {
class D2A_Task;
class FadeCapture;
class FadeColor;
}  // namespace atn

// sizeof 0xBC0. Creator 0x80531ED4, constructor 0x80531F48, destructor 0x805327B4, vtable 0x80793A20.
// A member typed int that is only cleared or tested may be a pointer or a flag; addresses name one access.
// The names of the members are descriptive, except those with the word of a layout,
// csv file or debug label behind them.
class NewTitleTask : public atn::Task {
public:
    // Values of mChoice. Names descriptive.
    enum { CHOICE_NEW_GAME = 0, CHOICE_LOAD = 1, CHOICE_MULTIPLAYER = 2 };
    // State of a gimmick that the title changes, sizeof 0x10; line "Gimmick" of title_param%02d.csv (0x80536CAC). The
    // type name is descriptive.
    struct GimmickState {
        int mId;     // +0x00, id, 1000 * the first number of the name + the second
        int mNo;     // +0x04, third number of the name
        int mTitleState;  // +0x08, state while the title is shown
        int mMenuState;  // +0x0C, state once the menu is open, 0 for no change
    };

    // Area of the map, sizeof 0x8; line "MapArea" of title_param%02d.csv. The type name is descriptive.
    struct AreaChange {
        int mIndex;    // +0x00, index of the area
        float mSpeed;  // +0x04, speed of the change
    };

    // Camera that the real one follows, sizeof 0x20. The names are from the words of title_param%02d.csv.
    struct CameraParam {
        CameraParam()
            : mPos(0.0f, 0.0f, 0.0f), mTgt(0.0f, 0.0f, 1.0f), mAng(60.0f), mLerpRate(0.075f) {}

        atn::Vector3 mPos;  // +0x00
        atn::Vector3 mTgt;  // +0x0C
        float mAng;         // +0x18
        float mLerpRate;    // +0x1C
    };

    // Render settings of a map, sizeof 0x4C0. NewCampTask::MapBackup has the same members after its camera.
    // The type name is descriptive.
    struct MapSettings {
        MapSettings() {}

        void Save();     // inlined in NewTitleTask::Query, the name is descriptive
        void Restore();  // inlined in NewTitleTask::Execute, the name is descriptive

        atn::Light mLight;                            // +0x000
        atn::Color mClearColor;                       // +0x044
        unsigned char mUnk054[0x10];                  // +0x054, never used
        atn::Scene mScene;                            // +0x064
        atn::RenderConfig::Dof mDof;                  // +0x318
        atn::RenderConfig::Bloom mBloom;              // +0x348
        atn::RenderConfig::GodRay mGodRay;            // +0x3C8
        atn::RenderConfig::ColorMatrix mColorMatrix;  // +0x410
        atn::RenderConfig::ShadowParam mShadow;       // +0x460
        atn::RenderConfig::GammaSettings mGamma;      // +0x488
        int mIsLayer4Enabled;                         // +0x4BC, whether LAYER_REFLECT of atn::RenderManager is drawn
    };

    // The names are descriptive.
    enum State {
        STATE_NONE = 0,
        STATE_LOGO = 1,         // the logos come up
        STATE_MAP = 2,          // change to the map
        STATE_READY = 3,
        STATE_PUSH = 4,         // waits for the button
        STATE_CHECK_FILE = 5,   // looks at the save file
        STATE_FILE_ERROR = 6,   // asks whether the save file is deleted
        STATE_DELETE_FILE = 7,
        STATE_DELETE_BANNER = 8,
        STATE_MENU_IN = 9,
        STATE_MENU_OUT = 10,
        STATE_MENU = 11,
        STATE_DECIDED = 12,
        STATE_13 = 13,
        STATE_LANGUAGE = 14,
        STATE_LOAD = 15,        // MenuLoadTask
        STATE_CREATE = 16,      // 16 to 22 create the save file
        STATE_CHECK_SPACE = 17,
        STATE_WAIT_SPACE = 18,
        STATE_CREATE_FILE = 19,
        STATE_WAIT_FILE = 20,
        STATE_WAIT_BANNER = 21,
        STATE_WAIT_SAVE = 22,
        STATE_SAVE_ERROR = 23,
        STATE_SAVE_ERROR_MENU = 24,
        STATE_END = 25
    };

    static NewTitleTask* SetTask(atn::Task* parent, int titleNo);  // 0x80531ED4

    NewTitleTask(atn::Task* parent, int titleNo);
    virtual ~NewTitleTask();     // slot 0, 0x805327B4
    virtual bool Query();        // slot 1, 0x80532ABC
    virtual void Execute();  // slot 2, 0x80534074
    virtual void Draw();         // slot 3, 0x805363F8

    // 0x80533A2C, name descriptive: moves the cursor, up and down or (1) left and right
    int MoveCursor(int num, int direction);
    void SetState(int state);                 // 0x80533BE0, name descriptive: changes the state
    void SetButtonUv();                       // inlined in NewTitleTask::Execute, the name is descriptive
    void ParseTitleParam();                   // 0x80536CAC, name descriptive: reads title_param%02d.csv

    atn::D2A_Task* mLogo;                 // +0x48, /data/d2anime/title_logo_laststory.d2a
    atn::D2A_Task* mLogoClose;            // +0x4C, /data/d2anime/title_logo_laststory_cl.d2a
    atn::D2A_Task* mLogoNm;               // +0x50, /data/d2anime/title_logo_nm.d2a
    atn::D2A_Task* mPushOpen;             // +0x54, /data/d2anime/title_logo_laststory_push_op.d2a
    atn::D2A_Task* mPushLoop;             // +0x58, /data/d2anime/title_logo_laststory_push_loop.d2a
    atn::D2A_Task* mUi;                   // +0x5C, 0x80531F9C: csv word "UI"
    atn::D2A_Task* mTitleCursor;          // +0x60, /data/d2anime/title_cursor.d2a
    atn::Camera mCamera;                  // +0x64, the camera of the title
    MapTask* mMap;                        // +0x258, 0x80531FA8: csv word "Map"
    MapTask* mWhiteMap;                   // +0x25C, 0x80533520: titlle_white.map
    int mTitleNo;                         // +0x260, 0x80531FB0: print format "title%02d"
    int mIsLogoBgmStarted;                // +0x264, 0x80531FB4: mLogoBgm has been started
    atn::Bgm mLogoBgm;                    // +0x268, music of the logos
    atn::Bgm mTitleBgm;                   // +0x27C, music of the title
    atn::EfpFile mLogoEfp;                // +0x290, constructed at 0x80531FC8: effects of the logos
    atn::EfpFile mTitleEfp;               // +0x29C, constructed at 0x80531FD0: effects of the title
    int mQueryStep;                       // +0x2A8, 0x80532014
    int mState;                           // +0x2AC
    int mLastState;                       // +0x2B0
    int mChoice;                          // +0x2B4, CHOICE_, choice of the menu
    int mCursorIndex;                     // +0x2B8
    int mMenuIndex;                       // +0x2BC, 0x80532024: chosen line of the menu
    int mFrame;                           // +0x2C0, frames in this state
    int mNoSaveData;                      // +0x2C4, there is no save data
    atn::FadeColor* mFadeColor;           // +0x2C8, 0x8053202C: atn::FadeColor of the title
    atn::FadeCapture* mFadeCapture;       // +0x2CC, 0x80532524: atn::FadeCapture of the title
    std::vector<GimmickState> mGimmicks;  // +0x2D0, csv word "Gimmick"
    int mIsAreaChange;                     // +0x2DC, changes between the areas of mMapArea
    int mAreaIndex;                     // +0x2E0, area in mMapArea
    std::vector<AreaChange> mMapArea;  // +0x2E4
    float mFirst;                      // +0x2F0, 0x805335A4: variable "first"
    float mSecond;                     // +0x2F4, 0x805335C4: variable "second"
    float mOpSelect;                   // +0x2F8, 0x805335E4: variable "opSelect"
    float mOpCursor;                   // +0x2FC, 0x80533604: variable "opCursor"
    float mInFrame;                    // +0x300, 0x80533624: variable "inFrame"
    float mSelectFrame;                // +0x304, 0x8053363C: variable "selectFrame"
    unsigned char mUnk308[0xC];        // +0x308, never used
    atn::MindowsScopePtr mMindowsFolder;  // +0x314, destroyed at 0x805329C0: folder of the debug menu
    int mFreeCamera;                 // +0x318, debug label "FreeCamera"
    atn::Vector3 mCameraPos;         // +0x31C, debug label "CameraPos"
    atn::Vector3 mCameraTarget;      // +0x328, debug label "CameraTarget"
    atn::Vector3 mUnk334;            // +0x334, only set by the constructor
    float mCameraAngle;              // +0x340, debug label "CameraAngle"
    float mAspectOfs;                // +0x344, debug label "AspectOfs"
    CameraParam mLogoCamera;         // +0x348, while the logos are shown
    CameraParam mTitleCamera;        // +0x368, title, at once
    CameraParam mReturnCamera;       // +0x388, title, coming from the menu
    CameraParam mMenuCamera;         // +0x3A8
    CameraParam mDecidedCamera;      // +0x3C8, after the choice
    CameraParam* mCurrentCamera;     // +0x3E8, one of the five
    atn::RenderConfig::DamageEffect mLogoDamageEff;  // +0x3EC, effect for the logos
    // +0x410, effect for the title; mZoom is "Damage Zoom" in the debug menu
    atn::RenderConfig::DamageEffect mDamageEff;
    atn::RenderConfig::DamageEffect* mCurrentDamageEff;  // +0x434, one of the two
    atn::LH_Binary mTitleParamFile;  // +0x438, constructed at 0x8053216C: file title_param%02d.csv
    CameraParam mStart;              // +0x440, "Start" in title_param%02d.csv
    CameraParam mEnd;                // +0x460, "End"
    CameraParam mLoad;               // +0x480, "Load"
    char mMapFilename[0x100];        // +0x4A0, file name of the map
    char mUiFilename[0x100];         // +0x5A0, layout file name, 0x80532EB0
    atn::MotionSetRefHolder mPreload;  // +0x6A0, preload/title%02d.pk; the class is used for all .pk files
    int mStopTime;                   // +0x6A4, debug label "StopTime"
    unsigned char mUnk6A8[0x18];     // +0x6A8, never used
    // +0x6C0, start of a save file, read by 0x803CE448 (see GameSaveBackground +0x180)
    signed char mSystemSaveData[0x20];
    GameLoadBackground* mLoadBackground;  // +0x6E0, 0x805321F8: GameLoadBackground of the title
    GameLoadTask* mLoadTask;         // +0x6E4, 0x80532B4C: GameLoadTask of the title
    GameSaveBackground* mSaveBackground;  // +0x6E8, 0x805321FC: GameSaveBackground of the title
    MapSettings mMapSettings;        // +0x6EC, settings of mMap, set when the logos are over
    int mButtonHoldFrame;            // +0xBAC, frames that the buttons of mShowTitleText are down
    int mShowTitleText;              // +0xBB0, shows Config::mTitleText
    unsigned char mUnkBB4[0xC];      // +0xBB4, never used
};

#endif  // NEWTITLETASK_H
