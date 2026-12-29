#pragma once

// A disc image (.rvz, .iso, .wbfs, ...) read with the nod library. Without TNS_HAS_NOD no image can
// be opened: mount() returns false and the other functions find nothing.
//
// The image is mounted once, by the DVD code, and stays open until the process ends. All texts are
// UTF-8. This header needs no other of the project: the code that only sees Aurora's headers
// includes it too.

#include <cstddef>
#include <cstdint>

namespace tns::disc {

// Opens the data partition of the image. Reports why if it cannot.
bool mount(const char* image);

struct Node {
    uint32_t index;   // in the file system table of the disc, for read()
    bool isFolder;
    const char* name; // only valid during the call
    uint32_t size;    // files: the size; folders: the index after the last node inside
};

// Calls `visit` for every node except the root, in the order of the table: a folder comes right
// before what it contains. `visit` must not call the functions of this header.
void forEachNode(void (*visit)(const Node& node, void* userData), void* userData);

// Reads exactly `size` bytes of a file. Any thread may call it, but not under the interrupt lock.
bool read(uint32_t index, void* dst, size_t size, uint32_t offset);

// Where DVDInit() finds the game, before the environment variables. To be called before the game
// starts. These two are in dvd.cpp and work without nod.
void setImagePath(const char* path);
void setDataFolder(const char* path);

} // namespace tns::disc
