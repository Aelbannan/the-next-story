#include "atn/PackFile.h"

#include "atn/Crc.h"
#include "atn/File.h"
#include "atn/LoadCore.h"

#include <ctype.h>
#include <revolution/DVD.h>
#include <stdio.h>
#include <string.h>

namespace atn {

namespace {

// Head of the directory tree. The directories, the offsets of the directory names, those of the file names and the
// names follow. The names are descriptive.
struct DirectoryHeader {
    tns::BE<int> mUnk00;      // +0x00, never used
    tns::BE<int> mUnk04;      // +0x04, never used
    tns::BE<int> mDirCount;   // +0x08
    tns::BE<int> mFileCount;  // +0x0C
};

struct Directory {
    tns::BE<int> mUnk00;      // +0x00, never used
    tns::BE<int> mUnk04;      // +0x04, never used
    tns::BE<int> mFirstDir;   // +0x08
    tns::BE<int> mDirCount;   // +0x0C
    tns::BE<int> mFirstFile;  // +0x10
    tns::BE<int> mFileCount;  // +0x14
};

}  // namespace

PackFile::PackFile(const char* name, const char* headerName, int flags)
    : mHasDirectory(0), mRefCount(0), mUseInPlace(0), mAutoDelete(0), mHeaderLoaded(0) {
    mName = name[0] == '/' ? name + 1 : name;
    mNameCrc = crc32(mName.c_str());
    if (flags & FLAG_ASYNC) {
        mHeader.LoadRequest(headerName);
        mEntryCount = 0;
        mEntries = 0;
    } else {
        mHeader.LoadRequestWait(headerName);
        mHeaderLoaded = 1;
        if (mHeader.GetBuffer() == 0 || mHeader.GetSize() == 0) {
            mEntryCount = 0;
            mEntries = 0;
            return;
        }
        mEntryCount = tns::be_load<int>(mHeader.GetBuffer());
        mEntries = (const Entry*)(mHeader.GetBuffer() + 4);
        if (mEntryCount <= 0) {
            return;
        }
    }
    if (!(flags & FLAG_PRELOAD)) {
        mEntryNum = DVDConvertPathToEntrynum(name);
    }
}

int PackFile::FindEntry(const char* name) const {
    if (mHeaderLoaded == 0 || mEntryCount == 0) {
        return -1;
    }
    char path[0x100];
    char* dest = path;
    if (name[0] == '/' || name[0] == '\\') {
        name++;
    }
    while (*name != 0) {
        if (*name == '\\') {
            *dest++ = '/';
            name++;
        } else {
            *dest++ = tolower(*name++);
        }
    }
    *dest = 0;
    unsigned int nameCrc = crc32(path);
    int last = mEntryCount;
    int first = 0;
    int middle = last / 2;
    do {
        middle += first;
        unsigned int entryCrc = mEntries[middle].mNameCrc;
        if (entryCrc == nameCrc) {
            return middle;
        }
        if (entryCrc < nameCrc) {
            first = middle;
        }
        if (entryCrc >= nameCrc) {
            last = middle;
        }
        middle = (last - first) / 2;
    } while (middle > 0);
    if (middle == 0 && nameCrc == mEntries[middle].mNameCrc) {
        return 0;
    }
    return -1;
}

const PackFile::Entry* PackFile::GetEntry(int index) const {
    return &mEntries[index];
}

const char* PackFile::GetData(int index) const {
    return mData.GetBuffer() + mEntries[index].mOffset;
}

// Removed by the linker. Reconstructed from the string "pfs" at 0x80755B88, which stands in front of the strings of
// 0x8046FD7C, and from mHasDirectory and mDirectory, which no function left in the game fills.
// The name and body are not proven.
void PackFile::LoadDirectory() {
    std::string path = mName.c_str();
    FileChangeExtension(path, "pfs");
    mDirectory.LoadRequest(path.c_str());
    mHasDirectory = 1;
}

int PackFile::ListFiles(FileList* list, const char* path, const char* extension, unsigned int flags) {
    int count = 0;
    if (mHasDirectory != 0 && mDirectory.GetBuffer() != 0) {
        if (path[0] == '/') {
            path++;
        }
        const DirectoryHeader* header = (const DirectoryHeader*)mDirectory.GetBuffer();
        const char* names = (const char*)(header + 1);
        const Directory* dirs = (const Directory*)names;
        names += header->mDirCount * sizeof(Directory);
        const tns::BE<int>* dirNames = (const tns::BE<int>*)names;
        names += header->mDirCount * sizeof(int);
        const tns::BE<int>* fileNames = (const tns::BE<int>*)names;
        names += header->mFileCount * sizeof(int);

        const char* rest = path;
        const Directory* dir = dirs;
        while (dir != 0 && *rest != 0) {
            const char* slash = strstr(rest, "/");
            int length = slash != 0 ? slash - rest : strlen(rest);
            const Directory* child = 0;
            for (int i = dir->mFirstDir; i < dir->mFirstDir + dir->mDirCount; i++) {
                if (strncmp(names + dirNames[i], rest, length) == 0) {
                    child = &dirs[i];
                    break;
                }
            }
            dir = child;
            rest += length;
            if (*rest == '/') {
                rest++;
            }
        }
        if (dir != 0 && *rest == 0) {
            for (int i = dir->mFirstDir; i < dir->mFirstDir + dir->mDirCount; i++) {
                const char* name = names + dirNames[i];
                list->Add(name);
                count++;
                list->mStrings[list->GetCount() - 1].mType = FileList::WorkStr::TYPE_DIRECTORY;
                if (flags & FileList::LIST_RECURSIVE) {
                    char subPath[0x100];
                    sprintf(subPath, "%s/%s", path, name);
                    count += ListFiles(list, subPath, extension, flags);
                }
            }
            int all = extension == 0;
            for (int i = dir->mFirstFile; i < dir->mFirstFile + dir->mFileCount; i++) {
                const char* name = names + fileNames[i];
                if (all || strcmp(extension, "*") == 0 || FileGetExtension(name) == extension) {
                    list->Add(name);
                    count++;
                    list->mStrings[list->GetCount() - 1].mType = FileList::WorkStr::TYPE_FILE;
                }
            }
        }
    }
    return count;
}

void PackFile::LoadWait() {
    mRefCount++;
    if (mData.GetState() == LoadHandle::STATE_NONE || mData.GetState() == LoadHandle::STATE_ERROR) {
        mData.LoadRequestWait(mName.c_str());
    }
}

void PackFile::Load() {
    mRefCount++;
    if (mData.GetState() == LoadHandle::STATE_NONE || mData.GetState() == LoadHandle::STATE_ERROR) {
        mData.LoadRequest(mName.c_str());
    }
}

int PackFile::IsLoading() {
    return mData.IsLoading() || mHeaderLoaded == 0;
}

int PackFile::UpdateHeader() {
    if (mHeaderLoaded == 0) {
        if (!mHeader.IsLoading()) {
            mHeaderLoaded = 1;
            if (mHeader.GetBuffer() == 0 || mHeader.GetSize() == 0) {
                mEntryCount = 0;
                mEntries = 0;
            } else {
                mEntryCount = tns::be_load<int>(mHeader.GetBuffer());
                mEntries = (const Entry*)(mHeader.GetBuffer() + 4);
            }
        }
        return 1;
    }
    return 0;
}

}  // namespace atn
