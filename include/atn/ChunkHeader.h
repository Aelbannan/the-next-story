#pragma once
#ifndef ATN_CHUNKHEADER_H
#define ATN_CHUNKHEADER_H

namespace atn {

// Start of each section of a binary file. The class name is in the RTTI of the callback of LoadModel (0x80755D80).
struct ChunkHeader {
    unsigned int mType;     // +0x00: four letters, 'modl'; 'fixd' once the offsets of the file are pointers
    unsigned int mVersion;  // +0x04: compared with 2 for a mesh (0x8047116C)
    unsigned int mOffset;   // +0x08: place of the section in the file, never used
    unsigned int mSize;     // +0x0C: distance to the next section (0x80471FB0)
};

}  // namespace atn

#endif  // ATN_CHUNKHEADER_H
