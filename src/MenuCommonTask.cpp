#include "MenuCommonTask.h"

#include <stdio.h>
#include <string.h>

#include <macros.h>

#include "CampCommon.h"
#include "Config.h"
#include "GameTextList.h"
#include "GameUI.h"
#include "MemoryTag.h"
#include "NewCampPartsBase.h"
#include "atn/Color.h"
#include "atn/D2A_Manager.h"
#include "atn/D2A_Message.h"
#include "atn/D2A_Task.h"
#include "atn/D2A_TaskInstance.h"
#include "atn/D3AnimeInstance.h"
#include "atn/DrawHelper.h"
#include "atn/Font.h"
#include "atn/GraphicsDevice.h"
#include "atn/MindowsFolder.h"
#include "atn/Pad.h"
#include "atn/RenderManager.h"
#include "atn/StringUtil.h"
#include "atn/WordWrap.h"
#include "db/CharaParam.h"
#include "db/Item.h"
#include "std/vector.h"

MenuCommonTask* MenuCommonTask::instance_;

MenuCommonTask* MenuCommonTask::CreateInstance(atn::Task* parent) {
    if (parent != 0 && instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) MenuCommonTask(parent);
    }
    return instance_;
}

MenuCommonTask::MenuCommonTask(atn::Task* parent)
    : atn::Task(parent), mEquipFaceOfs(0.0f, -15.0f), mEquipFaceScl(0.9f, 0.9f), mDescOfs(-7.0f) {
    mIsInfoOpen = 0;
    mCampInfo = atn::D2A_Task::SetTask(this, "/data/d2anime/camp_info.d2a", 0);
    mCampInfo->SetTaskPause(1);
    mIsInfo6Open = 0;
    mCampInfo6 = atn::D2A_Task::SetTask(this, "/data/d2anime/camp_info6.d2a", 0);
    mCampInfo6->SetTaskPause(1);
    mIsFrameInfoShown = 0;
    mFrameInfo = atn::D2A_Task::SetTask(this, "/data/d2anime/camp_info.d2a", 0);
    mFrameInfo->SetTaskPause(1);
    mIsQuestionOpen = 0;
    mCampInfo2 = atn::D2A_Task::SetTask(this, "/data/d2anime/camp_info2.d2a", 1);
    mCampInfo2->SetTaskPause(1);
    mQuestionCursorLayout = atn::D2A_Task::SetTask(this, "/data/d2anime/camp_cursor.d2a", 1);
    mQuestionCursorLayout->SetTaskPause(1);
    mQuestionCursor = 0;
    mCursor3DIndex = -1;
    for (int i = 0; i < CURSOR_MAX; i++) {
        mCursors3D[i] = atn::D3AnimeInstance::SetTask(this, "/data/d2anime/camp_cursor.d2a", 1);
        mCursors3D[i]->SetTaskPause(1);
    }
    for (int i = 0; i < CURSOR_MAX; i++) {
        mCursors[i] = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/camp_cursor.d2a");
        mCursors[i]->SetTaskPause(1);
    }
    mCursorIndex = -1;
    mHelpId = -1;
    mKeepHelpOpen = 0;
    mCampInfoBar = atn::D2A_Task::SetTask(this, "/data/d2anime/camp_info_bar.d2a", 1);
    mCampInfoBar->SetTaskPause(1);
    mTargets.clear();
    mButtonHintNum = 0;
    for (int i = 0; i < BUTTON_MAX; i++) {
        mIsButtonPressed[i] = 0;
        mReactionOpcl[i] = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_abtn_reaction_opcl.d2a", 0);
        mReactionOpcl[i]->SetTaskPause(1);
        mReactionLoop[i] = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_abtn_reaction_loop.d2a", 0);
        mReactionLoop[i]->SetTaskPause(1);
    }
}

MenuCommonTask::~MenuCommonTask() {
    if (instance_ != 0) {
        instance_ = 0;
    }
}

bool MenuCommonTask::Query() {
    if (IsChildTaskAllQueried()) {
        StartLayoutAnime(mCampInfo, 1, 0.0f, 0, -3.0f);
        StartLayoutAnime(mCampInfo6, 1, 0.0f, 0, -3.0f);
        StartLayoutAnime(mFrameInfo, 1, 0.0f, 0, -3.0f);
        StartLayoutAnime(mCampInfo2, 0, 0.0f, 0, 0.0f);
        StartLayoutAnime(mQuestionCursorLayout, 0, 0.0f, 1, 1.0f);
        for (int i = 0; i < CURSOR_MAX; i++) {
            StartLayoutAnime(mCursors3D[i], 0, 0.0f, 1, 1.0f);
        }
        for (int i = 0; i < CURSOR_MAX; i++) {
            mCursors[i]->SetTaskPause(0);
            mCursors[i]->FreezeTask();
        }
        StartLayoutAnime(mCampInfoBar, 1, 0.0f, 0, -1.0f);
        for (int i = 0; i < BUTTON_MAX; i++) {
            StartLayoutAnime(mReactionOpcl[i], 1, 0.0f, 0, 1.0f);
            StartLayoutAnime(mReactionLoop[i], 0, 0.0f, 1, 1.0f);
            mReactionOpcl[i]->FreezeTask();
            mReactionLoop[i]->FreezeTask();
            mIsButtonPressed[i] = 0;
        }

        atn::MindowsFolder* folder = mMindowsFolder.CreateFolder("MenuCommon");
        folder->AddVector2("EquipFace Ofs", &mEquipFaceOfs, -1000.0f, 1000.0f, 1.0f, 0, 0);
        folder->AddVector2("EquipFace Scl", &mEquipFaceScl, -1000.0f, 1000.0f, 1.0f, 0, 0);
        folder->AddFloat("4:3 Desc Ofs", &mDescOfs, -1000.0f, 1000.0f, 1.0f, 0, 0);
        return true;
    }
    return false;
}

