#pragma once
// Our compiler's tables of nGZSceneDBAnim::cSharedChannelUniformFrames (real C++ inheritance since lane 261122l),
// recorded as the image's: our constructor stores them where the image's stores 0xe6339c (+0), 0xe63444 (the vbptr at
// +4), 0xe633ac (the cISharedChannel face), 0xe63424 (the list face) and 0xe63450 (the list interface's vbptr at
// +0xa0). The uniform-frames tests map our side's words back before comparing; cSharedChannel's own tables (left by our
// base destructor) map too.
#include "anim_keys_shared_channel_tables.h"
#include "vtable_faces.h"

#include <cstdint>
#include <cstring>
#include <initializer_list>

#define UNIFORM_FRAMES_TABLES(X)                                                                                       \
    X(UfVt, "??_7cSharedChannelUniformFrames@nGZSceneDBAnim@@6BcSharedChannel@1@@", 0xe6339c)                                   \
    X(UfFaceVt, "??_7cSharedChannelUniformFrames@nGZSceneDBAnim@@6BcISharedChannel@1@@", 0xe633ac)                   \
    X(UfListVt, "??_7cSharedChannelUniformFrames@nGZSceneDBAnim@@6BcISharedChannelUniformFrames@1@@", 0xe63424)      \
    X(UfVb, "??_8cSharedChannelUniformFrames@nGZSceneDBAnim@@7BcSharedChannel@1@@", 0xe63444)                                   \
    X(UfListVb, "??_8cSharedChannelUniformFrames@nGZSceneDBAnim@@7BcISharedChannelUniformFrames@1@@", 0xe63450)

namespace uniform_frames_tables {

VTFACES_TABLES(UNIFORM_FRAMES_TABLES);

// The image's table for one of our uniform-frames or cSharedChannel table words, else the word.
inline uint32_t VtWord(uint32_t w) { return VTFACES_MAP(UNIFORM_FRAMES_TABLES, w, shared_channel_tables::VtWord(w)); }

// The table words of an object (+0, the vbptr at +4, the two faces it locates and the list interface's vbptr after
// the list face) as the image's. The places are read from the vbtable before the vbptr itself is mapped. Words that
// are not ours stay as they are.
inline void MapTables(uint8_t *object)
{
    int32_t faceAt, listAt;
    const int32_t *vb = *reinterpret_cast<const int32_t *const *>(object + 4);
    std::memcpy(&faceAt, vb + 1, 4);
    std::memcpy(&listAt, vb + 2, 4);
    for (uint8_t *at : {object, object + 4, object + 4 + faceAt, object + 4 + listAt, object + 8 + listAt}) {
        uint32_t w;
        std::memcpy(&w, at, 4);
        w = VtWord(w);
        std::memcpy(at, &w, 4);
    }
}

} // namespace uniform_frames_tables
