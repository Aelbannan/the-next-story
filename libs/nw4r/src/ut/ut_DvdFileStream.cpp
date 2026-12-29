// Ported From https://github.com/kiwi515/ogws/blob/master/src/nw4r/ut/ut_DvdFileStream.cpp

#include "nw4r/ut.h"

namespace nw4r {
namespace ut {

NW4R_UT_RTTI_DEF_DERIVED(DvdFileStream, FileStream);

void DvdFileStream::DvdAsyncCallback_(s32 result, DVDFileInfo *info) {
    DvdFileStream *self = reinterpret_cast<DvdFileStreamInfo *>(info)->stream;

    self->mIsBusy = false;
    self->mAsyncResult = result;

    if (self->mCallback != NULL) {
        self->mCallback(result, self, self->mArg);
    }
}

void DvdFileStream::DvdCBAsyncCallback_(s32 result, DVDCommandBlock *block) {
    DvdFileStream *self = reinterpret_cast<DvdFileStreamInfo *>(block)->stream;

    self->mIsCanceling = false;

    if (self->mCancelCallback != NULL) {
        self->mCancelCallback(result, self, self->mCancelArg);
    }
}

void DvdFileStream::Initialize_() {
    mCloseOnDestroyFlg = false;
    mCloseEnableFlg = false;
    mAvailable = false;
    mPriority = DVD_PRIO_MEDIUM;
    mIsBusy = false;
    mCallback = NULL;
    mArg = NULL;
    mAsyncResult = DVD_RESULT_GOOD;
    mCancelCallback = NULL;
    mIsCanceling = false;
    mCancelArg = NULL;
    mFileInfo.stream = this;
}

DvdFileStream::DvdFileStream(s32 entrynum) {
    Initialize_();
    Open(entrynum);
}

DvdFileStream::DvdFileStream(const DVDFileInfo *info, bool close) {
    Initialize_();
    Open(info, close);
}

DvdFileStream::~DvdFileStream() {
    if (mCloseOnDestroyFlg) {
        Close();
    }
}

bool DvdFileStream::Open(s32 entrynum) {
    if (mCloseOnDestroyFlg) {
        Close();
    }

    if (DVDFastOpen(entrynum, &mFileInfo.dvdInfo)) {
        mFilePosition.SetFileSize(mFileInfo.dvdInfo.length);
        mFilePosition.Seek(0, SEEK_ORIGIN_BEG);

        mCloseOnDestroyFlg = true;
        mCloseEnableFlg = true;
        mAvailable = true;

        return true;
    }

    return false;
}

bool DvdFileStream::Open(const DVDFileInfo *info, bool close) {
    if (mCloseOnDestroyFlg) {
        Close();
    }

    mFileInfo.dvdInfo = *info;
    mFilePosition.SetFileSize(mFileInfo.dvdInfo.length);
    mFilePosition.Seek(0, SEEK_ORIGIN_BEG);

    mCloseOnDestroyFlg = false;
    mCloseEnableFlg = close;
    mAvailable = true;

    return true;
}

void DvdFileStream::Close() {
    if (mCloseEnableFlg && mAvailable) {
        DVDClose(&mFileInfo.dvdInfo);
        mAvailable = false;
    }
}

s32 DvdFileStream::Read(void *dst, u32 size) {
    size = AdjustReadLength_(size);

    s32 result = DVDReadPrio(&mFileInfo.dvdInfo, dst, size, mFilePosition.Tell(), mPriority);

    if (result > 0) {
        mFilePosition.Skip(result);
    }

    return result;
}

bool DvdFileStream::ReadAsync(void *dst, u32 size, StreamCallback callback, void *arg) {
    size = AdjustReadLength_(size);

    bool success = DvdFileStream::PeekAsync(dst, size, callback, arg);

    if (success) {
        mFilePosition.Skip(size);
    } else {
        mIsBusy = false;
    }

    return success;
}

s32 DvdFileStream::Peek(void *dst, u32 size) {
    size = AdjustReadLength_(size);

    return DVDReadPrio(&mFileInfo.dvdInfo, dst, size, mFilePosition.Tell(), mPriority);
}

bool DvdFileStream::PeekAsync(void *dst, u32 size, StreamCallback callback, void *arg) {
    mCallback = callback;
    mArg = arg;
    mIsBusy = true;

    size = AdjustReadLength_(size);

    return DVDReadAsyncPrio(&mFileInfo.dvdInfo, dst, size, mFilePosition.Tell(), DvdAsyncCallback_, mPriority);
}

void DvdFileStream::Seek(s32 offset, u32 origin) {
    mFilePosition.Seek(offset, origin);
}

void DvdFileStream::Cancel() {
    DVDCancel(&mFileInfo.dvdInfo.cb);
}

bool DvdFileStream::CancelAsync(StreamCallback callback, void *arg) {
    mCancelCallback = callback;
    mCancelArg = arg;

    BOOL success = DVDCancelAsync(&mFileInfo.dvdInfo.cb, DvdCBAsyncCallback_);

    if (success) {
        mIsCanceling = true;
    }

    return success;
}

u32 DvdFileStream::AdjustReadLength_(u32 len) {
    u32 fileOffset = mFilePosition.Tell();
    u32 fileSize = mFilePosition.GetFileSize();

    u32 alignSize = RoundUp(fileSize, 32);
    u32 alignPos = RoundUp(fileOffset + len, 32);

    if (alignPos > alignSize) {
        len = RoundUp(fileSize - fileOffset, 32);
    }

    return len;
}

} // namespace ut
} // namespace nw4r
