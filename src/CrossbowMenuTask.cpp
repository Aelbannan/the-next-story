#include "CrossbowMenuTask.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "CoopPlayers.h"
#include "GameTask.h"
#include "GameUI.h"
#include "Inventory.h"
#include "MP/Manager2.h"
#include "MemoryTag.h"
#include "PlayerManager.h"
#include "atn/D2A_Task.h"
#include "atn/StringUtil.h"
#include "db/ArrowSet.h"
#include "db/Item.h"
#include "db/Skill.h"

CrossbowMenuTask* CrossbowMenuTask::instance_ = 0;

// 0x80782900, name descriptive: icons of the arrows
static CrossbowMenuTask::ArrowIcon sArrowIcons[7] = {
    { 0, atn::Color(190.0f / 255.0f, 100.0f / 255.0f, 240.0f / 255.0f, 1.0f) },
    { 1, atn::Color(1.0f, 100.0f / 255.0f, 100.0f / 255.0f, 1.0f) },
    { 2, atn::Color(1.0f, 180.0f / 255.0f, 0.0f, 1.0f) },
    { 3, atn::Color(220.0f / 255.0f, 220.0f / 255.0f, 220.0f / 255.0f, 1.0f) },
    { 4, atn::Color(208.0f / 255.0f, 240.0f / 255.0f, 95.0f / 255.0f, 1.0f) },
    { 5, atn::Color(240.0f / 255.0f, 170.0f / 255.0f, 170.0f / 255.0f, 1.0f) },
    { 6, atn::Color(240.0f / 255.0f, 240.0f / 255.0f, 90.0f / 255.0f, 1.0f) },
};

CrossbowMenuTask* CrossbowMenuTask::SetTask(atn::Task* parent) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) CrossbowMenuTask(parent);
    }
    return instance_;
}

CrossbowMenuTask::CrossbowMenuTask(atn::Task* parent)
    : atn::Task(parent), mCursor(0), mIsDirty(1), mDefaultItemId(ITEM_ARROW), mAnimeKind(ANIME_OPEN), mIsSingle(1) {
    mLayout = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_bowgun_select.d2a", 0);
    mLayout->SetTaskPause(1);
    mLayout->SetHudAnchor({tns::hud::HudAnchor::EDGE, 25.0f, 430.0f});
}

CrossbowMenuTask::~CrossbowMenuTask() {
    if (instance_ == this) {
        instance_ = 0;
    }
    CoopPlayers::Forget(this);
}

bool CrossbowMenuTask::Query() {
    if (!IsChildTaskAllQueried()) {
        return false;
    }
    mLayout->SetTaskPause(0);
    mLayout->SetTimerStep(0.0f);
    mLayout->SetLoop(0);
    MakeItemList();
    return true;
}

void CrossbowMenuTask::MakeItemList() {
    mDefaultItemId = GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_DEFAULT_ARROW);
    if (mDefaultItemId == 0) {
        mDefaultItemId = ITEM_ARROW;
    } else if (mIsSingle != 0) {
        mCursor = 0;
    }
    mItemIds.clear();
    mIsSingle = 1;
    const ArrowSet* arrowSet = GetArrowSet(GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_ARROW_SET));
    if (arrowSet == 0 || arrowSet->mItemIds.size() == 0) {
        mItemIds.push_back(mDefaultItemId);
        for (int i = 0; i < db::GetSkillNum(); i++) {
            int itemId = Inventory::Order()->FindItemIdBySkill(db::Item::CATEGORY_ARROW, db::GetSkillList()[i].mId);
            if (itemId != 0 && itemId != mDefaultItemId) {
                mItemIds.push_back(itemId);
                mIsSingle = 0;
            }
        }
        mItemIds.push_back(ITEM_LOTTA_RING);
    } else {
        int found = 0;
        for (unsigned int i = 0; i < arrowSet->mItemIds.size(); i++) {
            if (mDefaultItemId == arrowSet->mItemIds[i]) {
                mItemIds.insert(mItemIds.begin(), arrowSet->mItemIds[i]);
                found = 1;
            } else {
                mItemIds.push_back(arrowSet->mItemIds[i]);
            }
        }
        if (!found && !mItemIds.empty()) {
            mDefaultItemId = mItemIds[0];
        }
    }
}

void CrossbowMenuTask::ResetCursor() {
    mCursor = 0;
}

