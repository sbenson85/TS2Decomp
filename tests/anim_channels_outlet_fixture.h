// Shared fixture of the uber outlet subclass tests (cChannelUberOutletQ, XYZ, Attribute): NaN payloads, the drawn x87
// control word, and the pool, lifetime and type-info checks every outlet subclass repeats with its own constants.
#pragma once

#include "anim_channels_fixture.h"
#include "anim_channels_outlet_faces.h"
#include "game/vtable.h"
#include "rz/RZMemory.h"
#include "sg/AnimChannels.h"
#include "sg/cChannelUberOutlet.h"
#include "sg/cExtension.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <optional>
#include <vector>

namespace outfx {

using namespace anfx;

// A NaN with a payload naming where it was planted (signalling or quiet, either sign).
inline float Nan(std::mt19937 &rng, uint32_t mark)
{
    return std::bit_cast<float>((rng() % 2 ? 0x80000000u : 0) | 0x7f800000u | (rng() % 2 ? 0x00400000u : 0) |
                                (mark & 0xffff) << 4 | 1);
}

// ---- the x87 control word: drawn precision (24, 53, 64 bits) and rounding mode, all exceptions masked ----
inline uint16_t GetCw()
{
    uint16_t cw;
    __asm fnstcw cw
    return cw;
}
inline void SetCw(uint16_t cw)
{
    __asm fldcw cw
}
inline uint16_t DrawCw(std::mt19937 &rng)
{
    static const uint16_t kPrecision[] = {0, 2, 3};
    return uint16_t(0x7f | kPrecision[rng() % 3] << 8 | (rng() % 4) << 10);
}

// ---- the pool: the image's allocator 0x1be3b0 hands out one arena of random bytes ----
alignas(16) inline uint8_t poolArena[0x1800];

inline void *__cdecl AllocateBlock(uint32_t bytes)
{
    Ev(0xc2000000);
    Ev(bytes);
    return poolArena;
}

// The extension base part's constructor (0xa3b7d0) throwing, for the factories' EH frames (the block goes back to the
// pool).
inline void *__fastcall ThrowingExtension(void *self, void *, uint32_t argument)
{
    Ev(0x3b7d1);
    Ev(Norm(P(self)));
    Ev(argument);
    throw 7;
}

struct PoolSpec {
    uint32_t allocate, release, create; // the image's PoolAllocate, PoolFree and Create
    uint32_t cells[4];                  // stride, block bytes, blocks list, free-list head
    uint32_t size;                      // the object size (one of the two strides drawn)
    const char *label;
};

// operation 0 PoolAllocate, 1 PoolFree, 2 Create; T supplies the static PoolAllocate / PoolFree / Create.
template <typename T> void TestPool(difftest::Context &ctx, unsigned operation, const PoolSpec &spec, void (*setUp)(uint32_t))
{
    using Allocate = void *(__cdecl *)(uint32_t);
    using Free = void(__cdecl *)(void *);
    using Create = cIGZUnknown *(__cdecl *)();
    const auto allocate = ctx.Original<Allocate>(spec.allocate);
    const auto release = ctx.Original<Free>(spec.release);
    const auto create = ctx.Original<Create>(spec.create);
    shape::StandIn heap(0x1be3b0, &RZMemory::Malloc, &AllocateBlock);
    svcfx::Globals globals;
    unsigned thrown = 0;
    for (uint32_t seed = 0; seed < 240; ++seed) {
        Blob outcomes[2];
        std::optional<shape::StandIn> failing;
        if (operation == 2 && seed % 4 == 3)
            failing.emplace(0xa3b7d0u, nGZSceneGraph::ExtensionBasePartConstructor(), &ThrowingExtension);
        for (unsigned side = 0; side < 2; ++side) {
            setUp(seed);
            svcfx::AddRange(poolArena, sizeof(poolArena), 0x0c000000);
            std::mt19937 rng(seed);
            for (auto &byte : poolArena) byte = static_cast<uint8_t>(rng());
            const uint32_t stride = seed % 2 ? spec.size : spec.size + 4;
            const uint32_t bytes = stride * (1 + seed % 7) + seed % 3;
            globals.SetWord(spec.cells[0], stride);
            globals.SetWord(spec.cells[1], bytes);
            globals.Set(spec.cells[2], seed % 2 ? poolArena + 0x1500 : nullptr);
            globals.Set(spec.cells[3], seed % 3 ? poolArena + 0x1100 : nullptr);
            PutP(poolArena + 0x1100, seed % 2 ? poolArena + 0x1200 : nullptr);
            ctx.Mark(side ? "replacement" : "image");
            void *result = nullptr;
            if (operation == 0) {
                result = side ? T::PoolAllocate(seed) : allocate(seed);
            } else if (operation == 1) {
                auto *const item = seed % 2 ? poolArena + 0x1400 : nullptr;
                if (side) T::PoolFree(item);
                else release(item);
            } else {
                bool threw = false;
                try {
                    result = side ? T::Create() : create();
                } catch (int) {
                    threw = true;
                    thrown += side == 0;
                }
                outcomes[side].push_back(threw);
            }
            outcomes[side].push_back(Norm(P(result)));
            outcomes[side].push_back(Norm(P(*GameAddress<void *>(spec.cells[2]))));
            outcomes[side].push_back(Norm(P(*GameAddress<void *>(spec.cells[3]))));
            // A created object's vtable words: ours are our compiler's tables, recorded as the image's of the same face.
            outfaces::MappedWords(outcomes[side], poolArena, sizeof(poolArena));
            outcomes[side].insert(outcomes[side].end(), svcfx::gEv.begin(), svcfx::gEv.end());
        }
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], spec.label, seed)) return;
    }
    if (operation == 2 && thrown < 40) ctx.Fail("%s: the constructor threw %u times (40 wanted)", spec.label, thrown);
}

