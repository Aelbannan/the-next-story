#pragma once
#ifndef SETCONFIG_H
#define SETCONFIG_H

#include "atn/MindowsScopePtr.h"

// Settings of the "SetConfig" debug folder, sizeof 0xAC. The class name is in the RTTI at 0x807967A0. The names in
// quotes at the members are the labels in the debug menu (0x8057EAF4).
// The names of the members are descriptive, unless a comment says something else.
class SetConfig {
public:
    // The names of the five types are in LastWorld_tools.rso (.dwarf_type.SetConfig::CameraConfig and so on); the
    // folders of the debug menu tell which is which. The members have the names of the labels.
    // Settings of the GameCamera, folder "Camera".
    struct CameraConfig {
        // Inlined in GameCamera::UpdateDefault; the name is descriptive.
        bool IsFlag(unsigned int flag) const { return (mFlags & flag) == flag; }
        // 0x801156CC, name descriptive, weak
        bool IsReverseY() const {
            return (mFlags & FLAG_REVERSE_Y) == FLAG_REVERSE_Y;
        }
        // 0x801156F8, name descriptive, weak
        bool IsReverseX() const {
            return (mFlags & FLAG_REVERSE_X) == FLAG_REVERSE_X;
        }
        // 0x801156E0, name descriptive, weak
        float GetRotSpeedRate() const { return 1.0f + 0.3f * (mCameraRotSpeed - 1.0f); }

        void SetDefault();  // inlined in 0x8057E8C8 and 0x8057EF44 like those of the next structs, name descriptive

        // +0x00, "AttackTurnSpeed": the camera turns behind the player in some actions (GameCamera::CheckModeChange)
        float mAttackTurnSpeed;
        float mTurnSpeed;  // +0x04, "TurnSpeed": the same in general (GameCamera::StartRollBack)
        float mRollbackSpeed;  // +0x08, "RollbackSpeed": the camera follows a turn of the player (0x8037F9AC)
        float mCameraRotSpeed;  // +0x0C, "CameraRotSpeed": speed of the camera while the player aims (0x80384188)
        // +0x10, flags: 1 and 2 invert the camera stick, 4 and 8 the same while the player aims
        // (GameCamera::UpdateShoot), 0x10 lets the camera swing (GameCamera::ApplySwing)
        unsigned int mFlags;
        float mRotDelay;  // +0x14, "RotDelay": frames until the camera follows the player, times 10 (0x8037F9AC)
    };

    // Settings of the controller, folder "Controller", sizeof 0x1C (0x801231D0 reads them through 0x80122280).
    struct ControllerConfig {
        void SetDefault();

        int mUnk00;  // +0x00, only cleared
        // +0x04, "AttackType": ATTACK_TYPE_; with the normal one no protection from damage in
        // CTRL_SUB_ATTACK_NEXT (CharaTask::IsIgnoreHit)
        int mAttackType;
        int mDiveType;  // +0x08, "DiveType", DIVE_TYPE_: first setting of the page "option_controller_b" (0x80521E84)
        // +0x0C, "InTacviewType", IN_TACVIEW_TYPE_: swaps the commands 8 and 9 of the controller page
        // (NewCampPartsOption::ExchangeCommandNames), selects the texture of a button
        // (MP::D2AMpMenuSetMessage::DrawSlots, GameUI::SetButtonHelp)
        int mInTacviewType;
        int mGatheringType;       // +0x10, GATHERING_TYPE_: swaps the commands 6 and 7, or L and ZL (0x803E3468)
        unsigned char mUnk14[8];  // +0x14, cleared (SetConfig::SetDefault), never read
    };

    // Settings of the first half of the screen page, folder "BattleUI",
    // copied as a whole in ConfigSaveData::Load like the next one, folder "EventUI".
    struct BattleUIConfig {
        // Values of mDrawHateLine. Names from the texts of the options menu: OFF, MIN, NORMAL, MAX.
        enum { HATE_LINE_OFF = 0, HATE_LINE_MIN = 1, HATE_LINE_NORMAL = 2, HATE_LINE_MAX = 3 };
        void SetDefault();

