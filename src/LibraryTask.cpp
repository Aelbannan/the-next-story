#include "LibraryTask.h"

#include "BookTask.h"
#include "CampCommon.h"
#include "GameTask.h"
#include "MemoryTag.h"
#include "MenuCommonTask.h"
#include "atn/Csv.h"
#include "atn/Font.h"
#include "atn/Keyboard.h"
#include "atn/Pad.h"
#include "atn/SE.h"
#include "atn/StringUtil.h"
#include "atn/WordWrap.h"

#include <algorithm>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static float sFontW = 14.0f;
static float sFontH = 12.0f;
static float sFontWindowW = 215.0f;
static int sLineNum = 19;
static float sLineSpace = 2.0f;

static const char* const sSoundNames[] = {
    "SE_EV1605_001",  // open a book
    "SE_EV1605_003",  // close it
    "SE_EV1605_002"   // turn the page
};

LibraryTask* LibraryTask::instance_;

LibraryTask* LibraryTask::SetTask(atn::Task* parent) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) LibraryTask(parent);
    }
    return instance_;
}

LibraryTask::LibraryTask(atn::Task* parent)
    : atn::Task(parent),
      mPreviousState(STATE_LIST),
      mState(STATE_LIST),
      mCursor(0),
      mScroll(0),
      mBook(0) {
    mLogo = atn::D2A_Task::SetTask(this, "/data/d2anime/library_logo.d2a", 0);
    mLogo->SetTaskPause(1);
    mListBase = atn::D2A_Task::SetTask(this, "/data/d2anime/library_list_base.d2a", 0);
    mListBase->SetTaskPause(1);
    for (int i = 0; i < ROW_MAX; i++) {
        mRows[i] = atn::D2A_TaskInstance::SetTask(this, "/data/d2anime/library_list.d2a");
        mRows[i]->SetTaskPause(1);
    }
    mArrowL = atn::D2A_Task::SetTask(this, "/data/d2anime/library_arrow_l.d2a", 0);
    mArrowL->SetTaskPause(1);
    mArrowR = atn::D2A_Task::SetTask(this, "/data/d2anime/library_arrow_r.d2a", 0);
    mArrowR->SetTaskPause(1);
    mScrollBar = atn::D2A_TaskInstance::SetTask(this, "scroll_bar.d2a");
    mScrollBar->SetTaskPause(1);
    mTable.LoadRequest("database/library/book_table_xx.u16");
    atn::SE::LoadBank("GROUP_EV1605");
}

LibraryTask::~LibraryTask() {
    if (instance_ != 0) {
        instance_ = 0;
    }
    atn::SE::ReleaseBank("GROUP_EV1605");
}

bool LibraryTask::Query() {
    if (mTable.IsLoading()) {
        return false;
    }
    if (!IsChildTaskAllQueried()) {
        return false;
    }
    LoadTable(mTable.GetBuffer(), mTable.GetSize(), 0);
    StartTextLayout(mLogo, 0.0f, 1, 1.0f, 0);
    mLogo->FreezeTask();
    StartTextLayout(mListBase, 0.0f, 1, 1.0f, 0);
    StartTextLayout(mArrowL, 0.0f, 1, -1.0f, 0);
    StartTextLayout(mArrowR, 0.0f, 1, -1.0f, 0);
    PlayLayout(mScrollBar, 0.0f, 1, 1.0f, 0);
    mListBase->FreezeTask();
    for (int i = 0; i < ROW_MAX; i++) {
        PlayLayout(mRows[i], 0.0f, 1, 1.0f, 0);
        mRows[i]->FreezeTask();
    }
    atn::MindowsFolder* folder = mMindows.CreateFolder("Library");
    folder->AddFloat("FontW", &sFontW, -1000.0f, 1000.0f, 0.1f, 0, 0);
    folder->AddFloat("FontH", &sFontH, -1000.0f, 1000.0f, 0.1f, 0, 0);
    folder->AddFloat("FontWindowW", &sFontWindowW, -1000.0f, 1000.0f, 0.1f, 0, 0);
    folder->AddInt("LineNum", &sLineNum, 0, 10000, 1, 0, 0);
    folder->AddFloat("LineSpace", &sLineSpace, -1000.0f, 1000.0f, 0.1f, 0, 0);
    return true;
}

