#include "NewCampPartsTop.h"

#include <stdio.h>

#include "CampCommon.h"
#include "CampSaveLoad.h"
#include "EnemyManager.h"
#include "GameBgm.h"
#include "GameLoadBackground.h"
#include "GameLoadTask.h"
#include "GameMessageWindow.h"
#include "GameSaveData.h"
#include "GameScene.h"
#include "GameTask.h"
#include "GameTextList.h"
#include "GameTextMessageWindow.h"
#include "GameUI.h"
#include "Inventory.h"
#include "MemoryTag.h"
#include "MenuCommonTask.h"
#include "MenuLoadTask.h"
#include "NewCampTask.h"
#include "NpcManager.h"
#include "PlayerManager.h"
#include "Sequence.h"
#include "TacView.h"
#include "atn/D2A_Task.h"
#include "atn/D2A_TaskInstance.h"
#include "atn/D3Anime.h"
#include "atn/D3AnimeInstance.h"
#include "atn/FadeColor.h"
#include "atn/Font.h"
#include "atn/Pad.h"
#include "atn/SoundManager.h"
#include "atn/StringUtil.h"

static const NewCampPartsBase::PartName sPartNames[1] = {
    {"menu_board01_0001", "main_menu.d2a", false},
};

static const char* const sLocatorSetName = "board01_01_01";

// sizeof 0xC, 0x8075D110. The names are descriptive.
struct MenuItemText {
    int mIndex;      // +0x00
    int mTitle;      // +0x04
    int mTitleLang;  // +0x08
};

// 0x8075D110, name descriptive: texts of the menu entries
static const MenuItemText sMenuItemTexts[8] = {
    {0, 0x272F, 0x2739},
    {6, 0x2733, 0x273D},
    {2, 0x2730, 0x273A},
    {3, 0x2731, 0x273B},
    {1, 0x272E, 0x2738},
    {4, 0x2734, 0x273E},
    {5, 0x2732, 0x273C},
    {7, 0x2735, 0x273F},
};

// Entries of the list of ITEM_INFO. Names descriptive.
enum { INFO_CONTINUE = 0, INFO_LOAD = 1, INFO_TITLE = 2, INFO_LEAVE_DUNGEON = 3 };

// 0x8075D170, name descriptive: entries of the list of ITEM_INFO
static const int sNormalItems[3] = {INFO_CONTINUE, INFO_LOAD, INFO_TITLE};
static const int sRevisitItems[3] = {INFO_LEAVE_DUNGEON, INFO_LOAD, INFO_TITLE};  // 0x8075D17C, name descriptive

NewCampPartsTop* NewCampPartsTop::SetTask(NewCampTask* parent) {
    if (parent != 0) {
        return new (MEMORY_TAG_1, "", "", 0) NewCampPartsTop(parent);
    }
    return 0;
}

NewCampPartsTop::NewCampPartsTop(NewCampTask* parent)
    : NewCampPartsBase(parent), mWaitFrame(0), mLoadTask(0), mEnableLoad(1), mIsReadingHeaders(0) {
    mFolderName = "top_board";
    mState = STATE_MENU;
    mPartNum = 1;
    mInfoCursor = 1;
    if (mPartNum > 0) {
        mParts.reset(new (MEMORY_TAG_1, "", "", 0) LayoutPart[mPartNum]);
        CreateParts(mPartNum, mParts.get(), sPartNames, 0, 0);
        StartParts(mPartNum, mParts.get(), 0);
    }
    for (int i = 0; i < 8; i++) {
        mMenuItems[i].mList = atn::D3AnimeInstance::SetTask(this, "/data/d2anime/main_menu_list.d2b", 1);
        mMenuItems[i].mList->SetTaskPause(1);
        mMenuItems[i].mListShine = atn::D3AnimeInstance::SetTask(this, "/data/d2anime/main_menu_list_shine.d2b", 1);
        mMenuItems[i].mListShine->SetTaskPause(1);
        mMenuItems[i].mNo = i;
        mMenuItems[i].mIndex = sMenuItemTexts[i].mIndex;
        mMenuItems[i].mTitle = sMenuItemTexts[i].mTitle;
        mMenuItems[i].mTitleLang = sMenuItemTexts[i].mTitleLang;
    }
    mCampInfo3 = atn::D2A_Task::SetTask(this, "/data/d2anime/camp_info3.d2b", 0);
    mCampInfo3->SetTaskPause(1);
}

