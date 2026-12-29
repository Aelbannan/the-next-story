#pragma once
#ifndef ATN_PACKFILE_H
#define ATN_PACKFILE_H

#include "atn/LH_Binary.h"
#include "atn/static_string.h"

#include <tns/endian.hpp>

namespace atn {

class FileList;

// Archive (.pk) with its list of files (.pkh), sizeof 0x7C. The name of the class is in LastWorld_tools.rso, the names
// of the members are descriptive.
class PackFile {
public:
    // One file of the archive, sorted by the CRC of the name.
    struct Entry {
        tns::BE<unsigned int> mNameCrc;  // +0x00
        tns::BE<int> mOffset;            // +0x04
        tns::BE<int> mSize;              // +0x08
        tns::BE<int> mCompressedSize;    // +0x0C: 0 if it is not compressed
    };

    enum {
        FLAG_PRELOAD = 1,  // the archive is loaded as a whole
        FLAG_ASYNC = 2     // the constructor does not wait for the list of files
    };

    PackFile(const char* name, const char* headerName, int flags);  // 0x8046FA18

    int FindEntry(const char* name) const;    // 0x8046FBB0, name descriptive: number of the file or -1
    const Entry* GetEntry(int index) const;   // 0x8046FD1C
    const char* GetData(int index) const;     // 0x8046FD2C

    void LoadDirectory();  // removed by the linker: loads mDirectory, the name is not proven

    // 0x8046FD7C, name descriptive: adds the names in a directory of the archive to the list and returns their number.
    int ListFiles(FileList* list, const char* path, const char* extension, unsigned int flags);

    void LoadWait();     // 0x80470198, name descriptive: adds a reference, loads the archive and waits for it
    void Load();         // 0x804701F8, name descriptive: the same without waiting
    int IsLoading();     // 0x80470264, name descriptive: is it still loading
    // 0x804702BC, name descriptive: takes over the list of files when it is loaded, returns 0 afterwards
    int UpdateHeader();

    // Inlined in Loader::LoadFromDVD, Execute and Draw.
    bool IsLoaded() { return mData.GetState() == LoadHandle::STATE_READY && mData.GetBuffer() != 0; }

    int mEntryCount;                 // +0x00
    const Entry* mEntries;           // +0x04
    LH_Binary mHeader;               // +0x08
    LH_Binary mData;                 // +0x10
    int mHasDirectory;               // +0x18: mDirectory is used
    LH_Binary mDirectory;            // +0x1C: tree of the directories with the names
    int mEntryNum;                   // +0x24: file number on the disc, not set for FLAG_PRELOAD
    unsigned int mNameCrc;           // +0x28
    int mRefCount;                   // +0x2C
    static_string<0x40, char> mName;  // +0x30
    int mUseInPlace;                 // +0x70: the files are used in place, without a copy
    int mAutoDelete;                 // +0x74: deleted when there are no references
    int mHeaderLoaded;               // +0x78
};

}  // namespace atn

#endif  // ATN_PACKFILE_H
