// Differential tests for cTSPerson slice 5 (src/ts/cTSPersonSlice5.cpp): the people-list change trees, the want/fear
// notice and the rank scale on the primary face, and on the cITSPerson face (+0x2f0) the close-person and
// visible-object walks, the linked Sim row, the scaled motive, the available influence, the school, major and info
// texts, the Person Data 0x53 interpolation and the running target guids.
//
// Each case builds the slice-3 person world (tests/ts_person_slice3_world.h) twice from one seed, then BuildSlice5 adds
// the slice's fakes: 8 tile objects (the first is the Sim the face answers for itself) that answer their ids, flags,
// owners, links and positions from their own bytes, the world DB -> partitions -> wall graph chain, the running
// stack frame -> tree -> node chain, the neighbour's data tables, the tokens' guids and properties, and the want/fear
// service. The original runs on one copy and ours on the other; the return value, every call the fakes recorded (slot,
// object, arguments) and every changed byte are compared.
//
// The three containers the walks use (mClosePeople, mVisibleObjects, mVisibleIndex) are real std containers, planted
// just before the call and destroyed after it; their contents (and the vector's capacity) go into the trace, and their
// own bytes are put back, since they hold heap addresses.
//
// Callees stood in for on both sides (shape::StandIn), each recording its arguments: cTSString::Construct (0x1d0e90,
// answers a text naming its key), the world DB getter (0x212e61), and the tile walks FirstObjectOnTile (0x7deff0),
// ObjectOnTileAfter (0x7e33d0) and ObjectOnTileBefore (0x7e3e50), which list the tile objects. The image's operator new
// (0x824632) is patched to the CRT's and its deletes to shape::DeleteRecorder. The data-table string pool, the option
// mask, the feature bits and slot 81's function-local static are game cells, saved and restored.
//
// Narrowing (also in the status rows' notes): the divisor is not 0; the rank is 0..4; the running target's object, the
// walls, the neighbour manager and the Sim are present (the originals use them unchecked); the token list has no null
// entry; the facing is 0..7; ids in the visible vector and its index map agree; the magic static is already
// initialised on the image's side; the tile objects have no slots and no container.
#include "code_patch.h"
#include "difftest.h"
#include "ts_person_ours.h"
#include "ts_person_slice3_world.h"

#include "app/AppInit.h"
#include "app/AppServices2.h"
#include "rz/cRZString.h"
#include "simantics/SimGeometry.h"
#include "ts/cTSString.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h"

#include <algorithm>
#include <bit>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <map>
#include <new>
#include <random>
#include <set>
#include <utility>
#include <vector>

#include <intrin.h>

using namespace personworld;
using namespace personslice3;
using tsworld::Rel;
using tsworld::World;

namespace {

// ---- the slice-5 world ----

constexpr size_t kWant = 0x1920;
constexpr size_t kDataTables = 0x1930;
constexpr size_t kWorldDb = 0x1940;
constexpr size_t kPartitions = 0x1950;
constexpr size_t kWalls = 0x1960;
constexpr size_t kStack = 0x1970;
constexpr size_t kFrame = 0x1980;
constexpr size_t kTree = 0x1990;
constexpr size_t kNode = 0x19a0;
constexpr size_t kTiles = 0x1a00; // the tile objects
constexpr size_t kTileStride = 0x40;
constexpr uint32_t kTileCount = 8;
constexpr size_t kSelfPosition = 0x1c00;
constexpr size_t kProperties = 0x1c80; // 4 property words per token, 0x10 apart

// A tile object's fields.
constexpr size_t kTileId = 4;         // int16
constexpr size_t kTileKind = 6;       // uint16
constexpr size_t kTileFlags = 8;      // dword
constexpr size_t kTileOwner = 0xc;    // uint16
constexpr size_t kTileHasLink = 0xe;  // byte
constexpr size_t kTileAvailable = 0xf;
constexpr size_t kTilePosition = 0x10; // 16.16 x, y
constexpr size_t kTileEye = 0x18;      // 3 floats
constexpr size_t kTileAttribute = 0x24;
constexpr size_t kTileLinked = 0x28;  // world offset
constexpr size_t kTileBytes = 0x2c;   // the EdithTilePos it stands on
constexpr size_t kTileGarbage = 0x30; // the bits above a narrow answer

constexpr size_t kTokenGuid = 8;
constexpr size_t kTokenProperties = 0xc;

// Face fields.
constexpr size_t kClosePeopleAt = kSub + 0x32c;
constexpr size_t kVisibleObjectsAt = kSub + 0x340;
constexpr size_t kVisibleIndexAt = kSub + 0x34c;
constexpr size_t kVisibleDirtyAt = kSub + 0x354;
constexpr size_t kTargetObjectAt = kSub + 0x5b2;
constexpr size_t kTargetContainerAt = kSub + 0x5b4;

// Game cells.
constexpr uint32_t kFeatureBits = 0x1014408;
constexpr uint32_t kInfoText = 0x1014988;
constexpr uint32_t kInfoTextGuard = 0x10dacb0;

constexpr size_t TileAt(uint32_t i) { return kTiles + kTileStride * i; }

uint32_t HashText(const char *text)
{
    if (!text) return ~0u;
    uint32_t h = 2166136261u;
    for (; *text; ++text) h = (h ^ static_cast<uint8_t>(*text)) * 16777619u;
    return h;
}

uint32_t HashString(const void *string)
{
    const auto *const raw = reinterpret_cast<const as2::RawString *>(static_cast<const uint8_t *>(string) + 4);
    return HashText(raw->mCapacity > 15 ? raw->mPtr : raw->mBuf);
}

uint16_t HalfAt(void *p, size_t at)
{
    uint16_t v;
    std::memcpy(&v, Bytes(p) + at, sizeof(v));
    return v;
}

// ---- the slice-5 fakes (their own vtables; traced as 100000 + fake * 1000 + slot) ----

enum Fake5 : uint32_t { kWant5, kDataTables5, kWorldDb5, kPartitions5, kWalls5, kStack5, kFrame5, kTree5, kNode5, kTile5, k5Count };
constexpr size_t kAt5[] = {kWant, kDataTables, kWorldDb, kPartitions, kWalls, kStack, kFrame, kTree, kNode};
static_assert(std::size(kAt5) == kTile5);
constexpr uint32_t kSlots5 = 200;

void *gVt5[k5Count][kSlots5];
uint32_t gAns5[k5Count][kSlots5];
bool gLink5[k5Count][kSlots5];

constexpr uint32_t Tag5(uint32_t fake, uint32_t slot) { return 100000 + fake * 1000 + slot; }

void Link5(uint32_t fake, uint32_t slot, size_t target, bool present = true)
{
    gAns5[fake][slot] = present ? static_cast<uint32_t>(target) : 0;
    gLink5[fake][slot] = present;
}

uint32_t Answer5(uint32_t fake, uint32_t slot)
{
    if (gLink5[fake][slot])
        return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(tsworld::gWorld->At(gAns5[fake][slot])));
    return gAns5[fake][slot];
}

template <uint32_t F, uint32_t S> uint32_t __fastcall R0(void *self, void *)
{
    tsworld::Note(Tag5(F, S), self);
    return Answer5(F, S);
}
template <uint32_t F, uint32_t S> uint32_t __fastcall R1(void *self, void *, uint32_t a)
{
    tsworld::Note(Tag5(F, S), self, a);
    return Answer5(F, S);
}

// The tile objects answer from their own bytes, narrow answers under garbage high bits.
uint32_t Garbage(void *self) { return WordAt(self, kTileGarbage); }

