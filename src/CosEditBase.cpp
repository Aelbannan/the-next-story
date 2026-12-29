#include "CosEditBase.h"

#include <stdio.h>
#include <string.h>

#include "BattleTask.h"
#include "CampCommon.h"
#include "ChaseManager.h"
#include "CostumeEditChara.h"
#include "EnemyManager.h"
#include "Inventory.h"
#include "NpcManager.h"
#include "PlayerManager.h"
#include "Protector.h"
#include "atn/D2A_Task.h"
#include "atn/D2A_TaskInstance.h"
#include "atn/D3Anime.h"
#include "atn/D3AnimeInstance.h"
#include "atn/GraphicsDevice.h"
#include "atn/Loader.h"
#include "atn/MindowsFolder.h"
#include "atn/Pad.h"
#include "atn/RenderConfig.h"
#include "db/CharaParam.h"
#include "db/EquipParam.h"

static const atn::Vector3 sCharaScale(17.0f, 17.0f, 17.0f);   // scale of a character
static const atn::Vector3 sCharaPosition(1200.0f, -280.0f, -420.0f);
static const atn::Vector3 sCharaUpperOfs(-110.0f, -60.0f, 150.0f);
static const atn::Vector3 sCharaLowerOfs(-110.0f, 65.0f, 150.0f);
static const atn::Vector3 sCharaZoomOfs(-85.0f, 0.0f, 0.0f);
// Places of the characters: the one before, the current one and the next one.
static const atn::Vector3 sPreviousPosition = sCharaPosition + atn::Vector3(-700.0f, 0.0f, 100.0f);
static const atn::Vector3 sCurrentPosition = sCharaPosition;
static const atn::Vector3 sNextPosition = sCharaPosition + atn::Vector3(700.0f, 0.0f, 100.0f);

// Removed by the linker. Reconstructed from the empty text at 0x8073BCF0, which stands in front of those of the
// constructor, and from the other pages, which have this function at the same place; the name and body are not proven.
CosEditBase* CosEditBase::SetTask(NewCampTask* parent) {
    if (parent == 0) {
        return 0;
    }
    return new (MEMORY_TAG_1, "", "", 0) CosEditBase(parent);
}

// 0x801CCE50
CosEditBase::CosEditBase(NewCampTask* parent)
    : NewCampPartsBase(parent), mCurrentChara(0), mNextChara(0), mPreviousChara(0), mRotationGoal(0.0f),
      mRotation(0.0f), mCloseMotion(0), mOpenMotion(0), mIsShowWait(0), mMoveDirection(0), mArrow(0.0f),
      mIsMemberLocked(0),
      mMemberIndex(0), mMember(0), mIsColorPage(0), mSlot(0), mBoardKind(0), mLastBoardKind(0), mIsBoardMove(0),
      mUnk1F4(0), mAspect(atn::GraphicsDevice::instance_->GetAspect()), mUnk418(0.69813168f), mUnk41C(1),
      mUnk424(0.23f), mUnk430(-90.0f, 210.0f, 450.0f), mUnk43C(-90.0f, 210.0f, 400.0f),
      mUnk448(-110.0f, 190.0f, 450.0f), mUnk454(-110.0f, 190.0f, 350.0f), mUnk46C(0.0f, 0.0f, 0.0f), mLoadSound(-1),
      mShowState(SHOW_ON), mShowWaitFrame(0.0f), mUnkAA4(0.4f), mCharaUpperOfs(sCharaUpperOfs),
      mCharaLowerOfs(sCharaLowerOfs), mCharaZoomOfs(sCharaZoomOfs) {
    mLoadings.clear();
    mLoadWaitFrame = 0;
    mUnkA90 = 0;
    mUnkA94 = 0;
    mColorColumn = 0;
    mColorRow = 0;
    mEffectColumn = 0;
    mEffectRow = 0;
    for (int i = 0; i < 13; i++) {
        mBoards[0].mLines[i] = atn::D3AnimeInstance::SetTask(this, "data/d2anime/equip_list.d2a", 1);
        mBoards[0].mLines[i]->SetTaskPause(1);
        mBoards[1].mLines[i] = atn::D3AnimeInstance::SetTask(this, "data/d2anime/equip_color_list.d2a", 1);
        mBoards[1].mLines[i]->SetTaskPause(1);
        mBoards[2].mLines[i] = atn::D3AnimeInstance::SetTask(this, "data/d2anime/equip_parts_list.d2a", 1);
        mBoards[2].mLines[i]->SetTaskPause(1);
    }
    mBoards[0].mBase = atn::D3Anime::SetTask(this, "data/d2anime/equip_list_base.d2a", 1);
    mBoards[0].mBase->SetTaskPause(1);
    mBoards[1].mBase = atn::D3Anime::SetTask(this, "data/d2anime/equip_color_list_base.d2a", 1);
    mBoards[1].mBase->SetTaskPause(1);
    mBoards[2].mBase = atn::D3Anime::SetTask(this, "data/d2anime/equip_parts_list_base.d2a", 1);
    mBoards[2].mBase->SetTaskPause(1);
    for (int i = 0; i < 3; i++) {
        mBoards[i].mScrollBar = atn::D3AnimeInstance::SetTask(this, "scroll_bar.d2a", 1);
        mBoards[i].mScrollBar->SetTaskPause(1);
    }
    mBoards[0].mLineNum = 10;
    mBoards[1].mLineNum = 10;
}

