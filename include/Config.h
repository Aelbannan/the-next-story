#pragma once
#ifndef CONFIG_H
#define CONFIG_H

#include "atn/MindowsScopePtr.h"
#include "atn/Scene.h"
#include "atn/Vector2.h"
#include "atn/Vector3.h"
#include "atn/static_string.h"

// Input of the player: turns an action of the game (0 to 0x35) into the button that the settings and the controller
// give it. CharaPadData.cpp. The class name is in LastWorld_tools.rso, which imports the four methods Update(int),
// On(int) const, Press(int) const and IsPadDisable() const of it from the game; they are the only ones with these
// signatures and meanings here. sizeof 0x50.
// Member names without a source in their comment are descriptive.
struct CharaPadData {
    // Actions that the methods get, the ids of GetKey. Names descriptive, after what the callers do; the other ids up
    // to ACTION_NUM have no clear use.
    enum {
        ACTION_DECIDE = 0,
        ACTION_CANCEL = 1,
        ACTION_INTERACT = 2,             // does what the button help shows, or attacks
        ACTION_ATTACK = 4,               // only without the automatic attack
        ACTION_CHANT = 5,                // charges the magic, letting go casts it (chr::ControlMagic)
        ACTION_SHOOT = 6,
        ACTION_GUARD = 7,
        ACTION_ATTRACT_HATE = 8,
        ACTION_CHARGE = 9,               // KEY_A or KEY_C, after SetConfig::WIND_KEY_
        ACTION_REPLAY = 11,
        ACTION_CAMP_MENU = 16,
        ACTION_ROLL_BACK = 17,           // the camera turns behind the player
        ACTION_CROUCH = 18,
        ACTION_HIDE = 19,
        ACTION_HIDE_SIDE = 21,           // looks out from a hiding place
        ACTION_DIVE = 22,
        ACTION_BOLT_PREVIOUS = 23,
        ACTION_BOLT_NEXT = 24,
        ACTION_BOLT_RESET = 26,
        ACTION_CHANGE_TARGET = 30,
        ACTION_CANNONBALL_RELEASE = 31,
        ACTION_CANNONBALL_AIM = 32,
        ACTION_CANNONBALL_THROW = 33,
        ACTION_SHAKE = 34,               // the remote is shaken or a stick moved to get free
        ACTION_HOLD_A = 35,              // A held for 8 frames, nobody asks for it
        ACTION_LOOK = 36,                // looks at a marked place, zoom while aiming
        ACTION_TUTORIAL_AUTO = 37,       // chooses the automatic attack
        ACTION_TUTORIAL_MANUAL = 38,
        ACTION_EVENT_SKIP = 39,
        ACTION_EVENT_SKIP_DECIDE = 40,   // second press
        ACTION_TUTORIAL_HELP = 41,
        ACTION_TUTORIAL_CLOSE = 42,
        ACTION_POPUP_CLOSE = 43,
        ACTION_MINI_MAP = 45,
        ACTION_TACVIEW_LINE = 46,
        ACTION_WEAKPOINT = 48,
        ACTION_BATTLE_VIEW = 49,
        ACTION_BUTTON_C = 50,            // 50 and 51: only for the hints, C and Z or L and ZL
        ACTION_BUTTON_Z = 51,
        ACTION_MESSAGE_LIST = 52,
        ACTION_CHANGE_MODE = 53          // in the lobby of the online game
    };
    enum { ACTION_NUM = 0x36 };