template <uint32_t S, size_t Field> uint32_t __fastcall TileByte(void *self, void *)
{
    tsworld::Note(Tag5(kTile5, S), self);
    return (Garbage(self) & 0xffffff00u) | Bytes(self)[Field];
}
template <uint32_t S, size_t Field> uint32_t __fastcall TileHalf(void *self, void *)
{
    tsworld::Note(Tag5(kTile5, S), self);
    return (Garbage(self) & 0xffff0000u) | HalfAt(self, Field);
}
uint32_t __fastcall TileKindFake(void *self, void *)
{
    tsworld::Note(Tag5(kTile5, 98), self);
    return HalfAt(self, kTileKind);
}
uint32_t __fastcall TileAttributeFake(void *self, void *, uint32_t index)
{
    tsworld::Note(Tag5(kTile5, 13), self, index);
    return (Garbage(self) & 0xffff0000u) | HalfAt(self, kTileAttribute);
}
uint32_t __fastcall TileTestFlagsFake(void *self, void *, uint32_t mask)
{
    tsworld::Note(Tag5(kTile5, 25), self, mask);
    return (Garbage(self) & 0xffffff00u) | ((WordAt(self, kTileFlags) & mask) != 0 ? 1u : 0u);
}
void *__fastcall TilePositionFake(void *self, void *)
{
    tsworld::Note(Tag5(kTile5, 33), self);
    return Bytes(self) + kTilePosition;
}
void *__fastcall TileEyeFake(void *self, void *, void *out)
{
    tsworld::Note(Tag5(kTile5, 42), self);
    std::memcpy(out, Bytes(self) + kTileEye, 12);
    return out;
}
void *__fastcall TileLinkedFake(void *self, void *)
{
    tsworld::Note(Tag5(kTile5, 71), self);
    return tsworld::gWorld->At(WordAt(self, kTileLinked));
}
uint32_t __fastcall TileNoneFake(void *, void *) { return 0; } // no slots, no container

// GscObjectTable::FindObject (29): the tile object with the id, or null.
void *__fastcall FindObjectFake(void *self, void *, int32_t id)
{
    tsworld::Note(29 + kTableFake * 1000, self, id);
    for (uint32_t i = 1; i < kTileCount; ++i) {
        uint8_t *const object = tsworld::gWorld->At(TileAt(i));
        if (static_cast<int16_t>(HalfAt(object, kTileId)) == id) return object;
    }
    return nullptr;
}

// cITSBehavior::FindTree (31): the name by content.
uint32_t __fastcall FindTreeFake(void *self, void *, const void *name, uint32_t a, uint32_t b)
{
    tsworld::Note(31 + kOwnerFake * 1000, self, HashString(name), a & kByte, b & kByte);
    return gAnswer[kOwnerFake][31];
}

// cTSTreeSim::CallTree (15): the ids and the four parameter words.
uint32_t __fastcall CallTreeFake(void *self, void *, const void *owner, uint32_t objectId, uint32_t tree, uint32_t simId,
                                 uint32_t count, const uint16_t *params, uint32_t a, uint32_t b)
{
    tsworld::Note(15 + kTreeSimFake * 1000, self, Rel(owner), objectId & kWord, tree & kWord, simId & kWord, count, params[0],
                  params[1], params[2], params[3], a, b);
    return gAnswer[kTreeSimFake][15];
}

uint32_t __fastcall WantNotifyFake(void *self, void *, uint32_t person)
{
    tsworld::Note(Tag5(kWant5, 44), self, tsworld::RelWord(person));
    return gAns5[kWant5][44];
}

// cITSBehavior::GetConstants (29), the influence bonus's presence apart from the others'.
bool gBonusOut;
uint32_t __fastcall InfluenceConstantsFake(void *self, void *, uint32_t id, uint32_t iid, void **out)
{
    const bool give = id == 0x156 ? gBonusOut : gConstantsOut;
    tsworld::Note(29 + kOwnerFake * 1000, self, id, iid);
    gConstantsId = id;
    *out = give ? tsworld::gWorld->At(kConstants) : nullptr;
    return (gAnswer[kOwnerFake][29] & 0xffffff00u) | (give ? 1u : 0u);
}

uint32_t __fastcall GetNeighborFake(void *self, void *, int32_t row, uint32_t flag)
{
    tsworld::Note(16 + kNeighborManagerFake * 1000, self, row, flag & kByte);
    return Answer(kNeighborManagerFake, 16);
}
uint32_t __fastcall CountRelatedFake(void *self, void *, const void *neighbor)
{
    tsworld::Note(28 + kNeighborManagerFake * 1000, self, Rel(neighbor));
    return gAnswer[kNeighborManagerFake][28];
}
uint32_t __fastcall GetDataTablesFake(void *self, void *, uint32_t flag)
{
    tsworld::Note(14 + kNeighborFake * 1000, self, flag & kByte);
    return Answer(kNeighborFake, 14);
}
uint32_t __fastcall HasEntryFake(void *self, void *, uint32_t table, void *key)
{
    tsworld::Note(Tag5(kDataTables5, 29), self, table, Bytes(key)[0], WordAt(key, 4));
    return gAns5[kDataTables5][29];
}
uint32_t __fastcall GetBoolEntryFake(void *self, void *, uint32_t table, const char *key)
{
    tsworld::Note(Tag5(kDataTables5, 35), self, table, HashText(key));
    return gAns5[kDataTables5][35];
}

// cIWallGraph::AnyWallCrosses (19): the two points by their bits; the answer differs per target.
bool gNoWalls;
uint32_t __fastcall AnyWallCrossesFake(void *self, void *, const uint32_t *from, const uint32_t *to, const void *a,
                                       const void *b, const void *c)
{
    tsworld::Note(Tag5(kWalls5, 19), self, from[0], from[1], from[2], to[0], to[1], to[2], Rel(a), Rel(b), Rel(c));
    const float x = std::bit_cast<float>(to[0]);
    const bool crosses = !gNoWalls && static_cast<int>(x * 10.0f) % 4 == 0;
    return (gAns5[kWalls5][19] & 0xffffff00u) | (crosses ? 1u : 0u);
}

// cITSInventory::FindToken (25): the iterator through the hidden pointer, at the end or before it.
uint32_t gFoundToken;
// Four of the parameters are 16-bit and one is a byte; the pushed words' high bits are whatever the caller had (the
// original passes the flag mask as all ones), so only the meaningful bits are recorded.
void **__fastcall FindTokenFake(void *self, void *, void **out, uint32_t guid, uint32_t a, uint32_t b, uint32_t c, uint32_t d,
                                uint32_t e)
{
    tsworld::Note(25 + kInventoryFake * 1000, self, guid, a & kWord, b & kWord, c & kWord, d & kByte, e & kWord);
    *out = tsworld::gWorld->At(kTokenList + 4 * gFoundToken);
    return out;
}

uint32_t __fastcall TokenGuidFake(void *self, void *)
{
    tsworld::Note(6 + kTokenFake * 1000, self);
    return WordAt(self, kTokenGuid);
}
uint32_t __fastcall TokenPropertyCountFake(void *self, void *)
{
    tsworld::Note(18 + kTokenFake * 1000, self);
    return WordAt(self, kTokenProperties);
}
void **__fastcall TokenPropertyAtFake(void *self, void *, void **out, uint32_t index)
{
    tsworld::Note(24 + kTokenFake * 1000, self, index & kWord);
    *out = tsworld::gWorld->At(kProperties + (Rel(self) - kTokens) + 2 * (index & 3));
    return out;
}

template <typename F> void Use5(uint32_t fake, uint32_t slot, F fn) { gVt5[fake][slot] = reinterpret_cast<void *>(fn); }
template <typename F> void UseShared(uint32_t fake, uint32_t slot, F fn)
{
    gVtable[fake][slot] = reinterpret_cast<void *>(fn);
}