void MenuCommonTask::Show() {
    mIsInfoOpen = 0;
    mIsInfo6Open = 0;
    mIsQuestionOpen = 0;
    mQuestionCursor = 0;
    MeltTask();
}

void MenuCommonTask::Hide() {
    for (int i = 0; i < CURSOR_MAX; i++) {
        mCursors3D[i]->SetVisible(0);
    }
    mCursor3DIndex = -1;
    for (int i = 0; i < CURSOR_MAX; i++) {
        mCursors[i]->FreezeTask();
    }
    mCursorIndex = -1;
    mIsInfoOpen = 0;
    mIsInfo6Open = 0;
    mCampInfo->SetTimer(0.0f);
    mCampInfo->SetTimerStep(-6.0f);
    mCampInfo6->SetTimer(0.0f);
    mCampInfo6->SetTimerStep(-6.0f);
    mIsFrameInfoShown = 0;
    mFrameInfo->SetTimer(0.0f);
    mFrameInfo->SetTimerStep(-6.0f);
    mIsQuestionOpen = 0;
    mQuestionCursor = 0;
    mCampInfo2->SetTimer(0.0f);
    mCampInfo2->SetTimerStep(-1.0f);
    mHelpId = -1;
    mKeepHelpOpen = 0;
    mCampInfoBar->SetTimer(0.0f);
    mCampInfoBar->SetTimerStep(-1.0f);
    for (int i = 0; i < BUTTON_MAX; i++) {
        mReactionOpcl[i]->SetTimer(0.0f);
        mReactionOpcl[i]->FreezeTask();
        mReactionLoop[i]->SetTimer(0.0f);
        mReactionLoop[i]->FreezeTask();
        mIsButtonPressed[i] = 0;
    }
    FreezeTask();
}

void MenuCommonTask::HideWithoutCursor() {
    mIsInfoOpen = 0;
    mIsInfo6Open = 0;
    mCampInfo->SetTimer(0.0f);
    mCampInfo->SetTimerStep(-6.0f);
    mCampInfo6->SetTimer(0.0f);
    mCampInfo6->SetTimerStep(-6.0f);
    mIsFrameInfoShown = 0;
    mFrameInfo->SetTimer(0.0f);
    mFrameInfo->SetTimerStep(-6.0f);
    mIsQuestionOpen = 0;
    mQuestionCursor = 0;
    mCampInfo2->SetTimer(0.0f);
    mCampInfo2->SetTimerStep(-1.0f);
    mHelpId = -1;
    mKeepHelpOpen = 0;
    mCampInfoBar->SetTimer(0.0f);
    mCampInfoBar->SetTimerStep(-1.0f);
    for (int i = 0; i < BUTTON_MAX; i++) {
        mReactionOpcl[i]->SetTimer(0.0f);
        mReactionOpcl[i]->FreezeTask();
        mReactionLoop[i]->SetTimer(0.0f);
        mReactionLoop[i]->FreezeTask();
        mIsButtonPressed[i] = 0;
    }
}

void MenuCommonTask::Execute() {
    mTargets.clear();
    mIsDecided = 0;
    const atn::Pad* pad = atn::Pad::instance_;
    if (mIsInfoOpen != 0) {
        if (mCampInfo->IsFinished()) {
            if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A) || pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
                mIsDecided = 1;
            }
        }
    } else if (mIsInfo6Open != 0) {
        if (mCampInfo6->IsFinished()) {
            if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A) || pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
                mIsDecided = 1;
            }
        }
    } else if (mIsQuestionOpen != 0) {
        if (mCampInfo2->IsFinished()) {
            if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
                mIsDecided = 1;
            } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
                mQuestionCursor = 1;
                mIsDecided = 1;
            } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_UP) ||
                       pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_UP) ||
                       pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_DOWN) ||
                       pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_DOWN)) {
                mQuestionCursor = !mQuestionCursor;
                PlaySystemSe(3);
            }
        }
    }
}

