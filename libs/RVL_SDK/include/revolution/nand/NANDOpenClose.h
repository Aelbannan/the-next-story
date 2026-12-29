#ifndef RVL_SDK_NAND_OPEN_CLOSE_H
#define RVL_SDK_NAND_OPEN_CLOSE_H
#include <types.h>

#include <revolution/NAND/nand.h>
#ifdef __cplusplus
extern "C" {
#endif

s32 NANDOpen(const char* path, NANDFileInfo* info, u8 mode);
s32 NANDPrivateOpen(const char* path, NANDFileInfo* info, u8 mode);
s32 NANDOpenAsync(const char* path, NANDFileInfo* info, u8 mode,
                  NANDAsyncCallback callback, NANDCommandBlock* block);
s32 NANDPrivateOpenAsync(const char* path, NANDFileInfo* info, u8 mode,
                         NANDAsyncCallback callback, NANDCommandBlock* block);

s32 NANDClose(NANDFileInfo* info);
s32 NANDCloseAsync(NANDFileInfo* info, NANDAsyncCallback callback,
                   NANDCommandBlock* block);

// Writes go to a copy in /tmp/sys until the file is closed. The size of the
// buffer is a multiple of 16 KiB.
s32 NANDSimpleSafeOpen(const char* path, NANDFileInfo* info, u8 access,
                       void* buffer, u32 bufferSize);
s32 NANDSimpleSafeClose(NANDFileInfo* info);
s32 NANDSimpleSafeOpenAsync(const char* path, NANDFileInfo* info, u8 access,
                            void* buffer, u32 bufferSize,
                            NANDAsyncCallback callback,
                            NANDCommandBlock* block);
s32 NANDSimpleSafeCloseAsync(NANDFileInfo* info, NANDAsyncCallback callback,
                             NANDCommandBlock* block);
// Closes the file and drops the changes
s32 NANDSimpleSafeCancelAsync(NANDFileInfo* info, NANDAsyncCallback callback,
                              NANDCommandBlock* block);

#ifdef __cplusplus
}
#endif
#endif
