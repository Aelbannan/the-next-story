#include <nw4r/snd.h>

namespace nw4r {
namespace snd {
namespace detail {

// Wave archive (RWAR). The names of these structures are descriptive.
namespace WaveArchiveFile {

struct Header {
    ut::BinaryFileHeader fileHeader; // at 0x0
    u32 tableBlockOffset;            // at 0x10
    u32 tableBlockSize;              // at 0x14
    u32 dataBlockOffset;             // at 0x18
    u32 dataBlockSize;               // at 0x1C
};

struct TableItem {
    Util::DataRef<const void> waveRef; // at 0x0
    u32 waveSize;                      // at 0x8
};

struct TableBlock {
    ut::BinaryBlockHeader blockHeader; // at 0x0
    u32 count;                         // at 0x8
    TableItem items[1];                // at 0xC
};

} // namespace WaveArchiveFile

inline bool
WaveArchiveReader::IsValidFileHeader(const ut::BinaryFileHeader* pFileHeader) {
    if (pFileHeader->signature != SIGNATURE) {
        return false;
    }

    if (pFileHeader->version < NW4R_VERSION(1, 0)) {
        return false;
    }

    if (pFileHeader->version > VERSION) {
        return false;
    }

    return true;
}

WaveArchiveReader::WaveArchiveReader(const void* pData)
    : mFileStart(NULL), mWaveData(NULL) {
    if (!IsValidFileHeader(static_cast<const ut::BinaryFileHeader*>(pData))) {
        return;
    }

    const WaveArchiveFile::Header* pHeader =
        static_cast<const WaveArchiveFile::Header*>(pData);
    const void* pTableBlock =
        ut::AddOffsetToPtr(pHeader, pHeader->tableBlockOffset);
    const void* pDataBlock =
        ut::AddOffsetToPtr(pHeader, pHeader->dataBlockOffset);

    mFileStart = pTableBlock;
    mWaveData = pDataBlock;
}

const void* WaveArchiveReader::GetWaveFile(int index) const {
    if (mFileStart == NULL) {
        return NULL;
    }
    if (mWaveData == NULL) {
        return NULL;
    }
    if (index < 0) {
        return NULL;
    }

    const WaveArchiveFile::TableBlock* pBlock =
        static_cast<const WaveArchiveFile::TableBlock*>(mFileStart);

    if (static_cast<u32>(index) >= pBlock->count) {
        return NULL;
    }

    const WaveArchiveFile::TableItem& item = pBlock->items[index];

    // Copy the DataRef into a local: this reproduces the retail stack spill.
    const Util::DataRef<const void> ref = item.waveRef;
    return Util::GetDataRefAddress0<const void>(ref, mWaveData);
}

WaveFileReader::WaveFileReader(const WaveFile::FileHeader* pFileHeader)
    : mWaveInfo(NULL) {
    const WaveFile::InfoBlock* pInfoBlock =
        static_cast<const WaveFile::InfoBlock*>(
            ut::AddOffsetToPtr(pFileHeader, pFileHeader->infoBlockOffset));

    if (pInfoBlock == NULL) {
        return;
    }

    mWaveInfo = &pInfoBlock->waveInfo;
}

WaveFileReader::WaveFileReader(const WaveFile::WaveInfo* pWaveInfo)
    : mWaveInfo(pWaveInfo) {}

bool WaveFileReader::ReadWaveInfo(WaveInfo* pWaveInfo,
                                  const void* pWaveAddr) const {
    NW4R_ASSERT_PTR(mWaveInfo);

    SampleFormat sampleFormat =
        GetSampleFormatFromWaveFileFormat(mWaveInfo->format);

    pWaveInfo->sampleFormat = sampleFormat;
    pWaveInfo->numChannels = mWaveInfo->numChannels;
    pWaveInfo->sampleRate =
        (mWaveInfo->sampleRate24 << 16) + mWaveInfo->sampleRate;
    pWaveInfo->loopFlag = mWaveInfo->loopFlag;
    pWaveInfo->loopStart = AxVoice::GetSampleByDspAddress(
        NULL, mWaveInfo->loopStart, sampleFormat);
    pWaveInfo->loopEnd = AxVoice::GetSampleByDspAddress(
        NULL, mWaveInfo->loopEnd, sampleFormat) + 1;

    const u32* pChannelInfoOffset = static_cast<const u32*>(
        ut::AddOffsetToPtr(mWaveInfo, mWaveInfo->channelInfoTableOffset));

    for (int i = 0; i < mWaveInfo->numChannels; i++) {
        if (i >= CHANNEL_MAX) {
            continue;
        }

        ChannelParam& rParam = pWaveInfo->channelParam[i];

        const WaveFile::WaveChannelInfo* pChannelInfo =
            static_cast<const WaveFile::WaveChannelInfo*>(
                ut::AddOffsetToPtr(mWaveInfo, pChannelInfoOffset[i]));

        if (pChannelInfo->adpcmOffset != 0) {
            const WaveFile::AdpcmParamSet* pParamSet =
                static_cast<const WaveFile::AdpcmParamSet*>(
                    ut::AddOffsetToPtr(mWaveInfo, pChannelInfo->adpcmOffset));

            rParam.adpcmParam = pParamSet->adpcmParam;
            rParam.adpcmLoopParam = pParamSet->adpcmLoopParam;
        }

        rParam.dataAddr = const_cast<void*>(
            GetWaveDataAddress(pChannelInfo, pWaveAddr));
    }

    return true;
}

const void*
WaveFileReader::GetWaveDataAddress(const WaveFile::WaveChannelInfo* pInfo,
                                   const void* pWaveAddr) const {
    NW4R_ASSERT_PTR(mWaveInfo);
    NW4R_ASSERT_PTR(pInfo);

    const void* pWaveDataAddress = NULL;
    bool offsetIsDataBlock = pWaveAddr == NULL;

    if (pWaveAddr == NULL) {
        pWaveAddr = mWaveInfo;
    }

    switch (mWaveInfo->dataType) {
    case 0:
        pWaveDataAddress = ut::AddOffsetToPtr(pWaveAddr, mWaveInfo->dataOffset);

        if (offsetIsDataBlock) {
            pWaveDataAddress = ut::AddOffsetToPtr(pWaveDataAddress, 8);
        }
        break;

    case 1:
        pWaveDataAddress = reinterpret_cast<const void*>(mWaveInfo->dataOffset);
        break;

    default:
        return NULL;
    }

    pWaveDataAddress =
        ut::AddOffsetToPtr(pWaveDataAddress, pInfo->channelDataOffset);

    return pWaveDataAddress;
}

SampleFormat WaveFileReader::GetSampleFormatFromWaveFileFormat(u8 format) {
    switch (format) {
    case WaveFile::FORMAT_ADPCM:
        return SAMPLE_FORMAT_DSP_ADPCM;

    case WaveFile::FORMAT_PCM16:
        return SAMPLE_FORMAT_PCM_S16;

    case WaveFile::FORMAT_PCM8:
        return SAMPLE_FORMAT_PCM_S8;

    default:
        return SAMPLE_FORMAT_DSP_ADPCM;
    }
}

} // namespace detail
} // namespace snd
} // namespace nw4r