NewCampPartsTop::~NewCampPartsTop() {}

void NewCampPartsTop::SetMap(MapTask* map) {
    PlaceParts(map, mParts.get(), sPartNames, mPartNum, sLocatorSetName);
    SetLayoutVisible(0);
    mCursor = 0;
    mItemNum = 8;
    mTop = 0;
    mRowNum = 8;
    for (int i = 0; i < mPartNum; i++) {
        StartLayoutAnime(mParts[i].mAnime, 1, 0.0f, 0, 0.0f);
    }
    for (int i = 0; i < 8; i++) {
        StartLayoutAnime(mMenuItems[i].mList, 0, 0.0f, 0, 0.0f);
        StartLayoutAnime(mMenuItems[i].mListShine, 0, 0.0f, 1, 1.0f);
    }
    StartLayoutAnime(mCampInfo3, 0, 0.0f, 0, -3.0f);
}

bool NewCampPartsTop::IsDialogOpen() {
    return mState != STATE_MENU;
}

void NewCampPartsTop::Execute() {
    if (mState == STATE_INFO) {
        mCampInfo3->SetTimerStep(3.0f);
    } else {
        mCampInfo3->SetTimerStep(-3.0f);
    }
}

void NewCampPartsTop::Draw() {
    if (mPartNum <= 0) {
        return;
    }
    for (int i = 0; i < mPartNum; i++) {
        mParts[i].GetInstance()->SetMatrix(mParts[i].mBaseMatrix);
        SetPartRotation(&mParts[i], "reference");
        PlacePart(&mParts[i], "reference");
        UpdatePartScale(&mParts[i]);
    }
    for (unsigned int i = 0; i < mShownItems.size(); i++) {
        MenuItem* item = mShownItems[i];
        PlaceAnime(&mParts[0], item->mList, atn::Vector3(0.0f, 0.0f, 0.0f), atn::Vector3(1.0f, 1.0f, 1.0f),
                   "reference");
        PlaceAnime(&mParts[0], item->mListShine, atn::Vector3(0.0f, 0.0f, 0.0f), atn::Vector3(1.0f, 1.0f, 1.0f),
                   "reference");
        char name[0x40];
        if (item->mNo == ITEM_INFO) {
            sprintf(name, "ListPoint07");
        } else {
            sprintf(name, "ListPoint%02d", i);
        }
        atn::D2ARect rect = mParts[0].mAnime->GetModel()->GetRect(name);
        item->mList->GetModel()->SetVariableRect("basePoint", rect);
        item->mList->GetModel()->SetVariableFloat("index", (float)item->mIndex);
        item->mList->GetModel()->SetVariableString("title", GetMenuText(0, item->mTitle));
        item->mList->GetModel()->SetVariableString("titleSub", GetMenuText(0, item->mTitle));
        item->mList->GetModel()->SetVariableString("titleLang", GetMenuText(0, item->mTitleLang));
        item->mListShine->GetModel()->SetVariableRect("basePoint", rect);
        item->mListShine->GetModel()->SetVariableString("title", GetMenuText(0, item->mTitle));
        item->mListShine->GetModel()->SetVariableFloat("index", (float)item->mIndex);
        if (i == (unsigned int)mCursor) {
            item->mList->GetModel()->SetTimer(0.0f);
            item->mListShine->SetVisible(0);
        } else {
            item->mList->GetModel()->SetTimer(1.0f);
            item->mListShine->SetVisible(0);
        }
    }
    if (mParts[0].mAnime != 0 && mParts[0].mAnime->GetModel() != 0) {
        atn::D2A_Task* task = mParts[0].mAnime->GetModel();
        unsigned int sec = GameTask::instance_->mPlayTime / 30;
        unsigned int min = sec / 60;
        unsigned int hour = min / 60;
        wchar_t timeText[0x100];
        atn::swprintf(timeText, L"%d:%02d:%02d", hour, min % 60, sec % 60);
        task->SetVariableString("playTime(1)", timeText);
        task->SetVInt("price(1)", Inventory::instance_->mMoney, 0);
    }
    if (GameTask::instance_->IsRevisitedDungeon()) {
        mCampInfo3->GetVars().SetVariableString("select00_text", GetMenuText(0, 0x2767));
        mCampInfo3->GetVars().SetVariableFloat("enableLoad", mEnableLoad != 0 ? 1.0f : 0.5f);
        mCampInfo3->GetVars().SetVariableFloat("enableCheckPoint", 1.0f);
    } else {
        mCampInfo3->GetVars().SetVariableString("select00_text", GetMenuText(0, 0x2764));
        if (GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_SHOP_OPEN) != 0) {
            mCampInfo3->GetVars().SetVariableFloat("enableLoad", 0.5f);
            mCampInfo3->GetVars().SetVariableFloat("enableCheckPoint", 0.5f);
        } else {
            mCampInfo3->GetVars().SetVariableFloat("enableLoad", mEnableLoad != 0 ? 1.0f : 0.5f);
            if (gHasCheckPoint != 0) {
                mCampInfo3->GetVars().SetVariableFloat("enableCheckPoint", 1.0f);
            } else {
                mCampInfo3->GetVars().SetVariableFloat("enableCheckPoint", 0.5f);
            }
        }
    }
    if (mState == STATE_INFO) {
        char textName[0x40];
        sprintf(textName, "lw_list_text_select%02d", mInfoCursor);
        MenuCommonTask::instance_->SetTextCursor(mCampInfo3, textName, 0);
    }
}

