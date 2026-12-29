#pragma once
#ifndef ATN_NANDMANAGER_H
#define ATN_NANDMANAGER_H

#include "atn/Task.h"
#include "atn/static_string.h"

#include <revolution/NAND.h>

namespace atn {

class D2A_Task;

// Save data access, sizeof 0x82E0. Primary vtable 0x80778AA4. The names of the methods are from
// LastWorld_tools.rso, matched by their parameters, unless their comment says something else; those of the members and
// of the enumerators are descriptive.
class NandManager : public Task {
public:
    // Values of mError and mLastError. Those up to 17 are named after the NAND_RESULT_ of the SDK that give them, the
    // others after the NAND_CHECK_ ones.
    enum {
        ERROR_NONE = 0,
        ERROR_ACCESS = 1,
        ERROR_ALLOC_FAILED = 2,
        ERROR_BUSY = 3,
        ERROR_CORRUPT = 4,
        ERROR_ECC_CRIT = 5,  // also for a wrong number of bytes
        ERROR_EXISTS = 6,
        ERROR_INVALID = 7,
        ERROR_MAXBLOCKS = 8,
        ERROR_MAXFD = 9,
        ERROR_MAXFILES = 10,
        ERROR_NOEXISTS = 11,
        ERROR_NOTEMPTY = 12,
        ERROR_OPENFD = 13,
        ERROR_AUTHENTICATION = 14,
        ERROR_MAXDEPTH = 15,
        ERROR_UNKNOWN = 16,
        ERROR_FATAL_ERROR = 17,
        ERROR_TOO_MANY_APP_BLOCKS = 18,
        ERROR_TOO_MANY_APP_FILES = 19,
        ERROR_TOO_MANY_USER_BLOCKS = 20,
        ERROR_TOO_MANY_USER_FILES = 21
    };
    // Every running operation is an even number, the callback sets the number after it.
    enum State {
        STATE_IDLE = 0,
        STATE_WAIT = 1,
        STATE_CHECK = 2,
        STATE_CHECK_END = 3,
        STATE_CREATE = 4,
        STATE_CREATE_END = 5,
        STATE_SAFE_OPEN = 6,
        STATE_SAFE_OPEN_END = 7,
        STATE_OPEN = 8,
        STATE_OPEN_END = 9,
        STATE_SEEK = 10,
        STATE_SEEK_END = 11,
        STATE_READ = 12,
        STATE_READ_END = 13,
        STATE_WRITE = 14,
        STATE_WRITE_END = 15,
        STATE_SAFE_CLOSE = 16,
        STATE_SAFE_CLOSE_END = 17,
        STATE_CLOSE = 18,
        STATE_CLOSE_END = 19,
        STATE_SAFE_CANCEL = 20,
        STATE_SAFE_CANCEL_END = 21,
        STATE_DELETE = 22,
        STATE_DELETE_END = 23,
        STATE_MOVE = 24,
        STATE_MOVE_END = 25
    };

    enum Request {
        REQUEST_CREATE_FILE = 0,
        REQUEST_CREATE_DIR = 1,  // no function starts it
        REQUEST_SAVE = 2,        // to a file that exists
        REQUEST_SAVE_NEW = 3,
        REQUEST_LOAD = 4,
        REQUEST_OPEN = 5,
        REQUEST_READ = 6,
        REQUEST_CLOSE = 7,
        REQUEST_DELETE = 9,
        REQUEST_CHECK = 10
    };

    static NandManager* SetTask(Task* parent);  // 0x800A2C48

    explicit NandManager(Task* parent);
    virtual ~NandManager();      // slot 0 0x800A54B0
    virtual bool Query();        // slot 1 0x800A2D60
    virtual void Execute();  // slot 2 0x800A2DE0

    // Whether a request is running; the argument gets the last error.
    bool IsProcessing(int& error) const;  // 0x800A4228
    // Inlined in ErrorManager::Update and HomeButtonMenu::Update, the name is descriptive.
    bool IsBusy() const {
        int error;
        bool busy = true;
        if (!IsProcessing(error) && mHomeMenuWait <= 0) {
            busy = false;
        }
        return busy;
    }
    void ShowLayout();  // 0x800A4244, name descriptive: shows the layout and places its text
    bool IsActive() const;  // 0x800A4460, name descriptive: a request is running or a task of it is shown
    int GetError(int result) const;       // 0x800A4494: number of the error for a result of the NAND library