// 0x801CD184
CosEditBase::~CosEditBase() {}

// Inlined in CosEditBase::Execute; the name is descriptive.
inline void CosEditBase::ShowCharas() {
    if (mIsShowWait != 0 && (mCurrentChara == 0 || mCurrentChara->IsQueriedTask()) &&
        (mNextChara == 0 || mNextChara->IsQueriedTask()) && (mPreviousChara == 0 || mPreviousChara->IsQueriedTask())) {
        if (mCurrentChara != 0) {
            mCurrentChara->Show(atn::Vector3(0.0f, mRotationGoal, 0.0f), sCharaScale);
        }
        if (mNextChara != 0) {
            mNextChara->Show(atn::Vector3(0.0f, mRotationGoal, 0.0f), sCharaScale);
        }
        if (mPreviousChara != 0) {
            mPreviousChara->Show(atn::Vector3(0.0f, mRotationGoal, 0.0f), sCharaScale);
        }
        mIsShowWait = 0;
    }
}

// 0x801CD210
void CosEditBase::Execute() {
    SetupLayouts();
    if (mLoadings.size() != 0) {
        atn::Loader::sInstance->SetNowLoading(0);
        mLoadWaitFrame = 3;
        int isLoading = 0;
        for (unsigned int i = 0; i < mLoadings.size(); i++) {
            if (mLoadings[i].mType == LoadingItem::TYPE_ARMOR) {
                if (mLoadings[i].mProtector->IsLoading()) {
                    isLoading = 1;
                    break;
                }
            } else if (mLoadings[i].mType == LoadingItem::TYPE_WEAPON) {
                if (mLoadings[i].mChara->IsLoadingArms()) {
                    isLoading = 1;
                    break;
                }
            }
        }
        if (!isLoading) {
            for (unsigned int i = 0; i < mLoadings.size(); i++) {
                if (mLoadings[i].mType == LoadingItem::TYPE_ARMOR) {
                    mLoadings[i].mProtector->CreateMatrixMap();
                    mLoadings[i].mChara->SetProtector(mLoadings[i].mProtector->mKind, mLoadings[i].mProtector);
                    mLoadings[i].mProtector->RestoreParts();
                    if (BattleTask::instance_ != 0) {
                        mLoadings[i].mChara->GetStatus()->ClearBuffSP();
                        BattleTask::instance_->CalcWeaponPassiveSp(mLoadings[i].mChara);
                    }
                    mLoadings[i].mChara->GetStatus()->CalcBaseParam();
                    if (mLoadings[i].mChara->mArmsNo < 0 &&
                        (ChaseManager::sInstance == 0 ||
                         ChaseManager::sInstance->GetState() == ChaseManager::STATE_STOPPED)) {
                        mLoadings[i].mChara->GetStatus()->ResetHpMp();
                    }
                }
            }
            mLoadings.clear();
            if (mShowState == SHOW_OFF) {
                mShowState = SHOW_WAIT;
                mShowWaitFrame = 15.0f;
            }
            atn::Loader::sInstance->HideLoading();
            if (mLoadSound >= 0) {
                PlaySystemSe(mLoadSound);
                mLoadSound = -1;
            }
        }
    } else {
        mLoadWaitFrame--;
        if (mLoadWaitFrame < 0) {
            mLoadWaitFrame = 0;
        }
    }

    int isShown = mShowState == SHOW_OFF ? 0 : mShowState != SHOW_WAIT;
    if (!isShown) {
        if (mShowState == SHOW_WAIT) {
            mShowWaitFrame -= 1.0f;
            if (mShowWaitFrame < 0.0f) {
                mShowState = SHOW_ON;
            }
        }
        return;
    }
    ShowCharas();
    UpdateCharas();
}

