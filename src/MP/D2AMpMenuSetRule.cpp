#include "MP/D2AMpMenuSetRule.h"

#include <stdio.h>

#include "CampCommon.h"
#include "MemoryTag.h"
#include "MenuCommonTask.h"
#include "MP/D2ACommonDialog.h"
#include "MP/D2AMpMenu.h"
#include "MP/Manager2.h"
#include "MP/Text.h"
#include "GameTextList.h"
#include "atn/D2ARect.h"
#include "atn/D2A_Task.h"
#include "atn/Font.h"
#include "atn/Pad.h"
#include "atn/SoundHandle.h"
#include "atn/StringUtil.h"
#include "std/basic_string.h"

namespace MP {

static const int sTimeLimits[4] = {1, 3, 5, 10};  // minutes

D2AMpMenuSetRule* D2AMpMenuSetRule::CreateInstance(atn::Task* parent) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) D2AMpMenuSetRule(parent);
    }
    return instance_;
}

D2AMpMenuSetRule::D2AMpMenuSetRule(atn::Task* parent)
    : atn::Task(parent), mState(STATE_NONE), mPrevState(STATE_NONE), mSkipExecute(0), mCursor(0),
      mMode(GAME_MODE_PLAYER) {
    mRuleBase = atn::D2A_Task::SetTask(this, "/data/d2anime/online_rule_base.d2a", 0);
    mLayouts.push_back(mRuleBase);
    mInfoBack = atn::D2A_Task::SetTask(this, "/data/d2anime/online_info_back.d2a", 0);
    mLayouts.push_back(mInfoBack);
    for (int i = 0; i < ITEM_COUNT; i++) {
        mRuleList[i] = atn::D2A_Task::SetTask(this, "/data/d2anime/option_rule_list.d2a", 0);
        mLayouts.push_back(mRuleList[i]);
        mValues[i] = 0;
    }
    mLayouts.SetTaskPause(1);
}

D2AMpMenuSetRule::~D2AMpMenuSetRule() {
    mLayouts.clear();
    if (instance_ != 0) {
        instance_ = 0;
    }
}

// Moves the three rule lists onto their markers in the base layout.
void D2AMpMenuSetRule::PlaceRuleLists() {
    char name[64];
    atn::D2ARect rect;
    for (int i = 0; i < ITEM_COUNT; i++) {
        sprintf(name, "message_list%02d", i + 1);
        rect = mRuleBase->GetRect(name);
        rect.mZ = -5.0f;
        mRuleList[i]->SetVRect("base_pos(1)", rect);
    }
}

bool D2AMpMenuSetRule::Query() {
    if (IsChildTaskAllQueried()) {
        mLayouts.SetTimerStep(0.0f);
        mLayouts.SetTaskPause(0);
        ReadRule();
        PlaceRuleLists();
        atn::d2a::VarString* var = mInfoBack->GetVariableString("string0007(1)");
        if (var != 0) {
            float width = atn::Font::instance_->GetFontSizeUnicode(16.0f, var->GetValue(0, 0).c_str(), true, 1, 0.0f);
            mInfoBack->GetVars().SetVariablePos("pos0017", 590.0f - width, 0);
        }
        mState = STATE_END;
        mPrevState = STATE_END;
        return true;
    }
    return false;
}

void D2AMpMenuSetRule::SetState(int state) {
    if (mState != state && state >= 0) {
        int cursor = mCursor;
        mPrevState = mState;
        mCursor = 0;
        mState = state;
        if (mPrevState == STATE_RESET) {
            D2ACommonDialog::instance_->Close();
            D2ACommonDialog::instance_->HideLayouts();
        }
        switch (mState) {
        case STATE_START:
            OnOpen();
            atn::D2A_Task::Play(mRuleBase, 1.0f, 0);
            atn::D2A_Task::Play(mInfoBack, 1.0f, 0);
            ReadRule();
            PlaceRuleLists();
            mCursor = 0;
            mInfoBack->GetVars().SetVariablePos("pos0007", -200.0f, 4);
            mInfoBack->GetVars().SetVariablePos("pos0017", -200.0f, 4);
            MenuCommonTask::instance_->SetHelpDepth(-100.0f);
            break;
        case STATE_SELECT:
            mCursor = cursor;
            break;
        case STATE_RESET:
            D2ACommonDialog::instance_->OpenYesNo(0, 1.0f, 1, 0);
            D2ACommonDialog::instance_->ShowLayouts();
            D2ACommonDialog::instance_->SetTextLine(GameTextList::instance_->GetText(ID_SET_DEFALT), 0);
            mCursor = cursor;
            break;
        case STATE_CLOSE:
            OnClose();
            atn::D2A_Task::Play(mRuleBase, -1.0f, 0);
            atn::D2A_Task::Play(mInfoBack, -1.0f, 0);
            break;
        case STATE_END:
            ApplyRule(0);
            break;
        }
    }
}

void D2AMpMenuSetRule::OnOpen() {
}

void D2AMpMenuSetRule::OnClose() {
}

