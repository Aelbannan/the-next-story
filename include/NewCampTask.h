#pragma once
#ifndef NEWCAMPTASK_H
#define NEWCAMPTASK_H

#include "Event/Sequence.h"
#include "atn/Camera.h"
#include "atn/LH_Binary.h"
#include "atn/Light.h"
#include "atn/LoadMotionSet.h"
#include "atn/MindowsScopePtr.h"
#include "atn/RenderConfig.h"
#include "atn/Scene.h"
#include "atn/SoundHandle.h"
#include "atn/Task.h"
#include "atn/Vector3.h"
#include "atn/static_vector.h"
#include "std/vector.h"

class CharaTask;
class CosEditProtector;
class MapTask;
class NewCampPartsBase;
class NewCampPartsGmk;
class NewCampPartsHint;
class NewCampPartsItem;
class NewCampPartsMapSelect;
class NewCampPartsOption;
class NewCampPartsStatus;
class NewCampPartsTop;

namespace atn {
class FadeColor;
class ModelBase;
class XSCAObject;
}  // namespace atn

// A color of the layouts of the camp menu and the one that replaces it, sizeof 0x64.
// Line of database/camp/camp_font_conf.csv; the names are those of the debug menu.
struct CampFontConf {
    struct Color {
        Color() : mA(0), mR(0), mG(0), mB(0) {}

        int mA;  // +0x00
        int mR;  // +0x04
        int mG;  // +0x08
        int mB;  // +0x0C
    };

    int mTypeId;       // +0x00, column 「タイプID」, bits: 1 text, 2 texture, 4 window
    char mName[0x20];  // +0x04
    Color mBase;       // +0x24
    Color mBaseSdw;    // +0x34
    Color mAfter;      // +0x44
    Color mAfterSdw;   // +0x54
};

// sizeof 0x1380. Creator 0x8052A88C, constructor 0x8052A8F0, destructor 0x8052B014, vtable 0x80793830.
// A member typed int that is only cleared or tested may be a pointer or a flag; addresses name one access.
// The names of the members are descriptive, except those with the word of a layout,
// csv file or debug label behind them.
class NewCampTask : public atn::Task {
public:
    // Values of mPage and OpenOption::mPage. Names descriptive, after the part that ChangePage opens.
    enum {
        PAGE_TOP = 0,
        PAGE_STATUS = 1,
        PAGE_MAP_SELECT = 2,
        PAGE_ITEM = 4,
        PAGE_EQUIP = 5,       // CosEditProtector
        PAGE_OPTION = 6,
        PAGE_COLOR = 7,       // CosEditProtector, starts with the colors
        PAGE_HINT = 8
    };
    // sizeof 0x14, constructor 0x8052ACAC. The name is from LastWorld_tools.rso; that it is this type is an inference.
    struct OpenOption {
        OpenOption() : mPage(NewCampTask::PAGE_TOP), mPlaceId(-1), mUnk08(-1), mUnk0C(-1), mUnk10(-1) {}  // 0x8052ACAC

        int mPage;   // +0x00, page to open, starts as 0
        int mPlaceId;  // +0x04, starts as -1
        int mUnk08;  // +0x08, starts as -1, never read
        int mUnk0C;  // +0x0C, starts as -1, only set by the constructor
        int mUnk10;  // +0x10, starts as -1, never read
    };

    // Camera, scene and render settings of one map, sizeof 0x6B4. The constructor 0x8052ACDC is made by the compiler.
    // The name is in LastWorld_tools.rso, assigned by elimination.
    struct MapBackup {
        void Save();         // 0x8052E1A4, name descriptive: saves the current settings
        void Apply();        // 0x8052FA48, name descriptive: sets the saved ones

        atn::Camera mCamera;                       // +0x000
        atn::Light mLight;                         // +0x1F4
        atn::Color mClearColor;                    // +0x238
        atn::Color mUnk248;                        // +0x248, 0x805137FC, never used
        atn::Scene mScene;                         // +0x258
        atn::RenderConfig::Dof mDof;               // +0x50C
        atn::RenderConfig::Bloom mBloom;           // +0x53C
        atn::RenderConfig::GodRay mGodRay;         // +0x5BC
        atn::RenderConfig::ColorMatrix mColorMatrix;  // +0x604
        atn::RenderConfig::ShadowParam mShadow;    // +0x654
        atn::RenderConfig::GammaSettings mGamma;   // +0x67C
        unsigned char mUnk6B0[0x4];                // +0x6B0, never used
    };

    // Member of the party and its task, sizeof 0x8. The name is in LastWorld_tools.rso (static_vector<, 8>).
    struct MemberParam {
        MemberParam() : mPlayerType(0), mChara(0) {}  // 0x8052AFF4

