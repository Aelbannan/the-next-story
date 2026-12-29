#include "GameOverTask.h"

#include <stdio.h>

#include "CampCommon.h"
#include "Config.h"
#include "GameLoadBackground.h"
#include "GameLoadTask.h"
#include "GameSaveData.h"
#include "GameTask.h"
#include "GameTextList.h"
#include "MemoryTag.h"
#include "MenuCommonTask.h"
#include "MenuLoadTask.h"
#include "Sequence.h"
#include "atn/D2A_Task.h"
#include "atn/EffectManager.h"
#include "atn/FadeColor.h"
#include "atn/Font.h"
#include "atn/Pad.h"
#include "atn/RenderConfig.h"
#include "atn/RenderManager.h"

GameOverTask* GameOverTask::instance_;

namespace {

const int sNoCheckPointTexts[4] = { 0x2762, 0x2766, 0x2765, 0x2762 };  // 0x8074DDF8, name descriptive
// 0x8074DE08, name descriptive: entries of MENU_KIND_NO_CHECK_POINT
const int sNoCheckPointItems[2] = { GameOverTask::ITEM_LOAD, GameOverTask::ITEM_TITLE };
const int sCheckPointTexts[4] = { 0x2764, 0x2766, 0x2765, 0x2762 };  // 0x8074DE10, name descriptive
// 0x8074DE20, name descriptive: entries of MENU_KIND_CHECK_POINT
const int sCheckPointItems[3] = { GameOverTask::ITEM_CHECK_POINT, GameOverTask::ITEM_LOAD, GameOverTask::ITEM_TITLE };
// 0x8074DE30, name descriptive: texts of MENU_KIND_RETRY
const int sRetryTexts[4] = { 0x2764, 0x2766, 0x2765, 0x2763 };
const int sRetryItems[4] = { GameOverTask::ITEM_CHECK_POINT, GameOverTask::ITEM_LOAD, GameOverTask::ITEM_TITLE,
                           GameOverTask::ITEM_RETRY };  // 0x8074DE40, name descriptive: entries of MENU_KIND_RETRY
// 0x8074DE50, name descriptive: texts of MENU_KIND_NO_LOAD
const int sNoLoadTexts[4] = { 0x2764, 0x2762, 0x2765, 0x2762 };
// 0x8074DE60, name descriptive: entries of MENU_KIND_NO_LOAD
const int sNoLoadItems[2] = { GameOverTask::ITEM_CHECK_POINT, GameOverTask::ITEM_TITLE };
const int sTitleOnlyTexts[4] = { 0x2762, 0x2762, 0x2765, 0x2762 };  // 0x8074DE68, name descriptive
// 0x808857F8, name descriptive: entries of MENU_KIND_TITLE_ONLY
const int sTitleOnlyItems[1] = { GameOverTask::ITEM_TITLE };
// 0x8074DE78, name descriptive: texts of MENU_KIND_REVISIT
const int sRevisitTexts[4] = { 0x2767, 0x2766, 0x2765, 0x2762 };
// 0x8074DE88, name descriptive: entries of MENU_KIND_REVISIT
const int sRevisitItems[3] = { GameOverTask::ITEM_LEAVE_DUNGEON, GameOverTask::ITEM_LOAD, GameOverTask::ITEM_TITLE };

}  // namespace

GameOverTask* GameOverTask::SetTask(atn::Task* parent, int menuKind) {
    if (parent != 0 && instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) GameOverTask(parent, menuKind);
    }
    return instance_;
}

GameOverTask::GameOverTask(atn::Task* parent, int menuKind)
    : atn::Task(parent), mDemoEndLayout(0), mLoadTask(0), mIsReadingHeaders(0), mMenuKind(menuKind), mState(STATE_LOGO),
      mCursor(0),
      mCamera(atn::Camera::CAM_TYPE_LOOK_AT, atn::Camera::CAM_PROJECTION_PERSPECTIVE), mFrame(0), mFade(0) {
    mLayout = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_gameover.d2a", 0);
    mLayout->SetTaskPause(1);
    mCursorLayout = atn::D2A_Task::SetTask(this, "/data/d2anime/camp_cursor.d2a", 0);
    mCursorLayout->SetTaskPause(1);
    if (Config::instance_->mIsDemo != 0) {
        mDemoEndLayout = atn::D2A_Task::SetTask(this, "/data/d2anime/ui_demo_end.d2a", 0);
        mDemoEndLayout->SetTaskPause(1);
    }
    mEffect.LoadRequest("be010_008.efp");
    GameLoadTask::Option option("\0", 0);
    mLoadTask = GameLoadTask::SetTask(this, option);
    mLoadTask->mShowList = 0;
}

