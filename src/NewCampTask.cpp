#include "NewCampTask.h"

#include <math.h>
#include <string.h>

#include "CampCommon.h"
#include "CharaStatus.h"
#include "CharaTask.h"
#include "Config.h"
#include "CosEditProtector.h"
#include "GameTask.h"
#include "Inventory.h"
#include "MapPartsArea.h"
#include "MapTask.h"
#include "MemoryTag.h"
#include "MenuCommonTask.h"
#include "NewCampPartsGmk.h"
#include "NewCampPartsHint.h"
#include "NewCampPartsItem.h"
#include "NewCampPartsMapSelect.h"
#include "NewCampPartsOption.h"
#include "NewCampPartsStatus.h"
#include "NewCampPartsTop.h"
#include "NpcManager.h"
#include "NpcTask.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "SetConfig.h"
#include "TownTask.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/FadeColor.h"
#include "atn/GraphicsDevice.h"
#include "atn/Loader.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/ModelBase.h"
#include "atn/Pad.h"
#include "atn/PostFxManager.h"
#include "atn/RenderManager.h"
#include "atn/SoundManager.h"
#include "atn/StringUtil.h"
#include "atn/XSCameraAnimation.h"
#include "atn/XSCAObject.h"
#include "db/CharaParam.h"
#include "db/MemberTable.h"

std::vector<CampFontConf> NewCampTask::sFontConfs;
static NewCampTask::MemberParam sNoMember;

NewCampTask* NewCampTask::SetTask(atn::Task* parent) {
    if (parent != 0) {
        return new (MEMORY_TAG_1, "", "", 0) NewCampTask(parent);
    }
    return 0;
}

NewCampTask::NewCampTask(atn::Task* parent)
    : atn::Task(parent),
      mIsOpen(0),
      mQueryStep(0),
      mCameraAnime(0),
      mCameraFrame(0.0f),
      mCameraStep(3.0f),
      mPage(PAGE_TOP),
      mCurrentParts(0),
      mLastParts(0),
      mIsCameraMove(0),
      mCameraPos(40.0f, 0.0f, 210.0f),
      mCameraTarget(40.0f, 0.0f, -20.0f),
      mCamAng(atn::math::DegreeToRadian(55.0f)),
      mFreeCamera(0),
      mDispLocId(0),
      mIsCameraCurve(0),
      mCameraCurveRate(0.0f),
      mNextCameraPosOfs(atn::constant::VEC3_ZERO),
      mNextCameraTargetOfs(atn::constant::VEC3_ZERO),
      mCameraPosOfs(atn::constant::VEC3_ZERO),
      mCameraTargetOfs(atn::constant::VEC3_ZERO),
      mIsLastPartsHidden(1),
      mShakeWaitFrame(0),
      mIsClosing(0),
      mUnlockMapAll(0),
      mBackType(0),
      mLastBackType(0),
      mInfoOnTime(60),
      mMapLinkDebug(0),
      mCameraSpeed(3.0f),
      mIsAspect43(0),
      mCameraOfsAspect43(0.0f, 0.0f, 80.0f) {
    mPreload.Load("/preload/camp.pk", 0, 0, 1);
    sFontConfs.clear();
    mCampFontConfFile.LoadRequest("database/camp/camp_font_conf.csv");
    mCamera.SetAspectRate(atn::GraphicsDevice::Order()->GetAspect());
    if (atn::GraphicsDevice::Order()->GetAspect() < 1.5f) {
        mIsAspect43 = 1;
        mCamera.SetAspectRate(4.0f / 3.0f);
    }
    atn::Vector3 offset = mIsAspect43 != 0 ? mCameraOfsAspect43 : atn::Vector3(0.0f, 0.0f, 0.0f);
    mCamera.SetPosition(mCameraPos + offset);
    mCamera.SetTarget(mCameraTarget + offset);
    mCamera.SetAngleOfView(mCamAng);

    mMap = MapTask::SetTask(this, "database/map/ui_campmenu.map");
    mMap->SetMapType(MapTask::MAP_TYPE_6);
    mMap->SetTaskPause(1);
    mPartsTop = NewCampPartsTop::SetTask(this);
    mPartsTop->SetTaskPause(1);
    mPartsStatus = NewCampPartsStatus::SetTask(this);
    mPartsStatus->SetTaskPause(1);
    mPartsMapSelect = NewCampPartsMapSelect::SetTask(this);
    mPartsMapSelect->SetTaskPause(1);
    mPartsItem = NewCampPartsItem::SetTask(this);
    mPartsItem->SetTaskPause(1);
    mPartsOption = NewCampPartsOption::SetTask(this);
    mPartsOption->SetTaskPause(1);
    mCosEditProtector = CosEditProtector::SetTask(this);
    mCosEditProtector->SetTaskPause(1);
    mPartsGmk = NewCampPartsGmk::SetTask(this);
    mPartsGmk->SetTaskPause(1);
    mPartsHint = NewCampPartsHint::SetTask(this);
    mPartsHint->SetTaskPause(1);
    mCampConfigFile.LoadRequest("database/camp/camp_config.csv");
    mFadeColor = atn::FadeColor::SetTask(this, 0, 0, 0);
    mLastVariation = -1;
    mCameraCurve.Clear();
}

