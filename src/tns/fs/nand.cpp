// NAND: the console's internal storage, kept in a host directory (TNS_SAVE_DIR).
//
// The game sees the console's paths ("/title/.../data/name", "/tmp/name"); the host
// directory holds the same tree. "Async" calls do their work at once and invoke the
// callback before they return. On the console the outcome goes to the callback alone, some time
// later. Here an error is also returned: atn::NandManager stores the returned value after the
// callback has run, which would hide the error otherwise. DWC only looks at the callback.

// First, as the SDK headers include it (and with it C++ headers) inside extern "C".
#include <types.h>

#include <revolution/NAND.h>
#include <revolution/OS.h>

#include "host_files.hpp"

#include <tns/memory_writes.hpp>

#include <algorithm>
#include <cerrno>
#include <mutex>
#include <string.h>

using namespace tns;

namespace {

const u32 BLOCK_SIZE = 0x4000;

// The title's data directory; the last number is the game ID in ASCII ("SLSE").
#define HOME_DIR "/title/00010000/534c5345/data"
const u32 TITLE_ID = 0x534C5345;
const u16 GROUP_ID = 0x584A; // the maker, "XJ"

// Files opened with NANDSimpleSafeOpen for writing are changed in a copy here.
#define SAFE_DIR "/tmp/sys"

// NANDFileInfo::mark
enum {
    MARK_OPEN = 1,
    MARK_CLOSED,
    MARK_SIMPLE_SAFE_OPEN = 5,
    MARK_SIMPLE_SAFE_CLOSED,
};

struct OpenFile {
    FilePtr file;
    HostString path;
    u8 access;
};

struct State {
    HostString root;
    HostString currentDir = HOME_DIR; // where NANDInit leaves it
    HostVector<OpenFile> files;       // indexed by NANDFileInfo::fd

    State() : root(getRootDir("TNS_SAVE_DIR", "./saves/nand")) {
        // Only a directory that has held our saves before may be cleaned: a wrong
        // TNS_SAVE_DIR must not cost the player files that are not ours.
        if (isFolder(toHost(HOME_DIR))) {
            clearTmp();
        }

        // The console's system creates these.
        for (const char* dir : {HOME_DIR, SAFE_DIR, "/shared2"}) {
            const HostString host = toHost(dir);
            const int error = createFolders(host);
            if (error != 0) {
                OSReport("NAND: cannot create '%s': %s\n", host.c_str(), strerror(error));
            }
        }
    }

    // The console empties "/tmp" when it starts. A file left there by a run that was killed
    // makes the game's next NANDCreate of it fail, and with it all saving.
    void clearTmp() const {
        const HostString tmp = toHost("/tmp");
        // The system's own /tmp, or a link to somewhere else, is not the save directory's.
        if (isFileSystemRoot(root) || getFileInfo(tmp, false).type != FileType::Folder) {
            return;
        }

        HostVector<HostString> names;
        listFolder(tmp, names);
        for (const HostString& name : names) {
            // The game only makes plain files here; anything else stays.
            const HostString file = tmp + "/" + name;
            if (getFileInfo(file, false).type != FileType::File) {
                continue;
            }
            const int error = removePath(file);
            if (error != 0) {
                OSReport("NAND: cannot delete '%s': %s\n", file.c_str(), strerror(error));
            }
        }
    }

    HostString toHost(const HostString& path) const { return path == "/" ? root : root + path; }

    bool isInUse(const HostString& path) const {
        const HostString prefix = path + "/";
        return std::any_of(files.begin(), files.end(), [&](const OpenFile& f) {
            return f.file != nullptr &&
                   (f.path == path || f.path.compare(0, prefix.size(), prefix) == 0);
        });
    }

