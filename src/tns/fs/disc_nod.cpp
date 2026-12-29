#include "disc_nod.hpp"

// First, as the SDK headers include it (and with it C++ headers) inside extern "C".
#include <types.h>

#include <revolution/OS.h>

#ifdef TNS_HAS_NOD
#include "../sys/host_alloc.hpp"

#include <nod.h>

#include <mutex>
#endif

namespace tns::disc {

#ifdef TNS_HAS_NOD

namespace {

// Guards every use of the handles. Do not call the OS functions of the game while it is held,
// except OSReport: a thread can be suspended in them and would keep the others from reading. Never
// destroyed: the thread of the async reads may still use it while the process exits.
std::mutex& getMutex() {
    static NeverDestroyed<std::mutex> sMutex;
    return sMutex.get();
}

// Both stay open: the partition reads through the disc.
NodHandle* sDisc = nullptr;
NodHandle* sPartition = nullptr;

// The file of the last read. It stays open for the next one: the game reads most files in pieces,
// and a new handle would have to unpack the same block of the image again.
NodHandle* sFile = nullptr;
uint32_t sFileIndex = 0;

const char* getError() {
    const char* message = nod_error_message();
    return message != nullptr ? message : "unknown error";
}

struct Visitor {
    void (*visit)(const Node& node, void* userData);
    void* userData;
};

uint32_t visitNode(uint32_t index, NodNodeKind kind, const char* name, uint32_t size,
                   void* userData) {
    const Visitor& visitor = *static_cast<const Visitor*>(userData);
    visitor.visit(Node{index, kind == NOD_NODE_KIND_DIRECTORY, name, size}, visitor.userData);
    return index + 1;
}

// nod_read may return less than asked for before the end of the file.
bool readFully(NodHandle* file, uint8_t* dst, size_t size) {
    while (size > 0) {
        const int64_t count = nod_read(file, dst, size);
        if (count <= 0) {
            return false;
        }
        dst += count;
        size -= static_cast<size_t>(count);
    }
    return true;
}

void closeFile() {
    nod_free(sFile);
    sFile = nullptr;
}

} // namespace

bool mount(const char* image) {
    std::lock_guard<std::mutex> lock(getMutex());
    if (sPartition != nullptr) {
        return false;
    }

    NodHandle* disc = nullptr;
    NodHandle* partition = nullptr;
    if (nod_disc_open(image, nullptr, &disc) != NOD_RESULT_OK) {
        OSReport("DVD: cannot open the disc image '%s': %s\n", image, getError());
        return false;
    }
    if (nod_disc_open_partition_kind(disc, NOD_PARTITION_KIND_DATA, nullptr, &partition) !=
        NOD_RESULT_OK) {
        OSReport("DVD: no data partition in '%s': %s\n", image, getError());
        nod_free(disc);
        return false;
    }

    sDisc = disc;
    sPartition = partition;

    NodDiscHeader header;
    if (nod_disc_header(disc, &header) == NOD_RESULT_OK) {
        OSReport("DVD: mounted '%s' (%.6s, revision %d)\n", image, header.game_id,
                 header.disc_version);
    }
    return true;
}

void forEachNode(void (*visit)(const Node& node, void* userData), void* userData) {
    std::lock_guard<std::mutex> lock(getMutex());
    if (sPartition != nullptr) {
        Visitor visitor = {visit, userData};
        nod_partition_iterate_fst(sPartition, &visitNode, &visitor);
    }
}

bool read(uint32_t index, void* dst, size_t size, uint32_t offset) {
    std::lock_guard<std::mutex> lock(getMutex());
    if (sPartition == nullptr) {
        return false;
    }

    if (sFile == nullptr || sFileIndex != index) {
        closeFile();
        if (nod_partition_open_file(sPartition, index, &sFile) != NOD_RESULT_OK) {
            OSReport("DVD: cannot open file %u of the disc image: %s\n", index, getError());
            sFile = nullptr;
            return false;
        }
        sFileIndex = index;
    }

    if (nod_seek(sFile, offset, 0) != static_cast<int64_t>(offset) ||
        !readFully(sFile, static_cast<uint8_t*>(dst), size)) {
        OSReport("DVD: cannot read file %u of the disc image: %s\n", index, getError());
        closeFile();
        return false;
    }
    return true;
}

#else

bool mount(const char* image) {
    OSReport("DVD: cannot open '%s': this build cannot read disc images\n", image);
    return false;
}

void forEachNode(void (*)(const Node&, void*), void*) {}

bool read(uint32_t, void*, size_t, uint32_t) { return false; }

#endif

} // namespace tns::disc