    CharaPadData();  // 0x801222D4
    // 0x80122330, name in LastWorld_tools.rso: counts how long buttons are held, each frame
    void Update(int isReset);
    // 0x8012256C, name descriptive: frees the locked actions whose button is no longer held
    void UpdateLocks();
    // 0x80122C70, name descriptive: button (atn::Pad::Key) of an action, KEY_NONE for none
    int GetKey(int id) const;
    int Repeat(int id) const;         // 0x801237F0, name descriptive: button pressed or repeating
    int Release(int id) const;        // 0x80123C7C, name descriptive: the same with atn::Pad::Release
    int IsShaken(int id) const;       // 0x8012476C, name descriptive: a stick is moved far, only for ACTION_SHAKE
    int IsPadDisable() const;         // 0x80124B60, name in LastWorld_tools.rso: is a menu of the player open
    void LockKey(int key, int lock);  // 0x80124BFC, name descriptive: locks the actions of a button
    // 0x801248DC, name descriptive: how far the stick is moved;
    // the rotation that it points to is stored if the pointer is not null.
    float GetStick(atn::Vector3* rotation) const;
    int Press(int id) const;        // 0x801231D0, name in LastWorld_tools.rso: button pressed since this frame
    int On(int id) const;           // 0x801240B4, name in LastWorld_tools.rso: button held down
    // 0x80124BE4, name descriptive: takes over the rotation of the camera and clears mKeepDirectionFrame
    void ResetCameraRotation();
    // 0x80124C6C, name descriptive: place of a button in the texture, depends on the controller
    atn::Vector4 GetButtonUv(int id) const;

    int mCrouchButtonFrame;       // +0x00, frames that ACTION_ROLL_BACK is held while crouching is allowed
    int mWindButtonFrame;         // +0x04, frames that the button of ACTION_ATTRACT_HATE is held
    int mAction3Frame;            // +0x08, frames that the button of the action 3 is held, for ACTION_HOLD_A
    float mCameraRotationY;       // +0x0C, direction of the camera that the stick is relative to
    int mKeepDirectionFrame;      // +0x10, frames that the stick keeps its direction after the camera changed
    unsigned char mLocked[ACTION_NUM];  // +0x14, the action is locked until its button is let go
    int mGuardButtonFrame;        // +0x4C, frames that the button of ACTION_GUARD is held
};

// Game settings and debug switches. sizeof 0x1144 (allocated by Config::CreateInstance).
// The constructor 0x80185B2C writes every member. The debug menu 0x80186520 gives most of them a
// label and a type; those are named after their label. Switches are ints there, not bools.
// The names of the nested structs come from the constructors listed in LastWorld_tools.rso.
// Member names without a source in their comment are descriptive.
class Config {
public:
    // Values of mMiniMapRotationMode. Names descriptive.
    enum { MINI_MAP_ROTATION_NONE = 0, MINI_MAP_ROTATION_PLAYER = 1, MINI_MAP_ROTATION_CAMERA = 2 };
    // Values of mLogMessageMode. Names descriptive.
    enum {
        LOG_MESSAGE_OFF = 0,
        LOG_MESSAGE_LIST = 1,  // the last eight lines
        LOG_MESSAGE_TIMED = 2  // each line for 150 frames
    };
    // Values of mCurrentLevel. Names from the folders of mDifficulty in the debug menu, "Normal" and "VeryHard".
    enum { LEVEL_NORMAL = 1, LEVEL_VERY_HARD = 3 };
    // Menu folders "Easy", "Normal", "Hard" and "VeryHard".
    struct DifficultyInfo {
        void AddMenu(atn::MindowsFolder* folder);

        float mLevelMul;      // +0x00
        int mLevelAdd;        // +0x04
        float mLevelMulBoss;  // +0x08
        int mLevelAddBoss;    // +0x0C
        float mHPMul;         // +0x10
        int mHPAdd;           // +0x14
        float mAttack;        // +0x18
        int mAttackAdd;       // +0x1C
    };

    // Menu folder "DebugCamera".
    // The names of the members are those of the texts, without the "m" of other classes: the size of the record in the
    // debug symbols of LastWorld_tools.rso fits only like this.
    struct DebugCameraParam {
        float nearClip;      // +0x00
        float farClip;       // +0x04
        float angleOfView;   // +0x08
        float moveSpeed;     // +0x0C
        float zRot;          // +0x10
    };

    // Menu folder "SceneDebug": what the scene debug display draws.
    // The names of the members are those of the texts, without the "m" of other classes: the size of the record in the
    // debug symbols of LastWorld_tools.rso fits only like this.
    struct SceneConfig {
        int enabled;            // +0x00
        int movePoint;          // +0x04
        int hidePoint;          // +0x08
        int warpPoint;          // +0x0C
        int interactionPoint;   // +0x10
        int attentionPoint;     // +0x14
        int eventBox;           // +0x18
        int eventSphere;        // +0x1C
        int aiArea;             // +0x20
        int gimmick;            // +0x24
        int cameraBox;          // +0x28
        int bgmBox;             // +0x2C
    };