    OpenFile* find(const NANDFileInfo* info) {
        if (info->fd < 0 || static_cast<size_t>(info->fd) >= files.size() ||
            files[info->fd].file == nullptr) {
            return nullptr;
        }
        return &files[info->fd];
    }
};

// Never held during a callback: those may issue the next request.
std::mutex sMutex;

State& getState() {
    static NeverDestroyed<State> sState;
    return sState.get();
}

// From an errno value
s32 toResult(int error) {
    switch (error) {
    case 0: return NAND_RESULT_OK;
    case ENOENT:
    case ENOTDIR: return NAND_RESULT_NOEXISTS;
    case EEXIST: return NAND_RESULT_EXISTS;
    case ENOTEMPTY: return NAND_RESULT_NOTEMPTY;
    case ENOSPC: return NAND_RESULT_MAXBLOCKS;
    case EACCES:
    case EPERM:
    case EROFS: return NAND_RESULT_ACCESS;
    default: return NAND_RESULT_UNKNOWN;
    }
}

// Makes a path absolute and removes ".", ".." and extra slashes; ".." stops at the root.
// Fails for paths that the console rejects before it issues a request.
// So does an empty path, which must not stand for the current directory: NANDDelete takes
// directories. Only the "Private" functions may use "/shared2".
s32 resolve(const State& state, const char* path, HostString& out, bool isPrivate = false) {
    if (path == nullptr || path[0] == '\0') {
        return NAND_RESULT_INVALID;
    }

    HostString full = path[0] == '/' ? HostString(path) : state.currentDir + "/" + path;
    // These would mean something else to a Windows host.
    if (full.find_first_of("\\:") != HostString::npos) {
        return NAND_RESULT_INVALID;
    }

    out.clear();
    for (size_t pos = 0; pos < full.size();) {
        const size_t end = std::min(full.find('/', pos), full.size());
        const HostString part = full.substr(pos, end - pos);
        pos = end + 1;
        if (part == "..") {
            out.erase(out.empty() ? 0 : out.rfind('/'));
        } else if (!part.empty() && part != ".") {
            out += "/" + part;
        }
    }
    if (out.empty()) {
        out = "/";
    }

    // The caller's buffers have this size.
    if (out.size() >= FS_MAX_PATH) {
        return NAND_RESULT_INVALID;
    }
    if (!isPrivate && out.compare(0, 8, "/shared2") == 0) {
        return NAND_RESULT_ACCESS;
    }
    return NAND_RESULT_OK;
}

HostString getParent(const HostString& path) {
    const size_t slash = path.rfind('/');
    return slash == 0 ? "/" : path.substr(0, slash);
}

s32 finish(s32 result, NANDAsyncCallback callback, NANDCommandBlock* block) {
    block->callback = callback;
    if (callback != nullptr) {
        callback(result, block);
    }
    return result < 0 ? result : static_cast<s32>(NAND_RESULT_OK);
}

// The same without a callback.
template <typename Work>
s32 runOnPath(const char* path, bool isPrivate, Work work) {
    std::lock_guard<std::mutex> lock(sMutex);
    State& state = getState();
    HostString absPath;
    const s32 result = resolve(state, path, absPath, isPrivate);
    return result != NAND_RESULT_OK ? result : work(state, absPath);
}

// Resolves the path, does the work under the lock, then reports through the callback.
template <typename Work>
s32 runOnPath(const char* path, bool isPrivate, NANDAsyncCallback callback,
              NANDCommandBlock* block, Work work) {
    s32 result;
    {
        std::lock_guard<std::mutex> lock(sMutex);
        State& state = getState();
        HostString absPath;
        result = resolve(state, path, absPath, isPrivate);
        if (result == NAND_RESULT_OK) {
            result = work(state, absPath);
        }
    }
    return finish(result, callback, block);
}

s32 openFile(State& state, const HostString& path, NANDFileInfo* info, u8 mode) {
    if (mode < NAND_ACCESS_READ || mode > NAND_ACCESS_RW) {
        return NAND_RESULT_INVALID;
    }

    const HostString host = state.toHost(path);
    const FileType type = getFileInfo(host).type;
    if (type == FileType::None) {
        return NAND_RESULT_NOEXISTS;
    }
    if (type != FileType::File) {
        return NAND_RESULT_INVALID;
    }

    // Neither mode creates or empties the file.
    FilePtr file = openHostFile(host, (mode & NAND_ACCESS_WRITE) != 0 ? "r+b" : "rb");
    if (file == nullptr) {
        return NAND_RESULT_ACCESS;
    }

    auto slot = std::find_if(state.files.begin(), state.files.end(),
                             [](const OpenFile& f) { return f.file == nullptr; });
    if (slot == state.files.end()) {
        slot = state.files.emplace(slot);
    }
    slot->file = std::move(file);
    slot->path = path;
    slot->access = mode;

    info->fd = static_cast<s32>(slot - state.files.begin());
    info->access = mode;
    info->stage = 2;
    info->mark = MARK_OPEN;
    return NAND_RESULT_OK;
}

s32 closeFile(NANDFileInfo* info) {
    std::lock_guard<std::mutex> lock(sMutex);
    OpenFile* open = getState().find(info);
    if (open == nullptr) {
        return NAND_RESULT_INVALID;
    }
    info->stage = 7;
    info->mark = MARK_CLOSED;
    return std::fclose(open->file.release()) == 0 ? NAND_RESULT_OK : NAND_RESULT_UNKNOWN;
}

s32 getLength(std::FILE* file) {
    const long pos = std::ftell(file);
    if (pos < 0 || std::fseek(file, 0, SEEK_END) != 0) {
        return NAND_RESULT_UNKNOWN;
    }
    const long length = std::ftell(file);
    if (length < 0 || std::fseek(file, pos, SEEK_SET) != 0) {
        return NAND_RESULT_UNKNOWN;
    }
    return static_cast<s32>(length);
}

s32 readLength(const NANDFileInfo* info, u32* out) {
    std::lock_guard<std::mutex> lock(sMutex);
    OpenFile* open = getState().find(info);
    if (open == nullptr) {
        return NAND_RESULT_INVALID;
    }
    const s32 length = getLength(open->file.get());
    if (length < 0) {
        return length;
    }
    if (out != nullptr) {
        *out = static_cast<u32>(length);
    }
    return NAND_RESULT_OK;
}

s32 readFile(const NANDFileInfo* info, void* buf, u32 len) {
    std::lock_guard<std::mutex> lock(sMutex);
    OpenFile* open = getState().find(info);
    if (open == nullptr) {
        return NAND_RESULT_INVALID;
    }
    if (!(open->access & NAND_ACCESS_READ)) {
        return NAND_RESULT_ACCESS;
    }

    std::FILE* file = open->file.get();
    // C requires a seek when a stream turns from writing to reading.
    std::fseek(file, 0, SEEK_CUR);
    std::clearerr(file);
    const size_t count = std::fread(buf, 1, len, file);
    tns::noteMemoryWrite(buf, count);
    return std::ferror(file) ? NAND_RESULT_UNKNOWN : static_cast<s32>(count);
}

s32 writeFile(const NANDFileInfo* info, const void* buf, u32 len) {
    std::lock_guard<std::mutex> lock(sMutex);
    OpenFile* open = getState().find(info);
    if (open == nullptr) {
        return NAND_RESULT_INVALID;
    }
    if (!(open->access & NAND_ACCESS_WRITE)) {
        return NAND_RESULT_ACCESS;
    }

    std::FILE* file = open->file.get();
    std::fseek(file, 0, SEEK_CUR);
    // Flush at once, so that a full disk fails this call and not a later one.
    if (std::fwrite(buf, 1, len, file) != len || std::fflush(file) != 0) {
        return toResult(errno) == NAND_RESULT_MAXBLOCKS
                   ? NAND_RESULT_MAXBLOCKS
                   : NAND_RESULT_UNKNOWN;
    }
    return static_cast<s32>(len);
}

s32 seekFile(const NANDFileInfo* info, s32 offset, NANDSeekMode whence) {
    std::lock_guard<std::mutex> lock(sMutex);
    OpenFile* open = getState().find(info);
    if (open == nullptr) {
        return NAND_RESULT_INVALID;
    }

    std::FILE* file = open->file.get();
    const s32 length = getLength(file);
    if (length < 0) {
        return length;
    }

    s64 pos = offset;
    switch (whence) {
    case NAND_SEEK_BEG: break;
    case NAND_SEEK_CUR: pos += std::ftell(file); break;
    case NAND_SEEK_END: pos += length; break;
    default: return NAND_RESULT_INVALID;
    }
    // Unlike the host, the console does not seek past the end.
    if (pos < 0 || pos > length) {
        return NAND_RESULT_INVALID;
    }
    return std::fseek(file, static_cast<long>(pos), SEEK_SET) == 0 ? static_cast<s32>(pos)
                                                                 : NAND_RESULT_UNKNOWN;
}

// Adds up the blocks and the entries of a directory, itself included.
void addUsage(const HostString& dir, u32& blocks, u32& inodes) {
    if (!isFolder(dir)) {
        return;
    }
    inodes++;
    HostVector<HostString> names;
    listFolder(dir, names);
    for (const HostString& name : names) {
        const HostString path = dir + "/" + name;
        const FileInfo info = getFileInfo(path, false);
        if (info.type == FileType::Folder) {
            addUsage(path, blocks, inodes);
            continue;
        }
        inodes++;
        if (info.type == FileType::File) {
            blocks += static_cast<u32>((info.size + BLOCK_SIZE - 1) / BLOCK_SIZE);
        }
    }
}

s32 createFile(State& state, const HostString& path, u8 perm) {
    if (!(perm & NAND_PERM_RUSR)) {
        return NAND_RESULT_INVALID;
    }
    const HostString host = state.toHost(path);
    if (getFileInfo(host).type != FileType::None) {
        return NAND_RESULT_EXISTS;
    }
    if (!isFolder(state.toHost(getParent(path)))) {
        return NAND_RESULT_NOEXISTS;
    }
    return openHostFile(host, "wb") != nullptr ? NAND_RESULT_OK : NAND_RESULT_ACCESS;
}

s32 createDir(State& state, const HostString& path, u8 perm) {
    if (!(perm & NAND_PERM_RUSR)) {
        return NAND_RESULT_INVALID;
    }
    return toResult(createFolder(state.toHost(path)));
}

// Whether the path is the title's data directory or one above it. Those belong to the console's
// system, so a title can neither delete nor move them.
bool isSystemDir(const HostString& path) {
    return path == "/" || (HostString(HOME_DIR) + "/").compare(0, path.size() + 1, path + "/") == 0;
}

// Deletes a file, or a directory with everything in it.
s32 deletePath(State& state, const HostString& path) {
    if (isSystemDir(path)) {
        return NAND_RESULT_ACCESS;
    }
    if (state.isInUse(path)) {
        return NAND_RESULT_OPENFD;
    }
    return toResult(removeAll(state.toHost(path)));
}

s32 changeDir(State& state, const HostString& path) {
    const FileType type = getFileInfo(state.toHost(path)).type;
    if (type == FileType::None) {
        return NAND_RESULT_NOEXISTS;
    }
    if (type != FileType::Folder) {
        return NAND_RESULT_INVALID;
    }
    state.currentDir = path;
    return NAND_RESULT_OK;
}

s32 getType(State& state, const HostString& path, u8* out) {
    const FileType type = getFileInfo(state.toHost(path)).type;
    if (type == FileType::None) {
        return NAND_RESULT_NOEXISTS;
    }
    *out = type == FileType::Folder ? NAND_FILE_TYPE_DIR : NAND_FILE_TYPE_FILE;
    return NAND_RESULT_OK;
}

// ---- Safe files: a crash or a full disk during the write leaves the old file as it was ----

s32 safeOpen(State& state, const HostString& path, NANDFileInfo* info, u8 access,
             u32 bufferSize) {
    if (bufferSize % BLOCK_SIZE != 0) {
        return NAND_RESULT_INVALID;
    }
    if (access == NAND_ACCESS_READ) {
        const s32 result = openFile(state, path, info, access);
        if (result == NAND_RESULT_OK) {
            info->mark = MARK_SIMPLE_SAFE_OPEN;
        }
        return result;
    }
    if (access != NAND_ACCESS_WRITE && access != NAND_ACCESS_RW) {
        return NAND_RESULT_INVALID;
    }

    const HostString temp = SAFE_DIR + path.substr(path.rfind('/'));
    if (temp.size() >= FS_MAX_PATH) {
        return NAND_RESULT_INVALID;
    }
    const HostString host = state.toHost(path);
    const FileType type = getFileInfo(host).type;
    if (type == FileType::None) {
        return NAND_RESULT_NOEXISTS;
    }
    if (type != FileType::File) {
        return NAND_RESULT_INVALID;
    }
    if (state.isInUse(temp)) {
        return NAND_RESULT_EXISTS;
    }
    // A run that was killed may have left one.
    const HostString hostTemp = state.toHost(temp);
    s32 result = toResult(copyFile(host, hostTemp));
    if (result == NAND_RESULT_OK) {
        result = openFile(state, temp, info, access);
    }
    if (result != NAND_RESULT_OK) {
        removePath(hostTemp);
        return result;
    }
    strcpy(info->openPath, path.c_str());
    strcpy(info->tempPath, temp.c_str());
    info->stage = 5;
    info->mark = MARK_SIMPLE_SAFE_OPEN;
    return NAND_RESULT_OK;
}

// Puts the changed copy in the place of the file.
s32 safeClose(NANDFileInfo* info) {
    if (info->mark != MARK_SIMPLE_SAFE_OPEN) {
        return NAND_RESULT_INVALID;
    }
    const s32 closed = closeFile(info);
    std::lock_guard<std::mutex> lock(sMutex);
    State& state = getState();
    s32 result = closed;
    if (info->access != NAND_ACCESS_READ) {
        const HostString temp = state.toHost(info->tempPath);
        if (result == NAND_RESULT_OK && state.isInUse(info->openPath)) {
            result = NAND_RESULT_OPENFD;
        }
        if (result == NAND_RESULT_OK) {
            result = toResult(renamePath(temp, state.toHost(info->openPath)));
        }
        if (result != NAND_RESULT_OK) {
            removePath(temp);
        }
    }
    info->mark = MARK_SIMPLE_SAFE_CLOSED;
    return result;
}

// Closes the file and drops the copy. The game also calls this for files that it opened in the
// normal way or that did not open, and waits for the callback: that is no error.
s32 safeCancel(NANDFileInfo* info) {
    if (info->mark == MARK_OPEN) {
        closeFile(info);
    } else if (info->mark == MARK_SIMPLE_SAFE_OPEN) {
        closeFile(info);
        if (info->access != NAND_ACCESS_READ) {
            std::lock_guard<std::mutex> lock(sMutex);
            removePath(getState().toHost(info->tempPath));
        }
        info->mark = MARK_SIMPLE_SAFE_CLOSED;
    }
    return NAND_RESULT_OK;
}

// The console's fonts have no characters beyond 16 bits.
void copyBannerText(u16* dst, const wchar_t* text) {
    dst[0] = ' '; // stands for an empty text
    for (int i = 0; i < NAND_BANNER_TITLE_MAX && text[i] != L'\0'; i++) {
        dst[i] = static_cast<u16>(text[i]);
    }
}

BOOL sAutoErrorMessaging = FALSE;

} // namespace

