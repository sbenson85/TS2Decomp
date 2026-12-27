// fakes: cITSPerson, cTSObject, cITSMotives, SimServiceC, TokenObjectInfo, cITSGlobals, GscObjectTable, cITSBehavior,
// cITSBehaviorConstants, cITSObjectSelector, cITSInteraction, cIGZFrameWork, cIGZPropertySetString, cITSNeighborhood,
// cITSInventory, cITSInventoryToken, cITSGameStateController, cITSLotInfo, cITSNeighborhoodInfo, cITSObjectFileRef,
// GscObjectDefTable, cITSRoutingObjectAggregate
//
// A cTSPerson test world, on the tsworld block (ts_object_world.h): the primary object at offset 0 with its
// cITSPerson face at 0x2f0 (sub-relative fields, Person Data at sub+0x356), and after the person the objects its
// fields point at: the motives object (pointer at sub+0x524), the simulation service (GetCachedSingletonC's cache cell
// 0x10cc290 points at it) and a token object info (what GetLinkedObjectInfo answers). Every one of them carries a
// fake vtable whose used slots are recorders: each logs its slot, object and arguments (tsworld::Note) and returns the
// answer the case chose for (object, slot). Unused slots stay null, so a call the original does not make fails loudly.
//
// Answers that are pointers to fake objects are stored as world offsets (Link) and handed out as addresses into the
// world being run, so both copies of a seed get their own object; tests compare returned pointers through Rel.
#pragma once
#include "difftest.h"
#include "ts_person_ours.h"
#include "game/game.h"
#include "rz/RZFrameworkHelpers.h"
#include "ts/cTSPerson.h"
#include "ts_object_world.h"

#include <bit>
#include <cstring>
#include <iterator>
#include <cstdint>
#include <random>
#include <utility>
#include <vector>

TS2_OWNED_STATIC(void *, 10cc290); // GetCachedSingletonC's cache: the simulation service

