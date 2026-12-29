// CharaPadData, the input of the player (declared in Config.h). The file name follows the class: the game links these
// files in alphabetical order and this one stands between CharaMotionCommand and CharaPointMove.
#include "Config.h"

#include <string.h>

#include "GameTask.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "SetConfig.h"
#include "TacView.h"
#include "atn/Camera.h"
#include "atn/MatrixUtil.h"
#include "atn/Pad.h"
#include "atn/RenderManager.h"

// Is a menu of the player open while the game runs normally. Inlined everywhere; the name is descriptive.
static bool IsPlayerMenu() {
    if (GameTask::Order() != 0 && GameTask::Order()->GetState() == GameTask::STATE_PLAY) {
        if (TacView::GetInstance() != 0 && TacView::GetInstance()->IsOpen() == 0) {
            const PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
            if (player != 0) {
                return player->IsControlLocked() == true;
            }
        }
    }
    return false;
}

// The next functions ask the pad for a button; isChecked: none is pressed while a menu of the player is open.
// 0x80121F08, name descriptive
bool PressKey(int key, int isChecked) {
    if (key == atn::Pad::KEY_NONE || (isChecked && IsPlayerMenu())) {
        return false;
    }
    return atn::Pad::instance_->Press(atn::Pad::PORT_0, (atn::Pad::Key)key) != 0;
}

// 0x80121FD4, name descriptive
bool RepeatKey(int key, int isChecked) {
    if (key == atn::Pad::KEY_NONE || (isChecked && IsPlayerMenu())) {
        return false;
    }
    return atn::Pad::instance_->Repeat(atn::Pad::PORT_0, (atn::Pad::Key)key) != 0;
}

// 0x801220A0, name descriptive
bool ReleaseKey(int key, int isChecked) {
    if (key == atn::Pad::KEY_NONE || (isChecked && IsPlayerMenu())) {
        return false;
    }
    return atn::Pad::instance_->Release(atn::Pad::PORT_0, (atn::Pad::Key)key) != 0;
}

// 0x8012216C, name descriptive
bool OnKey(int key, int isChecked) {
    if (key == atn::Pad::KEY_NONE || (isChecked && IsPlayerMenu())) {
        return false;
    }
    return atn::Pad::instance_->On(atn::Pad::PORT_0, (atn::Pad::Key)key) != 0;
}

// Is a stick moved farther than a value. Only inlined; the name is descriptive.
static inline bool IsAnalog(atn::Pad::AnalogStick stick, float value, int isChecked) {
    if (isChecked && IsPlayerMenu()) {
        return false;
    }
    return atn::Pad::instance_->IsAnalogMoved(atn::Pad::PORT_0, stick, value) != 0;
}

// 0x80122238, name descriptive: button of the other actions (interact, hide, dive)
// while the button A attacks (manual attack)
int GetActionKey() {
    if (atn::Pad::instance_->IsClassicController(atn::Pad::PORT_0)) {
        return atn::Pad::KEY_MINUS_2;
    }
    return SetConfig::GetInstance()->GetController().mInTacviewType == 0;
}

// 0x80122288, name descriptive
bool IsCrouchEnabled() {
    bool result = true;
    if (GameTask::Order() != 0 && GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_CROUCH_OFF) != 0) {
        result = false;
    }
    return result;
}

// 0x801222D4
CharaPadData::CharaPadData()
    : mCrouchButtonFrame(0), mWindButtonFrame(0), mAction3Frame(0), mCameraRotationY(0.0f), mKeepDirectionFrame(0),
      mGuardButtonFrame(0) {
    memset(mLocked, 0, sizeof(mLocked));
}