NewCampTask::~NewCampTask() {}

bool NewCampTask::Query() {
    atn::Loader::Order()->SetNowLoading(0);
    if (mQueryStep == 0) {
        mQueryStep = 1;
    } else if (mQueryStep == 1) {
        mQueryStep = 2;
    } else if (mQueryStep == 2) {
        if (IsChildTaskAllQueried() && !mCampConfigFile.IsLoading() && !mCampFontConfFile.IsLoading()) {
            mMap->SetTaskPause(0);
            mPartsTop->SetMap(mMap);
            mPartsTop->SetTaskPause(0);
            mPartsStatus->SetMap(mMap);
            mPartsStatus->SetTaskPause(0);
            mPartsMapSelect->SetMap(mMap);
            mPartsMapSelect->SetTaskPause(0);
            mPartsItem->SetMap(mMap);
            mPartsItem->SetTaskPause(0);
            mPartsOption->SetMap(mMap);
            mPartsOption->SetTaskPause(0);
            mCosEditProtector->SetMap(mMap);
            mCosEditProtector->SetTaskPause(0);
            mPartsGmk->SetMap(mMap);
            mPartsGmk->SetTaskPause(0);
            mPartsHint->SetMap(mMap);
            mPartsHint->SetTaskPause(0);
            ChangePage(PAGE_TOP);
            atn::RenderConfig::Order()->GetGamma().mEnabled = 0;
            mMenuBackup.Save();
            atn::RenderConfig::Order()->ResetEffects();
            ParseCampConfig();
            ParseCampFontConf();

            atn::MindowsFolder* folder = mMindowsFolder.CreateFolder("NewCamp");
            folder->AddBool("FreeCamera", &mFreeCamera, 0, 0);
            folder->AddVector3("CameraOfs(Aspect4:3)", &mCameraOfsAspect43, -1000.0f, 1000.0f, 1.0f, 0, 0);
            folder->AddFloat("CameraSpeed", &mCameraSpeed, 0.0f, 100.0f, 1.0f, 0, 0);
            folder->AddBool("DispLocId", &mDispLocId, 0, 0);
            folder->AddInt("InfoOnTime", &mInfoOnTime, 0, 999999, 1, 0, 0);
            folder->AddRadian("CamAng", &mCamAng, 0.0f, 360.0f, 1.0f, 0, 0);
            folder->AddBool("UnlockMapAll", &mUnlockMapAll, 0, 0);
            folder->AddBool("MapLinkDebug", &mMapLinkDebug, 0, 0);
            folder->AddInt("BackType", &mBackType, 0, 7, 1, 0, 0);
            mPartsTop->SetMindows(folder);
            mPartsStatus->SetMindows(folder);
            mPartsMapSelect->SetMindows(folder);
            mPartsItem->SetMindows(folder);
            mPartsOption->SetMindows(folder);
            mCosEditProtector->SetMindows(folder);
            mPartsGmk->SetMindows(folder);
            mPartsHint->SetMindows(folder);
            for (int i = 0; i < sFontConfs.size(); i++) {
                CampFontConf& conf = sFontConfs[i];
                atn::MindowsFolder* font = folder->AddFolder(conf.mName);
                atn::MindowsFolder* base = font->AddFolder("base");
                base->AddInt("R", &conf.mBase.mR, 0, 255, 1, 0, 0);
                base->AddInt("G", &conf.mBase.mG, 0, 255, 1, 0, 0);
                base->AddInt("B", &conf.mBase.mB, 0, 255, 1, 0, 0);
                atn::MindowsFolder* baseSdw = font->AddFolder("base_sdw");
                baseSdw->AddInt("A", &conf.mBaseSdw.mA, 0, 255, 1, 0, 0);
                baseSdw->AddInt("R", &conf.mBaseSdw.mR, 0, 255, 1, 0, 0);
                baseSdw->AddInt("G", &conf.mBaseSdw.mG, 0, 255, 1, 0, 0);
                baseSdw->AddInt("B", &conf.mBaseSdw.mB, 0, 255, 1, 0, 0);
                atn::MindowsFolder* after = font->AddFolder("after");
                after->AddInt("R", &conf.mAfter.mR, 0, 255, 1, 0, 0);
                after->AddInt("G", &conf.mAfter.mG, 0, 255, 1, 0, 0);
                after->AddInt("B", &conf.mAfter.mB, 0, 255, 1, 0, 0);
                atn::MindowsFolder* afterSdw = font->AddFolder("after_sdw");
                afterSdw->AddInt("A", &conf.mAfterSdw.mA, 0, 255, 1, 0, 0);
                afterSdw->AddInt("R", &conf.mAfterSdw.mR, 0, 255, 1, 0, 0);
                afterSdw->AddInt("G", &conf.mAfterSdw.mG, 0, 255, 1, 0, 0);
                afterSdw->AddInt("B", &conf.mAfterSdw.mB, 0, 255, 1, 0, 0);
            }
            return true;
        }
    }
    return false;
}

