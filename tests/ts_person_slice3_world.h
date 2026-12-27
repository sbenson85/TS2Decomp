// The cTSPerson slice-3 test world (tests/ts_person_slice3.cpp, shared with tests/ts_person_slice4.cpp): the slice-3
// fakes (interactions, reaction objects, tokens, the framework and settings services, the routing aggregate), the game
// statics they read, and BuildSlice3, which plants the queues, the reaction vector, the token list and the object chains
// on the personworld (tests/ts_person_world.h).
#pragma once
#include "code_patch.h"
#include "difftest.h"
#include "ts_person_world.h"

#include "app/AppServices2.h"
#include "simantics/BconTable.h"

#include <cstdint>
#include <cstring>
#include <iterator>
#include <random>

namespace personslice3 {

using namespace personworld;
using tsworld::Rel;
using tsworld::World;

using Fn0 = uint32_t(__thiscall *)(void *);
using Fn1 = uint32_t(__thiscall *)(void *, uint32_t);
using Fn2 = uint32_t(__thiscall *)(void *, uint32_t, uint32_t);
using Fn3 = uint32_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t);
using FnPtr0 = void *(__thiscall *)(void *);
using FnPtr1 = void *(__thiscall *)(void *, uint32_t);

constexpr uint32_t kCases = 400;
constexpr uint32_t kByte = 0xff;
constexpr uint32_t kWord = 0xffff;
constexpr uint32_t kDword = 0xffffffffu;

// Face fields as world offsets (src/ts/cTSPerson.h).
constexpr size_t kPendingCell = kSub + 0x2a4;
constexpr size_t kActionCell = kSub + 0x2b8;
constexpr size_t kCurrentCell = kSub + 0x2cc;
constexpr size_t kPreviousCell = kSub + 0x2d0;
constexpr size_t kSelectedCell = kSub + 0x2d4;
constexpr size_t kReactionsCell = kSub + 0x2f0;
constexpr size_t kLearnedCell = kSub + 0x610;

// Slice-3 data in the world, after the fakes.
constexpr size_t kPendingMap = 0x1000; // 8 block pointers, then 8 blocks of 4 entries
constexpr size_t kPendingBlocks = 0x1020;
constexpr size_t kActionMap = 0x10a0;
constexpr size_t kActionBlocks = 0x10c0;
constexpr size_t kReactionArray = 0x1140; // up to 8 entries of 12 bytes
constexpr size_t kTokenList = 0x11c0;     // up to 6 token pointers
constexpr size_t kLearned = 0x1200;       // the learned behaviours (only its address is used: Collect is stood in for)

constexpr uint32_t kInteractionCount = 8;
constexpr uint32_t kReactionObjectCount = 4;
constexpr uint32_t kTokenCount = 4;
constexpr uint32_t kMapSize = 8;
constexpr uint32_t kNoObject = ~0u; // an interaction's extra-object word: none

// Game statics the slots read.
constexpr uint32_t kFrameworkCell = 0x10c9378;
constexpr uint32_t kGlobalsCache = 0x10cc288;
constexpr uint32_t kControllerCache = 0x10cc2a8;
constexpr uint32_t kRankLoaded = 0x10dac2b;
constexpr uint32_t kRankConstantsCell = 0x10dac50;
constexpr uint32_t kRankThresholdsCell = 0x10dac5c;

// Saves the statics above for a test and restores them after.
class Statics {
public:
    explicit Statics(difftest::Context &ctx) : ctx_(ctx)
    {
        for (uint32_t i = 0; i < std::size(kWords); ++i) saved_[i] = *ctx_.image.At<uint32_t>(kWords[i]);
        std::memcpy(rank_, ctx_.image.At<uint8_t>(kRankConstantsCell), sizeof(rank_));
        loaded_ = *ctx_.image.At<uint8_t>(kRankLoaded);
    }
    ~Statics()
    {
        for (uint32_t i = 0; i < std::size(kWords); ++i) *ctx_.image.At<uint32_t>(kWords[i]) = saved_[i];
        std::memcpy(ctx_.image.At<uint8_t>(kRankConstantsCell), rank_, sizeof(rank_));
        *ctx_.image.At<uint8_t>(kRankLoaded) = loaded_;
    }
    Statics(const Statics &) = delete;
    Statics &operator=(const Statics &) = delete;

private:
    static constexpr uint32_t kWords[] = {kFrameworkCell, kGlobalsCache, kControllerCache};
    difftest::Context &ctx_;
    uint32_t saved_[std::size(kWords)];
    uint8_t rank_[0x14]; // 0x10dac50..0x10dac64: the five constants, then the four thresholds
    uint8_t loaded_;
};

