#pragma once
// The world of the nTSSG::cPerson tests (lane 261223zzf; tests/sg_person_outfit.cpp, sg_person_animation.cpp,
// sg_person_scene.cpp): a whole person, made by the side's own constructor, and fakes (tests/drawfx_core.h) for
// everything its bodies reach.
//
// A side's run: RunSide() makes the person in a block (the original constructor 0x28a660, or ours), draws the world, puts
// fakes over the faces the bodies call on their own object (Embed: the primary face, the aggregate, cIObject, cIAnimatable,
// cIPerson), makes the call, notes what it left, and takes the person apart again with the side's own destructor. The
// original body is called at its address. Ours is called through the slot of our own table (read before the fakes went over
// it), as the standalone program's callers reach it, or on some seeds through its hook entry point (cPersonAdapters).
//
// What is compared (drawfx::Same): every call on a fake that changes something, in order, with its arguments; the result;
// the person's own data; the person data (cITSPerson slots 10 / 11) and the counts of every fake at the end.
//
// Narrowings:
//   - questions (slots named '?' in tests/sg_person_slots.h: getters, QueryInterface, AddRef, Release) are left out of the
//     comparison: which of them are asked, how often and between which other calls is the compiler's and the
//     inliner's business, and the game asks several whose answer it drops (0x28d043). What they lead to is compared, and so
//     is every count they leave;
//   - upper bits of byte and bool results are not compared (the callers read al: 0x28da5a), and the fakes hand back such results
//     with drawn upper bits;
//   - the original's inherited constructor (0x26b9d0) leaves cAnimatable::mPlacedTransform unset, ours clears it
//     (tests/sg_locomotable_class.cpp): zeroed on the original side.
#include "code_patch.h"
#include "sg_animatable_fx.h"
#include "sg_person_slots.h"
#include "sgfx.h"
#include "ts_services_fixture.h"
#include "vtable_faces.h"

#include "cas/BodyPartIds.h"
#include "cas/cTSSimOutfitData.h"
#include "gz/cIGZMessage2Standard.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h"
#include "sg/cIChoreoRequestAnim.h"
#include "sg/cPerson.h"
#include "sg/cPersonAdapters.h"
#include "sg/cSceneManager.h"
#include "ts/cTSPersistDBSegmentT.h"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>
#include <memory>
#include <random>
#include <type_traits>

namespace personfx {

using drawfx::Fake;
using drawfx::Note;
using drawfx::P;
using drawfx::Ptr;
using nTSSG::cPerson;
using nTSSG::cPersonAdapters;
using Rng = std::mt19937;
using Key = cGZPersistResourceKey;

// ---- the person's faces ----
enum Face : unsigned { kPrimary0, kPersist0, kSpatial0, kAggregate0, kNode0, kAnimatable0, kPerson0, kFaces };
constexpr uint32_t kFaceAt[kFaces] = {
    0, 0xc, 0x74, cPerson::kAggregateFace, cPerson::kObjectFace, cPerson::kAnimatableFace, cPerson::kPersonFace};
constexpr int kNoSlot = -1; // a function no table reaches

constexpr uint32_t kBlockSize = 0x700, kBlockTag = 0x7a000000, kPiecesTag = 0x7a100000;
constexpr uint32_t kFrameworkCell = 0x10c9378, kPersistCell = 0x10faf6c, kCasCell = 0x10cc8ec, kBodyPartsCell = 0x10faf70,
                   kStateCell = 0x10cc458, kSceneGraphCell = 0x10f8fcc, kWorldDbCell = 0x10cc45c, kSceneManagerCell = 0x10cc460;

// The outfits of the world by the part they play.
enum OutfitRole : unsigned { kStored, kWorn, kNextAge, kMade, kLot, kPicked, kPrepared, kGrown, kOutfits };

// An interface with virtual bases: its own table, and the cIGZUnknown (or cIExtension) it is counted through.
struct Shared {
    animfx::VbObj object;
    Fake own, counted;
    template <const drawfx::Iface &I> void Reset(uint32_t id)
    {
        own.Reset<I>(id);
        counted.Reset<animfx::kUnknown>(id + 1);
        animfx::InitVb(object, &own, &counted, nullptr);
    }
    void SecondBase(Shared &base) { object.vbt[2] = int32_t(P(&base.object) - P(&object.vbptr)); }
};

struct Keys { // a game vector of resource keys (or of pointers)
    const void *first, *last, *end;
};

struct World {
    alignas(16) uint8_t block[kBlockSize];
    bool original, throughTable;
    void *tables[kFaces];

