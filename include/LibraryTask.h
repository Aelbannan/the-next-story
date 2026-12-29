#pragma once
#ifndef LIBRARYTASK_H
#define LIBRARYTASK_H

#include "atn/D2A_Task.h"
#include "atn/D2A_TaskInstance.h"
#include "atn/LH_Binary.h"
#include "atn/MindowsScopePtr.h"
#include "atn/Task.h"
#include "std/vector.h"

class BookTask;

// The library: a list of books and the open book. sizeof 0xB0 (0x80468F54), constructor 0x80468FBC, vtable 0x8078FAF0.
class LibraryTask : public atn::Task {
public:
    enum { ROW_MAX = 10 };

    // Values of mState. The names are descriptive.
    enum State { STATE_CLOSE = 1, STATE_LIST = 2, STATE_BOOK = 3 };

    // Line of the table book_table_xx.u16, sizeof 0x98 (0x80469D60). The names are descriptive.
    struct Book {
        int mFlag;            // +0x00, global flag: 1 for a new book, 2 once it was opened; 0 if it is always there
        char mFile[0x10];     // +0x04, name of the text for BookTask
        wchar_t mName[0x40];  // +0x14
        int mUnk94;           // +0x94, never set, never used
    };

    static LibraryTask* SetTask(atn::Task* parent);  // 0x80468F54, name descriptive: creates the instance when needed

    static LibraryTask* instance_;  // 0x8087F508, name descriptive as in the sister classes

    explicit LibraryTask(atn::Task* parent);  // 0x80468FBC
    virtual ~LibraryTask();                   // slot 0, 0x80469144
    virtual bool Query();                     // slot 1, 0x80469230
    virtual void Execute();                   // slot 2, 0x80469494
    virtual void Draw();                      // slot 3, 0x80469650
    virtual void ChangeState(int state);      // slot 5, 0x804699A4, name descriptive

private:
    void DrawList();                                                   // 0x80469AB8, name descriptive
    void DrawBook();                                                   // 0x80469C64, name descriptive
    void LoadTable(const char* data, unsigned int size, int addFlags);  // 0x80469D60, name descriptive
    void DrawRows();                                                   // 0x8046A20C, name descriptive

    atn::LH_Binary mTable;                        // +0x48, database/library/book_table_xx.u16
    atn::D2A_Task* mLogo;                         // +0x50, library_logo.d2a
    atn::D2A_Task* mListBase;                     // +0x54, library_list_base.d2a
    atn::D2A_TaskInstance* mRows[ROW_MAX];        // +0x58, library_list.d2a
    atn::D2A_TaskInstance* mScrollBar;            // +0x80, scroll_bar.d2a
    atn::D2A_Task* mArrowL;                       // +0x84, library_arrow_l.d2a
    atn::D2A_Task* mArrowR;                       // +0x88, library_arrow_r.d2a
    int mPreviousState;                           // +0x8C
    int mState;                                   // +0x90
    int mCursor;                                  // +0x94, index of the selected book
    int mScroll;                                  // +0x98, index of the book in the first row
    std::vector<Book> mBooks;                     // +0x9C
    BookTask* mBook;                              // +0xA8, the open book
    atn::MindowsScopePtr mMindows;                // +0xAC, debug menu "Library"
};

#endif  // LIBRARYTASK_H
