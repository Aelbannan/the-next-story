// DVD: the disc's files, read from a disc image or from a host directory. The first of these that
// has files is used:
//
// 1. the disc image of setImagePath, or TNS_DISC_IMAGE if neither it nor setDataFolder gave a path
// 2. the directory of setDataFolder, or TNS_DATA_DIR, or ./orig/SLSEXJ/files
//
// The windowed game calls these two with its settings (tns/config.hpp).
//
// Builds without nod (TNS_HAS_NOD) only read directories.
//
// The source is scanned once, on first use, into a table that gives every file and folder its entry
// number. As in the table of the disc, a folder comes right before what it contains.
//
// DVDReadPrio reads on the calling thread. DVDReadAsyncPrio leaves the read to one worker thread,
// which takes them one after another, those with the highest priority first, as the drive does.
// The interrupt lock (OSDisableInterrupts) guards the queue and the command blocks, and the
// callbacks run under it like the interrupt handlers they are on the Wii.
//
// DVDFileInfo keeps the entry number in `startAddr` and owns no host resource: nw4r copies these
// structures by value, so a file handle in them would leak or be closed twice. atn::Loader sorts
// its reads by `startAddr`, for the drive's sake; any fixed order of the files will do for that.

// First, as the SDK headers include it (and with it C++ headers) inside extern "C".
#include <types.h>

#include <revolution/DVD.h>
#include <revolution/OS.h>

#include "disc_nod.hpp"
#include "host_files.hpp"

#include <tns/memory_writes.hpp>

#include <algorithm>
#include <condition_variable>
#include <mutex>
#include <string.h>

using namespace tns;

namespace {

class InterruptLock {
public:
    InterruptLock() : mEnabled(OSDisableInterrupts()) {}
    ~InterruptLock() { OSRestoreInterrupts(mEnabled); }

    InterruptLock(const InterruptLock&) = delete;
    InterruptLock& operator=(const InterruptLock&) = delete;

private:
    BOOL mEnabled;
};

// ---- The table ----

struct Entry {
    HostString name;
    HostString key; // the name in lower case
    HostString path; // on the host, or in the disc image
    u32 node;        // disc image only: the index in the disc's own table
    u32 parent;
    u32 size; // files only
    u32 end;  // folders: the entry after the last one inside
    bool isFolder;
};

using Table = HostVector<Entry>;

// Deep enough for the disc; stops at symbolic links that form a loop.
const int MAX_DEPTH = 16;

// No file on a disc is larger, and the game's sizes and offsets are signed.
const u32 MAX_FILE_SIZE = 0x7FFFFFFF;

// The disc's file table ignores case, ASCII only.
char toLower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c; }

// Whether a part of a path, in any case, is the name of the entry.
bool isNamed(const Entry& entry, const char* part, size_t length) {
    return entry.key.size() == length &&
           std::equal(entry.key.begin(), entry.key.end(), part,
                      [](char key, char c) { return key == toLower(c); });
}

void scanFolder(Table& entries, u32 folder, int depth) {
    HostVector<HostString> names;
    const int error = listFolder(entries[folder].path, names);
    if (error != 0) {
        OSReport("DVD: cannot list '%s': %s\n", entries[folder].path.c_str(), strerror(error));
    }

    Table found;
    for (HostString& name : names) {
        Entry entry = {};
        entry.path = entries[folder].path + "/" + name;
        entry.key = name;
        std::transform(name.begin(), name.end(), entry.key.begin(), toLower);
        entry.name = std::move(name);
        entry.parent = folder;

        const FileInfo info = getFileInfo(entry.path);
        entry.isFolder = info.type == FileType::Folder;
        if (!entry.isFolder) {
            if (info.type != FileType::File || info.size > MAX_FILE_SIZE) {
                OSReport("DVD: cannot use '%s'\n", entry.path.c_str());
                continue;
            }
            entry.size = static_cast<u32>(info.size);
        }
        found.push_back(std::move(entry));
    }

    // The host lists files in any order; entry numbers should not depend on it.
    std::sort(found.begin(), found.end(), [](const Entry& a, const Entry& b) {
        return a.key != b.key ? a.key < b.key : a.name < b.name;
    });

    for (Entry& entry : found) {
        const u32 entrynum = static_cast<u32>(entries.size());
        const bool isFolder = entry.isFolder;
        entry.end = entrynum + 1;
        entries.push_back(std::move(entry));
        if (isFolder && depth < MAX_DEPTH) {
            scanFolder(entries, entrynum, depth + 1);
        }
    }
    entries[folder].end = static_cast<u32>(entries.size());
}