namespace personworld {

using tsworld::World;

constexpr size_t kSub = 0x2f0;       // the cITSPerson face within the primary object
constexpr size_t kMotives = 0xa00;   // fake cITSMotives
constexpr size_t kService = 0xa40;   // fake SimServiceC
constexpr size_t kInfo = 0xa80;      // fake TokenObjectInfo
constexpr size_t kGlobals = 0xac0;   // fake cITSGlobals (the tree sim's context, primary+0x40)
constexpr size_t kTable = 0xb00;     // fake GscObjectTable
constexpr size_t kFound = 0xb40;     // fake cTSObject: what FindObjectWithGuid answers
constexpr size_t kOwner = 0xb80;     // fake cITSBehavior: tree owner and selector behaviour
constexpr size_t kConstants = 0xbc0; // fake cITSBehaviorConstants
constexpr size_t kSelector = 0xc00;  // fake cITSObjectSelector: the school and major object infos
constexpr size_t kContextCell = 0x40; // the primary's mTreeSim.mContext
constexpr size_t kMotivesCell = kSub + 0x524;

// Byte offset of Person Data word `index` in the world.
constexpr size_t PersonDataAt(uint32_t index)
{
    return kSub + 0x356 + 2 * static_cast<size_t>(index);
}

// The fake objects, by the vtable they carry.
enum Fake : uint32_t {
    kPersonFake,
    kObjectFake,
    kMotivesFake,
    kServiceFake,
    kInfoFake,
    kGlobalsFake,
    kTableFake,
    kFoundFake,
    kOwnerFake,
    kConstantsFake,
    kSelectorFake,
    // Slice 3 (tests/ts_person_slice3.cpp): the interactions, reaction objects and tokens have several instances each,
    // planted by BuildSlice3; kFakeAt gives the first.
    kInteractionFake,
    kReactionFake,
    kExtraFake,
    kOtherFake,
    kFrameworkFake,
    kSettingsFake,
    kHoodFake,
    kInventoryFake,
    kTokenFake,
    kControllerFake,
    kLotInfoFake,
    kHoodInfoFake,
    kFileRefFake,
    kDefTableFake,
    kRoutingFake,
    // Slice 4 (tests/ts_person_slice4.cpp): the primary's tree sim face, the neighbour manager and neighbour, the use
    // counters, the attribute table, the face's own curve set, motive effects and search snapshots (the other three
    // snapshots carry the same vtable, planted by BuildSlice4), the command line and the COM directory.
    kTreeSimFake,
    kNeighborManagerFake,
    kNeighborFake,
    kCountersFake,
    kAttributeTableFake,
    kCurveSetFake,
    kEffectsFake,
    kSnapshotFake,
    kCmdLineFake,
    kComFake,
    kFakeCount
};
constexpr size_t kInteractions = 0xd00; // 8 fake cITSInteraction, 0x10 apart
constexpr size_t kReactionObjects = 0xd80; // 4 fake cTSObject (reaction objects), 0x10 apart
constexpr size_t kExtra = 0xdc0;       // an interaction's extra object (QueryInterface only)
constexpr size_t kOther = 0xde0;       // the other person's cITSPerson face it hands out
constexpr size_t kFramework = 0xe00;   // fake cIGZFrameWork (game global 0x10c9378)
constexpr size_t kSettings = 0xe20;    // fake cIGZPropertySetString: the settings service
constexpr size_t kHood = 0xe40;        // fake cITSNeighborhood
constexpr size_t kInventory = 0xe60;   // fake cITSInventory
constexpr size_t kTokens = 0xe80;      // 4 fake cITSInventoryToken, 0x10 apart
constexpr size_t kController = 0xec0;  // fake cITSGameStateController
constexpr size_t kLotInfo = 0xee0;     // fake cITSLotInfo
constexpr size_t kHoodInfo = 0xf00;    // fake cITSNeighborhoodInfo
constexpr size_t kFileRef = 0xf20;     // fake cITSObjectFileRef
constexpr size_t kDefTable = 0xf40;    // fake GscObjectDefTable
constexpr size_t kRouting = 0xf60;     // fake cITSRoutingObjectAggregate
constexpr size_t kTreeSim = 0x4;              // the primary's cTSTreeSim face
constexpr size_t kNeighborManager = 0x1250;   // fake cITSNeighborManager
constexpr size_t kNeighbor = 0x1260;          // fake cTSNeighbor
constexpr size_t kCounters = 0x1270;          // fake use counters of an object
constexpr size_t kAttributeTable = 0x1280;    // fake attribute table
constexpr size_t kCurveSet = kSub + 0x308;    // the face's motive curve set
constexpr size_t kEffects = kSub + 0x31c;     // its cITSMotiveEffects face
constexpr size_t kSnapshot = kSub + 0x30;     // the face's first search snapshot
constexpr size_t kCmdLine = 0x12c0;           // fake cIGZCmdLine
constexpr size_t kCom = 0x12d0;               // fake cIGZCOM
constexpr size_t kFakeAt[kFakeCount] = {kSub, 0, kMotives, kService, kInfo, kGlobals, kTable, kFound, kOwner, kConstants, kSelector,
                                        kInteractions, kReactionObjects, kExtra, kOther, kFramework, kSettings, kHood,
                                        kInventory, kTokens, kController, kLotInfo, kHoodInfo, kFileRef, kDefTable, kRouting,
                                        kTreeSim, kNeighborManager, kNeighbor, kCounters, kAttributeTable, kCurveSet,
                                        kEffects, kSnapshot, kCmdLine, kCom};
constexpr size_t kSlots = 368; // the largest of the fakes' vtables (cTSObject's)

// Per (fake, slot): the answer of the recorder, and whether it is a world offset to hand out as an address.
inline uint32_t gAnswer[kFakeCount][kSlots];
inline bool gAnswerIsLink[kFakeCount][kSlots];
inline void *gVtable[kFakeCount][kSlots];

inline uint32_t Answer(uint32_t fake, uint32_t slot)
{
    if (gAnswerIsLink[fake][slot]) return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(tsworld::gWorld->At(gAnswer[fake][slot])));
    return gAnswer[fake][slot];
}

