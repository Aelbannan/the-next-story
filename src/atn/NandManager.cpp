#include "atn/NandManager.h"

#include "atn/D2A_Task.h"
#include "atn/File.h"
#include "atn/Font.h"
#include "atn/GraphicsDevice.h"
#include "atn/MemoryManager.h"

#include <revolution/NAND.h>
#include <stdio.h>
#include <string.h>

namespace atn {

NandManager* NandManager::instance_;

// Callbacks of the NAND library; the names are descriptive.

static void OnCheckEnd(s32 result, NANDCommandBlock* block) {  // 0x800A2978
    NandManager* manager = (NandManager*)NANDGetUserData(block);
    manager->FinishOperation(result, NandManager::STATE_CHECK_END);
}

static void OnCreateEnd(s32 result, NANDCommandBlock* block) {  // 0x800A29B4
    NandManager* manager = (NandManager*)NANDGetUserData(block);
    manager->FinishOperation(result, NandManager::STATE_CREATE_END);
}

static void OnSafeOpenEnd(s32 result, NANDCommandBlock* block) {  // 0x800A29F0
    NandManager* manager = (NandManager*)NANDGetUserData(block);
    manager->FinishOperation(result, NandManager::STATE_SAFE_OPEN_END);
}

static void OnOpenEnd(s32 result, NANDCommandBlock* block) {  // 0x800A2A2C
    NandManager* manager = (NandManager*)NANDGetUserData(block);
    manager->FinishOperation(result, NandManager::STATE_OPEN_END);
}

static void OnReadEnd(s32 result, NANDCommandBlock* block) {  // 0x800A2A68
    NandManager* manager = (NandManager*)NANDGetUserData(block);
    manager->FinishOperation(result, NandManager::STATE_READ_END);
}

static void OnWriteEnd(s32 result, NANDCommandBlock* block) {  // 0x800A2AA4
    NandManager* manager = (NandManager*)NANDGetUserData(block);
    manager->FinishOperation(result, NandManager::STATE_WRITE_END);
}

static void OnSafeCloseEnd(s32 result, NANDCommandBlock* block) {  // 0x800A2AE0
    NandManager* manager = (NandManager*)NANDGetUserData(block);
    manager->FinishOperation(result, NandManager::STATE_SAFE_CLOSE_END);
}

static void OnCloseEnd(s32 result, NANDCommandBlock* block) {  // 0x800A2B1C
    NandManager* manager = (NandManager*)NANDGetUserData(block);
    manager->FinishOperation(result, NandManager::STATE_CLOSE_END);
}

static void OnSeekEnd(s32 result, NANDCommandBlock* block) {  // 0x800A2B58
    NandManager* manager = (NandManager*)NANDGetUserData(block);
    manager->FinishOperation(result, NandManager::STATE_SEEK_END);
}

static void OnSafeCancelEnd(s32 result, NANDCommandBlock* block) {  // 0x800A2B94
    NandManager* manager = (NandManager*)NANDGetUserData(block);
    manager->FinishOperation(result, NandManager::STATE_SAFE_CANCEL_END);
}

static void OnDeleteEnd(s32 result, NANDCommandBlock* block) {  // 0x800A2BD0
    NandManager* manager = (NandManager*)NANDGetUserData(block);
    manager->FinishOperation(result, NandManager::STATE_DELETE_END);
}

static void OnMoveEnd(s32 result, NANDCommandBlock* block) {  // 0x800A2C0C
    NandManager* manager = (NandManager*)NANDGetUserData(block);
    manager->FinishOperation(result, NandManager::STATE_MOVE_END);
}

inline void NandManager::SetFile(const char* name, char* buffer, int size, int offset) {
    mName = name;
    mBuffer = buffer;
    mSize = size;
    mOffset = offset;
    mError = 0;
    mIsFinished = 0;
}

inline void NandManager::SetErrorCode() {
    mErrorCode = mState << 16 | mRequest << 8 | mError;
}

// The name is from LastWorld_tools.rso.
inline int NandManager::CheckAsync(int size, int fileNum) {
    mState = STATE_CHECK;
    NANDSetUserData(&mBlock, this);
    mCheckAnswer = 0;
    return GetError(NANDCheckAsync(size / 0x4000 + 1, fileNum, &mCheckAnswer, OnCheckEnd, &mBlock));
}

inline int NandManager::CreateAsync(const char* name) {
    mState = STATE_CREATE;
    NANDSetUserData(&mBlock, this);
    return GetError(NANDCreateAsync(name, NAND_PERM_RUSR | NAND_PERM_WUSR | NAND_PERM_RGRP, 0, OnCreateEnd, &mBlock));
}

inline int NandManager::CreateDirAsync(const char* name) {
    mState = STATE_CREATE;
    NANDSetUserData(&mBlock, this);
    return GetError(NANDCreateDirAsync(name, NAND_PERM_RUSR | NAND_PERM_WUSR | NAND_PERM_RGRP, 0, OnCreateEnd, &mBlock));
}

inline int NandManager::SafeOpenAsync(const char* name, int access) {
    mState = STATE_SAFE_OPEN;
    NANDSetUserData(&mBlock, this);
    return GetError(
        NANDSimpleSafeOpenAsync(name, &mFileInfo, access, mSafeBuffer, sizeof(mSafeBuffer), OnSafeOpenEnd, &mBlock));
}

inline int NandManager::OpenAsync(const char* name, int access) {
    mState = STATE_OPEN;
    NANDSetUserData(&mBlock, this);
    return GetError(NANDOpenAsync(name, &mFileInfo, access, OnOpenEnd, &mBlock));
}

inline int NandManager::SeekAsync(int offset) {
    mState = STATE_SEEK;
    NANDSetUserData(&mBlock, this);
    return GetError(NANDSeekAsync(&mFileInfo, offset, NAND_SEEK_BEG, OnSeekEnd, &mBlock));
}

inline int NandManager::ReadAsync(char* buffer, int size) {
    mState = STATE_READ;
    NANDSetUserData(&mBlock, this);
    return GetError(NANDReadAsync(&mFileInfo, buffer, size, OnReadEnd, &mBlock));
}

inline int NandManager::WriteAsync(const char* buffer, int size) {
    mState = STATE_WRITE;
    NANDSetUserData(&mBlock, this);
    return GetError(NANDWriteAsync(&mFileInfo, buffer, size, OnWriteEnd, &mBlock));
}

inline int NandManager::SafeCloseAsync() {
    mState = STATE_SAFE_CLOSE;
    NANDSetUserData(&mBlock, this);
    return GetError(NANDSimpleSafeCloseAsync(&mFileInfo, OnSafeCloseEnd, &mBlock));
}

inline int NandManager::CloseAsync() {
    mState = STATE_CLOSE;
    NANDSetUserData(&mBlock, this);
    return GetError(NANDCloseAsync(&mFileInfo, OnCloseEnd, &mBlock));
}

inline int NandManager::SafeCancelAsync() {
    mState = STATE_SAFE_CANCEL;
    NANDSetUserData(&mBlock, this);
    return GetError(NANDSimpleSafeCancelAsync(&mFileInfo, OnSafeCancelEnd, &mBlock));
}

inline int NandManager::DeleteAsync(const char* name) {
    mState = STATE_DELETE;
    NANDSetUserData(&mBlock, this);
    return GetError(NANDDeleteAsync(name, OnDeleteEnd, &mBlock));
}

inline int NandManager::MoveAsync(const char* from, const char* to) {
    mState = STATE_MOVE;
    std::string directory = FileGetBranchPath(to);
    NANDSetUserData(&mBlock, this);
    return GetError(NANDMoveAsync(from, directory.c_str(), OnMoveEnd, &mBlock));
}

NandManager* NandManager::SetTask(Task* parent) {
    if (instance_ == 0) {
        instance_ = new (MEMORY_TAG_1, "", "", 0) NandManager(parent);
    }
    return instance_;
}

NandManager::NandManager(Task* parent)
    : Task(parent), mState(STATE_IDLE), mUnk160(0), mLastError(0), mErrorCode(0), mWait(0), mHomeMenuWait(0),
      mFinishedError(0), mIsFinished(0) {
    NANDSetAutoErrorMessaging(TRUE);
    mLayout = D2A_Task::SetTask(this, "/data/d2anime/ui_saving.d2a", 0);
    mLayout->SetTaskPause(1);
}

bool NandManager::Query() {
    if (IsChildTaskAllQueried()) {
        mLayout->SetTaskPause(0);
        mLayout->FreezeTask();
        mLayout->SetLoop(1);
        mLayout->SetLayer(0x13);  // RenderManager::LAYER_DEBUG
        return true;
    }
    return false;
}

void NandManager::GetTempFileName(char* path, const char* name, int& error) {
    error = 0;
    std::string leaf = FileGetLeaf(name);
    sprintf(path, "/tmp/%s", leaf.c_str());
}

void NandManager::StartSave() {
    if (mRequest == REQUEST_SAVE) {
        mError = SafeOpenAsync(mName.c_str(), NAND_ACCESS_WRITE);
    } else {
        char path[256];
        GetTempFileName(path, mName.c_str(), mError);
        bool isFile = ExistFileOrDirectory(path, mError, 1, 0) != 0;
        // The result of the next call replaces this error. Here FinishOperation runs before that and would keep it.
        mError = 0;
        if (isFile) {
            mError = OpenAsync(path, NAND_ACCESS_WRITE);
        } else {
            mError = CreateAsync(path);
        }
    }
    if (mError != 0) {
        mLastError = mError;
        SetErrorCode();
        mState = STATE_IDLE;
    }
}

void NandManager::Execute() {
    if (mIsFinished != 0) {
        mError = mFinishedError;
        mIsFinished = 0;
    }
    switch (mState) {
        case STATE_WAIT:
            if (mWait > 0) {
                mWait--;
            } else {
                switch (mRequest) {
                    case REQUEST_SAVE:
                    case REQUEST_SAVE_NEW:
                        StartSave();
                        break;
                }
            }
            break;
        case STATE_CHECK_END:
            if (mError == 0) {
                switch (mRequest) {
                    case REQUEST_CREATE_FILE: {
                        char path[256];
                        GetTempFileName(path, mName.c_str(), mError);
                        mError = CreateAsync(path);
                        if (mError != 0) {
                            mLastError = mError;
                            SetErrorCode();
                            mState = STATE_IDLE;
                        }
                        break;
                    }
                    case REQUEST_CREATE_DIR:
                        mError = CreateDirAsync(mName.c_str());
                        if (mError != 0) {
                            mLastError = mError;
                            SetErrorCode();
                            mState = STATE_IDLE;
                        }
                        break;
                    case REQUEST_CHECK:
                        mState = STATE_IDLE;
                        break;
                }
            } else {
                mLastError = mError;
                SetErrorCode();
                mState = STATE_IDLE;
            }
            break;
        case STATE_CREATE_END:
            if (mError == 0) {
                switch (mRequest) {
                    case REQUEST_CREATE_FILE:
                        if (mSize > 0) {
                            char path[256];
                            GetTempFileName(path, mName.c_str(), mError);
                            mError = OpenAsync(path, NAND_ACCESS_WRITE);
                            if (mError != 0) {
                                mLastError = mError;
                                SetErrorCode();
                                mState = STATE_IDLE;
                            }
                        } else {
                            mState = STATE_IDLE;
                        }
                        break;
                    case REQUEST_CREATE_DIR:
                        mState = STATE_IDLE;
                        break;
                    case REQUEST_SAVE:
                    case REQUEST_SAVE_NEW: {
                        char path[256];
                        GetTempFileName(path, mName.c_str(), mError);
                        mError = OpenAsync(path, NAND_ACCESS_WRITE);
                        if (mError != 0) {
                            mLastError = mError;
                            SetErrorCode();
                            mState = STATE_IDLE;
                        }
                        break;
                    }
                }
            } else {
                mLastError = mError;
                SetErrorCode();
                mState = STATE_IDLE;
            }
            break;
        case STATE_SAFE_OPEN_END:
        case STATE_OPEN_END:
            if (mError == 0) {
                switch (mRequest) {
                    case REQUEST_CREATE_FILE:
                        mBuffer = (char*)MemoryManager::Instance()->Alloc(ROUND_UP(mSize, 32), 32, MEMORY_TAG_1, "", "", 0);
                        memset(mBuffer, 0, ROUND_UP(mSize, 32));
                        mError = WriteAsync(mBuffer, mSize);
                        if (mError != 0) {
                            MemoryManager::Instance()->Free(mBuffer);
                            mLastError = mError;
                            SetErrorCode();
                            CloseAsync();
                        }
                        break;
                    case REQUEST_SAVE:
                        if (mOffset > 0) {
                            mError = SeekAsync(mOffset);
                        } else {
                            mError = WriteAsync(mBuffer, mSize);
                        }
                        if (mError != 0) {
                            mLastError = mError;
                            SetErrorCode();
                            SafeCancelAsync();
                        }
                        break;
                    case REQUEST_SAVE_NEW:
                        mError = WriteAsync(mBuffer, mSize);
                        if (mError != 0) {
                            mLastError = mError;
                            SetErrorCode();
                            CloseAsync();
                        }
                        break;
                    case REQUEST_LOAD:
                        if (mOffset > 0) {
                            mError = SeekAsync(mOffset);
                        } else {
                            mError = ReadAsync(mBuffer, mSize);
                        }
                        if (mError != 0) {
                            mLastError = mError;
                            SetErrorCode();
                            SafeCancelAsync();
                        }
                        break;
                    case REQUEST_OPEN:
                        if (mError != 0) {
                            mLastError = mError;
                            SetErrorCode();
                            SafeCancelAsync();
                        } else {
                            mState = STATE_IDLE;
                        }
                        break;
                }
            } else {
                mLastError = mError;
                SetErrorCode();
                if (mState == STATE_SAFE_OPEN_END) {
                    SafeCancelAsync();
                } else {
                    CloseAsync();
                }
                mState = STATE_IDLE;
                mIsFinished = 0;
            }
            break;
        case STATE_SEEK_END:
            if (mError == 0) {
                switch (mRequest) {
                    case REQUEST_SAVE:
                        mError = WriteAsync(mBuffer, mSize);
                        if (mError != 0) {
                            mLastError = mError;
                            SetErrorCode();
                            SafeCancelAsync();
                        }
                        break;
                    case REQUEST_LOAD:
                    case REQUEST_READ:
                        mError = ReadAsync(mBuffer, mSize);
                        if (mError != 0) {
                            mLastError = mError;
                            SetErrorCode();
                            SafeCancelAsync();
                        }
                        break;
                }
            } else {
                mLastError = mError;
                SetErrorCode();
                SafeCancelAsync();
            }
            break;
        case STATE_WRITE_END:
            if (mError == 0) {
                switch (mRequest) {
                    case REQUEST_CREATE_FILE:
                        MemoryManager::Instance()->Free(mBuffer);
                        mError = CloseAsync();
                        if (mError != 0) {
                            mLastError = mError;
                            SetErrorCode();
                            mState = STATE_IDLE;
                        }
                        break;
                    case REQUEST_SAVE:
                        mError = SafeCloseAsync();
                        if (mError != 0) {
                            mLastError = mError;
                            SetErrorCode();
                            mState = STATE_IDLE;
                        }
                        break;
                    case REQUEST_SAVE_NEW:
                        mError = CloseAsync();
                        if (mError != 0) {
                            mLastError = mError;
                            SetErrorCode();
                            mState = STATE_IDLE;
                        }
                        break;
                }
            } else {
                mLastError = mError;
                SetErrorCode();
                if (mRequest == REQUEST_CREATE_FILE) {
                    MemoryManager::Instance()->Free(mBuffer);
                }
                SafeCancelAsync();
            }
            break;
        case STATE_READ_END:
            if (mError == 0) {
                switch (mRequest) {
                    case REQUEST_LOAD:
                        mError = SafeCloseAsync();
                        if (mError != 0) {
                            mLastError = mError;
                            SetErrorCode();
                            mState = STATE_IDLE;
                        }
                        break;
                    case REQUEST_READ:
                        mState = STATE_IDLE;
                        break;
                }
            } else {
                mLastError = mError;
                SetErrorCode();
                SafeCancelAsync();
            }
            break;
        case STATE_SAFE_CLOSE_END:
        case STATE_CLOSE_END:
            if (mError == 0) {
                if (mRequest == REQUEST_CREATE_FILE || mRequest == REQUEST_SAVE_NEW) {
                    char path[256];
                    GetTempFileName(path, mName.c_str(), mError);
                    mError = MoveAsync(path, mName.c_str());
                    if (mError != 0) {
                        mLastError = mError;
                        SetErrorCode();
                        mState = STATE_IDLE;
                    }
                } else {
                    mState = STATE_IDLE;
                }
            } else {
                if (mLastError == 0) {
                    mLastError = mError;
                }
                SetErrorCode();
                mState = STATE_IDLE;
            }
            break;
        case STATE_SAFE_CANCEL_END:
            if (mError == 0) {
                mState = STATE_IDLE;
            } else {
                mLastError = mError;
                SetErrorCode();
                mState = STATE_IDLE;
            }
            break;
        case STATE_DELETE_END:
            if (mError == 0) {
                mState = STATE_IDLE;
            } else {
                mLastError = mError;
                SetErrorCode();
                mState = STATE_IDLE;
            }
            break;
        case STATE_MOVE_END:
            if (mError == 0) {
                mState = STATE_IDLE;
            } else {
                mLastError = mError;
                SetErrorCode();
                mState = STATE_IDLE;
            }
            break;
    }
    if (mState != STATE_IDLE) {
        mHomeMenuWait = 3;
    } else if (--mHomeMenuWait <= 0) {
        mLayout->FreezeTask();
    }
}

bool NandManager::IsProcessing(int& error) const {
    error = mLastError;
    return mState != STATE_IDLE;
}

void NandManager::ShowLayout() {
    if (mLayout->IsFreezeTask()) {
        mLayout->SetTimer(0.0f);
        mLayout->MeltTask();
    }
    if (GraphicsDevice::instance_ == 0) {
        return;
    }
    if (GraphicsDevice::instance_->mIsWide) {
        mLayout->GetVars().SetVariableFloat("ofsX", 0.0f);
        mLayout->GetVars().SetVariableFloat("ofsY", 0.0f);
    } else {
        mLayout->GetVars().SetVariableFloat("ofsX", 5.0f);
        mLayout->GetVars().SetVariableFloat("ofsY", -10.0f);
    }
    d2a::VarString* message = mLayout->GetVars().GetVariableString("string0011");
    if (message != 0) {
        D2ARect rect = mLayout->GetRect("message_0011");
        float width = Font::instance_->GetFontSizeUnicode(rect.mWidth, message->GetValue(0, 0).c_str(), true, 4, 0.0f);
        mLayout->GetVars().SetVariablePos("dotpos", 35.0f + width, 0);
    }
}

bool NandManager::IsActive() const {
    return mState != STATE_IDLE || !mLayout->IsFreezeTask();
}

int NandManager::GetError(int result) const {
    switch (result) {
        case NAND_RESULT_OK:
            return ERROR_NONE;
        case NAND_RESULT_ACCESS:
            return ERROR_ACCESS;
        case NAND_RESULT_ALLOC_FAILED:
            return ERROR_ALLOC_FAILED;
        case NAND_RESULT_BUSY:
            return ERROR_BUSY;
        case NAND_RESULT_CORRUPT:
            return ERROR_CORRUPT;
        case NAND_RESULT_ECC_CRIT:
            return ERROR_ECC_CRIT;
        case NAND_RESULT_EXISTS:
            return ERROR_EXISTS;
        case NAND_RESULT_INVALID:
            return ERROR_INVALID;
        case NAND_RESULT_MAXBLOCKS:
            return ERROR_MAXBLOCKS;
        case NAND_RESULT_MAXFD:
            return ERROR_MAXFD;
        case NAND_RESULT_MAXFILES:
            return ERROR_MAXFILES;
        case NAND_RESULT_NOEXISTS:
            return ERROR_NOEXISTS;
        case NAND_RESULT_NOTEMPTY:
            return ERROR_NOTEMPTY;
        case NAND_RESULT_OPENFD:
            return ERROR_OPENFD;
        case NAND_RESULT_AUTHENTICATION:
            return ERROR_AUTHENTICATION;
        case NAND_RESULT_MAXDEPTH:
            return ERROR_MAXDEPTH;
        case NAND_RESULT_UNKNOWN:
            return ERROR_UNKNOWN;
        case NAND_RESULT_FATAL_ERROR:
            return ERROR_FATAL_ERROR;
        default:
            return ERROR_UNKNOWN;
    }
}

int NandManager::GetFileName(char* path, const char* name, int& error) {
    error = 0;
    char home[256];
    int result = NANDGetHomeDir(home);
    if (result != NAND_RESULT_OK) {
        error = GetError(result);
        return 0;
    }
    if (name[0] != '/') {
        sprintf(path, "%s/%s", home, name);
    } else {
        sprintf(path, "%s%s", home, name);
    }
    return 1;
}

int NandManager::ExistFileOrDirectory(const char* name, int& error, int isFile, int inHomeDir) {
    char path[256];
    error = 0;
    if (inHomeDir) {
        if (!GetFileName(path, name, error)) {
            return 0;
        }
    } else {
        strcpy(path, name);
    }
    u8 type;
    int result = NANDGetType(path, &type);
    if (result == NAND_RESULT_OK) {
        if (isFile) {
            return type == NAND_FILE_TYPE_FILE;
        }
        return type == NAND_FILE_TYPE_DIR;
    }
    if (result == NAND_RESULT_NOEXISTS) {
        return 0;
    }
    error = GetError(result);
    return 0;
}

int NandManager::GetFileLength(u32& length, int& error) {
    error = 0;
    int result = NANDGetLength(&mFileInfo, &length);
    if (result != NAND_RESULT_OK) {
        error = GetError(result);
        return 0;
    }
    return 1;
}

int NandManager::CreateFileRequest(const char* name, int size, int& error) {
    mLastError = 0;
    mRequest = REQUEST_CREATE_FILE;
    SetFile(name, 0, size, 0);
    error = CheckAsync(size, 1);
    if (error != 0) {
        mLastError = error;
        SetErrorCode();
        mState = STATE_IDLE;
        return 0;
    }
    ShowLayout();
    return 1;
}

int NandManager::SaveRequest(const char* name, const char* buffer, int size, int offset, int& error) {
    mLastError = 0;
    if (ExistFileOrDirectory(name, mError, 1, 0)) {
        mRequest = REQUEST_SAVE;
    } else {
        mRequest = REQUEST_SAVE_NEW;
    }
    SetFile(name, (char*)buffer, size, offset);
    mWait = 5;
    mState = STATE_WAIT;
    ShowLayout();
    return 1;
}

int NandManager::LoadRequest(const char* name, char* buffer, int size, int offset, int& error) {
    mLastError = 0;
    mRequest = REQUEST_LOAD;
    SetFile(name, buffer, size, offset);
    error = SafeOpenAsync(mName.c_str(), NAND_ACCESS_READ);
    if (error != 0) {
        mLastError = error;
        SetErrorCode();
        mState = STATE_IDLE;
        return 0;
    }
    return 1;
}

int NandManager::CheckRequest(int size, int fileNum, int& error) {
    mLastError = 0;
    mRequest = REQUEST_CHECK;
    SetFile("", 0, size, 0);
    error = CheckAsync(size, fileNum);
    if (error != 0) {
        mLastError = error;
        SetErrorCode();
        mState = STATE_IDLE;
        return 0;
    }
    return 1;
}

int NandManager::OpenRequest(const char* name, int& error) {
    mLastError = 0;
    mRequest = REQUEST_OPEN;
    SetFile(name, 0, 0, 0);
    error = SafeOpenAsync(name, NAND_ACCESS_READ);
    if (error != 0) {
        mLastError = error;
        SetErrorCode();
        mState = STATE_IDLE;
        return 0;
    }
    return 1;
}

int NandManager::ReadRequest(char* buffer, int size, int offset, int& error) {
    mLastError = 0;
    mRequest = REQUEST_READ;
    SetFile("", buffer, size, offset);
    error = SeekAsync(offset);
    if (error != 0) {
        mLastError = error;
        SetErrorCode();
        mState = STATE_IDLE;
        return 0;
    }
    return 1;
}

int NandManager::CloseRequest(int& error) {
    mLastError = 0;
    mRequest = REQUEST_CLOSE;
    SetFile("", 0, 0, 0);
    error = SafeCloseAsync();
    if (error != 0) {
        mLastError = error;
        SetErrorCode();
        mState = STATE_IDLE;
        return 0;
    }
    return 1;
}

int NandManager::DeleteRequest(const char* name, int& error) {
    mLastError = 0;
    mRequest = REQUEST_DELETE;
    SetFile(name, 0, 0, 0);
    error = DeleteAsync(mName.c_str());
    if (error != 0) {
        mLastError = error;
        SetErrorCode();
        mState = STATE_IDLE;
        return 0;
    }
    return 1;
}

void NandManager::FinishOperation(int result, int state) {
    mState = state;
    switch (state) {
        case STATE_CHECK_END:
            if (result == NAND_RESULT_OK) {
                if ((mCheckAnswer & NAND_CHECK_TOO_MANY_APP_BLOCKS) == NAND_CHECK_TOO_MANY_APP_BLOCKS) {
                    mError = ERROR_TOO_MANY_APP_BLOCKS;
                } else if ((mCheckAnswer & NAND_CHECK_TOO_MANY_APP_FILES) == NAND_CHECK_TOO_MANY_APP_FILES) {
                    mError = ERROR_TOO_MANY_APP_FILES;
                } else if ((mCheckAnswer & NAND_CHECK_TOO_MANY_USER_BLOCKS) == NAND_CHECK_TOO_MANY_USER_BLOCKS) {
                    mError = ERROR_TOO_MANY_USER_BLOCKS;
                } else if ((mCheckAnswer & NAND_CHECK_TOO_MANY_USER_FILES) == NAND_CHECK_TOO_MANY_USER_FILES) {
                    mError = ERROR_TOO_MANY_USER_FILES;
                } else {
                    mError = 0;
                }
            } else {
                mError = GetError(result);
            }
            break;
        case STATE_CREATE_END:
            if (result != NAND_RESULT_OK && (result != NAND_RESULT_EXISTS || mRequest != REQUEST_SAVE)) {
                mError = GetError(result);
            }
            break;
        case STATE_SAFE_OPEN_END:
            if (result != NAND_RESULT_OK) {
                mError = GetError(result);
            }
            break;
        case STATE_OPEN_END:
            if (result != NAND_RESULT_OK) {
                mError = GetError(result);
            }
            break;
        case STATE_SAFE_CLOSE_END:
            if (result != NAND_RESULT_OK) {
                mError = GetError(result);
            }
            break;
        case STATE_CLOSE_END:
            if (result != NAND_RESULT_OK) {
                mError = GetError(result);
            }
            break;
        case STATE_SEEK_END:
            if (result < 0) {
                mError = GetError(result);
            } else if (result != mOffset) {
                mError = ERROR_ECC_CRIT;
            }
            break;
        case STATE_READ_END:
            if (result < 0) {
                mError = GetError(result);
            } else if (result != mSize) {
                mError = ERROR_ECC_CRIT;
            }
            break;
        case STATE_WRITE_END:
            if (result < 0) {
                mError = GetError(result);
            } else if (result != mSize) {
                mError = ERROR_ECC_CRIT;
            }
            break;
        case STATE_SAFE_CANCEL_END:
            if (result != NAND_RESULT_OK) {
                mError = GetError(result);
            }
            break;
        case STATE_DELETE_END:
            if (result != NAND_RESULT_OK) {
                mError = GetError(result);
            }
            break;
        case STATE_MOVE_END:
            if (result != NAND_RESULT_OK) {
                mError = GetError(result);
            }
            break;
    }
    mFinishedError = mError;
    mIsFinished = 1;
}

int NandManager::WriteFile(const char* name, int offset, const char* buffer, int size) {
    char currentDir[64];
    if (NANDGetCurrentDir(currentDir) != NAND_RESULT_OK) {
        return 0;
    }
    char homeDir[64];
    if (NANDGetHomeDir(homeDir) != NAND_RESULT_OK) {
        return 0;
    }
    if (NANDChangeDir(homeDir) != NAND_RESULT_OK) {
        return 0;
    }

    char path[64];
    char directory[64];
    char file[64];
    strcpy(file, name);
    char* slash = strrchr(file, '/');
    if (slash != 0) {
        *slash = 0;
        strcpy(directory, file);
        strcpy(file, slash + 1);
    } else {
        directory[0] = 0;
    }

    switch (NANDChangeDir(directory)) {
        case NAND_RESULT_NOEXISTS:
            if (NANDCreateDir(directory, NAND_PERM_RUSR | NAND_PERM_WUSR, 0) != NAND_RESULT_OK) {
                NANDChangeDir(currentDir);
                return 0;
            }
            break;
        case NAND_RESULT_ACCESS:
        case NAND_RESULT_INVALID:
        case NAND_RESULT_UNKNOWN:
        case NAND_RESULT_FATAL_ERROR:
            NANDChangeDir(currentDir);
            return 0;
    }
    NANDChangeDir(currentDir);

    strcpy(path, homeDir);
    if (directory[0] != 0) {
        strcat(path, "/");
        strcat(path, directory);
    }
    strcat(path, "/");
    strcat(path, file);

    NANDFileInfo info;
    int result = NANDOpen(path, &info, NAND_ACCESS_WRITE);
    if (result != NAND_RESULT_OK) {
        if (result == NAND_RESULT_NOEXISTS) {
            NANDCreate(path, NAND_PERM_RUSR | NAND_PERM_WUSR, 0);
            if (NANDOpen(path, &info, NAND_ACCESS_WRITE) != NAND_RESULT_OK) {
                return 0;
            }
        } else {
            return 0;
        }
    }
    NANDSeek(&info, offset, NAND_SEEK_BEG);
    int alignedSize = (size + 31) / 32 * 32;
    unsigned char* data = MemoryManager::Instance()->AllocFromMem2(alignedSize, 32, MEMORY_TAG_0, "", "", 0, 0);
    memset(data, 0, alignedSize);
    memcpy(data, buffer, size);
    NANDWrite(&info, data, alignedSize);
    MemoryManager::Instance()->Free(data);
    NANDClose(&info);
    return 1;
}

// Removed by the linker. Reconstructed from the texts at 0x8073280F; the name and body are not proven.
int NandManager::ReadFile(const char* name, int offset, char* buffer, int size) {
    char homeDir[64];
    if (NANDGetHomeDir(homeDir) != NAND_RESULT_OK) {
        return 0;
    }
    char path[64];
    strcpy(path, homeDir);
    strcat(path, "/");
    strcat(path, name);

    NANDFileInfo info;
    if (NANDOpen(path, &info, NAND_ACCESS_READ) != NAND_RESULT_OK) {
        OSPanic("atn_nand.cpp", __LINE__, "[NAND] Couldn't open a file.");
    }
    NANDSeek(&info, offset, NAND_SEEK_BEG);
    int alignedSize = (size + 31) / 32 * 32;
    unsigned char* data = MemoryManager::Instance()->AllocFromMem2(alignedSize, 32, MEMORY_TAG_0, "", "", 0, 0);
    NANDRead(&info, data, alignedSize);
    memcpy(buffer, data, size);
    MemoryManager::Instance()->Free(data);
    NANDClose(&info);
    return 1;
}

NandManager::~NandManager() {}

}  // namespace atn