void reset(Table& entries, const HostString& rootPath) {
    Entry root = {};
    root.path = rootPath;
    root.end = 1;
    root.isFolder = true;
    entries.clear();
    entries.push_back(std::move(root));
}

// Fills the table from a directory. False if it has no files.
bool useFolder(Table& entries, const HostString& path) {
    reset(entries, path);
    scanFolder(entries, 0, 0);
    if (entries.size() == 1) {
        return false;
    }
    OSReport("DVD: %u files and folders in '%s'\n", static_cast<unsigned>(entries.size() - 1),
             path.c_str());
    return true;
}

struct ImageScan {
    // A folder whose content is being added, and the node after the last one inside.
    struct OpenFolder {
        u32 entrynum;
        u32 endNode;
    };

    Table& entries;
    HostVector<OpenFolder> open; // from the root to the current one

    void closeLast() {
        entries[open.back().entrynum].end = static_cast<u32>(entries.size());
        open.pop_back();
    }

    void add(const disc::Node& node) {
        while (open.size() > 1 && node.index >= open.back().endNode) {
            closeLast();
        }

        const u32 entrynum = static_cast<u32>(entries.size());
        const u32 parent = open.back().entrynum;
        Entry entry = {};
        entry.name = node.name;
        entry.key = entry.name;
        std::transform(entry.name.begin(), entry.name.end(), entry.key.begin(), toLower);
        entry.path = entries[parent].path + "/" + entry.name;
        if (!node.isFolder && node.size > MAX_FILE_SIZE) {
            OSReport("DVD: cannot use '%s'\n", entry.path.c_str());
            return;
        }
        entry.node = node.index;
        entry.parent = parent;
        entry.size = node.isFolder ? 0 : node.size;
        entry.end = entrynum + 1;
        entry.isFolder = node.isFolder;
        entries.push_back(std::move(entry));
        if (node.isFolder) {
            open.push_back({entrynum, node.size});
        }
    }
};

// Fills the table from a disc image. False if it cannot be read or has no files.
bool useDiscImage(Table& entries, const HostString& path) {
    if (!disc::mount(path.c_str())) {
        return false;
    }

    reset(entries, "");
    ImageScan scan = {entries, {}};
    scan.open.push_back({0, 0xFFFFFFFF});
    disc::forEachNode(
        [](const disc::Node& node, void* userData) {
            static_cast<ImageScan*>(userData)->add(node);
        },
        &scan);
    while (!scan.open.empty()) {
        scan.closeLast();
    }

    if (entries.size() == 1) {
        OSReport("DVD: no files in '%s'\n", path.c_str());
        return false;
    }
    OSReport("DVD: %u files and folders in the disc image\n",
             static_cast<unsigned>(entries.size() - 1));
    return true;
}

// The paths of setImagePath and setDataFolder, empty if not given.
HostString& imageOption() {
    static NeverDestroyed<HostString> sPath;
    return sPath.get();
}

HostString& folderOption() {
    static NeverDestroyed<HostString> sPath;
    return sPath.get();
}

// Whether the entries are files of the mounted disc image. Set by the scan.
bool sIsDiscImage = false;