GameOverTask::~GameOverTask() {
    instance_ = 0;
}

bool GameOverTask::Query() {
    if (IsChildTaskAllQueried() && !mEffect.IsLoading()) {
        atn::eff::nbEffGroup(this, 0);
        atn::EffectManager::instance_->PlayEfp(mEffect, 0, 1.0f);

        StartTextLayout(mLayout, 0.0f, 1, 1.0f, 0);

        mCursorLayout->SetTaskPause(0);
        mCursorLayout->Freeze();
        mFrame = 0;

        if (mDemoEndLayout != 0) {
            mDemoEndLayout->SetTaskPause(0);
            mDemoEndLayout->SetLoop(0);
            mDemoEndLayout->SetTimer(0.0f);
            mDemoEndLayout->Freeze();
        }

        atn::RenderConfig::DamageEffect param = atn::RenderConfig::Order()->GetDamage();
        param.mZoom = -0.55f;
        param.mColor = atn::Color(0.0f, 0.0f, 0.0f, 1.0f);
        param.mEnabled = 1;
        atn::RenderConfig::Order()->SetDamage(param);

        atn::RenderConfig::Order()->SetClearColor(atn::Color(0.6f, 0.6f, 0.6f, 1.0f));
        atn::RenderConfig::Bloom bloom;
        atn::RenderConfig::Order()->SetBloom(bloom);
        atn::RenderConfig::ColorMatrix colorMatrix;
        colorMatrix.mEnabled = 0;
        atn::RenderConfig::Order()->SetColorMatrix(colorMatrix);

        MakeItems();
        return true;
    }
    return false;
}

void GameOverTask::MakeItems() {
    mItems.clear();
    if (GameTask::instance_ != 0 && gHasCheckPoint != 0) {
        if (GameTask::instance_ != 0 && GameTask::instance_->IsRevisitedDungeon()) {
            mMenuKind = MENU_KIND_REVISIT;
            for (int i = 0; i < sizeof(sRevisitItems) / sizeof(sRevisitItems[0]); i++) {
                mItems.push_back(sRevisitItems[i]);
            }
        } else if (mMenuKind == MENU_KIND_RETRY) {
            for (int i = 0; i < sizeof(sRetryItems) / sizeof(sRetryItems[0]); i++) {
                mItems.push_back(sRetryItems[i]);
            }
            bool isRetry = GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_RETRY) == 1;
            if (isRetry) {
                mCursor = 3;
            }
        } else if (GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_DEMO) == 0) {
            mMenuKind = MENU_KIND_CHECK_POINT;
            for (int i = 0; i < sizeof(sCheckPointItems) / sizeof(sCheckPointItems[0]); i++) {
                mItems.push_back(sCheckPointItems[i]);
            }
        } else {
            mMenuKind = MENU_KIND_NO_LOAD;
            for (int i = 0; i < sizeof(sNoLoadItems) / sizeof(sNoLoadItems[0]); i++) {
                mItems.push_back(sNoLoadItems[i]);
            }
        }
    } else if (GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_DEMO) == 0) {
        mMenuKind = MENU_KIND_NO_CHECK_POINT;
        for (int i = 0; i < sizeof(sNoCheckPointItems) / sizeof(sNoCheckPointItems[0]); i++) {
            mItems.push_back(sNoCheckPointItems[i]);
        }
    } else {
        mMenuKind = MENU_KIND_TITLE_ONLY;
        for (int i = 0; i < sizeof(sTitleOnlyItems) / sizeof(sTitleOnlyItems[0]); i++) {
            mItems.push_back(sTitleOnlyItems[i]);
        }
    }
}

void GameOverTask::SetState(int state) {
    mPreviousState = mState;
    mState = state;
    switch (mState) {
    case STATE_MENU:
        mLayout->SetTimerStep(0.0f);
        mLayout->SetTimer(30.0f);
        break;
    case STATE_LOAD_MENU:
        if (MenuLoadTask::instance_ == 0) {
            MenuLoadTask::SetTask(this, mLoadTask, 0);
        }
        break;
    }
}

