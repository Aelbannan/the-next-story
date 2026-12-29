#include "CampSaveLoad.h"

#include <macros.h>
#include <revolution/OS.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

#include "CampCommon.h"
#include "Config.h"
#include "GameLoadBackground.h"
#include "GameLoadTask.h"
#include "GameSaveBackground.h"
#include "GameSaveData.h"
#include "GameTask.h"
#include "GameTextList.h"
#include "MenuCommonTask.h"
#include "MenuSaveTask.h"
#include "MenuLoadTask.h"
#include "TutorialPopup.h"
#include "atn/Csv.h"
#include "atn/D2A_Common.h"
#include "atn/D2A_Task.h"
#include "atn/DrawHelper.h"
#include "atn/File.h"
#include "atn/Font.h"
#include "atn/GraphicsDevice.h"
#include "atn/Pad.h"
#include "atn/StringUtil.h"
#include "db/MapTable.h"

int gSavedSlot = -1;
MenuSaveTask* MenuSaveTask::instance_;
MenuLoadTask* MenuLoadTask::instance_;

// The key depends on the controller.
static inline int IsPressDelete() {
    if (atn::Pad::instance_ == 0) {
        return 0;
    }
    return atn::Pad::instance_->IsClassicController(atn::Pad::PORT_0)
               ? atn::Pad::IsPress(atn::Pad::KEY_PLUS_2)
               : atn::Pad::IsPress(atn::Pad::KEY_MINUS_2);
}

static inline bool IsRepeatUp() {
    bool result = atn::Pad::IsRepeat(atn::Pad::KEY_UP);
    if (!result) {
        result = atn::Pad::IsRepeat(atn::Pad::KEY_STICK_UP);
    }
    return result;
}

static inline bool IsRepeatDown() {
    bool result = atn::Pad::IsRepeat(atn::Pad::KEY_DOWN);
    if (!result) {
        result = atn::Pad::IsRepeat(atn::Pad::KEY_STICK_DOWN);
    }
    return result;
}

static inline bool IsRepeatRight() {
    bool result = atn::Pad::IsRepeat(atn::Pad::KEY_RIGHT);
    if (!result) {
        result = atn::Pad::IsRepeat(atn::Pad::KEY_STICK_RIGHT);
    }
    return result;
}

static inline bool IsRepeatLeft() {
    bool result = atn::Pad::IsRepeat(atn::Pad::KEY_LEFT);
    if (!result) {
        result = atn::Pad::IsRepeat(atn::Pad::KEY_STICK_LEFT);
    }
    return result;
}

// 0x8011770C
MenuSaveTask* MenuSaveTask::SetTask(atn::Task* parent) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) MenuSaveTask(parent);
    }
    return instance_;
}

// Inlined in SetTask.
MenuSaveTask::MenuSaveTask(atn::Task* parent) : CampSaveLoad(parent) {
    mIsLoad = 0;
    mSelect = atn::D2A_Task::SetTask(this, "/data/d2anime/save_select.d2a", 0);
    mSelect->SetTaskPause(1);
    mSaveTask = GameSaveTask::SetTask(this, GameTask::instance_ != 0 ? GameTask::instance_->mGameSaveBackground : 0);
    mSaveTask->mShowList = 0;
}

// 0x801177E8
MenuSaveTask::~MenuSaveTask() {
    if (instance_ != 0) {
        instance_ = 0;
    }
}

// 0x801178F4
void MenuSaveTask::OnClose() {
    gSavedSlot = mIsSaved != 0 ? mSlot : -1;
}

// 0x80117914
MenuLoadTask* MenuLoadTask::SetTask(atn::Task* parent, GameLoadTask* loadTask, GameLoadBackground* background) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) MenuLoadTask(parent, loadTask, background);
    }
    return instance_;
}

// Inlined in SetTask.
MenuLoadTask::MenuLoadTask(atn::Task* parent, GameLoadTask* loadTask, GameLoadBackground* background)
    : CampSaveLoad(parent) {
    mIsLoad = 1;
    mSelect = atn::D2A_Task::SetTask(this, "/data/d2anime/load_select.d2a", 0);
    mSelect->SetTaskPause(1);
    mLoadTask = loadTask;
    if (loadTask == 0) {
        GameLoadTask::Option option("\0", 1);
        mLoadTask = GameLoadTask::SetTask(this, option);
    } else if (loadTask->mHasHeaders == 0) {
        loadTask->StartReadHeaders(-1);
    }
    mLoadTask->mShowList = 0;
}

// 0x80117A48
MenuLoadTask::~MenuLoadTask() {
    if (instance_ != 0) {
        instance_ = 0;
    }
}

