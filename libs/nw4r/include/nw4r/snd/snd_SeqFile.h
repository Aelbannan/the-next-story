#ifndef NW4R_SND_SEQ_FILE_H
#define NW4R_SND_SEQ_FILE_H
#include <nw4r/types_nw4r.h>

#include <nw4r/ut.h>

#include <cstddef>

namespace nw4r {
namespace snd {
namespace detail {

/******************************************************************************
 *
 * RSEQ binary layout
 *
 ******************************************************************************/
namespace SeqFile {

struct Header {
    ut::BinaryFileHeader fileHeader; // at 0x0
    be_u32 dataBlockOffset;          // at 0x10
    be_u32 dataBlockSize;            // at 0x14
    be_u32 labelBlockOffset;         // at 0x18
    be_u32 labelBlockSize;           // at 0x1C
};

struct LabelInfo {
    be_u32 offset;   // at 0x0
    be_u32 nameLen;  // at 0x4
    char name[1]; // at 0x8
};

struct LabelBlock {
    ut::BinaryBlockHeader blockHeader; // at 0x0
    Util::Table<be_u32> labelInfoTable;   // at 0x8
};

struct DataBlock {
    ut::BinaryBlockHeader blockHeader; // at 0x0
    be_u32 baseOffset;                 // at 0x8
};

static_assert(sizeof(Header) == 0x20);
static_assert(offsetof(LabelInfo, name) == 0x8);
static_assert(offsetof(LabelBlock, labelInfoTable) == 0x8);
static_assert(offsetof(DataBlock, baseOffset) == 0x8);

} // namespace SeqFile

/******************************************************************************
 *
 * SeqFileReader
 *
 ******************************************************************************/
class SeqFileReader {
public:
    static const u32 SIGNATURE = FOURCC('R', 'S', 'E', 'Q');
    static const int VERSION = NW4R_VERSION(1, 0);

public:
    explicit SeqFileReader(const void* pSeqBin);

    static bool IsValidFileHeader(const void* pSeqBin);

    const void* GetBaseAddress() const;
    bool ReadOffsetByLabel(const char* pLabel, u32* pOffset) const;

private:
    const SeqFile::Header* mHeader;       // at 0x0
    const SeqFile::DataBlock* mDataBlock; // at 0x4
};

} // namespace detail
} // namespace snd
} // namespace nw4r

#endif
