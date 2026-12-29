#include "NewCampPartsHint.h"

#include <stdio.h>

#include "CampCommon.h"
#include "GameTask.h"
#include "GameTextList.h"
#include "MemoryTag.h"
#include "MenuCommonTask.h"
#include "NewCampTask.h"
#include "TutorialTask.h"
#include "atn/D2A_Task.h"
#include "atn/D2A_TaskInstance.h"
#include "atn/D3Anime.h"
#include "atn/D3AnimeInstance.h"
#include "atn/MatrixUtil.h"
#include "atn/MindowsFolder.h"
#include "atn/Pad.h"
#include "atn/Vector4.h"
#include "db/TutorialInfo.h"

static const NewCampPartsBase::PartName sPartNames[NewCampPartsHint::PART_NUM] = {
    {"shop_board01_0001", "hint_logo.d2a", false},
    {"item_board01_0001", "", false},
    {"shop_board03_1001", "", false},
    {"protector_in_board18_1001", "", false},
    {"protector_in_board18_1002", "", false},
    {"shop_board04_1001", "item_menu.d2a", false},
    {"shop_board04_1002", "item_menu.d2a", false},
    {"shop_board04_1003", "item_menu.d2a", false},
    {"shop_board04_1004", "item_menu.d2a", false},
    {"shop_board04_1005", "item_menu.d2a", false},
    {"shop_board04_1006", "item_menu.d2a", false},
    {"shop_board04_1007", "item_menu_all.d2a", false},
};

static const char* const sLocatorSetName = "hint_board";

static const struct {
    int mCategory;  // +0x00, for db::TutorialInfo::mCategory, -1 for all
    int mText;      // +0x04, for GameTextList
} sCategories[NewCampPartsHint::CATEGORY_NUM] = {
    {1, ID_TUTORIAL_CATE_CONTROL}, {2, ID_TUTORIAL_CATE_SKILL}, {3, ID_TUTORIAL_CATE_BATTLE},
    {4, ID_TUTORIAL_CATE_TOWN}, {5, ID_TUTORIAL_CATE_MENU}, {6, ID_TUTORIAL_CATE_SYSTEM}, {-1, ID_TUTORIAL_CATE_ALL}
};

NewCampPartsHint* NewCampPartsHint::SetTask(NewCampTask* parent) {
    if (parent != 0) {
        return new (MEMORY_TAG_1, "", "", 0) NewCampPartsHint(parent);
    }
    return 0;
}

NewCampPartsHint::NewCampPartsHint(NewCampTask* parent)
    : NewCampPartsBase(parent),
      mHintState(STATE_CATEGORY),
      mUnkD8(0),
      mUnkE0(0),
      mCategory(0),
      mListCursor(0),
      mListTop(0),
      mItemListBase(0),
      mTextNoItem(0),
      mScrollBar(0),
      mIsPopup(0),
      mOpenRate(1.0f),
      mMoveOffset(292.0f, 0.0f, 0.0f),
      mOpenOffset(-150.0f, 0.0f, -100.0f) {
    mFolderName = "hint_board";
    mPartNum = PART_NUM;
    if (mPartNum > 0) {
        mParts.reset(new (MEMORY_TAG_1, "", "", 0) LayoutPart[mPartNum]);
        CreateParts(mPartNum, mParts.get(), sPartNames, 0, 0);
        StartParts(mPartNum, mParts.get(), 1);
    }
    mItemListBase = atn::D3Anime::SetTask(this, "/data/d2anime/item_list_base.d2a", 1);
    mItemListBase->SetTaskPause(1);
    mTextNoItem = atn::D3Anime::SetTask(this, "/data/d2anime/shop_text_noitem.d2a", 1);
    mTextNoItem->SetTaskPause(1);
    for (int i = 0; i < ROW_NUM; i++) {
        mTutorialList[i] = atn::D3AnimeInstance::SetTask(this, "/data/d2anime/hint_tutorial_list.d2a", 1);
        mTutorialList[i]->SetTaskPause(1);
    }
    mScrollBar = atn::D3AnimeInstance::SetTask(this, "scroll_bar.d2a", 1);
    mScrollBar->SetTaskPause(1);
    mXsca.LoadRequest("camera/ui/shop_camera.xsca");
    mTutorial = atn::Color(55.0f / 255.0f, 136.0f / 255.0f, 1.0f, 1.0f);
    mTutorialShadow = atn::Color(0.0f, 0.0f, 0.0f, 1.0f);
    mTips = atn::Color(239.0f / 255.0f, 204.0f / 255.0f, 69.0f / 255.0f, 1.0f);
    mTipsShadow = atn::Color(0.0f, 0.0f, 0.0f, 1.0f);
    mOffsetPos = atn::Vector3(20.0f, -10.0f, -75.0f);
    mTutorialTask = 0;
    mTutorialWaitFrame = 0;
}