    Fake primary, aggregate, node, animatable, face; // over the person's own faces
    Fake sim, owner, held[3], character, fileRef;
    Fake persist, manager, segment, package;
    Fake outfits[kOutfits];
    Fake framework, com, steps;
    Fake catalog, skinCatalog, bodyParts, cas;
    Fake globals, families, family, controller, settings, uiManager, thumbnails, messages, sceneManager, simulator, state;
    Fake picture, model, keptModel, shadow, child, unknown;
    Fake animManager, timer, worldDb;
    Shared queue, customQueue, walking, pose, dynamics, effects, made;

    uint16_t data[256]; // the person data
    // Whether each asked-for thing is there.
    bool hasPerson, hasCharacter, hasFileRef, hasStored, hasSegment, foundSegment, hasPackage, hasLotOutfit, hasPicked;
    bool hasFramework, hasQueue, hasCustomQueue, hasWalking, hasEffects, hasPending, hasFinished, hasFamily, hasSkeleton;
    bool hasNewOutfit, hasSetting;
    uint8_t setting;
    uint32_t walkEntries, children;
    // The parts each outfit has clothes for, by category (its bit; kNoCategory: none of them), of its own and as overrides. Drawn
    // apart, so that asking another outfit, another category or the other list gives another answer.
    static constexpr unsigned kNoCategory = 16;
    uint32_t clothes[kOutfits][2][kNoCategory + 1];
    Key keys[4], outfitKey[kOutfits];
    Keys hairKeys, faceKeys;
    bool hasFaceKeys;
    // What a test adds to GetResource and GetSystemService.
    uint32_t (*moreResources)(const uint32_t *args);
    uint32_t (*moreServices)(const uint32_t *args);
};
inline World gw;
inline difftest::Context *gCtx;

inline uint8_t *Self() { return gw.block; }
inline cPerson &Person() { return *reinterpret_cast<cPerson *>(gw.block); }

// ---- answers ----
inline void SetWord(void *at, const void *value) { *static_cast<const void **>(at) = value; }
inline uint32_t Give(uint32_t out, Fake &object)
{
    ++object.refs;
    SetWord(reinterpret_cast<void *>(uintptr_t(out)), &object);
    return 1;
}
inline uint32_t Give(uint32_t out, Shared &object)
{
    ++object.counted.refs;
    SetWord(reinterpret_cast<void *>(uintptr_t(out)), &object.object);
    return 1;
}
inline Key KeyAt(uint32_t p) { return *reinterpret_cast<const Key *>(uintptr_t(p)); }
// A byte answer: only al counts.
inline uint32_t Byte(Rng &rng, uint32_t value) { return (rng() & 0xffffff00u) | (value & 0xff); }
inline uint32_t Half(Rng &rng, uint32_t value) { return (rng() & 0xffff0000u) | (value & 0xffff); }
inline bool Mostly(Rng &rng) { return rng() % 8 != 0; }
inline bool Often(Rng &rng) { return rng() % 4 != 0; }
inline bool Coin(Rng &rng) { return rng() % 2 != 0; }
template <class T, size_t N> T Pick(Rng &rng, const T (&values)[N]) { return values[rng() % N]; }
inline float DrawFloat(Rng &rng) { return float(int32_t(rng() % 20001) - 10000) / 64.0f; }
inline Key DrawKey(Rng &rng, uint32_t type) { return {type, uint32_t(rng()), uint32_t(rng()), uint32_t(rng())}; }

inline uint32_t QueryEdithObject(Fake &, const uint32_t *a)
{
    return a[0] == 0x5a69d3d5 && gw.hasPerson ? Give(a[1], gw.sim) : 0; // cITSPerson
}
inline uint32_t GetPersonData(Fake &self, const uint32_t *a) { return self.value[0] << 16 | gw.data[a[0] & 0xff]; }
inline uint32_t SetPersonData(Fake &, const uint32_t *a)
{
    gw.data[a[0] & 0xff] = uint16_t(a[1]);
    return 0;
}
inline uint32_t GetSystemService(Fake &, const uint32_t *a)
{
    switch (a[0]) {
    case 0x056b906e: return a[1] == 0x9af5e924 ? Give(a[2], gw.persist) : 0;
    case 0x4cf22ab5: return a[1] == 0x2cf22a9b ? Give(a[2], gw.cas) : 0;
    case 0xeb7d6513: return a[1] == 0xcb7d64f8 ? Give(a[2], gw.bodyParts) : 0;
    case 0x0c4f252f: return a[1] == 0x2c4f2954 ? Give(a[2], gw.catalog) : 0;
    case 0x4bcf1bb0: return a[1] == 0x0bcf1b58 ? Give(a[2], gw.skinCatalog) : 0;
    case 0x0ac1887e: return a[1] == 0x4bb0d269 ? Give(a[2], gw.settings) : 0;
    case 0x0bd09b0b: return a[1] == 0xebd09b07 ? Give(a[2], gw.uiManager) : 0;
    default:
        if (gw.moreServices) return gw.moreServices(a);
        Note("unknown service", {a[0], a[1]});
        return 0;
    }
}
inline uint32_t GetResource(Fake &, const uint32_t *a)
{
    const Key key = KeyAt(a[0]);
    if (key.type == nTSCASCore::cTSSimOutfitData::kClassId && a[1] == nTSCASCore::cITSSimOutfitData::kInterfaceId) {
        if (key.resource == 0xb0858c5f) { // a lot's
            Note("lot outfit", {key.group, key.instance});
            return gw.hasLotOutfit ? Give(a[2], gw.outfits[kLot]) : 0;
        }
        Note("stored outfit", {key.group, key.instance, key.resource});
        return gw.hasStored ? Give(a[2], gw.outfits[kStored]) : 0;
    }
    if (gw.moreResources) return gw.moreResources(a);
    Note("unknown resource", {key.type, a[1]});
    return 0;
}
inline uint32_t FindSegmentWithKey(Fake &, const uint32_t *a) { return gw.hasSegment ? Give(a[1], gw.segment) : 0; }
inline uint32_t FindSegment(Fake &, const uint32_t *a) { return gw.foundSegment ? Give(a[2], gw.segment) : 0; }
inline uint32_t FindExtension(Fake &, const uint32_t *a)
{
    switch (a[0]) {
    case 0x1aff3bd4: return gw.hasQueue ? Give(a[1], gw.queue) : 0;
    case 0xfb87c2b9: return gw.hasCustomQueue ? Give(a[1], gw.customQueue) : 0;
    case 0x0bb263d5: return gw.hasEffects ? Give(a[1], gw.effects) : 0;
    default: Note("unknown extension", a[0]); return 0;
    }
}
inline uint32_t FindHandler(Fake &, const uint32_t *a)
{
    return a[0] == 0xdc152dbf && gw.hasWalking ? Give(a[1], gw.walking) : 0;
}
inline uint32_t EntryCount(Fake &, const uint32_t *) { return gw.walkEntries; }
inline uint32_t RemoveEntryAt(Fake &, const uint32_t *) { return --gw.walkEntries, 0; }
// (Where these two put their answer, a local or the person's member, is each compiler's own: only the question is noted.)
inline uint32_t GetClassObject(Fake &, const uint32_t *a)
{
    Note("class object", {a[0], a[1]});
    if (a[0] != nTSCASCore::cTSSimOutfitData::kClassId) return Give(a[2], gw.steps); // the walk records' step lists
    return gw.hasNewOutfit ? Give(a[2], gw.outfits[kMade]) : 0;
}
inline uint32_t TakePending(Fake &, const uint32_t *a) { return gw.hasPending ? Give(a[1], gw.outfits[kPrepared]) : 0; }
inline uint32_t TakeFinished(Fake &, const uint32_t *a) { return gw.hasFinished ? Give(a[1], gw.outfits[kGrown]) : 0; }
inline uint32_t MessageSend(Fake &, const uint32_t *a)
{
    auto *const message = reinterpret_cast<cIGZMessage2Standard *>(uintptr_t(a[0]));
    Note("message", {message->GetType(), message->GetData1(), message->GetData2()});
    return 1;
}
inline uint32_t PutPicture(uint32_t out) { return Give(out, gw.picture); }

// ---- an outfit ----
inline unsigned RoleOf(const Fake &outfit) { return unsigned(&outfit - gw.outfits); }
inline uint32_t OutfitKey(Fake &self, const uint32_t *a)
{
    *reinterpret_cast<Key *>(uintptr_t(a[0])) = gw.outfitKey[RoleOf(self)];
    return a[0];
}
inline uint32_t SetOutfitKey(Fake &self, const uint32_t *a) { return gw.outfitKey[RoleOf(self)] = KeyAt(a[0]), 1; }
inline uint32_t SetOutfitGroup(Fake &self, const uint32_t *a) { return gw.outfitKey[RoleOf(self)].group = a[0], 1; }
template <unsigned Getter> uint32_t Sets(Fake &self, const uint32_t *a) { return self.ret[Getter] = a[0], 0; }
inline uint32_t FindPartKeys(Fake &, const uint32_t *a)
{
    if (a[0] == nTSCASCore::kPartFace) return gw.hasFaceKeys ? P(&gw.faceKeys) : 0;
    return P(&gw.hairKeys);
}
inline uint32_t &ClothesOf(OutfitRole outfit, uint32_t category, bool overrides)
{
    const unsigned bit = std::has_single_bit(category) ? unsigned(std::countr_zero(category)) : World::kNoCategory;
    return gw.clothes[outfit][overrides][(std::min)(bit, World::kNoCategory)];
}
inline uint32_t HasPartKeys(Fake &self, const uint32_t *a) // (parts, category, overrides): bool, the upper bits drawn
{
    const bool has = (ClothesOf(OutfitRole(RoleOf(self)), a[1], uint8_t(a[2]) != 0) & a[0]) != 0;
    return (self.value[1] & 0xffffff00u) | uint32_t(has);
}
inline uint32_t LoadSkeleton(Fake &self, const uint32_t *a)
{
    Note("load the skeleton of outfit", RoleOf(self));
    return gw.hasSkeleton ? Give(a[0], gw.model) : 0;
}
// A merge makes the outfit the other's age and species.
inline uint32_t MergeFrom(Fake &self, const uint32_t *a)
{
    const auto *const source = reinterpret_cast<const Fake *>(uintptr_t(a[0]));
    if (!source) return 0;
    self.ret[22] = source->ret[22];
    return 1;
}

// ---- the scene node ----
inline uint32_t HasChildren(Fake &self, const uint32_t *) { return (self.value[2] & 0xffffff00u) | (gw.children != 0); }
inline uint32_t GetChildren(Fake &, const uint32_t *a)
{
    auto *const range = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    range[0] = range[1] = P(&gw.child);
    range[2] = 0;
    return a[0];
}
inline uint32_t RemoveChild(Fake &, const uint32_t *) { return --gw.children, 0; }

// ---- stand-ins ----
template <Fake World::*F> void *__cdecl Cached() { return &(gw.*F); }

// The functions that answer the game's services (on both sides), and the memory: one heap for both.
inline void *__cdecl GameNew(size_t n) { return ::operator new(n); }
// The original's C runtime has no clock here (its frequency is not set up); PrepareForAge seeds a generator it never asks.
inline long __cdecl StandClock() { return 1; }
struct Services {
    svcfx::AllocatorScope allocator;
    shape::DeleteRecorder deletes; // (the image's operator delete frees what our operator new made)
    shape::CodePatch gameNew{GameAddress<void>(0x824632), shape::CodeOf(&GameNew)};
    shape::CodePatch clock{GameAddress<void>(0x1ba00b), shape::CodeOf(&StandClock)};
    shape::StandIn com{0x1ae18d, &GZCOM, &Cached<&World::com>};
    shape::StandIn globals{0x20ddfb, &TSGlobals, &Cached<&World::globals>};
    shape::StandIn controller{0x20dde0, &GetGameStateController, &Cached<&World::controller>};
    shape::StandIn simulator{0x20df9a, &GetCachedSimulator, &Cached<&World::simulator>};
    shape::StandIn messages{0x9c5a89, &GetCachedMessageServer, &Cached<&World::messages>};
    shape::StandIn sceneManager{0x211ce1, &nTSSG::GetCachedSceneManager, &Cached<&World::sceneManager>};
};

// ---- the bases' bodies ----
// Our body of one of cLocomotable's slots: the code its own table's entry reaches past the compiler's thunks.
inline void *PastThunks(void *entry)
{
    auto *p = static_cast<uint8_t *>(entry);
    for (int step = 0; step < 16; ++step) {
        if (p[0] == 0x2b && p[1] == 0x49 && p[2] == 0xfc)
            p += 3;
        else if (p[0] == 0x83 && (p[1] == 0xe9 || p[1] == 0xc1))
            p += 3;
        else if (p[0] == 0x81 && (p[1] == 0xe9 || p[1] == 0xc1))
            p += 6;
        else if (p[0] == 0xe9) {
            int32_t rel;
            std::memcpy(&rel, p + 1, 4);
            p += 5 + rel;
        } else
            break;
    }
    return p;
}
constexpr uint32_t kBaseFaceAt[kFaces] = {0,
                                          0xc,
                                          0x74,
                                          nTSSG::cLocomotable::kAggregateFace,
                                          nTSSG::cLocomotable::kObjectFace,
                                          nTSSG::cLocomotable::kAnimatableFace,
                                          0};
inline void *BaseBody(Face face, unsigned slot)
{
    static uint8_t *const base = [] {
        difftest::NotCounted bookkeeping;
        drawfx::ResetAll();
        gw.com.Reset<animfx::kCom>(1);
        gw.steps.Reset<kNode>(2);
        gw.com.On(3, &GetClassObject);
        return reinterpret_cast<uint8_t *>(nTSSG::cLocomotable::Create()) - nTSSG::cLocomotable::kObjectFace;
    }();
    return PastThunks(vtfaces::SlotOf(base + kBaseFaceAt[face], slot));
}
// One of cLocomotable's bodies stood in for on both sides: the game's at `rva`, ours in slot `slot` of `face`.
struct BaseStandIn : shape::StandIn {
    template <class Stand>
    BaseStandIn(uint32_t rva, Face face, unsigned slot, Stand stand)
        : shape::StandIn(rva, static_cast<const uint8_t *>(BaseBody(face, slot)), stand)
    {
    }
};

// ---- a side's run ----
inline void ResetWorld(uint32_t, drawfx::Cells &cells)
{
    World &w = gw;
    sgfx::gPool.Reset(cells);
    w.primary.Reset<kPrimary>(1);
    w.aggregate.Reset<kAggregate>(2);
    w.node.Reset<kNode>(3);
    w.animatable.Reset<kAnimatable>(4);
    w.face.Reset<kPersonFace>(5);
    w.sim.Reset<kSim>(10);
    w.owner.Reset<kOwner>(11);
    for (unsigned i = 0; i < 3; ++i) w.held[i].Reset<kOwner>(12 + i);
    w.character.Reset<kCharacter>(16);
    w.fileRef.Reset<kFileRef>(17);
    w.persist.Reset<kPersist>(20);
    w.manager.Reset<kManager>(21);
    w.segment.Reset<kSegment>(22);
    w.package.Reset<kPackage>(23);
    for (unsigned i = 0; i < kOutfits; ++i) w.outfits[i].Reset<kOutfit>(30 + i);
    w.framework.Reset<animfx::kFramework>(40);
    w.com.Reset<kClassObjects>(41);
    w.steps.Reset<kNode>(42); // (only AddRef and Release are called, and Clear, slot 11)
    w.steps.Settle<11, 0>("");
    w.catalog.Reset<kCatalog>(43);
    w.skinCatalog.Reset<kSkinCatalog>(44);
    w.bodyParts.Reset<kBodyParts>(45);
    w.cas.Reset<kCas>(46);
    w.globals.Reset<kGlobals>(47);
    w.families.Reset<kFamilyManager>(48);
    w.family.Reset<kFamily>(49);
    w.controller.Reset<kController>(50);
    w.settings.Reset<kSettings>(51);
    w.uiManager.Reset<kUiManager>(52);
    w.thumbnails.Reset<kThumbnails>(53);
    w.messages.Reset<kMessages>(54);
    w.sceneManager.Reset<kSceneManager>(55);
    w.simulator.Reset<kSimulator>(56);
    w.state.Reset<kSgSystem>(57);
    w.picture.Reset<animfx::kUnknown>(60);
    w.model.Reset<kNode>(61);
    w.keptModel.Reset<kNode>(62);
    w.shadow.Reset<kShadow>(63);
    w.child.Reset<kNode>(64);
    w.unknown.Reset<animfx::kUnknown>(65);
    w.animManager.Reset<kAnimManager>(66);
    w.timer.Reset<kTimer>(67);
    w.queue.Reset<kQueue>(70);
    w.customQueue.Reset<animfx::kOpaque>(72);
    w.walking.Reset<kLocoHandler>(74);
    w.pose.Reset<kRequest>(76);
    w.dynamics.Reset<animfx::kOpaque>(78);
    w.effects.Reset<kEffects>(80);
    w.made.Reset<animfx::kOpaque>(82);
    w.customQueue.SecondBase(w.queue);
    w.dynamics.SecondBase(w.pose);
    w.made.SecondBase(w.pose);
    w.moreResources = nullptr;
    w.moreServices = nullptr;
    w.worldDb.Reset<kWorldDb>(58);

    cells.Set(kFrameworkCell, &w.framework);
    cells.Set(kPersistCell, &w.persist);
    cells.Set(kCasCell, &w.cas);
    cells.Set(kBodyPartsCell, &w.bodyParts);
    cells.Set(kStateCell, &w.state);
    cells.Set(kWorldDbCell, &w.worldDb);
    cells.Set(kSceneManagerCell, &w.sceneManager);
    cells.Set(kSceneGraphCell, &w.unknown); // (ToggleFaceOverlay asks for the scene graph system and drops it)
}

// The usual world: every thing there most of the time, drawn answers.
inline void DrawWorld(Rng &rng)
{
    using namespace nTSCASCore;
    World &w = gw;
    w.hasPerson = Mostly(rng);
    w.hasCharacter = Mostly(rng);
    w.hasFileRef = true; // (most bodies use it unchecked)
    w.hasStored = Mostly(rng);
    w.hasSegment = Often(rng);
    w.foundSegment = Often(rng);
    w.hasPackage = Often(rng);
    w.hasLotOutfit = Mostly(rng);
    w.hasPicked = Often(rng);
    w.hasFramework = true;
    w.hasQueue = w.hasCustomQueue = Mostly(rng);
    w.hasWalking = Often(rng);
    w.hasEffects = Coin(rng);
    w.hasPending = Coin(rng);
    w.hasFinished = Often(rng);
    w.hasFamily = Mostly(rng);
    w.hasSkeleton = Mostly(rng);
    w.hasNewOutfit = true;
    w.hasSetting = Coin(rng);
    w.setting = uint8_t(rng() % 2);
    w.walkEntries = rng() % 4;
    w.children = rng() % 3;
    // Half of them are enough to be dressed in.
    static constexpr uint32_t kClothes[] = {kPartBody, kPartBody | kPartHair, kPartTop | kPartBottom, kPartTop | kPartHair, kPartBottom, 0};
    for (auto &outfit : w.clothes)
        for (auto &list : outfit)
            for (uint32_t &parts : list) parts = Pick(rng, kClothes);
    for (Key &key : w.keys) key = DrawKey(rng, 0xebcf3e27);
    const unsigned faces = rng() % 4;
    w.hairKeys = {w.keys, w.keys + 1 + rng() % 2, w.keys + 4};
    w.faceKeys = {w.keys, w.keys + faces, w.keys + 4};
    w.hasFaceKeys = Mostly(rng);
    drawfx::AddRange(w.keys, sizeof w.keys, kPiecesTag);

    for (uint16_t &value : w.data) value = uint16_t(rng() % 3 ? rng() % 5 : rng());
    w.sim.value[0] = rng() & 0xffff;
    w.sim.On(10, &GetPersonData);
    w.sim.On(11, &SetPersonData);
    w.sim.Returns(8, &w.owner);
    static constexpr uint32_t kSpecies[] = {kSpeciesHuman, kSpeciesHuman, kSpeciesHuman, kSpeciesLargeDog, kSpeciesSmallDog,
                                             kSpeciesCat};
    w.sim.Returns(21, Pick(rng, kSpecies));
    const bool male = Coin(rng);
    w.sim.Returns(36, Byte(rng, male));
    w.sim.Returns(37, Byte(rng, !male));
    w.sim.Returns(38, Byte(rng, Often(rng)));
    w.owner.On(61, [](Fake &, const uint32_t *) { return gw.hasCharacter ? P(&gw.character) : 0u; });
    static constexpr uint32_t kCharacters[] = {0x51bfb2cd, 0x12345678, 0x00000042, 0xfedcba98};
    w.character.Returns(28, Pick(rng, kCharacters));
    w.character.On(67, [](Fake &, const uint32_t *) { return gw.hasFileRef ? P(&gw.fileRef) : 0u; });
    w.fileRef.Returns(11, rng());
    w.owner.Returns(92, "a sim");

    w.persist.On(5, &GetResource);
    w.persist.Returns(3, &w.manager);
    w.persist.Returns(16, Byte(rng, 1));
    w.persist.Returns(17, Byte(rng, 1));
    w.persist.Returns(28, Byte(rng, Often(rng)));
    w.persist.On(34, &FindSegment);
    w.manager.On(34, &FindSegmentWithKey);
    if (w.hasPackage) w.segment.AddFace(cITSPersistDBSegment::kIid, w.package);
    w.package.Returns(6, rng() % 4);
    w.framework.On(5, &GetSystemService);
    w.com.On(3, &GetClassObject);

    static constexpr uint32_t kAges[] = {kAgeToddler, kAgeChild, kAgeTeen, kAgeAdult, kAgeElder, kAgeYoungAdult, kAgeBaby};
    const uint32_t age = Pick(rng, kAges), species = Pick(rng, kSpecies);
    for (unsigned i = 0; i < kOutfits; ++i) {
        Fake &outfit = w.outfits[i];
        w.outfitKey[i] = DrawKey(rng, cTSSimOutfitData::kClassId);
        outfit.value[1] = rng();
        outfit.On(3, &OutfitKey);
        outfit.On(4, &SetOutfitKey);
        outfit.On(9, &SetOutfitGroup);
        outfit.Returns(22, Often(rng) ? age : Pick(rng, kAges));
        outfit.Returns(23, 1 + rng() % 3);
        outfit.Returns(24, Often(rng) ? species : Pick(rng, kSpecies));
        outfit.ReturnsFloat(27, 1.0f + float(rng() % 64) / 256.0f);
        outfit.Returns(28, &w.keys[rng() % 4]);
        outfit.Returns(29, &w.keys[rng() % 4]);
        static constexpr uint32_t kFitness[] = {0, 1, kFitnessFat};
        outfit.Returns(40, Pick(rng, kFitness));
        outfit.On(42, &FindPartKeys);
        outfit.On(44, &HasPartKeys);
        outfit.Returns(45, Often(rng) ? &w.keptModel : nullptr);
        outfit.On(50, &Sets<22>);
        outfit.On(52, &Sets<24>);
        outfit.On(67, &Sets<40>);
        outfit.On(88, &LoadSkeleton);
        outfit.On(95, &MergeFrom);
        outfit.AddFace(0x00000001, outfit);
    }
    if (rng() % 3 == 0) w.outfits[kLot].Returns(22, 0u);
    if (rng() % 3 == 0) w.outfits[kLot].Returns(23, 0u);

    w.catalog.On(42, &TakePending);
    w.catalog.On(43, &TakeFinished);
    w.cas.Returns(39, w.hasPicked ? &w.outfits[kPicked] : nullptr);
    w.cas.On(39, [](Fake &self, const uint32_t *) { return self.ret[39] ? ++gw.outfits[kPicked].refs, self.ret[39] : 0u; });
    w.cas.Returns(8, Byte(rng, Often(rng)));
    w.cas.Returns(36, Byte(rng, 1));
    w.globals.Returns(9, &w.families);
    w.families.Returns(11, w.hasFamily ? &w.family : nullptr);
    w.controller.Returns(11, rng());
    w.uiManager.Returns(4, &w.thumbnails);
    w.thumbnails.On(12, [](Fake &, const uint32_t *a) { return PutPicture(a[2]); });
    w.thumbnails.On(15, [](Fake &, const uint32_t *a) { return PutPicture(a[2]); });
    w.messages.On(3, &MessageSend);

    w.aggregate.On(4, &QueryEdithObject);
    w.node.On(24, &FindExtension);
    w.node.On(42, &GetChildren);
    w.node.On(46, &RemoveChild);
    w.node.value[2] = rng();
    w.node.On(52, &HasChildren);
    w.node.Returns(34, &w.model);
    w.node.Returns(78, Byte(rng, 1));
    w.node.Returns(120, &w.owner);
    w.node.Returns(129, Often(rng) ? &w.shadow : nullptr);
    w.shadow.Returns(18, Byte(rng, Coin(rng)));
    w.face.Returns(19, &w.sim);

    w.animManager.Returns(14, &w.timer);
    w.timer.Returns(11, rng());
    w.queue.own.Returns(54, &w.animManager);
    w.queue.own.On(59, &FindHandler);
    w.walking.own.On(7, &EntryCount);
    w.walking.own.On(2, &RemoveEntryAt);
}

// The person's own data, a drawn state of it.
inline void DrawPerson(Rng &rng)
{
    cPerson &p = Person();
    World &w = gw;
    p.mOutfitIndex = int32_t(rng() % 12) - 1;
    p.mSpecialOutfitId = rng() % 3 ? int32_t(rng() % 4) - 1 : int32_t(rng());
    if (Often(rng)) p.mOutfit = reinterpret_cast<nTSCASCore::cITSSimOutfitData *>(&w.outfits[kWorn]);
    if (Coin(rng)) p.mNextAgeOutfit = reinterpret_cast<nTSCASCore::cITSSimOutfitData *>(&w.outfits[kNextAge]);
    if (Coin(rng)) p.mShapeRef = reinterpret_cast<cIGZUnknown *>(&w.unknown);
    if (Often(rng)) p.mSkeletonModel = reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(&w.keptModel);
    p.mNextAgePicturePending = Coin(rng);
    if (Coin(rng)) p.mDynamics = reinterpret_cast<nGZSceneDBAnim::cIChoreoRequestAnim *>(&w.dynamics.object);
    p.mShownInReflections = Coin(rng);
    p.mSimShadows = Coin(rng);
    p.mSelected = Coin(rng);
    p.mFollowLevel = Coin(rng);
    p.mInsideObjectsOnLevelOnly = Coin(rng);
    p.mLastLevel = rng() % 3 ? int32_t(rng() % 7) - 1 : cPerson::kNoLevel;
    p.mWallView = int32_t(rng() % 3);
}

inline void NotePerson()
{
    const cPerson &p = Person();
    Note("person",
         {uint32_t(p.mOutfitIndex), uint32_t(p.mSpecialOutfitId), Ptr(p.mOutfit.Get()), Ptr(p.mNextAgeOutfit.Get()),
          Ptr(p.mShapeRef.Get()), Ptr(p.mSkeletonModel.Get()), p.mNextAgePicturePending, Ptr(p.mDynamics.Get()),
          p.mShownInReflections, p.mSimShadows, p.mSelected, p.mFollowLevel, p.mInsideObjectsOnLevelOnly,
          uint32_t(p.mLastLevel), uint32_t(p.mWallView)});
}
inline void NoteWorld()
{
    difftest::NotCounted bookkeeping;
    drawfx::Call data;
    data.note = "person data";
    for (const uint16_t value : gw.data) data.words.push_back(value);
    drawfx::gLog.push_back(std::move(data));
    drawfx::Call counts;
    counts.note = "counts (the id and the change of each fake whose count is not what it was)";
    constexpr int32_t unchanged = 1000; // (Fake::Reset)
    for (const Fake *fake : drawfx::gFakes) {
        if (fake->refs == unchanged) continue;
        counts.words.push_back(fake->id);
        counts.words.push_back(uint32_t(fake->refs - unchanged));
    }
    drawfx::gLog.push_back(std::move(counts));
}

// The questions are taken out of the log (narrowings, above).
inline void DropQuestions(size_t from)
{
    std::vector<drawfx::Call> &log = drawfx::gLog;
    log.erase(std::remove_if(log.begin() + from, log.end(),
                             [](const drawfx::Call &call) {
                                 if (!call.iface || call.slot >= call.iface->count) return false;
                                 const char *const name = call.iface->slots[call.slot].name;
                                 return name[0] == '?' || std::strcmp(name, "AddRef") == 0 ||
                                        std::strcmp(name, "Release") == 0 || std::strcmp(name, "QueryInterface") == 0;
                             }),
              log.end());
}

using Constructor = void *(__fastcall *)(void *, void *, uint32_t);
using Destructor = void(__fastcall *)(void *, void *);

// One side: `draw(rng)` adds to the drawn world, `act(rng)` makes the calls (Body, below) and notes their results.
template <class Draw, class Act> void RunSide(bool original, Rng &rng, Draw &&draw, Act &&act)
{
    World &w = gw;
    w.original = original;
    w.throughTable = rng() % 3 != 0;
    std::memset(w.block, 0xcd, sizeof w.block);
    drawfx::AddRange(w.block, sizeof w.block, kBlockTag);
    w.com.On(3, &GetClassObject);
    if (original) {
        gCtx->Original<Constructor>(0x28a660)(w.block, nullptr, 1);
        std::memset(w.block + 0x17c, 0, 0x1c); // mPlacedTransform (narrowings)
    } else {
        reinterpret_cast<Constructor>(const_cast<uint8_t *>(&cPerson_Constructor))(w.block, nullptr, 1);
    }
    for (unsigned f = 0; f < kFaces; ++f) std::memcpy(&w.tables[f], w.block + kFaceAt[f], sizeof(void *));
    DrawWorld(rng);
    DrawPerson(rng);
    draw(rng);
    w.primary.Embed(w.block + kFaceAt[kPrimary0]);
    w.aggregate.Embed(w.block + kFaceAt[kAggregate0]);
    w.node.Embed(w.block + kFaceAt[kNode0]);
    w.animatable.Embed(w.block + kFaceAt[kAnimatable0]);
    w.face.Embed(w.block + kFaceAt[kPerson0]);
    const size_t from = drawfx::gLog.size();
    act(rng);
    NotePerson();
    NoteWorld();
    DropQuestions(from);
    const size_t length = drawfx::gLog.size();
    for (unsigned f = 0; f < kFaces; ++f) std::memcpy(w.block + kFaceAt[f], &w.tables[f], sizeof(void *));
    if (original)
        gCtx->Original<Destructor>(0x28a960)(w.block, nullptr);
    else
        reinterpret_cast<Destructor>(const_cast<uint8_t *>(&cPerson_Destructor))(w.block, nullptr);
    drawfx::gLog.resize(length); // the destructor has its own test (tests/sg_person_class.cpp)
}

template <class Draw, class Act>
void Check(difftest::Context &ctx, const char *what, unsigned seeds, Draw &&draw, Act &&act)
{
    gCtx = &ctx;
    sgfx::CheckSides(ctx, what, seeds, &ResetWorld, [&](bool original, Rng &rng) { RunSide(original, rng, draw, act); });
}

// ---- the body under test ----
// The game's at `rva`; ours in slot `slot` of our own table of `face`, or its hook entry point `entry`.
template <class R, class... A> struct Body {
    using Fn = R(__fastcall *)(void *, void *, A...);
    uint32_t rva;
    Fn entry;
    Face face;
    int slot;

    R operator()(A... args) const { return On(Self() + kFaceAt[face], args...); }

private:
    R On(void *at, A... args) const
    {
        Fn fn = entry;
        if (gw.original)
            fn = gCtx->Original<Fn>(rva);
        else if (slot != kNoSlot && gw.throughTable)
            fn = reinterpret_cast<Fn>(static_cast<void *const *>(gw.tables[face])[slot]);
        return fn(at, nullptr, args...);
    }
};
template <class R, class... A>
Body(uint32_t, R(__fastcall *)(void *, void *, A...), Face, int) -> Body<R, A...>;

} // namespace personfx
