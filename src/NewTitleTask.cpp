#include "NewTitleTask.h"
#include "CampSaveLoad.h"

#include <stdio.h>
#include <string.h>

#include "Config.h"
#include "ErrorManager.h"
#include "GameLoadBackground.h"
#include "GameLoadTask.h"
#include "GameSaveBackground.h"
#include "GameSaveBanner.h"
#include "GameSaveLoadCommon.h"
#include "GameTask.h"
#include "GimmickCommon.h"
#include "GimmickManager.h"
#include "MapManager.h"
#include "MapTask.h"
#include "MemoryTag.h"
#include "MenuLoadTask.h"
#include "ResetShutdown.h"
#include "Sequence.h"
#include "atn/AudioDevice.h"
#include "atn/Csv.h"
#include "atn/D2A_Common.h"
#include "atn/D2A_Task.h"
#include "atn/DrawHelper.h"
#include "atn/EffectManager.h"
#include "atn/ErrorMessage.h"
#include "atn/FadeCapture.h"
#include "atn/FadeColor.h"
#include "atn/File.h"
#include "atn/Font.h"
#include "atn/GraphicsDevice.h"
#include "atn/IRenderLayer.h"
#include "atn/Loader.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/NandManager.h"
#include "atn/Pad.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "atn/SoundHandle.h"
#include "atn/SoundManager.h"
#include "atn/StringUtil.h"
#include "atn/WiiPad.h"
#include "gmk/ScriptParam.h"

struct VoiceLanguage {
    const char* mName;  // +0x00
    int mLang;          // +0x04
};
static VoiceLanguage sVoiceLanguages[] = {
    {"Japanese", 0},
    {"English", 1},
};

// Sounds of the menu.
static const char* const sSoundNames[] = {
    "SE_UICOM_001",
    "SE_UICOM_002",
    "SE_UICOM_003",
    "SE_UICOM_018",
};
enum { SOUND_DECIDE, SOUND_CANCEL, SOUND_CURSOR };

// Lines of the menu: 0 loads a game, 1 is a new game, 2 the multiplayer mode.
static const int sMenu[] = {0, 1, 2};
static const int sMenuNoMultiPlay[] = {0, 1};
static const int sMenuNewGame[] = {1};

NewTitleTask* NewTitleTask::SetTask(atn::Task* parent, int titleNo) {
    if (parent != 0) {
        return new (MEMORY_TAG_1, "", "", 0) NewTitleTask(parent, titleNo);
    }
    return 0;
}

NewTitleTask::NewTitleTask(atn::Task* parent, int titleNo)
    : Task(parent), mUi(0), mCamera(atn::Camera::CAM_TYPE_LOOK_AT, atn::Camera::CAM_PROJECTION_PERSPECTIVE), mMap(0),
      mTitleNo(titleNo),
      mIsLogoBgmStarted(0), mQueryStep(0), mState(0), mLastState(0), mCursorIndex(0), mMenuIndex(0), mNoSaveData(1),
      mFadeColor(0), mFreeCamera(0), mCameraPos(13.7977f, 19.7862f, 33.8753f),
      mCameraTarget(-73.4619f, 21.8608f, -115.7171f), mUnk334(-17.5f, -3.0f, -47.0f),
      mCameraAngle(atn::math::DegreeToRadian(60.0f)), mAspectOfs(0.22f), mLoadBackground(0), mSaveBackground(0),
      mButtonHoldFrame(0), mShowTitleText(0) {
    mGimmicks.clear();
    mIsAreaChange = 0;
    mAreaIndex = 0;
    mMapArea.clear();
    mFadeColor = atn::FadeColor::SetTask(parent, 30, 0xFF000000, 0);
    mFadeColor->SetStart(0);
    mFadeColor->SetDuration(1);
    mFadeColor->SetHold(999999999);
    mFadeColor->SetColorStart(0xFF000000);
    mFadeColor->SetColorEnd(0xFF000000);
    mFadeColor->SetDepth(-100.0f);
    mFadeColor->SetActive(1);
    mFadeCapture = atn::FadeCapture::SetTask(this, 10, 0xFFFFFFFF, 0x00FFFFFF, 1);
    mFadeCapture->SetTaskPause(1);
    mFadeCapture->SetLayer(atn::RenderManager::LAYER_2D_OBJECT);
    atn::SoundManager::instance_->Start();
    const char* groups[] = {"GROUP_SYSTEM"};
    atn::AudioDevice::Order()->LoadBankStatic(groups, 1);
    atn::EffectManager::SetTask(parent, 0x240, 0x480, 8, 0x180);
    MapManager::SetTask(this);
    GimmickManager::SetTask(this);

    atn::RenderConfig::MBlur blur = atn::RenderConfig::Order()->GetMotionBlur();
    blur.mEnabled = 0;
    blur.mEndBlend = 1;
    blur.mEndBlendSpeed = 0.02f;
    atn::RenderConfig::Order()->SetMotionBlur(blur);
    mLogoDamageEff = atn::RenderConfig::Order()->GetDamage();
    mLogoDamageEff.mZoom = -0.55f;
    mLogoDamageEff.mColor = atn::Color(0.0f, 0.0f, 0.0f, 1.0f);
    mLogoDamageEff.mEnabled = 1;
    mDamageEff = mLogoDamageEff;
    mCurrentDamageEff = &mLogoDamageEff;

    if (Config::instance_->mIsChristmas != 0) {
        mStopTime = 60;
    } else {
        mStopTime = 0;
    }
    memset(mSystemSaveData, 0, sizeof(mSystemSaveData));
    mLoadBackground = GameLoadBackground::SetTask(this);
    char name[0x100];
    int offset;
    GameSaveLoadCommon::GetSaveFilename(name, offset, -1);
    if (GameSaveLoadCommon::ExistsFile(name)) {
        mLoadBackground->Start(name, mSystemSaveData, sizeof(mSystemSaveData), offset);
    }

    mLogoCamera.mPos = atn::Vector3(0.0f, -99500.0f, 0.0f);
    mLogoCamera.mTgt = atn::Vector3(0.0f, -99500.0f, 10.0f);
    mLogoCamera.mAng = atn::math::DegreeToRadian(60.0f);
    mLogoCamera.mLerpRate = 1.0f;
    if (ErrorManager::instance_ != 0) {
        ErrorManager::instance_->mCheckPad = 1;
    }
    if (atn::WiiPad::instance_ != 0) {
        atn::WiiPad::instance_->mRequireFreestyle[0] = 1;
    }
}

NewTitleTask::~NewTitleTask() {
    if (mState != STATE_END) {
        mFadeColor->DeleteTask();
    }
    atn::RenderConfig::MBlur blur = atn::RenderConfig::Order()->GetMotionBlur();
    blur.mEnabled = 0;
    blur.mEndBlend = 0;
    atn::RenderConfig::Order()->SetMotionBlur(blur);
    atn::RenderConfig::DamageEffect effect = atn::RenderConfig::Order()->GetDamage();
    effect.mEnabled = 0;
    atn::RenderConfig::Order()->SetDamage(effect);
    atn::AudioDevice::Order()->ReleaseBankStatic();
    atn::SoundManager::instance_->End();
    if (atn::EffectManager::instance_ != 0) {
        atn::EffectManager::instance_->DeleteTask();
    }
    if (ErrorManager::instance_ != 0) {
        ErrorManager::instance_->mCheckPad = 0;
    }
    if (atn::WiiPad::instance_ != 0) {
        atn::WiiPad::instance_->mRequireFreestyle[0] = 0;
    }
    if (ResetShutdown::instance_ != 0 && ResetShutdown::instance_->mIsSaving != 0) {
        ResetShutdown::instance_->mIsSaving = 0;
    }
}