        // Inlined in CosEditProtector::ExecBestEquipAll; the names are descriptive.
        int GetPlayerType() const { return mPlayerType; }
        CharaTask* GetChara() const { return mChara; }

        int mPlayerType;    // +0x00
        CharaTask* mChara;  // +0x04, 0 if it is not there
    };
    typedef atn::static_vector<MemberParam, 8> MemberList;

    explicit NewCampTask(atn::Task* parent);
    virtual ~NewCampTask();      // slot 0, 0x8052B014
    virtual bool Query();        // slot 1, 0x8052B190
    virtual void Execute();  // slot 2, 0x8052BD00
    virtual void Draw();         // slot 3, 0x8052C0F4

    void Open(const OpenOption& option);  // 0x8052C10C, name descriptive: opens the menu
    void StartClose();   // 0x8052C9C8, name descriptive: starts to close the menu, or closes it
    void Close();        // 0x8052CA70, name descriptive: closes the menu
    void UpdateCamera();  // 0x8052D46C, name descriptive: moves the camera
    void ChangePage(int page);  // 0x8052DEF0, name descriptive: changes the current page
    void ResetPage();  // 0x80530178, name descriptive: back to the first page
    // 0x80530330, name descriptive: sets mNextCameraPosOfs and mNextCameraTargetOfs at once
    void SetCameraOfs(atn::Vector3 posOfs, atn::Vector3 targetOfs);
    const MemberParam& GetMemberByType(int playerType) const;  // 0x80530388, name descriptive
    void ParseCampConfig();  // 0x805303D4, name descriptive: reads mCampConfigFile
    void ParseCampFontConf();  // 0x805305D4, name descriptive: reads mCampFontConfFile
    void StartFadeOut(int frame);  // 0x80530CD4, name descriptive: starts the fade mFadeColor
    void StartFadeIn(int frame);  // 0x80530D34, name descriptive: the other way
    // 0x80530D8C, name descriptive: takes the materials of the variation, which are always those of the model itself
    void ResetModelMaterialSet(int variation, atn::ModelBase* model);
    // 0x80530DB8, name descriptive: starts back 0 again, resets the materials and the frames of all pages and the fog;
    // called when the menu opens and after a change of SetConfig::GetCampVariation
    void RefreshPages();

    static NewCampTask* SetTask(atn::Task* parent);  // 0x8052A88C
    static std::vector<CampFontConf> sFontConfs;     // 0x807C912C, database/camp/camp_font_conf.csv

    // Inlined in NewCampPartsMapSelect::Draw; the names are descriptive.
    void SetNextCameraPosOfs(atn::Vector3 value) { mNextCameraPosOfs = value; }
    void SetNextCameraTargetOfs(atn::Vector3 value) { mNextCameraTargetOfs = value; }
    bool IsCameraStopped() const { return mIsCameraMove != 1; }  // 0x8052DED8, name descriptive
    MapBackup GetMenuBackup() { return mMenuBackup; }      // 0x805134F8, name descriptive, weak
    // Weak functions, the names are descriptive.
    int GetMemberNum() const { return mMembers.size(); }           // 0x801DA2F0
    MemberParam& GetMember(int index) { return mMembers[index]; }  // 0x801DA2F8