void scanSource(Table& entries) {
    HostString image = imageOption();
    HostString folder = folderOption();
    if (image.empty() && folder.empty()) {
        image = getRootDir("TNS_DISC_IMAGE", "");
    }
    if (folder.empty()) {
        folder = getRootDir("TNS_DATA_DIR", "./orig/SLSEXJ/files");
    }

    if (!image.empty()) {
        if (useDiscImage(entries, image)) {
            sIsDiscImage = true;
            return;
        }
        OSReport("DVD: ERROR: the disc image '%s' cannot be used. Trying the directory '%s'\n",
                 image.c_str(), folder.c_str());
    }
    if (useFolder(entries, folder)) {
        return;
    }
    if (!image.empty()) {
        OSReport("DVD: no game files: neither the disc image '%s' nor the directory '%s' has any\n",
                 image.c_str(), folder.c_str());
    } else {
        OSReport("DVD: no game files in '%s'. Set TNS_DISC_IMAGE to a disc image or TNS_DATA_DIR "
                 "to the disc's files.\n",
                 folder.c_str());
    }
}

// Entry 0 is the root. Never changes after the scan.
const Table& getEntries() {
    static NeverDestroyed<Table> sEntries;
    static std::once_flag sScanOnce;
    std::call_once(sScanOnce, [] { scanSource(sEntries.get()); });
    return sEntries.get();
}

// The entry that follows this one in the same folder.
u32 getSibling(const Entry& entry, u32 entrynum) {
    return entry.isFolder ? entry.end : entrynum + 1;
}

// ---- Reads ----

bool isValidRead(const DVDFileInfo* info, s32 size, s32 offset) {
    // Sizes are multiples of 32, so a read may go past the end of the file by less than that.
    if (size >= 0 && offset >= 0 && static_cast<u32>(offset) <= info->length &&
        static_cast<s64>(offset) + size < static_cast<s64>(info->length) + 32) {
        return true;
    }
    OSReport("DVD: read of %d bytes at %d is out of the file (%u bytes)\n", size, offset,
             info->length);
    return false;
}

enum class ReadResult { Done, Failed, Canceled };

// Reads `size` bytes, of which those after the end of the file are zero. Gives up between two
// chunks once `isCanceled` says so. The interrupt lock must not be held.
template <typename IsCanceled>
ReadResult readFile(u32 entrynum, u32 fileSize, u8* dst, s32 size, s32 offset,
                    IsCanceled&& isCanceled) {
    // Another thread that reads from the disc image waits for no more than this.
    const size_t CHUNK_SIZE = 512 * 1024;

    const Table& entries = getEntries();
    if (entrynum >= entries.size() || entries[entrynum].isFolder) {
        return ReadResult::Failed;
    }

    const size_t wanted = std::min<size_t>(static_cast<size_t>(size), fileSize - offset);
    const Entry& entry = entries[entrynum];
    FilePtr file;
    bool isGood = true;
    if (!sIsDiscImage) {
        file = openHostFile(entry.path, "rb");
        isGood = file != nullptr && std::fseek(file.get(), offset, SEEK_SET) == 0;
    }

    for (size_t done = 0; isGood && done < wanted;) {
        if (isCanceled()) {
            return ReadResult::Canceled;
        }
        const size_t chunk = std::min(CHUNK_SIZE, wanted - done);
        isGood = sIsDiscImage
                     ? disc::read(entry.node, dst + done, chunk,
                                  static_cast<u32>(offset) + static_cast<u32>(done))
                     : std::fread(dst + done, 1, chunk, file.get()) == chunk;
        done += chunk;
    }
    if (!isGood) {
        OSReport("DVD: cannot read %d bytes at %d of '%s'\n", size, offset,
                 entry.path.c_str());
        return ReadResult::Failed;
    }
    memset(dst + wanted, 0, static_cast<size_t>(size) - wanted);
    tns::noteMemoryWrite(dst, static_cast<size_t>(size));
    return ReadResult::Done;
}

// The interrupt lock must be held for these.

void setState(DVDCommandBlock& block, s32 state, u32 transferred) {
    block.transferSize = transferred;
    block.state = state;
}