bool NewTitleTask::Query() {
    atn::Loader::sInstance->SetNowLoading(0);
    if (mQueryStep == 0) {
        if (!mLoadBackground->IsProcessing()) {
            mQueryStep++;
            mLoadTask = GameLoadTask::SetTask(this, GameLoadTask::Option("\0", 1));
            mLoadTask->mShowList = 0;
            GameSystemSaveData* info = (GameSystemSaveData*)mSystemSaveData;
            info->Swap();
            if (!info->IsBroken() && Config::instance_ != 0) {
                Config::instance_->mSaveTutorialShown = info->mFlags & GameSystemSaveData::FLAG_TUTORIAL_SHOWN;
                Config::instance_->mSaveSlot = info->mSaveSlot;
            }
            // The title changes with the progress of the last game.
            if (mTitleNo == -1) {
                int chapterNo = !info->IsBroken() ? info->mChapterNo : 0;
                if (chapterNo < 106000) {
                    mTitleNo = 0;
                } else if (chapterNo < 201000) {
                    mTitleNo = 3;
                } else if (chapterNo < 301000) {
                    mTitleNo = 4;
                } else if (chapterNo < 401000) {
                    mTitleNo = 5;
                } else if (chapterNo < 409000) {
                    mTitleNo = 6;
                } else if (chapterNo < 501000) {
                    mTitleNo = 7;
                } else if (chapterNo < 600000) {
                    mTitleNo = 8;
                } else {
                    mTitleNo = 2;
                }
            }
            if (Config::instance_->mIsDemo != 0) {
                mTitleNo = 0;
            }
            char name[0x100];
            sprintf(name, "preload/title%02d.pk", mTitleNo);
            if (ErrorManager::instance_ != 0) {
                ErrorManager::instance_->SetLoading(1);
            }
            mPreload.Load(name, 0, 0);
            if (ErrorManager::instance_ != 0) {
                ErrorManager::instance_->SetLoading(0);
            }
            mLogoEfp.LoadRequest("be010_006.efp");
            mTitleEfp.LoadRequest("be010_005.efp");
            mLogo = atn::D2A_Task::SetTask(this, "/data/d2anime/title_logo_laststory.d2a", 0);
            mLogo->SetTaskPause(1);
            mLogoClose = atn::D2A_Task::SetTask(this, "/data/d2anime/title_logo_laststory_cl.d2a", 0);
            mLogoClose->SetTaskPause(1);
            mLogoNm = atn::D2A_Task::SetTask(this, "/data/d2anime/title_logo_nm.d2a", 0);
            mLogoNm->SetTaskPause(1);
            mPushOpen = atn::D2A_Task::SetTask(this, "/data/d2anime/title_logo_laststory_push_op.d2a", 0);
            mPushOpen->SetTaskPause(1);
            mPushLoop = atn::D2A_Task::SetTask(this, "/data/d2anime/title_logo_laststory_push_loop.d2a", 0);
            mPushLoop->SetTaskPause(1);
            mTitleCursor = atn::D2A_Task::SetTask(this, "/data/d2anime/title_cursor.d2a", 0);
            mTitleCursor->SetTaskPause(1);
            char param[0x100];
            sprintf(param, "database/title/title_param%02d.csv", mTitleNo);
            mTitleParamFile.LoadRequest(param);
        }
    } else if (mQueryStep == 1) {
        if (IsChildTaskAllQueried() && !atn::SE::IsLoadingBank(0) && !mTitleParamFile.IsLoading() &&
            !mLogoEfp.IsLoading() && !mTitleEfp.IsLoading()) {
            mQueryStep++;
            ParseTitleParam();
            mLogoBgm.Load("BGM_SYST001", 0);
            mMap = MapTask::SetTask(this, mMapFilename);
            mMap->SetTaskPause(1);
            mUi = atn::D2A_Task::SetTask(this, mUiFilename, 0);
            mUi->SetTaskPause(1);
            mTitleCamera = mStart;
            mReturnCamera = mStart;
            mMenuCamera = mEnd;
            mDecidedCamera = mLoad;
            mTitleCamera.mLerpRate = 1.0f;
            mCurrentCamera = &mTitleCamera;
        }
    } else if (mQueryStep == 2) {
        int isLoaded = 1;
        if (!IsChildTaskAllQueried() || mLogoBgm.IsPreparing() || mTitleBgm.IsPreparing() ||
            !mMap->IsQueriedTask()) {
            isLoaded = 0;
        }
        if (isLoaded) {
            mMap->SetTaskPause(0);
            mMap->FreezeTask();
            mMapSettings.Save();
            mQueryStep = 3;
            mWhiteMap = MapTask::SetTask(this, "titlle_white.map");
            mWhiteMap->SetTaskPause(1);
        }
    } else if (mQueryStep == 3) {
        int isLoaded = 1;
        if (!mWhiteMap->IsQueriedTask()) {
            isLoaded = 0;
        }
        if (isLoaded) {
            mWhiteMap->SetTaskPause(0);
            mPreload.Release();
            SetState(STATE_LOGO);
            mFirst = mUi->GetVariableFloat("first")->mKeys[0].GetKeyValue(0);
            mSecond = mUi->GetVariableFloat("second")->mKeys[0].GetKeyValue(0);
            mOpSelect = mUi->GetVariableFloat("opSelect")->mKeys[0].GetKeyValue(0);
            mOpCursor = mUi->GetVariableFloat("opCursor")->mKeys[0].GetKeyValue(0);
            mInFrame = mTitleCursor->GetVariableFloat("inFrame")->mKeys[0].GetKeyValue(0);
            mSelectFrame = mTitleCursor->GetVariableFloat("selectFrame")->mKeys[0].GetKeyValue(0);
            mUi->SetLoop(0);
            mUi->SetTaskPause(0);
            mTitleCursor->SetLoop(0);
            mTitleCursor->SetTaskPause(0);
            mLogo->SetLoop(0);
            mLogo->SetTaskPause(0);
            mLogoClose->SetLoop(0);
            mLogoClose->SetTimerStep(0.0f);
            mLogoClose->SetTaskPause(0);
            mLogoNm->SetLoop(0);
            mLogoNm->SetTaskPause(0);
            mPushOpen->SetLoop(0);
            mPushOpen->SetTaskPause(0);
            mPushLoop->SetTaskPause(0);
            Config* config = Config::instance_;
            mFadeColor->SetPauseAtEnd(1);
            mFadeColor->SetStart(0);
            mFadeColor->SetDuration(config->mTitle.mMaskFadeTime);
            mFadeColor->SetHold(0);
            mFadeColor->SetColorStart(0xFF000000);
            mFadeColor->SetColorEnd(0);
            mFadeColor->SetDepth(-100.0f);
            mFadeColor->SetTime(0);
            mFadeColor->SetActive(1);
            mCamera.SetPosition(mTitleCamera.mPos);
            mCamera.mUpVector.Set(0.0f, 1.0f, 0.0f);
            mCamera.SetTarget(mTitleCamera.mTgt);
            mCamera.SetAngleOfView(mTitleCamera.mAng);
            mCamera.SetAspectRate(atn::GraphicsDevice::instance_->GetAspect());

            atn::MindowsFolder* folder = mMindowsFolder.CreateFolder("NewTitle");
            folder->AddBool("FreeCamera", &mFreeCamera, 0, 0);
            folder->AddVector3("CameraPos", &mCameraPos, -1.0e16f, 1.0e16f, 1.0f, 0, 0);
            folder->AddVector3("CameraTarget", &mCameraTarget, -1.0e16f, 1.0e16f, 1.0f, 0, 0);
            folder->AddRadian("CameraAngle", &mCameraAngle, 0.0f, 1.5707964f, 1.0f, 0, 0);
            folder->AddInt("StopTime", &mStopTime, 0, 10000, 1, 0, 0);
            folder->AddFloat("Damage Zoom", &mDamageEff.mZoom, -1000.0f, 1000.0f, 0.1f, 0, 0);
            folder->AddFloat("AspectOfs", &mAspectOfs, 0.0f, 100.0f, 0.01f, 0, 0);

            for (unsigned int i = 0; i < mGimmicks.size(); i++) {
                GimmickState& change = mGimmicks[i];
                GimmickCommon* gimmick = GimmickManager::instance_->FindGimmick(change.mId, change.mNo);
                if (gimmick != 0) {
                    gimmick->SetGimmickState(change.mTitleState);
                } else if (atn::ErrorMessage::instance_ != 0) {
                    char text[0x100];
                    sprintf(text, "error: not found change Gimmick[gm%d_%d_%d]\n", change.mId / 1000,
                            change.mId % 1000, change.mNo);
                    atn::ErrorMessage::instance_->AddError(text);
                }
            }

            mNoSaveData = 1;
            for (int i = 0; i < 17; i++) {
                if (mLoadTask->mHeaders[i].IsEnable()) {
                    mNoSaveData = 0;
                    break;
                }
            }
            if (mLoadBackground->GetLastError() != 0) {
                mLoadBackground->DeleteTask();
                mLoadBackground = 0;
            }
            if (mNoSaveData != 0) {
                mLoadTask->DeleteTask();
                mLoadTask = 0;
            }
            return true;
        }
    }
    return false;
}

