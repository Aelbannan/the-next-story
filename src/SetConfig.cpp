#include "SetConfig.h"

#include <revolution/SC.h>
#include <string.h>

#include "Config.h"
#include "MemoryTag.h"
#include "atn/RenderConfig.h"
#include "atn/SoundManager.h"

SetConfig* SetConfig::instance_;

inline void SetConfig::ControllerConfig::SetDefault() {
    mUnk00 = 0;
    mAttackType = ATTACK_TYPE_NORMAL;
    mDiveType = DIVE_TYPE_ALWAYS;
    mInTacviewType = IN_TACVIEW_TYPE_UP;
    mGatheringType = GATHERING_TYPE_C;
    memset(mUnk14, 0, sizeof(mUnk14));
}

inline void SetConfig::CameraConfig::SetDefault() {
    mAttackTurnSpeed = 1.0f;
    mTurnSpeed = 1.0f;
    mRollbackSpeed = 0.8f;
    mCameraRotSpeed = 1.0f;
    mRotDelay = 31.0f;
    mFlags = FLAG_AMBIENT_CAMERA;
}

inline void SetConfig::BattleUIConfig::SetDefault() {
    mDrawHateLine = HATE_LINE_NORMAL;
    mDrawEnemyHP = 1;
    mDrawEnemyPopup = 1;
    mDrawFriendPopup = 1;
    memset(mUnk10, 0, sizeof(mUnk10));
}

inline void SetConfig::EventUIConfig::SetDefault() {
    mShowDialog = 1;
    mShowTutorial = 1;
    mEventSkipType = EVENT_SKIP_NORMAL;
    mEventCameraControl = 0;
    memset(mUnk10, 0, sizeof(mUnk10));
}

SetConfig::SetConfig()
    : mSwingReplay(1), mPlayerHpBarShow(0), mAutoSave(1), mTacviewHint(1), mDrawHateLine(1), mCampVariation(0),
      mWindKey(WIND_KEY_A_PRESS), mBrightness(0) {
    mShakeType = Config::instance_->GetPlayerConfig().mShakeType;
    SetDefault();
}

SetConfig::~SetConfig() {
    if (instance_ != 0) {
        instance_ = 0;
    }
}

void SetConfig::CreateInstance() {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) SetConfig;
    }
}

void SetConfig::InitMindows() {
    atn::MindowsFolder* root = mFolder.CreateFolder("SetConfig");

    atn::MindowsFolder* folder = root->AddFolder("Controller");
    folder->AddInt("AttackType", &mController.mAttackType, 0, 2, 1, 0, 0);
    folder->AddInt("DiveType", &mController.mDiveType, 0, 2, 1, 0, 0);
    folder->AddInt("InTacviewType", &mController.mInTacviewType, 0, 2, 1, 0, 0);
    folder->AddInt("GatheringType", &mController.mGatheringType, 0, 2, 1, 0, 0);

    folder = root->AddFolder("Camera");
    folder->AddFloat("RollbackSpeed", &mCamera.mRollbackSpeed, 0.0f, 1.0f, 0.1f, 0, 0);
    folder->AddFloat("CameraRotSpeed", &mCamera.mCameraRotSpeed, 0.0f, 2.0f, 0.1f, 0, 0);
    folder->AddFloat("TurnSpeed", &mCamera.mTurnSpeed, 0.2f, 1.5f, 0.1f, 0, 0);
    folder->AddFloat("AttackTurnSpeed", &mCamera.mAttackTurnSpeed, 0.2f, 1.5f, 0.1f, 0, 0);
    folder->AddFloat("RotDelay", &mCamera.mRotDelay, 1.0f, 60.0f, 1.0f, 0, 0);

    folder = root->AddFolder("BattleUI");
    folder->AddInt("DrawHateLine", &mBattleUI.mDrawHateLine, 0, 4, 1, 0, 0);
    folder->AddBool("DrawEnemyHP", &mBattleUI.mDrawEnemyHP, 0, 0);
    folder->AddBool("DrawEnemyPopup", &mBattleUI.mDrawEnemyPopup, 0, 0);
    folder->AddBool("DrawFriendPopup", &mBattleUI.mDrawFriendPopup, 0, 0);

    folder = root->AddFolder("EventUI");
    folder->AddBool("ShowDialog", &mEventUI.mShowDialog, 0, 0);
    folder->AddBool("ShowTutorial", &mEventUI.mShowTutorial, 0, 0);
    folder->AddInt("EventSkipType", &mEventUI.mEventSkipType, 0, 3, 1, 0, 0);
    folder->AddBool("EventCameraControl", &mEventUI.mEventCameraControl, 0, 0);

    folder = root->AddFolder("Sound");
    folder->AddInt("SoundType", &mSound.mSoundType, 0, 3, 1, 0, 0);
    folder->AddFloat("BGM Volume", &mSound.mBgmVolume, 0.0f, 1.0f, 0.1f, 0, 0);
    folder->AddFloat("SE Volume", &mSound.mSeVolume, 0.0f, 1.0f, 0.1f, 0, 0);
    folder->AddFloat("Voice Volume", &mSound.mVoiceVolume, 0.0f, 1.0f, 0.1f, 0, 0);

    root->AddInt("WindKey", &mWindKey, 0, 2, 1, 0, 0);
    root->AddBool("PlayerHpBarShow", &mPlayerHpBarShow, 0, 0);
    root->AddBool("DrawHateLine", &mDrawHateLine, 0, 0);
    root->AddBool("autoSave", &mAutoSave, 0, 0);
    root->AddInt("CampVariation", &mCampVariation, 0, 1, 1, 0, 0);
    root->AddBool("TacviewHint", &mTacviewHint, 0, 0);
    root->AddInt("shakeType", &mShakeType, 0, 1, 1, 0, 0);
    root->AddBool("SwingReplay", &mSwingReplay, 0, 0);
}