void LibraryTask::Execute() {
    if (atn::Keyboard::instance_ != 0 && atn::Keyboard::instance_->Press(atn::Keyboard::PORT_0, 0x34)) {
        LoadTable(mTable.GetBuffer(), mTable.GetSize(), 1);
    }
    switch (mState) {
        case STATE_LIST: {
            MoveListCursor(&mCursor, &mScroll, mBooks.size(), ROW_MAX, 1, 3);
            atn::Pad* pad = atn::Pad::instance_;
            if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_A)) {
                atn::SE::Play(sSoundNames[0], 1.0f, 0, -1);
                ChangeState(STATE_BOOK);
            } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
                PlaySystemSe(2);
                ChangeState(STATE_CLOSE);
            }
            break;
        }
        case STATE_BOOK:
            if (mBook == 0 || mBook->IsEnd()) {
                if (mBook != 0) {
                    mBook->DeleteTask();
                    mBook = 0;
                }
                ChangeState(STATE_LIST);
            }
            break;
    }
}

void LibraryTask::Draw() {
    mLogo->FreezeTask();
    mListBase->FreezeTask();
    for (int i = 0; i < ROW_MAX; i++) {
        mRows[i]->FreezeTask();
    }
    mScrollBar->FreezeTask();
    mArrowL->SetTimerStep(-2.0f);
    mArrowR->SetTimerStep(-2.0f);
    if (mBook != 0) {
        int flashL = mBook->GetFlashL();
        int flashR = mBook->GetFlashR();
        if (flashL > 7) {
            mArrowL->GetVars().SetVariableFloat("flash", (10 - flashL) / 3.0f);
        } else if (flashL < 3) {
            mArrowL->GetVars().SetVariableFloat("flash", flashL / 3.0f);
        } else {
            mArrowL->GetVars().SetVariableFloat("flash", 1.0f);
        }
        if (flashR > 7) {
            mArrowR->GetVars().SetVariableFloat("flash", (10 - flashR) / 3.0f);
        } else if (flashR < 3) {
            mArrowR->GetVars().SetVariableFloat("flash", flashR / 3.0f);
        } else {
            mArrowR->GetVars().SetVariableFloat("flash", 1.0f);
        }
    } else {
        mArrowL->GetVars().SetVariableFloat("flash", 0.0f);
        mArrowR->GetVars().SetVariableFloat("flash", 0.0f);
    }
    switch (mState) {
        case STATE_LIST:
            DrawList();
            break;
        case STATE_BOOK:
            DrawBook();
            break;
    }
}

void LibraryTask::ChangeState(int state) {
    mPreviousState = mState;
    mState = state;
    switch (state) {
        case STATE_CLOSE:
            if (GameTask::instance_ != 0) {
                GameTask::instance_->CloseLibrary();
            }
            break;
        case STATE_BOOK:
            if (mCursor < (int)mBooks.size()) {
                Book& book = mBooks[mCursor];
                if (mBook != 0) {
                    mBook->DeleteTask();
                    mBook = 0;
                }
                mBook = new (MEMORY_TAG_1, "", "", 0) BookTask(this, book.mFile, book.mName);
                if (GameTask::instance_->GetGlobalFlag(book.mFlag) == 1) {
                    GameTask::instance_->SetGlobalFlag(book.mFlag, 2, 0);
                }
            } else {
                ChangeState(STATE_LIST);
            }
            break;
    }
}