        int mDrawHateLine;           // +0x00, "DrawHateLine", HATE_LINE_: which lines are shown (0x801055A8)
        int mDrawEnemyHP;            // +0x04, "DrawEnemyHP": shows the HP of the characters (GameUI::UpdateScreen)
        int mDrawEnemyPopup;         // +0x08, "DrawEnemyPopup": shows the numbers of the damage of the own side
                                     // (0x80108C10)
        int mDrawFriendPopup;        // +0x0C, "DrawFriendPopup": shows the numbers of the damage of the enemies
                                     // (0x80108C10)
        unsigned char mUnk10[0x10];  // +0x10, cleared (SetConfig::SetDefault), never read
    };
    struct EventUIConfig {
        // Values of mEventSkipType. Names descriptive.
        enum {
            EVENT_SKIP_NEVER = 0,
            EVENT_SKIP_NORMAL = 1,  // after 90 frames
            EVENT_SKIP_AT_ONCE = 2
        };
        void SetDefault();

        int mShowDialog;            // +0x00, "ShowDialog"
        int mShowTutorial;          // +0x04, "ShowTutorial": shows the tutorials (0x80370914)
        int mEventSkipType;         // +0x08, "EventSkipType", EVENT_SKIP_
        int mEventCameraControl;    // +0x0C, "EventCameraControl"
        unsigned char mUnk10[0xC];  // +0x10, cleared (SetConfig::SetDefault), never read
    };

    ControllerConfig& GetController() { return mController; }  // 0x80122280, name descriptive
    bool IsAutoAttack() const { return mController.mAttackType == ATTACK_TYPE_NORMAL; }  // 0x801231B8, name descriptive

    int GetShakeType() const { return mShakeType; }          // 0x803D6FE4, weak, name descriptive
    int GetSwingReplay() const { return mSwingReplay; }  // 0x801237E0, name descriptive, weak
    int GetWindKey() const { return mWindKey; }  // 0x801231C8, name descriptive, weak
    const EventUIConfig& GetEventUI() const { return mEventUI; }   // 0x801237E8, name descriptive, weak
    int IsPlayerHpBarShow() const { return mPlayerHpBarShow; }     // 0x803D703C, weak, name descriptive
    const BattleUIConfig& GetBattleUI() const { return mBattleUI; }  // 0x803D7174, weak, name descriptive
    const CameraConfig& GetCamera() const { return mCamera; }  // 0x801156D8, name descriptive

    // Bits of CameraConfig::mFlags. The names are descriptive.
    enum {
        FLAG_STICK_REVERSE_Y = 0x1,
        FLAG_STICK_REVERSE_X = 0x2,
        FLAG_REVERSE_Y = 0x4,
        FLAG_REVERSE_X = 0x8,
        FLAG_AMBIENT_CAMERA = 0x10
    };
    // Values of the settings of ControllerConfig. Names from the texts of the options menu where it has one, the others
    // are descriptive.
    enum { ATTACK_TYPE_NORMAL = 0, ATTACK_TYPE_MANUAL = 1 };  // the first attacks by itself
    enum { DIVE_TYPE_ALWAYS = 0, DIVE_TYPE_GUARD = 1 };       // 「いつでも」, 「ガード時のみ」
    // Button that opens the commands; the actions of a manual attacker are on the other one.
    enum { IN_TACVIEW_TYPE_UP = 0, IN_TACVIEW_TYPE_DOWN = 1 };
    // Button of the gathering (L, ZL); crouching and turning the camera are on the other one.
    enum { GATHERING_TYPE_C = 0, GATHERING_TYPE_Z = 1 };
    // Values of mWindKey, buttons of a charge. Names descriptive, from CharaPadData::GetKey and TacView.
    enum {
        WIND_KEY_A_RELEASE = 0,  // the place is chosen when A is released or pressed
        WIND_KEY_A_PRESS = 1,    // the place is chosen by A on an area
        WIND_KEY_C = 2           // charges with KEY_C, A ends it
    };
    // Values of mShakeType, how the player gets free. Names descriptive, from CharaPadData::IsShaken.
    enum { SHAKE_TYPE_REMOTE = 0, SHAKE_TYPE_STICK = 1 };

