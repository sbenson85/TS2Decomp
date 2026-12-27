// The channel types' and cChannelData's tables (src/sg/cChannelType.h, src/sg/cChannelData.h; real classes since lane
// 261211d): our compiler's vtables and vbtables named for the linker, each with the image's table of the same face, so a
// dump maps our words to the image's (tests/vtable_faces.h). tests/anim_channels_types.cpp registers them as vtable
// pairs (tests/vt_pairs.h), so the callers' tests that build these objects compare them the same way.
//
// Per F type three vtables (primary +0, persist face +0x14, type face +0x1c) and three vbtables (the object's +4, the
// type face's +0x20, the cIChannelTypeF<n> part's +0x24); XYZ and Q a fourth vbtable (their own part's, +0x28).
// cChannelData: vtables +0, the persist face +0x1c and the data face +0x24; vbtables +4 and the data face's +0x28.
#pragma once
#include "vt_pairs.h"
#include "vtable_faces.h"

#include <cstring>
#include <vector>

#define AN_CHANNEL_F_TABLES(X, n, m, vt, vbt)                                                                            \
    X(TypeF##n##Vt, "??_7?$cChannelTypeF@$0" #m "@nGZSceneDBAnim@@6B@", vt)                                               \
    X(TypeF##n##VtPersist, "??_7?$cChannelTypeF@$0" #m "@nGZSceneDBAnim@@6BcIGZPersistSerializable2@@@", vt + 0xc)        \
    X(TypeF##n##VtFace, "??_7?$cChannelTypeF@$0" #m "@nGZSceneDBAnim@@6BcIChannelType@1@@", vt + 0x28)                    \
    X(TypeF##n##Vbt, "??_8?$cChannelTypeF@$0" #m "@nGZSceneDBAnim@@7B@", vbt)                                             \
    X(TypeF##n##VbtFace, "??_8?$cChannelTypeF@$0" #m "@nGZSceneDBAnim@@7BcIChannelType@1@@", vbt + 0x10)                  \
    X(TypeF##n##VbtPart, "??_8?$cChannelTypeF@$0" #m "@nGZSceneDBAnim@@7B?$cIChannelTypeF@$0" #m "@1@@", vbt + 0x18)

#define AN_CHANNEL_D_TABLES(X, name, base, m, part, vt, vbt)                                                             \
    X(Type##name##Vt, "??_7cChannelType" #name "@nGZSceneDBAnim@@6B@", vt)                                                \
    X(Type##name##VtPersist, "??_7cChannelType" #name "@nGZSceneDBAnim@@6BcIGZPersistSerializable2@@@", vt + 0xc)         \
    X(Type##name##VtFace, "??_7cChannelType" #name "@nGZSceneDBAnim@@6BcIChannelType@1@@", vt + 0x28)                     \
    X(Type##name##Vbt, "??_8cChannelType" #name "@nGZSceneDBAnim@@7B?$cChannelTypeF@$0" #m "@1@@", vbt)                   \
    X(Type##name##VbtFace, "??_8cChannelType" #name "@nGZSceneDBAnim@@7BcIChannelType@1@@", vbt + 0x14)                   \
    X(Type##name##VbtPart, "??_8cChannelType" #name "@nGZSceneDBAnim@@7B?$cIChannelTypeF@$0" #m "@1@@", vbt + 0x1c)       \
    X(Type##name##VbtOwn, "??_8cChannelType" #name "@nGZSceneDBAnim@@7B" #part "@1@@", vbt + 0x28)

#define AN_CHANNEL_TYPE_TABLES(X)                                                                                        \
    AN_CHANNEL_F_TABLES(X, 1, 0, 0xe626e0, 0xe6271c)                                                                     \
    AN_CHANNEL_F_TABLES(X, 2, 1, 0xe62788, 0xe627c4)                                                                     \
    AN_CHANNEL_F_TABLES(X, 3, 2, 0xe62830, 0xe6286c)                                                                     \
    AN_CHANNEL_F_TABLES(X, 4, 3, 0xe628d8, 0xe62914)                                                                     \
    AN_CHANNEL_D_TABLES(X, XYZ, F3, 2, cIChannelTypeXYZ, 0xe62990, 0xe629cc)                                             \
    AN_CHANNEL_D_TABLES(X, Q, F4, 3, cIChannelTypeQ, 0xe62a60, 0xe62a9c)

#define AN_CHANNEL_DATA_TABLES(X)                                                                                        \
    X(DataVt, "??_7cChannelData@nGZSceneDBAnim@@6B@", 0xe62cfc)                                                          \
    X(DataVtPersist, "??_7cChannelData@nGZSceneDBAnim@@6BcIGZPersistSerializable2@@@", 0xe62d04)                         \
    X(DataVtFace, "??_7cChannelData@nGZSceneDBAnim@@6BcIChannelData@1@@", 0xe62d20)                                      \
    X(DataVbt, "??_8cChannelData@nGZSceneDBAnim@@7B01@@", 0xe62d44)                                                      \
    X(DataVbtFace, "??_8cChannelData@nGZSceneDBAnim@@7BcIChannelData@1@@", 0xe62d50)

#define AN_CHANNEL_TABLES(X) AN_CHANNEL_TYPE_TABLES(X) AN_CHANNEL_DATA_TABLES(X)
VTFACES_TABLES(AN_CHANNEL_TABLES);

namespace anchan {

// The image's table for one of ours (these, or another registered pair such as the cRZString of a type name), else the
// word as it is.
inline uint32_t MapWord(uint32_t w) { return VTFACES_MAP(AN_CHANNEL_TABLES, w, vtpair::ToGame(w)); }

// `bytes` of words at `at`, ours mapped to the image's.
inline void MappedWords(std::vector<uint32_t> &blob, const void *at, size_t bytes)
{
    for (size_t i = 0; i + 4 <= bytes; i += 4) {
        uint32_t w;
        std::memcpy(&w, static_cast<const uint8_t *>(at) + i, 4);
        blob.push_back(MapWord(w));
    }
}

} // namespace anchan