void MenuCommonTask::Draw() {
    char name[64];

    if (mIsDecided != 0) {
        mIsQuestionOpen = 0;
        mIsInfoOpen = 0;
        mIsInfo6Open = 0;
    }
    if (mIsInfoOpen != 0) {
        mCampInfo->SetTimerStep(3.0f);
    } else {
        mCampInfo->SetTimerStep(-3.0f);
    }
    if (mIsInfo6Open != 0) {
        mCampInfo6->SetTimerStep(3.0f);
    } else {
        mCampInfo6->SetTimerStep(-3.0f);
    }
    if (mIsFrameInfoShown != 0) {
        mFrameInfo->SetTimerStep(3.0f);
    } else {
        mFrameInfo->SetTimerStep(-3.0f);
    }
    mIsFrameInfoShown = 0;

    mQuestionCursorLayout->FreezeTask();
    if (mIsQuestionOpen != 0) {
        mCampInfo2->SetTimerStep(1.0f);
        if (mCampInfo2->IsFinished() && mQuestionCursorLayout != 0) {
            mQuestionCursorLayout->MeltTask();
            sprintf(name, "cursor_point%d", mQuestionCursor + 1);
            atn::D2ARect rect = mCampInfo2->GetRect(name);
            mQuestionCursorLayout->GetVars().SetVariablePos("cursor_pos", rect.mX, 0);
            mQuestionCursorLayout->GetVars().SetVariablePos("cursor_pos", rect.mY, 1);
            mQuestionCursorLayout->GetVars().SetVariablePos("cursor_pos", rect.mZ, 4);
            mQuestionCursorLayout->GetVars().SetVariableFloat("wRate", rect.mWidth);
            mQuestionCursorLayout->GetVars().SetVariableFloat("hRate", rect.mHeight);
        }
    } else {
        mCampInfo2->SetTimerStep(-1.0f);
    }

    for (int i = 0; i < CURSOR_MAX; i++) {
        mCursors3D[i]->SetVisible(i <= mCursor3DIndex);
    }
    mCursor3DIndex = -1;
    for (int i = 0; i < CURSOR_MAX; i++) {
        if (i <= mCursorIndex) {
            mCursors[i]->MeltTask();
        } else {
            mCursors[i]->FreezeTask();
        }
    }
    mCursorIndex = -1;

    mCampInfoBar->SetTimerStep(-1.0f);
    if (mHelpId >= 0) {
        mCampInfoBar->SetTimerStep(1.0f);
    }
    if (mKeepHelpOpen != 0) {
        if (mCampInfoBar->GetTimer() >= 9.0f) {
            mCampInfoBar->SetTimer(9.0f);
        }
    } else {
        if (mCampInfoBar->GetTimer() >= 10.0f) {
            mCampInfoBar->SetTimer(10.0f);
        }
    }
    mHelpId = -1;
    mKeepHelpOpen = 0;
    if (atn::GraphicsDevice::instance_->GetAspect() < 1.5f) {
        mCampInfoBar->GetVars().SetVariableFloat("ofs", mDescOfs);
    } else {
        mCampInfoBar->GetVars().SetVariableFloat("ofs", 0.0f);
    }

    for (int i = 0; i < BUTTON_MAX; i++) {
        bool isShown = i < mButtonHintNum;
        mReactionOpcl[i]->FreezeTask();
        mReactionLoop[i]->FreezeTask();
        if (isShown) {
            if (mReactionOpcl[i]->GetTimer() >= 8.0f) {
                mReactionOpcl[i]->SetTimer(8.0f);
                if (mIsButtonPressed[i] != 0) {
                    mReactionOpcl[i]->MeltTask();
                } else {
                    mReactionLoop[i]->MeltTask();
                }
            } else {
                mReactionOpcl[i]->MeltTask();
            }
        } else if (mReactionOpcl[i]->IsFinished() || mReactionOpcl[i]->GetTimer() <= 0.0f) {
            mReactionOpcl[i]->SetTimer(0.0f);
            mReactionLoop[i]->SetTimer(0.0f);
        } else {
            mReactionOpcl[i]->MeltTask();
        }
        mIsButtonPressed[i] = 0;
    }
    mButtonHintNum = 0;
}

void StartTextLayout(atn::D2A_Task* task, float timer, int, float step, int loop) {
    if (task != 0) {
        task->SetTaskPause(0);
        task->SetLoop(loop);
        task->SetTimerStep(step);
        task->SetTimer(timer);
        task->mData.mTextCallback = ColorMarkedText;
    }
}

void PlayLayout(MenuCommonTask::Layout* task, float timer, int, float step, int loop) {
    if (task != 0) {
        task->SetTaskPause(0);
        task->SetLoop(loop);
        task->SetStep(step);
        task->SetTimer(timer);
        atn::D2A_Data* data = task->GetData();
        data->mTextCallback = ColorMarkedText;
    }
}

void StartLayout(atn::D2A_Task* task, float timer, int, float step, int loop) {
    if (task != 0) {
        task->SetTaskPause(0);
        task->SetLoop(loop);
        task->SetTimerStep(step);
        task->SetTimer(timer);
    }
}

void StartInstanceLayout(MenuCommonTask::Layout* task, float timer, int, float step, int loop) {
    if (task != 0) {
        task->SetTaskPause(0);
        task->SetLoop(loop);
        task->SetStep(step);
        task->SetTimer(timer);
    }
}

void ColorMarkedText(atn::D2A_Common* part, atn::Color* color, atn::Color* shadowColor) {
    atn::D2A_Manager* manager = atn::D2A_Manager::instance_;
    if (manager != 0 && MenuCommonTask::instance_ != 0) {
        if (manager->mDrawInstance != 0) {
            MenuCommonTask::instance_->ColorInstanceText(manager->mDrawInstance, part, color, shadowColor);
        } else if (manager->mDrawTask != 0) {
            MenuCommonTask::instance_->ColorTaskText(manager->mDrawTask, part, color, shadowColor);
        }
    }
}

