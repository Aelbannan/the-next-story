// nw4r::snd::DvdSoundArchive (retail snd_DvdSoundArchive.h/cpp).
#pragma once
#ifndef NW4R_SND_DVD_SOUND_ARCHIVE_H
#define NW4R_SND_DVD_SOUND_ARCHIVE_H

#include "nw4r/snd/SoundArchive.h"

namespace nw4r {
namespace snd {

class DvdSoundArchive : public SoundArchive {
public:
    class DvdFileStream : public ut::DvdLockedFileStream {
    public:
        explicit DvdFileStream(s32 entrynum)
            : ut::DvdLockedFileStream(entrynum) {}
        DvdFileStream(const DVDFileInfo* pInfo, bool close)
            : ut::DvdLockedFileStream(pInfo, close) {}

        virtual s32 Read(void* pDst, u32 size);
        virtual void Seek(s32 offset, u32 origin);

        u32 mOffset;  // at 0x70
        u32 mSize;    // at 0x74
    };

    DvdSoundArchive();
    virtual ~DvdSoundArchive();

    virtual const void* detail_GetFileAddress(u32 id) const;
    virtual const void* detail_GetWaveDataFileAddress(u32 id) const;
    virtual int detail_GetRequiredStreamBufferSize() const;
    virtual ut::FileStream* OpenStream(void* pBuffer, int size, u32 offset,
                                       u32 length) const;
    virtual ut::FileStream* OpenExtStream(void* pBuffer, int size,
                                          const char* pExtPath, u32 offset,
                                          u32 length) const;

    bool Open(s32 entrynum);
    bool Open(const char* pPath);

    void Close();

    bool LoadHeader(void* pBuffer, u32 size);
    bool LoadLabelStringData(void* pBuffer, u32 size);

    u32 GetHeaderSize() const { return mFileReader.GetInfoChunkSize(); }
    u32 GetLabelStringDataSize() const {
        return mFileReader.GetLabelStringChunkSize();
    }

private:
    bool LoadFileHeader();

private:
    detail::SoundArchiveFileReader mFileReader;  // at 0x108
    DVDFileInfo mFileInfo;                       // at 0x14C
    bool mOpen;                                  // at 0x188
};

}  // namespace snd
}  // namespace nw4r

#endif  // NW4R_SND_DVD_SOUND_ARCHIVE_H