inline uint8_t *Bytes(void *p)
{
    return static_cast<uint8_t *>(p);
}

inline uint32_t WordAt(void *p, size_t at)
{
    uint32_t v;
    std::memcpy(&v, Bytes(p) + at, sizeof(v));
    return v;
}

// ---- the slice-3 fakes ----

// cITSInteraction: GetPriority (slot 22) answers the dword at +4, GetFlag8 (slot 53) the byte at +8 under the
// recorder's garbage, GetExtraObject (slot 61) the object whose world offset is at +0xc (kNoObject: null).
inline uint32_t __fastcall InteractionPriorityFake(void *self, void *)
{
    tsworld::Note(22 + kInteractionFake * 1000, self);
    return WordAt(self, 4);
}
inline uint32_t __fastcall InteractionFlag8Fake(void *self, void *)
{
    tsworld::Note(53 + kInteractionFake * 1000, self);
    return (gAnswer[kInteractionFake][53] & 0xffffff00u) | Bytes(self)[8];
}
inline void *__fastcall InteractionExtraFake(void *self, void *)
{
    tsworld::Note(61 + kInteractionFake * 1000, self);
    const uint32_t at = WordAt(self, 0xc);
    return at == kNoObject ? nullptr : tsworld::gWorld->At(at);
}

// A reaction object's cTSObject::GetObjectId (slot 47): the word at +4 under the recorder's garbage high half.
inline uint32_t __fastcall ReactionIdFake(void *self, void *)
{
    tsworld::Note(47 + kReactionFake * 1000, self);
    return (gAnswer[kReactionFake][47] & 0xffff0000u) | (WordAt(self, 4) & 0xffffu);
}

// The extra object's QueryInterface (slot 0): hands out the other person's face, or null, and answers al accordingly.
inline bool gQueryHandsOut = true;
inline uint32_t __fastcall ExtraQueryFake(void *self, void *, uint32_t iid, void **out)
{
    tsworld::Note(0 + kExtraFake * 1000, self, iid);
    *out = gQueryHandsOut ? tsworld::gWorld->At(kOther) : nullptr;
    return (gAnswer[kExtraFake][0] & 0xffffff00u) | (gQueryHandsOut ? 1u : 0u);
}

// The framework's GetSystemService (slot 5): the settings service for its id when the case has one, null otherwise.
inline bool gSettingsPresent = true;
inline uint32_t __fastcall FrameworkServiceFake(void *self, void *, uint32_t id, uint32_t iid, void **out)
{
    tsworld::Note(5 + kFrameworkFake * 1000, self, id, iid);
    const bool give = gSettingsPresent && id == 0x0ac1887e;
    *out = give ? tsworld::gWorld->At(kSettings) : nullptr;
    return (gAnswer[kFrameworkFake][5] & 0xffffff00u) | (give ? 1u : 0u);
}

// The settings' GetPropertyValue (slot 9): records the key's text, size and capacity and the any's value byte, then
// stores the case's value there (when the case has the key).
inline bool gSettingHasKey = true;
inline uint8_t gSettingValue = 1;
inline uint32_t __fastcall SettingsGetFake(void *self, void *, void *key, void *any)
{
    const auto *const name = static_cast<const as2::RawString *>(key);
    const char *const text = name->mCapacity > 15 ? name->mPtr : name->mBuf;
    uint32_t hash = 2166136261u;
    for (uint32_t i = 0; i < name->mSize; ++i) hash = (hash ^ static_cast<uint8_t>(text[i])) * 16777619u;
    tsworld::Note(9 + kSettingsFake * 1000, self, hash, name->mSize, name->mCapacity, Bytes(any)[4]);
    if (gSettingHasKey) Bytes(any)[4] = gSettingValue;
    return (gAnswer[kSettingsFake][9] & 0xffffff00u) | (gSettingHasKey ? 1u : 0u);
}

