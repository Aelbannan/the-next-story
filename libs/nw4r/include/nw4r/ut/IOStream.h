// NW4R ut stream hierarchy used by nw4r::snd::DvdSoundArchive::DvdFileStream.
// Member layout follows the retail IOStream/FileStream/DvdFileStream/
// DvdLockedFileStream objects (see snd_DvdSoundArchive.cpp in CO libs).
#pragma once
#ifndef NW4R_UT_IOSTREAM_H
#define NW4R_UT_IOSTREAM_H

#ifndef NW4R_SND_TYPES_DEFINED
#define NW4R_SND_TYPES_DEFINED
typedef unsigned long u32;
typedef signed long s32;
typedef unsigned short u16;
typedef signed short s16;
typedef unsigned char u8;
typedef signed char s8;
typedef float f32;
typedef double f64;
#endif

struct DVDFileInfo {
    u32 reserved[15];  // 0x3C bytes in the retail object
};

typedef void (*DVDCBCallback)(s32 result, DVDFileInfo* fileInfo);
#ifndef NULL
#define NULL 0
#endif

namespace nw4r {
namespace ut {
template <typename T>
inline void* RoundUp(T* pPtr, unsigned int alignment) {
    uintptr_t mask = alignment - 1;
    uintptr_t rounded = (reinterpret_cast<uintptr_t>(pPtr) + mask) & ~mask;
    return reinterpret_cast<void*>(rounded);
}

typedef void* SndBuffer;
typedef const void* SndConstBuffer;

class IOStream {
public:
    typedef void (*StreamCallback)(s32 result, IOStream* pStream,
                                   void* pCallbackArg);

    IOStream();
    virtual ~IOStream();

    virtual void Close() = 0;
    virtual s32 Read(void* pDst, u32 size) = 0;
    virtual bool ReadAsync(void* pDst, u32 size, StreamCallback pCallback,
                           void* pCallbackArg);
    virtual bool Write(const void* pSrc, u32 size);
    virtual bool WriteAsync(const void* pSrc, u32 size,
                            StreamCallback pCallback, void* pCallbackArg);
    virtual bool IsBusy() const;
    virtual bool CanAsync() const = 0;
    virtual bool CanRead() const = 0;
    virtual bool CanWrite() const = 0;
    virtual u32 GetOffsetAlign() const;
    virtual u32 GetSizeAlign() const;
    virtual u32 GetBufferAlign() const;

protected:
    bool mAvailable;              // at 0x4
    s32 mAsyncResult;             // at 0x8
    StreamCallback mCallback;     // at 0xC
    void* mArg;                   // at 0x10
};

class FileStream : public IOStream {
public:
    enum SeekOrigin {
        SEEK_ORIGIN_BEG,
        SEEK_ORIGIN_CUR,
        SEEK_ORIGIN_END
    };

    FileStream();
    virtual ~FileStream();

    virtual u32 GetSize() const = 0;
    virtual void Seek(s32 offset, u32 origin);
    virtual void Cancel();
    virtual bool CancelAsync(StreamCallback pCallback, void* pCallbackArg);
    virtual bool CanSeek() const = 0;
    virtual bool CanCancel() const = 0;
    virtual u32 Tell() const = 0;

protected:
    class FilePosition {
    public:
        FilePosition() : mFileSize(0), mPosition(0) {}

        u32 GetFileSize() const { return mFileSize; }
        void SetFileSize(u32 size) { mFileSize = size; }
        u32 Tell() const { return mPosition; }

        u32 Skip(s32 offset);
        u32 Append(s32 offset);
        void Seek(s32 offset, u32 origin);

    private:
        u32 mFileSize;  // at 0x0
        u32 mPosition;  // at 0x4
    };
};

class DvdFileStream : public FileStream {
public:
    explicit DvdFileStream(s32 entrynum);
    DvdFileStream(const DVDFileInfo* pInfo, bool close);
    virtual ~DvdFileStream();

    void SetPriority(s32 priority) { mPriority = priority; }

    virtual void Close();
    virtual s32 Read(void* pDst, u32 size);
    virtual bool ReadAsync(void* pDst, u32 size, StreamCallback pCallback,
                           void* pCallbackArg);
    virtual void Seek(s32 offset, u32 origin);
    virtual void Cancel();
    virtual bool CancelAsync(StreamCallback pCallback, void* pCallbackArg);
    virtual bool IsBusy() const { return mIsBusy; }
    virtual u32 Tell() const { return mFilePosition.Tell(); }
    virtual u32 GetSize() const { return mFilePosition.GetFileSize(); }
    virtual bool CanAsync() const { return true; }
    virtual bool CanSeek() const { return true; }
    virtual bool CanRead() const { return true; }
    virtual bool CanWrite() const { return false; }
    virtual bool CanCancel() const { return true; }
    virtual u32 GetOffsetAlign() const { return 4; }
    virtual u32 GetSizeAlign() const { return 32; }
    virtual u32 GetBufferAlign() const { return 32; }

private:
    struct DvdFileStreamInfo {
        DVDFileInfo dvdInfo;     // at 0x0
        DvdFileStream* stream;   // at 0x3C
    };

protected:
    FilePosition mFilePosition;        // at 0x14
    StreamCallback mCancelCallback;    // at 0x1C
    void* mCancelArg;                  // at 0x20
    volatile bool mIsCanceling;        // at 0x24
    DvdFileStreamInfo mFileInfo;       // at 0x28
    s32 mPriority;                     // at 0x68
    volatile bool mIsBusy;             // at 0x6C
    bool mCloseOnDestroyFlg;           // at 0x6D
    bool mCloseEnableFlg;              // at 0x6E
};

class DvdLockedFileStream : public DvdFileStream {
public:
    explicit DvdLockedFileStream(s32 entrynum);
    DvdLockedFileStream(const DVDFileInfo* pInfo, bool close);
    virtual ~DvdLockedFileStream();

    virtual s32 Read(void* pDst, u32 size);
    virtual bool ReadAsync(void* /*pDst*/, u32 /*size*/,
                           StreamCallback /*pCallback*/,
                           void* /*pCallbackArg*/) {
        return false;
    }
    virtual bool CanAsync() const { return false; }

private:
    bool mCancelFlag;  // at 0x6F
};

}  // namespace ut
}  // namespace nw4r

#endif  // NW4R_UT_IOSTREAM_H
