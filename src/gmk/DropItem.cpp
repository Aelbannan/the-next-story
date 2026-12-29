#include "gmk/DropItem.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "BattleTask.h"
#include "Bullet.h"
#include "Config.h"
#include "EventHookList.h"
#include "GameTask.h"
#include "GameUI.h"
#include "GimmickManager.h"
#include "Inventory.h"
#include "MP/Manager2.h"
#include "MP/ManagerMP.h"
#include "MapTask.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/ColliBase.h"
#include "atn/ColliUtil.h"
#include "atn/Csv.h"
#include "atn/EffectManager.h"
#include "atn/RenderManager.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "db/EquipParam.h"
#include "db/Item.h"
#include "db/Skill.h"
#include "db/TreasureBoxParam.h"

namespace gmk {

// Names of the variables of the layouts. The names here are descriptive.
static const char* const sSeName = "SE_UICOM_008";
static const char* const sPosName = "pos0001(1)";
static const char* const sTextNames[3] = {"arrowName02", "string0006(1)", "string0003(1)"};
static const char* const sColorNames[3] = {"col0001_01", "col0003", "col0006"};

DropItem* DropItem::SetTask(atn::Task* parent, int id, int no) {
    if (parent != 0) {
        return new (MEMORY_TAG_12, "", "", 0) DropItem(parent, id, no);
    }
    return 0;
}

DropItem::DropItem(atn::Task* parent, int id, int no)
    : GimmickCommon(parent, id, no),
      mTreasureTable(0),
      mItemId(0),
      mItemNum(0),
      mItem(0),
      mNameAlpha(0.0f),
      mKindNo(-1),
      mShowName(0),
      mFallToGround(1),
      mNameOffset(0.0f, 12.0f, 0.0f),
      mIsMpWeapon(0),
      mTakeRequest(0),
      mIsTargeted(0),
      mOwnerPlayerId(0xFF),
      mPendingMessage(-1) {
    mState = 0;
    mItemSlot.Create(this);
    mItemSlot.mUnkEC_20 = 0;
    mItemSlot.mAutoShowItem = 0;
    mItemSlot.mSameKindOnly = 1;
    mSlotOk.Add(atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_slot_ok.d2b"));
    mSlotOk.Add(atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/ui_slot_ok_rare.d2b"));
    mSlotOk.SetTaskPause(1);
}

bool DropItem::Query() {
    if (CheckCommonState() == 0 && !mItemSlot.IsLoading() && IsChildTaskAllQueried()) {
        mSlotOk.SetTaskPause(0);
        mSlotOk.FreezeTask();
        mState = 1;
        return true;
    }
    return false;
}

void DropItem::Execute() {
    if (GetCurrentModel() != 0) {
        Update(*GetCurrentModel(), 1);
    }
    switch (mState) {
    case 3:
        mState = 4;
        mPendingMessage = -1;
        break;
    case 4: {
        PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
        if (player == 0 || !player->IsVisible() || player->mTransparent) {
            break;
        }
        int isShown = 0;
        int isNear = 0;
        int isTaken = 0;
        float showRange = 70.0f;
        float nearRange = 40.0f;
        if (GameTask::instance_ != 0 && GameTask::instance_->GetCurrentMap() != 0 &&
            GameTask::instance_->GetCurrentMap()->GetMapType() == MapTask::MAP_TYPE_TOWN) {
            showRange *= 0.5f;
            nearRange /= 1.5f;
        }
        float squareDistance = (mPosition - atn::RenderManager::instance_->GetCamera().GetPosition()).GetSquareLength();
        if (!GameTask::IsEvent() && squareDistance < 150.0f * 150.0f) {
            atn::Vector3 position = player->GetColliCapsule()->GetShape().mStart;
            if (mPosition.y - 15.0f < position.y && position.y < 15.0f + mPosition.y) {
                position.y = mPosition.y;
                float squareDistance = (mPosition - position).GetSquareLength();
                if (squareDistance < showRange * showRange) {
                    isShown = 1;
                }
                if (squareDistance < nearRange * nearRange) {
                    isNear = 1;
                }
                if (mIsMpWeapon != 0) {
                    if (mIsTargeted != 0) {
                        GameUI::IconInfo help(GameUI::IconInfo::ICON_TALK, GameUI::IconInfo::ICON_SUB_EQUIP);
                        help.mReactionIndex = 1;
                        if (GameUI::instance_ != 0) {
                            GameUI::instance_->mButtonRHelp = help;
                        }
                    }
                    if (mTakeRequest != 0) {
                        isTaken = 1;
                    }
                } else if (squareDistance < 7.5f * 7.5f) {
                    isTaken = 1;
                }
            }
        }
        if (BattleTask::instance_ != 0 && mIsMpWeapon == 0) {
            for (int i = 0; i < BattleTask::BULLET_MAX; i++) {
                Bullet& bullet = BattleTask::instance_->mBullet[i];
                if (!bullet.IsUsed() && !bullet.IsEnded()) {
                    continue;
                }
                if (bullet.GetOwner() == 0 || !bullet.GetOwner()->IsPlayer()) {
                    continue;
                }
                if (bullet.GetParam().mSkill != 0 &&
                    (bullet.GetParam().mSkill->mFlags & db::Skill::FLAG_SLIP) == db::Skill::FLAG_SLIP) {
                    continue;
                }
                if (bullet.IsBounced()) {
                    continue;
                }
                if (atn::Abs(bullet.GetVelocity().GetSquareLength()) < FLT_EPSILON) {
                    continue;
                }
                atn::Segment line;
                line.mEnd = bullet.GetPosition() + bullet.GetVelocity();
                line.mStart = bullet.GetPosition() - bullet.GetVelocity();
                atn::Capsule capsule;
                capsule.mRadius = 3.5f;
                capsule.mStart = mPosition + atn::Vector3(0.0f, 3.5f, 0.0f);
                capsule.mEnd = mPosition + atn::Vector3(0.0f, 11.0f, 0.0f);
                if (atn::IsOverlap(line, capsule)) {
                    isTaken = 1;
                }
            }
        }
        mPendingMessage = -1;
        if (isTaken) {
            if (mItemSlot.IsRollingOrPop()) {
                mItemSlot.StopSlot(0);
            }
            if (MP::Manager2::instance_ == 0) {
                mItemSlot.ShowItem();
                GiveItem();
            } else {
                if (mIsMpWeapon != 0) {
                    player->StartOneMotion(MOTION_ID::CH_ITA02, 0, 0, -1.0f, -1.0f);
                    player->GetModel()->SetMotionSpeed(0, 0.4f);
                }
                if (mOwnerPlayerId == 0xFF) {
                    mOwnerPlayerId = gNetManager->GetMyId();
                }
            }
            ScriptParam param(5);
            ScriptTrigger(&param);
            isShown = 0;
            isNear = 0;
        }
        if (squareDistance < 150.0f * 150.0f) {
            if (GameTask::instance_ != 0 && GameTask::instance_->GetState() != GameTask::STATE_PLAY) {
                isShown = 0;
            }
            if (mItemSlot.IsRollingOrPop()) {
                isShown = 0;
            }
            if (isShown) {
                if (mNameAlpha < 1.0f) {
                    mNameAlpha = MIN(1.0f / 15.0f + mNameAlpha, 1.0f);
                }
            } else {
                if (mNameAlpha > 0.0f) {
                    mNameAlpha = MAX(mNameAlpha - 1.0f / 15.0f, 0.0f);
                }
            }
            if (mNameAlpha > 0.8f && (!mItemSlot.mHasSlot || (!mItemSlot.HasItem() && !mItemSlot.IsRollingOrPop())) &&
                (mIsMpWeapon == 0 || MP::Manager2::instance_ == 0)) {
                mItemSlot.mShowRareWaiting = 1;
                mItemSlot.mHideRare = 0;
            } else {
                mItemSlot.mShowRareWaiting = 0;
                if (isTaken) {
                    mItemSlot.mHideRare = 0;
                } else {
                    mItemSlot.mHideRare = 1;
                }
            }
            if (isNear && mItemSlot.HasItem()) {
                mItemSlot.StartSlot();
            }
        } else {
            mItemSlot.mShowRareWaiting = 0;
            mNameAlpha = 0.0f;
            mItemSlot.mHideRare = 1;
        }
        int isVisible = !GameTask::IsEvent() && squareDistance < 400.0f * 400.0f;
        if (isVisible) {
            if (!atn::EffectManager::instance_->GroupCheck(this, 0)) {
                atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_GIMMICK);
                atn::eff::nbEffGroup(this, 0);
                atn::EffectManager::instance_->PlayEfp(mEfp[mKindNo], mPosition, atn::constant::VEC3_ZERO, 1.0f,
                                                       mColor);
                atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
            }
        } else if (atn::EffectManager::instance_->GroupCheck(this, 0)) {
            atn::EffectManager::instance_->GroupClear(this, 0, 0);
        }
        break;
    }
    case 5:
        if (Config::instance_->mDropItemType == 0 || mItemSlot.IsFinished()) {
            EventHookList::GetInstance()->SetEnabled(0);
            ScriptParam param(6);
            ScriptTrigger(&param);
            EventHookList::GetInstance()->SetEnabled(1);
        }
        break;
    case 6:
        if (!atn::EffectManager::instance_->GroupCheck(this, 0)) {
            atn::EffectManager::instance_->GroupClear(this, 0, 0);
            if (mPendingMessage == -1 || MP::Manager2::instance_ == 0) {
                FreezeTask();
            } else {
                mState = 7;
            }
        }
        break;
    case 7: {
        bool isDone = true;
        if (mPendingMessage == -2) {
            if (mOwnerPlayerId == gNetManager->GetMyId()) {
                if (mItem != 0) {
                    mItemSlot.ShowItem();
                }
                GiveItem();
            }
        } else if (mPendingMessage != -1) {
            int state = MP::Manager2::instance_->GetPendingState(mPendingMessage);
            if (state == MP::PendingMessage::WAIT) {
                isDone = false;
            } else if (state == MP::PendingMessage::ANSWERED) {
                int* data = MP::Manager2::instance_->GetPendingData(mPendingMessage);
                if (data != 0 && data[0] == mId && data[1] == mNo) {
                    if (mItem != 0) {
                        mItemSlot.ShowItem();
                    }
                    GiveItem();
                }
            }
        }
        if (isDone == true) {
            mState = 8;
            MP::Manager2::instance_->ReleasePending(mPendingMessage);
        }
        break;
    }
    case 8:
        if (Config::instance_->mDropItemType == 0 || mItemSlot.IsFinished()) {
            FreezeTask();
        }
        break;
    }
    mItemSlot.Update();
    mTakeRequest = 0;
    mIsTargeted = 0;
}

void DropItem::Draw() {
    if (!IsActive() || mItem == 0 || GameTask::instance_ == 0) {
        return;
    }
    if (GimmickManager::instance_ != 0 && GimmickManager::instance_->IsPausedTask() &&
        mItemSlot.GetShowRareWaiting()) {
        mItemSlot.mShowRareWaiting = 0;
        mItemSlot.SetLayouts();
    }
    if (GetCurrentModel() != 0) {
        DrawModel(GetCurrentModel());
    }
    mSlotOk.FreezeTask();
    mSlotOk.SetTimer(10.0f);
    mSlotOk.SetStep(0.0f);
    if (MP::Manager2::instance_ != 0 && !MP::Manager2::instance_->IsPlayRunning()) {
        return;
    }
    if (mNameAlpha > 0.0f) {
        const atn::Camera& camera = GameTask::instance_->GetCamera().mCamera;
        float distance = (mPosition - camera.GetPosition()).GetLength();
        atn::Vector3 position = mPosition + mNameOffset;
        atn::Vector3 rotation(0.0f, camera.GetRotation().y, 0.0f);
        unsigned int color = mColor.ToArgb();
        float scale = 1.0f;
        wchar_t text[64];
        if (mItemSlot.HasItem()) {
            atn::swprintf(text, L"?\0");
            scale *= 1.5f;
        } else if (mItemSlot.IsRollingOrPop()) {
            atn::swprintf(text, L"\0");
        } else {
            Inventory::GetItemMessage(text, mItemId, mItemNum, mShowName);
        }
        atn::Vector3 screen = atn::RenderManager::instance_->GetScreenPosition(position);
        if (0.0f <= screen.z && screen.z <= 1.0f) {
            if (mItemSlot.IsRareDrop() && ((mItemSlot.mHasSlot && (mItemSlot.IsStopped() || mItemSlot.IsFinished())) ||
                                         !mItemSlot.mHasSlot)) {
                mSlotOk[1]->MeltTask();
            } else {
                mSlotOk[0]->MeltTask();
            }
            mSlotOk.SetVariablePos(sPosName, screen.x, 0);
            mSlotOk.SetVariablePos(sPosName, screen.y, 1);
            mSlotOk.SetVariablePos(sPosName, scale, 2);
            mSlotOk.SetVariablePos(sPosName, scale, 3);
            for (unsigned int i = 0; i < 3; i++) {
                if (i == 0) {
                    mSlotOk.SetVariableString(sTextNames[i], text);
                } else {
                    mSlotOk.SetVariableString(sTextNames[i], L"");
                }
            }
            for (unsigned int i = 0; i < 3; i++) {
                mSlotOk.SetVariableColor(sColorNames[i], 255.0f * mNameAlpha, 0);
            }
        }
    }
}

bool DropItem::IsLoadingResource() {
    for (int i = 0; i < KIND_MAX; i++) {
        if (mEfp[i].IsLoading()) {
            return true;
        }
    }
    return mEfpGet.IsLoading() != 0;
}

void DropItem::ParseFile() {
    atn::CsvTab csv(mFile.GetBuffer(), mFile.GetSize());
    atn::EfpFile* file = mEfp;
    do {
        const char* token = csv.GetNextCell();
        if (token[0] == ';') {
            continue;
        }
        if (strcmp(token, "EFP") == 0) {
            file->LoadRequest(csv.GetNextCell());
            file++;
        } else if (strcmp(token, "EFP_GET") == 0) {
            mEfpGet.LoadRequest(csv.GetNextCell());
        }
    } while (csv.NextLine());
}

int DropItem::ScriptTrigger(ScriptParam* param) {
    if (param == 0) {
        return 0;
    }
    switch (param->mState) {
    case 3:
    case 4: {
        int hasItem = 0;
        mColor.Set(1.0f, 1.0f, 1.0f, 1.0f);
        mItem = 0;
        if (param->mIsRemote == 0) {
            if (!GetTreasureBoxItem(
                    &mItemId, &mItemNum, mTreasureTable,
                    Inventory::instance_ != 0 ? Inventory::instance_->GetTreasureBoxItemPatternFlag() : 0)) {
                mItemId = 0;
                mItemNum = 0;
            }
        } else {
            mItemId = param->mValue0;
            mItemNum = param->mValue1;
            mTreasureTable = 0;
        }
        int itemId = mItemId;
        if (Inventory::instance_ != 0) {
            Inventory::instance_->CheckRandomDropItem(mItemId, mItemNum, 0);
        }
        mItem = db::GetItem(mItemId);
        if (mItem != 0) {
            mKindNo = GetEffectNo(mItemId);
            mColor.Set(1.0f, 1.0f, 1.0f, 1.0f);
            mNameOffset.y = 14.5f;
            mShowName = 1;
            if (db::IsWeaponItemId(mItemId)) {
                mShowName = 0;
                int rate = Inventory::instance_->GetWeaponRate(mItemId);
                if (rate > rand() % 100) {
                    mShowName = 1;
                }
            } else if (!db::IsArmorItemId(mItemId) && mItemId == ITEM_MONEY) {
                mItemNum = Inventory::GetRandomGold(param->mChara);
            }
            hasItem = 1;
        }
        if (param->mIsRemote == 0) {
            if (param->mChara != 0) {
                mPosition = param->mChara->GetPosition();
                mPosition.y += 0.5f;
                mRotation = param->mChara->GetRotation();
            }
        } else {
            mPosition = param->mPosition;
            mPosition.y += 0.5f;
            mRotation = atn::constant::VEC3_ZERO;
            mShowName = 1;
        }
        if (mFallToGround != 0) {
            atn::Vector3 hit;
            if (atn::ColliList::instance_->FindSegmentHitPosition(&hit, mPosition + atn::Vector3(0.0f, 10.0f, 0.0f),
                                                     mPosition + atn::Vector3(0.0f, -200.0f, 0.0f),
                                                     atn::ColliList::QUERY_NO_CHARA, 0, 0)) {
                mPosition = hit;
                mPosition.y += 0.5f;
            }
        }
        mIsMpWeapon = 0;
        if (MP::Manager2::instance_ != 0 && mItem != 0 && db::IsWeaponItemId(mItem->mId)) {
            mShowName = 1;
            const ArmsParam* weapon = db::GetWeaponByItemId(mItem->mId);
            if (weapon != 0 && weapon->mCategory == ArmsParam::CATEGORY_SWORD) {
                mIsMpWeapon = 1;
            }
        }
        if (hasItem) {
            if (mTreasureTable > 0) {
                mItemSlot.mHasSlot = ItemSlot::HasSeveralItems(mTreasureTable, mItemId, 0);
            } else {
                mItemSlot.mHasSlot = ItemSlot::IsRandomItemId(itemId);
            }
            mState = param->mState;
            mOwnerPlayerId = 0xFF;
            mNameAlpha = 0.0f;
            mItemSlot.SetItem(mPosition + mNameOffset, 25, 25, mItem, mItemNum, mShowName, mTreasureTable);
            if (!atn::EffectManager::instance_->GroupCheck(this, 0)) {
                atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_GIMMICK);
                atn::eff::nbEffGroup(this, 0);
                atn::EffectManager::instance_->PlayEfp(mEfp[mKindNo], mPosition, atn::constant::VEC3_ZERO, 1.0f,
                                                       mColor);
                atn::EffectManager::instance_->SetKind(atn::eff::NB_EMIT::KIND_NONE);
            }
        } else {
            ScriptParam endParam(6);
            ScriptTrigger(&endParam);
        }
        break;
    }
    case 5:
        mState = param->mState;
        mNameAlpha = 0.0f;
        if (atn::EffectManager::instance_->GroupCheck(this, 0)) {
            atn::EffectManager::instance_->GroupClear(this, 0, 0);
        }
        if (param->mIsRemote == 1) {
            mItemSlot.mShowRareWaiting = 0;
            atn::eff::nbEffGroup(this, 1);
            atn::EffectManager::instance_->PlayEfp(mEfpGet, mPosition, atn::constant::VEC3_ZERO, 1.0f, mColor);
        }
        break;
    case 6:
        if (atn::EffectManager::instance_->GroupCheck(this, 0)) {
            atn::EffectManager::instance_->GroupClear(this, 0, 0);
        }
        mNameAlpha = 0.0f;
        mState = param->mState;
        break;
    }
    param->mValue0 = mItemId;
    param->mValue1 = mItemNum;
    param->mPosition = mPosition;
    EventHookList::GetInstance()->Call(EventHookList::EVENT_GIMMICK_STATE, this, param);
    return mState;
}

void DropItem::Slot24(int treasureId, int unused) {
    mTreasureTable = treasureId;
}

void DropItem::GiveItem() {
    if (mItem == 0) {
        return;
    }
    PlayerTask* player = PlayerManager::instance_ != 0 ? PlayerManager::instance_->GetCharaTop() : 0;
    const ArmsParam* weapon = db::GetWeaponByItemId(mItem->mId);
    atn::EffectManager::instance_->GroupClear(this, 0, 0);
    atn::SE::Play(sSeName, 1.0f, 0, -1);
    atn::eff::nbEffGroup(this, 1);
    atn::EffectManager::instance_->PlayEfp(mEfpGet, mPosition, atn::constant::VEC3_ZERO, 1.0f, mColor);
    mItemSlot.GiveItem();
    if (mIsMpWeapon != 0 && player != 0 && weapon != 0) {
        player->EquipSpecialArms(weapon->mCategory, weapon->mNumber, 1);
    }
    if (MP::Manager2::instance_ != 0) {
        switch (mItem->mId) {
        case ITEM_POINT_1:
            MP::Manager2::instance_->AddScore(player, 1);
            break;
        case ITEM_POINT_3:
            MP::Manager2::instance_->AddScore(player, 3);
            break;
        case ITEM_POINT_5:
            MP::Manager2::instance_->AddScore(player, 5);
            break;
        case ITEM_POINT_10:
            MP::Manager2::instance_->AddScore(player, 10);
            break;
        }
    }
}

int DropItem::GetEffectNo(int itemId) {
    int kind = 6;
    const db::Item* item = itemId > 0 ? db::GetItem(itemId) : 0;
    if (db::IsWeaponItemId(itemId)) {
        const ArmsParam* weapon = db::GetWeaponByItemId(itemId);
        if (weapon != 0) {
            if (weapon->mCategory == ArmsParam::CATEGORY_SWORD) {
                kind = 0;
            } else {
                kind = 1;
            }
        }
    } else if (db::IsArmorItemId(itemId)) {
        const EquipParam* armor = db::GetArmorByItemId(itemId);
        if (armor != 0) {
            if (armor->mCategory == EquipParam::CATEGORY_UPPER || armor->mCategory == EquipParam::CATEGORY_UPPER_2) {
                kind = 2;
            } else {
                kind = 3;
            }
        }
    } else if (itemId == ITEM_MONEY || itemId == ITEM_MONEY_2) {
        kind = 5;
    } else if (item != 0 && item->mMenuCategory == db::Item::CATEGORY_ARROW) {
        kind = 4;
    }
    if (item != 0 && item->mId == ITEM_TOY_COIN) {
        kind = 5;
    }
    return kind;
}

}  // namespace gmk
