#include <revolution/NAND.h>
#include <revolution/OS.h>
#include <stdio.h>
#include <string.h>

#define NAND_TEMP_DIR "/tmp/sys"

// The buffer of the simple safe functions holds whole NAND blocks
#define NAND_BLOCK_SIZE 0x4000

// NANDFileInfo::mark
enum {
    NAND_MARK_OPEN = 1,
    NAND_MARK_CLOSED,
    NAND_MARK_SAFE_OPEN,
    NAND_MARK_SAFE_CLOSED,
    NAND_MARK_SIMPLE_SAFE_OPEN,
    NAND_MARK_SIMPLE_SAFE_CLOSED
};

// NANDCommandBlock::nextStage before the first step of a cancel
#define NAND_STAGE_NONE 64

static void nandOpenCallback(s32 result, void* arg);
static s32 nandSafeOpen(const char* path, NANDFileInfo* info, u8 access,
                        void* buffer, u32 bufferSize, BOOL priv, BOOL simple);
static s32 nandSafeClose(NANDFileInfo* info, BOOL simple);
static s32 nandSafeOpenAsync(const char* path, NANDFileInfo* info, u8 access,
                             void* buffer, u32 bufferSize,
                             NANDAsyncCallback callback,
                             NANDCommandBlock* block, BOOL priv, BOOL simple);
static void nandSafeOpenCallback(s32 result, void* arg);
static void nandReadOpenCallback(s32 result, void* arg);
static s32 nandSafeCloseAsync(NANDFileInfo* info, NANDAsyncCallback callback,
                              NANDCommandBlock* block, BOOL simple);
static void nandSafeCloseCallback(s32 result, void* arg);
static void nandReadCloseCallback(s32 result, void* arg);
static void nandCloseCallback(s32 result, void* arg);
static void nandSimpleSafeCancelCallback(s32 result, void* arg);

static inline u32 nandGetUniqueNumber(void) {
    static u32 s_counter = 0;

    BOOL enabled = OSDisableInterrupts();
    u32 num = s_counter++;
    OSRestoreInterrupts(enabled);

    return num;
}

static s32 nandOpen(const char* path, u8 mode, NANDCommandBlock* block,
                    BOOL async, BOOL priv) {
    IPCOpenMode ipcMode;
    char absPath[64];

    MEMCLR(&absPath);
    ipcMode = IPC_OPEN_NONE;
    nandGenerateAbsPath(absPath, path);

    if (!priv && nandIsPrivatePath(absPath)) {
        return IPC_RESULT_ACCESS;
    }

    switch (mode) {
    case NAND_ACCESS_RW:
        ipcMode = IPC_OPEN_RW;
        break;
    case NAND_ACCESS_READ:
        ipcMode = IPC_OPEN_READ;
        break;
    case NAND_ACCESS_WRITE:
        ipcMode = IPC_OPEN_WRITE;
        break;
    }

    if (async) {
        return ISFS_OpenAsync(absPath, ipcMode, nandOpenCallback, block);
    } else {
        return ISFS_Open(absPath, ipcMode);
    }
}

s32 NANDOpen(const char* path, NANDFileInfo* info, u8 mode) {
    s32 result;

    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }

    result = nandOpen(path, mode, NULL, FALSE, FALSE);
    if (result >= 0) {
        info->fd = result;
        info->mark = NAND_MARK_OPEN;
        return NAND_RESULT_OK;
    }

    return nandConvertErrorCode(result);
}

s32 NANDPrivateOpen(const char* path, NANDFileInfo* info, u8 mode) {
    s32 result;

    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }

    result = nandOpen(path, mode, NULL, FALSE, TRUE);
    if (result >= 0) {
        info->fd = result;
        info->mark = NAND_MARK_OPEN;
        return NAND_RESULT_OK;
    }

    return nandConvertErrorCode(result);
}

s32 NANDOpenAsync(const char* path, NANDFileInfo* info, u8 mode,
                  NANDAsyncCallback callback, NANDCommandBlock* block) {
    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }

    block->callback = callback;
    block->info = info;
    return nandConvertErrorCode(nandOpen(path, mode, block, TRUE, FALSE));
}

s32 NANDPrivateOpenAsync(const char* path, NANDFileInfo* info, u8 mode,
                         NANDAsyncCallback callback, NANDCommandBlock* block) {
    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }

    block->callback = callback;
    block->info = info;
    return nandConvertErrorCode(nandOpen(path, mode, block, TRUE, TRUE));
}