void NewCampTask::Execute() {
    if (mIsClosing != 0) {
        Close();
        mIsClosing = 0;
        if (GameTask::instance_ != 0) {
            GameTask::instance_->StartFadeCapture(0xFFFFFFFF, 0x00FFFFFF, 0, 0, 10);
        }
        mIsOpen = 0;
        return;
    }

    if (fabsf(atn::Pad::instance_->Analog(atn::Pad::PORT_0, atn::Pad::ANALOG_STICK_ACC_X, 0)) > 2.0f &&
        mShakeWaitFrame == 0) {
        SetConfig::instance_->mCampVariation = 1;
        mShakeWaitFrame = 15;
    }
    if (mShakeWaitFrame > 0) {
        mShakeWaitFrame--;
    }
    if (mLastVariation != SetConfig::instance_->GetCampVariation()) {
        RefreshPages();
        mLastVariation = SetConfig::instance_->GetCampVariation();
    }
    UpdateCamera();

    int isActive = 1;
    if (MenuCommonTask::instance_ != 0 &&
        (MenuCommonTask::instance_->mIsInfoOpen != 0 || MenuCommonTask::instance_->mIsInfo6Open != 0 ||
         MenuCommonTask::instance_->mIsQuestionOpen != 0)) {
        isActive = 0;
    }
    if (isActive && mIsCameraMove == 0) {
        if (mPage != PAGE_TOP) {
            mPartsTop->SetLayoutVisible(0);
        }
        switch (mPage) {
            case PAGE_TOP:
                mPartsTop->ExecutePage();
                if (mIsLastPartsHidden == 0 && mLastParts != 0 && mLastParts != mPartsTop) {
                    mLastParts->SetLayoutVisible(0);
                }
                mIsLastPartsHidden = 1;
                break;
            case PAGE_STATUS:
                mPartsStatus->ExecutePage();
                break;
            case PAGE_MAP_SELECT:
                mPartsMapSelect->ExecutePage();
                break;
            case PAGE_ITEM:
                mPartsItem->ExecutePage();
                break;
            case PAGE_EQUIP:
            case PAGE_COLOR:
                mCosEditProtector->ExecutePage();
                break;
            case PAGE_OPTION:
                mPartsOption->ExecutePage();
                break;
            case PAGE_HINT:
                mPartsHint->ExecutePage();
                break;
        }
    }

    if (Config::instance_->GetKeyInput().Press(CharaPadData::ACTION_CAMP_MENU) && mCurrentParts->CanClose() &&
        !mCosEditProtector->IsWaiting() && !mPartsTop->IsDialogOpen() &&
        mPartsMapSelect->mMapSelectState != NewCampPartsMapSelect::STATE_LEAVE && mPartsStatus->mTutorialTask == 0 &&
        mPartsHint->mTutorialTask == 0) {
        ResetPage();
        StartClose();
        if (atn::SoundManager::instance_ != 0) {
            atn::SoundManager::instance_->SetPauseCategory(atn::SoundManager::CATEGORY_BGM, 0,
                                                           atn::SoundManager::PAUSE_CAMP_MENU, 30);
            atn::SoundManager::instance_->SetPauseCategory(atn::SoundManager::CATEGORY_ENV, 0,
                                                           atn::SoundManager::PAUSE_CAMP_MENU, 15);
        }
    }

    if (atn::EffectManager::instance_ != 0) {
        atn::EffectManager::instance_->StepKind(6);
    }
    if (mLastBackType != mBackType) {
        mPartsGmk->StartBack(mBackType, mPage);
    }
    mLastBackType = mBackType;
}

