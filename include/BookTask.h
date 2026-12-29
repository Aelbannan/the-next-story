#pragma once
#ifndef BOOKTASK_H
#define BOOKTASK_H

#include "atn/D2A_Task.h"
#include "atn/LH_Binary.h"
#include "atn/SimpleArray.h"
#include "atn/Task.h"
#include "atn/Texture.h"
#include "std/basic_string.h"

// A book of the library. Two pages are shown at a time. sizeof 0xA0 (0x804699A4), constructor 0x8046A370, vtable
// 0x8078FAB0.
class BookTask : public atn::Task {
public:
    // Values of mLoadState. Names descriptive.
    enum { LOAD_STATE_FILES = 0, LOAD_STATE_PICTURES = 1, LOAD_STATE_READY = 2 };
    // Values of mState. The names are descriptive.
    enum State {
        STATE_FADE_IN = 0,
        STATE_READ = 1,
        STATE_FADE_OUT = 2,
        STATE_NEXT = 3,
        STATE_PREVIOUS = 4,
        STATE_END = 5
    };

    // Index into mLeft and mRight. The names are descriptive.
    enum Layout { LAYOUT_LIST2 = 0, LAYOUT_LIST = 1, LAYOUT_PICTURE = 2, LAYOUT_MAX = 3 };

    // Line of the text file, a pair of pages. sizeof 0x54, constructor 0x8046BB60, destructor 0x8046A514. The names are
    // descriptive.
    struct Page {
        int mNo;                 // +0x00
        int mLeftLayout;         // +0x04
        int mRightLayout;        // +0x08
        atn::Texture mPicture;   // +0x0C
        std::wstring mTitle;     // +0x3C, not used
        std::wstring mText;      // +0x48
    };

    BookTask(atn::Task* parent, const char* file, const wchar_t* name);  // 0x8046A370
    virtual ~BookTask();                  // slot 0, 0x8046A5A8
    virtual bool Query();                 // slot 1, 0x8046A690
    virtual void Execute();               // slot 2, 0x8046A8A4
    virtual void Draw();                  // slot 3, 0x8046A90C
    virtual void ChangeState(int state);  // slot 5, 0x8046A980, name descriptive

    // Inlined in LibraryTask::Execute, Draw and DrawBook; the names are descriptive.
    bool IsEnd() const { return mState == STATE_END; }
    bool IsClosing() const { return mState == STATE_FADE_OUT || mState == STATE_END; }
    int GetFlashL() const { return mFlashL; }
    int GetFlashR() const { return mFlashR; }
    int GetPage() const { return mPage; }
    int GetPageNum() const { return mPages.size(); }

private:
    void UpdateState();                                 // 0x8046A9D0, name descriptive
    void UpdatePad();                                   // 0x8046ACDC, name descriptive
    void DrawPages();                                   // 0x8046AE7C, name descriptive
    void LoadPages(const char* data, unsigned int size);  // 0x8046B798, name descriptive

    atn::LH_Binary mFile;               // +0x48, database/library/%s_xx.u16
    atn::D2A_Task* mBase;               // +0x50, library_book_base.d2a
    atn::D2A_Task* mLeft[LAYOUT_MAX];   // +0x54
    atn::D2A_Task* mRight[LAYOUT_MAX];  // +0x60
    int mPreviousState;                 // +0x6C
    int mState;                         // +0x70
    int mLoadState;                     // +0x74, LOAD_STATE_
    float mFade;                        // +0x78
    float mTextFade;                    // +0x7C
    int mFlashL;                        // +0x80, frames the left arrow still flashes
    int mFlashR;                        // +0x84
    std::wstring mName;                 // +0x88
    int mPage;                          // +0x94
    atn::SimpleArray<Page> mPages;      // +0x98
};

#endif  // BOOKTASK_H