// 0x80122330
void CharaPadData::Update(int isReset) {
    if (isReset) {
        mCrouchButtonFrame = 0;
        ResetCameraRotation();
        UpdateLocks();
        return;
    }
    if (On(ACTION_ROLL_BACK) && IsCrouchEnabled()) {
        mCrouchButtonFrame++;
    } else {
        mCrouchButtonFrame = 0;
    }
    if (OnKey(GetKey(ACTION_ATTRACT_HATE), 1) || ReleaseKey(GetKey(ACTION_ATTRACT_HATE), 1)) {
        mWindButtonFrame++;
    } else {
        mWindButtonFrame = 0;
    }
    if (On(3)) {
        mAction3Frame++;
    } else {
        mAction3Frame = 0;
    }
    if (On(ACTION_GUARD)) {
        mGuardButtonFrame++;
    } else {
        mGuardButtonFrame = 0;
    }
    float offset = 0.0f;
    if (GameTask::Order() != 0) {
        const GameCamera& camera = GameTask::Order()->GetCamera();
        offset = camera.GetDefaultParam().mOffsetX / 5.0f;
        offset *= (float)M_PI / 25.0f;
        offset *= 40.0f / camera.GetDefaultParam().mLength;
    }
    if (GetStick(0) < 0.4f) {
        mCameraRotationY = offset + atn::RenderManager::Order()->GetCamera().GetRotation().y;
        mKeepDirectionFrame--;
    } else {
        // The direction is kept for a while after the camera turned.
        float direction = offset + atn::RenderManager::Order()->GetCamera().GetRotation().y;
        if (mKeepDirectionFrame > 0 &&
            atn::math::Abs(atn::NormalizeAngle(direction - mCameraRotationY)) > (float)M_PI / 4) {
            direction = mCameraRotationY;  // not used below
        } else {
            mCameraRotationY = direction;
            mKeepDirectionFrame--;
        }
    }
    UpdateLocks();
}

// 0x8012256C
void CharaPadData::UpdateLocks() {
    for (int i = 0; i < ACTION_NUM; i++) {
        if (mLocked[i]) {
            mLocked[i] = 0;
            if (!On(i)) {
                mLocked[i] = 0;
            } else {
                mLocked[i] = 1;
            }
        }
    }
}

