#include "MP/D2ACommonDialog.h"

#include <stdio.h>

#include "CampCommon.h"
#include "MemoryTag.h"
#include "MenuCommonTask.h"
#include "atn/D2ARect.h"
#include "atn/D2A_Task.h"
#include "atn/Pad.h"
#include "atn/SoundHandle.h"
#include "atn/WordWrap.h"
#include "std/basic_string.h"
#include "std/vector.h"

MP::D2ACommonDialog* MP::D2ACommonDialog::instance_;

namespace MP {

D2ACommonDialog* D2ACommonDialog::CreateInstance(atn::Task* parent) {
    instance_ = new (MEMORY_TAG_1, "", "", 0) D2ACommonDialog(parent);
    return instance_;
}

D2ACommonDialog::D2ACommonDialog(atn::Task* parent) : atn::Task(parent), mCursor(0), mState(STATE_CLOSED) {
    mLayouts[0] = atn::D2A_Task::SetTask(this, "/data/d2anime/camp_info.d2a", 0);
    mLayouts[0]->SetTaskPause(1);
    mLayouts[1] = atn::D2A_Task::SetTask(this, "/data/d2anime/camp_info3.d2a", 0);
    mLayouts[1]->SetTaskPause(1);
    mLayouts[2] = atn::D2A_Task::SetTask(this, "/data/d2anime/camp_info4.d2a", 0);
    mLayouts[2]->SetTaskPause(1);
    mLayouts[3] = atn::D2A_Task::SetTask(this, "/data/d2anime/camp_info2.d2a", 0);
    mLayouts[3]->SetTaskPause(1);
    mLayouts[4] = atn::D2A_Task::SetTask(this, "/data/d2anime/camp_info7.d2a", 0);
    mLayouts[4]->SetTaskPause(1);
    mLayouts[5] = atn::D2A_Task::SetTask(this, "/data/d2anime/online_info_check.d2a", 0);
    mLayouts[5]->SetTaskPause(1);
}

D2ACommonDialog::~D2ACommonDialog() {
}

bool D2ACommonDialog::Query() {
    if (IsChildTaskAllQueried()) {
        mLayouts[0]->GetVars().SetVariablePos("pos0001(1)", -500.0f, 4);
        mLayouts[1]->GetVars().SetVariablePos("pos0001(1)", -800.0f, 4);
        mLayouts[2]->GetVars().SetVariablePos("pos0001(1)", -1200.0f, 4);
        mLayouts[3]->GetVars().SetVariablePos("pos0001(1)", -300.0f, 4);
        mLayouts[4]->GetVars().SetVariablePos("pos0001(1)", -300.0f, 4);
        mLayouts[5]->GetVars().SetVariablePos("pos0017", -200.0f, 4);
        mLayouts[5]->GetVars().SetVariablePos("pos0007", -200.0f, 4);
        return true;
    }
    return false;
}

bool D2ACommonDialog::IsAnswered() const {
    if (mLayouts[5]->GetTimer() != 0.0f || mLayouts[3]->GetTimer() != 0.0f || mLayouts[4]->GetTimer() != 0.0f) {
        return false;
    }
    return mState == STATE_NOTICE_END || mState == STATE_YES || mState == STATE_NO;
}

bool D2ACommonDialog::IsYesAnswered() const {
    if (mLayouts[5]->GetTimer() != 0.0f || mLayouts[3]->GetTimer() != 0.0f || mLayouts[4]->GetTimer() != 0.0f) {
        return false;
    }
    return mState == STATE_YES;
}

bool D2ACommonDialog::IsNoAnswered() const {
    if (mLayouts[5]->GetTimer() != 0.0f || mLayouts[3]->GetTimer() != 0.0f || mLayouts[4]->GetTimer() != 0.0f) {
        return false;
    }
    return mState == STATE_NO;
}

void D2ACommonDialog::OpenNotice(int loop, float step, int type) {
    if (type == 0) {
        atn::D2A_Task::Play(mLayouts[0], step, loop);
    } else if (type == 1) {
        atn::D2A_Task::Play(mLayouts[1], step, loop);
    } else if (type == 2) {
        atn::D2A_Task::Play(mLayouts[2], step, loop);
    }
    atn::D2A_Task::Play(mLayouts[5], step, loop);
    mState = STATE_NOTICE;
    mType = type;
    mCursorRowNum = 1;
    mCursorNum = 1;
    mCursor = 0;
}

void D2ACommonDialog::OpenYesNo(int loop, float step, int cursor, int type) {
    if (type == 0) {
        atn::D2A_Task::Play(mLayouts[3], step, loop);
    } else if (type == 1) {
        mLayouts[4]->GetVars().SetVariablePos("cursor_pos(1)", 9.0f, 1);
        mLayouts[4]->GetVars().SetVariablePos("pos0009(1)", 27.5f, 1);
        mLayouts[4]->GetVars().SetVariablePos("pos0002", 9.0f, 1);
        mLayouts[4]->GetVars().SetVariablePos("pos0004", 30.0f, 1);
        mLayouts[4]->GetVars().SetVariablePos("pos0003", -40.0f, 1);
        atn::D2A_Task::Play(mLayouts[4], step, loop);
    }
    mState = STATE_YES_NO;
    mCursor = cursor;
    mType = type;
    mCursorRowNum = 2;
    mCursorNum = 2;
}

void D2ACommonDialog::Close() {
    atn::D2A_Task::Stop(mLayouts[0]);
    atn::D2A_Task::Stop(mLayouts[1]);
    atn::D2A_Task::Stop(mLayouts[2]);
    atn::D2A_Task::Stop(mLayouts[3]);
    atn::D2A_Task::Stop(mLayouts[4]);
    atn::D2A_Task::Stop(mLayouts[5]);
    mLayouts[1]->GetVars().SetVariableString("select00_text", L"");
    mLayouts[1]->GetVars().SetVariableString("select01_text", L"");
    mLayouts[1]->GetVars().SetVariableString("select02_text", L"");
    mLayouts[2]->GetVars().SetVariableString("select00_text", L"");
    mLayouts[2]->GetVars().SetVariableString("select01_text", L"");
    mLayouts[2]->GetVars().SetVariableString("select02_text", L"");
    mState = STATE_CLOSED;
}

void D2ACommonDialog::ShowLayouts() {
    if (mState == STATE_NOTICE || mState == STATE_NOTICE_END) {
        if (mType == 0) {
            mLayouts[0]->Melt();
        } else if (mType == 1) {
            mLayouts[1]->Melt();
        } else {
            mLayouts[2]->Melt();
        }
        mLayouts[5]->Melt();
    } else if (mState != STATE_CLOSED) {
        if (mType == 0) {
            mLayouts[3]->Melt();
        } else {
            mLayouts[4]->Melt();
        }
    }
}

void D2ACommonDialog::HideLayouts() {
    if (mState == STATE_NOTICE || mState == STATE_NOTICE_END) {
        if (mType == 0) {
            mLayouts[0]->Freeze();
        } else if (mType == 1) {
            mLayouts[1]->Freeze();
        } else {
            mLayouts[2]->Freeze();
        }
        mLayouts[5]->Freeze();
    } else if (mState != STATE_CLOSED) {
        if (mType == 0) {
            mLayouts[3]->Freeze();
        } else {
            mLayouts[4]->Freeze();
        }
    }
}

void D2ACommonDialog::ClearTexts() {
    mLayouts[0]->GetVars().SetVariableString("warning_msg", L"");
    mLayouts[3]->GetVars().SetVariableString("check_msg", L"");
    mLayouts[4]->GetVars().SetVariableString("select00_text", L"");
    for (int i = 0; i < 3; i++) {
        char name[256] = {0};
        sprintf(name, "select%02d_text", i);
        mLayouts[1]->GetVars().SetVariableString(name, L"");
        mLayouts[2]->GetVars().SetVariableString(name, L"");
    }
    mLayouts[2]->GetVars().SetVariableString("string0007(1)", L"");
    mLayouts[2]->GetVars().SetVariableString("string0009(1)", L"");
    mLayouts[2]->GetVars().SetVariableString("string0010(1)", L"");
}

void D2ACommonDialog::SetTextLine(const wchar_t* text, int line) {
    char name[256] = {0};
    if (mState == STATE_NOTICE || mState == STATE_NOTICE_END) {
        if (mType == 0) {
            mLayouts[0]->GetVars().SetVariableString("warning_msg", text);
        } else if (mType == 1) {
            sprintf(name, "select%02d_text", line);
            mLayouts[1]->GetVars().SetVariableString(name, text);
        } else {
            if (line == 3) {
                sprintf(name, "string0007(1)");
            } else if (line == 4) {
                sprintf(name, "string0009(1)");
            } else if (line == 5) {
                sprintf(name, "string0010(1)");
            } else {
                sprintf(name, "select%02d_text", line);
            }
            mLayouts[2]->GetVars().SetVariableString(name, text);
        }
    } else if (mState != STATE_CLOSED) {
        if (mType == 0) {
            mLayouts[3]->GetVars().SetVariableString("check_msg", text);
        } else {
            mLayouts[4]->GetVars().SetVariableString("select00_text", text);
        }
    }
}

void D2ACommonDialog::SetText(const wchar_t* text) {
    std::vector<std::wstring> lines;
    WrapTextLines(lines, text, 100000.0f, 16.0f, true, 1, 0.0f, 0);
    while (lines.size() < 6) {
        lines.push_back(L"\0");
    }
    for (int i = 0; i < 6; i++) {
        SetTextLine(lines[i].c_str(), i);
    }
}

void D2ACommonDialog::Cancel() {
    if (mState != STATE_NOTICE && mState != STATE_YES_NO) {
        return;
    }
    if (mState == STATE_NOTICE) {
        mState = STATE_NOTICE_END;
        PlaySystemSe(1);
    } else if (mState == STATE_YES_NO) {
        mState = STATE_NO;
        PlaySystemSe(2);
    }
    atn::D2A_Task::Play(mLayouts[0], -1.0f, 0);
    atn::D2A_Task::Play(mLayouts[1], -1.0f, 0);
    atn::D2A_Task::Play(mLayouts[2], -1.0f, 0);
    atn::D2A_Task::Play(mLayouts[3], -1.0f, 0);
    atn::D2A_Task::Play(mLayouts[5], -1.0f, 0);
    atn::D2A_Task::Play(mLayouts[4], -1.0f, 0);
}

void D2ACommonDialog::Execute() {
    if (mState != STATE_NOTICE && mState != STATE_YES_NO) {
        return;
    }
    if (mState == STATE_NOTICE && mLayouts[5]->GetTimer() < 5.0f) {
        return;
    }
    if ((mState == STATE_YES_NO && mLayouts[3]->GetTimer() < 5.0f) &&
        (mState == STATE_YES_NO && mLayouts[4]->GetTimer() < 5.0f)) {
        return;
    }
    atn::Pad* pad = atn::Pad::instance_;
    MoveListCursor(&mCursor, mCursorNum, mCursorRowNum, 1, 3);
    bool decided = false;
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        if (mState == STATE_NOTICE) {
            mState = STATE_NOTICE_END;
        } else if (mState == STATE_YES_NO) {
            mState = mCursor + STATE_YES;
        }
        decided = true;
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        if (mState == STATE_NOTICE) {
            mState = STATE_NOTICE_END;
        } else if (mState == STATE_YES_NO) {
            mState = STATE_NO;
        }
        decided = true;
    }
    if (decided) {
        if (mState == STATE_NO) {
            PlaySystemSe(2);
        } else {
            PlaySystemSe(1);
        }
        atn::D2A_Task::Play(mLayouts[0], -1.0f, 0);
        atn::D2A_Task::Play(mLayouts[1], -1.0f, 0);
        atn::D2A_Task::Play(mLayouts[2], -1.0f, 0);
        atn::D2A_Task::Play(mLayouts[3], -1.0f, 0);
        atn::D2A_Task::Play(mLayouts[4], -1.0f, 0);
        atn::D2A_Task::Play(mLayouts[5], -1.0f, 0);
    }
}

void D2ACommonDialog::Draw() {
    if (MenuCommonTask::instance_ != 0 && mState == STATE_YES_NO) {
        char name[64];
        atn::D2ARect rect;
        if (mType == 0) {
            sprintf(name, "cursor_point%d", mCursor + 1);
            rect = mLayouts[3]->GetRect(name);
        } else if (mType == 1) {
            sprintf(name, "cursor_point%d", mCursor);
            rect = mLayouts[4]->GetRect(name);
        }
        MenuCommonTask::instance_->SetCursor(0, 0, &rect, 0);
    }
}

}  // namespace MP