// Waits until the menu has opened.
void D2AMpMenuSetRule::UpdateStart() {
    if (mRuleBase->GetTimer() >= 10.0f) {
        SetState(STATE_SELECT);
    }
    PlaceRuleLists();
}

void D2AMpMenuSetRule::Execute() {
    if (mSkipExecute != 0) {
        mSkipExecute = 0;
        return;
    }
    switch (mState) {
    case STATE_START:
        UpdateStart();
        break;
    case STATE_SELECT:
        UpdateSelect();
        break;
    case STATE_WAIT:
        UpdateSelect();
        break;
    case STATE_RESET:
        if (!D2ACommonDialog::instance_->IsClosed()) {
            if (D2ACommonDialog::instance_->IsYesAnswered()) {
                ResetRule();
                SetState(STATE_SELECT);
            } else if (D2ACommonDialog::instance_->IsNoAnswered()) {
                SetState(STATE_SELECT);
            }
        }
        break;
    case STATE_CLOSE:
        if (mRuleBase->GetTimer() == 0.0f) {
            SetState(STATE_END);
        }
        break;
    }
}

inline int D2AMpMenuSetRule::GetComPlayerLimit() {
    return Manager2::instance_->GetComPlayerLimit(Manager2::instance_->GetMode() == GAME_MODE_RAID ? 2
                                                  : mValues[1] != 0);
}

int D2AMpMenuSetRule::GetInput(int count) {
    atn::Pad* pad = atn::Pad::GetInstance();
    int result = 0;
    int cursor = mCursor;
    int value = mValues[mCursor];

    if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_UP) || pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_UP)) {
        if (--mCursor < 0) {
            mCursor = ITEM_COUNT - 1;
        }
    } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_DOWN) ||
               pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_DOWN)) {
        if (++mCursor >= ITEM_COUNT) {
            mCursor = 0;
        }
    } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_LEFT) ||
               pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_LEFT)) {
        mValues[mCursor]--;
        if (mValues[mCursor] < 0) {
            mValues[mCursor] = count - 1;
        }
        SetRuleTexts(mCursor, mValues[mCursor], value, -1);
    } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_RIGHT) ||
               pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_RIGHT)) {
        mValues[mCursor]++;
        if (mValues[mCursor] >= count) {
            mValues[mCursor] = 0;
        }
        SetRuleTexts(mCursor, value, mValues[mCursor], 1);
    }

    if (Manager2::instance_->GetMode() != GAME_MODE_RAID && mCursor == 1) {
        if (mValues[0] >= GetComPlayerLimit() + 1) {
            mValues[0] = GetComPlayerLimit();
            // BUG: value is the old one of the item under the cursor, not that of item 0.
            SetRuleTexts(0, value, mValues[0], 1);
        }
    }

    if (mCursor != cursor || value != mValues[mCursor]) {
        PlaySystemSe(3);
    }
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        PlaySystemSe(1);
        result = 1;
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        PlaySystemSe(2);
        result = 2;
    }
    return result;
}

void D2AMpMenuSetRule::UpdateSelect() {
    atn::Pad* pad = atn::Pad::GetInstance();
    if (mState == STATE_WAIT) {
        if (!Manager2::instance_->IsHost() || Manager2::instance_->CheckLocalPlayer(0) == 1) {
            SetState(STATE_CLOSE);
        }
    } else {
        int count;
        if (mCursor == 1) {
            count = 2;
        } else if (mCursor == 2) {
            count = 4;
        } else {
            count = GetComPlayerLimit() + 1;
        }
        if (GetInput(count) == 2) {
            if (Manager2::instance_->IsHost() == 1) {
                Manager2::instance_->SendLocalPlayer(0);
            }
            SetState(STATE_WAIT);
        } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_ONE)) {
            PlaySystemSe(1);
            SetState(STATE_RESET);
        }
    }
    PlaceRuleLists();
}

void D2AMpMenuSetRule::SetRuleTexts(int item, int before, int after, int direction) {
    wchar_t beforeText[256] = {0};
    wchar_t afterText[256] = {0};

    if (item == 0) {
        atn::swprintf(beforeText, L"%d", before);
        atn::swprintf(afterText, L"%d", after);
    } else if (item == 1) {
        atn::swprintf(beforeText, before == 0 ? Text::instance_->GetText(ID_RULE_INFO_MESSAGE_07)
                                              : Text::instance_->GetText(ID_RULE_INFO_MESSAGE_06));
        atn::swprintf(afterText, after == 0 ? Text::instance_->GetText(ID_RULE_INFO_MESSAGE_07)
                                            : Text::instance_->GetText(ID_RULE_INFO_MESSAGE_06));
    } else if (mMode != GAME_MODE_RAID) {
        atn::swprintf(beforeText, Text::instance_->GetText(ID_RULE_INFO_MESSAGE_08), sTimeLimits[before]);
        atn::swprintf(afterText, Text::instance_->GetText(ID_RULE_INFO_MESSAGE_08), sTimeLimits[after]);
    }

    atn::D2A_Task::Play(mRuleList[item], direction, 0);
    mRuleList[item]->GetVars().SetVariableString("conf_before(1)", beforeText);
    mRuleList[item]->GetVars().SetVariableString("conf_after(1)", afterText);
    if (direction > 0) {
        mRuleList[item]->SetTimer(0.0f);
    } else {
        mRuleList[item]->SetTimer(10.0f);
    }
}