void MenuCommonTask::SetHelp(const wchar_t* text, int keepOpen) {
    if (text != 0) {
        std::vector<std::wstring> lines;
        WrapTextLines(lines, text, 100000.0f, 16.0f, true, 1, 0.0f, 0);
        while (lines.size() < HELP_LINE_MAX) {
            lines.push_back(L"");
        }
        SetHelpLines(0, lines[0].c_str(), lines[1].c_str(), lines[2].c_str());
        mKeepHelpOpen = keepOpen;
    }
}

float MenuCommonTask::GetInfoBarOffset() {
    return -10.4f * (10.0f - mCampInfoBar->GetTimer());
}

float MenuCommonTask::GetOpenRate() {
    return mCampInfoBar->GetTimer() / 10.0f;
}

void MenuCommonTask::OpenMessage(const wchar_t* text) {
    mCampInfo->GetVars().SetVariableString("warning_msg", text);
    mIsInfoOpen = 1;
}

void MenuCommonTask::SetWarningMessage(const wchar_t* text) {
    mCampInfo6->GetVars().SetVariableString("warning_msg", text);
    mIsInfo6Open = 1;
}

void MoveListCursor(int* cursor, int num, int, int isLoop, int sound) {
    if (num > 0) {
        const atn::Pad* pad = atn::Pad::instance_;
        int old = *cursor;
        if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_UP) || pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_UP)) {
            if (--*cursor < 0) {
                if (isLoop) {
                    *cursor = num - 1;
                } else {
                    *cursor = 0;
                }
            }
        } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_DOWN) ||
                   pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_DOWN)) {
            if (++*cursor >= num) {
                if (isLoop) {
                    *cursor = 0;
                } else {
                    *cursor = num - 1;
                }
            }
        }
        if (*cursor != old) {
            PlaySystemSe(sound);
        }
    }
}

void MoveListCursor(int* cursor, int* scroll, int num, int rowNum, int, int sound) {
    if (num > 0) {
        const atn::Pad* pad;
        int old = *cursor;
        int scrollMax = num - rowNum < 0 ? 0 : num - rowNum;
        int isTop = old == *scroll;
        int isBottom;
        if (rowNum >= num) {
            isBottom = old == *scroll + num - 1;
        } else {
            isBottom = old == *scroll + rowNum - 1;
        }
        pad = atn::Pad::instance_;
        if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_UP) || pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_UP)) {
            --*cursor;
            if (isTop) {
                --*scroll;
            }
            if (*cursor < 0) {
                *cursor = num - 1;
                *scroll = scrollMax;
            }
        } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_DOWN) ||
                   pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_DOWN)) {
            ++*cursor;
            if (isBottom) {
                ++*scroll;
            }
            if (*cursor >= num) {
                *cursor = 0;
                *scroll = 0;
            }
        } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_LEFT) ||
                   pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_LEFT)) {
            if (*cursor == 0) {
                *cursor = num - 1;
                *scroll = scrollMax;
            } else {
                *cursor -= rowNum;
                *scroll -= rowNum;
                if (*scroll < 0) {
                    *scroll = 0;
                }
                if (*cursor < 0) {
                    *cursor = 0;
                    *scroll = 0;
                }
            }
        } else if (pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_RIGHT) ||
                   pad->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_RIGHT)) {
            if (*cursor == num - 1) {
                *cursor = 0;
                *scroll = 0;
            } else {
                *cursor += rowNum;
                *scroll += rowNum;
                if (*scroll > scrollMax) {
                    *scroll = scrollMax;
                }
                if (*cursor >= num) {
                    *cursor = num - 1;
                    *scroll = scrollMax;
                }
            }
        }
        if (*cursor != old) {
            PlaySystemSe(sound);
        }
    }
}

void SetScrollBar(atn::D2A_Task* task, int index, int num, int rowNum) {
    SetScrollBarMain(task, index, num, rowNum);
}

void SetScrollBarMain(atn::D2A_Task* task, int index, int num, int rowNum) {
    if (task != 0) {
        task->GetVars().SetVariableColor("col0001", 0.0f, 0);
        if (num > rowNum) {
            task->GetVars().SetVariableColor("col0001", 255.0f, 0);
            atn::d2a::VarFloat* var = task->GetVariableFloat("s_hightMax");
            if (var != 0) {
                float heightMax = var->mKeys[0].GetKeyValue(0);
                float unit = heightMax / num;
                float pages = MIN(heightMax, (float)num / rowNum);
                float height = MIN(heightMax, heightMax / pages);
                if (height < 12.0f) {
                    heightMax -= 12.0f - height;
                    height = 12.0f;
                    unit = heightMax / num;
                }
                task->GetVars().SetVariableFloat("hight", height);
                task->GetVars().SetVariableFloat("hightUnit", unit);
                task->GetVars().SetVariableFloat("index", index);
            }
        }
    }
}

void SetScrollBar(MenuCommonTask::Layout* task, int index, int num, int rowNum) {
    SetScrollBarMain(task, index, num, rowNum);
}