// Recorders by argument count. They are __fastcall (this in ecx, edx unused) so they pop their stack arguments as the
// game's __thiscall callees do. A float argument arrives as its bits; a float answer leaves in st(0).
template <uint32_t F, uint32_t S> uint32_t __fastcall Rec0(void *self, void *)
{
    tsworld::Note(S + F * 1000, self);
    return Answer(F, S);
}
template <uint32_t F, uint32_t S> uint32_t __fastcall Rec1(void *self, void *, uint32_t a)
{
    tsworld::Note(S + F * 1000, self, a);
    return Answer(F, S);
}
template <uint32_t F, uint32_t S> uint32_t __fastcall Rec2(void *self, void *, uint32_t a, uint32_t b)
{
    tsworld::Note(S + F * 1000, self, a, b);
    return Answer(F, S);
}
template <uint32_t F, uint32_t S> uint32_t __fastcall Rec3(void *self, void *, uint32_t a, uint32_t b, uint32_t c)
{
    tsworld::Note(S + F * 1000, self, a, b, c);
    return Answer(F, S);
}
template <uint32_t F, uint32_t S> uint32_t __fastcall Rec4(void *self, void *, uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    tsworld::Note(S + F * 1000, self, a, b, c, d);
    return Answer(F, S);
}
template <uint32_t F, uint32_t S> float __fastcall RecFloat1(void *self, void *, uint32_t a)
{
    tsworld::Note(S + F * 1000, self, a);
    return std::bit_cast<float>(gAnswer[F][S]);
}

// The slots the slice-1 bodies call, with the producer each fake stands in for.
inline void InstallVtables()
{
    for (auto &table : gVtable)
        for (auto &slot : table) slot = nullptr;
    auto &person = gVtable[kPersonFake];
    person[10] = reinterpret_cast<void *>(&Rec2<kPersonFake, 10>);     // GetPersonData (0x51aa40)
    person[13] = reinterpret_cast<void *>(&RecFloat1<kPersonFake, 13>); // GetMotive (0x519d30)
    person[19] = reinterpret_cast<void *>(&Rec0<kPersonFake, 19>);     // GetAgeCategory (0x51b480)
    person[20] = reinterpret_cast<void *>(&Rec0<kPersonFake, 20>);     // GetLifeStage (0x51aa60)
    person[30] = reinterpret_cast<void *>(&Rec0<kPersonFake, 30>);     // PicksBestOnly (0x51c210)
    person[46] = reinterpret_cast<void *>(&Rec0<kPersonFake, 46>);     // IsPet (0x51bf20)
    person[55] = reinterpret_cast<void *>(&Rec0<kPersonFake, 55>);     // GetPersonFlags9EBit3 (0x51c130)
    person[68] = reinterpret_cast<void *>(&Rec0<kPersonFake, 68>);     // GetLinkedObjectInfo (0x519a40)
    gVtable[kObjectFake][25] = reinterpret_cast<void *>(&Rec1<kObjectFake, 25>); // cTSObject::TestFlags
    auto &motives = gVtable[kMotivesFake];
    motives[9] = reinterpret_cast<void *>(&RecFloat1<kMotivesFake, 9>); // cITSMotives::GetMotive
    motives[11] = reinterpret_cast<void *>(&Rec2<kMotivesFake, 11>);    // cITSMotives::SetMotive (void)
    motives[15] = reinterpret_cast<void *>(&Rec1<kMotivesFake, 15>);    // cITSMotives::GetMotivePtr
    motives[16] = reinterpret_cast<void *>(&Rec1<kMotivesFake, 16>);    // cITSMotives::GetOldMotivePtr
    gVtable[kServiceFake][43] = reinterpret_cast<void *>(&Rec0<kServiceFake, 43>); // SimServiceC::IsAutonomyOverridden
    gVtable[kServiceFake][74] = reinterpret_cast<void *>(&Rec1<kServiceFake, 74>); // SimServiceC::MapAgeStage
    gVtable[kInfoFake][49] = reinterpret_cast<void *>(&Rec1<kInfoFake, 49>);       // TokenObjectInfo::GetNameInto (void)
}

// A callee's eax: byte and word tests see only the low part, so it is sometimes zero there with high bits set.
inline uint32_t PickRet(std::mt19937 &rng)
{
    const uint32_t v = rng();
    switch (rng() % 5) {
    case 0: return v & 0xffffff00u;
    case 1: return v & 0xffff0000u;
    case 2: return v & 1u;
    default: return v;
    }
}

// Age codes on and around every band edge GetAgeCategory and the Is* tests use, negatives, and random words.
inline constexpr uint16_t kAgeEdges[] = {0, 1, 2, 3, 4, 0xe, 0xf, 0x10, 0x11, 0x12, 0x13, 0x14, 0x31, 0x32, 0x33, 0x34,
                                         0x7fff, 0x8000, 0xffff, 0xfffe,
                                         // High-byte aliases of the band edges: the bands compare whole words.
                                         0x101, 0x102, 0x103, 0x113, 0x8002};