// The inventory's TokensBegin / TokensEnd (slots 28 and 29) return the iterator through the hidden pointer.
inline uint32_t gTokenListCount = 0;
inline void **__fastcall TokensBeginFake(void *self, void *, void **out)
{
    tsworld::Note(28 + kInventoryFake * 1000, self);
    *out = tsworld::gWorld->At(kTokenList);
    return out;
}
inline void **__fastcall TokensEndFake(void *self, void *, void **out)
{
    tsworld::Note(29 + kInventoryFake * 1000, self);
    *out = tsworld::gWorld->At(kTokenList + 4 * gTokenListCount);
    return out;
}

// A token's GetObjectId (slot 27): the dword at +4.
inline uint32_t __fastcall TokenIdFake(void *self, void *)
{
    tsworld::Note(27 + kTokenFake * 1000, self);
    return WordAt(self, 4);
}

// GscObjectTable::RunObjectTreeByName (slot 86): the tree's name by content and the eight parameter words.
inline uint32_t __fastcall RunTreeFake(void *self, void *, int32_t objectId, const char *tree, const uint16_t *params,
                                uint32_t flag)
{
    uint32_t hash = 2166136261u;
    if (tree == nullptr) hash = 0;
    else
        for (const char *c = tree; *c; ++c) hash = (hash ^ static_cast<uint8_t>(*c)) * 16777619u;
    uint32_t words[4];
    std::memcpy(words, params, sizeof(words));
    tsworld::Note(86 + kTableFake * 1000, self, objectId, hash, words[0], words[1], words[2], words[3], flag);
    // The answer differs per tree (the second call sees a fresh garbage byte).
    return gAnswer[kTableFake][86] ^ (hash & 0x100u ? 0x01010100u : 0u);
}

// GscObjectTable::LoadObjectFromRecords (slot 88): the placement words by content.
inline uint32_t __fastcall LoadRecordsFake(void *self, void *, int32_t recordId, uint32_t group, void *segment,
                                    const uint16_t *placement)
{
    tsworld::Note(88 + kTableFake * 1000, self, recordId, group, Rel(segment), placement[0], placement[1], placement[2],
                  placement[3]);
    return gAnswer[kTableFake][88];
}

// FindModelInterface (slot 9) of the primary object: hands out the routing aggregate or null; al says which.
inline bool gRoutingPresent = true;
inline uint32_t __fastcall FindModelFake(void *self, void *, uint32_t classId, uint32_t iid, void **out)
{
    tsworld::Note(9 + kObjectFake * 1000, self, classId, iid);
    *out = gRoutingPresent ? tsworld::gWorld->At(kRouting) : nullptr;
    return (gAnswer[kObjectFake][9] & 0xffffff00u) | (gRoutingPresent ? 1u : 0u);
}

// The routing aggregate's AddOwnedObject (slot 23) takes an int16: only the low word is recorded.
inline uint32_t __fastcall AddOwnedFake(void *self, void *, uint32_t id)
{
    tsworld::Note(23 + kRoutingFake * 1000, self, id & 0xffffu);
    return gAnswer[kRoutingFake][23];
}

// The face's GetStackObjectCount (slot 134), should a body ask it through the vtable: the vector's own count.
inline uint32_t __fastcall StackCountFake(void *self, void *)
{
    tsworld::Note(134 + kPersonFake * 1000, self);
    return (WordAt(self, 0x2f4) - WordAt(self, 0x2f0)) / 12;
}