// 0x801CD5A4
void CosEditBase::SetupLayouts() {
    if (!mNeedsSetup) {
        return;
    }
    int isLoaded = 1;
    for (int i = 0; i < mPartNum; i++) {
        if (mParts[i].mAnime != 0 && mParts[i].mAnime->IsLoading()) {
            isLoaded = 0;
            break;
        }
    }
    if (isLoaded) {
        ResetFrameOn();
        mNeedsSetup = false;
    }
}

// 0x801CD644
void CosEditBase::VFunc24() {}

// 0x801CD648
void CosEditBase::UpdateCharas() {
    if (mArrow > 0.0f) {
        mArrow = mArrow - 0.1f > 0.0f ? mArrow - 0.1f : 0.0f;
    } else if (mArrow < 0.0f) {
        mArrow = mArrow + 0.1f < 0.0f ? mArrow + 0.1f : 0.0f;
    }

    atn::RenderConfig::MBlur blur = atn::RenderConfig::instance_->GetMotionBlur();
    blur.mEnabled = 0;
    if (mMoveDirection != 0) {
        blur.mEnabled = 1;
        mRotationGoal = 0.0f;
        mRotation = 0.0f;
        int isReady = 1;
        if (mCurrentChara != 0 && !mCurrentChara->IsAtTarget()) {
            isReady = 0;
        }
        if (mNextChara != 0 && !mNextChara->IsAtTarget()) {
            isReady = 0;
        }
        if (mPreviousChara != 0 && !mPreviousChara->IsAtTarget()) {
            isReady = 0;
        }
        if (isReady) {
            CreateCharas(mMember);
            blur.mEnabled = 0;
            mMoveDirection = 0;
        }
        if (mCurrentChara != 0) {
            mCurrentChara->mVisible = 1;
        }
        if (mNextChara != 0) {
            mNextChara->mVisible = 1;
        }
        if (mPreviousChara != 0) {
            mPreviousChara->mVisible = 1;
        }
    } else {
        if (mCurrentChara != 0) {
            if (IsActivePage() && mCampTask->mCameraFrame >= 25.0f) {
                mCurrentChara->mVisible = 1;
            } else {
                mCurrentChara->mVisible = 0;
            }
        }
        if (mNextChara != 0) {
            mNextChara->mVisible = 0;
        }
        if (mPreviousChara != 0) {
            mPreviousChara->mVisible = 0;
        }
    }
    atn::RenderConfig::instance_->SetMotionBlur(blur);

    if (mCurrentChara == 0) {
        return;
    }
    if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_Z)) {
        mRotationGoal -= 1.57079637f;
        if (mRotationGoal <= -6.28318548f) {
            mRotationGoal += 6.28318548f;
            mRotation += 6.28318548f;
        }
    }
    atn::Vector3 rotation(0.0f, mRotation + 0.2f * (mRotationGoal - mRotation), 0.0f);
    mRotation = rotation.y;
    mCurrentChara->SetRotation(rotation);
    mCurrentChara->SetOffsetTarget(mCharaOfs);
    if (mNextChara != 0) {
        mNextChara->SetRotation(rotation);
        mNextChara->SetOffsetTarget(mCharaOfs);
    }
    if (mPreviousChara != 0) {
        mPreviousChara->SetRotation(rotation);
        mPreviousChara->SetOffsetTarget(mCharaOfs);
    }
}