// 0x80117B54
CampSaveLoad::CampSaveLoad(atn::Task* parent)
    : atn::Task(parent),
      mSaveTask(0),
      mLoadTask(0),
      mQueryStep(0),
      mSlot(1),
      mIsLoaded(0),
      mState(STATE_OPEN),
      mAnswer(0),
      mIsSaved(0),
      mCursor(0),
      mCursorNum(0),
      mUnk15C(0),
      mUnk160(0),
      mWarningFrame(0),
      mUnk168(0),
      mAccessType(ACCESS_FILE),
      mWarning(0),
      mIsTutorialShown(0),
      mFromSelectMember(0),
      mIgnoreNewerAutoSave(0) {
    mPreload.Load("/preload/saveload.pk", 0, 0, 1);
    mRow = 0;
    mColumn = 0;
    mPage = 0;
    if (Config::instance_ != 0) {
        mIsTutorialShown = Config::instance_->mSaveTutorialShown;
        mSlot = Config::instance_->mSaveSlot - 1;
    }
    mTutorialPopup = 0;
    mNewMapLoop = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_event_icon_new_map_loop.d2a", 0);
    mNewMapLoop->SetTaskPause(1);
    mSaveInfoBar = atn::D2A_Task::SetTask(this, "/data/d2anime/save_info_bar.d2a", 0);
    mSaveInfoBar->SetTaskPause(1);
    mCampInfo = atn::D2A_Task::SetTask(this, "/data/d2anime/camp_info.d2a", 0);
    mCampInfo->SetTaskPause(1);
    mCampInfo2 = atn::D2A_Task::SetTask(this, "/data/d2anime/camp_info2.d2a", 0);
    mCampInfo2->SetTaskPause(1);
    mCampInfo5 = atn::D2A_Task::SetTask(this, "/data/d2anime/camp_info5.d2a", 0);
    mCampInfo5->SetTaskPause(1);
    mArrows[0].mAnime = atn::D2A_Task::SetTask(this, "/data/d2anime/save_arrow_l.d2a", 0);
    mArrows[0].mAnime->SetTaskPause(1);
    mArrows[0].mIsPlaying = 0;
    mArrows[1].mAnime = atn::D2A_Task::SetTask(this, "/data/d2anime/save_arrow_r.d2a", 0);
    mArrows[1].mAnime->SetTaskPause(1);
    mArrows[1].mIsPlaying = 0;
    mCampCursor = atn::D2A_Task::SetTask(this, "/data/d2anime/camp_cursor.d2a", 0);
    mCampCursor->SetTaskPause(1);
    for (int i = 0; i < PAGE_SLOT_NUM; i++) {
        mSlotLayouts[i] = 0;
        mSelectIcon[i] = atn::D2A_Task::SetTask(this, "/data/d2anime/save_select_icon.d2a", 0);
        mSelectIcon[i]->SetTaskPause(1);
        mSelectNodata[i] = atn::D2A_Task::SetTask(this, "/data/d2anime/save_select_nodata.d2a", 0);
        mSelectNodata[i]->SetTaskPause(1);
        mSelectClear[i] = Layout::SetTask(this, "/data/d2anime/save_select_clear.d2a");
        mSelectClear[i]->SetTaskPause(1);
        mIsClear[i] = 0;
    }
    mSelectIcon2 = atn::D2A_Task::SetTask(this, "/data/d2anime/save_select_icon2.d2a", 0);
    mSelectIcon2->SetTaskPause(1);
    mStoryLogFile.LoadRequest("database/saveload/story_log_message_xx.u16");
    mLogScroll = 0.0f;
}

// 0x80117EF4
CampSaveLoad::~CampSaveLoad() {
    mStoryLogs.Destroy();
}

// 0x80117FE4
bool CampSaveLoad::Query() {
    if (mQueryStep == 0) {
        mQueryStep = 1;
    } else if (mQueryStep == 1) {
        if (mLoadTask == 0 || !mLoadTask->IsQueriedTask() || mLoadTask->UpdateReadHeaders() == 0) {
            for (int i = 0; i < SLOT_NUM; i++) {
                const GameSaveDataHeader& header = GetHeader(i);
                if (header.IsEnable()) {
                    const db::MapIDTable* map =
                        db::GetMapIdTableFromId(header.mMapInfo.mType, header.mMapInfo.mId, header.mMapInfo.mSubId);
                    if (map != 0 && strcmp(map->mTextureName, "\0") != 0) {
                        std::string name = "data/texture/";
                        name += map->mTextureName;
                        name += ".texture";
                        mMapTextures[i].LoadRequest(name.c_str());
                    }
                }
            }
            mQueryStep = 2;
        }
    } else if (IsChildTaskAllQueried() && !mStoryLogFile.IsLoading()) {
        ReadStoryLogs((const wchar_t*)mStoryLogFile.GetBuffer(), mStoryLogFile.GetSize() / sizeof(wchar_t));
        StartLayout(mSelect, 0.0f, 1, 1.0f, 0);
        mSelect->GetVars().SetVariableFloat("arrowR", 0.0f);
        mSelect->GetVars().SetVariableFloat("arrowL", 0.0f);
        mSelect->GetVars().SetVariableFloat("frameOn", 0.0f);
        for (int i = 0; i < 2; i++) {
            StartLayout(mArrows[i].mAnime, 0.0f, 1, 1.0f, 0);
        }
        StartLayout(mNewMapLoop, 0.0f, 1, 1.0f, 1);
        StartLayout(mSaveInfoBar, 0.0f, 1, -2.0f, 0);
        StartLayout(mCampInfo, 0.0f, 1, -2.0f, 0);
        StartLayout(mCampInfo2, 0.0f, 1, -2.0f, 0);
        StartLayout(mCampInfo5, 0.0f, 1, -2.0f, 0);
        mCampInfo2->GetVars().SetVariableFloat("frameOn", 0.0f);
        mCampInfo5->GetVars().SetVariableFloat("frameOn", 0.0f);
        StartLayout(mCampCursor, 0.0f, 1, 1.0f, 1);
        for (int i = 0; i < PAGE_SLOT_NUM; i++) {
            StartLayout(mSelectIcon[i], 0.0f, 1, 0.0f, 0);
            StartLayout(mSelectNodata[i], 0.0f, 1, 0.0f, 0);
            StartInstanceLayout(mSelectClear[i], 0.0f, 1, 0.0f, 0);
            mSelectIcon[i]->FreezeTask();
            mSelectNodata[i]->FreezeTask();
            mSelectClear[i]->FreezeTask();
        }
        StartLayout(mSelectIcon2, 0.0f, 1, 0.0f, 0);
        SetState(STATE_OPEN, 0);
        mIsLoaded = 1;
        mLogScroll = 0.0f;
        if (mSlot < 0) {
            mPage = 0;
            mColumn = 0;
            mRow = 0;
        } else {
            mPage = mSlot / PAGE_SLOT_NUM;
            mColumn = mSlot % PAGE_SLOT_NUM % COLUMN_NUM;
            mRow = mSlot % PAGE_SLOT_NUM / COLUMN_NUM;
        }
        for (int i = 1; i < PAGE_SLOT_NUM + 1; i++) {
            int slot = i + mPage * PAGE_SLOT_NUM;
            SetSlot(slot, GetHeader(slot));
        }
        mPreload.Release();
        return true;
    }
    if (GameTask::instance_ != 0 && GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_SAVE_TYPE) > 0) {
        atn::GraphicsDevice* device = atn::GraphicsDevice::instance_;
        atn::DrawHelper::instance_->DrawD2Rect(0.0f, 0.0f, 100.0f, device->GetWidth(), device->GetHeight(), 0xFF000000);
    }
    return false;
}

