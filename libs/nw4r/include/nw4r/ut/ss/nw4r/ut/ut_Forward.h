#ifndef NW4R_UT_FORWARD_H
#define NW4R_UT_FORWARD_H
#include "nw4r/ut/ut_common.h"
namespace nw4r {
namespace ut {
namespace detail {
struct RuntimeTypeInfo;
struct ResFontBase;
} // namespace detail
template <typename T>
struct AutoLock;
struct AutoInterruptLock;
struct BinaryBlockHeader;
struct BinaryFileHeader;
struct CharStrmReader;
struct CharWidths;
struct CharWriter;
struct Color;
struct DvdFileStream;
struct DvdLockedFileStream;
struct FileStream;
struct Font;
struct Glyph;
struct IOStream;
template <typename T, ptrdiff_t Ofs>
struct LinkList;
struct List;
struct NandFileStream;
template <typename T>
struct PrintContext;
struct Rect;
struct ResFont;
struct RomFont;
template <typename T>
struct TagProcessorBase;
template <typename T>
struct TextWriterBase;
} // namespace ut
namespace math {
struct VEC2;
struct VEC3;
struct MTX33;
struct MTX34;
struct MTX44;
struct QUAT;
struct PLANE;
struct AABB;
struct FRUSTUM;
} // namespace math
} // namespace nw4r
#endif