void LibraryTask::DrawList() {
    mLogo->MeltTask();
    DrawRows();
    int cursor = mCursor;
    if (mBooks.size() != 0) {
        if (mLogo->IsFinished()) {
            char name[0x40];
            sprintf(name, "list_cursor%d", cursor - mScroll + 1);
            atn::D2ARect rect = mListBase->GetRect(name);
            MenuCommonTask::GetInstance()->SetLayoutCursor(mRows[mCursor - mScroll], 0, &rect, 0);
        }
        atn::D2ARect rect = mListBase->GetRect("sb_null");
        mScrollBar->SetVariableRect("basePos", rect);
        mScrollBar->SetVariableFloat("s_hightMax", 250.0f);
        mScrollBar->MeltTask();
        SetScrollBar(mScrollBar, mScroll, mBooks.size(), ROW_MAX);
    }
    mLogo->SetTimerStep(1.0f);
    for (int i = 0; i < ROW_MAX; i++) {
        mRows[i]->SetStep(1.0f);
    }
}

void LibraryTask::DrawBook() {
    mLogo->MeltTask();
    DrawRows();
    mLogo->SetTimerStep(-1.0f);
    for (int i = 0; i < ROW_MAX; i++) {
        mRows[i]->SetStep(-1.0f);
    }
    if (mBook != 0 && !mBook->IsClosing()) {
        int pageNum = mBook->GetPageNum();
        int page = mBook->GetPage();
        if (page < pageNum - 1) {
            mArrowR->SetTimerStep(2.0f);
        }
        if (page > 0) {
            mArrowL->SetTimerStep(2.0f);
        }
    }
}

void LibraryTask::LoadTable(const char* data, unsigned int size, int addFlags) {
    mBooks.clear();
    atn::CsvU csv((const wchar_t*)data, size / sizeof(wchar_t));
    do {
        const wchar_t* cell = csv.GetNextCell();
        if (cell[0] == L';' || cell[0] == L'#') {
            continue;
        }
        Book book;
        book.mFlag = atn::atoi(cell);
        if (book.mFlag != 0 && GameTask::instance_ != 0 && GameTask::instance_->GetGlobalFlag(book.mFlag) == 0) {
            if (addFlags == 0) {
                continue;
            }
            GameTask::instance_->SetGlobalFlag(book.mFlag, 1, 0);
        }
        atn::Font* font = atn::Font::instance_;
        font->ConvertSjis(book.mFile, csv.GetNextCell(), sizeof(book.mFile));
        wcscpy(book.mName, csv.GetNextCell());
        mBooks.push_back(book);
    } while (csv.NextLine());
}

void LibraryTask::DrawRows() {
    mListBase->MeltTask();
    atn::D2ARect rect;
    for (int i = 0; i < ROW_MAX; i++) {
        char name[0x40];
        sprintf(name, "list_point%d", i + 1);
        rect = mListBase->GetRect(name);
        mRows[i]->SetVariableRect("basePos", rect);
        int index = i + mScroll;
        if (index < (int)mBooks.size()) {
            Book& book = mBooks[index];
            bool isNew = book.mFlag > 0 && GameTask::instance_->GetGlobalFlag(book.mFlag) == 1;
            mRows[i]->SetVariableString("bookName", book.mName);
            mRows[i]->SetVariableFloat("newIcon", isNew ? 1.0f : 0.0f);
            mRows[i]->MeltTask();
        }
    }
}

static const char* const sPageLayoutNames[BookTask::LAYOUT_MAX] = {
    "library_book_list2.d2a",
    "library_book_list.d2a",
    "library_book_pic.d2a"
};

BookTask::BookTask(atn::Task* parent, const char* file, const wchar_t* name)
    : atn::Task(parent),
      mPreviousState(STATE_FADE_IN),
      mState(STATE_FADE_IN),
      mLoadState(LOAD_STATE_FILES),
      mFade(0.0f),
      mTextFade(0.0f),
      mFlashL(0),
      mFlashR(0),
      mPage(0) {
    mBase = atn::D2A_Task::SetTask(this, "/data/d2anime/library_book_base.d2a", 0);
    mBase->SetTaskPause(1);
    for (int i = 0; i < LAYOUT_MAX; i++) {
        mLeft[i] = atn::D2A_Task::SetTask(this, sPageLayoutNames[i], 0);
        mLeft[i]->SetTaskPause(1);
        mRight[i] = atn::D2A_Task::SetTask(this, sPageLayoutNames[i], 0);
        mRight[i]->SetTaskPause(1);
    }
    mName = name;
    char path[0x100];
    sprintf(path, "database/library/%s_xx.u16", file);
    mFile.LoadRequest(path);
}