// The slot under the cursor. Inlined in CampSaveLoad::Execute and UpdateSelect.
inline void CampSaveLoad::UpdateSlot() {
    int old = mSlot;
    mSlot = mPage * PAGE_SLOT_NUM + mRow * COLUMN_NUM + mColumn + 1;
    if (mPage == 2) {
        mSlot = 0;
    }
    if (old != mSlot) {
        mLogScroll = 0.0f;
    }
}

// 0x801185E0
void CampSaveLoad::Execute() {
    UpdateSlot();
    if (atn::Pad::instance_ == 0) {
        return;
    }
    float warning = 0.0f;
    if (mWarningFrame > 0) {
        if (mWarningFrame != 45) {
            warning = 1.0f;
        }
        mWarningFrame--;
    }
    if (mSelect != 0) {
        mSelect->SetVariableFloat("dispWarning", warning);
    }
    for (int i = 0; i < 2; i++) {
        atn::D2A_Task* arrow = mArrows[i].mAnime;
        if (arrow->GetTimer() >= 15.0f) {
            if (mArrows[i].mIsPlaying != 0) {
                arrow->SetTimerStep(1.0f);
                if (arrow->IsFinished()) {
                    mArrows[i].mIsPlaying = 0;
                }
            } else {
                arrow->SetTimer(15.0f);
                arrow->SetTimerStep(0.0f);
            }
        }
    }
    switch (mState) {
    case STATE_OPEN:
        if (mSelect->GetTimer() >= 15.0f) {
            SetState(STATE_SELECT, 0);
        }
        break;
    case STATE_SELECT:
        UpdateSelect();
        break;
    case STATE_CONFIRM:
        UpdateConfirm();
        break;
    case STATE_WARNING:
        UpdateWarning();
        break;
    case STATE_ACCESS:
        UpdateAccess();
        break;
    case STATE_SAVED:
        if (atn::Pad::IsPress(atn::Pad::KEY_A) || atn::Pad::IsPress(atn::Pad::KEY_B)) {
            SetState(STATE_CLOSE, 0);
        }
        break;
    case STATE_DELETED:
        if (atn::Pad::IsPress(atn::Pad::KEY_A) || atn::Pad::IsPress(atn::Pad::KEY_B)) {
            PlaySystemSe(1);
            SetState(STATE_SELECT, 0);
        }
        break;
    }
    if (mSelect != 0) {
        if (mIsLoad == 0) {
            mSelect->SetVariableString("titleName", L"SAVE DATA");
        } else {
            mSelect->SetVariableString("titleName", L"LOAD DATA");
        }
    }
    UpdateSlotPositions();
    if (mTutorialPopup != 0 && mTutorialPopup->IsQueriedTask()) {
        mTutorialPopup->SetTaskPause(0);
        if (mTutorialPopup->mState == TutorialPopup::STATE_END) {
            mTutorialPopup->DeleteTask();
            mTutorialPopup = 0;
        }
    }
}

// The text for the place in the story, 0 if there is none. Inlined in CampSaveLoad::Draw, the name is descriptive.
inline const wchar_t* CampSaveLoad::FindStoryLog(int type, int story) {
    const wchar_t* text = 0;
    for (unsigned int i = 0; i < mStoryLogs.size(); i++) {
        const StoryLog& log = mStoryLogs[i];
        if (log.mStart <= story && story < log.mEnd) {
            if (log.mType <= 0 && text == 0) {
                text = log.mText.c_str();
            } else if (log.mType == type) {
                text = log.mText.c_str();
            }
        }
    }
    return text;
}

// The same for a saved game. Inlined in CampSaveLoad::Draw.
inline const wchar_t* CampSaveLoad::GetStoryLog(const GameSaveDataHeader& header) {
    bool isValid = header.IsEnable();
    if (isValid) {
        isValid = !header.IsBroken();
    }
    if (isValid) {
        return FindStoryLog(header.mStoryLogNo, header.mChapterNo);
    }
    return 0;
}