void NewCampTask::Draw() {
    if (atn::EffectManager::instance_ != 0) {
        atn::EffectManager::instance_->DrawGroup(1);
    }
}

void NewCampTask::Open(const OpenOption& option) {
    mIsOpen = 1;
    PlaySystemSe(31);
    mMembers.clear();
    mActiveMembers.clear();
    MemberParam member;
    member.mPlayerType = db::PLAYER_TYPE_ELZA;
    member.mChara = PlayerManager::Order()->GetPlayerByType(member.mPlayerType);
    mMembers.push_back(member);
    mActiveMembers.push_back(member);

    const db::MemberTable* party = db::GetMember(GameTask::Order()->GetChapterNo());
    if (party != 0) {
        for (unsigned int i = 1; i < Inventory::PARTY_MAX; i++) {
            int isAway = 0;
            switch (i) {
                case db::PLAYER_TYPE_ELZA:
                    isAway = GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_ELZA_AWAY);
                    break;
                case db::PLAYER_TYPE_KANAN:
                    isAway = GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_KANAN_AWAY);
                    if (GameTask::Order()->GetChapterNo() <= 109000 &&
                        GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_KANAN_JOINED) < 1) {
                        isAway = 1;
                    }
                    break;
                case db::PLAYER_TYPE_QUARK:
                    isAway = GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_QUARK_AWAY);
                    break;
                case db::PLAYER_TYPE_SEIREN:
                    isAway = GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_SEIREN_AWAY);
                    break;
                case db::PLAYER_TYPE_YURIS:
                    isAway = GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_YURIS_AWAY);
                    break;
                case db::PLAYER_TYPE_MANAMIA:
                    isAway = GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_MANAMIA_AWAY);
                    break;
                case db::PLAYER_TYPE_JACKAL:
                    isAway = GameTask::Order()->GetGlobalFlag(GLOBAL_FLAG_JACKAL_AWAY);
                    break;
            }
            if (party->mCampMembers[i] && isAway == 0) {
                member.mPlayerType = i;
                CharaTask* chara = PlayerManager::Order()->FindByPlayerType(i);
                if (chara == 0) {
                    int charaId = db::GetCharaIdFromPlayerType(member.mPlayerType);
                    for (NpcTask* npc = NpcManager::GetInstance()->GetCharaTop(); npc != 0; npc = npc->GetNext()) {
                        if (charaId == npc->GetCharaId() && npc->IsQueriedTask() && !npc->IsFreezeTask()) {
                            chara = npc;
                            break;
                        }
                    }
                } else {
                    Inventory::Order()->GetPlayerStatusInfo(member.mPlayerType).Copy(*chara->GetStatus());
                    Inventory::Order()->GetPlayerStatusInfo(member.mPlayerType).SetOwner(0);
                    Inventory::Order()->GetPlayerStatusInfo(member.mPlayerType).ClearBuffSPs();
                }
                if (chara != 0 && (!chara->IsQueriedTask() || chara->IsFreezeTask())) {
                    chara = 0;
                }
                member.mChara = chara;
                mMembers.push_back(member);
                if (chara != 0) {
                    mActiveMembers.push_back(member);
                }
            }
        }
    }

    if (GameTask::Order() != 0) {
        GameTask::Order()->StartFadeCapture(0xFFFFFFFF, 0, 0, 0, 10);
    }
    mOption = option;
    mPartsTop->Open();
    mPartsStatus->Open();
    mPartsMapSelect->Open();
    mPartsItem->Open();
    mPartsOption->Open();
    mCosEditProtector->Open();
    mPartsGmk->Open();
    mPartsHint->Open();
    mShakeWaitFrame = 0;
    mGameBackup.Save();
    mMenuBackup.Apply();

    atn::Vector3 offset = mIsAspect43 != 0 ? mCameraOfsAspect43 : atn::Vector3(0.0f, 0.0f, 0.0f);
    atn::XSCameraAnimation* anim = mPartsStatus->GetXsca()->GetInstance(0);
    mCameraPos = anim->GetPosition(0.0f);
    mCameraTarget = anim->GetTarget(0.0f);
    mCamera.SetPosition(mCameraPos + offset);
    mCamera.SetTarget(mCameraTarget + offset);
    mCamera.SetAngleOfView(mCamAng);
    mCamera.CalcMatrix();
    atn::RenderManager::Order()->SetCamera(mCamera);
    mFirstCamera = mCamera;
    atn::RenderManager::Order()->EnableReflectionCamera();
    atn::RenderManager::Order()->SetReflectionCamera(mFirstCamera);
    mDamageEff.mEnabled = 1;
    atn::RenderConfig::Order()->SetDamage(mDamageEff);
    if (mOption.mPage != PAGE_TOP) {
        ChangePage(mOption.mPage);
    } else {
        mPartsGmk->StartPageEffects(mPage);
    }
    mPartsGmk->StartBack(mBackType, mPage);
    mLastVariation = SetConfig::GetInstance()->GetCampVariation();
    RefreshPages();
    atn::PostFxManager::GetInstance()->Reset();
}

