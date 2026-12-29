#include "SelectMember.h"

#include <stdio.h>

#include <macros.h>

#include "CampCommon.h"
#include "CharaStatus.h"
#include "GameTask.h"
#include "GameTextList.h"
#include "Inventory.h"
#include "MemoryTag.h"
#include "MenuCommonTask.h"
#include "MenuSaveTask.h"
#include "PlayerManager.h"
#include "PlayerTask.h"
#include "atn/D2A_Task.h"
#include "atn/D2A_TaskInstance.h"
#include "atn/Pad.h"
#include "db/CharaParam.h"
#include "db/MapLink.h"
#include "db/MapTable.h"
#include "db/MemberTable.h"

SelectMember* SelectMember::SetTask(atn::Task* parent, int placeId, bool askSave) {
    if (parent != 0) {
        return new (MEMORY_TAG_1, "", "", 0) SelectMember(parent, placeId, askSave);
    }
    return 0;
}

SelectMember::SelectMember(atn::Task* parent, int placeId, bool askSave)
    : atn::Task(parent), mCursor(0), mIsDecided(0), mAskSave(askSave), mPlaceId(placeId), mInfoCursor(0), mUnkC8(0) {
    mSelectBase = atn::D2A_Task::SetTask(this, "/data/d2anime/member_select_base.d2a", 0);
    mSelectBase->SetTaskPause(1);
    for (int i = 0; i < 7; i++) {
        atn::D2A_TaskInstanceBase<32, 8>* task =
            atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/member_select_list.d2a");
        mSelectList[i] = task;
        task->SetTaskPause(1);
    }
    mSelectInfo = atn::D2A_Task::SetTask(this, "/data/d2anime/member_select_info.d2a", 0);
    mSelectInfo->SetTaskPause(1);
    mMemberMax = 0;
    mState = STATE_INIT;
}

SelectMember::~SelectMember() {}

bool SelectMember::Query() {
    if (IsChildTaskAllQueried()) {
        mSelectBase->SetTaskPause(0);
        mSelectBase->SetLoop(0);
        mSelectBase->FreezeTask();
        mSelectBase->mData.mVars.Update(0);

        for (int i = 0; i < 7; i++) {
            mSelectList[i]->SetTaskPause(0);
            mSelectList[i]->SetLoop(0);
            mSelectList[i]->FreezeTask();
        }

        mSelectInfo->SetTaskPause(0);
        mSelectInfo->SetLoop(0);
        mSelectInfo->FreezeTask();

        SetState(STATE_INIT);
        PlaySystemSe(30);
        return true;
    }
    return false;
}

void SelectMember::Execute() {
    switch (mState) {
        case STATE_INIT:
            MakeMemberList();
            SetState(STATE_SELECT);
            break;
        case STATE_SELECT:
            UpdateSelect();
            break;
        case STATE_CONFIRM:
            UpdateConfirm();
            break;
        case STATE_ASK_SAVE:
            UpdateAskSave();
            break;
        case STATE_SAVE:
            if (MenuSaveTask::instance_ != 0 && MenuSaveTask::instance_->mState == CampSaveLoad::STATE_CLOSE) {
                MenuSaveTask::instance_->DeleteTask();
                SetState(STATE_CLOSE);
            }
            break;
    }
}

void SelectMember::Draw() {
    mSelectBase->FreezeTask();
    for (int i = 0; i < 7; i++) {
        mSelectList[i]->FreezeTask();
    }
    mSelectInfo->FreezeTask();

    switch (mState) {
        case STATE_INIT:
            SetLayouts();
            break;
        case STATE_SELECT: {
            SetLayouts();
            char name[0x40];
            if (mCursor >= (int)mMembers.size()) {
                sprintf(name, "end_cursor");
            } else {
                sprintf(name, "cursur_point%d", mCursor);
            }
            atn::D2ARect rect = mSelectBase->GetRect(name);
            MenuCommonTask::instance_->SetCursor(0, 0, &rect, 0);
            break;
        }
        case STATE_CONFIRM: {
            SetLayouts();
            mSelectInfo->MeltTask();
            char name[0x40];
            sprintf(name, "cursor_point%d", mInfoCursor + 1);
            atn::D2ARect rect = mSelectInfo->GetRect(name);
            MenuCommonTask::instance_->SetCursor(0, 0, &rect, 0);
            break;
        }
        case STATE_ASK_SAVE: {
            SetLayouts();
            mSelectInfo->MeltTask();
            char name[0x40];
            sprintf(name, "cursor_point%d", mInfoCursor + 1);
            atn::D2ARect rect = mSelectInfo->GetRect(name);
            MenuCommonTask::instance_->SetCursor(0, 0, &rect, 0);
            break;
        }
    }
}