void SetScrollBarMain(MenuCommonTask::Layout* task, int index, int num, int rowNum) {
    if (task != 0) {
        task->SetVariableColor("col0001", 0.0f, 0);
        if (num > rowNum) {
            task->SetVariableColor("col0001", 255.0f, 0);
            atn::d2a::VarFloat* var = task->GetVariableFloat("s_hightMax");
            if (var != 0) {
                float heightMax = var->mKeys[0].GetKeyValue(0);
                float unit = heightMax / num;
                float pages = MIN(heightMax, (float)num / rowNum);
                float height = MIN(heightMax, heightMax / pages);
                if (height < 12.0f) {
                    heightMax -= 12.0f - height;
                    height = 12.0f;
                    unit = heightMax / num;
                }
                task->SetVariableFloat("hight", height);
                task->SetVariableFloat("hightUnit", unit);
                task->SetVariableFloat("index", index);
            }
        }
    }
}

static void SetFaceUv(atn::D2A_Task* task, const db::CharaIdTable* chara, int columnNum, int rowNum) {
    atn::Vector4 uv(0.0f, 0.0f, 0.0f, 0.0f);
    // BUG: the numbers start at 1, so the last face is left out.
    if (chara != 0 && chara->mFaceNo > 0 && chara->mFaceNo < columnNum * rowNum) {
        int x;
        int y;
        int faceIndex = chara->mFaceNo - 1;
        x = faceIndex % 4;
        y = faceIndex / 4;
        uv = atn::Vector4(1.0f / columnNum * x, 1.0f / rowNum * y, 1.0f / columnNum * (x + 1), 1.0f / rowNum * (y + 1));
    }
    task->SetVariableUv("faceUV", uv);
    task->SetVariableUv("faceMUV", uv);
    task->SetVariableUv("faceSubUV", uv);
    task->SetVariableUv("faceSubMUV", uv);
}

void SetFaceTexture(atn::D2A_Task* task, const db::CharaIdTable* chara, int columnNum, int rowNum) {
    SetFaceUv(task, chara, columnNum, rowNum);
}

void SetFaceTexture(MenuCommonTask::Layout* task, int playerType, int columnNum, int rowNum) {
    const db::CharaIdTable* chara = GetCharaIdTableFromPlayerType(playerType);
    atn::Vector4 uv(0.0f, 0.0f, 0.0f, 0.0f);
    // BUG: the numbers start at 1, so the last face is left out.
    if (chara != 0 && chara->mFaceNo > 0 && chara->mFaceNo < columnNum * rowNum) {
        int faceIndex = chara->mFaceNo - 1;
        int x = faceIndex % 4;
        int y = faceIndex / 4;
        uv = atn::Vector4(1.0f / columnNum * x, 1.0f / rowNum * y, 1.0f / columnNum * (x + 1), 1.0f / rowNum * (y + 1));
    }
    task->SetVariableUv("faceUV", uv);
    task->SetVariableUv("faceMUV", uv);
    task->SetVariableUv("faceSubUV", uv);
    task->SetVariableUv("faceSubMUV", uv);
}

void MenuCommonTask::SetCursor3D(atn::D2A_Task* task, const char* name, const atn::Matrix3x4& matrix, float x, float y,
                                 float width, float height, float z, int isDecided) {
    mCursor3DIndex++;
    if (0 <= mCursor3DIndex && mCursor3DIndex < CURSOR_MAX) {
        atn::D3AnimeInstance*& cursor = mCursors3D[mCursor3DIndex];
        if (cursor != 0) {
            cursor->SetMatrix(matrix);
            cursor->CalcMatrix();
            cursor->GetModel()->SetVariablePos("cursor_pos", x, 0);
            cursor->GetModel()->SetVariablePos("cursor_pos", y, 1);
            cursor->GetModel()->SetVariablePos("cursor_pos", z, 4);
            cursor->GetModel()->SetVariableFloat("wRate", width);
            cursor->GetModel()->SetVariableFloat("hRate", height);
            if (isDecided) {
                float timer = cursor->GetModel()->GetLastFrame() - 2.0f;
                cursor->GetModel()->SetTimer(timer);
            }
        }
    }
    MarkText(task, name);
}

void MenuCommonTask::SetCursor3D(Layout* task, const char* name, const atn::Matrix3x4& matrix, float x, float y,
                                 float width, float height, float z, int isDecided) {
    mCursor3DIndex++;
    if (0 <= mCursor3DIndex && mCursor3DIndex < CURSOR_MAX) {
        atn::D3AnimeInstance*& cursor = mCursors3D[mCursor3DIndex];
        if (cursor != 0) {
            cursor->SetMatrix(matrix);
            cursor->CalcMatrix();
            cursor->GetModel()->SetVariablePos("cursor_pos", x, 0);
            cursor->GetModel()->SetVariablePos("cursor_pos", y, 1);
            cursor->GetModel()->SetVariablePos("cursor_pos", z, 4);
            cursor->GetModel()->SetVariableFloat("wRate", width);
            cursor->GetModel()->SetVariableFloat("hRate", height);
            if (isDecided) {
                float timer = cursor->GetModel()->GetLastFrame() - 2.0f;
                cursor->GetModel()->SetTimer(timer);
            }
        }
    }
    MarkText(task, name);
}