// 0x80122C70
// The results are values of atn::Pad::Key. The numbers left are keys too: 4 A, 5 B, 13 TWO, 14 PLUS_2, 15 MINUS_2;
// "? :" with two enumerators that follow each other gives other code.
int CharaPadData::GetKey(int id) const {
    if (mLocked[id]) {
        return atn::Pad::KEY_NONE;
    }
    const Config::PlayerConfig& player = Config::Order()->GetPlayer();
    switch (id) {
        case ACTION_DECIDE:
            return atn::Pad::KEY_A;
        case ACTION_CANCEL:
            return atn::Pad::KEY_B;
        case ACTION_INTERACT:
            if (SetConfig::GetInstance()->IsAutoAttack()) {
                return atn::Pad::KEY_A;
            }
            return GetActionKey();
        case 3:
            return atn::Pad::KEY_A;
        case ACTION_ATTACK:
            return SetConfig::GetInstance()->IsAutoAttack() ? atn::Pad::KEY_NONE : atn::Pad::KEY_A;
        case ACTION_CHANT:
            return atn::Pad::KEY_A;
        case ACTION_SHOOT:
            return atn::Pad::KEY_A;
        case ACTION_GUARD:
            return atn::Pad::GetInstance()->IsClassicController(atn::Pad::PORT_0)
                       ? atn::Pad::KEY_CL_ZR : atn::Pad::KEY_B;
        case ACTION_ATTRACT_HATE:
            return SetConfig::GetInstance()->GetController().mGatheringType == SetConfig::GATHERING_TYPE_C
                       ? atn::Pad::KEY_C : atn::Pad::KEY_Z;
        case ACTION_CHARGE:
            switch (SetConfig::GetInstance()->GetWindKey()) {
                case SetConfig::WIND_KEY_A_RELEASE:
                    return atn::Pad::KEY_A;
                case SetConfig::WIND_KEY_A_PRESS:
                    return atn::Pad::KEY_A;
                case SetConfig::WIND_KEY_C:
                    return atn::Pad::KEY_C;
            }
            break;
        case 10:
            return player.mArcherChangesArmsInHide ? atn::Pad::KEY_NONE : atn::Pad::KEY_PLUS_2;
        case ACTION_REPLAY:
            return atn::Pad::KEY_MINUS_2;
        case 12:
            return atn::Pad::KEY_MINUS_2;
        case 14:
            return atn::Pad::KEY_UP;
        case 15:
            return atn::Pad::KEY_DOWN;
        case ACTION_CAMP_MENU:
            return atn::Pad::GetInstance()->IsClassicController(atn::Pad::PORT_0) ? 14 : 15;
        case ACTION_ROLL_BACK:
            return SetConfig::GetInstance()->GetController().mGatheringType == SetConfig::GATHERING_TYPE_C
                       ? atn::Pad::KEY_Z : atn::Pad::KEY_C;
        case ACTION_CROUCH:
            return SetConfig::GetInstance()->GetController().mGatheringType == SetConfig::GATHERING_TYPE_C
                       ? atn::Pad::KEY_Z : atn::Pad::KEY_C;
        case ACTION_HIDE:
            if (SetConfig::GetInstance()->IsAutoAttack()) {
                return atn::Pad::KEY_A;
            }
            return GetActionKey();
        case 20:
            return GetKey(ACTION_INTERACT);
        case ACTION_HIDE_SIDE:
            if (SetConfig::GetInstance()->GetController().mGatheringType == SetConfig::GATHERING_TYPE_C) {
                return IsCrouchEnabled() ? atn::Pad::KEY_Z : atn::Pad::KEY_NONE;
            }
            return IsCrouchEnabled() ? atn::Pad::KEY_C : atn::Pad::KEY_NONE;
        case ACTION_DIVE:
            if (SetConfig::GetInstance()->IsAutoAttack()) {
                return atn::Pad::KEY_A;
            }
            return GetActionKey();
        case ACTION_BOLT_PREVIOUS:
            return atn::Pad::KEY_UP;
        case ACTION_BOLT_NEXT:
            return atn::Pad::KEY_DOWN;
        case 25:
            return atn::Pad::KEY_DOWN;
        case ACTION_BOLT_RESET:
            return atn::Pad::KEY_LEFT;
        case 27:
            return atn::Pad::KEY_RIGHT;
        case 28:
            return SetConfig::GetInstance()->GetController().mAttackType ? atn::Pad::KEY_RIGHT : atn::Pad::KEY_UP;
        case 29:
            return SetConfig::GetInstance()->GetController().mAttackType ? atn::Pad::KEY_LEFT : atn::Pad::KEY_DOWN;
        case ACTION_CHANGE_TARGET:
            return SetConfig::GetInstance()->GetController().mGatheringType == SetConfig::GATHERING_TYPE_C
                       ? atn::Pad::KEY_Z : atn::Pad::KEY_C;
        case ACTION_CANNONBALL_AIM:
            return player.mCannonballByButton ? atn::Pad::KEY_A : atn::Pad::KEY_NONE;
        case ACTION_CANNONBALL_RELEASE:
            return player.mCannonballByButton ? 5 : 4;
        case ACTION_HOLD_A:
            return atn::Pad::KEY_A;
        case ACTION_LOOK:
            return GetKey(ACTION_GUARD);
        case ACTION_TUTORIAL_AUTO:
            return atn::Pad::KEY_ONE;
        case ACTION_TUTORIAL_MANUAL:
            return atn::Pad::KEY_TWO;
        case ACTION_EVENT_SKIP:
        case ACTION_TUTORIAL_HELP:
            return atn::Pad::KEY_A;
        case ACTION_EVENT_SKIP_DECIDE:
        case ACTION_TUTORIAL_CLOSE:
            return atn::Pad::GetInstance()->IsClassicController(atn::Pad::PORT_0) ? 15 : 14;
        case ACTION_POPUP_CLOSE:
        case ACTION_MINI_MAP:
            return atn::Pad::GetInstance()->IsClassicController(atn::Pad::PORT_0) ? 13 : 14;
        case 44:
            return atn::Pad::GetInstance()->IsClassicController(atn::Pad::PORT_0) ? atn::Pad::KEY_PLUS
                                                                                  : atn::Pad::KEY_UP;
        case ACTION_TACVIEW_LINE:
            return atn::Pad::GetInstance()->IsClassicController(atn::Pad::PORT_0) ? 15 : 14;
        case ACTION_WEAKPOINT:
            return atn::Pad::GetInstance()->IsClassicController(atn::Pad::PORT_0) ? 15 : 14;
        case ACTION_BATTLE_VIEW:
            if (atn::Pad::GetInstance()->IsClassicController(atn::Pad::PORT_0)) {
                return atn::Pad::KEY_UP;
            }
            return SetConfig::GetInstance()->GetController().mInTacviewType != SetConfig::IN_TACVIEW_TYPE_UP;
        case ACTION_BUTTON_C:
            return atn::Pad::GetInstance()->IsClassicController(atn::Pad::PORT_0)
                       ? atn::Pad::KEY_C : atn::Pad::KEY_CL_L;
        case ACTION_BUTTON_Z:
            return atn::Pad::GetInstance()->IsClassicController(atn::Pad::PORT_0)
                       ? atn::Pad::KEY_Z : atn::Pad::KEY_CL_ZL;
        case ACTION_MESSAGE_LIST:
            return atn::Pad::GetInstance()->IsClassicController(atn::Pad::PORT_0)
                       ? atn::Pad::KEY_PLUS : atn::Pad::KEY_MINUS_2;
        case ACTION_CHANGE_MODE:
            return atn::Pad::GetInstance()->IsClassicController(atn::Pad::PORT_0)
                       ? atn::Pad::KEY_MINUS : atn::Pad::KEY_PLUS_2;
    }
    return atn::Pad::KEY_NONE;
}