void D2AMpMenuSetRule::Draw() {
    mLayouts.Freeze();
    switch (mState) {
    case STATE_START:
    case STATE_SELECT:
    case STATE_RESET:
    case STATE_WAIT:
        mRuleBase->Melt();
        mInfoBack->Melt();
        for (int i = 0; i < ITEM_COUNT; i++) {
            mRuleList[i]->Melt();
        }
        if (MenuCommonTask::instance_ != 0 && D2ACommonDialog::instance_->IsClosed() &&
            mState == STATE_SELECT) {
            atn::D2ARect rect;
            rect = mRuleList[mCursor]->GetRect("cursor_point(1)");
            rect.mZ = -10.0f;
            MenuCommonTask::instance_->SetCursor(0, 0, &rect, 0);
        }
        if (mMode == GAME_MODE_RAID) {
            MenuCommonTask::instance_->SetHelp(Text::instance_->GetText(mCursor + ID_RULE_INFO_MESSAGE_04), 0);
        } else {
            MenuCommonTask::instance_->SetHelp(Text::instance_->GetText(mCursor + ID_RULE_INFO_MESSAGE_01), 0);
        }
        break;
    case STATE_CLOSE:
        OnClose();
        mLayouts.Melt();
        break;
    }
}

void D2AMpMenuSetRule::ReadRule() {
    // Never read, but the original clears both.
    char name[64] = {0};
    atn::D2ARect rect;

    mMode = Manager2::instance_->GetMode();
    mRuleList[0]->GetVars().SetVariableString("name(1)", Text::instance_->GetText(ID_RULE_INFO_MESSAGE_09));
    mValues[0] = Manager2::instance_->mRule.mComPlayerMax;
    if (mMode == GAME_MODE_RAID) {
        mRuleList[1]->GetVars().SetVariableString("name(1)", Text::instance_->GetText(ID_RULE_INFO_MESSAGE_10));
        mValues[1] = Manager2::instance_->mRule.mUseHealer != 0;
    } else {
        mRuleList[1]->GetVars().SetVariableString("name(1)", Text::instance_->GetText(ID_RULE_INFO_MESSAGE_11));
        mValues[1] = mMode != GAME_MODE_PLAYER;
        mRuleList[2]->GetVars().SetVariableString("name(1)", Text::instance_->GetText(ID_RULE_INFO_MESSAGE_12));
        mValues[2] = 1;
        int minutes = Manager2::instance_->mRule.mTimeLimit / 60;
        for (int i = 0; i < 4; i++) {
            if (minutes == sTimeLimits[i]) {
                mValues[2] = i;
            }
        }
    }
    for (int i = 0; i < ITEM_COUNT; i++) {
        SetRuleTexts(i, mValues[i], mValues[i], 0);
    }
}

void D2AMpMenuSetRule::ResetRule() {
    mValues[0] = 0;
    mValues[1] = 0;
    mValues[2] = 1;
    int minutes = Manager2::instance_->mRule.mTimeLimit / 60;
    for (int i = 0; i < 4; i++) {
        if (minutes == sTimeLimits[i]) {
            mValues[2] = i;
        }
    }
    for (int i = 0; i < ITEM_COUNT; i++) {
        SetRuleTexts(i, mValues[i], mValues[i], 0);
    }
}

void D2AMpMenuSetRule::ApplyRule(int keepMode) {
    int seconds = sTimeLimits[mValues[2]] * 60;
    if (mMode == GAME_MODE_RAID) {
        seconds = -1;
    }
    if (seconds != Manager2::instance_->mRule.mTimeLimit) {
        Manager2::instance_->SetTimeLimit(seconds, 0);
    }
    Manager2::instance_->SetComPlayerMax(mValues[0]);
    if (mMode == GAME_MODE_RAID) {
        Manager2::instance_->SetUseHealer(mValues[1] == 1);
    } else if (keepMode == 0) {
        if (mMode == GAME_MODE_PLAYER && mValues[1] == 1) {
            Manager2::instance_->mGameMode = GAME_MODE_TEAM;
            D2AMpMenu::instance_->mMode = D2AMpMenu::MODE_TEAM;
        } else if (mMode == GAME_MODE_TEAM && mValues[1] == 0) {
            Manager2::instance_->mGameMode = GAME_MODE_PLAYER;
            D2AMpMenu::instance_->mMode = D2AMpMenu::MODE_PLAYER;
        }
    }
}

void D2AMpMenuSetRule::End() {
    DeleteTask();
}

}  // namespace MP

MP::D2AMpMenuSetRule* MP::D2AMpMenuSetRule::instance_;