void NewCampTask::StartClose() {
    if (mIsClosing == 0) {
        if (GameTask::instance_ != 0) {
            GameTask::instance_->mFadeCaptureLayer = atn::RenderManager::LAYER_2D_OBJECT;
        }
        mIsClosing = 1;
        PlaySystemSe(32);
    } else {
        Close();
        mIsClosing = 0;
        if (GameTask::instance_ != 0) {
            GameTask::instance_->StartFadeCapture(0xFFFFFFFF, 0x00FFFFFF, 0, 0, 10);
        }
    }
    mIsOpen = 0;
}

void NewCampTask::Close() {
    if (GameTask::instance_ != 0) {
        GameTask::instance_->CloseFieldMenu();
    }
    mGameBackup.Apply();
    mPartsTop->Close();
    mPartsStatus->Close();
    mPartsMapSelect->Close();
    mPartsItem->Close();
    mPartsOption->Close();
    mCosEditProtector->Close();
    mPartsGmk->Close();
    mPartsHint->Close();
    mDamageEff.mEnabled = 0;
    atn::RenderConfig::instance_->SetDamage(mDamageEff);
    atn::RenderConfig::MBlur effect = atn::RenderConfig::instance_->GetMotionBlur();
    effect.mEnabled = 0;
    atn::RenderConfig::instance_->SetMotionBlur(effect);
    atn::RenderManager::instance_->mUseReflectionCamera = 0;
    atn::PostFxManager::instance_->Reset();
    if (mPageSound.IsAttachedSound()) {
        mPageSound.Stop(10, 0);
    }
    mIsOpen = 0;
}

