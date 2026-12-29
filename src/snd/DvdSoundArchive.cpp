// nw4r::snd::DvdSoundArchive (retail snd_DvdSoundArchive.cpp). The game has its own build of this file: it has the
// RTTI and the assertions, and two of the three reads wait in the thread of the caller with WaitDvdRead of
// AudioDevice.cpp.
#include <nw4r/snd/snd_DvdSoundArchive.h>

#include "atn/AudioDevice.h"

#include <nw4r/db/db_assert.h>

#include <string.h>

#include <atomic>
#include <new>

namespace nw4r {
namespace snd {

class DvdSoundArchive::DvdFileStream : public ut::DvdLockedFileStream {
public:
    DvdFileStream(const DVDFileInfo* pFileInfo, u32 offset, u32 size);
    DvdFileStream(s32 entrynum, u32 offset, u32 size);

    virtual s32 Read(void* pDst, u32 size);
    virtual void Seek(s32 offset, u32 origin);

    virtual u32 Tell() const {
        return ut::DvdLockedFileStream::Tell() - mOffset;
    }
    virtual u32 GetSize() const {
        return mSize;
    }

private:
    s32 mOffset; // at 0x70
    s32 mSize;   // at 0x74
};

DvdSoundArchive::DvdSoundArchive() : mOpen(false) {}

DvdSoundArchive::~DvdSoundArchive() {
    Close();
}

bool DvdSoundArchive::Open(s32 entrynum) {
    if (!DVDFastOpen(entrynum, &mFileInfo)) {
#line 78 "snd_DvdSoundArchive.cpp"
        NW4R_WARNING("Cannot open file %d\n", entrynum);
        return false;
    }

    mOpen = true;

    if (!LoadFileHeader()) {
#line 86
        NW4R_WARNING("Cannot load header\n");
        return false;
    }

    return true;
}

bool DvdSoundArchive::Open(const char* pPath) {
    s32 entrynum = DVDConvertPathToEntrynum(pPath);
    if (entrynum < 0) {
#line 107
        NW4R_WARNING("Cannot find file %s\n", pPath);
        return false;
    }

    if (!Open(entrynum)) {
        return false;
    }

    for (int i = strlen(pPath) - 1; i >= 0; i--) {
        if (pPath[i] == '/' || pPath[i] == '\\') {
            char dir[FILE_PATH_MAX];
#line 123
            NW4R_ASSERT(i < FILE_PATH_MAX);
            if (i >= FILE_PATH_MAX) {
                return false;
            }

            strncpy(dir, pPath, i);
            dir[i] = '\0';
            SetExternalFileRoot(dir);
            break;
        }
    }

    return true;
}

void DvdSoundArchive::Close() {
    if (mOpen) {
        DVDClose(&mFileInfo);
        mOpen = false;
    }

    Shutdown();
}

ut::FileStream* DvdSoundArchive::OpenStream(void* pBuffer, int size, u32 offset, u32 length) const {
    if (!mOpen) {
        return NULL;
    }

    if (size < sizeof(DvdFileStream)) {
        return NULL;
    }

    return new (pBuffer) DvdFileStream(&mFileInfo, offset, length);
}

ut::FileStream* DvdSoundArchive::OpenExtStream(void* pBuffer, int size, const char* pExtPath, u32 offset,
                                               u32 length) const {
    if (!mOpen) {
        return NULL;
    }

    if (size < sizeof(DvdFileStream)) {
        return NULL;
    }

    s32 entrynum = DVDConvertPathToEntrynum(pExtPath);
    if (entrynum < 0) {
#line 174
        NW4R_WARNING("OpenExtStream: Cannot open file \"%s\"", pExtPath);
        return NULL;
    }

    return new (pBuffer) DvdFileStream(entrynum, offset, length);
}

int DvdSoundArchive::detail_GetRequiredStreamBufferSize() const {
    return sizeof(DvdFileStream);
}

bool DvdSoundArchive::LoadFileHeader() {
#line 198
    NW4R_ASSERT(mOpen);

    u32 headerSize = ut::RoundUp(sizeof(detail::SoundArchiveFile::Header), 32);
    u8 headerArea[sizeof(detail::SoundArchiveFile::Header) + 64];
    void* pHeader = ut::RoundUp(headerArea, 32);

    // The game cleared this after the call: if the read ended before that, the loop waited forever.
    // It also ignored the result of the call, but a read that does not start has no callback.
    gArchiveReadDone.store(0, std::memory_order_relaxed);
    const bool isReading = DVDReadAsyncPrio(&mFileInfo, pHeader, headerSize, 0, OnDvdRead, 2) != FALSE;
    u32 readSize = 0;
    while (isReading) {
        if (gArchiveReadDone.load(std::memory_order_acquire) != 0) {
            readSize = gArchiveReadResult;
            break;
        }
        WaitDvdRead();
    }
    if (!isReading || readSize != headerSize) {
#line 232
        NW4R_WARNING("DvdSoundArchive::LoadFileHeader cannot read file.\n");
        return false;
    }

    mFileReader.Init(pHeader);
    Setup(&mFileReader);
    return true;
}

bool DvdSoundArchive::LoadHeader(void* pBuffer, u32 size) {
#line 254
    NW4R_ASSERT(mOpen);

    u32 chunkSize = mFileReader.GetInfoChunkSize();
    s32 offset = mFileReader.GetInfoChunkOffset();

    if (size < chunkSize) {
#line 264
        NW4R_DB_ASSERT_WARN(size >= chunkSize, "DvdSoundArchive::LoadHeader buffer size is too small.\n");
        return false;
    }

    // The game cleared this after the call: if the read ended before that, the loop waited forever.
    // It also ignored the result of the call, but a read that does not start has no callback.
    gArchiveReadDone.store(0, std::memory_order_relaxed);
    const bool isReading = DVDReadAsyncPrio(&mFileInfo, pBuffer, chunkSize, offset, OnDvdRead, 2) != FALSE;
    u32 readSize = 0;
    while (isReading) {
        if (gArchiveReadDone.load(std::memory_order_acquire) != 0) {
            readSize = gArchiveReadResult;
            break;
        }
        WaitDvdRead();
    }
    if (!isReading || readSize != chunkSize) {
#line 293
        NW4R_WARNING("DvdSoundArchive::LoadHeader cannot read file.\n");
        return false;
    }

    mFileReader.SetInfoChunk(pBuffer, chunkSize);
    return true;
}

bool DvdSoundArchive::LoadLabelStringData(void* pBuffer, u32 size) {
#line 314
    NW4R_ASSERT(mOpen);

    u32 chunkSize = mFileReader.GetLabelStringChunkSize();
    s32 offset = mFileReader.GetLabelStringChunkOffset();

    if (size < chunkSize) {
#line 324
        NW4R_DB_ASSERT_WARN(size >= chunkSize, "DvdSoundArchive::LoadLabelStringData buffer size is too small.");
        return false;
    }

    s32 readSize = DVDReadPrio(&mFileInfo, pBuffer, chunkSize, offset, 2);
    if (readSize != chunkSize) {
#line 339
        NW4R_WARNING("DvdSoundArchive::LoadLabelStringData cannot read file.\n");
        return false;
    }

    mFileReader.SetStringChunk(pBuffer, chunkSize);
    return true;
}

DvdSoundArchive::DvdFileStream::DvdFileStream(s32 entrynum, u32 offset, u32 size)
    : ut::DvdLockedFileStream(entrynum), mOffset(offset), mSize(size) {
#line 364
    NW4R_ASSERT(mSize <= ut::DvdLockedFileStream::GetSize());
    ut::DvdLockedFileStream::Seek(mOffset, ut::FileStream::SEEK_ORIGIN_BEG);
}

DvdSoundArchive::DvdFileStream::DvdFileStream(const DVDFileInfo* pFileInfo, u32 offset, u32 size)
    : ut::DvdLockedFileStream(pFileInfo, false), mOffset(offset), mSize(size) {
#line 374
    NW4R_ASSERT(mSize <= ut::DvdLockedFileStream::GetSize());
    ut::DvdLockedFileStream::Seek(mOffset, ut::FileStream::SEEK_ORIGIN_BEG);
}

s32 DvdSoundArchive::DvdFileStream::Read(void* pDst, u32 size) {
#line 381
    NW4R_DB_ASSERT(((uintptr_t)pDst & 31) == 0, "NW4R:Alignment Error(%p)\nbuf must be aligned to 32 bytes boundary.", pDst);
    NW4R_DB_ASSERT((size & 31) == 0, "NW4R:Alignment Error(0x%x)\nlength must be aligned to 32 bytes boundary.", size);

    u32 fileOffset = ut::DvdLockedFileStream::Tell();
    if (fileOffset + size > mOffset + mSize) {
        size = ut::RoundUp(mOffset + mSize - fileOffset, 32);
    }

    return ut::DvdLockedFileStream::Read(pDst, size);
}

void DvdSoundArchive::DvdFileStream::Seek(s32 offset, u32 origin) {
    switch (origin) {
    case ut::FileStream::SEEK_ORIGIN_BEG:
        offset += mOffset;
        break;
    case ut::FileStream::SEEK_ORIGIN_CUR:
        offset += ut::DvdLockedFileStream::Tell();
        break;
    case ut::FileStream::SEEK_ORIGIN_END:
        offset = mOffset + mSize - offset;
        break;
    default:
#line 407
        NW4R_PANIC("Unsupported Seek origin");
        return;
    }

    if (offset < mOffset) {
        offset = mOffset;
    } else if (offset > mOffset + mSize) {
        offset = mOffset + mSize;
    }

    ut::DvdLockedFileStream::Seek(offset, ut::FileStream::SEEK_ORIGIN_BEG);
}

} // namespace snd
} // namespace nw4r
