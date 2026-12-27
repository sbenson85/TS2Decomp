#pragma once
// Our compiler's tables of nGZSceneDBAnim::cSharedChannelFunctionHair (real C++ inheritance since lane 261122r),
// recorded as the image's: our constructor stores them where the image's stores 0xe63560 (+0), 0xe63640 (the vbptr at
// +4), 0xe63570 (the cISharedChannel face), 0xe635e8 (the cISharedChannelFunction face), 0xe63650 (its vbptr),
// 0xe635f0 (the hair face) and 0xe63658 (its vbptr). The FunctionHair tests map our side's words back before
// comparing; cSharedChannel's own tables (left by our base destructor) map too. MSVC 14.40 names the hair face's table and
// the primary vbtable without a qualifier (`6B@`, `7B@`; checked with dumpbin), the primary vtable after cSharedChannel.
#include "anim_keys_shared_channel_tables.h"
#include "vtable_faces.h"

#include <cstdint>
#include <cstring>

#define FUNCTION_HAIR_TABLES(X)                                                                                        \
    X(FhVt, "??_7cSharedChannelFunctionHair@nGZSceneDBAnim@@6BcSharedChannel@1@@", 0xe63560)                           \
    X(FhFaceVt, "??_7cSharedChannelFunctionHair@nGZSceneDBAnim@@6BcISharedChannel@1@@", 0xe63570)                      \
    X(FhFunctionVt, "??_7cSharedChannelFunctionHair@nGZSceneDBAnim@@6BcISharedChannelFunction@1@@", 0xe635e8)          \
    X(FhHairVt, "??_7cSharedChannelFunctionHair@nGZSceneDBAnim@@6B@", 0xe635f0)                                        \
    X(FhVb, "??_8cSharedChannelFunctionHair@nGZSceneDBAnim@@7B@", 0xe63640)                                            \
    X(FhFunctionVb, "??_8cSharedChannelFunctionHair@nGZSceneDBAnim@@7BcISharedChannelFunction@1@@", 0xe63650)          \
    X(FhHairVb, "??_8cSharedChannelFunctionHair@nGZSceneDBAnim@@7BcISharedChannelFunctionHair@1@@", 0xe63658)

namespace function_hair_tables {

VTFACES_TABLES(FUNCTION_HAIR_TABLES);

// The image's table for one of our FunctionHair or cSharedChannel table words, else the word.
inline uint32_t VtWord(uint32_t w) { return VTFACES_MAP(FUNCTION_HAIR_TABLES, w, shared_channel_tables::VtWord(w)); }

// The table words of an object (+0, the vbptr at +4, the three faces it locates and the vbptrs after the function
// and hair faces) as the image's. The places are read from the vbtable before the vbptr itself is mapped. Words that
// are not ours stay as they are.
inline void MapTables(uint8_t *object)
{
    int32_t faceAt, functionAt, hairAt;
    const int32_t *vb = *reinterpret_cast<const int32_t *const *>(object + 4);
    std::memcpy(&faceAt, vb + 1, 4);
    std::memcpy(&functionAt, vb + 2, 4);
    std::memcpy(&hairAt, vb + 3, 4);
    for (uint8_t *at : {object, object + 4, object + 4 + faceAt, object + 4 + functionAt, object + 8 + functionAt,
                        object + 4 + hairAt, object + 8 + hairAt}) {
        uint32_t w;
        std::memcpy(&w, at, 4);
        w = VtWord(w);
        std::memcpy(at, &w, 4);
    }
}

} // namespace function_hair_tables