int NewTitleTask::MoveCursor(int num, int direction) {
    int move = 0;
    if (direction == 0) {
        if (atn::Pad::instance_->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_UP) ||
            atn::Pad::instance_->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_UP)) {
            move = -1;
        } else if (atn::Pad::instance_->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_DOWN) ||
                   atn::Pad::instance_->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_DOWN)) {
            move = 1;
        }
    } else if (direction == 1) {
        if (atn::Pad::instance_->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_LEFT) ||
            atn::Pad::instance_->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_LEFT)) {
            move = -1;
        } else if (atn::Pad::instance_->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_RIGHT) ||
                   atn::Pad::instance_->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_RIGHT)) {
            move = 1;
        }
    } else {
        return 0;
    }
    int last = mCursorIndex;
    if (move != 0) {
        mCursorIndex += move;
        if (mCursorIndex < 0) {
            mCursorIndex += num;
        }
        if (mCursorIndex >= num) {
            mCursorIndex -= num;
        }
        atn::SE::Play(sSoundNames[SOUND_CURSOR], 1.0f, 0, -1);
    }
    return last != mCursorIndex;
}

void NewTitleTask::SetState(int state) {
    mLastState = mState;
    mState = state;
    switch (state) {
        case STATE_LOGO:
            mCurrentCamera = &mLogoCamera;
            atn::eff::nbEffGroup(this, 0);
            atn::EffectManager::instance_->PlayEfp(mLogoEfp, 0, 1.0f);
            mFrame = 0;
            mLogo->SetTimer(0.0f);
            mLogoNm->SetTimer(0.0f);
            break;
        case STATE_MAP:
            mCurrentDamageEff = &mDamageEff;
            mFadeCapture->SetTaskPause(0);
            mFadeCapture->SetDeleteAtEnd(1);
            mFadeCapture->SetHold(0);
            mFadeCapture->SetStart(0);
            mFadeCapture->SetColorStart(0xFFFFFFFF);
            mFadeCapture->SetColorEnd(0x00FFFFFF);
            mFadeCapture->SetLayer(atn::RenderManager::LAYER_2D_OBJECT);
            mFadeCapture->SetDuration(60);
            mFadeCapture->SetTime(0);
            mFadeCapture->SetDepth(-100.0f);
            mFadeCapture->CaptureScreen();
            mFrame = 0;
            if (mLogoBgm.mHandle.GetCore() != 0) {
                mLogoBgm.Stop(90);
            }
            if (mTitleBgm.mHandle.GetCore() != 0) {
                mTitleBgm.Start(1.0f, 90);
            }
            break;
        case STATE_READY:
            mCurrentDamageEff = &mDamageEff;
            if (mLastState == STATE_MENU_OUT) {
                mCurrentCamera = &mReturnCamera;
            } else {
                mCurrentCamera = &mTitleCamera;
            }
            mLogo->SetTimer(29.0f);
            mLogoNm->SetTimer(29.0f);
            mUi->SetTimer(0.0f);
            mUi->SetTimerStep(1.0f);
            mTitleCursor->SetTimer(0.0f);
            mTitleCursor->SetTimerStep(0.0f);
            mFrame = 0;
            for (unsigned int i = 0; i < mGimmicks.size(); i++) {
                GimmickState& change = mGimmicks[i];
                GimmickCommon* gimmick = GimmickManager::instance_->FindGimmick(change.mId, change.mNo);
                if (gimmick != 0) {
                    gimmick->SetGimmickState(change.mTitleState);
                }
            }
            break;
        case STATE_PUSH:
            mTitleCursor->SetTimerStep(1.0f);
            mFrame = 0;
            break;
        case STATE_MENU_IN:
            mCurrentCamera = &mMenuCamera;
            mCursorIndex = 0;
            mMenuIndex = 0;
            for (unsigned int i = 0; i < mGimmicks.size(); i++) {
                GimmickState& change = mGimmicks[i];
                GimmickCommon* gimmick = GimmickManager::instance_->FindGimmick(change.mId, change.mNo);
                if (gimmick != 0 && change.mMenuState != 0) {
                    gmk::ScriptParam param(change.mMenuState);
                    gimmick->ScriptTrigger(&param);
                }
            }
            break;
        case STATE_MENU_OUT:
            mCurrentCamera = &mReturnCamera;
            mCursorIndex = 0;
            mMenuIndex = 0;
            mTitleCursor->SetTimerStep(0.0f);
            mUi->SetTimerStep(0.0f);
            mLogoClose->SetTimer(mLogoClose->GetLastFrame());
            mUi->SetTimerStep(-2.0f);
            mTitleCursor->SetTimerStep(-2.0f);
            break;
        case STATE_MENU:
            mCurrentCamera = &mMenuCamera;
            if (mLastState == STATE_13 || mLastState == STATE_LANGUAGE) {
                mCursorIndex = 0;
                mMenuIndex = 0;
            }
            mUi->SetTimerStep(-2.0f);
            mTitleCursor->SetTimer(5.0f);
            mTitleCursor->SetTimerStep(0.0f);
            break;
        case STATE_DECIDED:
            mTitleCursor->SetTimerStep(1.0f);
            mUi->SetTimerStep(1.0f);
            mCurrentCamera = &mDecidedCamera;
            break;
        case STATE_13:
        case STATE_LANGUAGE:
            mCursorIndex = 0;
            break;
        case STATE_LOAD:
            if (MenuLoadTask::instance_ == 0) {
                MenuLoadTask::SetTask(this, mLoadTask, mLoadBackground);
            }
            break;
        case STATE_END:
            if (mTitleBgm.mHandle.GetCore() != 0) {
                mTitleBgm.Stop(90);
            }
            mFadeColor->SetTaskPause(0);
            mFadeColor->SetDeleteAtEnd(1);
            mFadeColor->SetStart(0);
            mFadeColor->SetDuration(60);
            mFadeColor->SetHold(35);
            mFadeColor->SetColorStart(0);
            mFadeColor->SetColorEnd(0xFF000000);
            mFadeColor->SetDepth(-100.0f);
            mFadeColor->SetTime(0);
            mFadeColor->SetActive(1);
            break;
    }
}