void NewCampTask::UpdateCamera() {
    atn::Camera camera(mFirstCamera);
    atn::Vector3 first = mFirstCamera.GetDirection();
    atn::Vector3 direction = mCamera.GetDirection();
    direction = direction + first;
    direction.Normalize();
    direction = direction + first;
    direction.Normalize();
    direction += camera.GetPosition();
    camera.SetTarget(direction);
    camera.CalcMatrix();
    atn::RenderManager::Order()->SetReflectionCamera(camera);

    atn::RenderConfig::MBlur effect = atn::RenderConfig::Order()->GetMotionBlur();
    effect.mEnabled = 0;
    atn::RenderConfig::Order()->SetMotionBlur(effect);

    atn::Vector3 offset = mIsAspect43 != 0 ? mCameraOfsAspect43 : atn::Vector3(0.0f, 0.0f, 0.0f);
    atn::Pad* pad = atn::Pad::GetInstance();
    if (mFreeCamera != 0) {
        mCamera.PadControl(3.0f, 3.0f);
        mCameraPos = mCamera.GetPosition();
        mCameraTarget = mCamera.GetTarget();
    } else {
        if (mIsCameraCurve == 1) {
            mCameraCurveRate = atn::Lerp(mCameraCurveRate, 1.0f, 0.3f);
            mCameraPosOfs = mCameraCurve.GetPosition(mCameraCurveRate);
            mCameraTargetOfs = mCameraCurve.GetPosition(mCameraCurveRate);
        } else {
            mCameraPosOfs = atn::Lerp(mCameraPosOfs, mNextCameraPosOfs, 0.3f);
            mCameraTargetOfs = atn::Lerp(mCameraTargetOfs, mNextCameraTargetOfs, 0.3f);
        }
        if (mIsCameraMove == 0) {
            atn::Vector3 pageOffset =
                mIsAspect43 != 0 && mCurrentParts != 0 ? mCurrentParts->GetCameraOfs43() : atn::constant::VEC3_ZERO;
            pageOffset +=
                mIsAspect43 == 0 && mCurrentParts != 0 ? mCurrentParts->GetCameraOfs169() : atn::constant::VEC3_ZERO;
            mCamera.SetPosition(mCameraPos + mCameraPosOfs + offset + pageOffset);
            mCamera.SetTarget(mCameraTarget + mCameraTargetOfs + offset + pageOffset);
        } else if (mIsCameraMove == 1 && mCameraAnime != 0) {
            mCameraFrame += mCameraStep;
            atn::XSCameraAnimation* anim = mCameraAnime->GetInstance(0);
            mCameraPos = anim->GetPosition(mCameraFrame);
            mCameraTarget = anim->GetTarget(mCameraFrame);
            atn::Vector3 pageOffset =
                mIsAspect43 != 0 && mCurrentParts != 0 ? mCurrentParts->GetCameraOfs43() : atn::constant::VEC3_ZERO;
            atn::Vector3 lastOffset =
                mIsAspect43 != 0 && mLastParts != 0 ? mLastParts->GetCameraOfs43() : atn::constant::VEC3_ZERO;
            pageOffset +=
                mIsAspect43 == 0 && mCurrentParts != 0 ? mCurrentParts->GetCameraOfs169() : atn::constant::VEC3_ZERO;
            lastOffset +=
                mIsAspect43 == 0 && mLastParts != 0 ? mLastParts->GetCameraOfs169() : atn::constant::VEC3_ZERO;
            atn::Vector3 moveOffset = atn::Lerp(lastOffset, pageOffset, mCameraFrame / anim->GetEndFrame());
            mCamera.SetPosition(mCameraPos + mCameraPosOfs + offset + moveOffset);
            mCamera.SetTarget(mCameraTarget + mCameraTargetOfs + offset + moveOffset);
            if (mCameraFrame > anim->GetEndFrame() || mCameraFrame < 0.0f) {
                mIsCameraMove = 0;
            }
            int isMoving = 0;
            if (mCameraStep > 0.0f) {
                if (mCameraFrame < anim->GetEndFrame() - 5.0f) {
                    isMoving = 1;
                }
            } else if (mCameraStep < 0.0f) {
                if (mCameraFrame > 5.0f) {
                    isMoving = 1;
                }
            }
            if (isMoving) {
                atn::RenderConfig::MBlur effect = atn::RenderConfig::Order()->GetMotionBlur();
                effect.mEnabled = 0;
                atn::RenderConfig::Order()->SetMotionBlur(effect);
            }
        }
    }

    if (mPageSound.IsAttachedSound() && IsCameraStopped()) {
        mPageSound.Stop(20, 0);
    }
    mCamera.SetAngleOfView(mCamAng);
    mCamera.CalcMatrix();
    atn::RenderManager::Order()->SetCamera(mCamera);
}

void NewCampTask::ChangePage(int page) {
    int lastPage = mPage;
    int isTop = 0;
    mLastParts = mCurrentParts;
    mPage = page;
    switch (page) {
        case PAGE_TOP:
            isTop = 1;
            mCurrentParts = mPartsTop;
            break;
        case PAGE_STATUS:
            GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_AGILITY);
            mCurrentParts = mPartsStatus;
            break;
        case PAGE_MAP_SELECT:
            GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_MAP_TRAVEL);
            if (TownTask::instance_ != 0) {
                GameTask::instance_->SetGlobalFlagOnce(TUTORIAL_MAP_TRAVEL_ICONS);
            }
            mCurrentParts = mPartsMapSelect;
            break;
        case PAGE_ITEM:
            mCurrentParts = mPartsItem;
            break;
        case PAGE_EQUIP:
            mCurrentParts = mCosEditProtector;
            mCosEditProtector->mIsColorPage = 0;
            break;
        case PAGE_COLOR:
            mCurrentParts = mCosEditProtector;
            mCosEditProtector->mIsColorPage = 1;
            break;
        case PAGE_OPTION:
            mCurrentParts = mPartsOption;
            break;
        case PAGE_HINT:
            mCurrentParts = mPartsHint;
            break;
    }
    mCurrentParts->EnterPage();
    if (mPage != PAGE_OPTION && mPage != PAGE_STATUS) {
        mCurrentParts->SetLayoutVisible(1);
    }
    if (lastPage == PAGE_TOP && mPage != PAGE_TOP) {
        mPageSound = PlaySystemSe(7);
    }
    if (isTop) {
        if (mLastParts != 0) {
            mIsCameraMove = 1;
            mCameraAnime = mLastParts->GetXsca();
            mCameraFrame = mLastParts->GetXsca()->GetInstance(0)->GetEndFrame();
            mCameraStep = -mCameraSpeed;
        } else {
            mIsCameraMove = 0;
            mCameraPos = mPartsStatus->GetXsca()->GetInstance(0)->GetPosition(0.0f);
            mCameraTarget = mPartsStatus->GetXsca()->GetInstance(0)->GetTarget(0.0f);
        }
    } else {
        mIsCameraMove = 1;
        mCameraAnime = mCurrentParts->GetXsca();
        mCameraFrame = 0.0f;
        mCameraStep = mCameraSpeed;
    }
    if (mIsOpen != 0) {
        mPartsGmk->StartPageEffects(mPage);
    }
    mIsLastPartsHidden = 0;
}