static void nandOpenCallback(s32 result, void* arg) {
    NANDCommandBlock* block = (NANDCommandBlock*)arg;

    if (result >= 0) {
        block->info->fd = result;
        block->info->stage = 2;
        block->info->mark = NAND_MARK_OPEN;
        block->callback(NAND_RESULT_OK, block);
    } else {
        block->callback(nandConvertErrorCode(result), block);
    }
}

s32 NANDClose(NANDFileInfo* info) {
    s32 result;

    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }

    if (info->mark != NAND_MARK_OPEN) {
        return NAND_RESULT_INVALID;
    }

    result = ISFS_Close(info->fd);
    if (result == IPC_RESULT_OK) {
        info->mark = NAND_MARK_CLOSED;
    }

    return nandConvertErrorCode(result);
}

s32 NANDCloseAsync(NANDFileInfo* info, NANDAsyncCallback callback,
                   NANDCommandBlock* block) {
    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }

    if (info->mark != NAND_MARK_OPEN) {
        return NAND_RESULT_INVALID;
    }

    block->callback = callback;
    block->info = info;
    return nandConvertErrorCode(
        ISFS_CloseAsync(info->fd, nandCloseCallback, block));
}

s32 NANDSimpleSafeOpen(const char* path, NANDFileInfo* info, u8 access,
                       void* buffer, u32 bufferSize) {
    return nandSafeOpen(path, info, access, buffer, bufferSize, FALSE, TRUE);
}

static inline s32 nandCopyFile(s32 to, s32 from, void* buffer, u32 bufferSize) {
    s32 result;

    while (TRUE) {
        result = ISFS_Read(from, buffer, bufferSize);
        if (result == 0) {
            return IPC_RESULT_OK;
        }
        if (result < 0) {
            return result;
        }

        result = ISFS_Write(to, buffer, result);
        if (result < 0) {
            return result;
        }
    }
}

static s32 nandSafeOpen(const char* path, NANDFileInfo* info, u8 access,
                        void* buffer, u32 bufferSize, BOOL priv, BOOL simple) {
    s32 result;

    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }

    if (simple && bufferSize % NAND_BLOCK_SIZE != 0) {
        return NAND_RESULT_INVALID;
    }

    info->access = access;
    info->stage = 0;

    nandGenerateAbsPath(info->openPath, path);

    if (!priv && nandIsPrivatePath(info->openPath)) {
        return NAND_RESULT_ACCESS;
    }

    if (access == NAND_ACCESS_READ) {
        result = ISFS_Open(info->openPath, IPC_OPEN_READ);
        if (result >= 0) {
            info->fd = result;
            info->stage = 2;
            if (!simple) {
                info->mark = NAND_MARK_SAFE_OPEN;
            } else {
                info->mark = NAND_MARK_SIMPLE_SAFE_OPEN;
            }
            return NAND_RESULT_OK;
        }

        return nandConvertErrorCode(result);
    } else if (access == NAND_ACCESS_WRITE || access == NAND_ACCESS_RW) {
        u32 ownerId;
        u16 groupId;
        u32 attr;
        u32 ownerPerm, groupPerm, otherPerm;
        char relativeName[13];
        u32 uniqueNo = -1;

        MEMCLR(&relativeName);

        result = ISFS_CreateDir(NAND_TEMP_DIR, 0, NAND_ACCESS_RW,
                                NAND_ACCESS_RW, NAND_ACCESS_RW);
        if (result != IPC_RESULT_OK && result != IPC_RESULT_EXISTS) {
            return nandConvertErrorCode(result);
        }
        info->stage = 1;

        result = ISFS_GetAttr(info->openPath, &ownerId, &groupId, &attr,
                              &ownerPerm, &groupPerm, &otherPerm);
        if (result != IPC_RESULT_OK) {
            return nandConvertErrorCode(result);
        }

        info->tempFd = ISFS_Open(info->openPath, IPC_OPEN_READ);
        if (info->tempFd < 0) {
            return nandConvertErrorCode(info->tempFd);
        }
        info->stage = 2;

        if (!simple) {
            char tempDir[64];

            uniqueNo = nandGetUniqueNumber();
            sprintf(tempDir, "%s/%08x", NAND_TEMP_DIR, uniqueNo);

            result = ISFS_CreateDir(tempDir, 0, NAND_ACCESS_RW,
                                    NAND_ACCESS_NONE, NAND_ACCESS_NONE);
            if (result != IPC_RESULT_OK) {
                return nandConvertErrorCode(result);
            }
            info->stage = 3;
        }

        nandGetRelativeName(relativeName, info->openPath);
        if (!simple) {
            sprintf(info->tempPath, "%s/%08x/%s", NAND_TEMP_DIR, uniqueNo,
                    relativeName);
        } else {
            sprintf(info->tempPath, "%s/%s", NAND_TEMP_DIR, relativeName);
        }

        result = ISFS_CreateFile(info->tempPath, attr, ownerPerm, groupPerm,
                                 otherPerm);
        if (result != IPC_RESULT_OK) {
            return nandConvertErrorCode(result);
        }
        info->stage = 4;

        if (access == NAND_ACCESS_WRITE) {
            info->fd = ISFS_Open(info->tempPath, IPC_OPEN_WRITE);
        } else if (access == NAND_ACCESS_RW) {
            info->fd = ISFS_Open(info->tempPath, IPC_OPEN_RW);
        }
        if (info->fd < 0) {
            return nandConvertErrorCode(info->fd);
        }
        info->stage = 5;

        result = nandCopyFile(info->fd, info->tempFd, buffer, bufferSize);
        if (result != IPC_RESULT_OK) {
            return nandConvertErrorCode(result);
        }

        result = ISFS_Seek(info->fd, 0, IPC_SEEK_BEG);
        if (result != IPC_RESULT_OK) {
            return nandConvertErrorCode(result);
        }

        if (simple) {
            info->mark = NAND_MARK_SIMPLE_SAFE_OPEN;
        } else {
            info->mark = NAND_MARK_SAFE_OPEN;
        }

        return nandConvertErrorCode(IPC_RESULT_OK);
    } else {
        return NAND_RESULT_INVALID;
    }
}