void beginCommand(DVDFileInfo* info, void* dst, s32 size, s32 offset, s32 state) {
    DVDCommandBlock& block = info->cb;
    block.addr = dst;
    block.length = static_cast<u32>(size);
    block.offset = static_cast<u32>(offset);
    block.transferTotal = static_cast<u32>(size);
    setState(block, state, 0);
}

struct WaitingRead {
    DVDFileInfo* info;
    s32 prio;
};

struct AsyncReads {
    // The interrupt lock guards these.
    HostVector<WaitingRead> waiting; // the next one first
    DVDFileInfo* current = nullptr;  // the one the worker reads
    u32 currentId = 0;               // changes with every read
    bool cancelCurrent = false;
    DVDCommandCallback cancelCallback = nullptr;
    OSThreadQueue ended = {}; // threads in DVDCancel

    // How many reads the worker has not looked for yet. The interrupt lock is internal to the OS
    // and cannot be waited with, so this has its own; it is only ever taken last.
    std::mutex addedMutex;
    std::condition_variable added;
    size_t addedCount = 0;
};

AsyncReads& asyncReads() {
    static NeverDestroyed<AsyncReads> sReads;
    return sReads.get();
}

// Leaves the outcome of an async read in its command block and tells the game, which may free or
// reuse `info` in the callback.
void endAsyncRead(DVDFileInfo* info, ReadResult result) {
    s32 value = static_cast<s32>(info->cb.length);
    switch (result) {
    case ReadResult::Done:
        setState(info->cb, DVD_STATE_IDLE, info->cb.length);
        break;
    case ReadResult::Failed:
        setState(info->cb, DVD_STATE_FATAL, 0);
        value = DVD_RESULT_FATAL_ERROR;
        break;
    case ReadResult::Canceled:
        setState(info->cb, DVD_STATE_CANCELED, 0);
        value = DVD_RESULT_CANCELED;
        break;
    }
    if (info->callback != nullptr) {
        info->callback(value, info);
    }
}

void runAsyncReads() {
    AsyncReads& reads = asyncReads();
    for (;;) {
        {
            std::unique_lock<std::mutex> lock(reads.addedMutex);
            reads.added.wait(lock, [&reads] { return reads.addedCount > 0; });
            reads.addedCount--;
        }

        // `info` belongs to the game: not used without the lock
        DVDFileInfo* info;
        DVDFileInfo copy;
        {
            InterruptLock lock;
            if (reads.waiting.empty()) {
                continue; // canceled
            }
            info = reads.waiting.front().info;
            reads.waiting.erase(reads.waiting.begin());
            reads.current = info;
            reads.currentId++;
            reads.cancelCurrent = false;
            reads.cancelCallback = nullptr;
            info->cb.state = DVD_STATE_BUSY;
            copy = *info;
        }

        const ReadResult result =
            readFile(copy.startAddr, copy.length, static_cast<u8*>(copy.cb.addr),
                     static_cast<s32>(copy.cb.length), static_cast<s32>(copy.cb.offset), [&reads] {
                         InterruptLock lock;
                         return reads.cancelCurrent;
                     });

        InterruptLock lock;
        // A cancel that came too late for the read still has to be answered with one.
        const bool isCanceled = reads.cancelCurrent;
        const DVDCommandCallback cancelCallback = reads.cancelCallback;
        reads.current = nullptr;
        reads.cancelCurrent = false;
        reads.cancelCallback = nullptr;
        endAsyncRead(info, isCanceled ? ReadResult::Canceled : result);
        if (cancelCallback != nullptr) {
            cancelCallback(DVD_RESULT_GOOD, &info->cb);
        }
        OSWakeupThread(&reads.ended);
    }
}

// Starts the worker thread, once. Not to be called under the interrupt lock.
bool startWorker() {
    static const bool sIsStarted = startThread<runAsyncReads>();
    return sIsStarted;
}