BookTask::~BookTask() {
    mPages.Destroy();
}

bool BookTask::Query() {
    if (mLoadState == LOAD_STATE_FILES) {
        if (mFile.IsLoading()) {
            return false;
        }
        if (!IsChildTaskAllQueried()) {
            return false;
        }
        LoadPages(mFile.GetBuffer(), mFile.GetSize());
        StartTextLayout(mBase, 0.0f, 1, 1.0f, 0);
        mBase->GetVars().SetVariableFloat("fade", 0.0f);
        mBase->FreezeTask();
        for (int i = 0; i < LAYOUT_MAX; i++) {
            StartTextLayout(mLeft[i], 0.0f, 1, 1.0f, 0);
            mLeft[i]->FreezeTask();
            StartTextLayout(mRight[i], 0.0f, 1, 1.0f, 0);
            mRight[i]->FreezeTask();
        }
        mLoadState = LOAD_STATE_PICTURES;
    } else if (mLoadState == LOAD_STATE_PICTURES) {
        for (unsigned int i = 0; i < mPages.size(); i++) {
            if (mPages[i].mPicture.IsLoading()) {
                return false;
            }
        }
        Page& page = mPages[0];
        if (page.mLeftLayout == LAYOUT_PICTURE) {
            mLeft[LAYOUT_PICTURE]->SetMaskTexture("picture", page.mPicture.mHandle.GetName());
        }
        if (page.mRightLayout == LAYOUT_PICTURE) {
            mRight[LAYOUT_PICTURE]->SetMaskTexture("picture", page.mPicture.mHandle.GetName());
        }
        mLoadState = LOAD_STATE_READY;
        return true;
    }
    return false;
}

void BookTask::Execute() {
    mFlashL = 0 > mFlashL - 1 ? 0 : mFlashL - 1;
    mFlashR = 0 > mFlashR - 1 ? 0 : mFlashR - 1;
    if (mState == STATE_READ) {
        UpdatePad();
    }
    UpdateState();
}

void BookTask::Draw() {
    mBase->FreezeTask();
    for (int i = 0; i < LAYOUT_MAX; i++) {
        mLeft[i]->FreezeTask();
        mRight[i]->FreezeTask();
    }
    DrawPages();
}

void BookTask::ChangeState(int state) {
    mPreviousState = mState;
    mState = state;
    switch (state) {
        case STATE_NEXT:
            mFlashR = 10;
            mBase->ResetTimer();
            break;
        case STATE_PREVIOUS:
            mFlashL = 10;
            mBase->SetTimerEnd();
            break;
    }
}