// GetBconValue (0x54a6b0), stood in for on both sides: the case's table answers indices 0..3 it has.
inline uint16_t gBconValue[4];
inline uint32_t gBconFound; // bit i: index i is in the table
inline uint8_t __cdecl BconStandIn(uint32_t instance, int32_t index, uint16_t *value)
{
    tsworld::gTrace.push_back(0x54a6b0);
    tsworld::gTrace.push_back(instance);
    tsworld::gTrace.push_back(static_cast<uint32_t>(index));
    tsworld::gTrace.push_back(Rel(value));
    const bool found = index >= 0 && index < 4 && (gBconFound >> index & 1) != 0;
    if (found) *value = gBconValue[index];
    return found ? 1 : 0;
}

// cTSLearnedBehaviors::Collect (0x55cce0), stood in for on both sides.
inline void __fastcall CollectStandIn(void *self, void *, void *out, uint32_t kinds, int32_t minimumScore)
{
    tsworld::gTrace.push_back(0x55cce0);
    tsworld::gTrace.push_back(Rel(self));
    tsworld::gTrace.push_back(Rel(out));
    tsworld::gTrace.push_back(kinds);
    tsworld::gTrace.push_back(static_cast<uint32_t>(minimumScore));
}

template <size_t N> void Use(void *(&table)[N], uint32_t slot, const void *fn)
{
    table[slot] = const_cast<void *>(fn);
}