void CrossbowMenuTask::Execute() {
    if (mIsDirty != 0) {
        MakeItemList();
        mIsDirty = 0;
    }
    int count = 1;
    for (unsigned int i = 1; i < mItemIds.size(); i++) {
        const db::Item* item = db::GetItem(mItemIds[i]);
        if (item != 0 && (IsUnlimitedItem(item) != 0 || Inventory::instance_->GetItemNum(mItemIds[i]) > 0)) {
            count++;
        }
    }
    mIsSingle = count <= 1;
    if (mAnimeKind == ANIME_OPEN) {
        if (mLayout->GetTimer() >= 10.0f) {
            mAnimeKind = ANIME_NONE;
            mLayout->SetTimer(10.0f);
            mLayout->SetTimerStep(0.0f);
        }
    } else if (mAnimeKind == ANIME_PREV) {
        if (mLayout->GetTimer() >= 15.0f) {
            mAnimeKind = ANIME_NONE;
            mLayout->SetTimer(10.0f);
            mLayout->SetTimerStep(0.0f);
        }
    } else if (mAnimeKind == ANIME_NEXT) {
        if (mLayout->GetTimer() >= 20.0f) {
            mAnimeKind = ANIME_NONE;
            mLayout->SetTimer(10.0f);
            mLayout->SetTimerStep(0.0f);
        }
    }
}

void CrossbowMenuTask::Draw() {
    if (mItemIds.empty() || mIsDirty != 0) {
        return;
    }
    if (mAnimeKind == ANIME_PREV) {
        MoveSelection(-1, 0);
        SetArrowSlot(mCursor, 1);
        MoveSelection(1, 0);
        SetArrowSlot(mCursor, 2);
        MoveSelection(1, 0);
        SetArrowSlot(mCursor, 3);
        MoveSelection(1, 0);
        SetArrowSlot(mCursor, 4);
        MoveSelection(-1, 0);
        MoveSelection(-1, 0);
    } else {
        MoveSelection(-1, 0);
        MoveSelection(-1, 0);
        SetArrowSlot(mCursor, 1);
        MoveSelection(1, 0);
        SetArrowSlot(mCursor, 2);
        MoveSelection(1, 0);
        SetArrowSlot(mCursor, 3);
        MoveSelection(1, 0);
        SetArrowSlot(mCursor, 4);
        MoveSelection(-1, 0);
    }
    if (mIsSingle != 0) {
        mLayout->GetVars().SetVariableFloat("multiArrow", 0.0f);
    } else {
        mLayout->GetVars().SetVariableFloat("multiArrow", 1.0f);
    }
    if (mItemIds[mCursor] == ITEM_LOTTA_RING) {
        GameUI::instance_->mIsRotateRingShown = 1;
    }
}

void CrossbowMenuTask::SetArrowSlot(int index, int slot) {
    wchar_t nameBuf[64];
    char arrowName[64];
    char arrowNum[64];
    char iconIndex[64];
    char showIcon[64];
    char iconColor[64];
    sprintf(arrowName, "arrowName%02d", slot);
    sprintf(arrowNum, "arrowNum%02d", slot);
    sprintf(iconIndex, "iconIndex%02d", slot);
    sprintf(showIcon, "showIcon%02d", slot);
    sprintf(iconColor, "iconColor%02d", slot);
    const db::Item* item = db::GetItem(mItemIds[index]);
    if (item == 0) {
        return;
    }
    int num = Inventory::instance_->GetItemNum(mItemIds[index]);
    ArrowIcon icon = GetArrowIcon(item);
    mLayout->GetVars().SetVariableFloat(showIcon, icon.mIndex < 0 ? 0.0f : 1.0f);
    mLayout->GetVars().SetVariableFloat(iconIndex, (float)icon.mIndex);
    mLayout->SetVColorRGB(iconColor, 255.0f * icon.mColor.r, 255.0f * icon.mColor.g, 255.0f * icon.mColor.b);
    char numStr[32];
    sprintf(numStr, "%d", num);
    if (IsUnlimitedItem(item) != 0) {
        strcpy(numStr, "--");
    }
    int arrowDamage = GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_ARROW_DAMAGE);
    if (arrowDamage > 0 && item->mId == ITEM_ARROW) {
        atn::swprintf(nameBuf, L"%s + %d", item->mName, arrowDamage / 10);
    } else {
        atn::swprintf(nameBuf, L"%s", item->mName);
    }
    if (MP::Manager2::instance_ != 0 && item->mId == ITEM_ARROW) {
        PlayerTask* player = PlayerManager::instance_->GetCharaTop();
        int skillId = 0;
        if (player->mParam->mJobType == CharaParam::JOB_TYPE_ATTACK_MAGIC || player->mCharaId == db::CHARA_ID_MP_ZEFA) {
            const db::Skill* skill = db::GetSkill(player->GetStatus()->mSkillPacks[0].mSkillIds[0]);
            if (skill != 0 && skill->mWeakSkillId > 0) {
                skillId = skill->mWeakSkillId;
            }
        } else if (player->mCharaId == db::CHARA_ID_MP_ZANGURG || player->mCharaId == db::CHARA_ID_MP_BERITH) {
            skillId = player->GetStatus()->mSkillPacks[1].mSkillIds[0];
        }
        if (skillId > 0) {
            const db::Skill* skill = db::GetSkill(skillId);
            atn::swprintf(nameBuf, L"%s", skill->mName);
        }
    }
    mLayout->GetVars().SetVariableString(arrowName, nameBuf);
    mLayout->SetVString(arrowNum, numStr);
}