    // Menu folder "Player".
    struct PlayerConfig {
        int mShakeType;               // +0x00, SetConfig::SHAKE_TYPE_
        float mLockOnSearchLength;    // +0x04
        float mLockOnSearchAngle;     // +0x08
        int mHateAttackedNum;         // +0x0C
        int mHateAttackedDelayFrame;  // +0x10
        float mHateAbsorbHpRate;      // +0x14
        int mUnk18;                   // +0x18, never read
        int mDashAttack;              // +0x1C, attacks out of range become a jump or a dash
        float mLockOnLen;             // +0x20
        float mLockOnReleaseLen;      // +0x24
        float mLockOnTheta;           // +0x28
        int mAttackHitNum;            // +0x2C, hits of a normal attack
        int mAttackNextHitNum;        // +0x30, hits of the attack after it
        int mArcherChangesArmsInHide;  // +0x34, CharaTask::ChangesArmsInHide for a player that is an archer
        int mCannonballByButton;      // +0x38, 1: aim and throw with the buttons, 0: by swinging the remote
        int mAddExpImmediately;       // +0x3C
        int mLevelCorrection;         // +0x40
        int mLevelCap;                // +0x44
        int mDefaultCameraInChant;    // +0x48, the guard button brings the normal camera back during a chant
        int mAlwaysBirdview;          // +0x4C
        int mCircleComboType;         // +0x50
        int mExpKillBounus;           // +0x54
        int mCounterBonus;            // +0x58
        int mUnk5C;                   // +0x5C, never read
        float mBtnAtkCorrectRadius;   // +0x60
        float mBtnAtkCorrectTheta;    // +0x64
        float mBtnAtkCutFrame;        // +0x68
        int mAttackEndWait;           // +0x6C
        float mAttackGuardWait;       // +0x70
        float mBtnAtkChargeStart;     // +0x74
        float mMagicCutFrame;         // +0x78
        int mWallMountleTest;         // +0x7C
        int mFlickMagic;              // +0x80
        float mAttackMinDamage;       // +0x84
        int mLvBonusEnemyRandOfs;     // +0x88
        int mLvBonusType;             // +0x8C
        float mLvBonusDamage[11];     // +0x90, by level difference, -5 to 5 (Config::GetLvBonusDamage)
        int mUnkBC;                   // +0xBC, only cleared
        int mOverdriveExplosion;      // +0xC0
        int mPlayableVoice;           // +0xC4
        float mPickSucceedBounus;     // +0xC8
        float mSummonExpBounus;       // +0xCC
        int mTacViewWind;             // +0xD0
        int mUseManualPower;          // +0xD4, mManualPower counts
        float mManualPower;           // +0xD8
        int mTouchHelp;               // +0xDC
        float mHeadShootDamage;       // +0xE0
        float mHeadShootSubDamage;    // +0xE4
        int mNewDiveMode;             // +0xE8
        int mAlwaysAttackedSpecial;   // +0xEC, the special end of an enemy comes without its conditions
    };

    // Menu folder "Guard".
    struct GuardConfig {
        float mTheta;              // +0x00
        int mGuardDamage;          // +0x04
        int mGuardHide;            // +0x08
        float mMagicNormalGuard;   // +0x0C
        float mMagicPerfectGuard;  // +0x10
        float mAvoidRate;          // +0x14
        float mDiveDamageRatio;    // +0x18
    };

    // Menu folder "Hate". The line colours are 0xAARRGGBB.
    struct HateConfig {
        int mTargetedNumDefault;        // +0x00
        int mHideDown;                  // +0x04
        int mTargetSightDown;           // +0x08
        int mHateRatioDown;             // +0x0C
        int mHateLineFadeout;           // +0x10
        unsigned int mLineColorNormal;  // +0x14
        unsigned int mLineColorSword;   // +0x18
        unsigned int mLineColorArcher;  // +0x1C
        unsigned int mLineColorMagic;   // +0x20
        int mPlayerMinusHate;           // +0x24
        int mIgnoreLongHateEnabled;     // +0x28
        int mIgnoreLongHateValue[10];   // +0x2C, by area: SP, HM, GG, LZ, UD, GI, BS, RN, MN, DM
        int mIgnoreLongHateRand[10];    // +0x54
    };

