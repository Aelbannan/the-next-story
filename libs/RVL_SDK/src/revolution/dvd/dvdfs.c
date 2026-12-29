/**
 * Based on ARC decompilation by riidefi
 */

#include <revolution/DVD.h>
#include <revolution/OS.h>

#include <ctype.h>

typedef struct DVDNode {
    union {
        struct {
            u32 is_folder : 8;
            u32 name : 24;
        };
        u32 packed_type_name;
    }; // at 0x0

    union {
        struct {
            u32 offset;
            u32 size;
        };

        struct {
            u32 parent;
            u32 sibling_next;
        } folder;
    }; // at 0x4
} DVDNode;

#define DVDNodeIsFolder(node) (((node).packed_type_name & 0xFF000000))
#define DVDNodeGetName(node) ((node).packed_type_name & 0x00FFFFFF)

static OSBootInfo* BootInfo;
static const DVDNode* FstStart;
static char* FstStringStart;
static u32 MaxEntryNum;

OSThreadQueue __DVDThreadQueue;
BOOL __DVDLongFileNameFlag = TRUE;

static u32 currentDirectory = 0;

static void cbForReadAsync(s32 result, DVDCommandBlock* block);
static void cbForReadSync(s32 result, DVDCommandBlock* block);

extern OSBootInfo* BootInfo;
extern const DVDNode* FstStart;
extern u32 MaxEntryNum;
extern char* FstStringStart;

void __DVDFSInit(void) {
    BootInfo = (OSBootInfo*)0x80000000;
    FstStart = (const DVDNode*)BootInfo->fstStart;
    if (FstStart != NULL) {
        MaxEntryNum = FstStart->size;
        FstStringStart = (char*)&FstStart[MaxEntryNum];
    }
}

static BOOL isSame(const char* lhs, const char* rhs) {
    while (*rhs != '\0') {
        if (tolower(*lhs++) != tolower(*rhs++)) {
            return FALSE;
        }
    }

    if (*lhs == '/' || *lhs == '\0') {
        return TRUE;
    }

    return FALSE;
}

s32 DVDConvertPathToEntrynum(const char* path) {
    const DVDNode* new_var;
    const char* name_end;
    u32 it;
    u32 anchor;
    const char* item_name;
    BOOL name_delimited_by_slash;
    s32 name_length;
    const char* backup_path;
    const char* extension_start;
    BOOL illegal_format;
    BOOL has_extension;

    backup_path = path;
    it = currentDirectory;

    while (TRUE) {
        // End of string -> return what we have
        if (*path == '\0') {
            return it;
        }

        // Ignore initial slash: /Path/File vs Path/File
        if (*path == '/') {
            it = 0;
            path++;
            continue;
        }

        // Handle special cases:
        // -../-, -.., -./-, -.
        if (path[0] == '.') {
            if (path[1] == '.') {
                // Seek to parent ../
                if (path[2] == '/') {
                    it = FstStart[it].folder.parent;
                    path += 3;
                    continue;
                }
                // Return parent folder immediately
                if (path[2] == '\0') {
                    return FstStart[it].folder.parent;
                }
                // Malformed: fall through, causing infinite loop
                goto check_format;
            }

            // "." directory does nothing
            if (path[1] == '/') {
                path += 2;
                continue;
            }

            // Ignore trailing dot
            if (path[1] == '\0') {
                return it;
            }
        }

    check_format:
        if (!__DVDLongFileNameFlag) {
            has_extension = FALSE;
            illegal_format = FALSE;

            name_end = path;
            while (*name_end != '\0' && *name_end != '/') {
                if (*name_end == '.') {
                    // 8.3 format limits file name to 8 characters.
                    if (name_end - path > 8 || has_extension == TRUE) {
                        illegal_format = TRUE;
                        goto validate_format;
                    } else {
                        has_extension = TRUE;
                        extension_start = name_end + 1;
                    }
                }
                // 8.3 format does not allow spaces in file name.
                else if (*name_end == ' ') {
                    illegal_format = TRUE;
                }

                name_end++;
            }

        validate_format:
            if (has_extension == TRUE && name_end - extension_start > 3) {
                illegal_format = TRUE;
            }

            // clang-format off
#line 452
            OS_ASSERT(!illegal_format, "DVDConvertEntrynumToPath(possibly DVDOpen or DVDChangeDir or DVDOpenDir): specified directory or file (%s) doesn't match standard 8.3 format. This is a temporary restriction and will be removed soon\n", backup_path);
            // clang-format on
        } else {
            // We've ensured the directory is not special.
            // Isolate the name of the current item in the path string.
            name_end = path;
            while (*name_end != '\0' && *name_end != '/') {
                name_end++;
            }
        }

        // If the name was delimited by a '/' rather than truncated.
        // This must be expressed as a ternary, and an enum cannot be used..
        name_delimited_by_slash = (*name_end == '\0') ? 0 : 1;
        name_length = name_end - path;

        // Traverse all children of the parent.
        anchor = it + 1;
        new_var = FstStart;
        while (anchor < new_var[it].folder.sibling_next) {
            while (TRUE) {
                if (DVDNodeIsFolder(FstStart[anchor]) ||
                    name_delimited_by_slash != TRUE) {
                    item_name =
                        FstStringStart + DVDNodeGetName(FstStart[anchor]);

                    // Advance to the next item in the path
                    if (isSame(path, item_name) == TRUE) {
                        goto descend;
                    }
                }

                if (DVDNodeIsFolder(FstStart[anchor])) {
                    anchor = FstStart[anchor].folder.sibling_next;
                    break;
                }

                anchor++;
                break;
            }
        }

        return -1;

    descend:
        // If the path was truncated, there is nowhere else to go
        // These basic blocks have to go here right at the end, accessed via a
        // goto. An odd choice.
        if (!name_delimited_by_slash) {
            return anchor;
        }

        it = anchor;
        path += name_length + 1;
    }
}