// 0x801231D0
int CharaPadData::Press(int id) const {
    const Config::PlayerConfig& player = Config::Order()->GetPlayer();
    switch (id) {
        case ACTION_ATTACK:
            return PressKey(GetKey(id), 1);
        case ACTION_GUARD:
        case ACTION_LOOK:
            if (atn::Pad::GetInstance()->IsClassicController(atn::Pad::PORT_0)) {
                return PressKey(atn::Pad::KEY_CL_R, 1) || PressKey(GetKey(id), 1);
            }
            return PressKey(GetKey(id), 1);
        case ACTION_CROUCH:
            if (SetConfig::GetInstance()->GetController().mGatheringType == SetConfig::GATHERING_TYPE_C) {
                return OnKey(atn::Pad::KEY_Z, 1) && mCrouchButtonFrame == 10;
            }
            return OnKey(atn::Pad::KEY_C, 1) && mCrouchButtonFrame == 10;
        case ACTION_DIVE:
            switch (SetConfig::GetInstance()->GetController().mDiveType) {
                case SetConfig::DIVE_TYPE_ALWAYS:
                    if (PressKey(GetActionKey(), 1) && GetStick(0) > 0.4f) {
                        return 1;
                    }
                    if (PressKey(GetKey(id), 1) && GetStick(0) > 0.4f) {
                        return 1;
                    }
                    break;
                case SetConfig::DIVE_TYPE_GUARD:
                    if (PressKey(GetActionKey(), 1) && GetStick(0) > 0.4f) {
                        return 1;
                    }
                    if (GetStick(0) > 0.4f) {
                        return (On(ACTION_GUARD) && PressKey(GetKey(id), 1)) ||
                               (OnKey(GetKey(id), 1) && Press(ACTION_GUARD));
                    }
                    break;
            }
            break;
        case ACTION_REPLAY:
            if (atn::Fabs(atn::Pad::GetInstance()->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_ACC_X, 0)) >
                    2.0f &&
                SetConfig::GetInstance()->GetSwingReplay()) {
                return 1;
            }
            return PressKey(GetKey(id), 1);
        case 0xC:
            if (PressKey(GetKey(ACTION_CANCEL), 1)) {
                return 1;
            }
            break;
        case 0xD:
            if (!PressKey(GetKey(ACTION_DECIDE), 1) && RepeatKey(GetKey(ACTION_DECIDE), 1)) {
                return 1;
            }
            break;
        case ACTION_CANNONBALL_AIM:
            if (player.mCannonballByButton) {
                if (!SetConfig::GetInstance()->IsAutoAttack() && !mLocked[ACTION_DIVE] && OnKey(GetActionKey(), 1)) {
                    return 1;
                }
                return PressKey(GetKey(ACTION_CANNONBALL_AIM), 1);
            }
            {
                float value = -atn::Pad::GetInstance()->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_ACC_Z, 0);
                value += atn::Pad::GetInstance()->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_ACC_Y, 0);
                return value > 0.6f;
            }
        case ACTION_CANNONBALL_THROW:
            if (player.mCannonballByButton) {
                if (SetConfig::GetInstance()->IsAutoAttack()) {
                    return !OnKey(atn::Pad::KEY_A, 1);
                }
                return !OnKey(GetActionKey(), 1) && !OnKey(atn::Pad::KEY_A, 1);
            }
            return atn::Pad::GetInstance()->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_ACC_Z, 0) > 2.0f;
        case ACTION_HOLD_A:
            return OnKey(atn::Pad::KEY_A, 1) && mAction3Frame == 8;
        case ACTION_ATTRACT_HATE:
            if (SetConfig::GetInstance()->GetWindKey() == SetConfig::WIND_KEY_C) {
                return ReleaseKey(GetKey(id), 1) && mWindButtonFrame < 7;
            }
            return PressKey(GetKey(id), 1);
        case 0x2F:
            return PressKey(atn::Pad::KEY_C, 1) || PressKey(atn::Pad::KEY_Z, 1);
        case ACTION_CAMP_MENU:
            {
                atn::Pad::Key key = (atn::Pad::Key)GetKey(id);
                return atn::Pad::GetInstance()->Press(atn::Pad::PORT_0, key) != 0;
            }
        case ACTION_EVENT_SKIP:
        case ACTION_EVENT_SKIP_DECIDE:
            switch (SetConfig::GetInstance()->GetEventUI().mEventSkipType) {
                case SetConfig::EventUIConfig::EVENT_SKIP_NEVER:
                    return 0;
                case SetConfig::EventUIConfig::EVENT_SKIP_NORMAL:
                case SetConfig::EventUIConfig::EVENT_SKIP_AT_ONCE:
                    return PressKey(GetKey(id), 1);
                default:
                    return 0;
            }
        case ACTION_POPUP_CLOSE:
        case ACTION_MINI_MAP:
            return PressKey(GetKey(id), 0);
        default:
            return PressKey(GetKey(id), 1);
    }
    return 0;
}