// 0x801CDA00
void CosEditBase::SetListPositions(ListLayout* list) {
    if (list->mBase != 0) {
        list->mBase->SetVisible(0);
    }
    if (list->mScrollBar != 0) {
        list->mScrollBar->SetVisible(0);
    }
    for (int i = 0; i < 13; i++) {
        if (list->mLines[i] != 0) {
            list->mLines[i]->SetVisible(0);
        }
    }
    if (list != 0 && list->mPart >= 0 && list->mMotion >= 0) {
        LayoutPart* part = &mParts[list->mPart];
        atn::D3Anime* base = list->mBase;
        if (base != 0 && base->GetModel() != 0) {
            char name[0x40];
            atn::D2ARect rect;
            atn::D3AnimeInstance* scrollBar = list->mScrollBar;
            base->SetVisible(1);
            PlaceAnime(part, base, atn::Vector3(0.0f, 0.0f, 0.0f), atn::Vector3(1.0f, 1.0f, 1.0f), "reference");
            if (scrollBar != 0) {
                scrollBar->SetVisible(1);
                PlaceAnime(part, scrollBar, atn::Vector3(0.0f, 0.0f, 0.0f), atn::Vector3(1.0f, 1.0f, 1.0f),
                           "reference");
                if (scrollBar->GetModel() != 0) {
                    sprintf(name, "scroll_point");
                    rect = base->GetModel()->GetRect(name);
                    scrollBar->GetModel()->SetVariableRect("basePos", rect);
                }
            }
            for (int i = 0; i < 13; i++) {
                if (i < list->mLineNum) {
                    atn::D3AnimeInstance* item = list->mLines[i];
                    item->SetVisible(1);
                    PlaceAnime(part, item, atn::Vector3(0.0f, 0.0f, 0.0f), atn::Vector3(1.0f, 1.0f, 1.0f), "reference");
                    if (item->GetModel() != 0) {
                        sprintf(name, "camp_list%d", i + 1);
                        rect = base->GetModel()->GetRect(name);
                        item->GetModel()->SetVariableRect("base_point", rect);
                    }
                }
            }
        }
    }
}

// 0x801CDD2C
void CosEditBase::Draw() {
    DrawContents();
    for (int i = 0; i < 3; i++) {
        SetListPositions(&mBoards[i]);
    }
}

// 0x801CDD98
void CosEditBase::DrawContents() {}

// 0x801CDD9C
NewCampTask::MemberParam* CosEditBase::GetNextMember(int move) {
    if (mCurrentChara == 0) {
        return 0;
    }
    int memberNum;
    if (mIsColorPage == 0) {
        memberNum = mCampTask->mMembers.size();
    } else {
        memberNum = mCampTask->mActiveMembers.size();
    }
    int index = mMemberIndex + move;
    if (index < 0) {
        index = memberNum - 1;
    }
    if (index >= memberNum) {
        index = 0;
    }
    NewCampTask::MemberParam* member;
    if (mIsColorPage == 0) {
        member = &mCampTask->GetMember(index);
    } else {
        member = &mCampTask->mActiveMembers[index];
    }
    return member;
}

// 0x801CDE14
void CosEditBase::ChangeMember(NewCampTask::MemberParam* member, int move) {
    if (mCurrentChara == 0) {
        return;
    }
    mMember = member;
    if (move > 0) {
        if (mNextChara != 0 && mNextChara->GetPlayerType() == member->mPlayerType) {
            mCurrentChara->StartWalk(sCurrentPosition, sPreviousPosition);
            mNextChara->StartWalk(sNextPosition, sCurrentPosition);
        } else if (mPreviousChara != 0 && mPreviousChara->GetPlayerType() == member->mPlayerType) {
            CostumeEditChara* next = mNextChara;
            mNextChara = mPreviousChara;
            mPreviousChara = next;
            mCurrentChara->StartWalk(sCurrentPosition, sPreviousPosition);
            mNextChara->StartWalk(sNextPosition, sCurrentPosition);
        }
        mMoveDirection = 1;
        mArrow = 1.0f;
        RefreshPage();
    } else {
        if (mNextChara != 0 && mNextChara->GetPlayerType() == member->mPlayerType) {
            CostumeEditChara* next = mNextChara;
            mNextChara = mPreviousChara;
            mPreviousChara = next;
            mCurrentChara->StartWalk(sCurrentPosition, sNextPosition);
            mPreviousChara->StartWalk(sPreviousPosition, sCurrentPosition);
        } else if (mPreviousChara != 0 && mPreviousChara->GetPlayerType() == member->mPlayerType) {
            mCurrentChara->StartWalk(sCurrentPosition, sNextPosition);
            mPreviousChara->StartWalk(sPreviousPosition, sCurrentPosition);
        }
        mMoveDirection = -1;
        mArrow = -1.0f;
        RefreshPage();
    }

    int num = mIsColorPage == 0 ? mCampTask->mMembers.size() : mCampTask->mActiveMembers.size();
    mMemberIndex += mMoveDirection;
    if (mMemberIndex < 0) {
        mMemberIndex = num - 1;
    }
    if (mMemberIndex >= num) {
        mMemberIndex = 0;
    }
}