void MenuCommonTask::SetCursor(atn::D2A_Task* task, const char* name, const atn::D2ARect* rect, int isDecided) {
    if (mCursorIndex + 1 < CURSOR_MAX) {
        mCursorIndex++;
        if (mCursors[mCursorIndex] != 0) {
            mCursors[mCursorIndex]->SetVariablePos("cursor_pos", rect->mX, 0);
            mCursors[mCursorIndex]->SetVariablePos("cursor_pos", rect->mY, 1);
            mCursors[mCursorIndex]->SetVariablePos("cursor_pos", rect->mZ, 4);
            mCursors[mCursorIndex]->SetVariableFloat("wRate", rect->mWidth);
            mCursors[mCursorIndex]->SetVariableFloat("hRate", rect->mHeight);
            if (isDecided) {
                mCursors[mCursorIndex]->SetTimer(mCursors[mCursorIndex]->GetLastFrame() - 2.0f);
            }
        }
    }
    MarkText(task, name);
}

void MenuCommonTask::SetLayoutCursor(Layout* task, const char* name, const atn::D2ARect* rect, int isDecided) {
    if (mCursorIndex + 1 < CURSOR_MAX) {
        mCursorIndex++;
        if (mCursors[mCursorIndex] != 0) {
            mCursors[mCursorIndex]->SetVariablePos("cursor_pos", rect->mX, 0);
            mCursors[mCursorIndex]->SetVariablePos("cursor_pos", rect->mY, 1);
            mCursors[mCursorIndex]->SetVariablePos("cursor_pos", rect->mZ, 4);
            mCursors[mCursorIndex]->SetVariableFloat("wRate", rect->mWidth);
            mCursors[mCursorIndex]->SetVariableFloat("hRate", rect->mHeight);
            if (isDecided) {
                mCursors[mCursorIndex]->SetTimer(mCursors[mCursorIndex]->GetLastFrame() - 2.0f);
            }
        }
    }
    MarkText(task, name);
}

void MenuCommonTask::SetTextCursor(atn::D2A_Task* task, const char* name, int isDecided) {
    if (task == 0 || name == 0) {
        return;
    }
    atn::D2A_Common* part = task->mData.GetPart(atn::crc32(name));
    if (part == 0 || part->mType != atn::PART_MESSAGE) {
        return;
    }
    atn::D2A_Message* message = static_cast<atn::D2A_Message*>(part);
    atn::D2ARect rect = task->GetRect(name);
    float width = atn::Font::instance_->GetFontSizeUnicode(rect.mWidth, message->mText.GetValue(0, 0).c_str(),
                                                           true, message->mLang, 0.0f);
    if (message->mAlign == atn::D2A_Message::ALIGN_CENTER) {
        rect.mX -= width * 0.5f + 1.0f;
    } else if (message->mAlign == atn::D2A_Message::ALIGN_RIGHT) {
        rect.mX -= width + 1.0f;
    } else {
        rect.mX -= 1.0f;
    }
    rect.mWidth = 0.01f * (width + 1.0f + 1.0f);
    rect.mHeight = 0.01f * rect.mHeight;
    rect.mZ -= 10.0f;
    instance_->SetCursor(task, name, &rect, isDecided);
}

void MenuCommonTask::MarkText(atn::D2A_Task* task, const char* name) {
    if (task == 0 || mTargets.full()) {
        return;
    }
    Target target;
    target.mTask = task;
    if (name != 0) {
        strcpy(target.mName, name);
    }
    mTargets.push_back(target);
}

void MenuCommonTask::SetHelpDepth(float z) {
    mCampInfoBar->GetVars().SetVariablePos("pos0015", z, 4);
}

void MenuCommonTask::SetHelpLines(int id, const wchar_t* line0, const wchar_t* line1, const wchar_t* line2) {
    mHelpId = id;
    mCampInfoBar->GetVars().SetVariableString("desc0", line0 != 0 ? line0 : L"");
    mCampInfoBar->GetVars().SetVariableString("desc1", line1 != 0 ? line1 : L"");
    mCampInfoBar->GetVars().SetVariableString("desc2", line2 != 0 ? line2 : L"");
    mCampInfoBar->GetVars().SetVariableString("desc3", L"");
}

// Button hint, sizeof 0x28. The names are descriptive.
struct ButtonHint {
    float mWideX;        // +0x00, position on a 16:9 screen
    float mWideY;        // +0x04
    float mX;            // +0x08, position on a 4:3 screen
    float mY;            // +0x0C
    float mZ;            // +0x10
    float mIsCross;      // +0x14
    wchar_t mButton[4];  // +0x18, letter of the button in the font
    int mKey;            // +0x20, CharaPadData::ACTION_, for GetButtonUv
    int mText;           // +0x24, for GetMenuText
};