NewCampPartsHint::~NewCampPartsHint() {}

int NewCampPartsHint::IsLoading() {
    return 0;
}

void NewCampPartsHint::SetMap(MapTask* map) {
    PlaceParts(map, mParts.get(), sPartNames, mPartNum, sLocatorSetName);
    mPageTimer = -1.0f;
    mItemListBase->SetTaskPause(0);
    mTextNoItem->SetTaskPause(0);
    for (int i = 0; i < ROW_NUM; i++) {
        mTutorialList[i]->SetTaskPause(0);
    }
    mScrollBar->SetTaskPause(0);
    mCursor = 0;
    mItemNum = 0;
    mTop = 0;
    mRowNum = 0;
    mCategory = 0;
    SetLayoutVisible(0);
}

void NewCampPartsHint::Execute() {
    SetupLayouts();
    if (IsActivePage()) {
        mOpenRate = atn::Lerp(mOpenRate, 0.0f, 0.2f);
    } else {
        mOpenRate = atn::Lerp(mOpenRate, 1.0f, 0.2f);
    }
}

void NewCampPartsHint::Draw() {
    int isActive = 0;
    if (IsActivePage() && mCampTask->IsCameraMove() != 1) {
        isActive = 1;
    }
    SetLayoutVisible(isActive);

    atn::Vector3 offset = mMoveOffset * 0.0f;
    offset += mOpenOffset * mOpenRate;
    for (int i = 0; i < mPartNum; i++) {
        LayoutPart* part = &mParts[i];
        UpdatePartMotion(part, 0,
                         atn::MotionBuffer::FLAG_TRANSLATION | atn::MotionBuffer::FLAG_ROTATION |
                         atn::MotionBuffer::FLAG_SCALE, 0.0f);
        atn::Matrix3x4 matrix(part->GetInstance()->mMtx);
        atn::Vector3 position = matrix.GetTranslation() + offset;
        matrix.SetTranslation(position);
        part->GetInstance()->SetMatrix(matrix);
        SetPartRotation(part, "reference");
        PlacePart(part, "reference");
        UpdatePartScale(part);
    }

    char name[0x40];
    atn::D2ARect rect;
    LayoutPart* cursor = &mParts[mCategory + PART_CATEGORY];
    for (int i = 0; i < CATEGORY_NUM; i++) {
        LayoutPart* part = &mParts[i + PART_CATEGORY];
        if (part->mAnime->GetModel() != 0) {
            if (mCategory == i) {
                part->mAnime->GetModel()->SetTimer(11.0f);
                if (isActive) {
                    int isList = mHintState != STATE_CATEGORY;
                    sprintf(name, "cursor_point");
                    rect = cursor->mAnime->GetModel()->GetRect(name);
                    PlaceCursor(cursor->mAnime->GetModel(), 0, cursor, &rect, isList);
                }
            } else {
                part->mAnime->GetModel()->SetTimer(10.0f);
            }
        }
    }

    LayoutPart* list = &mParts[PART_LIST];
    PlaceAnime(list, mItemListBase, atn::Vector3(0.0f, 0.0f, 0.0f), atn::Vector3(1.0f, 1.0f, 1.0f), "reference");
    PlaceAnime(list, mTextNoItem, atn::Vector3(0.0f, 0.0f, 0.0f), atn::Vector3(1.0f, 1.0f, 1.0f), "reference");
    PlaceAnime(list, mScrollBar, atn::Vector3(0.0f, 0.0f, 0.0f), atn::Vector3(1.0f, 1.0f, 1.0f), "reference");
    if (mItemListBase->GetModel() != 0) {
        for (int i = 0; i < ROW_NUM; i++) {
            if (mTutorialList[i]->GetModel() != 0) {
                sprintf(name, "item_list%d", i + 1);
                rect = mItemListBase->GetModel()->GetRect(name);
                mTutorialList[i]->GetModel()->SetVariableRect("base_point", rect);
                PlaceAnime(list, mTutorialList[i], atn::Vector3(0.0f, 0.0f, 0.0f), atn::Vector3(1.0f, 1.0f, 1.0f),
                           "reference");
            }
        }
        if (mHintState == STATE_LIST || mHintState == STATE_TUTORIAL) {
            int isTutorial = mHintState != STATE_LIST;
            int row = mListCursor - mListTop;
            sprintf(name, "item_cursor%d", row + 1);
            rect = mItemListBase->GetModel()->GetRect(name);
            SetPartCursor(mTutorialList[row]->GetModel(), 0, list, &rect, isTutorial);
        }
        if (mScrollBar->GetModel() != 0) {
            sprintf(name, "scroll_point");
            rect = mItemListBase->GetModel()->GetRect(name);
            mScrollBar->GetModel()->SetVariableRect("basePos", rect);
            mScrollBar->GetModel()->SetVariableFloat("s_hightMax", 245.0f);
            SetScrollBar(mScrollBar->GetModel(), mListTop, mTutorials.size(), ROW_NUM);
        }
    }
}

