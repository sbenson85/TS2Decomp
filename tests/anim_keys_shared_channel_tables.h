#pragma once
// Our compiler's tables of nGZSceneDBAnim::cSharedChannel (real C++ inheritance since lane 261122l), recorded as the
// image's: our base constructor and destructor store them where the image's store 0xe623e4 / 0xe623f4. The family's
// tests map our side's words back before comparing.
#include "vtable_faces.h"

#include <cstdint>
#include <cstring>
#include <initializer_list>

#define SHARED_CHANNEL_TABLES(X)                                                                                       \
    X(ChannelVt, "??_7cSharedChannel@nGZSceneDBAnim@@6B01@@", 0xe623e4)                                                \
    X(ChannelFaceVt, "??_7cSharedChannel@nGZSceneDBAnim@@6BcISharedChannel@1@@", 0xe623f4)

namespace shared_channel_tables {

VTFACES_TABLES(SHARED_CHANNEL_TABLES);

inline uint32_t VtWord(uint32_t w) { return VTFACES_MAP(SHARED_CHANNEL_TABLES, w, w); }

// The two vtable words of an object (its +0 and its face at +4 + vbtable word 1) as the image's.
inline void MapTables(uint8_t *object)
{
    int32_t faceAt;
    std::memcpy(&faceAt, *reinterpret_cast<const int32_t *const *>(object + 4) + 1, 4);
    for (uint8_t *at : {object, object + 4 + faceAt}) {
        uint32_t w;
        std::memcpy(&w, at, 4);
        w = VtWord(w);
        std::memcpy(at, &w, 4);
    }
}

} // namespace shared_channel_tables