void SelectMember::SetState(int state) {
    mLastState = mState;
    mState = state;
    switch (state) {
        case STATE_CONFIRM:
            mInfoCursor = 0;
            if (mPlaceId == db::PLACE_TOWER_OF_TRIALS) {
                mSelectInfo->GetVars().SetVariableString("check_msg", GetMenuText(0, 9000152));
            } else {
                mSelectInfo->GetVars().SetVariableString("check_msg",
                                                         GameTextList::instance_->GetText(ID_SELECT_MEMBER));
            }
            break;
        case STATE_ASK_SAVE:
            mInfoCursor = 0;
            mSelectInfo->GetVars().SetVariableString("check_msg", GameTextList::instance_->GetText(ID_SELECT_SAVE));
            break;
        case STATE_SAVE:
            MenuSaveTask::SetTask(this);
            if (MenuSaveTask::instance_ != 0) {
                MenuSaveTask::instance_->mFromSelectMember = 1;
            }
            break;
    }
}

void SelectMember::UpdateSelect() {
    atn::Pad* pad = atn::Pad::instance_;
    MoveListCursor(&mCursor, mMembers.size() + 1, mMembers.size() + 1, 1, 3);
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        SetState(STATE_CLOSE);
        PlaySystemSe(2);
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        int count = 0;
        for (unsigned int i = 0; i < mMembers.size(); i++) {
            if (mMembers[i].mIsSelected) {
                count++;
            }
        }
        if (mCursor >= (int)mMembers.size()) {
            if (mMemberMax <= count || (int)mMembers.size() <= count) {
                SetState(STATE_CONFIRM);
                PlaySystemSe(1);
                mSelectInfo->SetTimerStep(1.0f);
            } else {
                PlaySystemSe(11);
            }
        } else {
            if (mMembers[mCursor].mIsFixed) {
                PlaySystemSe(11);
            } else if (!mMembers[mCursor].mIsSelected) {
                if (mMemberMax <= count || (int)mMembers.size() <= count) {
                    PlaySystemSe(11);
                } else {
                    mMembers[mCursor].mIsSelected = 1;
                    PlaySystemSe(1);
                    if (mMemberMax <= count + 1 || (int)mMembers.size() <= count + 1) {
                        mCursor = mMembers.size();
                        mInfoCursor = mMembers.size();
                    }
                }
            } else {
                mMembers[mCursor].mIsSelected = 0;
                PlaySystemSe(1);
            }
        }
    }
}

void SelectMember::UpdateConfirm() {
    atn::Pad* pad = atn::Pad::instance_;
    MoveListCursor(&mInfoCursor, 2, 2, 1, 3);
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        SetState(STATE_SELECT);
        PlaySystemSe(2);
        mSelectBase->SetTimerStep(1.0f);
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        if (mInfoCursor == 0) {
            unsigned int i = 0;
            int front = 0;
            int back = 6;
            for (; i < 7; i++) {
                bool selected = false;
                for (unsigned int j = 0; j < mMembers.size(); j++) {
                    if (mMembers[j].mPlayerType == i && mMembers[j].mIsSelected) {
                        selected = true;
                        break;
                    }
                }
                if (selected) {
                    Inventory::instance_->mPlayerOrder[front] = i;
                    front++;
                } else {
                    Inventory::instance_->mPlayerOrder[back] = i;
                    back--;
                }
            }
            mIsDecided = 1;
            if (mAskSave) {
                SetState(STATE_ASK_SAVE);
            } else {
                SetState(STATE_CLOSE);
            }
            PlaySystemSe(1);
        } else {
            SetState(STATE_SELECT);
            PlaySystemSe(2);
            mSelectBase->SetTimerStep(1.0f);
        }
    }
}