// 0x801CE144
void CosEditBase::RefreshPage() {}

// 0x801CE148
void CosEditBase::CreateCharas(NewCampTask::MemberParam* member) {
    if (mLoadings.size() != 0) {
        for (unsigned int i = 0; i < mLoadings.size(); i++) {
            if (mLoadings[i].mProtector != 0) {
                delete mLoadings[i].mProtector;
            }
        }
        mLoadings.clear();
        mLoadWaitFrame = 0;
    }

    if (GetCurrentChara() == 0) {
        mCurrentChara = CostumeEditChara::SetTask(this, member->mChara, member->mPlayerType);
        GetCurrentChara()->SetTaskPause(1);
        GetCurrentChara()->SetPosition(sCurrentPosition);
        GetCurrentChara()->mVisible = 0;
        NewCampTask::MemberParam* next = GetNextMember(1);
        NewCampTask::MemberParam* previous = GetNextMember(-1);
        if (previous != member) {
            mPreviousChara = CostumeEditChara::SetTask(this, previous->mChara, previous->mPlayerType);
            mPreviousChara->SetTaskPause(1);
            mPreviousChara->SetPosition(sPreviousPosition);
            mPreviousChara->mVisible = 0;
        }
        if (next != member && previous != next) {
            mNextChara = CostumeEditChara::SetTask(this, next->mChara, next->mPlayerType);
            mNextChara->SetTaskPause(1);
            mNextChara->SetPosition(sNextPosition);
            mNextChara->mVisible = 0;
        }
    } else if (mNextChara != 0 && mNextChara->GetPlayerType() == member->mPlayerType) {
        if (mPreviousChara != 0) {
            mPreviousChara->End();
            mPreviousChara->DeleteTask();
            mPreviousChara = 0;
        }
        mPreviousChara = GetCurrentChara();
        mCurrentChara = mNextChara;
        NewCampTask::MemberParam* next = GetNextMember(1);
        if (next == 0) {
            next = &mCampTask->mActiveMembers[0];
        }
        if (next->mPlayerType == mPreviousChara->GetPlayerType()) {
            mNextChara = 0;
        } else {
            mNextChara = CostumeEditChara::SetTask(this, next->mChara, next->mPlayerType);
            mNextChara->SetTaskPause(1);
            mNextChara->SetMovePosition(sNextPosition);
            mNextChara->SetMoveTarget(sNextPosition);
        }
        RefreshPage();
    } else if (mPreviousChara != 0 && mPreviousChara->GetPlayerType() == member->mPlayerType) {
        if (mNextChara != 0) {
            mNextChara->End();
            mNextChara->DeleteTask();
            mNextChara = 0;
        }
        mNextChara = GetCurrentChara();
        mCurrentChara = mPreviousChara;
        NewCampTask::MemberParam* previous = GetNextMember(-1);
        if (previous->mPlayerType == mNextChara->GetPlayerType()) {
            mPreviousChara = 0;
        } else {
            mPreviousChara = CostumeEditChara::SetTask(this, previous->mChara, previous->mPlayerType);
            mPreviousChara->SetTaskPause(1);
            mPreviousChara->SetMovePosition(sPreviousPosition);
            mPreviousChara->SetMoveTarget(sPreviousPosition);
        }
        RefreshPage();
    }
    mIsShowWait = 1;
}

// 0x801CE4CC
int CosEditBase::IsLoadingEquip() {
    if (mCurrentChara != 0 && mCurrentChara->mChara != 0 && mCurrentChara->mChara->IsLoadingArms()) {
        return 1;
    }
    return 0;
}