// The slots the slice-3 bodies call. Call after InstallVtables and InstallSlice2Vtables.
inline void InstallSlice3Vtables()
{
    auto &person = gVtable[kPersonFake];
    Use(person, 11, reinterpret_cast<void *>(&Rec3<kPersonFake, 11>));    // SetPersonData
    Use(person, 38, reinterpret_cast<void *>(&Rec0<kPersonFake, 38>));    // IsHuman
    Use(person, 56, reinterpret_cast<void *>(&Rec0<kPersonFake, 56>));    // IsAutonomyForced
    Use(person, 57, reinterpret_cast<void *>(&Rec0<kPersonFake, 57>));    // GetSimRow
    Use(person, 129, reinterpret_cast<void *>(&Rec1<kPersonFake, 129>));  // GetPendingAt
    Use(person, 132, reinterpret_cast<void *>(&Rec0<kPersonFake, 132>));  // GetCurrentInteraction
    Use(person, 134, reinterpret_cast<void *>(&StackCountFake));          // GetStackObjectCount
    Use(person, 139, reinterpret_cast<void *>(&Rec0<kPersonFake, 139>));  // GetUnidentified2EC
    Use(person, 140, reinterpret_cast<void *>(&Rec1<kPersonFake, 140>));  // SetUnidentified2EC
    Use(person, 141, reinterpret_cast<void *>(&Rec1<kPersonFake, 141>));  // UpdateUnidentified2EC
    Use(person, 145, reinterpret_cast<void *>(&Rec0<kPersonFake, 145>));  // GetInventory
    auto &object = gVtable[kObjectFake];
    Use(object, 9, reinterpret_cast<void *>(&FindModelFake));
    Use(object, 61, reinterpret_cast<void *>(&Rec0<kObjectFake, 61>)); // GetObjectInfo
    Use(gVtable[kInfoFake], 67, reinterpret_cast<void *>(&Rec0<kInfoFake, 67>)); // TokenObjectInfo::GetFileRef
    Use(gVtable[kFileRefFake], 11, reinterpret_cast<void *>(&Rec0<kFileRefFake, 11>)); // GetGroup
    auto &globals = gVtable[kGlobalsFake];
    Use(globals, 6, reinterpret_cast<void *>(&Rec0<kGlobalsFake, 6>));   // GetNeighborhood
    Use(globals, 23, reinterpret_cast<void *>(&Rec0<kGlobalsFake, 23>)); // GetGameStateController
    Use(globals, 24, reinterpret_cast<void *>(&Rec0<kGlobalsFake, 24>)); // GetObjectDefTable
    auto &table = gVtable[kTableFake];
    Use(table, 86, reinterpret_cast<void *>(&RunTreeFake));
    Use(table, 87, reinterpret_cast<void *>(&Rec4<kTableFake, 87>)); // StoreObjectRecords
    Use(table, 88, reinterpret_cast<void *>(&LoadRecordsFake));
    Use(table, 89, reinterpret_cast<void *>(&Rec4<kTableFake, 89>)); // ReadObjectRecordIds
    Use(table, 90, reinterpret_cast<void *>(&Rec3<kTableFake, 90>)); // DeleteObjectRecords
    auto &interaction = gVtable[kInteractionFake];
    Use(interaction, 22, reinterpret_cast<void *>(&InteractionPriorityFake));
    Use(interaction, 53, reinterpret_cast<void *>(&InteractionFlag8Fake));
    Use(interaction, 61, reinterpret_cast<void *>(&InteractionExtraFake));
    Use(gVtable[kReactionFake], 47, reinterpret_cast<void *>(&ReactionIdFake));
    Use(gVtable[kExtraFake], 0, reinterpret_cast<void *>(&ExtraQueryFake));
    auto &other = gVtable[kOtherFake];
    Use(other, 2, reinterpret_cast<void *>(&Rec0<kOtherFake, 2>));     // Release
    Use(other, 139, reinterpret_cast<void *>(&Rec0<kOtherFake, 139>)); // GetUnidentified2EC
    Use(other, 141, reinterpret_cast<void *>(&Rec1<kOtherFake, 141>)); // UpdateUnidentified2EC
    Use(gVtable[kFrameworkFake], 5, reinterpret_cast<void *>(&FrameworkServiceFake));
    Use(gVtable[kSettingsFake], 2, reinterpret_cast<void *>(&Rec0<kSettingsFake, 2>)); // Release
    Use(gVtable[kSettingsFake], 9, reinterpret_cast<void *>(&SettingsGetFake));
    Use(gVtable[kHoodFake], 37, reinterpret_cast<void *>(&Rec1<kHoodFake, 37>)); // GetLotInventory
    Use(gVtable[kHoodFake], 39, reinterpret_cast<void *>(&Rec1<kHoodFake, 39>)); // GetSimInventory
    auto &inventory = gVtable[kInventoryFake];
    Use(inventory, 28, reinterpret_cast<void *>(&TokensBeginFake));
    Use(inventory, 29, reinterpret_cast<void *>(&TokensEndFake));
    Use(inventory, 46, reinterpret_cast<void *>(&Rec0<kInventoryFake, 46>)); // GetOwnerGroup
    auto &token = gVtable[kTokenFake];
    Use(token, 1, reinterpret_cast<void *>(&Rec0<kTokenFake, 1>)); // AddRef
    Use(token, 2, reinterpret_cast<void *>(&Rec0<kTokenFake, 2>)); // Release
    Use(token, 27, reinterpret_cast<void *>(&TokenIdFake));
    Use(gVtable[kControllerFake], 6, reinterpret_cast<void *>(&Rec0<kControllerFake, 6>)); // GetNeighborhoodInfo
    Use(gVtable[kControllerFake], 9, reinterpret_cast<void *>(&Rec0<kControllerFake, 9>)); // GetNeighborhoodSubInfo
    Use(gVtable[kLotInfoFake], 18, reinterpret_cast<void *>(&Rec0<kLotInfoFake, 18>));     // GetLotNumber
    Use(gVtable[kHoodInfoFake], 18, reinterpret_cast<void *>(&Rec0<kHoodInfoFake, 18>));   // GetKind
    Use(gVtable[kDefTableFake], 14, reinterpret_cast<void *>(&Rec1<kDefTableFake, 14>));   // FindRecord
    Use(gVtable[kRoutingFake], 2, reinterpret_cast<void *>(&Rec0<kRoutingFake, 2>)); // the virtual base's Release
    Use(gVtable[kRoutingFake], 23, reinterpret_cast<void *>(&AddOwnedFake));
}

// ---- the slice-3 world ----

// Priorities on and around the edges the bodies compare with: the case's pivot (a caller's priority, or the Person
// Data floor), the high-priority line 50, signed extremes and random words.
inline int32_t gPivot;
inline uint32_t PickPriority(std::mt19937 &rng)
{
    static constexpr uint32_t kEdges[] = {49, 50, 51, 0, 0xffffffffu, 0x80000000u, 0x7fffffffu, 0x10032u, 0xffff0032u};
    switch ((rng() >> 8) % 6) {
    case 0: return rng();
    case 1:
    case 2: return kEdges[(rng() >> 8) % std::size(kEdges)];
    default: return static_cast<uint32_t>(gPivot + static_cast<int32_t>((rng() >> 8) % 3) - 1);
    }
}