void BookTask::UpdateState() {
    switch (mState) {
        case STATE_FADE_IN:
            mBase->SetTimerEnd();
            mBase->SetTimerStep(0.0f);
            mFade = 1.0f < mFade + 0.1f ? 1.0f : mFade + 0.1f;
            if (mFade >= 1.0f) {
                ChangeState(STATE_READ);
            }
            break;
        case STATE_FADE_OUT:
            mBase->SetTimerEnd();
            mBase->SetTimerStep(0.0f);
            mFade = 0.0f > mFade - 0.1f ? 0.0f : mFade - 0.1f;
            if (mFade <= 0.0f) {
                ChangeState(STATE_END);
            }
            break;
        case STATE_READ:
            mBase->SetTimerEnd();
            mBase->SetTimerStep(0.0f);
            mFade = 1.0f;
            break;
        case STATE_NEXT:
            mBase->SetTimerStep(2.0f);
            if (mBase->IsFinished()) {
                ChangeState(STATE_READ);
            }
            break;
        case STATE_PREVIOUS:
            mBase->SetTimerStep(-2.0f);
            if (mBase->GetTimer() <= 0.0f) {
                ChangeState(STATE_READ);
            }
            break;
    }
    switch (mState) {
        case STATE_FADE_IN:
        case STATE_READ:
        case STATE_FADE_OUT:
            mTextFade = mFade;
            break;
        case STATE_NEXT:
        case STATE_PREVIOUS: {
            float timer = mBase->GetTimer();
            if (timer < 6.0f) {
                mTextFade = 1.0f - timer / 6.0f;
            } else if (fabsf(timer - 16.0f) < FLT_EPSILON) {
                mTextFade = 0.0f;
                if (mState == STATE_NEXT) {
                    mPage++;
                } else if (mState == STATE_PREVIOUS) {
                    mPage--;
                }
                Page& page = mPages[mPage];
                if (page.mLeftLayout == LAYOUT_PICTURE) {
                    mLeft[LAYOUT_PICTURE]->SetMaskTexture("picture", page.mPicture.mHandle.GetName());
                }
                if (page.mRightLayout == LAYOUT_PICTURE) {
                    mRight[LAYOUT_PICTURE]->SetMaskTexture("picture", page.mPicture.mHandle.GetName());
                }
            } else if (timer > mBase->GetLastFrame() - 6.0f) {
                mTextFade = 1.0f - (mBase->GetLastFrame() - timer) / 6.0f;
            } else {
                mTextFade = 0.0f;
            }
            break;
        }
    }
}

void BookTask::UpdatePad() {
    atn::Pad* pad = atn::Pad::instance_;
    if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_B)) {
        atn::SE::Play(sSoundNames[1], 1.0f, 0, -1);
        ChangeState(STATE_FADE_OUT);
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_STICK_RIGHT) ||
               pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_RIGHT)) {
        if (mPage + 1 < (int)mPages.size()) {
            atn::SE::Play(sSoundNames[2], 1.0f, 0, -1);
            ChangeState(STATE_NEXT);
        }
    } else if (pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_STICK_LEFT) ||
               pad->Press(atn::Pad::PORT_0, atn::Pad::KEY_LEFT)) {
        if (mPage - 1 >= 0) {
            atn::SE::Play(sSoundNames[2], 1.0f, 0, -1);
            ChangeState(STATE_PREVIOUS);
        }
    }
}