// 0x801189B4
void CampSaveLoad::Draw() {
    DrawSlotInfo();
    DrawMessage();
    if (mCampInfo != 0) {
        if (mState == STATE_WARNING && mWarning != 2) {
            mCampInfo->SetTimerStep(2.0f);
        } else {
            mCampInfo->SetTimerStep(-2.0f);
        }
    }
    mLogScroll += atn::Pad::IsOn(atn::Pad::KEY_Z) ? 3.0f : 1.5f;
    float scroll = mLogScroll < 50.0f ? 0.0f : mLogScroll - 50.0f;
    const wchar_t* text = GetStoryLog(GetHeader(mSlot));
    if (text != 0) {
        atn::D2ARect rect;
        atn::Color color;
        atn::D2AParam param;
        atn::D2AOutTransform transform;
        mSaveInfoBar->GetPlacement("StoryLog", &rect, &color, &param, &transform);
        float fade = 0.05f;
        float width = atn::Font::instance_->GetFontSizeUnicode(
            rect.mWidth, mSaveInfoBar->GetVars().GetVariableString("logText")->GetValue(0, 0).c_str(), true, 1, 0.0f);
        mSaveInfoBar->GetVars().SetVariableColor("logColor", 0.0f, 0);
        atn::DrawHelper::instance_->DrawFontSideFade(
            rect.mX - scroll, rect.mY, rect.mZ, rect.mWidth, rect.mHeight, text, color.ToArgb(),
            true, 1, 0.0f, false, 1, transform.mShadowOffsetX, transform.mShadowOffsetY, transform.mColor.ToArgb(),
            rect.mX - width * fade, width, fade);
        if (scroll > atn::Font::instance_->GetFontSizeUnicode(rect.mWidth, text, true, 1, 0.0f)) {
            mLogScroll = 0.0f;
        }
    } else {
        mSaveInfoBar->GetVars().SetVariableColor("logColor", 0.0f, 0);
    }
    if (GameTask::instance_ != 0 && GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_SAVE_TYPE) > 0) {
        atn::GraphicsDevice* device = atn::GraphicsDevice::instance_;
        atn::DrawHelper::instance_->DrawD2Rect(0.0f, 0.0f, 100.0f, device->GetWidth(), device->GetHeight(), 0xFF000000);
    }
}

// 0x80119030
void CampSaveLoad::SetState(int state, int stateArg) {
    mLastState = mState;
    mState = state;
    mStateArg = stateArg;
    switch (state) {
    case STATE_OPEN:
        PlaySystemSe(31);
        OnOpen();
        break;
    case STATE_CONFIRM:
        if (mAccessType == ACCESS_FILE) {
            mAnswer = 0;
            if (mIsLoad == 1 && mIsTutorialShown == 0 && IsAutoSaveNewer(mSlot)) {
                mTutorialPopup = TutorialPopup::SetTask(this, 437, 0);
                mTutorialPopup->SetTaskPause(1);
                if (Config::instance_ != 0) {
                    Config::instance_->mSaveTutorialShown = true;
                }
                mIsTutorialShown = 1;
            }
        } else {
            mAnswer = 1;
        }
        break;
    case STATE_ACCESS:
        mAccessFrame = 0;
        break;
    case STATE_CLOSE:
        OnClose();
        if (mIsLoad == 0 && GameTask::instance_ != 0 && mFromSelectMember == 0) {
            GameTask::instance_->CloseSaveMenu();
        }
        break;
    case STATE_SAVED:
    case STATE_LOADED:
        mIsSaved = 1;
        break;
    }
}

// 0x801191A0
void CampSaveLoad::OnOpen() {}

// 0x801191A4
void CampSaveLoad::OnClose() {}

// 0x801191A8
void CampSaveLoad::UpdateSelect() {
    if (atn::Pad::IsPress(atn::Pad::KEY_A)) {
        if (mIsLoad == 1) {
            if (!mLoadTask->mHeaders[mSlot].IsEnable()) {
                PlaySystemSe(11);
            } else {
                mAccessType = ACCESS_FILE;
                PlaySystemSe(1);
                SetState(STATE_CONFIRM, 0);
            }
        } else {
            mAccessType = ACCESS_FILE;
            PlaySystemSe(1);
            SetState(STATE_CONFIRM, 0);
        }
    } else if (atn::Pad::IsPress(atn::Pad::KEY_B)) {
        if (GameTask::instance_ != 0) {
            if (GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_SAVE_TYPE) > 0) {
                mAccessType = ACCESS_CLOSE;
                PlaySystemSe(2);
                SetState(STATE_CONFIRM, 0);
            } else {
                PlaySystemSe(32);
                SetState(STATE_CLOSE, 0);
            }
        } else {
            PlaySystemSe(32);
            SetState(STATE_CLOSE, 0);
        }
    } else if (IsPressDelete()) {
        if (!GetHeader(mSlot).IsEnable()) {
            PlaySystemSe(11);
        } else if (mSlot == 0) {
            SetState(STATE_WARNING, 1);
            PlaySystemSe(11);
            if (mCampInfo != 0) {
                mCampInfo->GetVars().SetVariableString("warning_msg", GetMenuText(1, ID_SAVE_CANT_DELETE));
            }
            mWarning = 1;
        } else {
            mAccessType = ACCESS_DELETE;
            PlaySystemSe(1);
            SetState(STATE_CONFIRM, 0);
        }
    } else {
        int oldPage = mPage;
        MoveSlotCursor();
        if (oldPage != mPage) {
            UpdateSlot();
            int move = mPage - oldPage;
            if ((move < 0 ? -move : move) > 1) {
                move = -move;
            }
            if (move > 0) {
                mArrows[1].mAnime->SetTimer(15.0f);
                mArrows[1].mIsPlaying = 1;
            } else {
                mArrows[0].mAnime->SetTimer(15.0f);
                mArrows[0].mIsPlaying = 1;
            }
            if (mPage == 2) {
                SetSlot(0, GetHeader(0));
                GameSaveDataHeader header;
                for (int i = 2; i < PAGE_SLOT_NUM + 1; i++) {
                    SetSlot(i + mPage * PAGE_SLOT_NUM, header);
                }
            } else {
                for (int i = 1; i < PAGE_SLOT_NUM + 1; i++) {
                    int slot = i + mPage * PAGE_SLOT_NUM;
                    SetSlot(slot, GetHeader(slot));
                    mSlotLayouts[i - 1]->SetTimer(15.0f);
                }
            }
        }
    }
}

