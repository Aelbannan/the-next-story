// ARC (U8 archives). The archive stays in its big-endian file form: the pointers in
// ARCHandle point at raw file data, which only the accessors below may read.

// First, as the SDK headers include it (and with it C++ headers) inside extern "C".
#include <types.h>

#include <revolution/ARC.h>
#include <revolution/OS.h>

#include "../sys/endian.hpp"

using namespace tns;

namespace {

const u32 ARC_MAGIC = 0x55AA382D;
const u32 HEADER_SIZE = 0x20;
const u32 NODE_SIZE = 12;

const u8* getNode(const ARCHandle* handle, u32 entrynum) {
    return reinterpret_cast<const u8*>(handle->FSTStart) + entrynum * NODE_SIZE;
}

bool isFolder(const ARCHandle* handle, u32 entrynum) { return getNode(handle, entrynum)[0] != 0; }

char* getName(const ARCHandle* handle, u32 entrynum) {
    return handle->FSTStringStart + (readBE32(getNode(handle, entrynum)) & 0x00FFFFFF);
}

// Files: offset of the data from the start of the archive. Folders: the parent.
u32 getOffsetOrParent(const ARCHandle* handle, u32 entrynum) {
    return readBE32(getNode(handle, entrynum) + 4);
}

// Files: size of the data. Folders: the entry after the last one inside.
u32 getSizeOrNext(const ARCHandle* handle, u32 entrynum) {
    return readBE32(getNode(handle, entrynum) + 8);
}

// The entry that follows this one in the same folder.
u32 getSibling(const ARCHandle* handle, u32 entrynum) {
    // A folder that does not reach past itself is corrupt; do not loop on it.
    if (isFolder(handle, entrynum) && getSizeOrNext(handle, entrynum) > entrynum) {
        return getSizeOrNext(handle, entrynum);
    }
    return entrynum + 1;
}

u32 getFolderEnd(const ARCHandle* handle, u32 folder) {
    const u32 end = getSizeOrNext(handle, folder);
    return end < handle->entryNum ? end : handle->entryNum;
}

bool isDot(const char* name) { return name[0] == '.' && name[1] == '\0'; }

char toLower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c; }

// Whether the first part of `path`, of `length` characters, is `name`. Ignores case.
bool isSame(const char* path, u32 length, const char* name) {
    for (u32 i = 0; i < length; i++) {
        if (name[i] == '\0' || toLower(path[i]) != toLower(name[i])) {
            return false;
        }
    }
    return name[length] == '\0';
}

} // namespace