// ---- the tests' view of an outlet's words ----
// The base's part as the tests write and read it (the classes are real C++ classes; the tests build their worlds word
// by word): the image's vtable and vbtable words, then the fields at the class's offsets.
struct OutletView {
    using Sample = nGZSceneDBAnim::cChannelUberOutlet::Sample;
    const void *primaryVtable;                   // +0x00
    const int32_t *vbtable;                      // +0x04
    uint32_t referenceCount;                     // +0x08
    const void *persistVtable;                   // +0x0c
    nGZSceneGraph::cIObjectGraphNode *owner;      // +0x10
    void *nextExtension;                         // +0x14
    uint32_t tag;                                // +0x18
    uint32_t nodeDepth;                          // +0x1c
    cRZString name;                              // +0x20
    void *binding;                               // +0x40
    nGZSceneGraph::cITransformNode *target;       // +0x44
    const float *firstWeights;                   // +0x48
    const float *secondWeights;                  // +0x4c
    std::vector<Sample> channels;                // +0x50
    std::array<float, 9> layerWeights;           // +0x5c
    std::array<float, 9> layerScales;            // +0x80
    float weight;                                // +0xa4
    float firstWeight;                           // +0xa8
    std::array<int32_t, 9> activeLayers;          // +0xac
    std::vector<Sample> additiveChannels;        // +0xd0
    uint8_t reverseComposition;                  // +0xdc
    uint8_t firstChannelSpecial;                 // +0xdd
    uint8_t flag;                                // +0xde
};
using nGZSceneDBAnim::cChannelUberOutlet;
static_assert(sizeof(OutletView) == 0xe0);
static_assert(offsetof(OutletView, tag) == offsetof(cChannelUberOutlet, tag) &&
              offsetof(OutletView, name) == offsetof(cChannelUberOutlet, name) &&
              offsetof(OutletView, binding) == offsetof(cChannelUberOutlet, binding) &&
              offsetof(OutletView, channels) == offsetof(cChannelUberOutlet, channels) &&
              offsetof(OutletView, layerWeights) == offsetof(cChannelUberOutlet, layerWeights) &&
              offsetof(OutletView, layerScales) == offsetof(cChannelUberOutlet, layerScales) &&
              offsetof(OutletView, weight) == offsetof(cChannelUberOutlet, weight) &&
              offsetof(OutletView, activeLayers) == offsetof(cChannelUberOutlet, activeLayers) &&
              offsetof(OutletView, additiveChannels) == offsetof(cChannelUberOutlet, additiveChannels) &&
              offsetof(OutletView, flag) == offsetof(cChannelUberOutlet, flag));

// A subclass's view (`Fields`, its own members after OutletView's) with the entry points TestLifetime calls: our
// compiler's constructor (`ctor`, thiscall with the most-derived flag), the destructor and deleting destructor adapters.
template <typename Fields, typename Class, typename Adapters, const uint8_t *ctor> struct LifetimeView : Fields {
    LifetimeView *Construct(uint32_t mostDerived)
    {
        using Fn = LifetimeView *(__thiscall *)(void *, uint32_t);
        return reinterpret_cast<Fn>(const_cast<uint8_t *>(ctor))(this, mostDerived);
    }
    void Destruct() { Adapters::Destruct(reinterpret_cast<Class *>(this), nullptr); }
    static void *__fastcall DeletingDestructor(void *self, void *, uint32_t flags)
    {
        return Adapters::DeletingDestructor(static_cast<Class *>(self), nullptr, flags);
    }
};

// ---- lifetime: the extension base part's constructor and destructor are stand-ins ----
inline void __fastcall DestructExtension(OutletView *self, void *)
{
    Ev(0x3b880);
    Ev(Norm(P(self)));
    Ev(self->referenceCount);
}

