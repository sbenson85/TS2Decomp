#pragma once
// Our compiler's tables of nTSSG::cChannelFunction and nTSSG::cSharedChannelFunction (lane 261124t; real C++
// inheritance), recorded as the image's (tests/vtable_faces.h). MSVC 14.40 names them (checked with dumpbin):
//   the instance: its primary `6B@` (0xdb5064), the cIGZUnknown face (0xdb506c), the cIChannelFunction face (0xdb507c),
//   the primary vbtable `7B0nGZSceneDBAnim@@@` (+4, 0xdb50a4), the nGZSceneDBAnim::cIChannelFunction part's (+0x48,
//   0xdb50b4) and the nTSSG part's `7BcIChannelFunction@1@@` (+0x4c, 0xdb50bc);
//   the shared half: its primary after cSharedChannel (0xdb5258), the cISharedChannel face (+0x8c, 0xdb5268), the
//   nGZSceneDBAnim::cISharedChannelFunction face (+0x94, 0xdb52e0), the nTSSG face `6B@` (+0xa0, 0xdb52e8), the vbtables
//   `7B@` (+4, 0xdb52f0), the function face's (+0x98, 0xdb5300) and the nTSSG face's (+0xa4, 0xdb5308).
// The bases' own tables (left by our base destructors) map through their headers' maps.
#include "anim_keys_shared_channel_tables.h"
#include "vtable_faces.h"

#include <cstdint>
#include <cstring>

#define NTS_FUNCTION_TABLES(X)                                                                                         \
    X(NtsFnVt, "??_7cChannelFunction@nTSSG@@6B@", 0xdb5064)                                                            \
    X(NtsFnVtUnknown, "??_7cChannelFunction@nTSSG@@6BcIGZUnknown@@@", 0xdb506c)                                        \
    X(NtsFnVtFace, "??_7cChannelFunction@nTSSG@@6BcIChannelFunction@nGZSceneDBAnim@@@", 0xdb507c)                      \
    X(NtsFnVb, "??_8cChannelFunction@nTSSG@@7B0nGZSceneDBAnim@@@", 0xdb50a4)                                           \
    X(NtsFnVbFace, "??_8cChannelFunction@nTSSG@@7BcIChannelFunction@nGZSceneDBAnim@@@", 0xdb50b4)                      \
    X(NtsFnVbNts, "??_8cChannelFunction@nTSSG@@7BcIChannelFunction@1@@", 0xdb50bc)                                     \
    X(NtsShVt, "??_7cSharedChannelFunction@nTSSG@@6BcSharedChannel@nGZSceneDBAnim@@@", 0xdb5258)                       \
    X(NtsShFaceVt, "??_7cSharedChannelFunction@nTSSG@@6BcISharedChannel@nGZSceneDBAnim@@@", 0xdb5268)                  \
    X(NtsShFunctionVt, "??_7cSharedChannelFunction@nTSSG@@6BcISharedChannelFunction@nGZSceneDBAnim@@@", 0xdb52e0)      \
    X(NtsShKindVt, "??_7cSharedChannelFunction@nTSSG@@6B@", 0xdb52e8)                                                  \
    X(NtsShVb, "??_8cSharedChannelFunction@nTSSG@@7B@", 0xdb52f0)                                                      \
    X(NtsShFunctionVb, "??_8cSharedChannelFunction@nTSSG@@7BcISharedChannelFunction@nGZSceneDBAnim@@@", 0xdb5300)      \
    X(NtsShKindVb, "??_8cSharedChannelFunction@nTSSG@@7BcISharedChannelFunction@1@@", 0xdb5308)

namespace nts_function_tables {

VTFACES_TABLES(NTS_FUNCTION_TABLES);

// The image's table for one of our nTSSG tables, else `otherwise`.
inline uint32_t OwnWord(uint32_t w, uint32_t otherwise) { return VTFACES_MAP(NTS_FUNCTION_TABLES, w, otherwise); }

// The image's table for one of our nTSSG tables or cSharedChannel's, else the word (the instance's tests add
// cChannelFunction's: tests/anim_channels_function_tables.h, which is not included here, its fixture being anfx's).
inline uint32_t VtWord(uint32_t w) { return OwnWord(w, shared_channel_tables::VtWord(w)); }

// The shared half's table words (+0, the vbptr at +4, the three faces it locates and the vbptrs after the function and
// kind faces) as the image's; the places are read from the vbtable before the vbptr itself is mapped.
inline void MapSharedTables(uint8_t *object)
{
    int32_t faceAt, functionAt, kindAt;
    const int32_t *vb = *reinterpret_cast<const int32_t *const *>(object + 4);
    std::memcpy(&faceAt, vb + 1, 4);
    std::memcpy(&functionAt, vb + 2, 4);
    std::memcpy(&kindAt, vb + 3, 4);
    for (uint8_t *at : {object, object + 4, object + 4 + faceAt, object + 4 + functionAt, object + 8 + functionAt,
                        object + 4 + kindAt, object + 8 + kindAt}) {
        uint32_t w;
        std::memcpy(&w, at, 4);
        w = VtWord(w);
        std::memcpy(at, &w, 4);
    }
}

// Slot `slot` of our compiler's table for the image's table `tableRva` (the instance's faces).
inline void *OwnSlot(uint32_t tableRva, unsigned slot)
{
    const void *table = nullptr;
    switch (tableRva) {
    case 0xdb5064: table = &VTF_NtsFnVt; break;
    case 0xdb506c: table = &VTF_NtsFnVtUnknown; break;
    case 0xdb507c: table = &VTF_NtsFnVtFace; break;
    }
    return table ? static_cast<void *const *>(table)[slot] : nullptr;
}

} // namespace nts_function_tables