void NewTitleTask::Execute() {
    Config* config = Config::instance_;
    mLogo->FreezeTask();
    mLogoClose->FreezeTask();
    mLogoNm->FreezeTask();
    mUi->FreezeTask();
    mTitleCursor->FreezeTask();

    if (Config::instance_->mIsDemo != 0) {
        if (mShowTitleText != 0) {
            if (--mButtonHoldFrame <= 0) {
                mButtonHoldFrame = 0;
                mShowTitleText = 0;
            }
        } else if (atn::Pad::instance_->On(atn::Pad::PORT_0, atn::Pad::KEY_PLUS_2) &&
                   atn::Pad::instance_->On(atn::Pad::PORT_0, atn::Pad::KEY_ONE) &&
                   atn::Pad::instance_->On(atn::Pad::PORT_0, atn::Pad::KEY_TWO)) {
            if (++mButtonHoldFrame > 30) {
                mShowTitleText = 1;
            }
        } else {
            mButtonHoldFrame = 0;
        }
    }

    int isPush = 0;
    switch (mState) {
        case STATE_LOGO:
            if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
                if (mLogo->IsFinished()) {
                    SetState(STATE_MAP);
                    atn::SE::Play(sSoundNames[SOUND_DECIDE], 1.0f, 0, -1);
                } else {
                    mFrame = config->mTitle.mPushAFadeStart;
                    mLogo->SetTimer(mLogo->GetLastFrame());
                    mLogoNm->SetTimer(29.0f);
                    mFadeColor->mTime = mFadeColor->mDuration + mFadeColor->mStart + mFadeColor->mHold;
                }
            }
            if (mIsLogoBgmStarted == 0 && mFrame >= config->mTitle.mBgmStart && mLogoBgm.mHandle.GetCore() != 0) {
                mLogoBgm.Start(1.0f, config->mTitle.mBgmFadeTime);
                mIsLogoBgmStarted = 1;
            }
            if (mFrame >= config->mTitle.mTitleFadeStart) {
                mLogo->MeltTask();
                mLogo->SetTimerStep(1.0f);
            }
            if (mFrame >= config->mTitle.mCompanyFadeStart) {
                mLogoNm->MeltTask();
                mLogoNm->SetTimerStep(1.0f);
                if (mLogoNm->GetTimer() >= 29.0f) {
                    mLogoNm->SetTimer(29.0f);
                }
            }
            if (mFrame >= config->mTitle.mPushAFadeStart) {
                isPush = 1;
            }
            mFrame++;
            break;
        case STATE_MAP:
            if (mFrame == 1) {
                mLogo->MeltTask();
                mLogoNm->MeltTask();
                mCurrentCamera = &mTitleCamera;
                mFadeCapture->SetActive(1);
                mWhiteMap->FreezeTask();
                mMap->MeltTask();
                mMapSettings.Restore();
                atn::EffectManager::instance_->GroupClear(this, 0, 0);
                atn::eff::nbEffGroup(this, 1);
                atn::EffectManager::instance_->PlayEfp(mTitleEfp, 0, 1.0f);
            } else {
                mLogoClose->MeltTask();
                mLogoClose->SetTimerStep(0.0f);
                mLogoClose->SetTimer(0.0f);
                int isEnd = 0;
                if (mFrame >= 60) {
                    isEnd = 1;
                }
                if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
                    isEnd = 1;
                    mFadeCapture->mTime = mFadeCapture->mDuration + mFadeCapture->mStart + mFadeCapture->mHold;
                }
                if (isEnd) {
                    SetState(STATE_READY);
                    if (mMapArea.size() != 0) {
                        mMap->ChangeArea(mMapArea[0].mIndex, 0.0f, mMapArea[0].mSpeed);
                        if (mMapArea.size() > 1) {
                            mIsAreaChange = 1;
                        }
                    }
                    return;
                }
            }
            mFrame++;
            break;
        case STATE_READY:
            mLogoClose->MeltTask();
            mLogoClose->SetTimerStep(0.0f);
            mLogoClose->SetTimer(0.0f);
            if (mFrame < mStopTime) {
                mFrame++;
            } else if (mFadeColor->IsEnd()) {
                SetState(STATE_PUSH);
            }
            break;
        case STATE_PUSH:
            mLogoClose->MeltTask();
            mLogoClose->SetTimerStep(0.0f);
            mLogoClose->SetTimer(0.0f);
            if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
                GameSystemSaveData* info = (GameSystemSaveData*)mSystemSaveData;
                if (mNoSaveData == 0 && info->IsBroken()) {
                    SetState(STATE_FILE_ERROR);
                    if (ErrorManager::instance_ != 0) {
                        ErrorManager::instance_->ShowSaveError(12);
                    }
                } else {
                    char name[0x100];
                    int size;
                    GameSaveLoadCommon::GetWholeSaveFilename(name, size);
                    int error;
                    atn::NandManager::instance_->OpenRequest(name, error);
                    if (error != 0) {
                        SetState(STATE_FILE_ERROR);
                        if (ErrorManager::instance_ != 0) {
                            ErrorManager::instance_->ShowSaveError(12);
                        }
                    } else {
                        SetState(STATE_CHECK_FILE);
                    }
                }
                atn::SE::Play(sSoundNames[SOUND_DECIDE], 1.0f, 0, -1);
            }
            if ((float)mFrame >= 300.0f) {
                isPush = 1;
            }
            mFrame++;
            break;
        case STATE_CHECK_FILE: {
            mLogoClose->MeltTask();
            mLogoClose->SetTimerStep(0.0f);
            mLogoClose->SetTimer(0.0f);
            int error;
            if (!atn::NandManager::instance_->IsProcessing(error)) {
                if (error == 0) {
                    unsigned long length;
                    if (!atn::NandManager::instance_->GetFileLength(length, error)) {
                        SetState(STATE_FILE_ERROR);
                        if (ErrorManager::instance_ != 0) {
                            ErrorManager::instance_->ShowSaveError(12);
                        }
                    } else {
                        atn::NandManager::instance_->CloseRequest(error);
                        char name[0x100];
                        int size;
                        GameSaveLoadCommon::GetWholeSaveFilename(name, size);
                        if (length != size) {
                            SetState(STATE_FILE_ERROR);
                            if (ErrorManager::instance_ != 0) {
                                ErrorManager::instance_->ShowSaveError(12);
                            }
                        } else {
                            SetState(STATE_MENU_IN);
                        }
                    }
                } else if (error == 5 || error == 14) {
                    SetState(STATE_FILE_ERROR);
                    if (ErrorManager::instance_ != 0) {
                        ErrorManager::instance_->ShowSaveError(error + 7);
                    }
                } else {
                    SetState(STATE_MENU_IN);
                }
            }
        }
        // BUG: no break, a button pressed during the check already answers the question of the next state.
        case STATE_FILE_ERROR:
            mLogoClose->MeltTask();
            mLogoClose->SetTimerStep(0.0f);
            mLogoClose->SetTimer(0.0f);
            if (ErrorManager::instance_ != 0) {
                ErrorManager::instance_->UpdateCursor();
            }
            if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
                if (ErrorManager::instance_ != 0) {
                    ErrorManager::instance_->CloseMessage();
                }
                if (ErrorManager::instance_->GetChoice() == 0) {
                    char name[0x100];
                    int size;
                    GameSaveLoadCommon::GetWholeSaveFilename(name, size);
                    int error;
                    atn::NandManager::instance_->DeleteRequest(name, error);
                    SetState(STATE_DELETE_FILE);
                    atn::SE::Play(sSoundNames[SOUND_DECIDE], 1.0f, 0, -1);
                } else {
                    SetState(STATE_PUSH);
                    atn::SE::Play(sSoundNames[SOUND_CANCEL], 1.0f, 0, -1);
                }
            } else if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
                if (ErrorManager::instance_ != 0) {
                    ErrorManager::instance_->CloseMessage();
                }
                SetState(STATE_PUSH);
                atn::SE::Play(sSoundNames[SOUND_CANCEL], 1.0f, 0, -1);
            }
            break;
        case STATE_DELETE_FILE: {
            mLogoClose->MeltTask();
            mLogoClose->SetTimerStep(0.0f);
            mLogoClose->SetTimer(0.0f);
            int error;
            if (!atn::NandManager::instance_->IsProcessing(error)) {
                if (error == 0) {
                    char name[0x100];
                    GameSaveLoadCommon::GetSaveBannerFilename(name);
                    atn::NandManager::instance_->DeleteRequest(name, error);
                    SetState(STATE_DELETE_BANNER);
                } else {
                    mNoSaveData = 1;
                    SetState(STATE_MENU_IN);
                }
            }
            break;
        }
        case STATE_DELETE_BANNER: {
            mLogoClose->MeltTask();
            mLogoClose->SetTimerStep(0.0f);
            mLogoClose->SetTimer(0.0f);
            int error;
            if (!atn::NandManager::instance_->IsProcessing(error)) {
                memset(mSystemSaveData, 0, sizeof(mSystemSaveData));
                if (Config::instance_ != 0) {
                    Config::instance_->mSaveTutorialShown = false;
                    Config::instance_->mSaveSlot = 0;
                }
                if (mLoadBackground != 0) {
                    mLoadBackground->DeleteTask();
                    mLoadBackground = 0;
                }
                if (mLoadTask != 0) {
                    mLoadTask->DeleteTask();
                    mLoadTask = 0;
                }
                mNoSaveData = 1;
                SetState(STATE_MENU_IN);
            }
            break;
        }
        case STATE_MENU_IN: {
            mLogoClose->MeltTask();
            mLogoClose->SetTimerStep(1.0f);
            if (mLogoClose->GetTimer() >= 5.0f) {
                mUi->MeltTask();
            }
            if (mUi->GetTimer() >= 70.0f) {
                mUi->SetTimer(70.0f);
                mUi->SetTimerStep(0.0f);
            }
            int isEnd = 0;
            if (mUi->GetTimer() >= 70.0f) {
                mTitleCursor->MeltTask();
                if (mTitleCursor->GetTimer() >= 5.0f) {
                    isEnd = 1;
                }
            }
            if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
                isEnd = 1;
            }
            if (isEnd) {
                mCamera.SetPosition(mCurrentCamera->mPos);
                mCamera.SetTarget(mCurrentCamera->mTgt);
                mCamera.SetAngleOfView(mCurrentCamera->mAng);
                SetState(STATE_MENU);
            }
            break;
        }
        case STATE_MENU_OUT:
            mUi->MeltTask();
            mTitleCursor->MeltTask();
            if (mTitleCursor->GetTimer() <= 0.0f) {
                mTitleCursor->SetTimerStep(0.0f);
            }
            if (mUi->GetTimer() <= 0.0f) {
                mUi->SetTimer(0.0f);
                mUi->SetTimerStep(0.0f);
            }
            if (mUi->GetTimer() <= 20.0f) {
                mLogoClose->MeltTask();
                mLogoClose->SetTimerStep(-2.0f);
            }
            if (mLogoClose->GetTimer() <= 0.0f) {
                SetState(STATE_READY);
            } else if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
                mCamera.SetPosition(mCurrentCamera->mPos);
                mCamera.SetTarget(mCurrentCamera->mTgt);
                mCamera.SetAngleOfView(mCurrentCamera->mAng);
                SetState(STATE_READY);
            }
            break;
        case STATE_MENU: {
            mUi->MeltTask();
            mTitleCursor->MeltTask();
            if (mUi->GetTimer() <= 70.0f) {
                mUi->SetTimer(70.0f);
                mUi->SetTimerStep(0.0f);
            }
            int num = mNoSaveData != 0 ? 1 : 3;
            const int* menu = mNoSaveData != 0 ? sMenuNewGame : sMenu;
            if (mNoSaveData == 0 && Config::instance_->mIsDemo != 0 && Config::instance_->mNoSave == 0) {
                num = 2;
                menu = sMenuNoMultiPlay;
            }
            if (!MoveCursor(num, 1)) {
                if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
                    switch (menu[mMenuIndex]) {
                        case 0:
                            mChoice = CHOICE_LOAD;
                            break;
                        case 1:
                            mChoice = CHOICE_NEW_GAME;
                            break;
                        case 2:
                            mChoice = CHOICE_MULTIPLAYER;
                            break;
                    }
                    SetState(STATE_DECIDED);
                    atn::SE::Play(sSoundNames[SOUND_DECIDE], 1.0f, 0, -1);
                } else if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
                    SetState(STATE_MENU_OUT);
                    atn::SE::Play(sSoundNames[SOUND_CANCEL], 1.0f, 0, -1);
                }
            } else {
                mMenuIndex = mCursorIndex;
            }
            break;
        }
        case STATE_DECIDED:
            mUi->MeltTask();
            mTitleCursor->MeltTask();
            if (mUi->IsFinished() && mTitleCursor->IsFinished()) {
                switch (mChoice) {
                    case CHOICE_NEW_GAME: {
                        char name[0x100];
                        int size;
                        GameSaveLoadCommon::GetWholeSaveFilename(name, size);
                        int isFile = 1;
                        if (atn::NandManager::instance_ != 0) {
                            int error;
                            isFile = atn::NandManager::instance_->ExistFileOrDirectory(name, error, 1, 0);
                        }
                        if (mNoSaveData != 0 && !isFile) {
                            SetState(STATE_CREATE);
                        } else {
                            SetState(STATE_END);
                        }
                        break;
                    }
                    case CHOICE_LOAD:
                        SetState(STATE_LOAD);
                        break;
                    case CHOICE_MULTIPLAYER:
                        SetState(STATE_LOAD);
                        break;
                }
            }
            break;
        case STATE_LANGUAGE:
            if (!MoveCursor(2, 0)) {
                if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
                    atn::SetSubLanguage(sVoiceLanguages[mCursorIndex].mLang);
                    SetState(STATE_END);
                    atn::SE::Play(sSoundNames[SOUND_DECIDE], 1.0f, 0, -1);
                } else if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
                    SetState(STATE_MENU);
                    atn::SE::Play(sSoundNames[SOUND_CANCEL], 1.0f, 0, -1);
                }
            }
            break;
        case STATE_LOAD:
            if (MenuLoadTask::instance_ != 0) {
                if (MenuLoadTask::instance_->mState == CampSaveLoad::STATE_CLOSE) {
                    MenuLoadTask::instance_->DeleteTask();
                    SetState(STATE_MENU);
                } else if (MenuLoadTask::instance_->mState == CampSaveLoad::STATE_LOADED) {
                    MenuLoadTask::instance_->DeleteTask();
                    mSaveBackground = GameSaveBackground::SetTask(this);
                    GameSaveBanner::SetTask(this, mSaveBackground);
                    SetState(STATE_WAIT_BANNER);
                }
            }
            break;
        case STATE_CREATE:
            if (atn::NandManager::instance_ != 0) {
                if (mSaveBackground == 0) {
                    mSaveBackground = GameSaveBackground::SetTask(this);
                }
                if (GameSaveBanner::instance_ == 0) {
                    GameSaveBanner::SetTask(this, mSaveBackground);
                }
                SetState(STATE_CHECK_SPACE);
            } else {
                SetState(STATE_END);
            }
            break;
        case STATE_CHECK_SPACE:
            if (IsChildTaskAllQueried()) {
                char name[0x100];
                int size;
                GameSaveLoadCommon::GetWholeSaveFilename(name, size);
                size += GameSaveBanner::instance_->GetSize();
                if (atn::NandManager::instance_ != 0) {
                    atn::NandManager::instance_->mLastError = 0;
                    int error;
                    atn::NandManager::instance_->CheckRequest(size, 2, error);
                }
                SetState(STATE_WAIT_SPACE);
            }
            break;
        case STATE_WAIT_SPACE: {
            int error;
            if (atn::NandManager::instance_ != 0 && atn::NandManager::instance_->IsProcessing(error)) {
                break;
            }
            if (atn::NandManager::instance_ != 0) {
                if (error == 0) {
                    SetState(STATE_CREATE_FILE);
                } else {
                    if (ErrorManager::instance_ != 0) {
                        ErrorManager::instance_->ShowSaveError(error + 7);
                    }
                    SetState(STATE_SAVE_ERROR);
                }
            }
            break;
        }
        case STATE_CREATE_FILE: {
            int error;
            if (atn::NandManager::instance_ != 0 && atn::NandManager::instance_->IsProcessing(error)) {
                break;
            }
            if (atn::NandManager::instance_ != 0) {
                if (error == 0) {
                    char name[0x100];
                    int size;
                    GameSaveLoadCommon::GetWholeSaveFilename(name, size);
                    if (!atn::NandManager::instance_->ExistFileOrDirectory(name, error, 1, 0)) {
                        atn::NandManager::instance_->CreateFileRequest(name, size, error);
                    }
                    SetState(STATE_WAIT_FILE);
                    if (ResetShutdown::instance_ != 0) {
                        ResetShutdown::instance_->mIsSaving = 1;
                    }
                } else {
                    if (ErrorManager::instance_ != 0) {
                        ErrorManager::instance_->ShowSaveError(error + 7);
                    }
                    SetState(STATE_SAVE_ERROR);
                }
            } else {
                SetState(STATE_WAIT_FILE);
            }
            break;
        }
        case STATE_WAIT_FILE: {
            int error;
            if (atn::NandManager::instance_ != 0 && atn::NandManager::instance_->IsProcessing(error)) {
                break;
            }
            if (atn::NandManager::instance_ != 0) {
                if (error == 0) {
                    if (Config::instance_->mNoSave == 0) {
                        if (GameSaveBanner::instance_ != 0 && GameSaveBanner::instance_->IsQueriedTask()) {
                            if (GameSaveBanner::instance_ != 0) {
                                GameSaveBanner::instance_->SaveBanner();
                            }
                            SetState(STATE_WAIT_SAVE);
                        } else {
                            if (mSaveBackground == 0) {
                                mSaveBackground = GameSaveBackground::SetTask(this);
                            }
                            if (GameSaveBanner::instance_ == 0) {
                                GameSaveBanner::SetTask(this, mSaveBackground);
                            }
                            SetState(STATE_WAIT_BANNER);
                        }
                    } else {
                        SetState(STATE_END);
                    }
                } else {
                    if (ErrorManager::instance_ != 0) {
                        ErrorManager::instance_->ShowSaveError(error + 7);
                    }
                    SetState(STATE_SAVE_ERROR);
                }
            } else {
                SetState(STATE_END);
            }
            break;
        }
        case STATE_WAIT_BANNER:
            if (GameSaveBanner::instance_ == 0 || GameSaveBanner::instance_->IsQueriedTask()) {
                GameSaveBanner* banner = GameSaveBanner::instance_;
                if (banner != 0) {
                    banner->SaveBanner();
                }
                SetState(STATE_WAIT_SAVE);
            }
            break;
        case STATE_WAIT_SAVE: {
            int error;
            if (atn::NandManager::instance_ != 0 && atn::NandManager::instance_->IsProcessing(error)) {
                break;
            }
            if (GameSaveBanner::instance_ != 0) {
                GameSaveBanner::instance_->DeleteTask();
            }
            if (atn::NandManager::instance_ != 0) {
                if (error == 0) {
                    if (ResetShutdown::instance_ != 0) {
                        ResetShutdown::instance_->mIsSaving = 0;
                    }
                    SetState(STATE_END);
                } else {
                    if (ErrorManager::instance_ != 0) {
                        ErrorManager::instance_->ShowSaveError(error + 7);
                    }
                    SetState(STATE_SAVE_ERROR);
                }
            } else {
                SetState(STATE_END);
            }
            break;
        }
        case STATE_SAVE_ERROR:
            if (ResetShutdown::instance_ != 0 && ResetShutdown::instance_->mIsSaving != 0) {
                ResetShutdown::instance_->mIsSaving = 0;
            }
            if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_A) ||
                atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
                if (ErrorManager::instance_ != 0) {
                    ErrorManager::instance_->CloseMessage();
                    ErrorManager::instance_->ShowSaveError(30);
                    atn::SE::Play(sSoundNames[SOUND_DECIDE], 1.0f, 0, -1);
                }
                SetState(STATE_SAVE_ERROR_MENU);
            }
            break;
        case STATE_SAVE_ERROR_MENU:
            if (ErrorManager::instance_ != 0) {
                ErrorManager::instance_->UpdateCursor();
            }
            if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_A) ||
                atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
                if (ErrorManager::instance_ != 0) {
                    ErrorManager::instance_->CloseMessage();
                }
                if (ErrorManager::instance_->GetChoice() == 0) {
                    ResetShutdown::instance_->RequestReturnToDataManager(0);
                    if (atn::SoundManager::instance_ != 0) {
                        atn::SoundManager::instance_->StopAll(25, 0);
                    }
                    atn::SE::Play(sSoundNames[SOUND_DECIDE], 1.0f, 0, -1);
                } else {
                    SetState(STATE_MENU);
                    atn::SE::Play(sSoundNames[SOUND_CANCEL], 1.0f, 0, -1);
                }
            }
            break;
        case STATE_END:
            if (ResetShutdown::instance_ != 0 && ResetShutdown::instance_->mIsSaving != 0) {
                ResetShutdown::instance_->mIsSaving = 0;
            }
            if (mFadeColor->mTime >= 60 && !mTitleBgm.mHandle.IsFading()) {
                mLogoBgm.mHandle.Release();
                mTitleBgm.mHandle.Release();
                DeleteTask();
                switch (mChoice) {
                    case CHOICE_NEW_GAME: {
                        GameTask::StageSelectData data;
                        data.mEnable = 1;
                        data.mOption = GameTask::Option(MapTask::MAP_TYPE_DUNGEON, db::DUNGEON_LIZARD_CAVE, 1, 101000,
                                                        -1, 1);
                        data.mOption.mNoStartEquipment = 1;
                        GameTask::stageSelectData_ = data;
                        Sequence::Order()->SetNextSequence("Game");
                        break;
                    }
                    case CHOICE_LOAD:
                        Sequence::Order()->SetNextSequence("Game");
                        break;
                    case CHOICE_MULTIPLAYER:
                        Sequence::Order()->SetNextSequence("Multiplayer");
                        break;
                }
            }
            break;
    }

    mPushOpen->FreezeTask();
    mPushLoop->FreezeTask();
    SetButtonUv();
    if (isPush) {
        if (mPushOpen->IsFinished()) {
            mPushLoop->MeltTask();
        } else {
            mPushOpen->MeltTask();
        }
    } else {
        mPushOpen->SetTimer(0.0f);
        mPushLoop->SetTimer(0.0f);
    }

    if (mFreeCamera != 0) {
        mCamera.SetAngleOfView(mCameraAngle);
        mCamera.PadControl(2.0f, 3.0f);
        mCameraPos = mCamera.GetPosition();
        mCameraTarget = mCamera.GetTarget();
    } else {
        atn::Vector3 lastPosition = mCamera.GetPosition();
        atn::Vector3 position = lastPosition;
        atn::Vector3 target = mCamera.GetTarget();
        position = atn::Lerp(position, mCurrentCamera->mPos, mCurrentCamera->mLerpRate);
        target = atn::Lerp(target, mCurrentCamera->mTgt, mCurrentCamera->mLerpRate);
        float angle = atn::Lerp(mCamera.GetAngleOfView(), mCurrentCamera->mAng, mCurrentCamera->mLerpRate);
        mCamera.SetPosition(position);
        mCamera.SetTarget(target);
        mCamera.SetAngleOfView(angle);
        // The effect is only on while the camera moves.
        atn::RenderConfig::MBlur blur = atn::RenderConfig::Order()->GetMotionBlur();
        if ((lastPosition - position).GetSquareLength() < 0.01f && mState != STATE_LOAD && mState != STATE_END) {
            blur.mEnabled = 0;
        } else {
            blur.mEnabled = 1;
        }
        atn::RenderConfig::instance_->SetMotionBlur(blur);
    }
    mCamera.CalcMatrix();
    atn::RenderManager::Order()->SetCamera(mCamera);
}

