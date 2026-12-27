// EA iSND mixer: the constant tables.
#include "audio/EaSoundMixerInternal.h"

namespace isnd {

// clang-format off
const uint8_t kPitchTable[256] = {
    0, 1, 2, 2, 3, 4, 4, 5, 6, 7, 7, 8, 9, 9, 10, 11, 12, 12, 13, 14,
    14, 15, 16, 17, 17, 18, 19, 20, 20, 21, 22, 23, 23, 24, 25, 26, 26, 27, 28, 29,
    30, 30, 31, 32, 33, 33, 34, 35, 36, 37, 37, 38, 39, 40, 41, 41, 42, 43, 44, 45,
    45, 46, 47, 48, 49, 50, 50, 51, 52, 53, 54, 55, 55, 56, 57, 58, 59, 60, 61, 61,
    62, 63, 64, 65, 66, 67, 67, 68, 69, 70, 71, 72, 73, 74, 75, 75, 76, 77, 78, 79,
    80, 81, 82, 83, 84, 85, 86, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95, 96, 97, 98,
    99, 100, 101, 102, 103, 104, 105, 106, 107, 108, 108, 109, 110, 111, 112, 113, 114, 115, 116, 117,
    119, 120, 121, 122, 123, 124, 125, 126, 127, 128, 129, 130, 131, 132, 133, 134, 135, 136, 137, 138,
    139, 140, 142, 143, 144, 145, 146, 147, 148, 149, 150, 151, 152, 154, 155, 156, 157, 158, 159, 160,
    161, 163, 164, 165, 166, 167, 168, 169, 171, 172, 173, 174, 175, 176, 178, 179, 180, 181, 182, 183,
    185, 186, 187, 188, 189, 191, 192, 193, 194, 196, 197, 198, 199, 200, 202, 203, 204, 205, 207, 208,
    209, 210, 212, 213, 214, 216, 217, 218, 219, 221, 222, 223, 225, 226, 227, 229, 230, 231, 232, 234,
    235, 236, 238, 239, 240, 242, 243, 245, 246, 247, 249, 250, 251, 253, 254, 255,
};

// 1 stands for a number of channels that the library doesn't place itself.
const uint8_t kDefaultAzimuths[4][kMaxChannels][kMaxChannels] = {
    { // kPanMono
        {0, 1, 1, 1, 1, 1},
        {0, 0, 1, 1, 1, 1},
        {1, 1, 1, 1, 1, 1},
        {0, 0, 0, 0, 1, 1},
        {1, 1, 1, 1, 1, 1},
        {0, 0, 0, 0, 0, 0},
    },
    { // kPanStereo
        {0, 1, 1, 1, 1, 1},
        {192, 64, 1, 1, 1, 1},
        {1, 1, 1, 1, 1, 1},
        {192, 64, 192, 64, 1, 1},
        {1, 1, 1, 1, 1, 1},
        {192, 0, 64, 192, 64, 0},
    },
    { // kPanQuad
        {0, 1, 1, 1, 1, 1},
        {224, 32, 1, 1, 1, 1},
        {1, 1, 1, 1, 1, 1},
        {224, 32, 160, 96, 1, 1},
        {1, 1, 1, 1, 1, 1},
        {224, 0, 32, 160, 96, 0},
    },
    { // kPan5Point1
        {0, 1, 1, 1, 1, 1},
        {224, 32, 1, 1, 1, 1},
        {1, 1, 1, 1, 1, 1},
        {224, 32, 160, 96, 1, 1},
        {1, 1, 1, 1, 1, 1},
        {224, 0, 32, 160, 96, 0},
    },
};

constexpr int8_t kNoSpeaker = -128;
const int8_t kSpeakerOrder[kMaxChannels + 1][kMaxChannels] = {
    {kNoSpeaker, kNoSpeaker, kNoSpeaker, kNoSpeaker, kNoSpeaker, kNoSpeaker},
    {kNoSpeaker, kNoSpeaker, kNoSpeaker, kNoSpeaker, kNoSpeaker, kNoSpeaker},
    {2, 1, kNoSpeaker, kNoSpeaker, kNoSpeaker, kNoSpeaker},
    {kNoSpeaker, kNoSpeaker, kNoSpeaker, kNoSpeaker, kNoSpeaker, kNoSpeaker},
    {2, 4, 3, 1, kNoSpeaker, kNoSpeaker},
    {kNoSpeaker, kNoSpeaker, kNoSpeaker, kNoSpeaker, kNoSpeaker, kNoSpeaker},
    {0, 2, 4, 3, 1, 5},
};

const uint8_t kEffectPorts[kMaxChannels][kMaxChannels][kMaxChannels] = {
    { // layout for 1
        {1, 0, 0, 0, 0, 0},
        {1, 0, 0, 0, 0, 0},
        {1, 0, 0, 0, 0, 0},
        {1, 0, 0, 0, 0, 0},
        {1, 0, 0, 0, 0, 0},
        {1, 0, 0, 0, 0, 0},
    },
    { // layout for 2
        {0, 0, 0, 0, 0, 0},
        {1, 2, 0, 0, 0, 0},
        {1, 3, 0, 0, 0, 0},
        {1, 3, 0, 0, 0, 0},
        {1, 4, 0, 0, 0, 0},
        {1, 4, 0, 0, 0, 0},
    },
    { // layout for 3
        {0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0},
        {1, 2, 3, 0, 0, 0},
        {1, 0, 3, 0, 0, 0},
        {2, 1, 4, 0, 0, 0},
        {2, 1, 4, 0, 0, 0},
    },
    { // layout for 4
        {0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0},
        {1, 2, 3, 4, 0, 0},
        {1, 3, 4, 5, 0, 0},
        {1, 3, 4, 5, 0, 0},
    },
    { // layout for 5
        {0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0},
        {1, 2, 3, 4, 5, 0},
        {1, 2, 3, 4, 5, 0},
    },
    { // layout for 6
        {0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0},
        {0, 0, 0, 0, 0, 0},
        {1, 2, 3, 4, 5, 6},
    },
};

const uint8_t kEffectCopies[kMaxChannels][kMaxChannels][kMaxChannels][kMaxChannels] = {
    { // layout for 1
        {},
        {{2}},
        {{2, 3}},
        {{2, 3, 4}},
        {{2, 3, 4, 5}},
        {{2, 3, 4, 5, 6}},
    },
    { // layout for 2
        {},
        {},
        {{2}},
        {{2}, {}, {4}},
        {{2, 3}, {}, {}, {5}},
        {{2, 3}, {}, {}, {5}},
    },
    { // layout for 3
        {},
        {},
        {},
        {{2}, {}, {4}},
        {{}, {3}, {}, {5}},
        {{}, {3}, {}, {5}},
    },
    { // layout for 4
        {},
        {},
        {},
        {},
        {{2}},
        {{2}},
    },
    { // layout for 5
        {},
        {},
        {},
        {},
        {},
        {},
    },
    { // layout for 6
        {},
        {},
        {},
        {},
        {},
        {},
    },
};
// clang-format on

const int kEffectNodeSizes[kEffectNodeTypes] = {
    sizeof(BusInputNode), sizeof(OnePoleNode), sizeof(FirNode),     sizeof(FirNode), sizeof(FirNode),
    sizeof(ResonatorNode), sizeof(GainNode),   sizeof(AllpassNode), sizeof(SumNode), sizeof(SplitNode),
};
const int kEffectRecordSizes[kEffectNodeTypes] = {4, 8, 4, 4, 8, 8, 4, 8, 4, 4};
const uint32_t kEffectTableOffsets[kEffectTables] = {0xf22d0e56, 0x883126e9, 0xc624dd2f,
                                                     0x0702c49c, 0x9e353f7d, 0x6fdf3b64};

} // namespace isnd