void CrossbowMenuTask::Open() {
    mIsDirty = 1;
    mLayout->SetTimer(0.0f);
    mLayout->SetTimerStep(1.0f);
    mAnimeKind = ANIME_OPEN;
}

void CrossbowMenuTask::MoveSelection(int step, int animate) {
    if (animate != 0 && mIsSingle != 0) {
        return;
    }
    if (step != 0) {
        int dir = step > 0 ? 1 : -1;
        if (animate != 0) {
            if (dir < 0) {
                mAnimeKind = ANIME_PREV;
                mLayout->SetTimerStep(1.0f);
                mLayout->SetTimer(10.0f);
            } else if (dir > 0) {
                mAnimeKind = ANIME_NEXT;
                mLayout->SetTimerStep(1.0f);
                mLayout->SetTimer(15.0f);
            }
        }
        for (unsigned int i = 0; i < mItemIds.size(); i++) {
            mCursor += dir;
            if (mCursor < 0) {
                mCursor = mItemIds.size() - 1;
            }
            if ((unsigned int)mCursor >= mItemIds.size()) {
                mCursor = 0;
            }
            if (mCursor == 0) {
                return;
            }
            const db::Item* item = db::GetItem(mItemIds[mCursor]);
            if (item != 0 && (IsUnlimitedItem(item) != 0 || Inventory::instance_->GetItemNum(item->mId) > 0)) {
                return;
            }
        }
    }
    mCursor = 0;
}

int CrossbowMenuTask::GetSelectedSkillId() const {
    int skillId = -1;
    int itemId = mItemIds[mCursor];
    if (itemId != 0 && Inventory::instance_->GetItemNum(itemId) > 0) {
        const db::Item* item = db::GetItem(itemId);
        skillId = item->mSkillId;
        if (itemId == ITEM_FIREWORK) {
            skillId += rand() % 3;
        }
    }
    return skillId;
}

void CrossbowMenuTask::UseSelectedArrow() {
    int itemId = mItemIds[mCursor];
    if (itemId != 0) {
        const db::Item* item = db::GetItem(itemId);
        if (item != 0 && IsUnlimitedItem(item) == 0) {
            Inventory::instance_->SubItem(itemId, 1);
        }
    }
}

CrossbowMenuTask::ArrowIcon CrossbowMenuTask::GetArrowIcon(const db::Item* item) {
    if (item != 0) {
        if (item->mId == ITEM_BURST_ARROW) {
            return sArrowIcons[1];
        }
        if (item->mId == ITEM_FIREWORK) {
            return sArrowIcons[4];
        }
        if (item->mId == ITEM_CHARM_ARROW) {
            return sArrowIcons[5];
        }
        if (item->mId == ITEM_PRANK_BANANA) {
            return sArrowIcons[6];
        }
        if (item->mId == ITEM_DESTRUCT_ARROW) {
            return sArrowIcons[1];
        }
        if (item->mId == ITEM_HEAL_ARROW) {
            return sArrowIcons[4];
        }
        for (int i = 0; i < 2; i++) {
            if (item->mSPs[i].mCondition == db::wp::SP_COND_VS_CLASS ||
                item->mSPs[i].mCondition == db::wp::SP_COND_VS_RACE) {
                return sArrowIcons[0];
            }
        }
        const db::Skill* skill = db::GetSkill(item->mSkillId);
        if (skill != 0 && skill->mCondition.mFlags != 0) {
            return sArrowIcons[2];
        }
    }
    return sArrowIcons[3];
}
