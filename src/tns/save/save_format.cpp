// See tns/save_format.hpp.

#include "tns/save_format.hpp"

#include "tns/endian.hpp"

#include "GameSaveData.h"
#include "GameSaveLoadCommon.h"
#include "GameSystemSaveData.h"
#include "GameTask.h"
#include "atn/Crc.h"
#include "atn/net/Manager.h"
#include "dwc/dwc_account.h"

#include <revolution/OS.h>

#include <stddef.h>
#include <string.h>

#include <type_traits>

namespace tns {
namespace save {
namespace {

// Goes through a file from its start, and writes or reads one member after the other. So each record has one list of its
// members for both directions.
class Archive {
public:
    static Archive writer(void* file) { return Archive(static_cast<u8*>(file), false); }
    // The mode of the archive decides, it never writes to the file.
    static Archive reader(const void* file) { return Archive(const_cast<u8*>(static_cast<const u8*>(file)), true); }

    bool isReading() const { return mIsReading; }

    template <typename T>
    void number(T& value) {
        static_assert(std::is_arithmetic_v<T> || std::is_enum_v<T>);
        static_assert(sizeof(T) <= 4 && !std::is_same_v<std::remove_cv_t<T>, wchar_t>);
        if (mIsReading) {
            value = be_load<T>(mAt);
        } else {
            const T swapped = be_swap(value);
            memcpy(mAt, &swapped, sizeof(T));
        }
        mAt += sizeof(T);
    }

    void number64(u64& value) {
        if (mIsReading) {
            value = be_load<u64>(mAt);
        } else {
            const u64 swapped = be_swap(value);
            memcpy(mAt, &swapped, sizeof(swapped));
        }
        mAt += sizeof(u64);
    }

    // UTF-16 in the file
    void character(wchar_t& value) {
        u16 unit = static_cast<u16>(value);
        number(unit);
        if (mIsReading) {
            value = static_cast<wchar_t>(unit);
        }
    }

    // Bytes that have no order, also those of parts that the game never uses
    void bytes(void* data, size_t size) {
        if (mIsReading) {
            memcpy(data, mAt, size);
        } else {
            memcpy(mAt, data, size);
        }
        mAt += size;
    }

    // Alignment and the like: zero in new files, ignored when reading
    void skip(size_t size) {
        if (!mIsReading) {
            memset(mAt, 0, size);
        }
        mAt += size;
    }

    // Checks the lists of the members against the offsets that are known.
    void expect(size_t offset) const {
        if (static_cast<size_t>(mAt - mStart) != offset) {
            OSPanic(__FILE__, __LINE__, "save format: at 0x%x instead of 0x%x\n", static_cast<u32>(mAt - mStart),
                    static_cast<u32>(offset));
        }
    }

private:
    Archive(u8* file, bool isReading) : mStart(file), mAt(file), mIsReading(isReading) {}