// 0x801237F0
int CharaPadData::Repeat(int id) const {
    switch (id) {
        case ACTION_ATTACK:
            return RepeatKey(GetKey(id), 1);
        case ACTION_CROUCH:
            if (SetConfig::instance_->GetController().mGatheringType == SetConfig::GATHERING_TYPE_C) {
                return OnKey(atn::Pad::KEY_Z, 1) && mCrouchButtonFrame == 10;
            }
            return OnKey(atn::Pad::KEY_C, 1) && mCrouchButtonFrame == 10;
        case ACTION_HOLD_A:
            return OnKey(atn::Pad::KEY_A, 1) && mAction3Frame == 8;
        case ACTION_EVENT_SKIP:
        case ACTION_EVENT_SKIP_DECIDE:
            switch (SetConfig::instance_->GetEventUI().mEventSkipType) {
                case SetConfig::EventUIConfig::EVENT_SKIP_NORMAL:
                case SetConfig::EventUIConfig::EVENT_SKIP_AT_ONCE:
                    break;
                default:
                    return 0;
            }
            return RepeatKey(GetKey(id), 1);
        default:
            return RepeatKey(GetKey(id), 1);
    }
}

// 0x80123C7C
int CharaPadData::Release(int id) const {
    switch (id) {
        case ACTION_ATTACK:
            return ReleaseKey(GetKey(id), 1);
        case ACTION_CROUCH:
            if (SetConfig::instance_->GetController().mGatheringType == SetConfig::GATHERING_TYPE_C) {
                return ReleaseKey(atn::Pad::KEY_Z, 1);
            }
            return ReleaseKey(atn::Pad::KEY_C, 1);
        case ACTION_HOLD_A:
            return ReleaseKey(atn::Pad::KEY_A, 1);
        case ACTION_EVENT_SKIP:
        case ACTION_EVENT_SKIP_DECIDE:
            switch (SetConfig::instance_->GetEventUI().mEventSkipType) {
                case SetConfig::EventUIConfig::EVENT_SKIP_NORMAL:
                case SetConfig::EventUIConfig::EVENT_SKIP_AT_ONCE:
                    break;
                default:
                    return SetConfig::instance_->GetEventUI().mEventSkipType ==
                    SetConfig::EventUIConfig::EVENT_SKIP_NEVER;
            }
            return ReleaseKey(GetKey(id), 1);
        default:
            return ReleaseKey(GetKey(id), 1);
    }
}