    OpenOption mOption;               // +0x48, constructed at 0x8052A920: the OpenOption of the menu
    int mIsOpen;                      // +0x5C, 0x8052A928: the menu is open
    int mQueryStep;                   // +0x60, 0x8052A934
    atn::FadeColor* mFadeColor;       // +0x64, 0x8052AC78: atn::FadeColor of the menu
    int mIsFadeOut;                   // +0x68, 1 after StartFadeOut, 0 after StartFadeIn
    atn::Camera mCamera;              // +0x6C, camera of the menu
    atn::Camera mFirstCamera;         // +0x260, the one of the first position
    atn::XSCAObject* mCameraAnime;      // +0x454, camera animation that runs
    float mCameraFrame;               // +0x458
    float mCameraStep;                // +0x45C, frames per update, negative to play it backwards
    MapTask* mMap;                    // +0x460, 0x8052AB94: map of the menu
    const OpenOption& GetOption() const { return mOption; }  // inlined in 0x8051EC54, the name is descriptive
    int IsCameraMove() const { return mIsCameraMove; }  // inlined in NewCampPartsStatus::Draw
    int GetPage() const { return mPage; }  // inlined in NewCampPartsItem::Draw, the name is descriptive
    int mPage;                        // +0x464, number of the current page
    MapBackup mMenuBackup;            // +0x468, constructed at 0x8052A96C, settings of the menu
    MapBackup mGameBackup;            // +0xB1C, constructed at 0x8052A974, settings from before the menu
    NewCampPartsTop* mPartsTop;       // +0x11D0, 0x8052ABB4: class NewCampPartsTop (RTTI)
    NewCampPartsStatus* mPartsStatus;  // +0x11D4, 0x8052ABC8: class NewCampPartsStatus (RTTI)
    NewCampPartsMapSelect* mPartsMapSelect;  // +0x11D8, 0x8052ABDC: class NewCampPartsMapSelect (RTTI)
    NewCampPartsItem* mPartsItem;     // +0x11DC, 0x8052ABF0: class NewCampPartsItem (RTTI)
    NewCampPartsOption* mPartsOption;  // +0x11E0, 0x8052AC04: class NewCampPartsOption (RTTI)
    CosEditProtector* mCosEditProtector;  // +0x11E4, 0x8052AC18: class CosEditProtector (RTTI)
    NewCampPartsHint* mPartsHint;     // +0x11E8, 0x8052AC40: class NewCampPartsHint (RTTI)
    NewCampPartsGmk* mPartsGmk;       // +0x11EC, 0x8052AC2C: class NewCampPartsGmk (RTTI)
    NewCampPartsBase* mCurrentParts;  // +0x11F0, current page (NewCampPartsBase::IsActivePage)
    NewCampPartsBase* mLastParts;     // +0x11F4, page before it
    int mIsCameraMove;                // +0x11F8, 1 while the camera moves
    atn::Vector3 mCameraPos;          // +0x11FC, position of the camera
    atn::Vector3 mCameraTarget;       // +0x1208
    float mCamAng;                    // +0x1214, debug label "CamAng"
    atn::MindowsScopePtr mMindowsFolder;  // +0x1218, constructed at 0x8052A9BC: folder of the debug menu
    int mFreeCamera;                  // +0x121C, debug label "FreeCamera"
    int mDispLocId;                   // +0x1220, debug label "DispLocId"
    MemberList mMembers;              // +0x1224, the party
    MemberList mActiveMembers;        // +0x1268, only the members that have a task
    int mIsCameraCurve;               // +0x12AC, 1: the camera follows mCameraCurve
    atn::BezierCubicCurve mCameraCurve;                // +0x12B0
    float mCameraCurveRate;           // +0x12D0, position on mCameraCurve
    atn::Vector3 mNextCameraPosOfs;   // +0x12D4, 0x80530248: mCameraPosOfs approaches it
    atn::Vector3 mNextCameraTargetOfs;  // +0x12E0, 0x8053025C: mCameraTargetOfs approaches it
    atn::Vector3 mCameraPosOfs;       // +0x12EC, 0x80530228: added to mCameraPos
    atn::Vector3 mCameraTargetOfs;    // +0x12F8, 0x80530238: added to mCameraTarget
    int mIsLastPartsHidden;           // +0x1304, 0x8052AA24
    int mShakeWaitFrame;              // +0x1308, frames until the next shake of the controller counts
    unsigned char mUnk130C[0x4];      // +0x130C, never used
    atn::RenderConfig::DamageEffect mDamageEff;  // +0x1310, from mCampConfigFile
    atn::LH_Binary mCampConfigFile;   // +0x1334, database/camp/camp_config.csv
    int mIsClosing;                   // +0x133C, 1 while the menu closes
    atn::SoundHandle mPageSound;      // +0x1340, sound of a page change
    atn::LH_Binary mCampFontConfFile;  // +0x1344, database/camp/camp_font_conf.csv
    atn::MotionSetRefHolder mPreload;  // +0x134C, /preload/camp.pk
    int mUnlockMapAll;                // +0x1350, debug label "UnlockMapAll"
    int mBackType;                    // +0x1354, debug label "BackType"
    int mLastBackType;                // +0x1358, the last mBackType
    int mInfoOnTime;                  // +0x135C, debug label "InfoOnTime"
    int mLastVariation;               // +0x1360, the last SetConfig::GetCampVariation()
    int mMapLinkDebug;                // +0x1364, debug label "MapLinkDebug"
    float mCameraSpeed;               // +0x1368, debug label "CameraSpeed"
    int mIsAspect43;                  // +0x136C, 1 on a 4:3 screen
    atn::Vector3 mCameraOfsAspect43;  // +0x1370, debug label "CameraOfs(Aspect4:3)"
    unsigned char mUnk137C[0x4];      // +0x137C, never used
};

#endif  // NEWCAMPTASK_H