// 0x8011968C
void CampSaveLoad::UpdateWarning() {
    if (atn::Pad::IsPress(atn::Pad::KEY_A) || atn::Pad::IsPress(atn::Pad::KEY_B)) {
        if (mSlot == 0 || mIsLoad != 1 || mAccessType != ACCESS_FILE || mWarning != 2) {
            SetState(STATE_SELECT, 0);
            PlaySystemSe(2);
        } else {
            mAccessType = ACCESS_DELETE;
            PlaySystemSe(1);
            SetState(STATE_CONFIRM, 0);
        }
        mWarning = 0;
    }
}

// 0x8011979C
void CampSaveLoad::UpdateConfirm() {
    if (atn::Pad::IsPress(atn::Pad::KEY_A)) {
        if (mAnswer == 0) {
            if (mAccessType == ACCESS_FILE) {
                if (Config::instance_ != 0) {
                    Config::instance_->mSaveSlot = mSlot;
                }
                if (mIsLoad == 0) {
                    mSaveTask->StartSave(mSlot);
                } else {
                    mLoadTask->StartLoad(mSlot);
                }
                SetState(STATE_ACCESS, 0);
                PlaySystemSe(1);
            } else if (mAccessType == ACCESS_CLOSE) {
                SetState(STATE_CLOSE, 0);
                PlaySystemSe(1);
            } else {
                if (mIsLoad == 0) {
                    mSaveTask->StartDelete(mSlot);
                } else {
                    mLoadTask->DeleteSlot(mSlot);
                }
                SetState(STATE_ACCESS, 0);
                PlaySystemSe(1);
            }
        } else {
            SetState(STATE_SELECT, 0);
            PlaySystemSe(2);
        }
    } else if (atn::Pad::IsPress(atn::Pad::KEY_B)) {
        SetState(STATE_SELECT, 0);
        PlaySystemSe(2);
    } else {
        mCursor = mAnswer;
        mCursorNum = 2;
        MoveConfirmCursor(1);
        mAnswer = mCursor;
    }
}

// 0x8011999C
void CampSaveLoad::UpdateAccess() {
    mAccessFrame++;
    if (mAccessType == ACCESS_FILE) {
        if (mIsLoad == 0) {
            GameSaveBackground* background = mSaveTask->mBackground;
            if (!background->IsProcessing()) {
                if (background->GetLastError() == 0) {
                    SetSlot(mSlot, mSaveTask->mHeaders[mSlot]);
                    SetState(STATE_SAVED, 0);
                    PlaySystemSe(12);
                } else {
                    SetState(STATE_WARNING, 1);
                    PlaySystemSe(11);
                    if (mCampInfo != 0) {
                        mCampInfo->GetVars().SetVariableString("warning_msg", GetMenuText(1, ID_SAVE_ERROR));
                    }
                    mWarning = 1;
                }
            }
        } else {
            GameLoadBackground* background = mLoadTask->mBackground;
            if (!background->IsProcessing()) {
                if (background->GetLastError() != 0) {
                    SetState(STATE_WARNING, 1);
                    PlaySystemSe(11);
                    if (mCampInfo != 0) {
                        mCampInfo->GetVars().SetVariableString("warning_msg", GetMenuText(1, ID_LOAD_ERROR));
                    }
                    mWarning = 1;
                } else {
                    mLoadTask->MakeSaveData(mSlot);
                    if (GetHeader(mSlot).IsBroken() || GameLoadTask::GetSaveData()->IsBroken()) {
                        SetState(STATE_WARNING, 1);
                        PlaySystemSe(11);
                        if (mCampInfo2 != 0) {
                            mCampInfo2->GetVars().SetVariableFloat("ynOn", 0.0f);
                            mCampInfo2->GetVars().SetVariableFloat("checkSubType", 0.0f);
                            mCampInfo2->GetVars().SetVariableString("check_msg", GetMenuText(1, ID_SAVE_BROKEN));
                        }
                        if (GameLoadTask::saveData_ != 0) {
                            delete GameLoadTask::saveData_;
                            GameLoadTask::saveData_ = 0;
                        }
                        mWarning = 2;
                    } else {
                        SetState(STATE_LOADED, 0);
                        PlaySystemSe(12);
                    }
                }
            }
        }
    } else {
        if (mIsLoad == 0) {
            GameSaveBackground* background = mSaveTask->mBackground;
            if (!background->IsProcessing()) {
                if (background->GetLastError() == 0) {
                    SetSlot(mSlot, mSaveTask->mHeaders[mSlot]);
                    SetState(STATE_DELETED, 0);
                    PlaySystemSe(12);
                } else {
                    SetState(STATE_WARNING, 1);
                    PlaySystemSe(11);
                    if (mCampInfo != 0) {
                        mCampInfo->GetVars().SetVariableString("warning_msg", GetMenuText(1, ID_DELETE_ERROR));
                    }
                    mWarning = 1;
                }
            }
        } else {
            GameLoadBackground* background = mLoadTask->mBackground;
            if (!background->IsProcessing()) {
                if (background->GetLastError() == 0) {
                    SetSlot(mSlot, mLoadTask->mHeaders[mSlot]);
                    SetState(STATE_DELETED, 0);
                    PlaySystemSe(12);
                } else {
                    SetState(STATE_WARNING, 1);
                    PlaySystemSe(11);
                    if (mCampInfo != 0) {
                        mCampInfo->GetVars().SetVariableString("warning_msg", GetMenuText(1, ID_DELETE_ERROR));
                    }
                    mWarning = 1;
                }
            }
        }
    }
}