    u8* mStart;
    u8* mAt;
    bool mIsReading;
};

template <typename... T>
void visitAll(Archive& ar, T&... values);

template <typename T, typename = std::enable_if_t<std::is_arithmetic_v<T> || std::is_enum_v<T>>>
void visit(Archive& ar, T& value) {
    ar.number(value);
}

void visit(Archive& ar, atn::Vector3& v) { visitAll(ar, v.x, v.y, v.z); }

void visit(Archive& ar, OSCalendarTime& v) {
    visitAll(ar, v.sec, v.min, v.hour, v.mday, v.mon, v.year, v.wday, v.yday, v.msec, v.usec);
}

// ---- GameSceneSaveData ----

void visit(Archive& ar, GameSceneSaveData::CharaLoadInfo& v) {
    visitAll(ar, v.mId, v.mType, v.mHasTextures, v.mUnk06);
}

void visit(Archive& ar, GameSceneSaveData::MapInfo& v) { visitAll(ar, v.mType, v.mSubId, v.mId, v.mUnk04); }

void visit(Archive& ar, GameSceneSaveData::MapPartsInfo& v) { visitAll(ar, v.mName, v.mFlags); }

void visit(Archive& ar, GameSceneSaveData& v) {
    visitAll(ar, v.mChapterNo, v.mGlobalFlag, v.mLocalFlag, v.mEvents, v.mEventNum);
    ar.skip(2);
    visitAll(ar, v.mCharas, v.mCharaNum);
    ar.skip(2);
    visitAll(ar, v.mMapInfo, v.mPlayerId, v.mMapParts, v.mUnk4F18);
}

// ---- PlayerSaveData ----

void visit(Archive& ar, PlayerSaveData::Info& v) {
    visitAll(ar, v.mFlags, v.mBattleMode, v.mArms, v.mId, v.mPosition, v.mRotation, v.mAreaID, v.mMoveType,
             v.mMoveFlags, v.mMoveId, v.mMoveDistance, v.mUnk30);
}

// ---- PlayerStatusSaveData ----

void visit(Archive& ar, BattleParam& v) {
    visitAll(ar, v.mAtk, v.mMAtk, v.mDef, v.mMDef, v.mGuardDefRate, v.mGuardMDefRate, v.mCriticalRate,
             v.mPhysicalAvoidRate, v.mShotMax, v.mReloadTime, v.mRange, v.mSpread, v.mKnockBackPower,
             v.mKnockBackResist, v.mAttributes, v.mAttributeResists, v.mUnk70);
}

void visit(Archive& ar, CharaParamBase& v) {
    visit(ar, static_cast<BattleParam&>(v));
    visitAll(ar, v.mLv, v.mLevelAdd, v.mStarNum, v.mMaxHP, v.mMaxMP, v.mHPRecovery, v.mMPRecovery, v.mAgi, v.mMaxLife,
             v.mFlags, v.mUnkA0);
}

void visit(Archive& ar, CharaGrowth& v) {
    visitAll(ar, v.mTotalExp, v.mExp, v.mLv, v.mMaxHP, v.mAtk, v.mMAtk, v.mDef, v.mMDef, v.mAgi, v.mUnk24, v.mLearned,
             v.mEffectValues);
}

void visit(Archive& ar, CharaStatusBase& v) {
    // The pointer to the vtable. The game clears its buffer, and an assignment does not copy the pointer, so it is 0 in the
    // file. A loaded one is never used: all objects are destroyed as what they are.
    ar.skip(4);
    visitAll(ar, v.mHP, v.mMP, v.mCondition, v.mPermanentCondition, v.mSkillFlags, v.mImmuneCondition, v.mLevelOffset,
             v.mUnk20, v.mUnk24, v.mNakedParam, v.mBaseParam, v.mGrowth, v.mLife, v.mTension, v.mUnk22C,
             v.mHiddenArmor, v.mArmorEffect, v.mUnk232);
}

// ---- EnemySaveData and GimmickSaveData ----

void visit(Archive& ar, EnemySaveData::Info& v) {
    visitAll(ar, v.mFlags, v.mBattleMode, v.mArms, v.mId, v.mAreaID, v.mUnk0C);
}

void visit(Archive& ar, GimmickSaveData::Info& v) { visitAll(ar, v.mId, v.mNo, v.mFlags, v.mState, v.mUnk08); }

// ---- InventorySaveData ----

void visit(Archive& ar, CostumeEditParamEx& v) { visitAll(ar, v.mColorNos, v.mUnk20); }

void visit(Archive& ar, CostumeEditParam::ColorEditParam& v) {
    visitAll(ar, v.mColorNo, v.mEffectNo, v.mColor.r, v.mColor.g, v.mColor.b, v.mColor.a);
}

void visit(Archive& ar, CostumeEditParamSet& v) {
    visitAll(ar, v.mUnk000, v.mUnk004, v.mUnk008, v.mParam.mOptions, v.mParam.mColors, v.mParam.mUnk284);
    for (unsigned int i = 0; i < 32; i++) {
        ar.character(v.mParam.mName[i]);
    }
}

void visit(Archive& ar, Inventory::ItemStruct16& v) { visitAll(ar, v.mId, v.mNum, v.mFlags, v.mOrder); }

void visit(Archive& ar, Inventory::ItemStruct16_old& v) { visitAll(ar, v.mId, v.mNum, v.mOrder, v.mFlags); }

void visit(Archive& ar, PlayerEquipInfo::Param& v) { visitAll(ar, v.mNumber, v.mColorNo); }

void visit(Archive& ar, PlayerEquipInfo& v) { visitAll(ar, v.mArmor, v.mWeapon); }

void visitInventory(Archive& ar, InventorySaveData& v, int version) {
    visitAll(ar, v.mMoney, v.mSavedColors, v.mOldItems2, v.mColors, v.mCostumeEditParams);
    static_assert(sizeof(v.mItems) == sizeof(v.mOldItems));
    if (version < 10) {
        visitAll(ar, v.mOldItems);
    } else {
        visitAll(ar, v.mItems);
    }
    visitAll(ar, v.mEquipInfos, v.mUnappraisedItems, v.mPlayerOrder, v.mPlayerOrderNum);
    ar.skip(1);
    visitAll(ar, v.mPlayTime, v.mUnk94CC);
}

// ---- ConfigSaveData ----

void visit(Archive& ar, SetConfig::ControllerConfig& v) {
    visitAll(ar, v.mUnk00, v.mAttackType, v.mDiveType, v.mInTacviewType, v.mGatheringType, v.mUnk14);
}

void visit(Archive& ar, SetConfig::CameraConfig& v) {
    visitAll(ar, v.mAttackTurnSpeed, v.mTurnSpeed, v.mRollbackSpeed, v.mCameraRotSpeed, v.mFlags, v.mRotDelay);
}

void visit(Archive& ar, SetConfig::BattleUIConfig& v) {
    visitAll(ar, v.mDrawHateLine, v.mDrawEnemyHP, v.mDrawEnemyPopup, v.mDrawFriendPopup, v.mUnk10);
}

void visit(Archive& ar, SetConfig::EventUIConfig& v) {
    visitAll(ar, v.mShowDialog, v.mShowTutorial, v.mEventSkipType, v.mEventCameraControl, v.mUnk10);
}

void visit(Archive& ar, SetConfig::SoundConfig& v) {
    visitAll(ar, v.mSoundType, v.mBgmVolume, v.mSeVolume, v.mVoiceVolume);
}

void visit(Archive& ar, ConfigSaveData& v) {
    visitAll(ar, v.mMagic, v.mFlags, v.mController, v.mCamera, v.mBattleUI, v.mEventUI, v.mSound, v.mBrightness,
             v.mUnk8C);
}

// ---- The whole records ----

void visitHeader(Archive& ar, GameSaveDataHeader& v) {
    visitAll(ar, v.mIsValid, v.mVersion, v.mTime, v.mMapInfo);
    ar.expect(0x38);
    for (GameSaveDataHeader::Member& member : v.mMembers.mMembers) {
        visitAll(ar, member.mCharaId, member.mLevel);
    }
    visitAll(ar, v.mPlayTime, v.mChapterNo, v.mIsClear, v.mStoryLogNo, v.mIsDemo, v.mUnk84);
    ar.expect(HEADER_SIZE - 4);
    visitAll(ar, v.mCrc);
}

void visitData(Archive& ar, GameSaveData& v, int version) {
    visitAll(ar, v.mIsSaved, v.mMap);
    ar.expect(0x4F5C);
    visitAll(ar, v.mPlayerInfo.mPlayers);
    ar.expect(0x539C);
    visitAll(ar, v.mStatusInfo.mStatus, v.mStatusInfo.mSavedMembers);
    ar.expect(0x6360);
    visitAll(ar, v.mEnemyInfo.mEnemies);
    ar.expect(0x6E60);
    visitAll(ar, v.mGimmickInfo.mGimmicks);
    ar.expect(0x9E60);
    visitInventory(ar, v.mInventoryInfo, version);
    ar.expect(0x133A8);
    visitAll(ar, v.mConfigInfo);
    ar.expect(DATA_SIZE - 4);
    visitAll(ar, v.mCrc);
}

void visit(Archive& ar, DWCAccount& v) {
    // Three words, whatever the kind of the account
    visitAll(ar, v.mFriendKey.mFlags, v.mFriendKey.mLow, v.mFriendKey.mHigh);
}

void visitUserData(Archive& ar, atn::net::UserData& v) {
    DWCUserData& account = v.mUserData;
    visitAll(ar, account.mSize, account.mPseudo, account.mAuthentic, account.mProfileId, account.mFlags,
             account.mGameCode, account.mReserved, account.mCrc);
    ar.expect(0x40);
    visitAll(ar, v.mFriends);
    for (wchar_t& c : v.mName) {
        ar.character(c);
    }
    visitAll(ar, v.mVersion, v.mUnk1E4, v.mPenalty, v.mEndCount);
    ar.expect(0x1F0);
    for (auto& name : v.mFriendNames) {
        for (wchar_t& c : name) {
            ar.character(c);
        }
    }
    ar.expect(0x5F0);
    for (atn::net::UserData::Key& key : v.mKeys) {
        ar.number64(key.mKey);
        visitAll(ar, key.mUnk08);
    }
    atn::net::UserSetting& setting = v.mSetting;
    ar.expect(0x7F0);
    visitAll(ar, setting.mId, setting.mVersion, setting.mExp, setting.mHelpFlags, setting.mUnk10);
    for (atn::net::MessageSlot& message : setting.mMessages) {
        visitAll(ar, message.mCategory, message.mIndex);
    }
    visitAll(ar, setting.mVoiceNos, setting.mUnkC0);
    ar.expect(0x9D0);
    visitAll(ar, v.mCheckSum);
    // mUnk9D4 has eight words, but the file ends before the last one.
    for (int i = 0; i < 7; i++) {
        visit(ar, v.mUnk9D4[i]);
    }
}

template <typename T, size_t N>
void visit(Archive& ar, T (&values)[N]) {
    if constexpr (sizeof(T) == 1) {
        ar.bytes(values, N);
    } else {
        for (T& value : values) {
            visit(ar, value);
        }
    }
}

template <typename... T>
void visitAll(Archive& ar, T&... values) {
    (visit(ar, values), ...);
}

enum : u32 { USER_DATA_CRC_OFFSET = 0x9D0 };

// The checksum of a file up to the word that has it
u32 calcFileCrc(const void* file, u32 crcOffset) {
    return CalcCrc32Data(static_cast<const char*>(file), crcOffset);
}

}  // namespace

void encodeHeader(const GameSaveDataHeader& header, void* file) {
    Archive ar = Archive::writer(file);
    visitHeader(ar, const_cast<GameSaveDataHeader&>(header));
}

void decodeHeader(GameSaveDataHeader& header, const void* file) {
    Archive ar = Archive::reader(file);
    visitHeader(ar, header);
}

// The header has no bytes that get lost on the way, so its checksum is always that of the file.
u32 calcHeaderCrc(const GameSaveDataHeader& header) {
    u8 file[HEADER_SIZE];
    encodeHeader(header, file);
    return calcFileCrc(file, HEADER_SIZE - 4);
}

void encodeData(const GameSaveData& data, void* file, int version) {
    Archive ar = Archive::writer(file);
    visitData(ar, const_cast<GameSaveData&>(data), version);
}

u32 calcDataCrc(const GameSaveData& data, int version) {
    // Only the main thread saves and loads. The heap of the game may be full.
    static u8 sFile[DATA_SIZE];
    encodeData(data, sFile, version);
    return calcFileCrc(sFile, DATA_SIZE - 4);
}

void decodeData(GameSaveData& data, const void* file, int version) {
    Archive ar = Archive::reader(file);
    visitData(ar, data, version);
    // A file may have other bytes than ours in the parts that are skipped. So the checksum is checked here, and then
    // becomes that of the data as we would write it.
    const bool isRight = data.mCrc == calcFileCrc(file, DATA_SIZE - 4);
    const u32 crc = calcDataCrc(data, version);
    data.mCrc = isRight ? crc : ~crc;
}

void encodeSlot(const GameSaveWriteBuffer& slot, void* file) {
    GameSaveWriteBuffer& buffer = const_cast<GameSaveWriteBuffer&>(slot);
    const GameSaveDataHeader& header = *buffer.GetGameSaveDataHeader();
    encodeHeader(header, file);
    encodeData(*buffer.GetGameSaveData(), static_cast<u8*>(file) + HEADER_SIZE, header.mVersion);
}

void encodeUserData(const atn::net::UserData& user, void* file) {
    Archive ar = Archive::writer(file);
    visitUserData(ar, const_cast<atn::net::UserData&>(user));
    ar.expect(USER_DATA_SIZE);
}

void decodeUserData(atn::net::UserData& user, const void* file) {
    Archive ar = Archive::reader(file);
    visitUserData(ar, user);
}

// Like the header, the record has no bytes that get lost on the way.
u32 calcUserDataCheckSum(const atn::net::UserData& user) {
    u8 file[USER_DATA_SIZE];
    encodeUserData(user, file);
    return calcFileCrc(file, USER_DATA_CRC_OFFSET);
}

void swapSystemData(GameSystemSaveData& data) {
    static_assert(sizeof(GameSystemSaveData) == SYSTEM_SIZE);
    be_swap_in_place<u32>(&data.mChapterNo);
    be_swap_in_place<u32>(&data.mUnk04);
    be_swap_in_place<u16>(&data.mSaveSlot);
    be_swap_in_place<u16>(&data.mFlags);
}

void swapBanner(NANDBanner& banner) {
    static_assert(sizeof(NANDBanner) == 0xF0A0 && offsetof(NANDBanner, bannerTexture) == 0xA0);
    be_swap_in_place<u32>(&banner.magic);
    be_swap_in_place<u32>(&banner.flags);
    be_swap_in_place<u16>(&banner.iconSpeed);
    be_swap_in_place<u16>(banner.title, NAND_BANNER_TITLE_MAX);
    be_swap_in_place<u16>(banner.subtitle, NAND_BANNER_TITLE_MAX);
}

}  // namespace save
}  // namespace tns