void SetConfig::SetDefault() {
    mController.SetDefault();
    mCamera.SetDefault();
    mBattleUI.SetDefault();
    mEventUI.SetDefault();

    mSound.mSoundType = SoundConfig::SOUND_TYPE_STEREO;
    mSound.mBgmVolume = 1.0f;
    mSound.mSeVolume = 1.0f;
    mSound.mVoiceVolume = 1.0f;
    LoadSoundMode();
    SetSound(mSound);
    SetBrightness(0);
}

void SetConfig::LoadSoundMode() {
    u8 mode = SCGetSoundMode();
    if (mode == SC_SND_MONO) {
        mSound.mSoundType = SoundConfig::SOUND_TYPE_MONO;
    } else if (mode == SC_SND_SURROUND) {
        mSound.mSoundType = SoundConfig::SOUND_TYPE_SURROUND;
    } else {
        mSound.mSoundType = SoundConfig::SOUND_TYPE_STEREO;
    }
}

void SetConfig::SetSoundMode(int mode) {
    mSound.mSoundType = mode;
    if (mode == SoundConfig::SOUND_TYPE_MONO) {
        atn::SoundManager::instance_->mOutputMode = nw4r::snd::OUTPUT_MODE_MONO;
    } else if (mode == SoundConfig::SOUND_TYPE_SURROUND) {
        atn::SoundManager::instance_->mOutputMode = nw4r::snd::OUTPUT_MODE_DPL2;
    } else {
        atn::SoundManager::instance_->mOutputMode = nw4r::snd::OUTPUT_MODE_STEREO;
    }
}

void SetConfig::SetBrightness(int brightness) {
    mBrightness = brightness;
    if (atn::RenderConfig::instance_ != 0) {
        atn::RenderConfig::instance_->mDebugParam.mGamma = mBrightness + 10;
    }
}

void SetConfig::SetSound(const SoundConfig& sound) {
    mSound = sound;
    if (atn::SoundManager::instance_ != 0) {
        atn::SoundManager::instance_->SetPlayerVolume(atn::SoundManager::PLAYER_BGM, mSound.mBgmVolume, 0);
        atn::SoundManager::instance_->SetPlayerVolume(atn::SoundManager::PLAYER_SE, mSound.mSeVolume, 0);
        atn::SoundManager::instance_->SetPlayerVolume(atn::SoundManager::PLAYER_VOICE, mSound.mVoiceVolume, 0);
        switch (mSound.mSoundType) {
        case SoundConfig::SOUND_TYPE_SURROUND:
            atn::SoundManager::instance_->mOutputMode = nw4r::snd::OUTPUT_MODE_DPL2;
            break;
        case SoundConfig::SOUND_TYPE_MONO:
            atn::SoundManager::instance_->mOutputMode = nw4r::snd::OUTPUT_MODE_MONO;
            break;
        default:
            atn::SoundManager::instance_->mOutputMode = nw4r::snd::OUTPUT_MODE_STEREO;
            break;
        }
    }
}