// Lists the tutorials of the chosen category that the player knows.
inline void NewCampPartsHint::MakeList() {
    int category = sCategories[mCategory].mCategory;
    mTutorials.clear();
    int num = GetTutorialInfoNum();
    for (int i = 0; i < num; i++) {
        const db::TutorialInfo* info = GetTutorialInfoByIndex(i);
        if (info != 0 && GameTask::instance_->GetGlobalFlag(info->mNo) > 0 && info->mCategory < 7 &&
            (category < 0 || info->mCategory == category)) {
            mTutorials.push_back(info);
        }
    }
    SetListTexts();
}

void NewCampPartsHint::SetupLayouts() {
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
    if (mItemListBase->IsLoading()) {
        isLoaded = 0;
    }
    if (mTextNoItem->IsLoading()) {
        isLoaded = 0;
    }
    for (int i = 0; i < ROW_NUM; i++) {
        if (mTutorialList[i]->IsLoading()) {
            isLoaded = 0;
        }
    }
    if (!isLoaded) {
        return;
    }

    for (int i = 0; i < mPartNum; i++) {
        StartLayoutAnime(mParts[i].mAnime, 1, 0.0f, 0, 0.0f);
    }
    StartLayoutAnime(mItemListBase, 1, 0.0f, 0, 1.0f);
    StartLayoutAnime(mTextNoItem, 0, 0.0f, 0, 1.0f);
    for (int i = 0; i < ROW_NUM; i++) {
        StartLayoutAnime(mTutorialList[i], 0, 0.0f, 0, 1.0f);
    }
    StartLayoutAnime(mScrollBar, 1, 0.0f, 0, 1.0f);
    for (int i = 0; i < CATEGORY_NUM; i++) {
        LayoutPart* part = &mParts[i + PART_CATEGORY];
        if (part->mAnime->GetModel() != 0) {
            const wchar_t* text = GameTextList::instance_->GetText(sCategories[i].mText);
            part->mAnime->GetModel()->SetVariableString("name", text);
            part->mAnime->GetModel()->SetTimerStep(0.0f);
            part->mAnime->GetModel()->SetTimer(10.0f);
        }
    }
    if (mTextNoItem->GetModel() != 0) {
        const wchar_t* text = GetMenuText(0, 10050);
        mTextNoItem->GetModel()->SetVariableString("message", text);
    }
    if (IsActivePage()) {
        SetLayoutVisible(0);
    }
    MakeList();
    ResetFrameOn();
    mNeedsSetup = false;
}