// 0x801240B4
int CharaPadData::On(int id) const {
    switch (id) {
        case ACTION_ATTACK:
            return OnKey(GetKey(id), 1);
        case ACTION_GUARD:
        case ACTION_LOOK:
            if (atn::Pad::instance_->IsClassicController(atn::Pad::PORT_0)) {
                return OnKey(atn::Pad::KEY_CL_R, 1) || OnKey(GetKey(id), 1);
            }
            return OnKey(GetKey(id), 1);
        case ACTION_CROUCH:
            if (SetConfig::instance_->GetController().mGatheringType == SetConfig::GATHERING_TYPE_C) {
                return OnKey(atn::Pad::KEY_Z, 1) && mCrouchButtonFrame >= 10;
            }
            return OnKey(atn::Pad::KEY_C, 1) && mCrouchButtonFrame >= 10;
        case ACTION_HOLD_A:
            return OnKey(atn::Pad::KEY_A, 1) && mAction3Frame >= 8;
        case ACTION_EVENT_SKIP:
        case ACTION_EVENT_SKIP_DECIDE:
            switch (SetConfig::instance_->GetEventUI().mEventSkipType) {
                case SetConfig::EventUIConfig::EVENT_SKIP_NORMAL:
                case SetConfig::EventUIConfig::EVENT_SKIP_AT_ONCE:
                    break;
                default:
                    return 0;
            }
            return OnKey(GetKey(id), 1);
        default:
            return OnKey(GetKey(id), 1);
    }
}

// 0x8012476C
int CharaPadData::IsShaken(int id) const {
    if (id == ACTION_SHAKE) {
        if (SetConfig::instance_->GetShakeType() == SetConfig::SHAKE_TYPE_REMOTE) {
            return IsAnalog(atn::Pad::ANALOG_STICK_ACC_X, 2.0f, 1);
        }
        return IsAnalog(atn::Pad::ANALOG_STICK_LEFT_X, 2.0f, 1);
    }
    return 0;
}