// A byte where only zero is false, and values whose low bit is clear.
inline uint8_t PickFlagByte(std::mt19937 &rng)
{
    static constexpr uint8_t kBytes[] = {0, 0, 1, 1, 2, 0x80, 0xff};
    return kBytes[(rng() >> 8) % std::size(kBytes)];
}

inline size_t InteractionAt(uint32_t i)
{
    return kInteractions + 0x10 * i;
}

inline size_t PickInteraction(std::mt19937 &rng)
{
    return InteractionAt((rng() >> 8) % kInteractionCount);
}

// A queue: 8 blocks of 4 entries, every entry an interaction, `size` live entries from a random start.
inline void PlantQueue(World &w, std::mt19937 &rng, size_t cell, size_t map, size_t blocks, uint32_t size)
{
    w.Put<uint32_t>(cell, rng()); // the proxy: not read
    w.Link(cell + 4, map);
    w.Put<uint32_t>(cell + 8, kMapSize);
    w.Put<uint32_t>(cell + 0xc, (rng() >> 8) % (4 * kMapSize));
    w.Put<uint32_t>(cell + 0x10, size);
    for (uint32_t b = 0; b < kMapSize; ++b) {
        w.Link(map + 4 * b, blocks + 0x10 * b);
        for (uint32_t e = 0; e < 4; ++e) w.Link(blocks + 0x10 * b + 4 * e, PickInteraction(rng));
    }
}

inline uint32_t PickQueueSize(std::mt19937 &rng)
{
    static constexpr uint32_t kSizes[] = {0, 0, 1, 1, 2, 3, 4, 5, 7};
    return kSizes[(rng() >> 8) % std::size(kSizes)];
}

// Ids that collide in the low word with a different high word, and random ones.
inline uint32_t PickId(std::mt19937 &rng, uint32_t base)
{
    switch ((rng() >> 8) % 5) {
    case 0: return base;
    case 1: return base ^ 0x10000u;
    case 2: return base ^ 0x80000000u;
    case 3: return base + 1;
    default: return rng();
    }
}

inline uint32_t gIdPivot; // the id the case's lookups are near