    // Whether the name exists and is a file, or a directory. With inHomeDir the home directory is put before it,
    // otherwise it is a full path.
    int ExistFileOrDirectory(const char* name, int& error, int isFile, int inHomeDir);  // 0x800A45D0
    int GetFileLength(u32& length, int& error);  // 0x800A472C, name descriptive: length of the open file

    // They start a request and return 1, or 0 and the error.
    int CreateFileRequest(const char* name, int size, int& error);  // 0x800A4794
    // The first one always returns 1 and does not use the last argument.
    int SaveRequest(const char* name, const char* buffer, int size, int offset, int& error);  // 0x800A48B8
    int LoadRequest(const char* name, char* buffer, int size, int offset, int& error);        // 0x800A49C4
    int CheckRequest(int size, int fileNum, int& error);  // 0x800A4AD4, name descriptive: looks for free space
    int OpenRequest(const char* name, int& error);        // 0x800A4BE4, name descriptive: opens a file
    // 0x800A4D00, name descriptive: reads the open file
    int ReadRequest(char* buffer, int size, int offset, int& error);
    int CloseRequest(int& error);                         // 0x800A4E08, name descriptive: closes it
    int DeleteRequest(const char* name, int& error);      // 0x800A4F0C

    // 0x800A500C, name descriptive: end of an operation, called by the callbacks
    void FinishOperation(int result, int state);

    // 0x800A5218, name descriptive: writes a part of a file and waits for it. Creates the directory and the file.
    static int WriteFile(const char* name, int offset, const char* buffer, int size);
    static int ReadFile(const char* name, int offset, char* buffer, int size);  // removed by the linker, descriptive

    static NandManager* instance_;  // 0x8087EF68

private:
    // Inlined everywhere, the names are descriptive except GetFileName.
    int GetFileName(char* path, const char* name, int& error);
    void GetTempFileName(char* path, const char* name, int& error);
    void SetFile(const char* name, char* buffer, int size, int offset);
    void SetErrorCode();
    void StartSave();
    int CheckAsync(int size, int fileNum);
    int CreateAsync(const char* name);
    int CreateDirAsync(const char* name);
    int SafeOpenAsync(const char* name, int access);
    int OpenAsync(const char* name, int access);
    int SeekAsync(int offset);
    int ReadAsync(char* buffer, int size);
    int WriteAsync(const char* buffer, int size);
    int SafeCloseAsync();
    int CloseAsync();
    int SafeCancelAsync();
    int DeleteAsync(const char* name);
    int MoveAsync(const char* from, const char* to);

public:
    int mRequest;                     // +0x048
    static_string<256, char> mName;   // +0x04C: file name of the request
    char* mBuffer;             // +0x14C
    int mSize;                        // +0x150
    int mOffset;                      // +0x154
    int mError;                       // +0x158: error of the last operation
    int mState;                       // +0x15C: STATE_IDLE while no request is running
    int mUnk160;                      // +0x160: only set by the constructor
    u32 mCheckAnswer;                 // +0x164: answer of NANDCheckAsync
    int mLastError;                   // +0x168
    int mErrorCode;                   // +0x16C: state, request and error in one number
    int mWait;                        // +0x170: frames until a save request starts, 5
    int mHomeMenuWait;                // +0x174: the home button menu stays closed while this is positive
    NANDCommandBlock mBlock;          // +0x178
    NANDFileInfo mFileInfo;           // +0x234
    ALIGN(32) unsigned char mSafeBuffer[0x8000];  // +0x2C0, for NANDSimpleSafeOpenAsync
    D2A_Task* mLayout;                // +0x82C0

    // Not on the Wii, where a callback comes long after its operation has started. Here it comes before the function that
    // starts the operation returns, and what that returns would replace the error of the callback in mError.
    int mFinishedError;  // mError as FinishOperation has left it
    int mIsFinished;     // FinishOperation was called, and Execute has not seen it yet
};

}  // namespace atn

#endif  // ATN_NANDMANAGER_H