void NewCampPartsHint::SetLayoutVisible(int visible) {
    for (int i = 0; i < mPartNum; i++) {
        if (mParts[i].mShowWithPage) {
            if (mParts[i].GetAnime() != 0) {
                mParts[i].GetAnime()->SetVisible(visible);
            }
            if (mParts[i].GetLocator() != 0) {
                mParts[i].GetLocator()->mFlag.mIsHidden = visible == 0;
            }
        }
    }
}

void NewCampPartsHint::Open() {
    mListCursor = 0;
    mListTop = 0;
    mCategory = 0;
    SetState(STATE_CATEGORY);
    if (mTutorialTask != 0) {
        mTutorialTask->DeleteTask();
        mTutorialTask = 0;
    }
    mTutorialWaitFrame = 0;
    mIsPopup = 0;
    mNeedsSetup = true;
}

void NewCampPartsHint::Close() {
    mCursor = 0;
    mUnkD8 = 0;
    mPageTimer = -1.0f;
    mIsFirstFrame = false;
    mOpenRate = 1.0f;
    if (mTutorialTask != 0) {
        mTutorialTask->DeleteTask();
        mTutorialTask = 0;
    }
    mTutorialWaitFrame = 0;
    if (mIsPopup != 0) {
        GameTask::instance_->ClearTutorialPopup();
    }
    mIsPopup = 0;
    mNeedsSetup = false;
}

void NewCampPartsHint::EnterPage() {
    mUnkD8 = 0;
    mUnkE0 = 0;
    mCursor = 0;
    mItemNum = 0;
    mHintState = STATE_CATEGORY;
    mOpenRate = 1.0f;
    mIsFirstFrame = true;
    mListCursor = 0;
    mListTop = 0;
    mCategory = 0;
    if (mTutorialTask != 0) {
        mTutorialTask->DeleteTask();
        mTutorialTask = 0;
    }
    mTutorialWaitFrame = 0;
    MakeList();
}

void NewCampPartsHint::ExecutePage() {
    mPageTimer = 1.0f;
    mIsFirstFrame = false;
    switch (mHintState) {
        case STATE_CATEGORY:
            UpdateCategory();
            break;
        case STATE_LIST:
            UpdateList();
            break;
        case STATE_TUTORIAL:
            if (mTutorialTask == 0) {
                if (--mTutorialWaitFrame <= 0) {
                    SetState(STATE_LIST);
                }
            } else if (mTutorialTask->IsQueriedTask() && mTutorialTask->mState == TutorialTask::STATE_LOAD) {
                mTutorialTask->Start(mCampTask->mCamera);
            } else if (mTutorialTask->mState == TutorialTask::STATE_END) {
                mTutorialTask->DeleteTask();
                mTutorialTask = 0;
                mTutorialWaitFrame = 15;
            }
            break;
    }
}

void NewCampPartsHint::SetState(int state) {
    mHintState = state;
    switch (state) {
        case STATE_CATEGORY:
            SetListTexts();
            break;
        case STATE_LIST:
            SetListTexts();
            break;
        case STATE_TUTORIAL:
            SetListTexts();
            if (mListCursor < (int)mTutorials.size()) {
                const db::TutorialInfo* info = mTutorials[mListCursor];
                if (info->mIsPopup != 0) {
                    mIsPopup = 1;
                    if (GameTask::instance_ != 0) {
                        GameTask::instance_->ClearTutorialPopup();
                        GameTask::instance_->StartTutorial(mTutorials[mListCursor]->mNo);
                    }
                    SetState(STATE_LIST);
                } else {
                    mTutorialTask = TutorialTask::SetTask(this, info->mNo, 0);
                }
            }
            break;
    }
}

inline void NewCampPartsHint::ResetList() {
    mListTop = 0;
    mListCursor = 0;
    MakeList();
}

void NewCampPartsHint::UpdateCategory() {
    int category = mCategory;
    MoveListCursor(&mCategory, CATEGORY_NUM, 7, 1, 4);
    if (category != mCategory) {
        ResetList();
    }
    atn::Pad* pad = atn::Pad::instance_;
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        PlaySystemSe(8);
        mCampTask->ChangePage(NewCampTask::PAGE_TOP);
        mPageTimer = -1.0f;
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        if (mTutorials.empty()) {
            PlaySystemSe(11);
        } else {
            PlaySystemSe(1);
            SetState(STATE_LIST);
        }
    }
}