static const ButtonHint sButtonHints[MenuCommonTask::BUTTON_HINT_NUM] = {
    {570.0f, 407.0f, 560.0f, 395.0f, 0.0f, 0.0f, L"c", CharaPadData::ACTION_BUTTON_C, 10070},
    {570.0f, 407.0f, 560.0f, 395.0f, 0.0f, 0.0f, L"c", CharaPadData::ACTION_BUTTON_C, 10071},
    {570.0f, 407.0f, 560.0f, 395.0f, 0.0f, 0.0f, L"c", CharaPadData::ACTION_BUTTON_C, 10072},
    {70.0f, 407.0f, 80.0f, 395.0f, 0.0f, 0.0f, L"c", CharaPadData::ACTION_BUTTON_C, 10073},
    {570.0f, 407.0f, 560.0f, 395.0f, 0.0f, 0.0f, L"a", CharaPadData::ACTION_DECIDE, 10076},
    {570.0f, 407.0f, 560.0f, 395.0f, 0.0f, 0.0f, L"b", CharaPadData::ACTION_CANCEL, 10074},
    {570.0f, 407.0f, 560.0f, 395.0f, -1000.0f, 0.0f, L"a", CharaPadData::ACTION_DECIDE, 107},
    {570.0f, 407.0f, 560.0f, 395.0f, -1000.0f, 0.0f, L"+", CharaPadData::ACTION_EVENT_SKIP_DECIDE, 107},
    {570.0f, 407.0f, 560.0f, 395.0f, 0.0f, 0.0f, L"a", CharaPadData::ACTION_DECIDE, 10036},
    {570.0f, 407.0f, 560.0f, 395.0f, 0.0f, 0.0f, L"a", CharaPadData::ACTION_DECIDE, 10075},
    {570.0f, 407.0f, 560.0f, 395.0f, 0.0f, 0.0f, L"a", CharaPadData::ACTION_DECIDE, 107},
    {70.0f, 407.0f, 80.0f, 395.0f, 0.0f, 0.0f, L"b", CharaPadData::ACTION_CANCEL, 10074},
    {570.0f, 407.0f, 560.0f, 395.0f, 0.0f, 0.0f, L"a", CharaPadData::ACTION_DECIDE, 10077},
    {570.0f, 407.0f, 560.0f, 395.0f, 0.0f, 0.0f, L"a", CharaPadData::ACTION_DECIDE, 10078},
    {570.0f, 407.0f, 560.0f, 395.0f, -1000.0f, 0.0f, L"a", CharaPadData::ACTION_DECIDE, 107},
    {570.0f, 407.0f, 560.0f, 395.0f, 0.0f, 0.0f, L"a", CharaPadData::ACTION_DECIDE, 23},
    {570.0f, 407.0f, 560.0f, 395.0f, 0.0f, 0.0f, L"a", CharaPadData::ACTION_BUTTON_Z, 10079},
};

void MenuCommonTask::AddButtonHint(int no, atn::Vector3 offset, int isPressed) {
    if (no < 0 || BUTTON_HINT_NUM <= no) {
        return;
    }
    if (mButtonHintNum < BUTTON_MAX) {
        int isWide = atn::GraphicsDevice::instance_->mIsWide;
        const ButtonHint& hint = sButtonHints[no];
        float x = isWide != 0 ? hint.mWideX : hint.mX;
        float y = isWide != 0 ? hint.mWideY : hint.mY;
        mIsButtonPressed[mButtonHintNum] = isPressed;

        mReactionOpcl[mButtonHintNum]->GetVars().SetVariablePos("basePos", x + offset.x, 0);
        mReactionOpcl[mButtonHintNum]->GetVars().SetVariablePos("basePos", y + offset.y, 1);
        mReactionOpcl[mButtonHintNum]->GetVars().SetVariablePos("basePos", hint.mZ, 4);
        mReactionOpcl[mButtonHintNum]->GetVars().SetVariableFloat("crossOn", hint.mIsCross);
        mReactionOpcl[mButtonHintNum]->SetVariableUv("btnUv", Config::instance_->GetKeyInput().GetButtonUv(hint.mKey));
        mReactionOpcl[mButtonHintNum]->SetVariableUv("btnUvMask",
                                                     Config::instance_->GetKeyInput().GetButtonUv(hint.mKey));
        mReactionOpcl[mButtonHintNum]->GetVars().SetVariableString("buttonStr", hint.mButton);
        mReactionOpcl[mButtonHintNum]->GetVars().SetVariableString("action_name", GetMenuText(0, hint.mText));

        mReactionLoop[mButtonHintNum]->GetVars().SetVariablePos("basePos", x + offset.x, 0);
        mReactionLoop[mButtonHintNum]->GetVars().SetVariablePos("basePos", y + offset.y, 1);
        mReactionLoop[mButtonHintNum]->GetVars().SetVariablePos("basePos", hint.mZ, 4);
        mReactionLoop[mButtonHintNum]->GetVars().SetVariableFloat("crossOn", hint.mIsCross);
        mReactionLoop[mButtonHintNum]->SetVariableUv("btnUv", Config::instance_->GetKeyInput().GetButtonUv(hint.mKey));
        mReactionLoop[mButtonHintNum]->SetVariableUv("btnUvMask",
                                                     Config::instance_->GetKeyInput().GetButtonUv(hint.mKey));
        mReactionLoop[mButtonHintNum]->GetVars().SetVariableString("buttonStr", hint.mButton);
        mReactionLoop[mButtonHintNum]->GetVars().SetVariableString("action_name", GetMenuText(0, hint.mText));

        if (no == BUTTON_HINT_SKIP || no == BUTTON_HINT_SKIP_DECIDE) {
            mReactionOpcl[mButtonHintNum]->SetLayer(atn::RenderManager::LAYER_DEBUG);
            mReactionLoop[mButtonHintNum]->SetLayer(atn::RenderManager::LAYER_DEBUG);
        } else {
            mReactionOpcl[mButtonHintNum]->SetLayer(atn::RenderManager::LAYER_2D_OBJECT);
            mReactionLoop[mButtonHintNum]->SetLayer(atn::RenderManager::LAYER_2D_OBJECT);
        }
        mButtonHintNum++;
    }
}