s32 NANDSimpleSafeClose(NANDFileInfo* info) {
    return nandSafeClose(info, TRUE);
}

static s32 nandSafeClose(NANDFileInfo* info, BOOL simple) {
    s32 result;
    char parentDir[64];

    MEMCLR(&parentDir);

    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }

    if (!(info->mark == NAND_MARK_SAFE_OPEN && !simple) &&
        !(info->mark == NAND_MARK_SIMPLE_SAFE_OPEN && simple)) {
        return NAND_RESULT_INVALID;
    }

    if (info->access == NAND_ACCESS_READ) {
        result = ISFS_Close(info->fd);
        if (result == IPC_RESULT_OK) {
            info->stage = 7;
            if (!simple) {
                info->mark = NAND_MARK_SAFE_CLOSED;
            } else {
                info->mark = NAND_MARK_SIMPLE_SAFE_CLOSED;
            }
        }

        return nandConvertErrorCode(result);
    } else if (info->access == NAND_ACCESS_WRITE ||
               info->access == NAND_ACCESS_RW) {
        result = ISFS_Close(info->fd);
        if (result != IPC_RESULT_OK) {
            return nandConvertErrorCode(result);
        }
        info->stage = 6;

        result = ISFS_Close(info->tempFd);
        if (result != IPC_RESULT_OK) {
            return nandConvertErrorCode(result);
        }
        info->stage = 7;

        result = ISFS_Rename(info->tempPath, info->openPath);
        if (result != IPC_RESULT_OK) {
            return nandConvertErrorCode(result);
        }
        info->stage = 8;

        if (!simple) {
            nandGetParentDirectory(parentDir, info->tempPath);
            result = ISFS_Delete(parentDir);
            if (result == IPC_RESULT_OK) {
                info->stage = 9;
                info->mark = NAND_MARK_SAFE_CLOSED;
            }
        } else {
            info->mark = NAND_MARK_SIMPLE_SAFE_CLOSED;
        }

        return nandConvertErrorCode(result);
    } else {
        OSReport("Illegal NANDFileInfo.\n");
        return NAND_RESULT_INVALID;
    }
}

s32 NANDSimpleSafeOpenAsync(const char* path, NANDFileInfo* info, u8 access,
                            void* buffer, u32 bufferSize,
                            NANDAsyncCallback callback,
                            NANDCommandBlock* block) {
    return nandSafeOpenAsync(path, info, access, buffer, bufferSize, callback,
                             block, FALSE, TRUE);
}