void InstallSlice5Vtables()
{
    UseShared(kPersonFake, 7, &Rec0<kPersonFake, 7>);     // GetPersonObject
    UseShared(kPersonFake, 8, &Rec0<kPersonFake, 8>);     // GetSimObject
    UseShared(kPersonFake, 37, &Rec0<kPersonFake, 37>);   // IsFemale
    UseShared(kPersonFake, 112, &Rec0<kPersonFake, 112>); // GetMajorConstant2002_1
    UseShared(kPersonFake, 165, &Rec0<kPersonFake, 165>); // RankPersonData14
    UseShared(kObjectFake, 33, &Rec0<kObjectFake, 33>);   // GetFixedPosition
    UseShared(kObjectFake, 36, &Rec0<kObjectFake, 36>);   // GetCategory
    UseShared(kObjectFake, 47, &Rec0<kObjectFake, 47>);   // GetObjectId
    UseShared(kObjectFake, 89, &Rec0<kObjectFake, 89>);   // GetTreeOwner
    UseShared(kObjectFake, 131, &Rec0<kObjectFake, 131>); // GetOwnerId
    UseShared(kObjectFake, 188, &Rec0<kObjectFake, 188>); // IsAvailable
    UseShared(kInfoFake, 66, &Rec0<kInfoFake, 66>);       // TokenObjectInfo::GetStringGroup
    UseShared(kGlobalsFake, 4, &Rec0<kGlobalsFake, 4>);   // GetWantFearService
    UseShared(kGlobalsFake, 10, &Rec0<kGlobalsFake, 10>); // GetNeighborManager
    UseShared(kTableFake, 29, &FindObjectFake);
    UseShared(kOwnerFake, 1, &Rec0<kOwnerFake, 1>);
    UseShared(kOwnerFake, 2, &Rec0<kOwnerFake, 2>);
    UseShared(kOwnerFake, 23, &Rec1<kOwnerFake, 23>); // GetTree
    UseShared(kOwnerFake, 29, &InfluenceConstantsFake);
    UseShared(kOwnerFake, 31, &FindTreeFake);
    UseShared(kOwnerFake, 38, &Rec0<kOwnerFake, 38>); // GetOwner
    UseShared(kConstantsFake, 1, &Rec0<kConstantsFake, 1>);
    UseShared(kConstantsFake, 9, &Rec0<kConstantsFake, 9>); // GetCount
    UseShared(kSelectorFake, 28, &Rec0<kSelectorFake, 28>); // GetGUID
    UseShared(kNeighborManagerFake, 16, &GetNeighborFake);
    UseShared(kNeighborManagerFake, 28, &CountRelatedFake);
    UseShared(kNeighborFake, 14, &GetDataTablesFake);
    UseShared(kNeighborFake, 41, &Rec0<kNeighborFake, 41>); // GetRelatedCount
    UseShared(kInventoryFake, 1, &Rec0<kInventoryFake, 1>);
    UseShared(kInventoryFake, 2, &Rec0<kInventoryFake, 2>);
    UseShared(kInventoryFake, 25, &FindTokenFake);
    UseShared(kTokenFake, 6, &TokenGuidFake);
    UseShared(kTokenFake, 18, &TokenPropertyCountFake);
    UseShared(kTokenFake, 24, &TokenPropertyAtFake);
    UseShared(kTreeSimFake, 3, &Rec0<kTreeSimFake, 3>); // GetStack
    UseShared(kTreeSimFake, 15, &CallTreeFake);

    Use5(kWant5, 44, &WantNotifyFake);
    Use5(kDataTables5, 29, &HasEntryFake);
    Use5(kDataTables5, 35, &GetBoolEntryFake);
    Use5(kWorldDb5, 39, &R0<kWorldDb5, 39>);       // GetPartitions
    Use5(kPartitions5, 40, &R1<kPartitions5, 40>); // GraphForKind
    Use5(kWalls5, 19, &AnyWallCrossesFake);
    Use5(kStack5, 8, &R1<kStack5, 8>);   // GetFrame
    Use5(kStack5, 10, &R0<kStack5, 10>); // Count
    Use5(kFrame5, 9, &R0<kFrame5, 9>);   // GetTreeId
    Use5(kFrame5, 14, &R0<kFrame5, 14>); // GetNodeIndex
    Use5(kFrame5, 20, &R0<kFrame5, 20>); // GetOwner
    Use5(kTree5, 1, &R0<kTree5, 1>);
    Use5(kTree5, 2, &R0<kTree5, 2>);
    Use5(kTree5, 22, &R1<kTree5, 22>); // GetNode
    Use5(kNode5, 1, &R0<kNode5, 1>);
    Use5(kNode5, 2, &R0<kNode5, 2>);
    Use5(kNode5, 3, &R0<kNode5, 3>); // GetOpcode
    Use5(kTile5, 1, &R0<kTile5, 1>);
    Use5(kTile5, 2, &R0<kTile5, 2>);
    Use5(kTile5, 13, &TileAttributeFake);
    Use5(kTile5, 25, &TileTestFlagsFake);
    Use5(kTile5, 33, &TilePositionFake);
    Use5(kTile5, 42, &TileEyeFake);
    Use5(kTile5, 47, &TileHalf<47, kTileId>);
    Use5(kTile5, 61, &R0<kTile5, 61>); // GetObjectInfo
    Use5(kTile5, 66, &TileNoneFake);
    Use5(kTile5, 71, &TileLinkedFake);
    Use5(kTile5, 72, &TileByte<72, kTileHasLink>);
    Use5(kTile5, 73, &TileNoneFake);
    Use5(kTile5, 98, &TileKindFake);
    Use5(kTile5, 131, &TileHalf<131, kTileOwner>);
    Use5(kTile5, 188, &TileByte<188, kTileAvailable>);
}

// ---- case helpers ----

uint32_t Pick(std::mt19937 &rng, uint32_t n) { return (rng() >> 8) % n; }
bool Chance(std::mt19937 &rng, uint32_t oneIn) { return Pick(rng, oneIn) == 0; }
uint32_t FlagAnswer(std::mt19937 &rng) { return (rng() & 0xffffff00u) | PickFlagByte(rng); }
uint32_t BoolAnswer(std::mt19937 &rng) { return (rng() & 0xffffff00u) | Pick(rng, 2); }

// Ids of the tile objects and the walks: few enough to collide, negative ones included.
constexpr int16_t kIds[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, -3, 0x7fff, 0x101};
int16_t PickObjectId(std::mt19937 &rng) { return kIds[Pick(rng, static_cast<uint32_t>(std::size(kIds)))]; }

template <typename T, size_t N> T PickOf(std::mt19937 &rng, const T (&values)[N])
{
    return values[Pick(rng, static_cast<uint32_t>(N))];
}

