#ifndef TNS_SAVE_FORMAT_HPP
#define TNS_SAVE_FORMAT_HPP

// The save files, byte for byte as the game writes them on a Wii, so that they can go to a console or to Dolphin and
// back.
//
// In memory the records have the layout of the host: pointers have 64 bits (the vtable of CharaStatusBase), wchar_t may
// have 32, and the numbers are little-endian. In the file everything is big-endian with the layout of the 32-bit console,
// and the checksums are those of the bytes in the file. The functions here convert between the two; nothing else may
// copy a record to or from a file.
//
// savedata.dat:
//   0x00      GameSystemSaveData
//   0x20      17 slots of SLOT_SIZE: a GameSaveDataHeader and a GameSaveData. Slot 0 is the checkpoint.
//   0x148B80  atn::net::UserData, 0x9F0 of 0xA00 bytes
// banner.bin: NANDBanner with as many icons as the game has

// First, as the SDK headers include it (and with it C++ headers) inside extern "C".
#include <types.h>

#include <revolution/NAND.h>

class GameSaveDataHeader;
struct GameSaveData;
struct GameSaveWriteBuffer;
struct GameSystemSaveData;

namespace atn {
namespace net {
struct UserData;
}  // namespace net
}  // namespace atn

namespace tns {
namespace save {

// Sizes in the file
enum : u32 {
    SYSTEM_SIZE = 0x20,
    HEADER_SIZE = 0xB8,
    DATA_SIZE = 0x134A8,
    SLOT_SIZE = HEADER_SIZE + DATA_SIZE,
    USER_DATA_SIZE = 0x9F0
};

// A buffer for a file always has the whole size of its record. `version` is GameSaveDataHeader::mVersion: before
// version 10 the items had another form.

void encodeHeader(const GameSaveDataHeader& header, void* file);
void decodeHeader(GameSaveDataHeader& header, const void* file);
u32 calcHeaderCrc(const GameSaveDataHeader& header);

void encodeData(const GameSaveData& data, void* file, int version);
// If the checksum of the file is wrong, so is that of the result.
void decodeData(GameSaveData& data, const void* file, int version);
u32 calcDataCrc(const GameSaveData& data, int version);

// Both of them
void encodeSlot(const GameSaveWriteBuffer& slot, void* file);

// UserData has two checksums, its own and that of its DWCUserData. Neither depends on the host, so both are copied.
void encodeUserData(const atn::net::UserData& user, void* file);
void decodeUserData(atn::net::UserData& user, const void* file);
u32 calcUserDataCheckSum(const atn::net::UserData& user);

// These two have the same layout on all hosts, so they are only swapped, in either direction.
void swapSystemData(GameSystemSaveData& data);
void swapBanner(NANDBanner& banner);

}  // namespace save
}  // namespace tns

#endif