    // Menu folder "AttractHate".
    struct AttractHateConfig {
        int mParamIndex;          // +0x00
        int mTimeReset;           // +0x04
        int mButtonReset;         // +0x08
        int mHideReset;           // +0x0C
        int mBattleEndReset;      // +0x10
        int mButtonRetry;         // +0x14
        int mNoCharge;            // +0x18
        int mNoGauge;             // +0x1C
        int mFriendAttract;       // +0x20
        int mFriendAttractFrame;  // +0x24
        int mTransfer;            // +0x28
        int mCoolDownFrame;       // +0x2C
        int mHairColor;           // +0x30
        int mHairScale;           // +0x34
        int mEnemyAIChange;       // +0x38
        int mExplosion;           // +0x3C
        float mExplsnAddHateAtt;  // +0x40
        float mExplsnAddDamage;   // +0x44
        float mExplsnAddTime;     // +0x48
    };

    // The only constructor name left for 0x80184A64; not in the menu. Values for SteerVehicle, whose functions are empty.
    struct SteeringConfig {
        SteeringConfig();  // 0x80184A64

        int mEnabled;  // +0x00
        int mUnk04;    // +0x04, only set by the constructor
        int mUnk08;    // +0x08, only set by the constructor
        float mUnk0C;  // +0x0C, only set by the constructor
        float mUnk10;  // +0x10, only set by the constructor
        float mUnk14;  // +0x14, only set by the constructor
        float mUnk18;  // +0x18, only set by the constructor
        float mUnk1C;  // +0x1C, only set by the constructor
        float mUnk20;  // +0x20, only set by the constructor
        float mUnk24;  // +0x24, only set by the constructor
        float mUnk28;  // +0x28, only set by the constructor
        float mUnk2C;  // +0x2C, only set by the constructor
        float mUnk30;  // +0x30, only set by the constructor
        int mUnk34;    // +0x34, only set by the constructor
        int mUnk38;    // +0x38, only set by the constructor
    };

    // Menu folder "Surround".
    // The names of the members are those of the texts, without the "m" of other classes: the size of the record in the
    // debug symbols of LastWorld_tools.rso fits only like this.
    struct SurroundConfig {
        int enabled;               // +0x00
        int mode;                  // +0x04
        float playerDamageRatio;   // +0x08
        float enemyDamageRatio;    // +0x0C
        float forceRatio;          // +0x10
        float battleWaitRatio;     // +0x14
        float moveSpeedRatio;      // +0x18
    };

    // Menu folder "UI".
    struct UIConfig {
        int mShowPlayerUI;       // +0x00
        int mShowActionIcon;     // +0x04
        int mShowBattleCommand;  // +0x08
        int mShowReleadBar;      // +0x0C
        int mShowDownIcon;       // +0x10
        float mTipsYOffset;      // +0x14
        int mShowItemName;       // +0x18, also labelled "ShowReleadBar"; lists draw the name of the item
    };

    // Guards of the chase (ChaserGuard.cpp). LoadChaseParam reads it from /boot/chase_param.csv; members are
    // named after their column.
    struct ChaseConfig {
        ChaseConfig();  // 0x80184B4C

        int mDrawDebugInfo;        // +0x00
        float mVisChaseDistance;   // +0x04
        float mVisSearchDistance;  // +0x08
        float mVisAngle;           // +0x0C
        float mHearWalk;           // +0x10
        float mHearRun;            // +0x14
        float mCatchDistance;      // +0x18
        float mScanRate;           // +0x1C
        float mWalkSpeed;          // +0x20
        float mRunSpeed;           // +0x24
        float mLostSpeed;          // +0x28
        float mReturnSpeed;        // +0x2C
        int mLoseTime;             // +0x30
        int mFindTime;             // +0x34
        int mChaseDelay;           // +0x38
        int mCatchDelay;           // +0x3C
        int mWaitTime;             // +0x40
        float mCatchDamage;        // +0x44
        int mReleaseSwingCount;    // +0x48
        int mCapturedTime;         // +0x4C
        atn::Vector3 mDirectionOffset;  // +0x50, offset of the chase direction effect from the player
        float mDirectionAngle;     // +0x5C, its angle around the view axis
    };