std::mt19937 BuildSlice5(World &w, uint32_t seed)
{
    std::mt19937 rng = BuildSlice3(w, seed);
    for (uint32_t f = 0; f < k5Count; ++f)
        for (uint32_t s = 0; s < kSlots5; ++s) {
            gAns5[f][s] = PickRet(rng);
            gLink5[f][s] = false;
        }
    for (uint32_t f = 0; f < kTile5; ++f) w.Put<void *>(kAt5[f], gVt5[f]);

    const uint16_t owner = static_cast<uint16_t>(Pick(rng, 3));
    const int32_t tileX = static_cast<int32_t>(Pick(rng, 30)) + 2, tileY = static_cast<int32_t>(Pick(rng, 30)) + 2;
    const uint32_t level = Pick(rng, 4);
    for (uint32_t i = 0; i < kTileCount; ++i) {
        const size_t at = TileAt(i);
        const int32_t x = i == 0 ? tileX : tileX + static_cast<int32_t>(Pick(rng, 7)) - 3;
        const int32_t y = i == 0 ? tileY : tileY + static_cast<int32_t>(Pick(rng, 7)) - 3;
        w.Put<void *>(at, gVt5[kTile5]);
        w.Put<int16_t>(at + kTileId, PickObjectId(rng));
        w.Put<uint16_t>(at + kTileKind, static_cast<uint16_t>(Chance(rng, 8) ? 5 : Pick(rng, 5)));
        // The walks' flag, with its neighbours at random.
        w.Put<uint32_t>(at + kTileFlags, (rng() & ~0x10000u) | (Chance(rng, 5) ? 0x10000u : 0u));
        w.Put<uint16_t>(at + kTileOwner, static_cast<uint16_t>(Chance(rng, 6) ? owner + 1 : owner));
        w.Put<uint8_t>(at + kTileHasLink, static_cast<uint8_t>(Chance(rng, 3) ? 1 : 0));
        w.Put<uint8_t>(at + kTileAvailable, static_cast<uint8_t>(Chance(rng, 5) ? 0 : 1));
        w.Put<int32_t>(at + kTilePosition, (x << 16) + static_cast<int32_t>(rng() & 0xffff));
        w.Put<int32_t>(at + kTilePosition + 4, (y << 16) + static_cast<int32_t>(rng() & 0xffff));
        for (uint32_t j = 0; j < 3; ++j) w.Put<float>(at + kTileEye + 4 * j, static_cast<float>(Pick(rng, 4096)) * 0.013f);
        w.Put<uint16_t>(at + kTileAttribute, static_cast<uint16_t>(Pick(rng, 8)));
        w.Put<uint32_t>(at + kTileLinked, static_cast<uint32_t>(TileAt(Chance(rng, 2) ? 0 : Pick(rng, kTileCount))));
        w.Put<uint8_t>(at + kTileBytes, static_cast<uint8_t>(y));
        w.Put<uint8_t>(at + kTileBytes + 1, static_cast<uint8_t>(x));
        w.Put<uint8_t>(at + kTileBytes + 2, static_cast<uint8_t>(Chance(rng, 12) ? level + 1 : level));
        w.Put<uint32_t>(at + kTileGarbage, rng());
    }
    w.Put<int32_t>(kSelfPosition, (tileX << 16) + static_cast<int32_t>(rng() & 0x3ffff));
    w.Put<int32_t>(kSelfPosition + 4, (tileY << 16) - static_cast<int32_t>(rng() & 0x3ffff));

    // Every live token entry is present.
    for (uint32_t i = 0; i < 6; ++i) w.Link(kTokenList + 4 * i, kTokens + 0x10 * Pick(rng, kTokenCount));
    const uint16_t row = static_cast<uint16_t>(rng());
    gAnswer[kPersonFake][57] = (rng() & 0xffff0000u) | row;
    for (uint32_t i = 0; i < kTokenCount; ++i) {
        static constexpr uint32_t kCounts[] = {0, 1, 2, 2, 3, 0x10002, 0x10001, 0xffff};
        w.Put<uint32_t>(kTokens + 0x10 * i + kTokenGuid, Chance(rng, 3) ? rng() : 0xef5079e1u);
        w.Put<uint32_t>(kTokens + 0x10 * i + kTokenProperties, PickOf(rng, kCounts));
        if (Chance(rng, 2)) w.Put<uint16_t>(kProperties + 0x10 * i + 2, row);
    }
    gFoundToken = Chance(rng, 3) ? gTokenListCount : Pick(rng, gTokenListCount + 1);

    LinkAnswer(kPersonFake, 7, TileAt(0), true);
    LinkAnswer(kPersonFake, 8, TileAt(0), true);
    LinkAnswer(kPersonFake, 86, kInfo, !Chance(rng, 4));
    LinkAnswer(kPersonFake, 98, kInfo, !Chance(rng, 4));
    gAnswer[kPersonFake][37] = FlagAnswer(rng);
    LinkAnswer(kObjectFake, 33, kSelfPosition, true);
    LinkAnswer(kObjectFake, 89, kOwner, true);
    gAnswer[kObjectFake][36] = (rng() & 0xffffff00u) | level;
    gAnswer[kObjectFake][131] = (rng() & 0xffff0000u) | owner;
    gAnswer[kObjectFake][188] = (rng() & 0xffffff00u) | (Chance(rng, 8) ? 0u : 1u);
    LinkAnswer(kGlobalsFake, 4, kWant, !Chance(rng, 3));
    LinkAnswer(kGlobalsFake, 10, kNeighborManager, true);
    LinkAnswer(kNeighborManagerFake, 16, kNeighbor, !Chance(rng, 4));
    LinkAnswer(kNeighborFake, 14, kDataTables, true);
    gAns5[kDataTables5][29] = BoolAnswer(rng);
    gAns5[kDataTables5][35] = BoolAnswer(rng);
    LinkAnswer(kTableFake, 42, kFound, !Chance(rng, 5));
    LinkAnswer(kFoundFake, 61, kInfo, true);
    LinkAnswer(kFoundFake, 89, kOwner, true);
    Link5(kWorldDb5, 39, kPartitions);
    Link5(kPartitions5, 40, kWalls);
    Link5(kTile5, 61, kSelector);
    gNoWalls = false;
    gBonusOut = !Chance(rng, 4);
    return rng;
}

// ---- the stand-ins ----

cTSString *__fastcall StandTableText(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group, uint32_t type)
{
    for (const uint32_t word : {uint32_t{0x1d0e90}, table & kWord, entry & kWord, group, type}) tsworld::gTrace.push_back(word);
    self->ConstructEmpty();
    char text[16];
    std::snprintf(text, sizeof(text), "t%x.%x", entry & kWord, group & kWord);
    self->mString.FromChar(text);
    return self;
}

nTSWorld::cIWorldDB *__cdecl StandWorldDb()
{
    tsworld::gTrace.push_back(0x212e61);
    return reinterpret_cast<nTSWorld::cIWorldDB *>(tsworld::gWorld->At(kWorldDb));
}

void NoteTile(uint32_t rva, const void *tile, const void *object, int32_t footprints)
{
    int32_t at[3];
    std::memcpy(at, tile, sizeof(at));
    tsworld::gTrace.push_back(rva);
    for (const int32_t word : at) tsworld::gTrace.push_back(static_cast<uint32_t>(word));
    tsworld::gTrace.push_back(Rel(object));
    tsworld::gTrace.push_back(static_cast<uint32_t>(footprints));
}

// The tile objects standing on the tile, the Sim among them, in order.
ifaces::cTSObject *TileNeighbour(const void *tile, const void *object, int32_t step)
{
    int32_t i = object ? static_cast<int32_t>((Rel(object) - kTiles) / kTileStride) + step : 0;
    for (; i >= 0 && i < static_cast<int32_t>(kTileCount); i += step) {
        uint8_t *const at = tsworld::gWorld->At(TileAt(static_cast<uint32_t>(i)));
        int32_t mine[3];
        simgeom::TileFromBytes(mine, at + kTileBytes);
        if (std::memcmp(mine, tile, sizeof(mine)) == 0) return reinterpret_cast<ifaces::cTSObject *>(at);
    }
    return nullptr;
}
ifaces::cTSObject *__cdecl StandFirstOnTile(const void *tile, int32_t footprints)
{
    NoteTile(0x7deff0, tile, nullptr, footprints);
    return TileNeighbour(tile, nullptr, 1);
}
ifaces::cTSObject *__cdecl StandAfterOnTile(const void *tile, void *object, int32_t footprints)
{
    NoteTile(0x7e33d0, tile, object, footprints);
    return TileNeighbour(tile, object, 1);
}
ifaces::cTSObject *__cdecl StandBeforeOnTile(const void *tile, void *object, int32_t footprints)
{
    NoteTile(0x7e3e50, tile, object, footprints);
    return TileNeighbour(tile, object, -1);
}

void *__cdecl GameNew(size_t size) { return ::operator new(size, std::nothrow); }

// The data-table string pool as DataTableValue reaches it: the common system's slot 20 answers the pool, which hands
// out handles (slot 6) and takes them back (slot 7).
struct FakePool {
    void **vt;
    uint32_t next;
};
struct FakeCommon {
    void **vt;
    FakePool *pool;
};
uint32_t __fastcall PoolIntern(FakePool *pool, void *, const char *text)
{
    tsworld::gTrace.push_back(0x10fc59c);
    tsworld::gTrace.push_back(HashText(text));
    return ++pool->next;
}
uint32_t __fastcall PoolRelease(FakePool *, void *, uint32_t handle)
{
    tsworld::gTrace.push_back(0x10fc59d);
    tsworld::gTrace.push_back(handle);
    return 0;
}
void *__fastcall CommonPool(FakeCommon *common, void *) { return common->pool; }