void MenuCommonTask::SetCheckMessage(int no, int isYes) {
    if (mCampInfo2 != 0) {
        switch (no) {
        case 0:
            mCampInfo2->GetVars().SetVariableString("check_msg", GetMenuText(1, ID_CAMP_MOVE_MAP));
            break;
        case 1:
            mCampInfo2->GetVars().SetVariableString("check_msg", GetMenuText(1, ID_CAMP_EXIT_GAME));
            break;
        case 2:
            mCampInfo2->GetVars().SetVariableString("check_msg", GetMenuText(1, ID_CAMP_CONTINUE));
            break;
        case 3:
            mCampInfo2->GetVars().SetVariableString("check_msg", GetMenuText(1, ID_CAMP_SAVE_COLORSET));
            break;
        case 4:
            mCampInfo2->GetVars().SetVariableString("check_msg", GetMenuText(1, ID_CAMP_LOAD_COLORSET));
            break;
        case 7:
            mCampInfo2->GetVars().SetVariableString("check_msg", GetMenuText(1, ID_CAMP_EQUIP_MAX));
            break;
        case 8:
            mCampInfo2->GetVars().SetVariableString("check_msg", GetMenuText(1, ID_CAMP_OPTION_DEFAULT));
            break;
        case 9:
            mCampInfo2->GetVars().SetVariableString("check_msg", GetMenuText(1, ID_CAMP_END_TRAINING));
            break;
        case 10:
            mCampInfo2->GetVars().SetVariableString("check_msg", GetMenuText(1, ID_CAMP_END_REVISIT));
            break;
        default:
            mCampInfo2->GetVars().SetVariableString("check_msg", GameTextList::instance_->GetText(ID_OVERWRITE));
            break;
        }
        mIsQuestionOpen = 1;
        mQuestionCursor = isYes ? 0 : 1;
    }
}

void MenuCommonTask::ShowFrameInfo(const wchar_t* text) {
    mFrameInfo->GetVars().SetVariableString("warning_msg", text);
    mIsFrameInfoShown = 1;
}

// Gives a text in one of the four usual colors the color of a selected text.
static void SetMarkedColor(atn::Color* color, atn::Color* shadowColor) {
    if (color != 0) {
        unsigned int alpha = color->ToArgb() & 0xFF000000;
        unsigned int rgb = color->ToArgb() & 0x00FFFFFF;
        if (rgb == atn::Color(30.0f / 255.0f, 30.0f / 255.0f, 30.0f / 255.0f, 0.0f).ToArgb() ||
            rgb == atn::Color(200.0f / 255.0f, 200.0f / 255.0f, 200.0f / 255.0f, 0.0f).ToArgb() ||
            rgb == atn::Color(1.0f, 1.0f, 1.0f, 0.0f).ToArgb() ||
            rgb == atn::Color(215.0f / 255.0f, 224.0f / 255.0f, 234.0f / 255.0f, 0.0f).ToArgb()) {
            if (GameUI::instance_ != 0) {
                color->Set(alpha | GameUI::instance_->mOnCursor.ToArgb());
            }
            if (shadowColor != 0 && GameUI::instance_ != 0) {
                shadowColor->Set(GameUI::instance_->mOnCursorShadow.ToArgb());
            }
        }
    }
}

void MenuCommonTask::ColorTaskText(atn::Task* task, atn::D2A_Common* part, atn::Color* color, atn::Color* shadowColor) {
    if (task == 0 || part == 0) {
        return;
    }
    bool isMarked = false;
    for (unsigned int i = 0; i < mTargets.size(); i++) {
        const Target& target = mTargets[i];
        if (target.mTask == task) {
            if (target.mName[0] == '\0') {
                if ((part->mFlags & 2) == 2) {
                    isMarked = true;
                }
            } else if (part->GetCrc() == atn::crc32(target.mName)) {
                isMarked = true;
            }
        }
    }
    if (isMarked) {
        SetMarkedColor(color, shadowColor);
    }
}

void MenuCommonTask::ColorInstanceText(atn::Task* task, atn::D2A_Common* part, atn::Color* color,
                                       atn::Color* shadowColor) {
    if (task == 0 || part == 0) {
        return;
    }
    bool isMarked = false;
    for (unsigned int i = 0; i < mTargets.size(); i++) {
        const Target& target = mTargets[i];
        if (target.mInstance == task) {
            if (target.mName[0] == '\0') {
                if ((part->mFlags & 2) == 2) {
                    isMarked = true;
                }
            } else if (part->GetCrc() == atn::crc32(target.mName)) {
                isMarked = true;
            }
        }
    }
    if (isMarked) {
        SetMarkedColor(color, shadowColor);
    }
}

void MenuCommonTask::DrawItemName(int itemId) {
    const db::Item* item = db::GetItem(itemId);
    if (item != 0) {
        wchar_t text[128];
        float y = 120.0f;
        atn::swprintf(text, GameTextList::instance_->GetText(ID_ITEM_NAME), item->mName);
        float width = atn::Font::instance_->GetFontSizeUnicode(14.0f, text, true, 1, 0.0f);
        atn::DrawHelper::instance_->DrawFontU(590.0f - width, y, 0.0f, 14.0f, 14.0f, text, 0xFFFFFFFF, true, 1, 0.0f,
                                              false, 0, 0.0f, 0.0f, 0xFF000000);
    }
}