void NewCampPartsHint::UpdateList() {
    atn::Pad* pad = atn::Pad::instance_;
    int index = mListCursor;
    MoveListCursor(&mListCursor, &mListTop, mTutorials.size(), ROW_NUM, 1, 3);
    if (index != mListCursor) {
        SetListTexts();
    }
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        PlaySystemSe(2);
        SetState(STATE_CATEGORY);
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
        if (mListCursor < (int)mTutorials.size()) {
            if (GameTask::instance_->GetGlobalFlag(mTutorials[mListCursor]->mNo) >= 1) {
                PlaySystemSe(1);
                SetState(STATE_TUTORIAL);
            } else {
                PlaySystemSe(11);
            }
        }
    }
}

void NewCampPartsHint::SetListTexts() {
    for (int i = 0; i < ROW_NUM; i++) {
        atn::D2A_TaskInstanceBase<32, 8>* model = mTutorialList[i]->GetModel();
        if (model != 0) {
            int isShown = 0;
            int index = mListTop + i;
            if (index < (int)mTutorials.size()) {
                const db::TutorialInfo* info = mTutorials[index];
                if (info != 0 && GameTask::instance_->GetGlobalFlag(info->mNo) >= 1) {
                    model->SetVariableString("item", info->mItemText.c_str());
                    if (info->mIsPopup != 0) {
                        model->SetVariableUv("iconUvMask", atn::Vector4(0.5f, 0.0f, 1.0f, 1.0f));
                        model->SetVariableColor("iconCol", 200.0f, 230.0f, 255.0f);
                    } else {
                        model->SetVariableUv("iconUvMask", atn::Vector4(0.0f, 0.0f, 0.5f, 1.0f));
                        model->SetVariableColor("iconCol", 244.0f, 233.0f, 192.0f);
                    }
                    if (mHintState == STATE_LIST && index == mListCursor) {
                        model->SetVariableColor("pushCol", 255.0f, 0);
                    } else {
                        model->SetVariableColor("pushCol", 0.0f, 0);
                    }
                    isShown = 1;
                }
            }
            mTutorialList[i]->SetVisible(isShown);
        }
    }
    if (!mTutorials.empty()) {
        mTextNoItem->SetVisible(0);
    } else {
        mTextNoItem->SetVisible(1);
    }
}

void NewCampPartsHint::SetMindows(atn::MindowsFolder* parent) {
    atn::MindowsFolder* folder = parent->AddFolder(mFolderName.c_str());
    folder->AddVector3("MoveOffset", &mMoveOffset, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
    folder->AddColorRGB("Tutorial", &mTutorial, 0.0f, 1.0f, 0.1f, 0, 0);
    folder->AddColorRGB("TutorialShadow", &mTutorialShadow, 0.0f, 1.0f, 0.1f, 0, 0);
    folder->AddColorRGB("Tips", &mTips, 0.0f, 1.0f, 0.1f, 0, 0);
    folder->AddColorRGB("TipsShadow", &mTipsShadow, 0.0f, 1.0f, 0.1f, 0, 0);
    folder->AddVector3("OpenOffset", &mOpenOffset, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
    folder->AddVector3("OffsetPos", &mOffsetPos, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
    folder->AddVector3("OffsetScl", &mOffsetScl, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
    folder->AddVector3("LocatorScl", &mLocatorScl, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
    folder->AddVector3("BasePos", &mBasePos, -1000000.0f, 1000000.0f, 1.0f, 0, 0);
}

void NewCampPartsHint::ResetFrameOn() {
    float frameOn = 0.0f;
    for (int i = 0; i < mPartNum; i++) {
        if (mParts[i].mAnime != 0 && mParts[i].mAnime->GetModel() != 0) {
            mParts[i].mAnime->GetModel()->GetVars().SetVariableFloat("frameOn", frameOn);
        }
    }
    if (mItemListBase->GetModel() != 0) {
        mItemListBase->GetModel()->GetVars().SetVariableFloat("frameOn", frameOn);
    }
}