inline uint16_t PickAge(std::mt19937 &rng)
{
    if (rng() % 6 == 0) return static_cast<uint16_t>(rng());
    return kAgeEdges[rng() % std::size(kAgeEdges)];
}

// Species 0-3 (human, large dog, small dog, cat), sometimes another word or one whose low byte is human's (0): the
// species tests compare the whole word.
inline uint16_t PickSpecies(std::mt19937 &rng)
{
    static constexpr uint16_t kLowByteZero[] = {0x100, 0x200, 0x8000, 0xff00};
    switch (rng() % 8) {
    case 0: return static_cast<uint16_t>(rng());
    case 1: return kLowByteZero[rng() % std::size(kLowByteZero)];
    default: return static_cast<uint16_t>(rng() % 4);
    }
}

// A flag-like word: zero, one, or random.
inline uint16_t PickSmall(std::mt19937 &rng)
{
    switch (rng() % 4) {
    case 0: return 0;
    case 1: return 1;
    default: return static_cast<uint16_t>(rng());
    }
}

// A float motive: signs, zeros, edges near zero, NaN, and random values.
inline uint32_t PickFloatBits(std::mt19937 &rng)
{
    static constexpr uint32_t kEdges[] = {0x00000000u, 0x80000000u, 0x3f800000u, 0xbf800000u, 0x00000001u,
                                          0x80000001u, 0x7fc00000u, 0xffc00000u, 0x7f800000u, 0xff800000u};
    if (rng() % 3 == 0) return kEdges[rng() % std::size(kEdges)];
    return rng();
}

// Saves and restores GetCachedSingletonC's cache cell (0x10cc290) and the framework cell it falls back to (0x10c9378).
class ServiceCells {
public:
    ServiceCells() : cache_(ts2_rva_10cc290), framework_(GlobalFrameworkFace()) {}
    ~ServiceCells()
    {
        ts2_rva_10cc290 = cache_;
        GlobalFrameworkFace() = framework_;
    }
    ServiceCells(const ServiceCells &) = delete;
    ServiceCells &operator=(const ServiceCells &) = delete;

    // The service is the world's fake one, or absent (both cells null, so GetCachedSingletonC answers null).
    static void Point(World &w, bool present)
    {
        ts2_rva_10cc290 = present ? w.At(kService) : nullptr;
        GlobalFrameworkFace() = nullptr;
    }

private:
    void *cache_;
    void *framework_;
};

// Randomizes the world and the answers, plants the fake vtables and the motives pointer, and returns the generator for
// the case's own choices. `motives` false leaves the motives cell null.
inline std::mt19937 Build(World &w, uint32_t seed, bool motives = true)
{
    std::mt19937 rng = tsworld::Randomize(w, seed);
    for (uint32_t f = 0; f < kFakeCount; ++f) {
        w.Put<void *>(kFakeAt[f], gVtable[f]);
        for (uint32_t s = 0; s < kSlots; ++s) {
            gAnswer[f][s] = PickRet(rng);
            gAnswerIsLink[f][s] = false;
        }
    }
    gAnswer[kPersonFake][13] = gAnswer[kMotivesFake][9] = PickFloatBits(rng);
    // GetLinkedObjectInfo: the fake info object, or null.
    if (rng() % 3 != 0) {
        gAnswer[kPersonFake][68] = static_cast<uint32_t>(kInfo);
        gAnswerIsLink[kPersonFake][68] = true;
    } else {
        gAnswer[kPersonFake][68] = 0;
    }
    if (motives)
        w.Link(kMotivesCell, kMotives);
    else
        w.Put<void *>(kMotivesCell, nullptr);
    return rng;
}

// ---- Slice 2: behaviour constants of the objects Person Data GUIDs name ----

// What the fake cITSBehavior::GetConstants hands back through `out`: the fake constants object or null.
inline bool gConstantsOut = true;
// The fake cITSBehaviorConstants::GetConstant answers, by index & 15 (int16 values in the low word), plus a small bias
// (-1..1) by the id last asked of GetConstants (id & 7), so constants of different ids differ.
inline uint32_t gConstantAnswer[16];
inline int32_t gConstantIdBias[8];
inline uint32_t gConstantsId;