// The stand-ins, and the game cells slice 5 reads beside personslice3::Statics' (saved here, restored after).
class Stands5 {
public:
    explicit Stands5(difftest::Context &ctx) : ctx_(ctx)
    {
        for (uint32_t i = 0; i < std::size(kCells); ++i) saved_[i] = *ctx_.image.At<uint32_t>(kCells[i]);
        poolVt_[6] = reinterpret_cast<void *>(&PoolIntern);
        poolVt_[7] = reinterpret_cast<void *>(&PoolRelease);
        commonVt_[20] = reinterpret_cast<void *>(&CommonPool);
        *ctx_.image.At<void *>(0x10faf64) = &common_;
        *ctx_.image.At<void *>(0x10fc59c) = &pool_;
        *ctx_.image.At<uint32_t>(0x10fc5a0) = 0x80000000u;

        // Slot 81's static string: already initialised on the image's side (its guard below this thread's epoch), an
        // empty string with the image's vtable. Ours is our own function-local static.
        const uint32_t index = *ctx_.image.At<uint32_t>(0x10df814);
        void *const blocks = reinterpret_cast<void *>(__readfsdword(0x2c));
        tls_ = static_cast<int **>(blocks)[index];
        epoch_ = tls_[1];
        tls_[1] = INT_MAX;
        *ctx_.image.At<int>(kInfoTextGuard) = 5;
        std::memcpy(text_, ctx_.image.At<uint8_t>(kInfoText), sizeof(text_));
        ::new (ctx_.image.At<uint8_t>(kInfoText)) cRZString();
        *ctx_.image.At<const void *>(kInfoText) = cRZString::GameVTable();
    }
    ~Stands5()
    {
        for (uint32_t i = 0; i < std::size(kCells); ++i) *ctx_.image.At<uint32_t>(kCells[i]) = saved_[i];
        tls_[1] = epoch_;
        std::memcpy(ctx_.image.At<uint8_t>(kInfoText), text_, sizeof(text_));
    }
    Stands5(const Stands5 &) = delete;
    Stands5 &operator=(const Stands5 &) = delete;

    // Per case: the globals cache at this world, fresh feature and option bits, and the pool's handles from the start.
    void Plant(World &w, std::mt19937 &rng)
    {
        *ctx_.image.At<void *>(kGlobalsCache) = w.At(kGlobals);
        *ctx_.image.At<uint32_t>(kFeatureBits) = (rng() & ~4u) | (Chance(rng, 6) ? 0u : 4u);
        *ctx_.image.At<uint32_t>(appinit::kOptionMaskRva) = (rng() & ~0x80u) | 0x1000u | (Chance(rng, 5) ? 0u : 0x80u);
        pool_.next = 0x500;
    }

    shape::DeleteRecorder deletes;

private:
    static constexpr uint32_t kCells[] = {kFeatureBits, appinit::kOptionMaskRva, 0x10faf64, 0x10fc59c, 0x10fc5a0, kInfoTextGuard};
    difftest::Context &ctx_;
    uint32_t saved_[std::size(kCells)];
    uint8_t text_[sizeof(cRZString)];
    int *tls_;
    int epoch_;
    void *poolVt_[8] = {};
    void *commonVt_[24] = {};
    FakePool pool_{poolVt_, 0};
    FakeCommon common_{commonVt_, &pool_};
    shape::StandIn tableText_{
        0x1d0e90, static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(&cTSString::Construct),
        &StandTableText};
    shape::StandIn worldDb_{0x212e61, &worldsvc::GetWorldDB, &StandWorldDb};
    shape::StandIn first_{0x7deff0, &worldobjects::FirstObjectOnTile, &StandFirstOnTile};
    shape::StandIn after_{0x7e33d0, &worldobjects::ObjectOnTileAfter, &StandAfterOnTile};
    shape::StandIn before_{0x7e3e50, &worldobjects::ObjectOnTileBefore, &StandBeforeOnTile};
    shape::CodePatch gameNew_{0x824632, shape::CodeOf(&GameNew)};
};

// One case per seed; a difference names the first trace word and the first byte that differ.
template <typename Tweak, typename Original, typename Ours>
void Run5(difftest::Context &ctx, const char *name, Stands5 &stands, Tweak tweak, Original original, Ours ours,
          uint32_t cases = kCases)
{
    InstallVtables();
    InstallSlice2Vtables();
    InstallSlice3Vtables();
    InstallSlice5Vtables();
    PointerCellsScope pointerCells;
    auto prepare = [&](World &w, uint32_t seed) {
        std::mt19937 rng = BuildSlice5(w, seed);
        stands.Plant(w, rng);
        tweak(w, rng);
    };
    static World a, b;
    for (uint32_t seed = 0; seed < cases; ++seed) {
        const tsworld::Outcome oa = tsworld::Run(a, seed, prepare, original);
        const tsworld::Outcome ob = tsworld::Run(b, seed, prepare, ours);
        ++ctx.cases;
        if (oa == ob) continue;
        size_t t = 0;
        while (t < oa.trace.size() && t < ob.trace.size() && oa.trace[t] == ob.trace[t]) ++t;
        size_t c = 0;
        while (c < oa.changes.size() && c < ob.changes.size() && oa.changes[c] == ob.changes[c]) ++c;
        const auto word = [](const std::vector<uint32_t> &v, size_t i) { return i < v.size() ? v[i] : 0xdeadu; };
        const auto at = [](const auto &v, size_t i) { return i < v.size() ? v[i].first : size_t{0xdead}; };
        ctx.Fail("%s seed %u: returned 0x%x / 0x%x, %zu / %zu trace words (first difference at %zu: 0x%x / 0x%x, after "
                 "0x%x), %zu / %zu bytes changed (first difference: +0x%zx / +0x%zx)",
                 name, seed, oa.ret, ob.ret, oa.trace.size(), ob.trace.size(), t, word(oa.trace, t), word(ob.trace, t),
                 t > 0 ? oa.trace[t - 1] : 0u, oa.changes.size(), ob.changes.size(), at(oa.changes, c), at(ob.changes, c));
    }
}

constexpr auto kNoTweak = [](World &, std::mt19937 &) {};

OurPerson *Primary(World &w) { return reinterpret_cast<OurPerson *>(w.At(0)); }

// ---- primary face ----

void CheckListChanged(difftest::Context &ctx, const char *name, uint32_t rva,
                      void (*ours)(OurPerson *, uint32_t, uint32_t, uint32_t))
{
    Statics statics(ctx);
    Stands5 stands(ctx);
    const auto orig = ctx.Original<void(__thiscall *)(void *, uint32_t, uint32_t, uint32_t)>(rva);
    uint32_t a = 0, b = 0, c = 0;
    Run5(
        ctx, name, stands,
        [&](World &, std::mt19937 &rng) {
            a = rng();
            b = FlagAnswer(rng);
            c = FlagAnswer(rng);
            if (Chance(rng, 4)) gAnswer[kOwnerFake][31] &= 0xffff0000u; // no such tree
        },
        [&](World &w) {
            orig(w.At(0), a, b, c);
            return 0u;
        },
        [&](World &w) {
            ours(Primary(w), a, b, c);
            return 0u;
        });
}

} // namespace

DIFF_TEST(TSPerson5_OnClosePeopleChanged, 0x51d6f0)
{
    CheckListChanged(ctx, "OnClosePeopleChanged", 0x51d6f0,
                     [](OurPerson *self, uint32_t a, uint32_t b, uint32_t c) { return self->OnClosePeopleChanged(a, b, c); });
}

DIFF_TEST(TSPerson5_OnVisiblePeopleChanged, 0x51e670)
{
    CheckListChanged(ctx, "OnVisiblePeopleChanged", 0x51e670,
                     [](OurPerson *self, uint32_t a, uint32_t b, uint32_t c) { return self->OnVisiblePeopleChanged(a, b, c); });
}

DIFF_TEST(TSPerson5_NotifyWantFearService, 0x51da20)
{
    Statics statics(ctx);
    Stands5 stands(ctx);
    const auto orig = ctx.Original<void(__thiscall *)(void *)>(0x51da20);
    Run5(
        ctx, "NotifyWantFearService", stands, kNoTweak,
        [&](World &w) {
            orig(w.At(0));
            return 0u;
        },
        [&](World &w) {
            Primary(w)->NotifyWantFearService();
            return 0u;
        });
}