    // Settings of the sound, folder "Sound", copied as a whole in 0x80524F3C.
    struct SoundConfig {
        // Values of mSoundType. Names from the SC_SND_ values of the system settings.
        enum { SOUND_TYPE_SURROUND = 0, SOUND_TYPE_STEREO = 1, SOUND_TYPE_MONO = 2 };
        int mSoundType;    // +0x00, "SoundType", 0 to 2, selects a mode of the SoundManager
        float mBgmVolume;  // +0x04, "BGM Volume", 0.0 to 1.0
        float mSeVolume;   // +0x08, "SE Volume"
        float mVoiceVolume;  // +0x0C, "Voice Volume"
    };

    static SetConfig* GetInstance() { return instance_; }  // 0x801156C4, name descriptive
    static SetConfig* instance_;  // 0x8087F9C0

    static void CreateInstance();          // 0x8057E8C8, name descriptive: creates instance_
    SetConfig();                           // inlined in SetConfig::CreateInstance
    void InitMindows();                    // 0x8057EAF4, name descriptive: builds the debug menu
    void SetDefault();                     // 0x8057EF44, name descriptive: sets the default values
    // 0x8057F0FC, name descriptive: takes the sound mode from the settings of the console
    void LoadSoundMode();
    void SetSoundMode(int mode);           // 0x8057F158
    void SetBrightness(int brightness);    // 0x8057F19C
    void SetSound(const SoundConfig& sound);  // 0x8057F1B8

    // Inlined in NewCampPartsOption::SaveSettings and LoadSettings; the names are descriptive.
    int GetFlag(unsigned int flag) const { return (mCamera.mFlags & flag) != 0; }
    void SetFlag(unsigned int flag, int isOn) {
        if (isOn) {
            mCamera.mFlags |= flag;
        } else {
            mCamera.mFlags &= ~flag;
        }
    }

    // 0x8052C0EC, name descriptive. The second look of the camp menu, with dark boards and bright texts, is switched off:
    // always 0 in this version instead of mCampVariation. NewCampTask refreshes its pages after a change.
    int GetCampVariation() const { return 0; }

    atn::MindowsScopePtr mFolder;  // +0x00
    int mShakeType;  // +0x04, "shakeType", SHAKE_TYPE_: the picture of the lever (GameUI::UpdateScreen)
    int mSwingReplay;  // +0x08, "SwingReplay": selects the button shown for the view of the battlefield (0x8036C010)
    int mPlayerHpBarShow;  // +0x0C, "PlayerHpBarShow": shows the HP of the player (GameUI::UpdateScreen)
    int mAutoSave;  // +0x10, "autoSave": the script asks for a save (GameEventScript::ExecComCheckPoint)
    int mTacviewHint;  // +0x14, "TacviewHint": shows the help of the commands in the TacView (0x805AA99C, 0x805AD120)
    int mDrawHateLine;  // +0x18, "DrawHateLine": shows the lines of the hate (BattleTask::UpdateHateLines)
    // +0x1C, "CampVariation": set to 1 when the controller is shaken in the camp menu (NewCampTask::Execute), never read
    int mCampVariation;
    int mWindKey;  // +0x20, "WindKey", WIND_KEY_: button that ends a charge (0x801A37DC)
    ControllerConfig mController;  // +0x24
    CameraConfig mCamera;        // +0x40
    BattleUIConfig mBattleUI;    // +0x58
    EventUIConfig mEventUI;      // +0x78
    SoundConfig mSound;          // +0x94
    int mBrightness;             // +0xA4, -5 to 5 (SetConfig::SetBrightness)

    virtual ~SetConfig();  // 0x8057E840; it stands after the members, the vtable pointer is at +0xA8
};

#endif  // SETCONFIG_H