// The extension base part's constructor (0xa3b7d0, ret 4) as a subclass constructor reaches it: the state it is entered
// with (the vbtable pointers and the vtable words the subclass constructor stored first) is the evidence of those
// stores, which InstallFaces overwrites right after.
inline const uint8_t *watchedObject;
inline size_t watchedSize;

inline void *__fastcall ConstructExtension(void *self, void *, uint32_t argument)
{
    Ev(0x3b7d0);
    Ev(P(self) - P(watchedObject));
    Ev(argument);
    for (uint32_t offset = 0; offset < watchedSize; offset += 4)
        Ev(outfaces::VtWord(*reinterpret_cast<const uint32_t *>(watchedObject + offset)));
    return self;
}

struct LifetimeSpec {
    uint32_t construct, destruct, primaryVtable;
    uint32_t basePart, basePartTable, ownPart, ownPartTable; // the two subobject vbptrs and their tables
    uint32_t ownFace, extensionFace;                         // face vtable words cleared before a destructor
    uint32_t outletFace;                                     // the outlet face, the records' owner
    uint32_t poolHead;
    const char *label;
};

// operation 0 Construct, 1 Destruct, 2 the deleting destructor. `members(self, object, seed)` fills the subclass's own
// members after construction (before a destructor) and registers their storage. `settle(object)`, when given, runs
// after a destructor, before the object's words are compared (for the subclass's own released strings).
template <typename T, size_t Size, typename Members, typename Settle = std::nullptr_t>
void TestLifetime(difftest::Context &ctx, unsigned operation, const LifetimeSpec &spec, void (*setUp)(uint32_t),
                  int32_t *offsets, nGZSceneDBAnim::cChannelUber *channels, Members &&members, Settle settle = nullptr)
{
    using Construct = T *(__thiscall *)(void *, uint32_t);
    using Destruct = void(__thiscall *)(void *);
    using Delete = void *(__thiscall *)(void *, uint32_t);
    const auto construct = ctx.Original<Construct>(spec.construct);
    const auto destruct = ctx.Original<Destruct>(spec.destruct);
    Scope allocations;
    shape::StandIn extension(0xa3b880, const_cast<uint8_t *>(&OUTFACES_cExtension_Destructor), &DestructExtension);
    svcfx::Globals globals;
    watchedSize = Size;
    for (uint32_t seed = 0; seed < 240; ++seed) {
        Blob outcomes[2];
        std::optional<shape::StandIn> entry;
        if (operation == 0 && seed % 4 >= 2)
            entry.emplace(0xa3b7d0u, nGZSceneGraph::ExtensionBasePartConstructor(), &ConstructExtension);
        for (unsigned side = 0; side < 2; ++side) {
            setUp(seed);
            alignas(16) uint8_t object[Size];
            std::mt19937 rng(seed);
            for (auto &byte : object) byte = static_cast<uint8_t>(rng());
            auto *const self = reinterpret_cast<T *>(object);
            svcfx::AddRange(object, sizeof(object), 0x0d000000);
            PutP(object + 4, offsets);
            PutP(object + spec.basePart, GameAddress<void>(spec.basePartTable));
            PutP(object + spec.ownPart, GameAddress<void>(spec.ownPartTable));
            const uint32_t flags = rng() % 32;
            watchedObject = object;
            ctx.Mark(side ? "replacement" : "image");
            if (operation == 0) {
                const uint32_t isMostDerived = seed & 1 ? uint32_t(1 + rng() % 0xffff) : 0;
                auto *const result = side ? self->Construct(isMostDerived) : construct(self, isMostDerived);
                outcomes[side].push_back(Norm(P(result)));
                outfaces::MappedWords(outcomes[side], self, sizeof(object));
                outcomes[side].insert(outcomes[side].end(), svcfx::gEv.begin(), svcfx::gEv.end());
                destruct(self);
            } else {
                construct(self, 1);
                if (seed % 3 != 0) {
                    PutP(object + spec.ownFace, nullptr);
                    PutP(object + spec.extensionFace, nullptr);
                }
                self->referenceCount = 100;
                if (seed % 3 == 1) self->name.mString.assign(28, 'v');
                if (seed % 3 == 2) self->name.mString.assign(5, 'v');
                for (unsigned i = 0; i < seed % 4; ++i) {
                    channels[i].outlet_ = object + spec.outletFace;
                    channels[i + 6].outlet_ = object + spec.outletFace;
                    self->channels.push_back({&channels[i], 8 - i});
                    self->additiveChannels.push_back({&channels[i + 6], 8 - i});
                }
                const bool heapName = self->name.mString.capacity() > 15;
                const uint32_t releasedName = heapName ? P(self->name.mString.data()) & 0xffffff00u : 0;
                if (heapName)
                    svcfx::AddRange(self->name.mString.data(), self->name.mString.capacity() + 1, 0x0e000000);
                if (!self->channels.empty()) {
                    svcfx::AddRange(self->channels.data(), self->channels.capacity() * sizeof(self->channels[0]), 0x0b000000);
                    svcfx::AddRange(self->additiveChannels.data(),
                                    self->additiveChannels.capacity() * sizeof(self->additiveChannels[0]), 0x0c000000);
                }
                members(self, object, seed);
                globals.Set(spec.poolHead, seed % 2 ? poolArena : nullptr);
                void *result = nullptr;
                outcomes[side].push_back(Ended([&] {
                    if (operation == 1) {
                        if (side) self->Destruct();
                        else destruct(self);
                    } else {
                        void *table[1] = {side ? Addr(&T::DeletingDestructor) : *GameAddress<void *>(spec.primaryVtable)};
                        PutP(self, table);
                        const auto entry = reinterpret_cast<Delete>(table[0]);
                        result = entry(self, flags);
                    }
                }));
                outcomes[side].push_back(Norm(P(result)));
                auto *const head = *GameAddress<void *>(spec.poolHead);
                outcomes[side].push_back(head == object);
                // See the base destructor's final byte store at 0xa26efa.
                if (heapName) {
                    uint32_t oldWord;
                    std::memcpy(&oldWord, object + 0x24, 4);
                    if ((oldWord & 0xffffff00u) == releasedName) Put(object + 0x24, oldWord & 255u);
                }
                if constexpr (!std::is_same_v<Settle, std::nullptr_t>) settle(object);
                outfaces::MappedWords(outcomes[side], self, sizeof(object));
                outcomes[side].insert(outcomes[side].end(), svcfx::gEv.begin(), svcfx::gEv.end());
                EndSide(outcomes[side]);
            }
        }
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], spec.label, seed)) return;
    }
}