DIFF_TEST(TSPerson5_GetRankScale, 0x51b5b0)
{
    Statics statics(ctx);
    Stands5 stands(ctx);
    const auto orig = ctx.Original<float(__thiscall *)(void *, void *)>(0x51b5b0);
    bool present = false;
    const auto object = [&](World &w) { return present ? w.At(TileAt(1)) : nullptr; };
    Run5(
        ctx, "GetRankScale", stands,
        [&](World &w, std::mt19937 &rng) {
            present = !Chance(rng, 6);
            w.Put<uint16_t>(TileAt(1) + kTileOwner, static_cast<uint16_t>(Chance(rng, 4) ? rng() : 0));
            gAnswer[kPersonFake][165] = (rng() & 0xffff0000u) | Pick(rng, 5);
            for (uint32_t i = 0; i < 5; ++i)
                ctx.image.At<int16_t>(kRankConstantsCell)[i] = static_cast<int16_t>(Chance(rng, 2) ? Pick(rng, 200) : rng());
        },
        [&](World &w) { return std::bit_cast<uint32_t>(orig(w.At(0), object(w))); },
        [&](World &w) {
            return std::bit_cast<uint32_t>(Primary(w)->GetRankScale(reinterpret_cast<cTSObject *>(object(w))));
        });
}

// ---- cITSPerson face: values ----

DIFF_TEST(TSPerson5_GetScaledMotive3, 0x519cd0)
{
    Statics statics(ctx);
    Stands5 stands(ctx);
    const auto orig = ctx.Original<Fn1>(0x519cd0);
    uint32_t divisor = 1;
    Run5(
        ctx, "GetScaledMotive3", stands,
        [&](World &, std::mt19937 &rng) {
            // Past 200 the integer quotient is 0.
            static constexpr uint32_t kEdges[] = {1, 2, 3, 10, 100, 199, 200, 201, 0x80000000u, 0xffffffffu};
            divisor = Chance(rng, 3) ? PickOf(rng, kEdges) : 1 + Pick(rng, 40);
            if (!Chance(rng, 5))
                gAnswer[kMotivesFake][9] = std::bit_cast<uint32_t>(static_cast<float>(Pick(rng, 200001)) * 0.001f - 100.0f);
        },
        [&](World &w) { return orig(w.At(kSub), divisor); },
        [&](World &w) { return static_cast<uint32_t>(Person(w)->GetScaledMotive3(divisor)); }, 2000);
}

DIFF_TEST(TSPerson5_FindLinkedSimRow, 0x5194a0)
{
    Statics statics(ctx);
    Stands5 stands(ctx);
    const auto orig = ctx.Original<uint32_t(__thiscall *)(void *, void *)>(0x5194a0);
    bool given = false;
    const auto inventory = [&](World &w) { return given ? w.At(kInventory) : nullptr; };
    Run5(
        ctx, "FindLinkedSimRow", stands, [&](World &, std::mt19937 &rng) { given = Chance(rng, 2); },
        [&](World &w) { return orig(w.At(kSub), inventory(w)) & kWord; },
        [&](World &w) {
            return uint32_t{Person(w)->FindLinkedSimRow(reinterpret_cast<ifaces::cITSInventory *>(inventory(w)))};
        },
        1200);
}

DIFF_TEST(TSPerson5_GetAvailableInfluence, 0x5191d0)
{
    Statics statics(ctx);
    Stands5 stands(ctx);
    const auto orig = ctx.Original<Fn0>(0x5191d0);
    Run5(
        ctx, "GetAvailableInfluence", stands,
        [&](World &w, std::mt19937 &rng) {
            static constexpr int16_t kLevels[] = {0, 1, 2, 3, 3, 4, -1, -5, 0x7fff, -0x8000};
            w.Put<int16_t>(PersonDataAt(cTSPersonITS::kPersonInfluenceLevel), PickOf(rng, kLevels));
            LinkAnswer(kObjectFake, 61, kSelector, !Chance(rng, 8));
            LinkAnswer(kSelectorFake, 18, kOwner, !Chance(rng, 8));
            gAnswer[kConstantsFake][9] = Chance(rng, 10) ? 0x80000000u : 1 + Pick(rng, 6);
            gAnswer[kNeighborFake][41] = (rng() & 0xffff0000u) | (Chance(rng, 6) ? rng() & kWord : Pick(rng, 8));
            for (auto &answer : gConstantAnswer)
                answer = (rng() & 0xffff0000u) | (Chance(rng, 5) ? rng() & kWord : Pick(rng, 12));
        },
        [&](World &w) { return orig(w.At(kSub)) & kWord; },
        [&](World &w) { return uint32_t{Person(w)->GetAvailableInfluence()}; }, 2000);
}

DIFF_TEST(TSPerson5_InterpolatePersonData53, 0x518520)
{
    Statics statics(ctx);
    Stands5 stands(ctx);
    const auto orig = ctx.Original<bool(__thiscall *)(void *, float, float, float, int16_t *)>(0x518520);
    float low = 0, high = 0, middle = 0;
    int16_t planted = 0;
    const auto finish = [&](bool ret, int16_t out) {
        tsworld::gTrace.push_back(static_cast<uint16_t>(out));
        return uint32_t{ret};
    };
    Run5(
        ctx, "InterpolatePersonData53", stands,
        [&](World &w, std::mt19937 &rng) {
            static constexpr float kScales[] = {0.0f, 1.0f, 2.5f, 4.0f, 10.0f, -3.3f, 100.0f, 7.77f};
            static constexpr int16_t kWords[] = {0, 1, 499, 500, 501, 999, 1000, 1001, -1, -200, 1500};
            const auto scale = [&] {
                return Chance(rng, 2) ? PickOf(rng, kScales) : static_cast<float>(Pick(rng, 4000)) * 0.01f - 10.0f;
            };
            const auto word = [&] {
                return Chance(rng, 2) ? PickOf(rng, kWords) : static_cast<int16_t>(Pick(rng, 1001));
            };
            low = scale();
            high = scale();
            middle = scale();
            if (!Chance(rng, 4)) { // between the two, or on one
                if (low > high && Chance(rng, 2)) std::swap(low, high);
                middle = low + (high - low) * static_cast<float>(Pick(rng, 5)) * 0.25f;
            }
            planted = static_cast<int16_t>(rng());
            w.Put<int16_t>(PersonDataAt(cTSPersonITS::kPersonData53), word());
            gAnswer[kPersonFake][112] = (rng() & 0xffff0000u) | static_cast<uint16_t>(word());
        },
        [&](World &w) {
            int16_t out = planted;
            const bool ret = orig(w.At(kSub), low, high, middle, &out);
            return finish(ret, out);
        },
        [&](World &w) {
            int16_t out = planted;
            const bool ret = Person(w)->InterpolatePersonData53(low, high, middle, &out);
            return finish(ret, out);
        },
        6000);
}

// ---- cITSPerson face: texts ----

DIFF_TEST(TSPerson5_GetInfoA8Text, 0x51ae90)
{
    Statics statics(ctx);
    Stands5 stands(ctx);
    const auto orig = ctx.Original<const char *(__thiscall *)(void *)>(0x51ae90);
    Run5(
        ctx, "GetInfoA8Text", stands,
        [&](World &w, std::mt19937 &rng) {
            PlantGuid(w, rng, cTSPersonITS::kPersonInfoA8GuidHigh, cTSPersonITS::kPersonInfoA8GuidLow);
            LinkAnswer(kGlobalsFake, 26, kTable, !Chance(rng, 8));
        },
        [&](World &w) { return HashText(orig(w.At(kSub))); }, [&](World &w) { return HashText(Person(w)->GetInfoA8Text()); });
}

