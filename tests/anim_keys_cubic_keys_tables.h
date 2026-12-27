#pragma once
// Our compiler's tables of nGZSceneDBAnim::cSharedChannelCubicKeys (real C++ inheritance since lane 261122l), recorded
// as the image's: our constructor stores them where the image's stores 0xe630ec (+0), 0xe6325c (the vbptr at +4),
// 0xe63100 (the keys face) and 0xe631e8 (the cISharedChannel face). The cubic tests map our side's words back before
// comparing; cSharedChannel's own tables (left by our base destructor) map too.
#include "anim_keys_shared_channel_tables.h"
#include "vtable_faces.h"

#include <cstdint>
#include <cstring>
#include <initializer_list>

#define CUBIC_KEYS_TABLES(X)                                                                                           \
    X(CubicVt, "??_7cSharedChannelCubicKeys@nGZSceneDBAnim@@6BcSharedChannel@1@@", 0xe630ec)                          \
    X(CubicKeysVt, "??_7cSharedChannelCubicKeys@nGZSceneDBAnim@@6B@", 0xe63100)                                       \
    X(CubicFaceVt, "??_7cSharedChannelCubicKeys@nGZSceneDBAnim@@6BcISharedChannel@1@@", 0xe631e8)                     \
    X(CubicVb, "??_8cSharedChannelCubicKeys@nGZSceneDBAnim@@7B@", 0xe6325c)

namespace cubic_keys_tables {

VTFACES_TABLES(CUBIC_KEYS_TABLES);

// The image's table for one of our cubic or cSharedChannel table words, else the word.
inline uint32_t VtWord(uint32_t w) { return VTFACES_MAP(CUBIC_KEYS_TABLES, w, shared_channel_tables::VtWord(w)); }

// The table words of an object (+0, the vbptr at +4 and the two faces it locates) as the image's. The faces' places
// are read from the vbtable before the vbptr itself is mapped.
inline void MapTables(uint8_t *object)
{
    int32_t faceAt, keysAt;
    const int32_t *vb = *reinterpret_cast<const int32_t *const *>(object + 4);
    std::memcpy(&faceAt, vb + 1, 4);
    std::memcpy(&keysAt, vb + 2, 4);
    for (uint8_t *at : {object, object + 4, object + 4 + faceAt, object + 4 + keysAt}) {
        uint32_t w;
        std::memcpy(&w, at, 4);
        w = VtWord(w);
        std::memcpy(at, &w, 4);
    }
}

} // namespace cubic_keys_tables