static s32 nandSafeOpenAsync(const char* path, NANDFileInfo* info, u8 access,
                             void* buffer, u32 bufferSize,
                             NANDAsyncCallback callback,
                             NANDCommandBlock* block, BOOL priv, BOOL simple) {
    s32 result;

    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }

    if (simple && bufferSize % NAND_BLOCK_SIZE != 0) {
        return NAND_RESULT_INVALID;
    }

    info->access = access;
    info->stage = 0;
    block->simpleFlag = simple;

    nandGenerateAbsPath(info->openPath, path);

    if (!priv && nandIsPrivatePath(info->openPath)) {
        return NAND_RESULT_ACCESS;
    }

    if (access == NAND_ACCESS_READ) {
        block->info = info;
        block->callback = callback;
        result = ISFS_OpenAsync(info->openPath, IPC_OPEN_READ,
                                nandReadOpenCallback, block);
        return (result == IPC_RESULT_OK) ? NAND_RESULT_OK
                                         : nandConvertErrorCode(result);
    }

    if (access == NAND_ACCESS_WRITE || access == NAND_ACCESS_RW) {
        block->info = info;
        block->callback = callback;
        block->state = 0;
        block->buffer = buffer;
        block->bufferSize = bufferSize;
        result = ISFS_CreateDirAsync(NAND_TEMP_DIR, 0, IPC_OPEN_RW, IPC_OPEN_RW,
                                     IPC_OPEN_RW, nandSafeOpenCallback, block);
        return (result == IPC_RESULT_OK) ? NAND_RESULT_OK
                                         : nandConvertErrorCode(result);
    }

    return NAND_RESULT_INVALID;
}

static void nandSafeOpenCallback(s32 result, void* arg) {
    NANDCommandBlock* block = (NANDCommandBlock*)arg;
    s32 myResult;

    if (result >= 0 || (result == IPC_RESULT_EXISTS && block->state == 0)) {
        NANDFileInfo* info = block->info;
        myResult = -117;

        if (block->state == 0) {
            info->stage = 1;
        }

        if (block->state == 2) {
            info->tempFd = result;
            info->stage = 2;
        }

        // The simple version has no directory of its own
        if (block->state == 2 && block->simpleFlag) {
            block->state += 2;
        } else {
            block->state++;
        }

        switch (block->state) {
        case 1:
            myResult = ISFS_GetAttrAsync(
                info->openPath, &block->ownerId, &block->groupId, &block->attr,
                &block->ownerPerm, &block->groupPerm, &block->otherPerm,
                nandSafeOpenCallback, arg);
            break;
        case 2:
            myResult = ISFS_OpenAsync(info->openPath, IPC_OPEN_READ,
                                      nandSafeOpenCallback, arg);
            break;
        case 3: {
            char tempDir[64];

            block->uniqueNo = nandGetUniqueNumber();
            sprintf(tempDir, "%s/%08x", NAND_TEMP_DIR, block->uniqueNo);
            myResult = ISFS_CreateDirAsync(
                tempDir, 0, NAND_ACCESS_RW, NAND_ACCESS_NONE, NAND_ACCESS_NONE,
                nandSafeOpenCallback, arg);
            break;
        }
        case 4: {
            char relativeName[13];

            nandGetRelativeName(relativeName, info->openPath);
            if (!block->simpleFlag) {
                info->stage = 3;
                sprintf(info->tempPath, "%s/%08x/%s", NAND_TEMP_DIR,
                        block->uniqueNo, relativeName);
            } else {
                sprintf(info->tempPath, "%s/%s", NAND_TEMP_DIR, relativeName);
            }
            myResult = ISFS_CreateFileAsync(
                info->tempPath, block->attr, block->ownerPerm, block->groupPerm,
                block->otherPerm, nandSafeOpenCallback, arg);
            break;
        }
        case 5:
            info->stage = 4;
            if (info->access == NAND_ACCESS_WRITE) {
                myResult = ISFS_OpenAsync(info->tempPath, IPC_OPEN_WRITE,
                                          nandSafeOpenCallback, arg);
            } else if (info->access == NAND_ACCESS_RW) {
                myResult = ISFS_OpenAsync(info->tempPath, IPC_OPEN_RW,
                                          nandSafeOpenCallback, arg);
            } else {
                myResult = -117;
            }
            break;
        case 6:
            info->fd = result;
            info->stage = 5;
            block->state = 7;
            myResult =
                ISFS_ReadAsync(info->tempFd, block->buffer, block->bufferSize,
                               nandSafeOpenCallback, arg);
            break;
        case 7:
            myResult =
                ISFS_ReadAsync(info->tempFd, block->buffer, block->bufferSize,
                               nandSafeOpenCallback, arg);
            break;
        case 8:
            if (result > 0) {
                block->state = 6;
                myResult = ISFS_WriteAsync(info->fd, block->buffer, result,
                                           nandSafeOpenCallback, arg);
            } else if (result == IPC_RESULT_OK) {
                myResult = ISFS_SeekAsync(info->fd, 0, IPC_SEEK_BEG,
                                          nandSafeOpenCallback, arg);
            }
            break;
        case 9:
            if (result == IPC_RESULT_OK) {
                if (!block->simpleFlag) {
                    info->mark = NAND_MARK_SAFE_OPEN;
                } else {
                    info->mark = NAND_MARK_SIMPLE_SAFE_OPEN;
                }
                block->callback(nandConvertErrorCode(IPC_RESULT_OK), block);
            } else {
                block->callback(nandConvertErrorCode(result), block);
            }
            return;
        }

        if (myResult != IPC_RESULT_OK) {
            block->callback(nandConvertErrorCode(myResult), block);
        }
        return;
    }

    block->callback(nandConvertErrorCode(result), block);
}