// ---- GetTypeInfo: the cRZString AddRef 0x18e960 is a stand-in that logs the record as it is when called ----
inline cPersistTypeInfo typeInfo;

inline uint32_t __fastcall CountTypeName(cRZString *name, void *)
{
    Ev(0x18000000u);
    Ev(Norm(P(typeInfo.mName)));
    Ev(typeInfo.mTypeId);
    Ev(typeInfo.mVersion);
    return ++name->mRefCount;
}

// `persist` is the object's persist face (+0xc), `table` the image's persist vtable, `ours` our GetTypeInfo.
inline void TestTypeInfo(difftest::Context &ctx, void *persist, uint32_t table, void *ours, void (*setUp)(uint32_t),
                         const char *label, void *const *ownTable = nullptr)
{
    Scope allocations;
    shape::StandIn count(0x18e960, shape::OurVirtualBody<cRZString>(&cRZString::AddRef), &CountTypeName);
    void *slots[7];
    for (uint32_t seed = 0; seed < 240; ++seed) {
        Blob outcomes[2];
        for (unsigned side = 0; side < 2; ++side) {
            setUp(seed);
            gFailAt = seed % 3;
            // ownTable (a slots test): our side calls through our compiler's whole persist table instead.
            std::copy_n(side && ownTable ? ownTable : GameAddress<void *>(table), 7, slots);
            if (side && !ownTable) slots[4] = ours;
            PutP(persist, slots);
            typeInfo = {nullptr, seed * 0x1293ba1u, 0x87654321u};
            svcfx::AddRange(&typeInfo, sizeof(typeInfo), 0x0e000000);
            cPersistTypeInfo *result = nullptr;
            outcomes[side].push_back(Ended([&] { result = RawSlot<4, cPersistTypeInfo *>(persist, &typeInfo); }));
            outcomes[side].push_back(Norm(P(result)));
            outcomes[side].push_back(Norm(P(typeInfo.mName)));
            outcomes[side].push_back(typeInfo.mTypeId);
            outcomes[side].push_back(typeInfo.mVersion);
            if (typeInfo.mName) {
                const auto *name = reinterpret_cast<const cRZString *>(typeInfo.mName);
                outcomes[side].push_back(P(name->mVTable));
                outcomes[side].push_back(name->mRefCount);
                outcomes[side].push_back(static_cast<uint32_t>(name->mString.size()));
                outcomes[side].push_back(static_cast<uint32_t>(name->mString.capacity()));
                for (unsigned char ch : name->mString) outcomes[side].push_back(ch);
            }
            outcomes[side].insert(outcomes[side].end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(outcomes[side]);
        }
        if (!svcfx::Same(ctx, outcomes[0], outcomes[1], label, seed)) return;
    }
}

// The extension adapters' IsKindOf 0xa3c130 as the base IsKindOf reaches it.
inline bool __fastcall RecordKind(void *face, void *, uint32_t iid)
{
    Ev(0x3c130);
    Ev(P(face));
    Ev(iid);
    return (iid & 2) != 0;
}

} // namespace outfx