// 0x80119F0C
void CampSaveLoad::DrawSlotInfo() {
    if (mSaveInfoBar == 0) {
        return;
    }
    const GameSaveDataHeader& header = GetHeader(mSlot);
    if (header.IsEnable()) {
        if (!header.IsBroken()) {
            mSaveInfoBar->SetTimerStep(2.0f);
            const db::MapIDTable* map =
                db::GetMapIdTableFromId(header.mMapInfo.mType, header.mMapInfo.mId, header.mMapInfo.mSubId);
            if (map != 0) {
                mSaveInfoBar->GetVars().SetVariableString("mapName", map->mName);
                mSaveInfoBar->SetVInt("act", header.mChapterNo / 100000, 0);
                atn::d2a::VarString* text = mSaveInfoBar->GetVars().GetVariableString("string0017_01(1)");
                if (text != 0) {
                    float width = atn::Font::instance_->GetFontSizeUnicode(16.0f, text->GetValue(0, 0).c_str(), true, 4,
                                                                           0.0f);
                    mSaveInfoBar->GetVars().SetVariablePos("pos0007", -100.0f + width, 0);
                }
            }
            int level = header.mMembers.mMembers[0].mLevel;
            for (int i = 0; i < 7; i++) {
                if (header.mMembers.mMembers[i].mCharaId == db::CHARA_ID_ELZA) {
                    level = header.mMembers.mMembers[i].mLevel;
                    break;
                }
            }
            mSaveInfoBar->SetVInt("level", level, 0);
            if (mIsLoad == 1) {
                mSaveInfoBar->GetVars().SetVariableString("saveloadType", GetMenuText(0, 10103));
            } else {
                mSaveInfoBar->GetVars().SetVariableString("saveloadType", GetMenuText(0, 10102));
            }
            wchar_t text[0x100];
            wchar_t date[0x100];
            switch (atn::GetLangType()) {
            case 2:
                atn::swprintf(date, L"%d.%d.%d", header.mTime.mday, header.mTime.mon + 1, header.mTime.year);
                break;
            case 4:
                atn::swprintf(date, L"%d-%d-%d", header.mTime.mday, header.mTime.mon + 1, header.mTime.year);
                break;
            default:
                atn::swprintf(date, L"%d/%d/%d", header.mTime.mday, header.mTime.mon + 1, header.mTime.year);
                break;
            }
            atn::swprintf(text, L"%s %2d:%02d", date, header.mTime.hour, header.mTime.min);
            mSaveInfoBar->GetVars().SetVariableString("day", text);
            mSaveInfoBar->SetVString("time", "");
            // Not used, but the function converts it.
            float hour = header.mTime.hour;
            mSaveInfoBar->SetVString("ampm", "");
            int seconds = header.mPlayTime / 30;
            int minutes = seconds / 60;
            atn::swprintf(text, L"%d:%02d:%02d", minutes / 60, minutes % 60, seconds % 60);
            mSaveInfoBar->GetVars().SetVariableString("playTime", text);
        } else {
            mSaveInfoBar->SetTimerStep(2.0f);
            mSaveInfoBar->GetVars().SetVariableString("mapName", L"");
            mSaveInfoBar->SetVInt("act", 0, 0);
            mSaveInfoBar->SetVInt("level", 0, 0);
            if (mIsLoad == 1) {
                mSaveInfoBar->GetVars().SetVariableString("saveloadType", GetMenuText(0, 10103));
            } else {
                mSaveInfoBar->GetVars().SetVariableString("saveloadType", GetMenuText(0, 10102));
            }
            mSaveInfoBar->GetVars().SetVariableString("day", L"");
            mSaveInfoBar->GetVars().SetVariableString("time", L"0:00");
            mSaveInfoBar->GetVars().SetVariableString("ampm", GameTextList::GetInstance()->GetText(ID_AMPM_PM));
            mSaveInfoBar->SetVString("playTime", "0:00:00");
        }
    } else {
        mSaveInfoBar->SetTimerStep(-2.0f);
    }
}