// Slice-3 world: Build, then the vtables of the multi-instance fakes, the queues and interactions, the reactions, the
// token list and the object chains (links present, null only where `Run`'s tweak makes them so).
inline std::mt19937 BuildSlice3(World &w, uint32_t seed)
{
    std::mt19937 rng = Build(w, seed);
    for (uint32_t i = 1; i < kInteractionCount; ++i) w.Put<void *>(InteractionAt(i), gVtable[kInteractionFake]);
    for (uint32_t i = 1; i < kReactionObjectCount; ++i)
        w.Put<void *>(kReactionObjects + 0x10 * i, gVtable[kReactionFake]);
    for (uint32_t i = 1; i < kTokenCount; ++i) w.Put<void *>(kTokens + 0x10 * i, gVtable[kTokenFake]);
    // The pivot itself: an edge or a random word (not PickPriority, which reads the pivot).
    static constexpr uint32_t kPivots[] = {50, 0, 0xffffffffu, 0x80000000u, 0x7fffffffu};
    gPivot = static_cast<int32_t>((rng() >> 8) % 3 == 0 ? rng() : kPivots[(rng() >> 8) % std::size(kPivots)]);
    gIdPivot = rng();

    // The interactions.
    for (uint32_t i = 0; i < kInteractionCount; ++i) {
        const size_t at = InteractionAt(i);
        w.Put<uint32_t>(at + 4, PickPriority(rng));
        w.Put<uint8_t>(at + 8, PickFlagByte(rng));
        static constexpr uint32_t kExtras[] = {kNoObject, kNoObject, 0, static_cast<uint32_t>(kExtra),
                                               static_cast<uint32_t>(kExtra)};
        w.Put<uint32_t>(at + 0xc, kExtras[(rng() >> 8) % std::size(kExtras)]);
    }
    PlantQueue(w, rng, kPendingCell, kPendingMap, kPendingBlocks, PickQueueSize(rng));
    PlantQueue(w, rng, kActionCell, kActionMap, kActionBlocks, PickQueueSize(rng));
    const size_t interactionCells[] = {kCurrentCell, kPreviousCell, kSelectedCell};
    for (const size_t cell : interactionCells) {
        if ((rng() >> 8) % 4 == 0)
            w.Put<void *>(cell, nullptr);
        else
            w.Link(cell, PickInteraction(rng));
    }

    // The reactions.
    const uint32_t reactions = (rng() >> 8) % 7;
    w.Link(kReactionsCell, kReactionArray);
    w.Link(kReactionsCell + 4, kReactionArray + 12 * reactions);
    w.Link(kReactionsCell + 8, kReactionArray + 12 * (reactions + (rng() >> 8) % 2));
    for (uint32_t i = 0; i < reactions; ++i) {
        w.Link(kReactionArray + 12 * i + 4, kReactionObjects + 0x10 * ((rng() >> 8) % kReactionObjectCount));
        w.Put<uint16_t>(kReactionArray + 12 * i + 8, static_cast<uint16_t>(PickId(rng, 0xffff)));
    }
    for (uint32_t i = 0; i < kReactionObjectCount; ++i)
        w.Put<uint32_t>(kReactionObjects + 0x10 * i + 4, PickId(rng, gIdPivot));

    // The tokens.
    gTokenListCount = (rng() >> 8) % 6;
    for (uint32_t i = 0; i < 6; ++i) {
        if ((rng() >> 8) % 6 == 0)
            w.Put<void *>(kTokenList + 4 * i, nullptr);
        else
            w.Link(kTokenList + 4 * i, kTokens + 0x10 * ((rng() >> 8) % kTokenCount));
    }
    for (uint32_t i = 0; i < kTokenCount; ++i) w.Put<uint32_t>(kTokens + 0x10 * i + 4, PickId(rng, gIdPivot));

    // The routing aggregate reaches its virtual base cIEdithObjectAggregate (Release) through the vbptr at +4: the
    // vbtable at +0x10 places it at +0xc, which uses the same fake vtable (only slot 2 is called there).
    w.Link(kRouting + 4, kRouting + 0x10);
    w.Put<int32_t>(kRouting + 0x10, -4);
    w.Put<int32_t>(kRouting + 0x14, 8);
    w.Put<void *>(kRouting + 0xc, gVtable[kRoutingFake]);

    // The chains.
    w.Link(kContextCell, kGlobals);
    w.Link(kLearnedCell, kLearned);
    LinkAnswer(kGlobalsFake, 26, kTable, true);
    LinkAnswer(kGlobalsFake, 6, kHood, true);
    LinkAnswer(kGlobalsFake, 23, kController, true);
    LinkAnswer(kGlobalsFake, 24, kDefTable, true);
    LinkAnswer(kObjectFake, 61, kInfo, true);
    LinkAnswer(kInfoFake, 67, kFileRef, true);
    LinkAnswer(kControllerFake, 6, kHoodInfo, true);
    LinkAnswer(kControllerFake, 9, kLotInfo, true);
    LinkAnswer(kHoodFake, 37, kInventory, (rng() >> 8) % 4 != 0);
    LinkAnswer(kHoodFake, 39, kInventory, (rng() >> 8) % 4 != 0);
    LinkAnswer(kPersonFake, 145, kInventory, (rng() >> 8) % 4 != 0);
    LinkAnswer(kPersonFake, 132, PickInteraction(rng), (rng() >> 8) % 4 != 0);
    LinkAnswer(kPersonFake, 129, PickInteraction(rng), (rng() >> 8) % 3 != 0);
    LinkAnswer(kDefTableFake, 14, kSelector, (rng() >> 8) % 4 != 0);
    LinkAnswer(kSelectorFake, 18, kOwner, true);
    gQueryHandsOut = (rng() >> 8) % 4 != 0;
    gRoutingPresent = (rng() >> 8) % 4 != 0;
    gSettingsPresent = (rng() >> 8) % 4 != 0;
    gSettingHasKey = (rng() >> 8) % 5 != 0;
    gSettingValue = PickFlagByte(rng);
    gConstantsOut = (rng() >> 8) % 4 != 0;
    for (auto &answer : gConstantAnswer) answer = (rng() & 0xffff0000u) | PickRankWord(rng);
    for (auto &bias : gConstantIdBias) bias = 0;
    // Bool answers (IsHuman and the flags tested with them) often zero in al with garbage above.
    for (const uint32_t slot : {38u, 55u, 56u, 139u})
        gAnswer[kPersonFake][slot] = (rng() & 0xffffff00u) | PickFlagByte(rng);
    gAnswer[kOtherFake][139] = (rng() & 0xffffff00u) | PickFlagByte(rng);
    return rng;
}