extern "C" {

BOOL ARCInitHandle(void* bin, ARCHandle* handle) {
    u8* base = static_cast<u8*>(bin);

    if (readBE32(base) != ARC_MAGIC) {
        OSReport("ARCInitHandle: bad archive format\n");
        return FALSE;
    }

    const u32 fstOffset = readBE32(base + 0x4);
    const u32 fstLength = readBE32(base + 0x8);
    const u32 entryNum =
        fstOffset >= HEADER_SIZE && fstLength >= NODE_SIZE ? readBE32(base + fstOffset + 8) : 0;
    if (entryNum == 0 || entryNum > fstLength / NODE_SIZE) {
        OSReport("ARCInitHandle: corrupt file table\n");
        return FALSE;
    }

    handle->archiveStartAddr = reinterpret_cast<ARCHeader*>(base);
    handle->FSTStart = reinterpret_cast<ARCNode*>(base + fstOffset);
    handle->fileStart = base + readBE32(base + 0xC);
    handle->entryNum = entryNum;
    // The names follow the last node.
    handle->FSTStringStart = reinterpret_cast<char*>(base + fstOffset + entryNum * NODE_SIZE);
    handle->FSTLength = fstLength;
    handle->currDir = 0;
    return TRUE;
}

s32 ARCConvertPathToEntrynum(ARCHandle* handle, const char* path) {
    u32 folder = static_cast<u32>(handle->currDir);

    while (true) {
        if (path[0] == '\0') {
            return static_cast<s32>(folder);
        }
        if (path[0] == '/') {
            folder = 0;
            path++;
            continue;
        }

        u32 length = 0;
        while (path[length] != '\0' && path[length] != '/') {
            length++;
        }
        const bool isLast = path[length] == '\0';

        u32 found = 0;
        if (length == 1 && path[0] == '.') {
            found = folder;
        } else if (length == 2 && path[0] == '.' && path[1] == '.') {
            found = getOffsetOrParent(handle, folder);
            if (found >= handle->entryNum) {
                return -1;
            }
        } else {
            const u32 end = getFolderEnd(handle, folder);
            u32 it = folder + 1;
            while (it < end) {
                const char* name = getName(handle, it);
                // What is in a "." folder counts as being in this one.
                if (isDot(name)) {
                    it++;
                    continue;
                }
                // Only a folder can match a name that has more path after it.
                if ((isLast || isFolder(handle, it)) && isSame(path, length, name)) {
                    found = it;
                    break;
                }
                it = getSibling(handle, it);
            }
            if (found == 0) {
                return -1;
            }
        }

        if (isLast) {
            return static_cast<s32>(found);
        }
        folder = found;
        path += length + 1;
    }
}

BOOL ARCFastOpen(ARCHandle* handle, s32 entrynum, ARCFileInfo* info) {
    if (entrynum < 0 || static_cast<u32>(entrynum) >= handle->entryNum ||
        isFolder(handle, entrynum)) {
        return FALSE;
    }

    info->handle = handle;
    info->startOffset = getOffsetOrParent(handle, entrynum);
    info->length = getSizeOrNext(handle, entrynum);
    return TRUE;
}

BOOL ARCOpen(ARCHandle* handle, const char* path, ARCFileInfo* info) {
    const s32 entrynum = ARCConvertPathToEntrynum(handle, path);
    if (entrynum < 0) {
        OSReport("Warning: ARCOpen(): file '%s' was not found in the archive.\n", path);
        return FALSE;
    }
    return ARCFastOpen(handle, entrynum, info);
}

void* ARCGetStartAddrInMem(ARCFileInfo* info) {
    return reinterpret_cast<u8*>(info->handle->archiveStartAddr) + info->startOffset;
}

u32 ARCGetStartOffset(ARCFileInfo* info) { return info->startOffset; }

u32 ARCGetLength(ARCFileInfo* info) { return info->length; }

BOOL ARCClose(ARCFileInfo*) { return TRUE; }

BOOL ARCChangeDir(ARCHandle* handle, const char* path) {
    const s32 entrynum = ARCConvertPathToEntrynum(handle, path);
    if (entrynum < 0 || !isFolder(handle, entrynum)) {
        return FALSE;
    }
    handle->currDir = entrynum;
    return TRUE;
}

BOOL ARCOpenDir(ARCHandle* handle, const char* path, ARCDir* dir) {
    const s32 entrynum = ARCConvertPathToEntrynum(handle, path);
    if (entrynum < 0 || !isFolder(handle, entrynum)) {
        return FALSE;
    }

    dir->handle = handle;
    dir->entryNum = static_cast<u32>(entrynum);
    dir->location = dir->entryNum + 1;
    dir->next = getFolderEnd(handle, dir->entryNum);
    return TRUE;
}

BOOL ARCReadDir(ARCDir* dir, ARCDirEntry* entry) {
    ARCHandle* handle = dir->handle;

    u32 it = dir->location;
    while (it > dir->entryNum && it < dir->next) {
        char* name = getName(handle, it);
        // Goes on with what is in a "." folder.
        if (isDot(name)) {
            it++;
            continue;
        }

        entry->handle = handle;
        entry->entryNum = it;
        entry->isDir = isFolder(handle, it) ? TRUE : FALSE;
        entry->name = name;
        dir->location = getSibling(handle, it);
        return TRUE;
    }
    return FALSE;
}

BOOL ARCCloseDir(ARCDir*) { return TRUE; }

} // extern "C"