namespace {

void CheckCopiedText(difftest::Context &ctx, const char *name, uint32_t rva, bool (*ours)(OurFace *, cIGZString *))
{
    Statics statics(ctx);
    Stands5 stands(ctx);
    const auto orig = ctx.Original<bool(__thiscall *)(void *, cIGZString *)>(rva);
    const auto run = [&](auto call) {
        cRZString out;
        out.FromChar("before");
        const bool ret = call(&out);
        tsworld::gTrace.push_back(HashText(out.ToChar()));
        return uint32_t{ret};
    };
    Run5(
        ctx, name, stands, kNoTweak,
        [&](World &w) { return run([&](cIGZString *out) { return orig(w.At(kSub), out); }); },
        [&](World &w) { return run([&](cIGZString *out) { return ours(Person(w), out); }); });
}

} // namespace

DIFF_TEST(TSPerson5_GetSchoolText1, 0x51b3f0)
{
    CheckCopiedText(ctx, "GetSchoolText1", 0x51b3f0, [](OurFace *self, cIGZString *out) { return self->GetSchoolText1(out); });
}

DIFF_TEST(TSPerson5_GetSchoolText2, 0x51b2b0)
{
    CheckCopiedText(ctx, "GetSchoolText2", 0x51b2b0, [](OurFace *self, cIGZString *out) { return self->GetSchoolText2(out); });
}

DIFF_TEST(TSPerson5_GetMajorSemesterText1, 0x518360)
{
    CheckCopiedText(ctx, "GetMajorSemesterText1", 0x518360, [](OurFace *self, cIGZString *out) { return self->GetMajorSemesterText1(out); });
}

DIFF_TEST(TSPerson5_GetMajorSemesterText2, 0x518290)
{
    CheckCopiedText(ctx, "GetMajorSemesterText2", 0x518290, [](OurFace *self, cIGZString *out) { return self->GetMajorSemesterText2(out); });
}

// ---- cITSPerson face: the running target ----

namespace {

void CheckRunningTarget(difftest::Context &ctx, const char *name, uint32_t rva, uint32_t (*ours)(OurFace *))
{
    Statics statics(ctx);
    Stands5 stands(ctx);
    const auto orig = ctx.Original<Fn0>(rva);
    Run5(
        ctx, name, stands,
        [&](World &w, std::mt19937 &rng) {
            LinkAnswer(kTreeSimFake, 3, kStack, true);
            gAns5[kStack5][10] = Pick(rng, 5);
            Link5(kStack5, 8, kFrame, !Chance(rng, 8));
            Link5(kFrame5, 20, kOwner, !Chance(rng, 8));
            LinkAnswer(kOwnerFake, 23, kTree, !Chance(rng, 8));
            Link5(kTree5, 22, kNode, !Chance(rng, 8));
            const uint32_t other = Chance(rng, 2) ? 0x174u : rng() & kWord;
            gAns5[kNode5][3] = (rng() & 0xffff0000u) | (Chance(rng, 4) ? other : 0x74u);
            // Each target names an object there is, or none (0 and the negative ids).
            const auto plant = [&](size_t cell, uint32_t tile) {
                static constexpr int16_t kNone[] = {0, -1, -0x8000, -7};
                int16_t id = PickOf(rng, kNone);
                if (!Chance(rng, 3)) {
                    id = static_cast<int16_t>(Chance(rng, 6) ? 1 : 1 + Pick(rng, 0x7fff));
                    w.Put<int16_t>(TileAt(tile) + kTileId, id);
                }
                w.Put<int16_t>(cell, id);
            };
            plant(kTargetObjectAt, 1);
            plant(kTargetContainerAt, 2);
        },
        [&](World &w) { return orig(w.At(kSub)); }, [&](World &w) { return ours(Person(w)); }, 1200);
}

} // namespace

DIFF_TEST(TSPerson5_GetRunningTargetObjectGuid, 0x51aa80)
{
    CheckRunningTarget(ctx, "GetRunningTargetObjectGuid", 0x51aa80, [](OurFace *self) { return self->GetRunningTargetObjectGuid(); });
}

DIFF_TEST(TSPerson5_GetRunningTargetContainerGuid, 0x51ac60)
{
    CheckRunningTarget(ctx, "GetRunningTargetContainerGuid", 0x51ac60, [](OurFace *self) { return self->GetRunningTargetContainerGuid(); });
}

// ---- cITSPerson face: the walks over the person's own containers ----

namespace {

// What the case plants in the containers.
std::vector<uint16_t> gClose;
std::vector<int16_t> gVisible; // distinct; the index map gives each its place

// The face's three containers for the length of one call. Trace() records what the call left in them; the destructor
// destroys them and puts the world's own bytes back, so their heap addresses stay out of the byte comparison.
class Containers {
public:
    using Close = std::set<uint16_t>;
    using Objects = std::vector<int16_t>;
    using Index = std::map<int16_t, int16_t>;
    static_assert(sizeof(Close) == 8 && sizeof(Objects) == 12 && sizeof(Index) == 8);

    explicit Containers(World &w, size_t spare = 0) : w_(w)
    {
        std::memcpy(close_, w.At(kClosePeopleAt), sizeof(close_));
        std::memcpy(objects_, w.At(kVisibleObjectsAt), sizeof(objects_));
        std::memcpy(index_, w.At(kVisibleIndexAt), sizeof(index_));
        ::new (w.At(kClosePeopleAt)) Close(gClose.begin(), gClose.end());
        auto *const objects = ::new (w.At(kVisibleObjectsAt)) Objects;
        objects->reserve(gVisible.size() + spare);
        objects->assign(gVisible.begin(), gVisible.end());
        auto *const index = ::new (w.At(kVisibleIndexAt)) Index;
        for (size_t i = 0; i < gVisible.size(); ++i) (*index)[gVisible[i]] = static_cast<int16_t>(i);
    }
    ~Containers()
    {
        close().~Close();
        objects().~Objects();
        index().~Index();
        std::memcpy(w_.At(kClosePeopleAt), close_, sizeof(close_));
        std::memcpy(w_.At(kVisibleObjectsAt), objects_, sizeof(objects_));
        std::memcpy(w_.At(kVisibleIndexAt), index_, sizeof(index_));
    }
    Containers(const Containers &) = delete;
    Containers &operator=(const Containers &) = delete;

    void Trace()
    {
        auto &t = tsworld::gTrace;
        t.push_back(static_cast<uint32_t>(close().size()));
        for (const uint16_t id : close()) t.push_back(id);
        t.push_back(static_cast<uint32_t>(objects().size()));
        t.push_back(static_cast<uint32_t>(objects().capacity()));
        for (const int16_t id : objects()) t.push_back(static_cast<uint16_t>(id));
        t.push_back(static_cast<uint32_t>(index().size()));
        for (const auto &[id, place] : index()) {
            t.push_back(static_cast<uint16_t>(id));
            t.push_back(static_cast<uint16_t>(place));
        }
    }

    Close &close() { return *reinterpret_cast<Close *>(w_.At(kClosePeopleAt)); }
    Objects &objects() { return *reinterpret_cast<Objects *>(w_.At(kVisibleObjectsAt)); }
    Index &index() { return *reinterpret_cast<Index *>(w_.At(kVisibleIndexAt)); }

private:
    World &w_;
    uint8_t close_[sizeof(Close)], objects_[sizeof(Objects)], index_[sizeof(Index)];
};

} // namespace