// unused in Xenoblade retail: DVDEntrynumIsDir

BOOL DVDFastOpen(s32 entrynum, DVDFileInfo* info) {
    if (entrynum < 0 || entrynum >= MaxEntryNum ||
        DVDNodeIsFolder(FstStart[entrynum])) {
        return FALSE;
    }

    info->startAddr = FstStart[entrynum].offset >> __DVDLayoutFormat;
    info->length = FstStart[entrynum].size;
    info->callback = NULL;
    info->cb.state = DVD_STATE_IDLE;

    return TRUE;
}


BOOL DVDOpen(const char* path, DVDFileInfo* info) {
    s32 entry;
    char currentDir[128];

    entry = DVDConvertPathToEntrynum(path);
    if (entry < 0) {
        DVDGetCurrentDir(currentDir, sizeof(currentDir));
        OSReport("Warning: DVDOpen(): file '%s' was not found under %s.\n", path,
                 currentDir);
        return FALSE;
    }

    if (DVDNodeIsFolder(FstStart[entry])) {
        return FALSE;
    }
    info->startAddr = FstStart[entry].offset >> __DVDLayoutFormat;
    info->length = FstStart[entry].size;
    info->callback = NULL;
    info->cb.state = DVD_STATE_IDLE;
    return TRUE;
}

BOOL DVDClose(DVDFileInfo* info) {
    DVDCancel(&info->cb);
    return TRUE;
}

static u32 myStrncpy(char* dst, const char* src, u32 maxlen) {
    u32 i;
    for (i = maxlen; i != 0 && *src != '\0'; --i) {
        *dst++ = *src++;
    }

    return maxlen - i;
}

static u32 entryToPath(u32 entry, char* path, u32 maxlen) {
    const char* name;
    u32 loc;
    u32 parent;

    if (entry == 0) {
        return 0;
    }

    name = FstStringStart + DVDNodeGetName(FstStart[entry]);
    if (DVDNodeIsFolder(FstStart[entry])) {
        parent = FstStart[entry].folder.parent;
    } else {
        for (parent = entry; parent != 0; parent--) {
            const DVDNode* node = &FstStart[parent];

            if (DVDNodeIsFolder(*node) && node->folder.sibling_next > entry) {
                break;
            }
        }
    }

    loc = entryToPath(parent, path, maxlen);
    if (loc == maxlen) {
        return loc;
    }

    path[loc++] = '/';
    loc += myStrncpy(path + loc, name, maxlen - loc);
    return loc;
}

// Removed by the linker, like DVDGetCurrentDir below; DVDOpen has both inlined. Reconstructed from the code there
// (0x805FA3C0 is called with the start directory) and the names of the SDK header; the bodies are not proven.
BOOL DVDConvertEntrynumToPath(s32 entrynum, char* path, u32 maxlen) {
    u32 loc;

    loc = entryToPath(entrynum, path, maxlen);
    if (loc == maxlen) {
        path[maxlen - 1] = '\0';
        return FALSE;
    }

    if (DVDNodeIsFolder(FstStart[entrynum])) {
        if (loc == maxlen - 1) {
            path[loc] = '\0';
            return FALSE;
        }
        path[loc++] = '/';
    }

    path[loc] = '\0';
    return TRUE;
}

BOOL DVDGetCurrentDir(char* path, u32 maxlen) {
    return DVDConvertEntrynumToPath(currentDirectory, path, maxlen);
}