// 0x801248DC
float CharaPadData::GetStick(atn::Vector3* rotation) const {
    atn::Vector3 stick;
    stick.x = -atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_X, 0);
    stick.y = 0.0f;
    stick.z = -atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_LEFT_Y, 0);
    float length = stick.GetLength();
    if (rotation != 0) {
        atn::DirectionToRotation(stick);
        stick.y = mCameraRotationY - stick.y;
        *rotation = stick;
    }
    return length;
}

// 0x80124B60
int CharaPadData::IsPadDisable() const {
    return IsPlayerMenu();
}

// 0x80124BE4
void CharaPadData::ResetCameraRotation() {
    mCameraRotationY = atn::RenderManager::instance_->GetCamera().GetRotation().y;
    mKeepDirectionFrame = 0;
}

// 0x80124BFC
void CharaPadData::LockKey(int key, int lock) {
    for (int i = 0; i < ACTION_NUM; i++) {
        unsigned char old = mLocked[i];
        mLocked[i] = 0;
        if (key == GetKey(i)) {
            mLocked[i] = lock;
        } else {
            mLocked[i] = old;
        }
    }
}

// Pictures of the buttons in the texture of the controller. The names are descriptive.
struct ButtonTexture {
    wchar_t mName[4];   // +0x00
    atn::Vector4 mUV;   // +0x08
};

enum {
    BUTTON_A,
    BUTTON_B,
    BUTTON_C,
    BUTTON_Z,
    BUTTON_1,
    BUTTON_2,
    BUTTON_PLUS,
    BUTTON_MINUS,
    // The classic controller
    BUTTON_CLASSIC_A = 12,
    BUTTON_CLASSIC_B,
    BUTTON_CLASSIC_X,
    BUTTON_CLASSIC_Y,
    BUTTON_CLASSIC_L,
    BUTTON_CLASSIC_R,
    BUTTON_CLASSIC_ZL,
    BUTTON_CLASSIC_ZR,
    BUTTON_NONE,
    BUTTON_NUM
};

static ButtonTexture sButtonTextures[BUTTON_NUM] = {
    {L"A", atn::Vector4(0.0f, 0.0f, 0.25f, 0.25f)},
    {L"B", atn::Vector4(0.25f, 0.0f, 0.5f, 0.25f)},
    {L"C", atn::Vector4(0.0f, 0.25f, 0.25f, 0.5f)},
    {L"Z", atn::Vector4(0.75f, 0.0f, 1.0f, 0.25f)},
    {L"1", atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},
    {L"2", atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},
    {L"+", atn::Vector4(0.5f, 0.25f, 0.75f, 0.5f)},
    {L"-", atn::Vector4(0.5f, 0.0f, 0.75f, 0.25f)},
    {L"", atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},
    {L"", atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},
    {L"", atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},
    {L"", atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},
    {L"a", atn::Vector4(0.0f, 0.5f, 0.25f, 0.75f)},
    {L"b", atn::Vector4(0.25f, 0.25f, 0.5f, 0.5f)},
    {L"x", atn::Vector4(0.5f, 0.75f, 0.75f, 1.0f)},
    {L"y", atn::Vector4(0.5f, 0.5f, 0.75f, 0.75f)},
    {L"L", atn::Vector4(0.0f, 0.75f, 0.25f, 1.0f)},
    {L"R", atn::Vector4(0.25f, 0.75f, 0.5f, 1.0f)},
    {L"ZL", atn::Vector4(0.75f, 0.5f, 1.0f, 0.75f)},
    {L"ZR", atn::Vector4(0.25f, 0.5f, 0.5f, 0.75f)},
    {L"", atn::Vector4(0.0f, 0.0f, 0.0f, 0.0f)},
};