// GetPersonData (slot 10) answering the face's own Person Data word, so GUID pairs and planted words reach the body;
// the high half of eax is the case's garbage. Indices past the array answer the recorder's choice.
inline uint32_t __fastcall PersonDataFake(void *self, void *, uint32_t index, uint32_t flag)
{
    tsworld::Note(10 + kPersonFake * 1000, self, index, flag);
    const uint32_t garbage = gAnswer[kPersonFake][10] & 0xffff0000u;
    if (index >= cTSPersonITS::kPersonDataCount) return gAnswer[kPersonFake][10];
    uint16_t word;
    std::memcpy(&word, static_cast<uint8_t *>(self) + 0x356 + 2 * index, sizeof(word));
    return garbage | word;
}

// cITSBehavior::GetConstants (slot 29): stores the constants object (or null) through `out` and, as the resource
// getter behind it does, answers whether it found one: al 1 or 0, under the recorder's garbage high bytes (the major
// path tests only al). `out` is a local of the caller, so it is not recorded.
inline uint32_t __fastcall GetConstantsFake(void *self, void *, uint32_t id, uint32_t iid, void **out)
{
    tsworld::Note(29 + kOwnerFake * 1000, self, id, iid);
    gConstantsId = id;
    *out = gConstantsOut ? tsworld::gWorld->At(kConstants) : nullptr;
    return (gAnswer[kOwnerFake][29] & 0xffffff00u) | (gConstantsOut ? 1u : 0u);
}

// cITSBehaviorConstants::GetConstant (slot 11).
inline uint32_t __fastcall GetConstantFake(void *self, void *, uint32_t index)
{
    tsworld::Note(11 + kConstantsFake * 1000, self, index);
    return gConstantAnswer[index & 15] + static_cast<uint32_t>(gConstantIdBias[gConstantsId & 7]);
}

// The slots the slice-2 bodies call. Call after InstallVtables (slot 10 becomes PersonDataFake).
inline void InstallSlice2Vtables()
{
    auto &person = gVtable[kPersonFake];
    person[10] = reinterpret_cast<void *>(&PersonDataFake);
    person[42] = reinterpret_cast<void *>(&Rec0<kPersonFake, 42>);   // IsTeen
    person[72] = reinterpret_cast<void *>(&Rec0<kPersonFake, 72>);   // GetLinkedConstant1002 (0x5196c0)
    person[86] = reinterpret_cast<void *>(&Rec0<kPersonFake, 86>);   // GetSchoolObjectInfo (0x51b390)
    person[92] = reinterpret_cast<void *>(&Rec0<kPersonFake, 92>);   // GetMajorConstant1002 (0x518400)
    person[95] = reinterpret_cast<void *>(&Rec0<kPersonFake, 95>);   // GetSemester (0x518cc0)
    person[98] = reinterpret_cast<void *>(&Rec0<kPersonFake, 98>);   // GetMajorObjectInfo (0x518c60)
    person[101] = reinterpret_cast<void *>(&Rec0<kPersonFake, 101>); // GetPersonData04 (0x5187c0)
    person[103] = reinterpret_cast<void *>(&Rec0<kPersonFake, 103>); // GetReversedADNibble (0x5187d0)
    gVtable[kGlobalsFake][26] = reinterpret_cast<void *>(&Rec0<kGlobalsFake, 26>); // cITSGlobals::GetObjectTable
    gVtable[kTableFake][42] = reinterpret_cast<void *>(&Rec1<kTableFake, 42>);     // GscObjectTable::FindObjectWithGuid
    gVtable[kFoundFake][61] = reinterpret_cast<void *>(&Rec0<kFoundFake, 61>);     // cTSObject::GetObjectInfo
    gVtable[kFoundFake][89] = reinterpret_cast<void *>(&Rec0<kFoundFake, 89>);     // cTSObject::GetTreeOwner
    gVtable[kOwnerFake][29] = reinterpret_cast<void *>(&GetConstantsFake);        // cITSBehavior::GetConstants
    gVtable[kConstantsFake][2] = reinterpret_cast<void *>(&Rec0<kConstantsFake, 2>); // Release
    gVtable[kConstantsFake][11] = reinterpret_cast<void *>(&GetConstantFake);        // GetConstant
    gVtable[kSelectorFake][18] = reinterpret_cast<void *>(&Rec0<kSelectorFake, 18>); // cITSObjectSelector::GetBehavior
    gVtable[kSelectorFake][49] = reinterpret_cast<void *>(&Rec1<kSelectorFake, 49>); // CopyCatalogName
    gVtable[kSelectorFake][53] = reinterpret_cast<void *>(&Rec1<kSelectorFake, 53>); // CopyCatalogText
}