DIFF_TEST(TSPerson5_GetNextClosePerson, 0x519d90)
{
    Statics statics(ctx);
    Stands5 stands(ctx);
    const auto orig = ctx.Original<uint8_t(__thiscall *)(void *, uint16_t *, float *, float *)>(0x519d90);
    uint16_t planted = 0;
    bool idGiven = true, distanceGiven = true, angleGiven = true;
    const auto run = [&](World &w, auto call) {
        uint16_t id = planted;
        float distance = -7.0f, angle = -8.0f;
        uint8_t ret;
        {
            Containers containers(w);
            ret = call(idGiven ? &id : nullptr, distanceGiven ? &distance : nullptr, angleGiven ? &angle : nullptr);
            containers.Trace();
        }
        for (const uint32_t word : {uint32_t{id}, std::bit_cast<uint32_t>(distance), std::bit_cast<uint32_t>(angle)})
            tsworld::gTrace.push_back(word);
        return uint32_t{ret};
    };
    Run5(
        ctx, "GetNextClosePerson", stands,
        [&](World &w, std::mt19937 &rng) {
            gVisible.clear();
            gClose.clear();
            const uint32_t count = Pick(rng, 8);
            for (uint32_t i = 0; i < count; ++i)
                gClose.push_back(Chance(rng, 8) ? static_cast<uint16_t>(PickObjectId(rng))
                                                : w.Get<uint16_t>(TileAt(1 + Pick(rng, kTileCount - 1)) + kTileId));
            planted = gClose.empty() || Chance(rng, 8) ? static_cast<uint16_t>(PickObjectId(rng)) : gClose[Pick(rng, count)];
            idGiven = !Chance(rng, 12);
            distanceGiven = !Chance(rng, 5);
            angleGiven = !Chance(rng, 5);
            // Far across the 16.16 range, and on the person itself.
            if (Chance(rng, 5)) w.Put<int32_t>(kSelfPosition, static_cast<int32_t>(rng()));
            if (Chance(rng, 8)) std::memcpy(w.At(TileAt(1) + kTilePosition), w.At(kSelfPosition), 8);
        },
        [&](World &w) {
            return run(w, [&](uint16_t *id, float *d, float *a) { return orig(w.At(kSub), id, d, a); });
        },
        [&](World &w) {
            return run(w, [&](uint16_t *id, float *d, float *a) { return Person(w)->GetNextClosePerson(id, d, a); });
        },
        2000);
}

namespace {

using NextVisibleFn = bool(__thiscall *)(void *, int16_t *, int16_t);

// The ids the visible list held before the call: tile objects' (or one that is gone).
void PlantVisible(World &w, std::mt19937 &rng, uint32_t count)
{
    gVisible.clear();
    for (uint32_t i = 0; i < count; ++i) {
        const int16_t id = Chance(rng, 8) ? int16_t{77} : w.Get<int16_t>(TileAt(1 + Pick(rng, kTileCount - 1)) + kTileId);
        if (std::find(gVisible.begin(), gVisible.end(), id) == gVisible.end()) gVisible.push_back(id);
    }
}

} // namespace

// The walk and the rebuild: a clean list walked from an id it has, one it lacks or the start, and dirty ones rebuilt
// from the tiles ahead, with radii from negative past the cap of 16.
DIFF_TEST(TSPerson5_GetNextVisibleObject, 0x51a020)
{
    Statics statics(ctx);
    Stands5 stands(ctx);
    const auto orig = ctx.Original<NextVisibleFn>(0x51a020);
    int16_t planted = 0, radius = 0;
    size_t spare = 0;
    bool idGiven = true;
    const auto run = [&](World &w, auto call) {
        int16_t id = planted;
        bool ret;
        {
            Containers containers(w, spare);
            ret = call(idGiven ? &id : nullptr, radius);
            containers.Trace();
        }
        tsworld::gTrace.push_back(static_cast<uint16_t>(id));
        return uint32_t{ret};
    };
    Run5(
        ctx, "GetNextVisibleObject", stands,
        [&](World &w, std::mt19937 &rng) {
            gClose.clear();
            PlantVisible(w, rng, Pick(rng, 7));
            spare = Pick(rng, 4);
            idGiven = !Chance(rng, 20);
            const bool rebuild = Chance(rng, 2);
            w.Put<uint8_t>(kVisibleDirtyAt, static_cast<uint8_t>(rebuild ? 1 : Pick(rng, 2)));
            if (rebuild || Chance(rng, 3)) planted = 0;
            else if (gVisible.empty() || Chance(rng, 6)) planted = PickObjectId(rng);
            else planted = gVisible[Pick(rng, static_cast<uint32_t>(gVisible.size()))];
            static constexpr int16_t kRadii[] = {0, -1, 1, 2, 3, 4, 5, 6, 7, 8, 15, 16, 17, 20, 0x7fff, -0x8000};
            radius = PickOf(rng, kRadii);
        },
        [&](World &w) { return run(w, [&](int16_t *id, int16_t r) { return orig(w.At(kSub), id, r); }); },
        [&](World &w) { return run(w, [&](int16_t *id, int16_t r) { return Person(w)->GetNextVisibleObject(id, r); }); },
        1600);
}

// The rebuild's lifetimes: a full list (no spare room), mostly of fewer ids than the Sim now sees, so the vector
// outgrows its buffer and the map is refilled. Both sides must drop the outgrown buffer and every old map node through
// operator delete, with the same sizes in the same order, and keep the map's head and a buffer that still fits.
DIFF_TEST(TSPerson5_GetNextVisibleObjectGrows, 0x51a020)
{
    Statics statics(ctx);
    Stands5 stands(ctx);
    const auto orig = ctx.Original<NextVisibleFn>(0x51a020);
    uint32_t grown = 0;
    const auto run = [&](World &w, auto call) {
        auto &t = tsworld::gTrace;
        t.reserve(0x4000); // the trace itself must not reallocate while deletes are recorded
        int16_t id = 0;
        bool ret;
        {
            Containers containers(w);
            const void *const oldBuffer = containers.objects().data();
            const size_t oldCapacity = containers.objects().capacity();
            const void *const head = w.Get<void *>(kVisibleIndexAt);
            std::vector<const void *> oldNodes;
            for (auto it = containers.index().begin(); it != containers.index().end(); ++it) oldNodes.push_back(it._Ptr);

            stands.deletes.Begin();
            ret = call(&id);
            stands.deletes.End();

            if (stands.deletes.Overflowed()) ctx.Fail("more deletes than the recorder keeps");
            for (const void *const node : oldNodes)
                if (!stands.deletes.Deleted(node)) ctx.Fail("an old index node was not freed");
            if (stands.deletes.Deleted(head) || w.Get<void *>(kVisibleIndexAt) != head) ctx.Fail("the index's head changed");
            const bool outgrown = containers.objects().capacity() > oldCapacity;
            grown += outgrown && oldBuffer;
            if (oldBuffer && stands.deletes.Deleted(oldBuffer) != outgrown)
                ctx.Fail(outgrown ? "the outgrown buffer was not freed" : "the kept buffer was freed");
            t.push_back(static_cast<uint32_t>(stands.deletes.Count()));
            for (int i = 0; i < stands.deletes.Count(); ++i) t.push_back(stands.deletes.At(i).size);
            containers.Trace();
            stands.deletes.Release();
        }
        t.push_back(static_cast<uint16_t>(id));
        return uint32_t{ret};
    };
    constexpr uint32_t kRebuilds = 200;
    Run5(
        ctx, "GetNextVisibleObject grows", stands,
        [&](World &w, std::mt19937 &rng) {
            gClose.clear();
            PlantVisible(w, rng, 1 + Pick(rng, 3));
            w.Put<uint8_t>(kVisibleDirtyAt, 1);
            gAnswer[kObjectFake][188] |= 1;
            gNoWalls = true;
            for (uint32_t i = 1; i < kTileCount; ++i) { // distinct, plain and unlinked, on the Sim's lot
                w.Put<int16_t>(TileAt(i) + kTileId, static_cast<int16_t>(i * 3));
                w.Put<uint16_t>(TileAt(i) + kTileKind, 1);
                w.Put<uint8_t>(TileAt(i) + kTileHasLink, 0);
                w.Put<uint16_t>(TileAt(i) + kTileOwner, static_cast<uint16_t>(gAnswer[kObjectFake][131]));
                w.Put<uint32_t>(TileAt(i) + kTileFlags, 0);
            }
        },
        [&](World &w) { return run(w, [&](int16_t *id) { return orig(w.At(kSub), id, 8); }); },
        [&](World &w) { return run(w, [&](int16_t *id) { return Person(w)->GetNextVisibleObject(id, 8); }); }, kRebuilds);
    if (grown < kRebuilds / 2) ctx.Fail("only %u of %u rebuilds outgrew the list", grown, 2 * kRebuilds);
}