// 0x80124C6C
atn::Vector4 CharaPadData::GetButtonUv(int id) const {
    switch (id) {
        case ACTION_DECIDE:
            return atn::Pad::instance_->IsClassicController(atn::Pad::PORT_0) == 0
                       ? sButtonTextures[BUTTON_A].mUV
                       : sButtonTextures[BUTTON_CLASSIC_A].mUV;
        case ACTION_CANCEL:
            return atn::Pad::instance_->IsClassicController(atn::Pad::PORT_0) == 0
                       ? sButtonTextures[BUTTON_B].mUV
                       : sButtonTextures[BUTTON_CLASSIC_B].mUV;
        case ACTION_INTERACT:
            return atn::Pad::instance_->IsClassicController(atn::Pad::PORT_0) == 0
                       ? sButtonTextures[BUTTON_A].mUV
                       : sButtonTextures[BUTTON_CLASSIC_A].mUV;
        case ACTION_ATTACK:
            if (SetConfig::instance_->GetController().mAttackType == SetConfig::ATTACK_TYPE_NORMAL) {
                return sButtonTextures[BUTTON_NONE].mUV;
            }
            return atn::Pad::instance_->IsClassicController(atn::Pad::PORT_0) == 0
                       ? sButtonTextures[BUTTON_A].mUV
                       : sButtonTextures[BUTTON_CLASSIC_A].mUV;
        case ACTION_CAMP_MENU:
            return atn::Pad::instance_->IsClassicController(atn::Pad::PORT_0) == 0
                       ? sButtonTextures[BUTTON_MINUS].mUV
                       : sButtonTextures[BUTTON_CLASSIC_X].mUV;
        case ACTION_GUARD:
            return atn::Pad::instance_->IsClassicController(atn::Pad::PORT_0) == 0
                       ? sButtonTextures[BUTTON_B].mUV
                       : sButtonTextures[BUTTON_CLASSIC_R].mUV;
        case ACTION_ATTRACT_HATE:
            if (SetConfig::instance_->GetController().mGatheringType == SetConfig::GATHERING_TYPE_C) {
                return atn::Pad::instance_->IsClassicController(atn::Pad::PORT_0) == 0
                       ? sButtonTextures[BUTTON_C].mUV
                       : sButtonTextures[BUTTON_CLASSIC_L].mUV;
            }
            return atn::Pad::instance_->IsClassicController(atn::Pad::PORT_0) == 0
                       ? sButtonTextures[BUTTON_Z].mUV
                       : sButtonTextures[BUTTON_CLASSIC_ZL].mUV;
        case ACTION_EVENT_SKIP:
        case ACTION_TUTORIAL_HELP:
            return atn::Pad::instance_->IsClassicController(atn::Pad::PORT_0) == 0
                       ? sButtonTextures[BUTTON_A].mUV
                       : sButtonTextures[BUTTON_CLASSIC_A].mUV;
        case ACTION_EVENT_SKIP_DECIDE:
        case ACTION_TUTORIAL_CLOSE:
            return atn::Pad::instance_->IsClassicController(atn::Pad::PORT_0) == 0
                       ? sButtonTextures[BUTTON_PLUS].mUV
                       : sButtonTextures[BUTTON_CLASSIC_Y].mUV;
        case ACTION_POPUP_CLOSE:
            return sButtonTextures[BUTTON_PLUS].mUV;
        case ACTION_WEAKPOINT:
            return atn::Pad::instance_->IsClassicController(atn::Pad::PORT_0) == 0
                       ? sButtonTextures[BUTTON_PLUS].mUV
                       : sButtonTextures[BUTTON_CLASSIC_Y].mUV;
        case ACTION_BUTTON_C:
            return atn::Pad::instance_->IsClassicController(atn::Pad::PORT_0) == 0
                       ? sButtonTextures[BUTTON_C].mUV
                       : sButtonTextures[BUTTON_CLASSIC_L].mUV;
        case ACTION_BUTTON_Z:
            return atn::Pad::instance_->IsClassicController(atn::Pad::PORT_0) == 0
                       ? sButtonTextures[BUTTON_Z].mUV
                       : sButtonTextures[BUTTON_CLASSIC_ZL].mUV;
    }
    return sButtonTextures[BUTTON_NONE].mUV;
}