static void nandReadOpenCallback(s32 result, void* arg) {
    NANDCommandBlock* block = (NANDCommandBlock*)arg;

    if (result >= 0) {
        block->info->fd = result;
        block->info->stage = 2;
        if (!block->simpleFlag) {
            block->info->mark = NAND_MARK_SAFE_OPEN;
        } else {
            block->info->mark = NAND_MARK_SIMPLE_SAFE_OPEN;
        }
        block->callback(NAND_RESULT_OK, block);
    } else {
        block->callback(nandConvertErrorCode(result), block);
    }
}

s32 NANDSimpleSafeCloseAsync(NANDFileInfo* info, NANDAsyncCallback callback,
                             NANDCommandBlock* block) {
    return nandSafeCloseAsync(info, callback, block, TRUE);
}

static s32 nandSafeCloseAsync(NANDFileInfo* info, NANDAsyncCallback callback,
                              NANDCommandBlock* block, BOOL simple) {
    s32 result;

    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }

    if (!(info->mark == NAND_MARK_SAFE_OPEN && !simple) &&
        !(info->mark == NAND_MARK_SIMPLE_SAFE_OPEN && simple)) {
        return NAND_RESULT_INVALID;
    }

    block->simpleFlag = simple;

    if (info->access == NAND_ACCESS_READ) {
        block->info = info;
        block->callback = callback;
        result = ISFS_CloseAsync(info->fd, nandReadCloseCallback, block);
    } else if (info->access == NAND_ACCESS_WRITE ||
               info->access == NAND_ACCESS_RW) {
        block->info = info;
        block->callback = callback;
        block->state = 10;
        result = ISFS_CloseAsync(info->fd, nandSafeCloseCallback, block);
    } else {
        result = IPC_RESULT_INVALID;
    }

    return nandConvertErrorCode(result);
}

static void nandSafeCloseCallback(s32 result, void* arg) {
    s32 myResult;
    NANDCommandBlock* block = (NANDCommandBlock*)arg;

    if (result == IPC_RESULT_OK) {
        NANDFileInfo* info = block->info;
        myResult = -117;

        if (block->state == 12) {
            info->stage = 8;
        }

        // The simple version has no directory to delete
        if (block->state == 12 && block->simpleFlag) {
            block->state += 2;
        } else {
            block->state++;
        }

        if (block->state == 11) {
            info->stage = 6;
            myResult =
                ISFS_CloseAsync(info->tempFd, nandSafeCloseCallback, block);
        } else if (block->state == 12) {
            info->stage = 7;
            myResult = ISFS_RenameAsync(info->tempPath, info->openPath,
                                        nandSafeCloseCallback, block);
        } else if (block->state == 13) {
            char parentDir[64];
            MEMCLR(&parentDir);

            nandGetParentDirectory(parentDir, info->tempPath);
            myResult =
                ISFS_DeleteAsync(parentDir, nandSafeCloseCallback, block);
        } else if (block->state == 14) {
            if (!block->simpleFlag) {
                info->stage = 9;
            }
            info->mark = NAND_MARK_SAFE_CLOSED;
            block->callback(nandConvertErrorCode(result), block);
            return;
        }

        if (myResult != IPC_RESULT_OK) {
            block->callback(nandConvertErrorCode(myResult), block);
        }
        return;
    }

    block->callback(nandConvertErrorCode(result), block);
}