inline auto NoTweak = [](World &, std::mt19937 &) {};

// One case per seed of a body: the world is built, `tweak` adjusts it, and the original (`orig`, given the world) and
// ours (`ours`, given the face) are compared under `mask`.
template <typename Orig, typename Ours, typename Tweak>
inline void Run(difftest::Context &ctx, const char *name, uint32_t mask, Orig orig, Ours ours, Tweak tweak)
{
    InstallVtables();
    InstallSlice2Vtables();
    InstallSlice3Vtables();
    PointerCellsScope pointerCells;
    tsworld::Compare(
        ctx, name, kCases,
        [&](World &w, uint32_t seed) {
            std::mt19937 rng = BuildSlice3(w, seed);
            tweak(w, rng);
        },
        [&](World &w) { return static_cast<uint32_t>(orig(w)) & mask; },
        [&](World &w) { return static_cast<uint32_t>(ours(Person(w))) & mask; });
}

// A no-argument face slot compared under `mask`.
template <typename Ours, typename Tweak = decltype(NoTweak)>
inline void RunFace(difftest::Context &ctx, const char *name, uint32_t rva, uint32_t mask, Ours ours, Tweak tweak = NoTweak)
{
    const auto orig = ctx.Original<Fn0>(rva);
    Run(ctx, name, mask, [&](World &w) { return orig(w.At(kSub)); }, ours, tweak);
}

// A one-argument face slot; `pick` chooses the argument per case.
template <typename Ours, typename Pick>
inline void RunFace1(difftest::Context &ctx, const char *name, uint32_t rva, uint32_t mask, Ours ours, Pick pick)
{
    const auto orig = ctx.Original<Fn1>(rva);
    uint32_t a = 0;
    Run(ctx, name, mask, [&](World &w) { return orig(w.At(kSub), a); },
        [&](OurFace *face) { return ours(face, a); },
        [&](World &w, std::mt19937 &rng) { a = pick(w, rng); });
}

// An index into a queue or the reaction vector: in range, at the edges and far out (negative as signed).
inline uint32_t PickIndex(std::mt19937 &rng)
{
    static constexpr uint32_t kEdges[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 0xffffffffu, 0x80000000u, 0x10000u, 0x7fffffffu};
    return kEdges[(rng() >> 8) % std::size(kEdges)];
}

// Slots answering an object: compared as world offsets.
template <typename Ours> void RunPointer(difftest::Context &ctx, const char *name, uint32_t rva, Ours ours)
{
    const auto orig = ctx.Original<FnPtr0>(rva);
    Run(ctx, name, kDword, [&](World &w) { return Rel(orig(w.At(kSub))); },
        [&](OurFace *face) { return Rel(ours(face)); }, NoTweak);
}
template <typename Ours> void RunPointer1(difftest::Context &ctx, const char *name, uint32_t rva, Ours ours)
{
    const auto orig = ctx.Original<FnPtr1>(rva);
    uint32_t a = 0;
    Run(ctx, name, kDword, [&](World &w) { return Rel(orig(w.At(kSub), a)); },
        [&](OurFace *face) { return Rel(ours(face, a)); },
        [&](World &, std::mt19937 &rng) { a = PickIndex(rng); });
}

} // namespace personslice3