// 0x801CE518
void CosEditBase::DeleteCharas() {
    mMoveDirection = 0;
    if (mCurrentChara != 0) {
        mCurrentChara->End();
        mCurrentChara->DeleteTask();
        mCurrentChara = 0;
    }
    if (mNextChara != 0) {
        mNextChara->End();
        mNextChara->DeleteTask();
        mNextChara = 0;
    }
    if (mPreviousChara != 0) {
        mPreviousChara->End();
        mPreviousChara->DeleteTask();
        mPreviousChara = 0;
    }
}

// 0x801CE5B0
void CosEditBase::ChangeBoardKind(int kind, int isMove) {
    if (kind == mBoardKind) {
        return;
    }
    SetBoard(mSlot, kind);
    if (mCloseMotion != 0) {
        mCloseMotion->mFrame = 0.0f;
    }
    if (mOpenMotion != 0) {
        mOpenMotion->mFrame = 0.0f;
    }
    mIsBoardMove = isMove;
}

// 0x801CE634
void CosEditBase::SetBoard(int slot, int boardKind) {
    mLastBoardKind = mBoardKind;
    mSlot = slot;
    mBoardKind = boardKind;
}

// 0x801CE648
Protector* CosEditBase::GetEditProtector(int category) {
    if (GetEditChara() == 0 || GetEditChara()->mChara == 0) {
        return 0;
    }
    return GetEditChara()->mChara->GetProtector(category);
}

// 0x801CE7E8
db::CostumeEditInfo* CosEditBase::GetEditInfo(int category) {
    return GetEditChara()->mChara->GetProtector(category)->mEditInfo.get();
}

// 0x801CE87C
CostumeEditParam* CosEditBase::GetEditParam(int category) {
    if (GetEditChara() == 0 || GetEditChara()->mChara == 0) {
        return 0;
    }
    int playerType = db::GetPlayerTypeFromCharaId(GetEditChara()->mChara->GetCharaId());
    return Inventory::instance_->GetProtectorEditParam(category + playerType * 4);
}

// 0x801CEA50
void CosEditBase::DressProtector(int playerType, CharaTask* chara, int category, int isColorChange, int hide,
                                 int loadSound) {
    if (chara == 0) {
        return;
    }
    Protector* protector = chara->GetProtector(category);
    DressProtector(playerType, chara, category, protector->mNumber, protector->mSlot, isColorChange, hide, loadSound);
}