extern "C" {

// The first NAND call does the same, for a game that never calls this.
s32 NANDInit(void) {
    std::lock_guard<std::mutex> lock(sMutex);
    getState();
    return NAND_RESULT_OK;
}

// ---- Open and close ----

s32 NANDOpen(const char* path, NANDFileInfo* info, u8 mode) {
    return runOnPath(path, false, [&](State& state, const HostString& absPath) {
        return openFile(state, absPath, info, mode);
    });
}

s32 NANDOpenAsync(const char* path, NANDFileInfo* info, u8 mode, NANDAsyncCallback callback,
                  NANDCommandBlock* block) {
    block->info = info;
    return runOnPath(path, false, callback, block, [&](State& state, const HostString& absPath) {
        return openFile(state, absPath, info, mode);
    });
}

s32 NANDPrivateOpenAsync(const char* path, NANDFileInfo* info, u8 mode, NANDAsyncCallback callback,
                         NANDCommandBlock* block) {
    block->info = info;
    return runOnPath(path, true, callback, block, [&](State& state, const HostString& absPath) {
        return openFile(state, absPath, info, mode);
    });
}

s32 NANDClose(NANDFileInfo* info) {
    return info->mark == MARK_OPEN ? closeFile(info) : static_cast<s32>(NAND_RESULT_INVALID);
}

s32 NANDCloseAsync(NANDFileInfo* info, NANDAsyncCallback callback, NANDCommandBlock* block) {
    block->info = info;
    return finish(NANDClose(info), callback, block);
}

// The buffer is for copying the file, which the host does by itself.
s32 NANDSimpleSafeOpen(const char* path, NANDFileInfo* info, u8 access, void*, u32 bufferSize) {
    return runOnPath(path, false, [&](State& state, const HostString& absPath) {
        return safeOpen(state, absPath, info, access, bufferSize);
    });
}

s32 NANDSimpleSafeOpenAsync(const char* path, NANDFileInfo* info, u8 access, void*, u32 bufferSize,
                            NANDAsyncCallback callback, NANDCommandBlock* block) {
    block->info = info;
    return runOnPath(path, false, callback, block, [&](State& state, const HostString& absPath) {
        return safeOpen(state, absPath, info, access, bufferSize);
    });
}

s32 NANDSimpleSafeClose(NANDFileInfo* info) { return safeClose(info); }

s32 NANDSimpleSafeCloseAsync(NANDFileInfo* info, NANDAsyncCallback callback,
                             NANDCommandBlock* block) {
    block->info = info;
    return finish(safeClose(info), callback, block);
}

s32 NANDSimpleSafeCancelAsync(NANDFileInfo* info, NANDAsyncCallback callback,
                              NANDCommandBlock* block) {
    block->info = info;
    return finish(safeCancel(info), callback, block);
}

// ---- Read and write ----

s32 NANDRead(NANDFileInfo* info, void* buf, u32 len) { return readFile(info, buf, len); }

// The callback gets the number of bytes. If that is less than asked for, the returned value is
// the error that atn::NandManager makes of it, see the top of this file.
s32 NANDReadAsync(NANDFileInfo* info, void* buf, u32 len, NANDAsyncCallback callback,
                  NANDCommandBlock* block) {
    const s32 count = readFile(info, buf, len);
    const s32 result = finish(count, callback, block);
    return count >= 0 && static_cast<u32>(count) < len ? static_cast<s32>(NAND_RESULT_ECC_CRIT)
                                                       : result;
}

s32 NANDWrite(NANDFileInfo* info, const void* buf, u32 len) { return writeFile(info, buf, len); }

s32 NANDWriteAsync(NANDFileInfo* info, const void* buf, u32 len, NANDAsyncCallback callback,
                   NANDCommandBlock* block) {
    return finish(writeFile(info, buf, len), callback, block);
}

s32 NANDSeek(NANDFileInfo* info, s32 offset, NANDSeekMode whence) {
    return seekFile(info, offset, whence);
}

s32 NANDSeekAsync(NANDFileInfo* info, s32 offset, NANDSeekMode whence, NANDAsyncCallback callback,
                  NANDCommandBlock* block) {
    return finish(seekFile(info, offset, whence), callback, block);
}

s32 NANDGetLength(NANDFileInfo* info, u32* length) { return readLength(info, length); }

// ---- Files and directories ----

s32 NANDCreate(const char* path, u8 perm, u8) {
    return runOnPath(path, false, [&](State& state, const HostString& absPath) {
        return createFile(state, absPath, perm);
    });
}

s32 NANDCreateAsync(const char* path, u8 perm, u8, NANDAsyncCallback callback,
                    NANDCommandBlock* block) {
    return runOnPath(path, false, callback, block, [&](State& state, const HostString& absPath) {
        return createFile(state, absPath, perm);
    });
}

s32 NANDPrivateCreateAsync(const char* path, u8 perm, u8, NANDAsyncCallback callback,
                           NANDCommandBlock* block) {
    return runOnPath(path, true, callback, block, [&](State& state, const HostString& absPath) {
        return createFile(state, absPath, perm);
    });
}

s32 NANDCreateDir(const char* path, u8 perm, u8) {
    return runOnPath(path, false, [&](State& state, const HostString& absPath) {
        return createDir(state, absPath, perm);
    });
}

s32 NANDCreateDirAsync(const char* path, u8 perm, u8, NANDAsyncCallback callback,
                       NANDCommandBlock* block) {
    return runOnPath(path, false, callback, block, [&](State& state, const HostString& absPath) {
        return createDir(state, absPath, perm);
    });
}

s32 NANDDeleteAsync(const char* path, NANDAsyncCallback callback, NANDCommandBlock* block) {
    return runOnPath(path, false, callback, block, deletePath);
}

s32 NANDPrivateDeleteAsync(const char* path, NANDAsyncCallback callback, NANDCommandBlock* block) {
    return runOnPath(path, true, callback, block, deletePath);
}

// Moves into the directory `to`, under the same name, over any file already there.
s32 NANDMoveAsync(const char* from, const char* to, NANDAsyncCallback callback,
                  NANDCommandBlock* block) {
    return runOnPath(from, false, callback, block,
                     [to](State& state, const HostString& absFrom) -> s32 {
        HostString absTo;
        const s32 result = resolve(state, to, absTo);
        if (result != NAND_RESULT_OK) {
            return result;
        }
        if (isSystemDir(absFrom)) {
            return NAND_RESULT_ACCESS;
        }

        const HostString target =
            (absTo == "/" ? HostString() : absTo) + absFrom.substr(absFrom.rfind('/'));
        if (state.isInUse(absFrom) || state.isInUse(target)) {
            return NAND_RESULT_OPENFD;
        }
        return toResult(renamePath(state.toHost(absFrom), state.toHost(target)));
    });
}

s32 NANDGetType(const char* path, u8* type) {
    return runOnPath(path, false, [type](State& state, const HostString& absPath) {
        return getType(state, absPath, type);
    });
}

// Everything belongs to the title.
s32 NANDGetStatus(const char* path, NANDStatus* status) {
    return runOnPath(path, false, [status](State& state, const HostString& absPath) {
        u8 type;
        const s32 result = getType(state, absPath, &type);
        if (result == NAND_RESULT_OK) {
            status->ownerId = TITLE_ID;
            status->groupId = GROUP_ID;
            status->attr = 0;
            status->perm = NAND_PERM_RWALL;
        }
        return result;
    });
}

// An empty path changes nothing: atn::NandManager::WriteFile passes one for a file that is not in
// a directory of its own.
s32 NANDChangeDir(const char* path) {
    if (path != nullptr && path[0] == '\0') {
        return NAND_RESULT_OK;
    }
    return runOnPath(path, false, changeDir);
}

s32 NANDGetHomeDir(char* out) {
    strcpy(out, HOME_DIR);
    return NAND_RESULT_OK;
}

s32 NANDGetCurrentDir(char* out) {
    std::lock_guard<std::mutex> lock(sMutex);
    strcpy(out, getState().currentDir.c_str());
    return NAND_RESULT_OK;
}

// Applies the console's limits, on the title's own data and on all user data.
s32 NANDCheckAsync(u32 neededBlocks, u32 neededFiles, u32* answer, NANDAsyncCallback callback,
                   NANDCommandBlock* block) {
    u32 homeBlocks = 0;
    u32 homeInodes = 0;
    u32 userBlocks = 0;
    u32 userInodes = 0;
    {
        std::lock_guard<std::mutex> lock(sMutex);
        const State& state = getState();
        addUsage(state.toHost(HOME_DIR), homeBlocks, homeInodes);
        for (const char* dir :
             {"/meta", "/ticket", "/title/00010000", "/title/00010001", "/title/00010003",
              "/title/00010004", "/title/00010005", "/title/00010006", "/title/00010007",
              "/shared2/title"}) {
            addUsage(state.toHost(dir), userBlocks, userInodes);
        }
    }

    *answer = 0;
    if (homeBlocks + neededBlocks > 0x400) *answer |= NAND_CHECK_TOO_MANY_APP_BLOCKS;
    if (homeInodes + neededFiles > 0x21) *answer |= NAND_CHECK_TOO_MANY_APP_FILES;
    if (userBlocks + neededBlocks > 0x4400) *answer |= NAND_CHECK_TOO_MANY_USER_BLOCKS;
    if (userInodes + neededFiles > 0xFA0) *answer |= NAND_CHECK_TOO_MANY_USER_FILES;
    return finish(NAND_RESULT_OK, callback, block);
}

// ---- Others ----

void NANDSetUserData(NANDCommandBlock* block, void* data) { block->userData = data; }
void* NANDGetUserData(NANDCommandBlock* block) { return block->userData; }

// Returns the previous setting. There are no such messages: OSReport tells of errors.
BOOL NANDSetAutoErrorMessaging(BOOL enabled) {
    const BOOL previous = sAutoErrorMessaging;
    sAutoErrorMessaging = enabled;
    return previous;
}

// In the byte order of the host, because GameSaveBanner goes on with the members. Only the menu of a console reads the file, which would need it in its own form.
void NANDInitBanner(NANDBanner* banner, u32 flags, const wchar_t* title,
                    const wchar_t* subtitle) {
    memset(banner, 0, sizeof(NANDBanner));
    banner->magic = 0x5749424E; // "WIBN"
    banner->flags = flags;
    copyBannerText(banner->title, title);
    copyBannerText(banner->subtitle, subtitle);
}

} // extern "C"