// Takes a read that has not started out of the queue. False if it is not there.
bool cancelWaiting(DVDFileInfo* info) {
    HostVector<WaitingRead>& waiting = asyncReads().waiting;
    const auto found = std::find_if(waiting.begin(), waiting.end(),
                                    [info](const WaitingRead& read) { return read.info == info; });
    if (found == waiting.end()) {
        return false;
    }
    waiting.erase(found);
    endAsyncRead(info, ReadResult::Canceled);
    return true;
}

BOOL sAutoFatalMessaging = FALSE;

} // namespace

void tns::disc::setImagePath(const char* path) { imageOption() = path; }

void tns::disc::setDataFolder(const char* path) { folderOption() = path; }

extern "C" {

void DVDInit(void) { getEntries(); }

// ---- Files and folders ----

s32 DVDConvertPathToEntrynum(const char* path) {
    const Table& entries = getEntries();
    u32 current = 0;

    while (*path != '\0') {
        if (*path == '/') {
            current = 0;
            path++;
            continue;
        }

        const size_t length = strcspn(path, "/");
        const bool isLast = path[length] == '\0';
        if (length == 2 && path[0] == '.' && path[1] == '.') {
            current = entries[current].parent;
        } else if (length != 1 || path[0] != '.') {
            const u32 end = entries[current].end;
            u32 it = current + 1;
            // Only a folder can match a name that has more path after it.
            while (it < end && !((isLast || entries[it].isFolder) &&
                                 isNamed(entries[it], path, length))) {
                it = getSibling(entries[it], it);
            }
            if (it >= end) {
                return -1;
            }
            current = it;
        }

        path += isLast ? length : length + 1;
    }
    return static_cast<s32>(current);
}

BOOL DVDFastOpen(s32 entrynum, DVDFileInfo* info) {
    const Table& entries = getEntries();
    if (entrynum < 0 || static_cast<size_t>(entrynum) >= entries.size() ||
        entries[entrynum].isFolder) {
        return FALSE;
    }

    InterruptLock lock;
    info->startAddr = static_cast<u32>(entrynum);
    info->length = entries[entrynum].size;
    info->callback = nullptr;
    setState(info->cb, DVD_STATE_IDLE, 0);
    return TRUE;
}

BOOL DVDOpen(const char* path, DVDFileInfo* info) {
    const s32 entrynum = DVDConvertPathToEntrynum(path);
    if (entrynum < 0) {
        OSReport("Warning: DVDOpen(): file '%s' was not found.\n", path);
        return FALSE;
    }
    return DVDFastOpen(entrynum, info);
}

BOOL DVDClose(DVDFileInfo* info) {
    DVDCancel(&info->cb);
    return TRUE;
}

BOOL DVDFastOpenDir(s32 entrynum, DVDDir* dir) {
    const Table& entries = getEntries();
    if (entrynum < 0 || static_cast<size_t>(entrynum) >= entries.size() ||
        !entries[entrynum].isFolder) {
        return FALSE;
    }

    dir->entryNum = static_cast<u32>(entrynum);
    dir->location = dir->entryNum + 1;
    dir->next = entries[entrynum].end;
    return TRUE;
}

BOOL DVDReadDir(DVDDir* dir, DVDDirEntry* dirent) {
    const Table& entries = getEntries();
    const u32 entrynum = dir->location;
    if (entrynum <= dir->entryNum || entrynum >= dir->next || entrynum >= entries.size()) {
        return FALSE;
    }

    const Entry& entry = entries[entrynum];
    dirent->entryNum = entrynum;
    dirent->isDir = entry.isFolder ? TRUE : FALSE;
    dirent->name = const_cast<char*>(entry.name.c_str());
    dir->location = getSibling(entry, entrynum);
    return TRUE;
}

// ---- Reads ----

BOOL DVDReadAsyncPrio(DVDFileInfo* info, void* dst, s32 size, s32 offset,
                      DVDAsyncCallback callback, s32 prio) {
    const bool hasWorker = startWorker();
    InterruptLock lock;
    info->callback = callback;
    if (!hasWorker) {
        OSReport("DVD: cannot start the thread that reads\n");
    }
    if (!hasWorker || !isValidRead(info, size, offset)) {
        setState(info->cb, DVD_STATE_FATAL, 0);
        return FALSE;
    }

    AsyncReads& reads = asyncReads();
    beginCommand(info, dst, size, offset, DVD_STATE_WAITING);
    // Behind those of the same priority; a lower number goes first.
    const auto place = std::find_if(reads.waiting.begin(), reads.waiting.end(),
                                    [prio](const WaitingRead& read) { return read.prio > prio; });
    reads.waiting.insert(place, WaitingRead{info, prio});
    {
        std::lock_guard<std::mutex> addedLock(reads.addedMutex);
        reads.addedCount++;
    }
    reads.added.notify_one();
    return TRUE;
}

s32 DVDReadPrio(DVDFileInfo* info, void* dst, s32 size, s32 offset, s32) {
    {
        InterruptLock lock;
        if (!isValidRead(info, size, offset)) {
            setState(info->cb, DVD_STATE_FATAL, 0);
            return DVD_RESULT_FATAL_ERROR;
        }
        beginCommand(info, dst, size, offset, DVD_STATE_BUSY);
    }

    const ReadResult result = readFile(info->startAddr, info->length, static_cast<u8*>(dst), size,
                                       offset, [] { return false; });

    InterruptLock lock;
    if (result != ReadResult::Done) {
        setState(info->cb, DVD_STATE_FATAL, 0);
        return DVD_RESULT_FATAL_ERROR;
    }
    setState(info->cb, DVD_STATE_IDLE, static_cast<u32>(size));
    return size;
}

// Calls back at once, unless the read has started: then after the read's own callback.
BOOL DVDCancelAsync(DVDCommandBlock* block, DVDCommandCallback callback) {
    InterruptLock lock;
    AsyncReads& reads = asyncReads();
    DVDFileInfo* info = reinterpret_cast<DVDFileInfo*>(block); // its first member

    if (reads.current == info) {
        if (reads.cancelCurrent) {
            return FALSE;
        }
        reads.cancelCurrent = true;
        reads.cancelCallback = callback;
        return TRUE;
    }

    cancelWaiting(info);
    if (callback != nullptr) {
        callback(DVD_RESULT_GOOD, block);
    }
    return TRUE;
}

// Returns once nothing writes to the buffer of the read anymore.
s32 DVDCancel(DVDCommandBlock* block) {
    InterruptLock lock;
    AsyncReads& reads = asyncReads();
    DVDFileInfo* info = reinterpret_cast<DVDFileInfo*>(block);

    if (reads.current == info) {
        reads.cancelCurrent = true;
        // A callback may start another read with the same block: that one is not meant.
        const u32 id = reads.currentId;
        while (reads.current == info && reads.currentId == id) {
            OSSleepThread(&reads.ended); // releases the lock meanwhile
        }
    } else {
        cancelWaiting(info);
    }
    return DVD_RESULT_GOOD;
}

// ---- State ----

s32 DVDGetCommandBlockStatus(const DVDCommandBlock* block) {
    InterruptLock lock;
    return block->state;
}

s32 DVDGetDriveStatus(void) {
    InterruptLock lock;
    const AsyncReads& reads = asyncReads();
    return reads.current != nullptr || !reads.waiting.empty() ? DVD_STATE_BUSY : DVD_STATE_IDLE;
}

// Whether the drive has no error that the player has to deal with, such as an open cover.
BOOL __DVDGetDriveStatus(void) { return TRUE; }

// Returns the previous setting. There is no such message.
BOOL DVDSetAutoFatalMessaging(BOOL enable) {
    const BOOL previous = sAutoFatalMessaging;
    sAutoFatalMessaging = enable;
    return previous;
}

} // extern "C"
