// The save files against the offsets and the checksums of the Wii (tns/save_format.hpp). The expected bytes are
// written out here, not computed with the functions under test.

#include "test.hpp"

#include "tns/save_format.hpp"

#include "GameLoadTask.h"
#include "GameSaveData.h"
#include "GameSaveLoadCommon.h"
#include "GameSystemSaveData.h"
#include "GameTask.h"
#include "atn/net/Manager.h"
#include "dwc/dwc.h"
#include "dwc/dwc_account.h"

#include <cstring>
#include <memory>
#include <vector>

using namespace tns::save;

namespace {

u32 u32At(const std::vector<u8>& file, size_t at) {
    return static_cast<u32>(file[at]) << 24 | file[at + 1] << 16 | file[at + 2] << 8 | file[at + 3];
}

u32 u16At(const std::vector<u8>& file, size_t at) { return file[at] << 8 | file[at + 1]; }

void putU32(std::vector<u8>& file, size_t at, u32 value) {
    for (int i = 0; i < 4; i++) {
        file[at + i] = static_cast<u8>(value >> (24 - 8 * i));
    }
}

// CRC-32/BZIP2, bit by bit
u32 crc32(const u8* data, size_t size) {
    u32 crc = 0xFFFFFFFF;
    for (size_t i = 0; i < size; i++) {
        crc ^= static_cast<u32>(data[i]) << 24;
        for (int bit = 0; bit < 8; bit++) {
            crc = (crc & 0x80000000) != 0 ? crc << 1 ^ 0x04C11DB7 : crc << 1;
        }
    }
    return ~crc;
}

// Any bytes; the parts that are only alignment are 0, as in the files of the game.
std::vector<u8> makeDataFile() {
    std::vector<u8> file(DATA_SIZE);
    u32 state = 12345;
    for (u8& byte : file) {
        state = state * 1103515245 + 12345;
        byte = static_cast<u8>(state >> 16);
    }
    std::memset(&file[4 + 0x4506], 0, 2);
    std::memset(&file[4 + 0x4D0A], 0, 2);
    for (int i = 0; i < 7; i++) {
        std::memset(&file[0x539C + i * 0x240], 0, 4); // vtables
    }
    file[0x9E60 + 0x94C7] = 0;
    putU32(file, DATA_SIZE - 4, crc32(file.data(), DATA_SIZE - 4));
    return file;
}

void testHeader() {
    GameSaveDataHeader header;
    std::memset(&header, 0, sizeof(header));
    header.mIsValid = 1;
    header.mVersion = GameSaveDataHeader::VERSION;
    header.mTime.sec = 59;
    header.mTime.year = 2012;
    header.mTime.usec = 0x0102;
    header.mMapInfo.mType = 2;
    header.mMapInfo.mSubId = 3;
    header.mMapInfo.mId = 0x0405;
    header.mMembers.mMembers[6].mLevel = 77;
    header.mPlayTime = 0x00ABCDEF;
    header.mChapterNo = 101000;
    header.mIsDemo = 0;
    header.SetCrc();
    CHECK(!header.IsBroken());

    std::vector<u8> file(HEADER_SIZE);
    encodeHeader(header, file.data());
    CHECK(u32At(file, 0x00) == 1);
    CHECK(u32At(file, 0x04) == 15);
    CHECK(u32At(file, 0x08) == 59);
    CHECK(u32At(file, 0x1C) == 2012);
    CHECK(u32At(file, 0x2C) == 0x0102);
    CHECK(u32At(file, 0x30) == 0x02030405);
    CHECK(u32At(file, 0x6C) == 77);
    CHECK(u32At(file, 0x70) == 0x00ABCDEF);
    CHECK(u32At(file, 0x74) == 101000);
    CHECK(u32At(file, 0xB4) == crc32(file.data(), 0xB4));

    GameSaveDataHeader loaded;
    decodeHeader(loaded, file.data());
    CHECK(!loaded.IsBroken());
    CHECK(std::memcmp(&loaded, &header, sizeof(header)) == 0);
    file[0x74] ^= 1;
    decodeHeader(loaded, file.data());
    CHECK(loaded.IsBroken());
}

void testData() {
    auto data = std::make_unique<GameSaveData>();
    std::vector<u8> file = makeDataFile();
    GameLoadTask::saveDataVersion_ = GameSaveDataHeader::VERSION;
    decodeData(*data, file.data(), GameSaveDataHeader::VERSION);
    CHECK(!data->IsBroken());

    CHECK(static_cast<u32>(data->mIsSaved) == u32At(file, 0));
    CHECK(static_cast<u32>(data->mMap.mGlobalFlag[0xFFF]) == u32At(file, 4 + 4 + 0xFFF * 4));
    CHECK(data->mMap.mEventNum == u16At(file, 4 + 0x4504));
    CHECK(data->mMap.mMapInfo.mId == u16At(file, 4 + 0x4D0E));
    CHECK(static_cast<u32>(data->mPlayerInfo.mPlayers[15].mMoveDistance) == u32At(file, 0x4F5C + 15 * 0x44 + 0x2C));
    CHECK(static_cast<u32>(data->mStatusInfo.mStatus[6].mNakedParam.mLv) == u32At(file, 0x539C + 6 * 0x240 + 0xA0));
    CHECK(static_cast<u32>(data->mStatusInfo.mStatus[1].mLife) == u32At(file, 0x539C + 0x240 + 0x224));
    CHECK(data->mStatusInfo.mStatus[1].mArmorEffect == file[0x539C + 0x240 + 0x231]);
    CHECK(data->mStatusInfo.mSavedMembers == u32At(file, 0x539C + 0xFC0));
    CHECK(static_cast<u32>(data->mEnemyInfo.mEnemies[63].mAreaID) == u32At(file, 0x6360 + 63 * 0x2C + 8));
    CHECK(data->mGimmickInfo.mGimmicks[511].mNo == u16At(file, 0x6E60 + 511 * 0x18 + 4));
    const size_t inventory = 0x9E60;
    CHECK(static_cast<u32>(data->mInventoryInfo.mMoney) == u32At(file, inventory));
    CHECK(static_cast<u32>(data->mInventoryInfo.mItems[0x5FF].mId) == u32At(file, inventory + 0x60F4 + 0x5FF * 8));
    CHECK(data->mInventoryInfo.mItems[0x5FF].mOrder == u16At(file, inventory + 0x60F4 + 0x5FF * 8 + 6));
    CHECK(static_cast<u32>(data->mInventoryInfo.mCostumeEditParams[27].mParam.mName[31]) ==
          u16At(file, inventory + 0x11C4 + 28 * 0x2D4 - 2));
    CHECK(static_cast<u32>(data->mInventoryInfo.mPlayTime) == u32At(file, inventory + 0x94C8));
    CHECK(static_cast<u32>(data->mConfigInfo.mBrightness) == u32At(file, 0x133A8 + 0x88));

    // All bytes come back.
    std::vector<u8> written(DATA_SIZE, 0xCC);
    encodeData(*data, written.data(), GameSaveDataHeader::VERSION);
    CHECK(written == file);

    // The items of the old versions have another form.
    decodeData(*data, file.data(), 9);
    CHECK(static_cast<u32>(data->mInventoryInfo.mOldItems[0x3FF].mFlags) ==
          u32At(file, inventory + 0x60F4 + 0x3FF * 0xC + 8));
    encodeData(*data, written.data(), 9);
    CHECK(written == file);

    // A console may have left something in the parts that are not used.
    decodeData(*data, file.data(), GameSaveDataHeader::VERSION);
    putU32(file, 0x539C, 0x8077A710);
    putU32(file, DATA_SIZE - 4, crc32(file.data(), DATA_SIZE - 4));
    decodeData(*data, file.data(), GameSaveDataHeader::VERSION);
    CHECK(!data->IsBroken());

    file[0x5000] ^= 0x10;
    decodeData(*data, file.data(), GameSaveDataHeader::VERSION);
    CHECK(data->IsBroken());

    // As MP::SaveLoad does with a changed record
    data->mInventoryInfo.mMoney = 999999;
    CHECK(data->IsBroken());
    data->SetCrc(GameSaveDataHeader::VERSION);
    CHECK(!data->IsBroken());
    encodeData(*data, written.data(), GameSaveDataHeader::VERSION);
    CHECK(u32At(written, inventory) == 999999);
    CHECK(u32At(written, DATA_SIZE - 4) == crc32(written.data(), DATA_SIZE - 4));

    // A slot is both, one after the other.
    auto slot = std::make_unique<GameSaveWriteBuffer>();
    slot->GetGameSaveDataHeader()->mVersion = GameSaveDataHeader::VERSION;
    std::memcpy(slot->mData, static_cast<void*>(data.get()), sizeof(GameSaveData));
    std::vector<u8> slotFile(SLOT_SIZE);
    encodeSlot(*slot, slotFile.data());
    CHECK(SLOT_SIZE == 0x13560);
    CHECK(u32At(slotFile, 4) == 15);
    CHECK(std::memcmp(&slotFile[0xB8], written.data(), DATA_SIZE) == 0);

    // The checksum has the version of the header, whatever was loaded last.
    slot->GetGameSaveDataHeader()->mVersion = 9;
    slot->GetGameSaveData()->SetCrc(9);
    encodeSlot(*slot, slotFile.data());
    CHECK(u32At(slotFile, SLOT_SIZE - 4) == crc32(&slotFile[0xB8], DATA_SIZE - 4));
}

void testSystemData() {
    GameSystemSaveData data;
    data.mChapterNo = 101000;
    data.mSaveSlot = 5;
    data.mFlags = GameSystemSaveData::FLAG_TUTORIAL_SHOWN;
    data.Swap();
    std::vector<u8> file(SYSTEM_SIZE);
    std::memcpy(file.data(), &data, SYSTEM_SIZE);
    CHECK(u32At(file, 0) == 101000);
    CHECK(u32At(file, 4) == 0);
    CHECK(u32At(file, 8) == 0x00050001);
    data.Swap();
    CHECK(data.mChapterNo == 101000 && data.mSaveSlot == 5 && data.mFlags == 1 && !data.IsBroken());
}

void testBanner() {
    auto banner = std::make_unique<NANDBanner>();
    NANDInitBanner(banner.get(), 0x11, L"The \x4E00", L"");
    banner->iconSpeed = 0x1234;
    swapBanner(*banner);
    std::vector<u8> file(0xA0);
    std::memcpy(file.data(), banner.get(), file.size());
    CHECK(std::memcmp(file.data(), "WIBN", 4) == 0);
    CHECK(u32At(file, 4) == 0x11);
    CHECK(u16At(file, 8) == 0x1234);
    CHECK(std::memcmp(&file[0x20], "\0T\0h\0e\0 \x4E\0\0\0", 12) == 0);
    CHECK(u32At(file, 0x60) == 0x00200000);
}

void testUserData() {
    auto user = std::make_unique<atn::net::UserData>();
    std::memset(static_cast<void*>(user.get()), 0, sizeof(*user));
    user->mUserData.mSize = sizeof(DWCUserData);
    user->mUserData.mGameCode = 0x534C5345;
    DWC_ClearDirtyFlag(&user->mUserData);
    user->mFriends[31].mFriendKey.mHigh = 0x01020304;
    user->mName[0] = L'Z';
    user->mFriendNames[31][15] = 0x3042;
    user->mKeys[31].mKey = 0x1122334455667788ull;
    user->mSetting.mMessages[39].mIndex = 23;
    user->mSetting.mVoiceNos[4] = 9;
    user->UpdateCheckSum();

    std::vector<u8> file(USER_DATA_SIZE);
    encodeUserData(*user, file.data());
    CHECK(u32At(file, 0x24) == 0x534C5345);
    // The CRC-32 of zip files, of the words in little-endian order
    u32 crc = 0xFFFFFFFF;
    for (size_t i = 0; i < 0x3C; i++) {
        crc ^= file[i ^ 3];
        for (int bit = 0; bit < 8; bit++) {
            crc = (crc & 1) != 0 ? crc >> 1 ^ 0xEDB88320 : crc >> 1;
        }
    }
    CHECK(u32At(file, 0x3C) == ~crc);
    CHECK(u32At(file, 0x40 + 31 * 12 + 8) == 0x01020304);
    CHECK(u16At(file, 0x1C0) == 'Z');
    CHECK(u32At(file, 0x1E0) == 1);
    CHECK(u16At(file, 0x1F0 + 0x400 - 2) == 0x3042);
    CHECK(u32At(file, 0x5F0 + 31 * 16) == 0x11223344 && u32At(file, 0x5F0 + 31 * 16 + 4) == 0x55667788);
    CHECK(u16At(file, 0x7F0 + 0x18 + 39 * 4 + 2) == 23);
    CHECK(file[0x7F0 + 0xB8 + 4] == 9);
    CHECK(u32At(file, 0x9D0) == crc32(file.data(), 0x9D0));

    auto loaded = std::make_unique<atn::net::UserData>();
    decodeUserData(*loaded, file.data());
    CHECK(!loaded->IsBroken());
    // On every host the checksum of the bytes in the file
    CHECK(loaded->CalcCheckSum() == crc32(file.data(), 0x9D0));
    CHECK(loaded->mCheckSum == u32At(file, 0x9D0));
    CHECK(DWC_CheckUserData(&loaded->mUserData));
    CHECK(loaded->mKeys[31].mKey == user->mKeys[31].mKey);
    CHECK(loaded->mFriendNames[31][15] == 0x3042);
    std::vector<u8> written(USER_DATA_SIZE);
    encodeUserData(*loaded, written.data());
    CHECK(written == file);
    file[0x1F0] ^= 1;
    decodeUserData(*loaded, file.data());
    CHECK(loaded->IsBroken());
}

} // namespace

void tns_tests::testSaveFormat() {
    testHeader();
    testData();
    testSystemData();
    testBanner();
    testUserData();
}