void BookTask::DrawPages() {
    mBase->MeltTask();
    float length = atn::Font::instance_->GetFontSizeUnicode(20.0f, mName.c_str(), true, 1, 0.0f);
    mBase->GetVars().SetVariableFloat("strLength", length);
    mBase->GetVars().SetVariableFloat("fade", mFade);
    mBase->GetVars().SetVariableString("bookName", mName.c_str());
    mBase->SetVInt("page", mPage + 1, 0);
    mBase->SetVInt("pageSdw", mPage + 1, 0);
    mBase->SetVInt("pageMax", mPages.size(), 0);
    mBase->SetVInt("pageMaxSdw", mPages.size(), 0);

    atn::D2ARect leftRect;
    atn::D2ARect rightRect;
    leftRect = mBase->GetRect("page_l");
    rightRect = mBase->GetRect("page_r");
    for (int i = 0; i < LAYOUT_MAX; i++) {
        mLeft[i]->GetVars().SetVariableFloat("fade", mTextFade);
        mLeft[i]->SetVRect("basePos", leftRect);
        mRight[i]->GetVars().SetVariableFloat("fade", mTextFade);
        mRight[i]->SetVRect("basePos", rightRect);
    }
    Page& page = mPages[mPage];
    mLeft[page.mLeftLayout]->MeltTask();
    mRight[page.mRightLayout]->MeltTask();

    // Share the lines between the two pages.
    std::wstring text = WrapText(page.mText.c_str(), sFontWindowW, sFontW, true, 1, 0.0f, 0, true);
    std::wstring columns[3];
    int line = 0;
    int column = 0;
    unsigned long position = 0;
    while (column < 2) {
        std::wstring::size_type end = text.find(L'\n', position);
        if (end != std::wstring::npos) {
            columns[column] += text.substr(position, end + 1 - position);
            position = end + 1;
            line++;
            if (line >= sLineNum) {
                line = 0;
                column++;
            }
        } else {
            columns[column] += text.substr(position);
            break;
        }
    }
    if (page.mLeftLayout != LAYOUT_PICTURE) {
        mLeft[LAYOUT_LIST2]->GetVars().SetVariableString("text", columns[0].c_str());
        mLeft[LAYOUT_LIST]->GetVars().SetVariableString("text", columns[0].c_str());
        mRight[LAYOUT_LIST2]->GetVars().SetVariableString("text", columns[1].c_str());
        mRight[LAYOUT_LIST]->GetVars().SetVariableString("text", columns[1].c_str());
    } else {
        mLeft[LAYOUT_LIST2]->GetVars().SetVariableString("text", columns[0].c_str());
        mLeft[LAYOUT_LIST]->GetVars().SetVariableString("text", columns[0].c_str());
        mRight[LAYOUT_LIST2]->GetVars().SetVariableString("text", columns[0].c_str());
        mRight[LAYOUT_LIST]->GetVars().SetVariableString("text", columns[0].c_str());
    }
    mLeft[LAYOUT_LIST2]->GetVars().SetVariablePos("textPos", sFontW, 2);
    mLeft[LAYOUT_LIST2]->GetVars().SetVariablePos("textPos", sFontH, 3);
    mLeft[LAYOUT_LIST]->GetVars().SetVariablePos("textPos", sFontW, 2);
    mLeft[LAYOUT_LIST]->GetVars().SetVariablePos("textPos", sFontH, 3);
    mRight[LAYOUT_LIST2]->GetVars().SetVariablePos("textPos", sFontW, 2);
    mRight[LAYOUT_LIST2]->GetVars().SetVariablePos("textPos", sFontH, 3);
    mRight[LAYOUT_LIST]->GetVars().SetVariablePos("textPos", sFontW, 2);
    mRight[LAYOUT_LIST]->GetVars().SetVariablePos("textPos", sFontH, 3);
    mLeft[LAYOUT_LIST2]->SetLineSpace("textObj", sLineSpace);
    mLeft[LAYOUT_LIST]->SetLineSpace("textObj", sLineSpace);
    mRight[LAYOUT_LIST2]->SetLineSpace("textObj", sLineSpace);
    mRight[LAYOUT_LIST]->SetLineSpace("textObj", sLineSpace);
}

void BookTask::LoadPages(const char* data, unsigned int size) {
    mPages.Destroy();
    atn::CsvU csv((const wchar_t*)data, size / sizeof(wchar_t));
    int count = 0;
    do {
        const wchar_t* cell = csv.GetNextCell();
        if (cell[0] != L'#' && cell[0] != L';') {
            count++;
        }
    } while (csv.NextLine());
    mPages.Create(count);

    csv.SetData((const wchar_t*)data, size / sizeof(wchar_t));
    unsigned int index = 0;
    do {
        const wchar_t* cell = csv.GetNextCell();
        if (cell[0] != L'#' && cell[0] != L';') {
            Page& page = mPages[index];
            page.mNo = atn::atoi(cell);
            page.mLeftLayout = atn::atoi(csv.GetNextCell());
            page.mRightLayout = atn::atoi(csv.GetNextCell());
            char name[0x100];
            memset(name, 0, sizeof(name));
            atn::Font* font = atn::Font::Order();
            font->ConvertSjis(name, csv.GetNextCell(), sizeof(name));
            if (name[0] != 0) {
                strcat(name, ".texture");
                page.mPicture.LoadRequest(name);
            }
            page.mTitle = csv.GetNextCell();
            std::wstring text(csv.GetNextCell());
            page.mText = text;
            index++;
        }
    } while (csv.NextLine());
}