void NewTitleTask::SetButtonUv() {
    mPushOpen->SetVariableUv("btnUv", Config::instance_->GetKeyInput().GetButtonUv(CharaPadData::ACTION_DECIDE));
    mPushOpen->SetVariableUv("btnUvMask", Config::instance_->GetKeyInput().GetButtonUv(CharaPadData::ACTION_DECIDE));
    mPushLoop->SetVariableUv("btnUv", Config::instance_->GetKeyInput().GetButtonUv(CharaPadData::ACTION_DECIDE));
    mPushLoop->SetVariableUv("btnUvMask", Config::instance_->GetKeyInput().GetButtonUv(CharaPadData::ACTION_DECIDE));
}

void NewTitleTask::Draw() {
    atn::DrawHelper* helper = atn::DrawHelper::instance_;
    if (helper != 0) {
        if (mShowTitleText != 0 && mState == STATE_LOGO) {
            atn::DrawHelper::instance_->DrawFont(439.0f, 60.0f, -1000.0f, 16.0f, 16.0f,
                                                 Config::instance_->mTitleText.c_str(), 0xFF000000, true, 1, 0.0f,
                                                 false);
            atn::DrawHelper::instance_->DrawFont(440.0f, 59.0f, -1000.0f, 16.0f, 16.0f,
                                                 Config::instance_->mTitleText.c_str(), 0xFF000000, true, 1, 0.0f,
                                                 false);
            atn::DrawHelper::instance_->DrawFont(441.0f, 60.0f, -1000.0f, 16.0f, 16.0f,
                                                 Config::instance_->mTitleText.c_str(), 0xFF000000, true, 1, 0.0f,
                                                 false);
            atn::DrawHelper::instance_->DrawFont(440.0f, 61.0f, -1000.0f, 16.0f, 16.0f,
                                                 Config::instance_->mTitleText.c_str(), 0xFF000000, true, 1, 0.0f,
                                                 false);
            atn::DrawHelper::instance_->DrawFont(440.0f, 60.0f, -1000.0f, 16.0f, 16.0f,
                                                 Config::instance_->mTitleText.c_str(), 0xFFFFFFFF, true, 1, 0.0f,
                                                 false);
        }

        if (mCurrentDamageEff != 0) {
            atn::RenderConfig::DamageEffect effect = atn::RenderConfig::instance_->GetDamage();
            effect.mZoom = atn::Lerp(effect.mZoom, mCurrentDamageEff->mZoom, 0.15f);
            effect.mColor = mCurrentDamageEff->mColor;
            effect.mEnabled = mCurrentDamageEff->mEnabled;
            atn::RenderConfig::instance_->SetDamage(effect);
        }

        if (mIsAreaChange != 0 && mMap->IsAreaBlendEnd()) {
            mAreaIndex++;
            if ((int)mMapArea.size() <= mAreaIndex) {
                mAreaIndex = 0;
            }
            mMap->ChangeArea(mMapArea[mAreaIndex].mIndex, 0.0f, mMapArea[mAreaIndex].mSpeed);
        }

        int isWide = atn::GraphicsDevice::instance_->IsWide();
        mLogo->GetVars().SetVariableFloat("aspectSD", isWide ? 0.0f : mAspectOfs);
        mLogoClose->GetVars().SetVariableFloat("aspectSD", isWide ? 0.0f : mAspectOfs);
        mLogoNm->GetVars().SetVariableFloat("aspectSD", 0.0f);

        float size = 18.0f;
        float space = 3.0f;
        float z = -20.0f;
        // Never read. The game has no instruction of it, only the stack slot of its conversion (0x805367E8).
        float screenWidth = atn::GraphicsDevice::instance_->GetWidth();
        int state = mState;
        if (state == STATE_END) {
            state = mLastState;
        }
        if (state == STATE_LANGUAGE) {
            float height = 3.0f * (size + space);
            const wchar_t* title = L"Voice Select";
            float width = atn::Font::instance_->GetFontSizeUnicode(size, title, true, 1, 0.0f);
            float x = atn::GraphicsDevice::instance_->GetWidth() * 0.5f - width * 0.5f;
            float y = (atn::GraphicsDevice::instance_->GetHeight() - height) * 0.5f;
            helper->DrawFontU(x, y, z, size, size, title, 0x96FFFA96, true, 1, 0.0f, false, 0, 0.0f, 0.0f, 0xFF000000);
            for (int i = 0; i < 2; i++) {
                wchar_t text[0x100];
                atn::Font::instance_->ConvertUnicode(text, sVoiceLanguages[i].mName, 0x100);
                float width = atn::Font::instance_->GetFontSizeUnicode(size, text, true, 1, 0.0f);
                x = atn::GraphicsDevice::instance_->GetWidth() * 0.5f - width * 0.5f;
                y = (i + 1) * (size + space) + (atn::GraphicsDevice::instance_->GetHeight() - height) * 0.5f;
                helper->DrawFontU(x, y, z, size, size, text, 0x96FFFA96, true, 1, 0.0f, false, 0, 0.0f, 0.0f,
                                  0xFF000000);
                if (i == mCursorIndex) {
                    helper->DrawD2Line(x, y + size, x + width, y + size, z, 0x96FFFA96);
                }
            }
        }

        int isMultiPlay = 1;
        const int* menu = mNoSaveData != 0 ? sMenuNewGame : sMenu;
        if (mNoSaveData == 0 && Config::instance_->mIsDemo != 0 && Config::instance_->mNoSave == 0) {
            isMultiPlay = 0;
            menu = sMenuNoMultiPlay;
        }
        int item = menu[mMenuIndex];
        char name[0x40];
        sprintf(name, "cursorPoint%02d", item);
        atn::D2ARect rect;
        atn::D2AOutTransform transform;
        atn::Color color;
        atn::D2AParam param;
        mUi->GetPlacement(name, &rect, &color, &param, &transform);
        mTitleCursor->SetVRect("base_pos", rect);
        mTitleCursor->SetVColor("col0001", color.ToArgb());
        for (int i = 0; i < 3; i++) {
            sprintf(name, "select%02d", i);
            mUi->GetVars().SetVariableFloat(name, i == item ? 1.0f : 0.0f);
        }
        mUi->GetVars().SetVariableFloat("isNewGame", mNoSaveData != 0 ? 1.0f : 0.0f);
        mUi->GetVars().SetVariableFloat("isMultiPlay", isMultiPlay ? 1.0f : 0.0f);
    }
}