// unused in Xenoblade retail: DVDChangeDir

BOOL DVDReadAsyncPrio(DVDFileInfo* info, void* dst, s32 size, s32 offset,
                      DVDAsyncCallback callback, s32 prio) {
    if (offset < 0 || (u32)offset > info->length) {
        OSPanic("dvdfs.c", 845, "DVDReadAsync(): specified area is out of the file  ");
    }
    if (offset + size < 0 ||
        (u32)(offset + size) >= info->length + 0x20) {
        OSPanic("dvdfs.c", 851, "DVDReadAsync(): specified area is out of the file  ");
    }
    info->callback = callback;
    DVDReadAbsAsyncPrio(&info->cb, dst, size,
                        info->startAddr + (offset >> 2), cbForReadAsync, prio);
    return TRUE;
}

static void cbForReadAsync(s32 result, DVDCommandBlock* block) {
    DVDFileInfo* info = (DVDFileInfo*)block;

    if (info->callback != NULL) {
        info->callback(result, info);
    }
}

s32 DVDReadPrio(DVDFileInfo* info, void* dst, s32 size, s32 offset, s32 prio) {
    BOOL enabled;
    s32 result;

    if (offset < 0 || (u32)offset > info->length) {
        OSPanic("dvdfs.c", 915, "DVDRead(): specified area is out of the file  ");
    }
    if (offset + size < 0 ||
        (u32)(offset + size) >= info->length + 0x20) {
        OSPanic("dvdfs.c", 921, "DVDRead(): specified area is out of the file  ");
    }
    if (DVDReadAbsAsyncPrio(&info->cb, dst, size,
                            info->startAddr + (offset >> 2), cbForReadSync,
                            prio) == 0) {
        return -1;
    }
    enabled = OSDisableInterrupts();
    for (;;) {
        s32 state = info->cb.state;

        if (state == DVD_STATE_IDLE) {
            result = info->cb.transferTotal;
            break;
        }
        if (state == -1) {
            result = -1;
            break;
        }
        if (state == DVD_STATE_CANCELED) {
            result = DVD_RESULT_CANCELED;
            break;
        }
        OSSleepThread(&__DVDThreadQueue);
    }
    OSRestoreInterrupts(enabled);
    return result;
}

static void cbForReadSync(s32 result, DVDCommandBlock* block) {
    OSWakeupThread(&__DVDThreadQueue);
}

// unused in Xenoblade retail: DVDSeekAsyncPrio, cbForSeekAsync, DVDSeekPrio, cbForSeekSync,
// DVDGetFileInfoStatus, DVDOpenDir, DVDCloseDir, DVDRewindDir,
// DVDGetFSTLocation
BOOL DVDFastOpenDir(s32 entrynum, DVDDir* dir) {
    if (entrynum < 0 || entrynum >= MaxEntryNum ||
        !DVDNodeIsFolder(FstStart[entrynum])) {
        return FALSE;
    }

    dir->entryNum = entrynum;
    dir->location = entrynum + 1;
    dir->next = FstStart[entrynum].folder.sibling_next;
    return TRUE;
}

BOOL DVDReadDir(DVDDir* dir, DVDDirEntry* dirent) {
    u32 location;
    u32 entryNum;
    BOOL isDir;

    location = dir->location;
    entryNum = dir->entryNum;

    if (location <= entryNum || dir->next <= location) {
        return FALSE;
    }

    dirent->entryNum = location;
    isDir = DVDNodeIsFolder(FstStart[location]) != 0;
    dirent->isDir = isDir;
    dirent->name = FstStringStart + DVDNodeGetName(FstStart[location]);

    dir->location = DVDNodeIsFolder(FstStart[location])
                        ? FstStart[location].folder.sibling_next
                        : location + 1;

    return TRUE;
}

u32 DVDGetTransferredSize(DVDCommandBlock* block){
    s32 size;

    switch(block->state){
        case DVD_STATE_FATAL:
        case DVD_STATE_IDLE:
        case DVD_STATE_COVER_CLOSED:
        case DVD_STATE_NO_DISK:
        case DVD_STATE_COVER_OPENED:
        case DVD_STATE_WRONG_DISK_ID:
        case DVD_STATE_7:
        case DVD_STATE_CANCELED:
        case DVD_STATE_DISK_ERROR:
        case DVD_STATE_MOTOR_STOPPED:
        size = block->transferTotal;
        break;
        case DVD_STATE_WAITING:
        size = 0;
        break;
        case DVD_STATE_BUSY:
        size = block->transferTotal;
        break;
        default:
        break;
    }

    return size;

}