// 0x801CEA98
void CosEditBase::DressProtector(int playerType, CharaTask* chara, int category, int number, int slot,
                                 int isColorChange, int hide, int loadSound) {
    slot = category + playerType * 4;  // the caller's number is not used
    if (isColorChange != 0) {
        if (mColorIndex < 0 && mColorSet >= 0) {
            Inventory* inventory = Inventory::instance_;
            CostumeEditParamEx& colors = inventory->mColors[playerType];
            if (mIsDefaultSet != 0) {
                colors = inventory->mDefaultColors[mColorSet];
            } else {
                colors = inventory->mSavedColors[mColorSet];
            }
        } else {
            // mColorIndex is negative here if mColorSet is negative too: that writes in front of the array.
            Inventory::instance_->mColors[playerType].mColorNos[mColorIndex] = mColor;
        }
    }
    Inventory::instance_->GetPlayerStatusInfo(playerType).SetHiddenArmor(category, hide);
    if (isColorChange != 0 && hide != 0) {
        return;
    }

    if (chara != 0) {
        chara->GetStatus()->SetHiddenArmor(category, hide);
        CostumeEditParam* param = Inventory::instance_->GetProtectorEditParam(slot);
        Protector* protector =
            new (MEMORY_TAG_6, "", "", 0) Protector(category, number, slot, chara, param, 0, hide, 1, 0);
        LoadingItem item = {LoadingItem::TYPE_ARMOR, protector, chara};
        mLoadings.push_back(item);
        mUnkA90 = 0;
    }
    mLoadSound = loadSound;

    std::string name;
    switch (playerType) {
        case db::PLAYER_TYPE_ELZA:
            name = "pc101_\0";
            break;
        case db::PLAYER_TYPE_KANAN:
            name = "pc107_\0";
            break;
        case db::PLAYER_TYPE_QUARK:
            name = "pc102_\0";
            break;
        case db::PLAYER_TYPE_SEIREN:
            name = "pc103_\0";
            break;
        case db::PLAYER_TYPE_YURIS:
            name = "pc104_\0";
            break;
        case db::PLAYER_TYPE_MANAMIA:
            name = "pc106_\0";
            break;
        case db::PLAYER_TYPE_JACKAL:
            name = "pc105_\0";
            break;
    }
    for (PlayerTask* task = PlayerManager::instance_->GetCharaTop(); task != 0; task = task->GetNext()) {
        if (playerType == db::PLAYER_TYPE_KANAN && db::GetPlayerTypeFromCharaId(task->GetCharaId()) < 0) {
            continue;
        }
        if (task->IsQueriedTask() && task != chara && strstr(task->GetModel()->GetName(), name.c_str()) != 0) {
            CostumeEditParam* param = Inventory::instance_->GetProtectorEditParam(slot);
            Protector* protector =
                new (MEMORY_TAG_6, "", "", 0) Protector(category, number, slot, task, param, 0, hide, 1, 0);
            LoadingItem item = {LoadingItem::TYPE_ARMOR, protector, task};
            mLoadings.push_back(item);
        }
    }
    for (NpcTask* task = NpcManager::instance_->GetCharaTop(); task != 0; task = task->GetNext()) {
        if (playerType == db::PLAYER_TYPE_KANAN && db::GetPlayerTypeFromCharaId(task->GetCharaId()) < 0) {
            continue;
        }
        if (task->IsQueriedTask() && task != chara && strstr(task->GetModel()->GetName(), name.c_str()) != 0) {
            CostumeEditParam* param = Inventory::instance_->GetProtectorEditParam(slot);
            Protector* protector =
                new (MEMORY_TAG_6, "", "", 0) Protector(category, number, slot, task, param, 0, hide, 1, 0);
            LoadingItem item = {LoadingItem::TYPE_ARMOR, protector, task};
            mLoadings.push_back(item);
        }
    }
    for (EnemyTask* task = EnemyManager::instance_->GetCharaTop(); task != 0; task = task->GetNext()) {
        if (task->IsQueriedTask() && task != chara && strstr(task->GetModel()->GetName(), name.c_str()) != 0) {
            CostumeEditParam* param = Inventory::instance_->GetProtectorEditParam(slot);
            Protector* protector =
                new (MEMORY_TAG_6, "", "", 0) Protector(category, number, slot, task, param, 0, hide, 1, 0);
            LoadingItem item = {LoadingItem::TYPE_ARMOR, protector, task};
            mLoadings.push_back(item);
        }
    }
}

// 0x801CF334
CostumeEditChara* CosEditBase::GetEditChara() {
    if (mMoveDirection != 0) {
        if (mCurrentChara != 0 && mMember->mPlayerType == mCurrentChara->GetPlayerType()) {
            return mCurrentChara;
        }
        if (mNextChara != 0 && mMember->mPlayerType == mNextChara->GetPlayerType()) {
            return mNextChara;
        }
        if (mPreviousChara != 0 && mMember->mPlayerType == mPreviousChara->GetPlayerType()) {
            return mPreviousChara;
        }
    }
    return mCurrentChara;
}