void SelectMember::UpdateAskSave() {
    atn::Pad* pad = atn::Pad::instance_;
    MoveListCursor(&mInfoCursor, 2, 2, 1, 3);
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        SetState(STATE_CLOSE);
        PlaySystemSe(2);
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        if (mInfoCursor == 0) {
            SetState(STATE_SAVE);
            PlaySystemSe(1);
        } else {
            SetState(STATE_CLOSE);
            PlaySystemSe(2);
        }
    }
}

void SelectMember::MakeMemberList() {
    mMembers.clear();
    mMemberMax = 1;

    int chapterNo = 0;
    int mapLinkState = 0;
    if (GameTask::instance_ != 0) {
        chapterNo = GameTask::instance_->GetChapterNo();
        mapLinkState = GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_MAP_LINK_STATE);
    }

    db::MemberTable* member = db::GetMember(chapterNo);
    if (member != 0) {
        mMembers.push_back(Member(0, true, true));
        for (int i = 1; i < db::NUM_MEMBERS; i++) {
            if (member->mMembers[i] != 0) {
                mMembers.push_back(Member(i, false, false));
            }
        }
    }

    const db::MapLinkJump* jump = GetMapLinkJump(mPlaceId, chapterNo, mapLinkState);
    if (jump != 0) {
        const db::MapIDTable* table = db::GetMapIdTableFromId(jump->mMapType, jump->mMapNo, jump->mSubNo);
        if (table != 0) {
            mMemberMax = table->mMemberMax;
        }
    }
}

void SelectMember::SetLayouts() {
    mSelectBase->MeltTask();

    int count = 0;
    for (unsigned int i = 0; i < mMembers.size(); i++) {
        if (mMembers[i].mIsSelected) {
            count++;
        }
    }

    mSelectBase->SetVInt("memberNum(1)", count, 0);
    mSelectBase->SetVInt("memberMax(1)", mMemberMax, 0);
    if (count >= mMemberMax) {
        mSelectBase->SetVColorRGB("memberNumCol", 20.0f, 100.0f, 200.0f);
        mSelectBase->SetTimer(10.0f);
    } else {
        mSelectBase->SetVColorRGB("memberNumCol", 255.0f, 255.0f, 255.0f);
        mSelectBase->SetTimer(9.0f);
    }

    atn::D2ARect rect;
    for (int i = 0; i < 7; i++) {
        if (i < (int)mMembers.size()) {
            char name[0x40];
            sprintf(name, "member%02d", i);
            rect = mSelectBase->GetRect(name);
            mSelectList[i]->SetVariableRect("base_pos", rect);

            const Member& member = mMembers[i];
            const db::CharaIdTable* table = db::GetCharaIdTableFromCharaId(
                db::GetCharaIdFromPlayerType(member.mPlayerType));
            mSelectList[i]->MeltTask();
            mSelectList[i]->SetVariableString("name(1)", table->mShortName);

            PlayerTask* player = PlayerManager::instance_->GetPlayerByType(member.mPlayerType);
            CharaStatus* status = player != 0 ? player->GetStatus()
                                              : &Inventory::instance_->GetPlayerStatusInfo(member.mPlayerType);

            CharaParamBase param = status->CalcEquipParam(member.mPlayerType, 0, 0, 0, 0, 0, 0);
            mSelectList[i]->SetVariableNumber("nowLv", param.mLv, 0);

            float expRate =
                status->mGrowth.mExp / MAX(1.0f, (float)(status->mGrowth.mExp + status->GetRestExp()));
            if (param.mLv >= 99) {
                expRate = 0.0f;
            }
            mSelectList[i]->SetVariableFloat("expRate", expRate);

            if (member.mIsSelected) {
                mSelectList[i]->SetStep(2.0f);
            } else {
                mSelectList[i]->SetStep(-2.0f);
            }
        }
    }
}