    // People who run in the chase (ChaserNpc.cpp), from the "ch" columns of the same file.
    // The names of the members are those of the texts, without the "m" of other classes: the size of the record in the
    // debug symbols of LastWorld_tools.rso fits only like this.
    struct ChaseNpcConfig {
        ChaseNpcConfig();  // 0x80184AD4

        int drawDebugInfo;         // +0x00
        float walkSpeed;           // +0x04
        float minSpeed;            // +0x08
        float maxSpeed;            // +0x0C
        float acceleration;        // +0x10
        int runToWalkFrames;       // +0x14
        float runToWalkDistance;   // +0x18
        float seeRunDistance;      // +0x1C
        float minRunDistance;      // +0x20
        float runStopDistance;     // +0x24
        float catchDistance;       // +0x28
        int catchRest;             // +0x2C
        float nearVisDistance;     // +0x30
        float nearVisAngle;        // +0x34
        float deceleration;        // +0x38
        int decelerationFrames;    // +0x3C
        int runnerHit;             // +0x40
        int playerHit;             // +0x44
    };

    // Menu folder "Title".
    struct TitleConfig {
        TitleConfig()
            : mBgmStart(0),
              mBgmFadeTime(20),
              mMaskFadeTime(90),
              mTitleFadeStart(255),
              mCompanyFadeStart(300),
              mPushAFadeStart(740) {}

        void AddMenu(atn::MindowsFolder* folder);

        int mBgmStart;          // +0x00
        int mBgmFadeTime;       // +0x04
        int mMaskFadeTime;      // +0x08
        int mTitleFadeStart;    // +0x0C
        int mCompanyFadeStart;  // +0x10
        int mPushAFadeStart;    // +0x14
    };

    // Menu folder "GameOver".
    struct GameOverConfig {
        GameOverConfig() : mLogoFadeStart(45) { mEasyModeType = 1; }

        void AddMenu(atn::MindowsFolder* folder);

        int mEasyModeType;   // +0x00
        int mLogoFadeStart;  // +0x04
    };

    // Where a speaking head of the dialog stands. Menu folders "Left" and "Right".
    struct DialogHeadConfig {
        void AddMenu(atn::MindowsFolder* folder);

        atn::Vector2 mViewPos;    // +0x00
        atn::Vector2 mViewSize;   // +0x08
        atn::Vector3 mPos;        // +0x10
        atn::Vector3 mCamPos;     // +0x1C
        atn::Vector3 mCamTarget;  // +0x28
        float mCamAngleOfView;    // +0x34
    };

    // Menu folder "Dialog".
    struct DialogConfig {
        DialogConfig();  // 0x80184C30

        void AddMenu(atn::MindowsFolder* parent);  // 0x801856B8, name descriptive: adds the menu folder

        DialogHeadConfig mLeft;          // +0x00, menu folder "Left"
        DialogHeadConfig mRight;         // +0x38, menu folder "Right"
        DialogHeadConfig mRightPc107;    // +0x70, without a menu folder, for the model pc107
        atn::Scene mScenes[2][2];        // +0xA8, left, left dark, right, right dark; two indices in 0x80226B28
        int mUseWaitMotion;              // +0xB78
        int mUseLipSync;                 // +0xB7C
    };

    Config();  // 0x80185B2C

    static void CreateInstance();  // 0x80185AD4, name descriptive: creates instance_
    void InitMindows();         // 0x80186520, name descriptive: builds the debug menu
    void ReadConfig(const char* fileName);  // 0x80187C44, name descriptive: turns some debug settings off
    float GetLvBonusDamage(int levelDifference) const;  // 0x80187CC0, name descriptive