// 0x801CF3C0
int CosEditBase::EquipWeapon(int playerType, CharaTask* chara, WeaponItem* item, int slot, int giveBack,
                             int take) {
    const ArmsParam* weapon = db::GetWeaponByItemId(item->mItemId);
    if (weapon == 0) {
        return 0;
    }
    const ArmsParam* old = GetEquippedWeapon(playerType, slot);
    if (old != 0 && old == weapon) {
        return 0;
    }
    if (giveBack != 0 && old != 0) {
        int id = GetItemIdByWeapon(old);
        if (id > 0) {
            Inventory::instance_->AddItem(id, 1, 1, 0, 0, 0, 0);
        }
    }
    Inventory::instance_->EquipWeaponByPlayerType(slot, weapon->mNumber, -1, playerType);
    if (chara != 0) {
        if (chara->IsPlayer() || chara->IsFriend()) {
            int arms = chara->GetArms();
            chara->RemoveArms(1);
            chara->ReplaceArms(slot, weapon->mCategory, weapon->mNumber);
            if (arms >= 0) {
                chara->ChangeArms(arms, 0, 1);
            } else if (slot == 1) {
                chara->SetSecondArms();
            }
            LoadingItem item;
            item.mType = LoadingItem::TYPE_WEAPON;
            item.mProtector = 0;
            item.mChara = chara;
            mLoadings.push_back(item);
        } else {
            chara->GetStatus()->CalcBaseParam();
        }
    }
    if (take != 0) {
        if (item->mUnappraisedIndex < 0) {
            Inventory::instance_->SubItem(item->mItemId, 1);
        } else {
            Inventory::instance_->RemoveUnappraisedItem(item->mUnappraisedIndex);
        }
    }
    mLoadSound = 14;

    std::string name;
    switch (playerType) {
        case db::PLAYER_TYPE_ELZA:
            name = "pc101_\0";
            break;
        case db::PLAYER_TYPE_KANAN:
            name = "pc107_\0";
            break;
        case db::PLAYER_TYPE_QUARK:
            name = "pc102_\0";
            break;
        case db::PLAYER_TYPE_SEIREN:
            name = "pc103_\0";
            break;
        case db::PLAYER_TYPE_YURIS:
            name = "pc104_\0";
            break;
        case db::PLAYER_TYPE_MANAMIA:
            name = "pc106_\0";
            break;
        case db::PLAYER_TYPE_JACKAL:
            name = "pc105_\0";
            break;
    }
    for (PlayerTask* task = PlayerManager::instance_->GetCharaTop(); task != 0; task = task->GetNext()) {
        if (task->IsQueriedTask() && task != chara && strstr(task->GetModel()->GetName(), name.c_str()) != 0) {
            int arms = task->GetArms();
            task->RemoveArms(1);
            task->ReplaceArms(slot, weapon->mCategory, weapon->mNumber);
            if (arms >= 0) {
                task->ChangeArms(arms, 0, 1);
            }
            LoadingItem item;
            item.mType = LoadingItem::TYPE_WEAPON;
            item.mProtector = 0;
            item.mChara = task;
            mLoadings.push_back(item);
        }
    }
    for (EnemyTask* task = EnemyManager::instance_->GetCharaTop(); task != 0; task = task->GetNext()) {
        if (task->IsQueriedTask() && task != chara && strstr(task->GetModel()->GetName(), name.c_str()) != 0) {
            int arms = task->GetArms();
            task->RemoveArms(1);
            task->ReplaceArms(slot, weapon->mCategory, weapon->mNumber);
            if (arms >= 0) {
                task->ChangeArms(arms, 0, 1);
            }
            LoadingItem item;
            item.mType = LoadingItem::TYPE_WEAPON;
            item.mProtector = 0;
            item.mChara = task;
            mLoadings.push_back(item);
        }
    }
    return 1;
}

// 0x801CFA5C
const ArmsParam* CosEditBase::GetEquippedWeapon(int playerType, int slot) {
    const PlayerEquipInfo& equipment = Inventory::instance_->GetEquipInfo(playerType);
    if (playerType == db::PLAYER_TYPE_ELZA && slot == 1) {
        return GetArmsParam(1, equipment.mWeapon[slot].mNumber);
    }
    return GetArmsParam(0, equipment.mWeapon[slot].mNumber);
}

// 0x801CFAA8
const EquipParam* CosEditBase::GetEquippedArmor(int playerType, int category) {
    return db::GetEquipParam(category, Inventory::instance_->GetEquipInfo(playerType).mArmor[category].mNumber);
}

// 0x801CFACC
void CosEditBase::SetMindows(atn::MindowsFolder* folder) {
    atn::MindowsFolder* sub = folder->AddFolder(mFolderName.c_str());
    sub->AddVector3("OffsetPos", &mOffsetPos, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
    sub->AddVector3("OffsetScl", &mOffsetScl, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
    sub->AddVector3("LocatorScl", &mLocatorScl, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
    sub->AddVector3("BasePos", &mBasePos, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
    sub->AddVector3("CharaUpperOfs", &mCharaUpperOfs, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
    sub->AddVector3("CharaLowerOfs", &mCharaLowerOfs, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
    sub->AddVector3("CharaZoomOfs", &mCharaZoomOfs, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
}