// 0x8011A4D0
void CampSaveLoad::DrawMessage() {
    if (mCampInfo2 == 0 || mNewMapLoop == 0) {
        return;
    }
    int isOlder = 0;
    mNewMapLoop->FreezeTask();
    mCampCursor->FreezeTask();
    mNewMapLoop->GetVars().SetVariableString("string0001(1)", L"");
    mNewMapLoop->GetVars().SetVariableString("string0002(1)", L"");
    mNewMapLoop->SetVariableUv("btnUv", Config::instance_->GetKeyInput().GetButtonUv(CharaPadData::ACTION_DECIDE));
    mNewMapLoop->SetVariableUv("btnUvMask", Config::instance_->GetKeyInput().GetButtonUv(CharaPadData::ACTION_DECIDE));
    mNewMapLoop->GetVars().SetVariablePos("pos0001(2)", 12.0f, 2);
    mNewMapLoop->GetVars().SetVariablePos("pos0007(2)", -101.0f, 4);
    mNewMapLoop->GetVars().SetVariablePos("pos0007(2)", 320.0f, 0);
    mNewMapLoop->GetVars().SetVariablePos("pos0007(2)", 230.0f, 1);
    if (mState == STATE_CONFIRM) {
        const GameSaveDataHeader& header = GetHeader(mSlot);
        if (mAccessType == ACCESS_FILE) {
            if (mIsLoad == 1) {
                isOlder = IsAutoSaveNewer(mSlot);
                if (!isOlder) {
                    mCampInfo2->GetVars().SetVariableString("check_msg", GetMenuText(1, ID_LOAD_CHECK));
                }
            } else if (header.IsEnable()) {
                mCampInfo2->GetVars().SetVariableString("check_msg", GetMenuText(1, ID_SAVE_CHECK_REWRITE));
            } else {
                mCampInfo2->GetVars().SetVariableString("check_msg", GetMenuText(1, ID_SAVE_CHECK_NEW));
            }
        } else if (mAccessType == ACCESS_CLOSE) {
            mCampInfo2->GetVars().SetVariableString("check_msg", GetMenuText(1, ID_SAVE_ESCAPE));
        } else {
            mCampInfo2->GetVars().SetVariableString("check_msg", GetMenuText(1, ID_SAVE_CHECK_DELETE));
        }
        atn::D2A_Task* task = mCampInfo2;
        if (isOlder) {
            task = mCampInfo5;
        }
        task->SetVariableFloat("ynOn", 1.0f);
        task->SetVariableFloat("checkSubType", 0.0f);
        task->SetTimerStep(2.0f);
        if (task->IsFinished()) {
            mCampCursor->MeltTask();
            char name[0x40];
            sprintf(name, "cursor_point%d", mAnswer + 1);
            atn::D2ARect rect = task->GetRect(name);
            mCampCursor->GetVars().SetVariablePos("cursor_pos", rect.mX, 0);
            mCampCursor->GetVars().SetVariablePos("cursor_pos", rect.mY, 1);
            mCampCursor->GetVars().SetVariablePos("cursor_pos", rect.mZ, 4);
            mCampCursor->GetVars().SetVariableFloat("wRate", rect.mWidth);
            mCampCursor->GetVars().SetVariableFloat("hRate", rect.mHeight);
        }
    } else if (mState == STATE_WARNING) {
        if (mWarning != 2) {
            mCampInfo2->SetTimerStep(-2.0f);
            mCampInfo5->SetTimerStep(-2.0f);
        } else {
            mCampInfo2->SetTimerStep(2.0f);
            mCampInfo5->SetTimerStep(-2.0f);
        }
    } else if (mState == STATE_ACCESS) {
        std::wstring text;
        if (mAccessType == ACCESS_FILE) {
            if (mIsLoad == 0) {
                text = GetMenuText(0, 200);
            } else {
                text = GetMenuText(0, 201);
            }
        } else {
            text = GetMenuText(0, 202);
        }
        mCampInfo2->GetVars().SetVariableFloat("ynOn", 0.0f);
        mCampInfo2->GetVars().SetVariableFloat("checkSubType", 0.0f);
        mCampInfo2->GetVars().SetVariableString("check_msg", text.c_str());
    } else if (mState == STATE_SAVED) {
        mCampInfo2->GetVars().SetVariableString("check_msg", GetMenuText(1, ID_SAVE_END));
        mCampInfo2->SetTimerStep(2.0f);
        mCampInfo2->GetVars().SetVariableFloat("ynOn", 0.0f);
        mCampInfo2->GetVars().SetVariableFloat("checkSubType", 0.0f);
        if (mCampInfo2->IsFinished()) {
            mNewMapLoop->MeltTask();
        }
    } else if (mState == STATE_DELETED) {
        mCampInfo2->GetVars().SetVariableString("check_msg", GetMenuText(1, ID_DELETE_END));
        mCampInfo2->SetTimerStep(2.0f);
        mCampInfo2->GetVars().SetVariableFloat("ynOn", 0.0f);
        mCampInfo2->GetVars().SetVariableFloat("checkSubType", 0.0f);
        if (mCampInfo2->IsFinished()) {
            mNewMapLoop->MeltTask();
        }
    } else {
        mCampInfo2->SetTimerStep(-2.0f);
        mCampInfo5->SetTimerStep(-2.0f);
    }
}

// 0x8011AD38
void CampSaveLoad::UpdateSlotPositions() {
    atn::D2A_Task* base = mSelect;
    for (int i = 0; i < PAGE_SLOT_NUM; i++) {
        char name[0x40];
        sprintf(name, "save_data%02d", i);
        atn::D2ARect rect = base->GetRect(name);
        rect.mWidth = 1.0f;
        rect.mHeight = 1.0f;
        mSlotLayouts[i]->SetVRect("basePoint", rect);
        mSelectClear[i]->SetVariableRect("basePoint", rect);
        float last = mSlotLayouts[i]->GetLastFrame();
        float timer = mSlotLayouts[i]->GetTimer();
        if (mState == STATE_OPEN) {
            mSlotLayouts[i]->SetTimer(MIN(15.0f, timer + 1.0f));
        } else if ((mSlot - 1) % PAGE_SLOT_NUM == i) {
            mSlotLayouts[i]->SetTimer(MAX(15.0f, MIN(last, timer + 1.0f)));
        } else if (mSlot == 0 && i == 0) {
            mSlotLayouts[i]->SetTimer(MAX(15.0f, MIN(last, timer + 1.0f)));
            mSlotLayouts[i]->GetVars().SetVariablePos("basePoint", 270.0f, 0);
            mSlotLayouts[i]->GetVars().SetVariablePos("basePoint", 160.0f, 1);
            mSlotLayouts[i]->GetVars().SetVariablePos("basePoint", 1.5f, 2);
            mSlotLayouts[i]->GetVars().SetVariablePos("basePoint", 1.5f, 3);
            mSelectClear[i]->SetVariablePos("basePoint", 270.0f, 0);
            mSelectClear[i]->SetVariablePos("basePoint", 160.0f, 1);
            mSelectClear[i]->SetVariablePos("basePoint", 1.5f, 2);
            mSelectClear[i]->SetVariablePos("basePoint", 1.5f, 3);
        } else {
            mSlotLayouts[i]->SetTimer(MAX(15.0f, timer - 1.0f));
        }
        mSelectClear[i]->FreezeTask();
        if (mIsClear[i] != 0 && mSlotLayouts[i]->GetTimer() >= 15.0f) {
            mSelectClear[i]->MeltTask();
        }
    }
}