void NewTitleTask::ParseTitleParam() {
    mGimmicks.clear();
    atn::Csv csv;
    csv.SetData(mTitleParamFile.GetBuffer(), mTitleParamFile.GetSize());
    do {
        const char* cell = csv.GetNextCell();
        if (strcmp(cell, "StartPos") == 0) {
            mStart.mPos.x = atn::atof(csv.GetNextCell());
            mStart.mPos.y = atn::atof(csv.GetNextCell());
            mStart.mPos.z = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "StartTgt") == 0) {
            mStart.mTgt.x = atn::atof(csv.GetNextCell());
            mStart.mTgt.y = atn::atof(csv.GetNextCell());
            mStart.mTgt.z = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "StartAng") == 0) {
            mStart.mAng = atn::math::DegreeToRadian(atn::atof(csv.GetNextCell()));
        } else if (strcmp(cell, "StartLerpRate") == 0) {
            mStart.mLerpRate = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "EndPos") == 0) {
            mEnd.mPos.x = atn::atof(csv.GetNextCell());
            mEnd.mPos.y = atn::atof(csv.GetNextCell());
            mEnd.mPos.z = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "EndTgt") == 0) {
            mEnd.mTgt.x = atn::atof(csv.GetNextCell());
            mEnd.mTgt.y = atn::atof(csv.GetNextCell());
            mEnd.mTgt.z = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "EndAng") == 0) {
            mEnd.mAng = atn::math::DegreeToRadian(atn::atof(csv.GetNextCell()));
        } else if (strcmp(cell, "EndLerpRate") == 0) {
            mEnd.mLerpRate = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "LoadPos") == 0) {
            mLoad.mPos.x = atn::atof(csv.GetNextCell());
            mLoad.mPos.y = atn::atof(csv.GetNextCell());
            mLoad.mPos.z = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "LoadTgt") == 0) {
            mLoad.mTgt.x = atn::atof(csv.GetNextCell());
            mLoad.mTgt.y = atn::atof(csv.GetNextCell());
            mLoad.mTgt.z = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "LoadAng") == 0) {
            mLoad.mAng = atn::math::DegreeToRadian(atn::atof(csv.GetNextCell()));
        } else if (strcmp(cell, "OptLerpRate") == 0) {
            mLoad.mLerpRate = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "Map") == 0) {
            const char* name = strtok(csv.GetNextCell(), "\n");
            sprintf(mMapFilename, "data/map/%s", name);
        } else if (strcmp(cell, "BGM") == 0) {
            const char* name = csv.GetNextCell();
            if (Config::instance_->mIsChristmas != 0) {
                name = "BGM_EXTR004_WHAM";
            }
            mTitleBgm.Load(name, 0);
        } else if (strcmp(cell, "UI") == 0) {
            const char* name = strtok(csv.GetNextCell(), "\n");
            if (Config::instance_->mIsChristmas != 0) {
                name = "title_logo_ch.d2a";
            }
            sprintf(mUiFilename, "/data/d2anime/%s", name);
        } else if (strcmp(cell, "DamageEff") == 0) {
            mDamageEff.mEnabled = strcmp(csv.GetNextCell(), "TRUE") == 0;
            mDamageEff.mZoom = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "Gimmick") == 0) {
            const char* name = csv.GetNextCell();
            if (strncmp(name, "gm", 2) == 0) {
                GimmickState change;
                change.mId = atn::atoi(name + 2) * 1000 + atn::atoi(name + 6);
                change.mNo = atn::atoi(name + 10);
                change.mTitleState = atn::atoi(csv.GetNextCell());
                change.mMenuState = atn::atoi(csv.GetNextCell());
                mGimmicks.push_back(change);
            }
        } else if (strcmp(cell, "MapArea") == 0) {
            AreaChange area;
            area.mIndex = atn::atoi(csv.GetNextCell());
            area.mSpeed = atn::atof(csv.GetNextCell());
            mMapArea.push_back(area);
        }
    } while (csv.NextLine());
    mTitleParamFile.Release();
}