// Points answer (fake, slot) at the fake object at world offset `target`, or null.
inline void LinkAnswer(uint32_t fake, uint32_t slot, size_t target, bool present)
{
    gAnswer[fake][slot] = present ? static_cast<uint32_t>(target) : 0;
    gAnswerIsLink[fake][slot] = present;
}

// A small signed word (thresholds and the values ranked against them collide often), sometimes any word.
inline uint16_t PickRankWord(std::mt19937 &rng)
{
    if ((rng() >> 8) % 5 == 0) return static_cast<uint16_t>(rng());
    return static_cast<uint16_t>(static_cast<int16_t>((rng() >> 8) % 9) - 4);
}

// A GUID pair: both words zero (no object), one of them zero, or random.
inline void PlantGuid(World &w, std::mt19937 &rng, uint32_t highIndex, uint32_t lowIndex)
{
    uint16_t high = static_cast<uint16_t>(rng()), low = static_cast<uint16_t>(rng());
    switch ((rng() >> 8) % 6) {
    case 0: high = low = 0; break;
    case 1: high = 0; break;
    case 2: low = 0; break;
    default: break;
    }
    w.Put<uint16_t>(PersonDataAt(highIndex), high);
    w.Put<uint16_t>(PersonDataAt(lowIndex), low);
}

// Slice-2 world: Build, then the object chain context -> table -> found object -> tree owner -> constants, the major
// and school infos (selector fake) and the GUID pairs. `tableAlways` keeps the object table present (the constants
// helpers do not check it for null; the object-info slots do).
inline std::mt19937 BuildSlice2(World &w, uint32_t seed, bool tableAlways)
{
    std::mt19937 rng = Build(w, seed);
    w.Link(kContextCell, kGlobals);
    LinkAnswer(kGlobalsFake, 26, kTable, tableAlways || (rng() >> 8) % 5 != 0);
    LinkAnswer(kTableFake, 42, kFound, (rng() >> 8) % 5 != 0);
    LinkAnswer(kFoundFake, 61, kSelector, (rng() >> 8) % 4 != 0);
    LinkAnswer(kFoundFake, 89, kOwner, true);
    LinkAnswer(kSelectorFake, 18, kOwner, true);
    LinkAnswer(kPersonFake, 86, kSelector, (rng() >> 8) % 4 != 0);
    LinkAnswer(kPersonFake, 98, kSelector, (rng() >> 8) % 4 != 0);
    gConstantsOut = (rng() >> 8) % 5 != 0;
    // The catalog copies are bool: al 0 or 1 under garbage high bytes.
    gAnswer[kSelectorFake][49] = (rng() & 0xffffff00u) | ((rng() >> 8) & 1);
    gAnswer[kSelectorFake][53] = (rng() & 0xffffff00u) | ((rng() >> 8) & 1);
    for (auto &answer : gConstantAnswer) answer = (rng() & 0xffff0000u) | PickRankWord(rng);
    for (auto &bias : gConstantIdBias) bias = static_cast<int32_t>((rng() >> 8) % 3) - 1;
    PlantGuid(w, rng, cTSPersonITS::kPersonLinkGuidHigh, cTSPersonITS::kPersonLinkGuidLow);
    PlantGuid(w, rng, cTSPersonITS::kPersonSchoolGuidHigh, cTSPersonITS::kPersonSchoolGuidLow);
    PlantGuid(w, rng, cTSPersonITS::kPersonMajorGuidHigh, cTSPersonITS::kPersonMajorGuidLow);
    PlantGuid(w, rng, cTSPersonITS::kPersonInfoA8GuidHigh, cTSPersonITS::kPersonInfoA8GuidLow);
    return rng;
}

inline OurFace *Person(World &w)
{
    return reinterpret_cast<OurFace *>(w.At(kSub));
}

// Registers, for one test's scope, the cells a case compares as offsets: the motives pointer (the fake vtables live
// outside the world). Cleared on exit so later tests in the shard compare plain bytes again.
class PointerCellsScope {
public:
    PointerCellsScope() { tsworld::gPointerCells = {kMotivesCell}; }
    ~PointerCellsScope() { tsworld::gPointerCells.clear(); }
    PointerCellsScope(const PointerCellsScope &) = delete;
    PointerCellsScope &operator=(const PointerCellsScope &) = delete;
};

} // namespace personworld