void NewCampPartsTop::SetupLayouts() {}

void NewCampPartsTop::Open() {
    EnterPage();
    mState = STATE_MENU;
    mCursor = 0;
    mInfoCursor = 1;
    mWaitFrame = 0;
    mEnableLoad = 1;
    if (mLoadTask != 0) {
        mLoadTask->DeleteTask();
        mLoadTask = 0;
    }
    mLoadTask = GameLoadTask::SetTask(this, GameLoadTask::Option("\0", 0));
    mLoadTask->mShowList = 0;
}

void NewCampPartsTop::Close() {
    mState = STATE_MENU;
    mCursor = 0;
    mInfoCursor = 1;
    mWaitFrame = 0;
    if (mLoadTask != 0) {
        mLoadTask->DeleteTask();
        mLoadTask = 0;
    }
}

void NewCampPartsTop::ExecutePage() {
    if (mLoadTask == 0 || !mLoadTask->IsQueriedTask()) {
        return;
    }
    const int* table = GameTask::instance_->IsRevisitedDungeon() ? sRevisitItems : sNormalItems;
    if (mState == STATE_LEAVE) {
        if (++mWaitFrame > 60) {
            switch (table[mInfoCursor]) {
                case INFO_CONTINUE:
                case INFO_LOAD:
                    mCampTask->Close();
                    GameTask::instance_->ContinueGame(0, GameLoadTask::GetSaveData(), 0);
                    if (GameTask::instance_->GetCurrentScene() != 0) {
                        GameTask::instance_->GetCurrentScene()->FreezeTask();
                    }
                    break;
                case INFO_TITLE:
                    GameTask::instance_->DeleteTask();
                    Sequence::instance_->SetNextSequence("Title");
                    break;
                case INFO_LEAVE_DUNGEON:
                    mCampTask->Close();
                    GameTask::instance_->SetGlobalFlag(GLOBAL_FLAG_LEAVE_DUNGEON, 1, 0);
                    if (GameTask::instance_->GetCurrentScene() != 0) {
                        GameTask::instance_->GetCurrentScene()->SetEventWaitFrames(999999);
                    }
                    GameUI::instance_->GetMessageWindow()->Close(1);
                    GameUI::instance_->GetTextMessageWindow()->Close(1);
                    PlayerManager::instance_->SetTaskPause(1);
                    EnemyManager::instance_->SetTaskPause(1);
                    NpcManager::instance_->SetTaskPause(1);
                    if (TacView::instance_ != 0 && TacView::instance_->IsOpen() != 0) {
                        TacView::instance_->Close();
                        GameTask::instance_->CloseBattleView();
                    }
                    if (GameBgm::instance_ != 0) {
                        GameBgm::instance_->ChangeBgm(0, 1.0f, 90, 1, 0);
                    }
                    break;
            }
        }
    } else if (mState == STATE_LOAD) {
        int isSuccess = 0;
        int isError = 0;
        if (table[mInfoCursor] == INFO_CONTINUE) {
            if (mIsReadingHeaders != 0) {
                if (mLoadTask->UpdateReadHeaders() == 0) {
                    if (mLoadTask->mReadState == GameSaveLoadCommon::READ_ERROR) {
                        mIsReadingHeaders = 0;
                        isError = 1;
                    } else {
                        mIsReadingHeaders = 0;
                        mLoadTask->StartLoad(0);
                    }
                }
            } else if (mLoadTask != 0 && !mLoadTask->mBackground->IsProcessing()) {
                if (mLoadTask->mBackground->GetLastError() != 0) {
                    isError = 1;
                } else {
                    mLoadTask->MakeSaveData(0);
                    if (GameLoadTask::GetSaveData()->IsBroken()) {
                        if (GameLoadTask::saveData_ != 0) {
                            delete GameLoadTask::saveData_;
                            GameLoadTask::saveData_ = 0;
                        }
                        isError = 1;
                    } else {
                        isSuccess = 1;
                    }
                }
            }
        } else {
            if (MenuLoadTask::instance_ != 0) {
                if (MenuLoadTask::instance_->mState == CampSaveLoad::STATE_CLOSE) {
                    MenuLoadTask::instance_->DeleteTask();
                    mState = STATE_INFO;
                } else if (MenuLoadTask::instance_->mState == CampSaveLoad::STATE_LOADED) {
                    MenuLoadTask::instance_->DeleteTask();
                    PlaySystemSe(1);
                    isSuccess = 1;
                }
            }
        }
        if (isSuccess != 0) {
            mState = STATE_LEAVE;
            atn::FadeColor* fade = atn::FadeColor::SetTask(GameTask::instance_->GetParent(), 0, 0, 0);
            fade->mDeleteAtEnd = 1;
            fade->mTime = 0;
            fade->mStart = 0;
            fade->mDuration = 45;
            fade->SetHold(30);
            fade->mColorStart = 0;
            fade->mColorEnd = 0xFF000000;
            fade->mDepth = -100000.0f;
            fade->mActive = 1;
        } else if (isError != 0) {
            gHasCheckPoint = 0;
            gIsCheckPointBroken = 1;
            GameLoadTask* load = mLoadTask;
            if (load != 0) {
                load->mHasHeaders = 0;
                load->mReadState = GameSaveLoadCommon::READ_NONE;
            }
            MenuCommonTask::instance_->SetWarningMessage(GameTextList::instance_->GetText(ID_SAVE_BROKEN));
            mState = STATE_WARNING;
            PlaySystemSe(11);
        }
    } else if (mState == STATE_QUESTION) {
        if (MenuCommonTask::instance_->mQuestionCursor == 0) {
            if (table[mInfoCursor] == INFO_CONTINUE) {
                if (mLoadTask != 0) {
                    if (mLoadTask->mHasHeaders == 0) {
                        mLoadTask->StartReadHeaders(0);
                        mIsReadingHeaders = 1;
                    } else {
                        mLoadTask->StartLoad(0);
                    }
                    mState = STATE_LOAD;
                    PlaySystemSe(1);
                } else {
                    mState = STATE_INFO;
                    PlaySystemSe(2);
                }
            } else {
                mState = STATE_LEAVE;
                PlaySystemSe(1);
                atn::FadeColor* fade = atn::FadeColor::SetTask(GameTask::instance_->GetParent(), 0, 0, 0);
                fade->mDeleteAtEnd = 1;
                fade->mTime = 0;
                fade->mStart = 0;
                fade->mDuration = 45;
                fade->SetHold(20);
                fade->mColorStart = 0;
                fade->mColorEnd = 0xFF000000;
                fade->mDepth = -100000.0f;
                fade->mActive = 1;
            }
        } else {
            mState = STATE_INFO;
            PlaySystemSe(2);
        }
    } else if (mState == STATE_INFO) {
        MoveListCursor(&mInfoCursor, 3, 3, 1, 3);
        atn::Pad* pad = atn::Pad::instance_;
        if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
            switch (table[mInfoCursor]) {
                case INFO_CONTINUE:
                    if (GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_SHOP_OPEN) != 0) {
                        PlaySystemSe(11);
                        return;
                    }
                    if (gHasCheckPoint != 0) {
                        MenuCommonTask::instance_->SetCheckMessage(2, 0);
                        mState = STATE_QUESTION;
                    } else {
                        PlaySystemSe(11);
                        return;
                    }
                    break;
                case INFO_LOAD:
                    if (mEnableLoad == 0 || GameTask::instance_->GetGlobalFlag(GLOBAL_FLAG_SHOP_OPEN) != 0) {
                        PlaySystemSe(11);
                        return;
                    }
                    mState = STATE_LOAD;
                    if (MenuLoadTask::instance_ == 0) {
                        MenuLoadTask::SetTask(this, mLoadTask, 0);
                    }
                    break;
                case INFO_TITLE:
                    MenuCommonTask::instance_->SetCheckMessage(1, 0);
                    mState = STATE_QUESTION;
                    break;
                case INFO_LEAVE_DUNGEON:
                    MenuCommonTask::instance_->SetCheckMessage(10, 0);
                    mState = STATE_QUESTION;
                    break;
            }
            PlaySystemSe(1);
        } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
            mState = STATE_MENU;
            PlaySystemSe(2);
        }
    } else if (mState == STATE_WARNING) {
        if (MenuCommonTask::instance_->mIsInfo6Open == 0) {
            mState = STATE_INFO;
            PlaySystemSe(1);
        }
    } else if (mState == STATE_MENU) {
        MoveCursorVertical(1, 3);
        atn::D2A_Task* task = mParts[0].mAnime->GetModel();
        float width = atn::Font::instance_->GetFontSizeUnicode(
            16.0f, task->GetVariableString("string0004(1)(1)")->GetValue(0, 0).c_str(), true, 1, 0.0f);
        task->SetVariablePos("TimePos", 18.0f + width, 0);
        atn::Pad* pad = atn::Pad::instance_;
        if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
            switch (mShownItems[mCursor]->mNo) {
                case ITEM_ITEM:
                    mCampTask->ChangePage(NewCampTask::PAGE_ITEM);
                    break;
                case ITEM_EQUIP:
                    mCampTask->ChangePage(NewCampTask::PAGE_EQUIP);
                    if (atn::SoundManager::instance_ != 0) {
                        atn::SoundManager::instance_->SetPauseCategory(atn::SoundManager::CATEGORY_BGM, 1,
                                                                       atn::SoundManager::PAUSE_CAMP_MENU, 30);
                        atn::SoundManager::instance_->SetPauseCategory(atn::SoundManager::CATEGORY_ENV, 1,
                                                                       atn::SoundManager::PAUSE_CAMP_MENU, 15);
                    }
                    break;
                case ITEM_COLOR:
                    mCampTask->ChangePage(NewCampTask::PAGE_COLOR);
                    if (atn::SoundManager::instance_ != 0) {
                        atn::SoundManager::instance_->SetPauseCategory(atn::SoundManager::CATEGORY_BGM, 1,
                                                                       atn::SoundManager::PAUSE_CAMP_MENU, 30);
                        atn::SoundManager::instance_->SetPauseCategory(atn::SoundManager::CATEGORY_ENV, 1,
                                                                       atn::SoundManager::PAUSE_CAMP_MENU, 15);
                    }
                    break;
                case ITEM_MAP_SELECT:
                    mCampTask->ChangePage(NewCampTask::PAGE_MAP_SELECT);
                    break;
                case ITEM_STATUS:
                    mCampTask->ChangePage(NewCampTask::PAGE_STATUS);
                    break;
                case ITEM_OPTION:
                    mCampTask->ChangePage(NewCampTask::PAGE_OPTION);
                    break;
                case ITEM_HINT:
                    mCampTask->ChangePage(NewCampTask::PAGE_HINT);
                    break;
                case ITEM_INFO:
                    mState = STATE_INFO;
                    mInfoCursor = 2;
                    mEnableLoad = gHasSaveData;
                    if (mEnableLoad != 0) {
                        mInfoCursor = 1;
                    }
                    break;
            }
            PlaySystemSe(6);
        } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
            mCampTask->StartClose();
        }
    }
}

void NewCampPartsTop::EnterPage() {
    mShownItems.clear();
    for (int i = 0; i < 8; i++) {
        mMenuItems[i].mList->SetVisible(0);
        mMenuItems[i].mListShine->SetVisible(0);
    }
    for (int i = 0; i < 8; i++) {
        mMenuItems[i].mList->SetVisible(1);
        mShownItems.push_back(&mMenuItems[i]);
    }
    mItemNum = mShownItems.size();
    mRowNum = mShownItems.size();
    ResetFrameOn();
}