void NewTitleTask::MapSettings::Save() {
    mScene = *atn::RenderManager::instance_->GetMainScene();
    mShadow = atn::RenderConfig::Order()->GetShadowParams();
    mClearColor = atn::RenderConfig::instance_->GetClearColor();
    mBloom = atn::RenderConfig::instance_->GetBloom();
    mDof = atn::RenderConfig::instance_->GetDof();
    mColorMatrix = atn::RenderConfig::instance_->GetColorMatrix();
    mGamma = atn::RenderConfig::instance_->GetGamma();
    if (atn::RenderManager::instance_->GetLayer(atn::RenderManager::LAYER_REFLECT) != 0) {
        mIsLayer4Enabled = atn::RenderManager::instance_->GetLayer(atn::RenderManager::LAYER_REFLECT)->IsEnabled();
    } else {
        mIsLayer4Enabled = 0;
    }
}

void NewTitleTask::MapSettings::Restore() {
    *atn::RenderManager::instance_->GetMainScene() = mScene;
    atn::RenderConfig::instance_->SetClearColor(mClearColor);
    atn::RenderConfig::instance_->SetDof(mDof);
    atn::RenderConfig::instance_->SetBloom(mBloom);
    atn::RenderConfig::instance_->SetShadowParams(mShadow);
    atn::RenderConfig::instance_->SetColorMatrix(mColorMatrix);
    atn::RenderConfig::instance_->SetGamma(mGamma);
    if (atn::RenderManager::instance_->GetLayer(atn::RenderManager::LAYER_REFLECT) != 0) {
        atn::RenderManager::instance_->GetLayer(atn::RenderManager::LAYER_REFLECT)->SetEnabled(mIsLayer4Enabled);
    }
}