void NewCampTask::MapBackup::Save() {
    mScene = *atn::RenderManager::Order()->GetMainScene();
    mCamera = atn::RenderManager::Order()->GetCamera();
    mShadow = atn::RenderConfig::Order()->GetShadowParams();
    mClearColor = atn::RenderConfig::Order()->GetClearColor();
    mBloom = atn::RenderConfig::Order()->GetBloom();
    mDof = atn::RenderConfig::Order()->GetDof();
    mColorMatrix = atn::RenderConfig::Order()->GetColorMatrix();
    mGamma = atn::RenderConfig::Order()->GetGamma();
}

void NewCampTask::MapBackup::Apply() {
    *atn::RenderManager::instance_->GetMainScene() = mScene;
    atn::RenderManager::instance_->SetCamera(mCamera);
    atn::RenderConfig::instance_->SetClearColor(mClearColor);
    atn::RenderConfig::instance_->SetDof(mDof);
    atn::RenderConfig::instance_->SetBloom(mBloom);
    atn::RenderConfig::instance_->SetShadowParams(mShadow);
    atn::RenderConfig::instance_->SetColorMatrix(mColorMatrix);
    atn::RenderConfig::instance_->SetGamma(mGamma);
}

void NewCampTask::ResetPage() {
    mIsCameraMove = 0;
    mCameraPos = atn::Vector3(40.0f, 0.0f, 210.0f);
    mCameraTarget = atn::Vector3(40.0f, 0.0f, -20.0f);
    mCamAng = atn::math::DegreeToRadian(55.0f);
    mCameraFrame = 0.0f;
    mCameraStep = mCameraSpeed;
    mFreeCamera = 0;
    mDispLocId = 0;
    mCurrentParts = 0;
    mCameraPosOfs = atn::constant::VEC3_ZERO;
    mCameraTargetOfs = atn::constant::VEC3_ZERO;
    mNextCameraPosOfs = atn::constant::VEC3_ZERO;
    mNextCameraTargetOfs = atn::constant::VEC3_ZERO;
    atn::Vector3 offset = mIsAspect43 != 0 ? mCameraOfsAspect43 : atn::Vector3(0.0f, 0.0f, 0.0f);
    mCamera.SetPosition(mCameraPos + offset);
    mCamera.SetTarget(mCameraTarget + offset);
    mCamera.SetAngleOfView(mCamAng);
    ChangePage(PAGE_TOP);
}

void NewCampTask::SetCameraOfs(atn::Vector3 posOfs, atn::Vector3 targetOfs) {
    mIsCameraCurve = 0;
    mCameraCurve.Clear();
    mNextCameraPosOfs = posOfs;
    mNextCameraTargetOfs = targetOfs;
}

const NewCampTask::MemberParam& NewCampTask::GetMemberByType(int playerType) const {
    for (unsigned int i = 0; i < mMembers.size(); i++) {
        if (playerType == mMembers[i].mPlayerType) {
            return mMembers[i];
        }
    }
    return sNoMember;
}

void NewCampTask::ParseCampConfig() {
    atn::Csv csv;
    mDamageEff = atn::RenderConfig::instance_->GetDamage();
    csv.SetData(mCampConfigFile.GetBuffer(), mCampConfigFile.GetSize());
    do {
        const char* cell = csv.GetNextCell();
        if (strcmp(cell, "angle") == 0) {
            mDamageEff.mAngle = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "color") == 0) {
            mDamageEff.mColor.r = atn::atof(csv.GetNextCell());
            mDamageEff.mColor.g = atn::atof(csv.GetNextCell());
            mDamageEff.mColor.b = atn::atof(csv.GetNextCell());
            mDamageEff.mColor.a = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "scale") == 0) {
            mDamageEff.mScale = atn::atof(csv.GetNextCell());
        } else if (strcmp(cell, "zoom") == 0) {
            mDamageEff.mZoom = atn::atof(csv.GetNextCell());
        }
    } while (csv.NextLine());
    mCampConfigFile.Release();
}