void GameOverTask::Execute() {
    if (MenuCommonTask::instance_ != 0) {
        MenuCommonTask::instance_->mTargets.clear();
    }

    if (mFade != 0) {
        if (mFade->mTime < mFade->mDuration) {
            return;
        }
        switch (mItems[mCursor]) {
        case ITEM_CHECK_POINT:
        case ITEM_LOAD:
            if (GameTask::instance_ != 0) {
                GameTask::instance_->ContinueGame(0, GameLoadTask::GetSaveData(), 0);
            }
            break;
        case ITEM_TITLE:
            GameTask::instance_->DeleteTask();
            Sequence::instance_->SetNextSequence("Title");
            break;
        case ITEM_RETRY:
            if (GameTask::instance_ != 0) {
                GameTask::instance_->ContinueGame(1, GameLoadTask::GetSaveData(), 0);
            }
            break;
        case ITEM_LEAVE_DUNGEON:
            if (GameTask::instance_ != 0) {
                GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_LEAVE_DUNGEON, 1, 0);
                GameTask::instance_->ContinueGame(0, 0, 1);
            }
            break;
        }
        DeleteTask();
        return;
    }

    Config* config = Config::instance_;
    mFrame++;
    mLayout->Freeze();
    mCursorLayout->Freeze();
    if (mDemoEndLayout != 0) {
        mDemoEndLayout->Freeze();
    }

    bool fadeOut = false;
    if (mState == STATE_LOGO) {
        if (mFrame > config->mGameOver.mLogoFadeStart) {
            if (mDemoEndLayout != 0) {
                mDemoEndLayout->Melt();
                if (mDemoEndLayout->IsFinished()) {
                    if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_A) ||
                        atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
                        fadeOut = true;
                    }
                }
            } else {
                mLayout->Melt();
                if (mLayout->IsFinished()) {
                    if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_A) ||
                        atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
                        SetState(STATE_MENU);
                    }
                }
            }
        }
        mCursorLayout->GetVars().SetVariablePos("cursor_pos", -1000.0f, 0);
        mCursorLayout->GetVars().SetVariablePos("cursor_pos", -1000.0f, 1);
    } else if (mState == STATE_MENU) {
        mLayout->Melt();
        mCursorLayout->Melt();
        if (atn::Pad::instance_->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_UP) ||
            atn::Pad::instance_->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_UP)) {
            mCursor--;
            if (mCursor < 0) {
                mCursor = mItems.size() - 1;
            }
            PlaySystemSe(3);
        } else if (atn::Pad::instance_->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_STICK_DOWN) ||
                   atn::Pad::instance_->Repeat(atn::Pad::PORT_0, atn::Pad::KEY_DOWN)) {
            mCursor++;
            if (mCursor >= (int)mItems.size()) {
                mCursor = 0;
            }
            PlaySystemSe(3);
        } else if (atn::Pad::instance_->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
            if (mItems[mCursor] == ITEM_CHECK_POINT || mItems[mCursor] == ITEM_RETRY) {
                if (mLoadTask != 0) {
                    if (mLoadTask->mHasHeaders == 0) {
                        mLoadTask->StartReadHeaders(0);
                        mIsReadingHeaders = 1;
                    } else {
                        mLoadTask->StartLoad(0);
                    }
                    mState = STATE_LOADING;
                }
                PlaySystemSe(1);
                return;
            } else if (mItems[mCursor] == ITEM_LOAD) {
                SetState(STATE_LOAD_MENU);
                PlaySystemSe(1);
                return;
            } else {
                PlaySystemSe(1);
                fadeOut = true;
            }
        }
    } else if (mState == STATE_LOAD_MENU) {
        if (MenuLoadTask::instance_ != 0) {
            if (MenuLoadTask::instance_->mState == CampSaveLoad::STATE_CLOSE) {
                MenuLoadTask::instance_->DeleteTask();
                SetState(STATE_MENU);
            } else if (MenuLoadTask::instance_->mState == CampSaveLoad::STATE_LOADED) {
                fadeOut = true;
            }
        }
    } else if (mState == STATE_LOADING) {
        bool loadFailed = false;
        if (mIsReadingHeaders != 0) {
            if (mLoadTask->UpdateReadHeaders() == 0) {
                if (mLoadTask->mReadState == GameSaveLoadCommon::READ_ERROR) {
                    loadFailed = true;
                } else {
                    mIsReadingHeaders = 0;
                    mLoadTask->StartLoad(0);
                }
            }
        } else if (mLoadTask != 0 && !mLoadTask->mBackground->IsProcessing()) {
            if (mLoadTask->mBackground->GetLastError() != 0) {
                loadFailed = true;
            } else {
                mLoadTask->MakeSaveData(0);
                if (GameLoadTask::GetSaveData()->IsBroken() != 0) {
                    if (GameLoadTask::saveData_ != 0) {
                        delete GameLoadTask::saveData_;
                        GameLoadTask::saveData_ = 0;
                    }
                    loadFailed = true;
                } else {
                    fadeOut = true;
                }
            }
        }
        if (loadFailed) {
            gHasCheckPoint = 0;
            gIsCheckPointBroken = 1;
            GameLoadTask* load = mLoadTask;
            if (load != 0) {
                load->mHasHeaders = 0;
                load->mReadState = GameSaveLoadCommon::READ_NONE;
            }
            // BUG: mCursor stays at 3 after ITEM_RETRY, but the new list has two entries at most.
            MakeItems();
            MenuCommonTask::instance_->Show();
            MenuCommonTask::instance_->SetWarningMessage(GameTextList::instance_->GetText(ID_SAVE_BROKEN));
            SetState(STATE_LOAD_ERROR);
            PlaySystemSe(11);
        }
    } else if (mState == STATE_LOAD_ERROR) {
        if (MenuCommonTask::instance_->mIsInfo6Open == 0) {
            MenuCommonTask::instance_->HideWithoutCursor();
            MenuCommonTask::instance_->Hide();
            SetState(STATE_MENU);
            PlaySystemSe(1);
        }
    }

    char varName[64];
    // BUG: the tables have only four texts.
    for (int i = 0; i < 5; i++) {
        int msgId = sCheckPointTexts[i];
        switch (mMenuKind) {
        case MENU_KIND_CHECK_POINT:
            msgId = sCheckPointTexts[i];
            break;
        case MENU_KIND_RETRY:
            msgId = sRetryTexts[i];
            break;
        case MENU_KIND_NO_CHECK_POINT:
            msgId = sNoCheckPointTexts[i];
            break;
        case MENU_KIND_NO_LOAD:
            msgId = sNoLoadTexts[i];
            break;
        case MENU_KIND_TITLE_ONLY:
            msgId = sTitleOnlyTexts[i];
            break;
        case MENU_KIND_REVISIT:
            msgId = sRevisitTexts[i];
            break;
        }
        const wchar_t* text = GetMenuText(0, msgId);
        float width = atn::Font::instance_->GetFontSizeUnicode(14.0f, text, true, 1, 0.0f);
        sprintf(varName, "msgLen%02d", i);
        mLayout->GetVars().SetVariableFloat(varName, width);
        sprintf(varName, "msg%02d", i);
        mLayout->GetVars().SetVariableString(varName, text);
    }

    int cursorIndex = 0;
    switch (mItems[mCursor]) {
    case ITEM_CHECK_POINT:
        cursorIndex = 0;
        break;
    case ITEM_LOAD:
        cursorIndex = 1;
        break;
    case ITEM_TITLE:
        cursorIndex = 2;
        break;
    case ITEM_RETRY:
        cursorIndex = 3;
        break;
    case ITEM_LEAVE_DUNGEON:
        cursorIndex = 0;
        break;
    }

    sprintf(varName, "cursor_point%02d", cursorIndex);
    atn::D2ARect rect = mLayout->GetRect(varName);
    mCursorLayout->GetVars().SetVariablePos("cursor_pos", rect.mX, 0);
    mCursorLayout->GetVars().SetVariablePos("cursor_pos", rect.mY, 1);
    mCursorLayout->GetVars().SetVariablePos("cursor_pos", rect.mZ, 4);
    mCursorLayout->GetVars().SetVariableFloat("wRate", rect.mWidth);
    mCursorLayout->GetVars().SetVariableFloat("hRate", rect.mHeight);
    if (MenuCommonTask::instance_ != 0) {
        sprintf(varName, "select_text%02d", cursorIndex);
        MenuCommonTask::instance_->MarkText(mLayout, varName);
    }

    if (fadeOut) {
        mFade = atn::FadeColor::SetTask(GameTask::instance_->GetParent(), 30, 0, 0xFF000000);
        mFade->SetHold(2);
        mFade->mActive = 1;
        mFade->mDeleteAtEnd = 1;
    }
}

void GameOverTask::Draw() {
    if (mState == STATE_MENU) {
        mLayout->GetVars().SetVariableFloat("selectOn", 1.0f);
    } else {
        mLayout->GetVars().SetVariableFloat("selectOn", 0.0f);
    }
    atn::Vector3 pos = mCamera.GetPosition();
    atn::Vector3 target = mCamera.GetTarget();
    pos = atn::Vector3(0.0f, -99500.0f, 0.0f);
    target = atn::Vector3(0.0f, -99500.0f, 10.0f);
    mCamera.SetPosition(pos);
    mCamera.SetTarget(target);
    mCamera.SetAngleOfView((float)M_PI / 3.0f);
    mCamera.CalcMatrix();
    atn::RenderManager::Order()->SetCamera(mCamera);
}