    // Inline; large functions call the weak copies at 0x800F52F8 and 0x802F0998. The names are descriptive.
    static Config* Order() { return instance_; }  // name in LastWorld_tools.rso, assigned by elimination
    float GetCameraRadius() const { return mCameraRadius; }  // inlined in GameCamera::CheckBirdViewCollision
    int GetEnableMindows() const { return mEnableMindows; }  // weak at 0x8035FBF8
    int GetDrawChara() const { return mDrawChara; }        // inlined in 0x80149A30, the name is descriptive
    int GetDrawGameInfo() const { return mDrawGameInfo; }  // inlined in GameTask::Draw, the name is descriptive
    const UIConfig& GetUI() const { return mUI; }              // 0x803D6F60, weak
    // Both inlined in ConfigSaveData::Load; the names and the reference are in LastWorld_tools.rso.
    const PlayerConfig& GetPlayerConfig() const { return mPlayer; }
    void SetPlayerConfig(const PlayerConfig& player) { mPlayer = player; }
    PlayerConfig& GetPlayer() { return mPlayer; }              // 0x801231B0, weak
    CharaPadData& GetKeyInput() { return mKeyInput; }  // 0x80116BAC
    const HateConfig& GetHateConfig() const { return mHate; }  // 0x800F8098, the name is descriptive
    float GetGravity() const { return -98.1f / (mFrameRate * mFrameRate); }  // change of the speed in one frame
    int GetSteeringEnabled() const { return mSteering.mEnabled; }  // 0x8013C41C
    const SurroundConfig& GetSurround() const { return mSurround; }  // 0x8013C434
    float GetHealCircleSpeedRate() const { return mHealCircleSpeedRate; }  // 0x8013C50C

