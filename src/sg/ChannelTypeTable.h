#pragma once
#include "game/owned.h"

#include <cstdint>

// The table of the six channel type singletons (lane 261210e; RVAs are 1.18.0.187). Each word is a singleton's
// cIChannelType face (sg/cChannelType.h), filled on first use in the order F1, F3, F4, Q,
// XYZ, F2 (the order of the channel type field of a key table's flags, bits 22-24). The field has three bits, so the
// table is read up to word 7; the last two words are never filled.
namespace nGZSceneDBAnim {

class cIChannelType;

struct ChannelTypeTable {
    cIChannelType *types[8] = {};
};

// The image's 31-word channel-type-id table (0x1069a90, read by 0xa2db40 and 0xa2e050, never written; words 20-30 are
// 0). The five index bits reach one word past it, the all-ones sentinel that follows. All 32 words were byte-checked
// against 0x1069a90..0x1069b0f; nothing in the image writes them.
inline constexpr uint32_t kChannelWords[32] = {
    0x9b5b3506, 0xfb5b3383, 0x69c7eb40, 0xe9c7f1a6, 0xe9c7f1ad, 0x6b312a30, 0x9f5fdb0, 0x9f5fdb6,
    0x9f5fdbc,  0x9f5fdc0,  0x8c798726, 0xe9d24d51, 0x69de427a, 0x29de3049, 0x49de5331, 0x29de5328,
    0x4d40c014, 0x4d40c00f, 0x49e37821, 0xb73235d7, 0,          0,          0,          0,          0,          0,
    0,          0,          0,          0,          0,          0xffffffff,
};

// 0xa32560 (cdecl, no result): builds the six singletons and stores their faces, once (the first word not yet set).
void __cdecl FillChannelTypeTable();
// 0xa2db80 (cdecl): fills the table if needed and returns word `index` (0-7).
cIChannelType *__cdecl ChannelTypeAt(uint8_t index);
// 0xa2db40 (cdecl): index of `word` in the 31-entry table kChannelWords[0..30] (0x1f when absent).
uint32_t __cdecl ChannelWordIndex(uint32_t word);
// 0xa2e050 (cdecl): word at `index` in kChannelWords[0..31].
uint32_t __cdecl ChannelWordAt(uint8_t index);
// 0xa2dba0 (cdecl): fills the table if needed and returns index of `type` in types[0..6] (7 when absent).
uint32_t __cdecl ChannelTypeIndex(const cIChannelType *type);

} // namespace nGZSceneDBAnim

TS2_OWNED_STATIC(nGZSceneDBAnim::ChannelTypeTable, 10f5ea4);