// 0x8011B018
void CampSaveLoad::SetSlot(int slot, const GameSaveDataHeader& header) {
    int index = slot == 0 ? 0 : (slot - 1) % PAGE_SLOT_NUM;
    if (header.IsEnable()) {
        atn::D2A_Task* task = slot == 0 ? mSelectIcon2 : mSelectIcon[index];
        task->SetVInt("indexStr", slot, -2);
        wchar_t text[0x100];
        int seconds = header.mPlayTime / 30;
        int minutes = seconds / 60;
        atn::swprintf(text, L"%d:%02d:%02d", minutes / 60, minutes % 60, seconds % 60);
        task->SetVariableString("dayStr", text);
        const db::MapIDTable* map =
            db::GetMapIdTableFromId(header.mMapInfo.mType, header.mMapInfo.mId, header.mMapInfo.mSubId);
        if (map != 0 && strcmp(map->mTextureName, "\0") != 0) {
            std::string name = "data/texture/";
            name += map->mTextureName;
            name += ".texture";
            task->SetTexture("thumbnail", name.c_str());
        }
        mSlotLayouts[index] = task;
        task->MeltTask();
        mSelectNodata[index]->FreezeTask();
        mIsClear[index] = header.mIsClear != 0;
        if (index == 0) {
            if (slot == 0) {
                mSelectIcon[index]->FreezeTask();
            } else {
                mSelectIcon2->FreezeTask();
            }
        }
    } else {
        mSelectNodata[index]->SetVInt("indexStr", slot, -2);
        mSlotLayouts[index] = mSelectNodata[index];
        mSelectIcon[index]->FreezeTask();
        mSelectNodata[index]->MeltTask();
        mIsClear[index] = 0;
        if (index == 0) {
            mSelectIcon2->FreezeTask();
        }
    }
    if (slot >= SLOT_NUM) {
        mSlotLayouts[index]->FreezeTask();
    } else {
        mSlotLayouts[index]->MeltTask();
    }
}

// 0x8011B3D8
void CampSaveLoad::MoveConfirmCursor(int loop) {
    if (IsRepeatUp()) {
        mCursor--;
        if (mCursor < 0) {
            if (loop) {
                mCursor = mCursorNum - 1;
            } else {
                mCursor = 0;
            }
        }
        PlaySystemSe(3);
    } else if (IsRepeatDown()) {
        mCursor++;
        if (mCursor >= mCursorNum) {
            if (loop) {
                mCursor = 0;
            } else {
                mCursor = mCursorNum - 1;
            }
        }
        PlaySystemSe(3);
    }
}

// Page with the automatic save only. Inlined in CampSaveLoad::MoveSlotCursor.
inline bool CampSaveLoad::IsLastPage() const {
    return mIsLoad == 1 && mPage == 2;
}

// 0x8011B570
void CampSaveLoad::MoveSlotCursor() {
    if (IsRepeatUp()) {
        mRow--;
        if (mRow < 0) {
            mRow += 2;
        }
        PlaySystemSe(3);
    } else if (IsRepeatDown()) {
        mRow++;
        if (mRow >= 2) {
            mRow -= 2;
        }
        PlaySystemSe(3);
    } else if (IsRepeatRight()) {
        mColumn++;
        int columns = IsLastPage() ? 1 : COLUMN_NUM;
        if (columns <= mColumn) {
            mPage = (mPage + 1) % GetPageNum();
            mColumn = 0;
        }
        PlaySystemSe(3);
    } else if (IsRepeatLeft()) {
        mColumn--;
        if (mColumn < 0) {
            int page = (mIsLoad == 1) + 1;
            if (mPage > 0) {
                page = mPage - 1;
            }
            mPage = page;
            mColumn = IsLastPage() ? 0 : COLUMN_NUM - 1;
        }
        PlaySystemSe(3);
    }
    if (mIsLoad == 1 && mPage == 2) {
        mColumn = 0;
        mRow = 0;
    }
}

// 0x8011B8D4
void CampSaveLoad::ReadStoryLogs(const wchar_t* text, unsigned int length) {
    atn::CsvU csv(text, length);
    int count = 0;
    while (csv.NextLine()) {
        if (wcscmp(csv.GetNextCell(), L"") == 0) {
            int start = atn::atoi(csv.GetNextCell());
            int end = atn::atoi(csv.GetNextCell());
            if (start > 0 && end > 0) {
                count++;
            }
        }
    }
    mStoryLogs.Create(count);
    int index = 0;
    csv.SetData(text, length);
    while (csv.NextLine()) {
        if (wcscmp(csv.GetNextCell(), L"") == 0) {
            int start = atn::atoi(csv.GetNextCell());
            int end = atn::atoi(csv.GetNextCell());
            int type = atn::atoi(csv.GetNextCell());
            if (start > 0 && end > 0) {
                StoryLog& log = mStoryLogs[index];
                log.mStart = start;
                log.mEnd = end;
                log.mType = type;
                log.mText = csv.GetNextCell();
                index++;
            }
        }
    }
}

// 0x8011BBD0
int CampSaveLoad::IsAutoSaveNewer(int slot) {
    if (mIgnoreNewerAutoSave != 0) {
        return 0;
    }
    int isOlder = 0;
    const GameSaveDataHeader& header = GetHeader(slot);
    const GameSaveDataHeader& first = GetHeader(0);
    const OSCalendarTime& time = header.mTime;
    if (first.IsBroken()) {
        isOlder = 0;
    } else if (slot == 0) {
        isOlder = 0;
    } else if (time.year < first.mTime.year) {
        isOlder = 1;
    } else if (first.mTime.year == time.year) {
        int seconds = (((time.yday + 1) * 24 + time.hour) * 60 + time.min) * 60 + time.sec;
        int firstSeconds =
            (((first.mTime.yday + 1) * 24 + first.mTime.hour) * 60 + first.mTime.min) * 60 + first.mTime.sec;
        if (seconds <= firstSeconds) {
            isOlder = 1;
        }
    }
    return isOlder;
}