static void nandReadCloseCallback(s32 result, void* arg) {
    NANDCommandBlock* block = (NANDCommandBlock*)arg;

    if (result == IPC_RESULT_OK) {
        block->info->stage = 7;
        block->info->mark = NAND_MARK_SAFE_CLOSED;
    }

    block->callback(nandConvertErrorCode(result), block);
}

static void nandCloseCallback(s32 result, void* arg) {
    NANDCommandBlock* block = (NANDCommandBlock*)arg;

    if (result == IPC_RESULT_OK) {
        block->info->stage = 7;
        block->info->mark = NAND_MARK_CLOSED;
    }

    block->callback(nandConvertErrorCode(result), block);
}

s32 NANDSimpleSafeCancelAsync(NANDFileInfo* info, NANDAsyncCallback callback,
                              NANDCommandBlock* block) {
    static u32 s_num;

    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }

    block->info = info;
    block->callback = callback;
    block->nextStage = NAND_STAGE_NONE;
    return nandConvertErrorCode(ISFS_ReadDirAsync(
        "/", NULL, &s_num, nandSimpleSafeCancelCallback, block));
}

static void nandSimpleSafeCancelCallback(s32 result, void* arg) {
    NANDCommandBlock* block = (NANDCommandBlock*)arg;
    NANDFileInfo* info = block->info;

    if (result < 0) {
        block->callback(nandConvertErrorCode(result), block);
    }

    if (block->nextStage != NAND_STAGE_NONE) {
        info->stage = block->nextStage;
    }

    if (info->access == NAND_ACCESS_READ) {
        if (info->stage == 0) {
            block->callback(NAND_RESULT_OK, block);
        } else if (info->stage == 2) {
            block->nextStage = 0;
            result = ISFS_CloseAsync(info->fd, nandSimpleSafeCancelCallback,
                                     block);
            if (result != IPC_RESULT_OK) {
                block->callback(nandConvertErrorCode(result), block);
            }
        } else {
            block->callback(NAND_RESULT_INVALID, block);
        }
    } else if (info->access == NAND_ACCESS_WRITE ||
               info->access == NAND_ACCESS_RW) {
        if (info->stage == 8) {
            block->callback(NAND_RESULT_INVALID, block);
        }

        if (info->stage == 7) {
            block->nextStage = 0;
            result = ISFS_DeleteAsync(info->tempPath,
                                      nandSimpleSafeCancelCallback, block);
            if (result != IPC_RESULT_OK) {
                block->callback(nandConvertErrorCode(result), block);
            }
        }

        if (info->stage == 6) {
            block->nextStage = 2;
            result = ISFS_DeleteAsync(info->tempPath,
                                      nandSimpleSafeCancelCallback, block);
            if (result != IPC_RESULT_OK) {
                block->callback(nandConvertErrorCode(result), block);
            }
        }

        if (info->stage == 5) {
            block->nextStage = 4;
            result = ISFS_CloseAsync(info->fd, nandSimpleSafeCancelCallback,
                                     block);
            if (result != IPC_RESULT_OK) {
                block->callback(nandConvertErrorCode(result), block);
            }
        }

        if (info->stage == 4) {
            block->nextStage = 2;
            result = ISFS_DeleteAsync(info->tempPath,
                                      nandSimpleSafeCancelCallback, block);
            if (result != IPC_RESULT_OK) {
                block->callback(nandConvertErrorCode(result), block);
            }
        }

        if (info->stage == 2) {
            block->nextStage = 0;
            result = ISFS_CloseAsync(info->tempFd, nandSimpleSafeCancelCallback,
                                     block);
            if (result != IPC_RESULT_OK) {
                block->callback(nandConvertErrorCode(result), block);
            }
        }

        if (info->stage == 1 || info->stage == 0) {
            block->callback(NAND_RESULT_OK, block);
        }
    }
}