    atn::MindowsScopePtr mFolder;     // +0x000, debug-menu folder
    int mDrawSystemInfo;              // +0x004
    int mDrawCollision;               // +0x008
    int mDrawColliWire;               // +0x00C
    int mDrawColliAttrColor;          // +0x010
    int mDrawBirdViewColli;           // +0x014
    int mDrawMap;                     // +0x018, "DrawMap": gimmicks draw their models while it is set
    int mDrawMapBounds;               // +0x01C
    int mDrawChara;                   // +0x020
    int mUnk024;                      // +0x024, only set by the constructor
    int mFileListCache;               // +0x028
    int mUnk02C;                      // +0x02C, only set by the constructor
    int mFrameRate;                   // +0x030, frame rate: times in seconds are multiplied by it
    int mDrawCharaColli;              // +0x034
    int mDrawDamageSphere;            // +0x038
    int mDebugSceneFlag;              // +0x03C
    int mFloatInChant;                // +0x040, 1: a character rises in the air while it chants
    float mUnk044;                    // +0x044, only set by the constructor
    float mHealCircleSpeedRate;       // +0x048, speed of CharaAIData::ACT_MOVE_TO_CIRCLE
    int mDrawErrorMessage;            // +0x04C
    int mDetectTime;                  // +0x050, time of StartDetect when the target changes
    int mDrawCharaStatus;             // +0x054
    int mDrawCharaArea;               // +0x058
    int mDrawHateInfo;                // +0x05C
    int mEnableGoStraight;            // +0x060, read by CanGoStraight
    float mBirdViewMoveSpeed;         // +0x064
    int mBetrayTime;                  // +0x068, for CharaTask::mBetrayTime
    int mLogMessageMode;              // +0x06C
    int mLogMessageLimitLevel;        // +0x070
    int mDrawGimmickName;             // +0x074, "DrawGimmickName": gimmicks print their debug name while it is set
    int mPauseScriptExecute;          // +0x078
    int mEnableMindows;               // +0x07C
    int mAttackSetupTime;             // +0x080, argument of StartAttackSetup
    int mUnk084;                      // +0x084, only set by the constructor
    int mUnk088;                      // +0x088, only set by the constructor
    float mCameraRadius;              // +0x08C
    int mEnableMorale;                // +0x090
    int mUnk094;                      // +0x094, only set by the constructor
    int mEnableHoldBack;              // +0x098, partners wait for the player (CharaAIData::mHoldBack)
    int mUnk09C;                      // +0x09C, only set by the constructor
    float mUnk0A0;                    // +0x0A0, only set by the constructor
    int mFastSlowTime;                // +0x0A4, time of GetSlowTimeFriend and
                                      // GetSlowTimeEnemy while db::Skill::FLAG_HASTE works
    float mUnk0A8;                    // +0x0A8, only set by the constructor
    float mUnk0AC;                    // +0x0AC, only set by the constructor
    int mUseLookKey;                  // +0x0B0, the button must be pressed to look at a marked place
    int mUnk0B4;                      // +0x0B4, only set by the constructor
    int mBranchGateAsMessage;         // +0x0B8, the branch gate of a script behaves like a message
    int mUnk0BC;                      // +0x0BC, only set by the constructor
    float mUnk0C0;                    // +0x0C0, only set by the constructor
    int mBootLoad;                    // +0x0C4
    int mUnk0C8;                      // +0x0C8, only set by the constructor
    int mFriendlyFire;                // +0x0CC
    int mLevelUpViewType;             // +0x0D0, 1: from above, without other places for the characters
    int mCurrentLevel;                // +0x0D4, difficulty
    DifficultyInfo mDifficulty[4];    // +0x0D8
    int mKeepEnvMusic;                // +0x158, the music of the surroundings goes on
    int mIsChristmas;                 // +0x15C, other title, "BGM_EXTR004_WHAM" and other music
    int mUseDefaultProtector;         // +0x160, everybody wears the first armor
    int mTownAllLoad;                 // +0x164
    int mDrawHateAttInfo;             // +0x168
    int mAutoTensionSkillFriend;      // +0x16C
    int mDropItemType;                // +0x170
    int mVoiceLimitLevel;             // +0x174, "VoiceLimitLevel": 0x805602B0 changes a volume while it is 3 or more
    int mPreloadEventVoice;           // +0x178
    int mPreloadEventMA;              // +0x17C
    int mProcessSuccessiveEvent;      // +0x180
    int mDrawGameInfo;                // +0x184
    int mTownNeededCharaOnly;         // +0x188, a town only makes the characters that its script needs
    int mRandomEquip;                 // +0x18C
    int mLoadTownSubScript;           // +0x190
    int mIsDemo;                      // +0x194
    int mNoSave;                      // +0x198
    DebugCameraParam mDebugCamera;    // +0x19C
    int mUnk1B0;                      // +0x1B0, 2: Sequence adds the BootTask only; always 0
    atn::static_string<32, char> mStartSequence;  // +0x1B4, sequence unit name
    atn::static_string<32, char> mUnk1D4;  // +0x1D4, "--/--/-- --:--" at first, only set by the constructor
    atn::static_string<32, char> mTitleText;  // +0x1F4
    SceneConfig mScene;               // +0x214
    PlayerConfig mPlayer;             // +0x244
    GuardConfig mGuard;               // +0x334
    HateConfig mHate;                 // +0x350
    AttractHateConfig mAttractHate;   // +0x3CC
    SteeringConfig mSteering;         // +0x418
    SurroundConfig mSurround;         // +0x454
    UIConfig mUI;                     // +0x470
    CharaPadData mKeyInput;           // +0x48C
    const ChaseConfig& GetChase() const { return mChase; }  // inlined in ChaserGuard::UpdateLost, name descriptive
    // Inlined in LoadChaseParam, the names are descriptive.
    ChaseConfig& GetChase() { return mChase; }
    ChaseNpcConfig& GetChaseNpc() { return mChaseNpc; }
    ChaseConfig mChase;               // +0x4DC
    ChaseNpcConfig mChaseNpc;         // +0x53C
    TitleConfig mTitle;               // +0x584
    int mUnk59C;                      // +0x59C, not written by the constructor, never used
    GameOverConfig mGameOver;         // +0x5A0
    int mMiniMapRotationMode;         // +0x5A8
    int mUnk5AC;                      // +0x5AC, never read
    int mUseOcclusionModel;           // +0x5B0
    int mUseMergedModel;              // +0x5B4
    int mLoadDiscFiles;               // +0x5B8
    DialogConfig mDialog;             // +0x5BC
    int mSaveSlot;                    // +0x113C
    bool mSaveTutorialShown;          // +0x1140

    int GetEnableHoldBack() const { return mEnableHoldBack; }  // inlined in 0x8015F568 and 0x80160170, descriptive name

    static Config* instance_;  // 0x8087F0A8, name from LastWorld_tools.rso
};

#endif  // CONFIG_H