void NewCampTask::ParseCampFontConf() {
    atn::Csv csv;
    csv.SetData(mCampFontConfFile.GetBuffer(), mCampFontConfFile.GetSize());
    CampFontConf conf;
    do {
        const char* cell = csv.GetNextCell();
        if (*cell != '\0' && *cell != ';') {
            strcpy(conf.mName, cell);
            conf.mTypeId = atn::atoi(csv.GetNextCell());
            conf.mBase.mA = atn::atoi(csv.GetNextCell());
            conf.mBase.mR = atn::atoi(csv.GetNextCell());
            conf.mBase.mG = atn::atoi(csv.GetNextCell());
            conf.mBase.mB = atn::atoi(csv.GetNextCell());
            conf.mBaseSdw.mA = atn::atoi(csv.GetNextCell());
            conf.mBaseSdw.mR = atn::atoi(csv.GetNextCell());
            conf.mBaseSdw.mG = atn::atoi(csv.GetNextCell());
            conf.mBaseSdw.mB = atn::atoi(csv.GetNextCell());
            conf.mAfter.mA = atn::atoi(csv.GetNextCell());
            conf.mAfter.mR = atn::atoi(csv.GetNextCell());
            conf.mAfter.mG = atn::atoi(csv.GetNextCell());
            conf.mAfter.mB = atn::atoi(csv.GetNextCell());
            conf.mAfterSdw.mA = atn::atoi(csv.GetNextCell());
            conf.mAfterSdw.mR = atn::atoi(csv.GetNextCell());
            conf.mAfterSdw.mG = atn::atoi(csv.GetNextCell());
            conf.mAfterSdw.mB = atn::atoi(csv.GetNextCell());
            sFontConfs.push_back(conf);
        }
    } while (csv.NextLine());
    mCampFontConfFile.Release();
}

void NewCampTask::StartFadeOut(int frame) {
    mFadeColor->mTime = 0;
    mFadeColor->mStart = 0;
    mFadeColor->mDuration = frame;
    mFadeColor->SetHold(999999);
    mFadeColor->mColorStart = 0;
    mFadeColor->mColorEnd = 0xFF000000;
    mFadeColor->mDepth = -100000.0f;
    mFadeColor->mActive = 1;
    mIsFadeOut = 1;
}

void NewCampTask::StartFadeIn(int frame) {
    mFadeColor->mTime = 0;
    mFadeColor->mStart = 0;
    mFadeColor->mDuration = frame;
    mFadeColor->SetHold(0);
    mFadeColor->mColorStart = 0xFF000000;
    mFadeColor->mColorEnd = 0;
    mFadeColor->mDepth = -100000.0f;
    mFadeColor->mActive = 1;
    mIsFadeOut = 0;
}

// The variation had materials of its own: the disc has material/camp_variation01.material, which the code never names.
// It has the materials of the boards of the menu (ui_board_mat01 and others) in black instead of gray. Where the sets
// were kept is unknown.
void NewCampTask::ResetModelMaterialSet(int variation, atn::ModelBase* model) {
    if (model == 0) {
        return;
    }
    if (variation < 0 || 3 <= variation) {
        return;
    }
    model->SetCurrentMaterialSet(0);
}

void NewCampTask::RefreshPages() {
    mBackType = 0;
    mLastBackType = 0;
    mPartsGmk->StartBack(mBackType, mPage);
    mPartsTop->ResetMaterialSet();
    mPartsStatus->ResetMaterialSet();
    mPartsMapSelect->ResetMaterialSet();
    mPartsItem->ResetMaterialSet();
    mPartsOption->ResetMaterialSet();
    mCosEditProtector->ResetMaterialSet();
    mPartsHint->ResetMaterialSet();
    mPartsTop->ResetFrameOn();
    mPartsStatus->ResetFrameOn();
    mPartsMapSelect->ResetFrameOn();
    mPartsItem->ResetFrameOn();
    mPartsOption->ResetFrameOn();
    mCosEditProtector->ResetFrameOn();
    mPartsHint->ResetFrameOn();
    atn::Scene& scene = mMap->GetCurrentArea()->mAreas[0]->mScene;
    atn::FogSettings& fog = scene.GetFog();
    // The fog of ui_campmenu.map. Setting it again makes sense only if a variation had another color.
    fog.mColor = atn::Color(174.0f / 255.0f, 185.0f / 255.0f, 196.0f / 255.0f, 1.0f);
    scene.GetFog() = fog;
}
