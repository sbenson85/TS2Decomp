#pragma once
// The world of the nTSCASCore::cTSSimOutfitData tests (tests/cas_sim_outfit_data_*.cpp): an outfit whose members are real
// (maps, vectors, strings of our toolchain, the game's layout) under a copy of the game's 116-slot vtable, in which a test
// replaces the slots the function under test calls by recorders. A slot left alone runs the game's own body, on both sides.
//
// Each case is built twice from one seed, for the original and for ours (our member, called with the original's
// signature). The log (svcfx's) holds every recorded call with its arguments by kind, the result, the heap blocks the call
// left behind and, at the end, every member of the outfit; the two logs must be equal.
#include "difftest.h"
#include "free_recorder.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "cas/cTSSimOutfitData.h"
#include "cas/cTSSkinFilters.h"
#include "sg/cGeometryNode.h"
#include "sg/cShapeRefNode.h"
#include "sg/cSkinExtension.h"

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace outfitfx {

using Key = cGZPersistResourceKey;
using Obj = nTSCASCore::cTSSimOutfitData;
using nTSCASCore::OutfitPartKeyMap;
using nTSCASCore::OutfitPartMapKey;
using nTSCASCore::ResourceKeyVector;
using Rng = std::mt19937;
using svcfx::Ev;
using svcfx::F;

constexpr unsigned kOutfitSlots = 116;

// Our outfit's three vtables, and the body of one of our members, virtual or not, to be called with the original's signature.
inline const shape::OurTables<3> &OurFaces()
{
    static constexpr uint32_t kFaces[] = {0, 4, 8};
    return shape::Ours<Obj>(kFaces);
}
template <class M> void *Body(M member)
{
    uint32_t offset;
    void *const code = shape::MemberCodeWord(member);
    return shape::VcallThunkOffset(code, &offset) ? OurFaces().face[0][offset / 4] : code;
}

inline void LogKey(const Key *key)
{
    if (!key) return Ev(0xdead);
    for (uint32_t word : {key->type, key->group, key->instance, key->resource}) Ev(word);
}
inline void LogKeys(const ResourceKeyVector &keys)
{
    Ev(uint32_t(keys.size()));
    for (const Key &key : keys) LogKey(&key);
}
inline void LogText(const char *text)
{
    if (!text) return Ev(0xffffffff);
    Ev(uint32_t(std::strlen(text)));
    for (; *text; ++text) Ev(uint8_t(*text));
}
inline uint32_t Bits(float value) { return std::bit_cast<uint32_t>(value); }
inline uint32_t Word(const void *p) { return svcfx::P(p); }
template <class T> T *Pointer(uint32_t word) { return reinterpret_cast<T *>(uintptr_t(word)); }

// A small set of keys, so that equal ones and the zero key (0) come up.
inline Key SomeKey(uint32_t index)
{
    if (index == 0) return Key{};
    return Key{0x1000 + index, 0x2000 + index % 3, 0x3000 + index, 0x4000 + index % 2};
}
inline Key RandomKey(Rng &rng) { return SomeKey(rng() % 8); }
inline ResourceKeyVector RandomKeys(Rng &rng, uint32_t limit)
{
    ResourceKeyVector keys;
    for (uint32_t n = rng() % (limit + 1); n != 0; --n) keys.push_back(SomeKey(1 + rng() % 7));
    return keys;
}
inline std::string RandomText(Rng &rng)
{
    static const char *const kTexts[] = {"", "a", "fifteen-letters", "sixteen-letters!", "a text that needs a block of its own"};
    return kTexts[rng() % 5];
}

// ---- fakes the tests share ----

// What the fakes draw their answers from; seeded alike for both sides.
inline Rng gRng;
inline bool OneIn(uint32_t n) { return gRng() % n == 0; }
// A bool answer the way the game's callees give it: al, the rest of eax left over.
inline uint32_t Al(bool value) { return (gRng() & 0xffffff00) | uint32_t(value); }

// Slots whose calls are not logged: how often, and in which order, the code under test asks for something that does not change
// is its own affair. Answer: a slot without arguments. AnswerKey: a key by value (a hidden out pointer, also the result).
template <unsigned Slot> uint32_t __fastcall QuietAnswer(svcfx::Obj *self, void *) { return self->ret[Slot]; }
template <unsigned Slot> void Answer(unsigned fake, uint32_t value)
{
    F(fake).ret[Slot] = value;
    F(fake).table[Slot] = reinterpret_cast<void *>(&QuietAnswer<Slot>);
}
template <unsigned Slot> void Answer(unsigned fake, const void *value) { Answer<Slot>(fake, svcfx::P(value)); }
inline Key gAnswerKeys[svcfx::kFakes];
inline Key *__fastcall QuietKey(svcfx::Obj *self, void *, Key *out) { return *out = gAnswerKeys[self->id - 200], out; }
template <unsigned Slot> void AnswerKey(unsigned fake, const Key &key)
{
    gAnswerKeys[fake] = key;
    F(fake).table[Slot] = reinterpret_cast<void *>(&QuietKey);
}

inline void Give(uint32_t out, void *object) { *Pointer<void *>(out) = object; }
// A fake handed out counted.
inline uint32_t GiveFake(uint32_t out, unsigned fake) { return ++F(fake).refs, Give(out, &F(fake)), 1; }

// How often the code under test counts an object up and down while it holds it is its own affair: these fakes' AddRef and
// Release are not logged, only what is left of them at the end (LogRefs).
inline uint32_t __fastcall QuietAddRef(svcfx::Obj *self, void *) { return uint32_t(++self->refs); }
inline uint32_t __fastcall QuietRelease(svcfx::Obj *self, void *) { return uint32_t(--self->refs); }
inline void QuietRefs(unsigned first = 0, unsigned count = svcfx::kFakes)
{
    for (unsigned i = first; i < first + count; ++i) {
        F(i).table[1] = reinterpret_cast<void *>(&QuietAddRef);
        F(i).table[2] = reinterpret_cast<void *>(&QuietRelease);
    }
}
inline void LogRefs(unsigned first = 0, unsigned count = svcfx::kFakes)
{
    for (unsigned i = first; i < first + count; ++i) Ev(uint32_t(F(i).refs));
}

// A shape node: cIShapeRefNode's slots end past the svcfx fakes'.
struct ShapeNode {
    const void *const *face = vtable;
    const void *vtable[100] = {};
    int32_t refs = 1000;
    std::vector<nGZSceneGraph::cIShape *> shapes;
    bool hasShape[svcfx::kFakes] = {};

    ShapeNode()
    {
        vtable[1] = reinterpret_cast<const void *>(&AddRef);
        vtable[2] = reinterpret_cast<const void *>(&Release);
        vtable[92] = vtable[93] = reinterpret_cast<const void *>(&GetShapes);
        vtable[94] = reinterpret_cast<const void *>(&AddShape);
        vtable[95] = reinterpret_cast<const void *>(&RemoveShape);
        vtable[98] = reinterpret_cast<const void *>(&ShapeCount);
        vtable[99] = reinterpret_cast<const void *>(&HasShape);
    }
    ShapeNode(const ShapeNode &) = delete;
    ShapeNode &operator=(const ShapeNode &) = delete;
    nGZSceneGraph::cIShapeRefNode *Get() { return reinterpret_cast<nGZSceneGraph::cIShapeRefNode *>(this); }
    void Fill(unsigned firstFake, uint32_t count)
    {
        shapes.clear();
        for (uint32_t i = 0; i < count; ++i) shapes.push_back(reinterpret_cast<nGZSceneGraph::cIShape *>(&F(firstFake + i)));
    }

    static uint32_t __fastcall AddRef(ShapeNode *self, void *) { return uint32_t(++self->refs); }
    static uint32_t __fastcall Release(ShapeNode *self, void *) { return uint32_t(--self->refs); }
    static void *__fastcall GetShapes(ShapeNode *self, void *, nGZSceneGraph::cShapeRange *out)
    {
        Ev(0x5a93);
        const auto first = self->shapes.data();
        *out = {first, first, first + self->shapes.size()};
        return out;
    }
    static void __fastcall AddShape(ShapeNode *, void *, void *shape) { Ev(0x5a94), Ev(svcfx::Norm(Word(shape))); }
    static void __fastcall RemoveShape(ShapeNode *self, void *, nGZSceneGraph::cIShape *shape)
    {
        Ev(0x5a95), Ev(svcfx::Norm(Word(shape)));
        std::erase(self->shapes, shape);
    }
    static uint32_t __fastcall ShapeCount(ShapeNode *self, void *) { return Ev(0x5a98), uint32_t(self->shapes.size()); }
    static uint32_t __fastcall HasShape(ShapeNode *self, void *, void *shape)
    {
        const uint32_t record = svcfx::Norm(Word(shape));
        Ev(0x5a99), Ev(record);
        return self->hasShape[record - 200];
    }
};

// Makes the fake `mesh` answer GetSubsetNames with `names`, through three iterator fakes from `iterators` (which the meshes
// may share: a walk is over before the next begins).
struct Subsets {
    std::vector<const char *> names;
    unsigned iterators = 0;
};
inline Subsets gSubsets[svcfx::kFakes];     // by the mesh's fake
inline const Subsets *gWalked;              // the mesh the iterators are on
inline void SetSubsets(unsigned mesh, unsigned iterators, std::vector<const char *> names)
{
    gSubsets[mesh] = {std::move(names), iterators};
    F(mesh).Set(42, "x", 0, [](svcfx::Obj *self, uint32_t *args) -> uint32_t {
        gWalked = &gSubsets[self->id - 200];
        const unsigned at = gWalked->iterators;
        F(at).value[0] = F(at + 1).value[0] = 0;
        F(at + 2).value[0] = uint32_t(gWalked->names.size());
        auto &range = *Pointer<nGZSceneGraph::cGeometrySubsetRange>(args[0]);
        cIGZUnknown **const cells[] = {&range.mCursor, &range.mBegin, &range.mEnd};
        for (unsigned i = 0; i < 3; ++i) ++F(at + i).refs, *cells[i] = reinterpret_cast<cIGZUnknown *>(&F(at + i));
        return args[0];
    });
    F(iterators).Set(4, "p", 0, [](svcfx::Obj *self, uint32_t *args) -> uint32_t {
        return Al(self->value[0] == Pointer<svcfx::Obj>(args[0])->value[0]);
    });
    F(iterators).Set(5, "", 0, [](svcfx::Obj *self, uint32_t *) -> uint32_t {
        return svcfx::P(gWalked->names.at(self->value[0]));
    });
    F(iterators).Set(6, "", 0, [](svcfx::Obj *self, uint32_t *) -> uint32_t { return ++self->value[0], 0; });
}

// What a skin filter asks for, and that its maker holds it once. `face`: the interface the catalog gets.
inline void LogCriteria(const nTSCASCore::cTSCommonSkinFilterBase &filter)
{
    for (uint32_t word : {filter.mCriteria, filter.mSpecies, filter.mAges, filter.mGenders, filter.mParts, filter.mRequiredFlags,
                          filter.mExcludedFlags})
        Ev(word);
    LogKey(&filter.mFamily);
}
inline void LogSkinFilter(uint32_t face)
{
    auto *const predicate = Pointer<nTSCASCore::cITSSkinFilter>(face);
    const auto *const filter = static_cast<nTSCASCore::cTSSkinFilter *>(predicate);
    LogCriteria(*filter);
    Ev(filter->mCategory);
    LogKey(&filter->mSkinTone);
    LogKey(&filter->mHairTone);
    Ev(predicate->AddRef());
    Ev(predicate->Release());
}

// Skin extensions are our real ones: their interface has a virtual base, so a fake could not stand for one.
inline std::vector<cRZAutoRefCount<nGZSceneGraph::cISkinExtension>> gSkins; // the node's skins, in the order of its list
inline uint32_t SkinIndex(const nGZSceneGraph::cISkinExtension *skin)
{
    for (uint32_t i = 0; i < gSkins.size(); ++i)
        if (gSkins[i].Get() == skin) return i;
    return skin ? 0xbad : 0xffffffff;
}
inline void MakeSkins(uint32_t count)
{
    const difftest::NotCounted bookkeeping;
    gSkins.clear();
    for (uint32_t i = 0; i < count; ++i)
        gSkins.emplace_back(static_cast<nGZSceneGraph::cISkinExtension *>(new nGZSceneGraph::cSkinExtension));
}
// Every skin holds the next: the first has to go last.
inline void DropSkins()
{
    for (auto &skin : gSkins) skin->SetNext(nullptr);
    for (auto &skin : gSkins) Ev(skin->AddRef()), skin->Release();
    gSkins.clear();
}

struct Outfit;
using Handler = uint32_t (*)(Outfit &self, const uint32_t *args);

struct Outfit {
    alignas(8) uint8_t bytes[sizeof(Obj)];
    uint8_t canary[32];
    uint32_t id;
    const void *vtable[kOutfitSlots];
    const char *kinds[kOutfitSlots] = {};
    uint32_t ret[kOutfitSlots] = {};
    Handler handler[kOutfitSlots] = {};

    Outfit(uint32_t newId, Rng &rng);
    ~Outfit();
    Outfit(const Outfit &) = delete;
    Outfit &operator=(const Outfit &) = delete;

    Obj &operator*() { return *reinterpret_cast<Obj *>(bytes); }
    Obj *operator->() { return reinterpret_cast<Obj *>(bytes); }

    // Records `slot` from now on. One letter for each argument: 'd' data, 'b' a bool (its byte), 'k' a key (by value), 'v' a
    // list of keys (by value), 'o' an outfit, 'p' a pointer (a svcfx fake, the stack...), 'x' logged by
    // the handler instead.
    void Record(unsigned slot, const char *argKinds, uint32_t result = 0, Handler fn = nullptr);
    void Record(unsigned slot, const char *argKinds, const void *result) { Record(slot, argKinds, Word(result)); }

    void Capture();
};

inline std::vector<Outfit *> gOutfits;
inline uint32_t OutfitId(uint32_t word)
{
    for (Outfit *outfit : gOutfits)
        if (Word(outfit->bytes) == word) return 0x0f170000 + outfit->id;
    return word ? 0xbadbad : 0;
}

namespace detail {
inline uint32_t Dispatch(Outfit &self, unsigned slot, const uint32_t *args)
{
    Ev(0x5107);
    Ev(self.id);
    Ev(slot);
    for (const char *kind = self.kinds[slot]; *kind; ++kind, ++args) {
        switch (*kind) {
        case 'd': Ev(*args); break;
        case 'b': Ev(*args & 0xff); break;
        case 'k': LogKey(Pointer<const Key>(*args)); break;
        case 'v': LogKeys(*Pointer<const ResourceKeyVector>(*args)); break;
        case 'o': Ev(OutfitId(*args)); break;
        case 'x': break;
        default: Ev(svcfx::Norm(*args)); break;
        }
    }
    return self.handler[slot] ? self.handler[slot](self, args - std::strlen(self.kinds[slot])) : self.ret[slot];
}
template <size_t> using ArgWord = uint32_t;
template <unsigned Slot, class Seq> struct Recorder;
template <unsigned Slot, size_t... I> struct Recorder<Slot, std::index_sequence<I...>> {
    static uint32_t __fastcall Call(Outfit *self, void *, ArgWord<I>... a)
    {
        const uint32_t args[] = {a..., 0u};
        return Dispatch(*self, Slot, args);
    }
};
template <unsigned Slot> const void *RecorderFor(size_t count)
{
    switch (count) {
    case 0: return reinterpret_cast<const void *>(&Recorder<Slot, std::make_index_sequence<0>>::Call);
    case 1: return reinterpret_cast<const void *>(&Recorder<Slot, std::make_index_sequence<1>>::Call);
    case 2: return reinterpret_cast<const void *>(&Recorder<Slot, std::make_index_sequence<2>>::Call);
    case 3: return reinterpret_cast<const void *>(&Recorder<Slot, std::make_index_sequence<3>>::Call);
    case 4: return reinterpret_cast<const void *>(&Recorder<Slot, std::make_index_sequence<4>>::Call);
    case 5: return reinterpret_cast<const void *>(&Recorder<Slot, std::make_index_sequence<5>>::Call);
    case 6: return reinterpret_cast<const void *>(&Recorder<Slot, std::make_index_sequence<6>>::Call);
    case 7: return reinterpret_cast<const void *>(&Recorder<Slot, std::make_index_sequence<7>>::Call);
    default: std::abort();
    }
}
template <size_t... S> constexpr auto MakeRecorders(std::index_sequence<S...>)
{
    return std::array<const void *(*)(size_t), sizeof...(S)>{&RecorderFor<unsigned(S)>...};
}
inline constexpr auto kRecorders = MakeRecorders(std::make_index_sequence<kOutfitSlots>());
} // namespace detail

inline Outfit::Outfit(uint32_t newId, Rng &rng) : id(newId)
{
    const difftest::NotCounted bookkeeping;
    for (uint8_t &byte : bytes) byte = uint8_t(rng());
    std::memset(canary, 0xa5, sizeof(canary));
    std::memcpy(vtable, GameAddress<const void>(Obj::kVTable), sizeof(vtable));
    const void *const faces[] = {vtable, GameAddress<const void>(Obj::kBinableVTable), GameAddress<const void>(Obj::kSelfDescribingVTable)};
    std::memcpy(bytes, faces, sizeof(faces));

    Obj &o = **this;
    ::new (&o.mMannequinTextures) decltype(o.mMannequinTextures);
    ::new (&o.mVariantCache) decltype(o.mVariantCache);
    ::new (&o.mCoatLayers) decltype(o.mCoatLayers);
    ::new (&o.mPsdNames) nTSCASCore::OutfitNameVector;
    ::new (&o.mPbdNames) nTSCASCore::OutfitNameVector;
    ::new (&o.mPaccNames) nTSCASCore::OutfitNameVector;
    ::new (&o.mCoatShapeMod) nTSCASCore::CoatShapeMod;
    ::new (&o.mPartKeys) OutfitPartKeyMap;
    ::new (&o.mOverridePartKeys) OutfitPartKeyMap;
    ::new (&o.mKeptSkins) nTSCASCore::KeptSkinMap;
    ::new (&o.mKeptSkinsModel) cRZAutoRefCount<cIGZUnknown>;
    o.mKey = RandomKey(rng);
    o.mSkeletonKey = RandomKey(rng);
    o.mSkinTone = RandomKey(rng);
    o.mHairTone = RandomKey(rng);
    o.mEyeColor = RandomKey(rng);
    o.mAltEyeColor = RandomKey(rng);
    for (Key &option : o.mPetBodyOptions) option = RandomKey(rng);
    o.mCreator = rng() % 2 ? Key{} : RandomKey(rng);
    o.mProductUnresolved = rng() % 2 != 0;
    o.mKeepSkins = bytes[offsetof(Obj, mKeepSkins)] % 4 != 0;
    o.mWearOverrides = rng() % 2 != 0;
    o.mSpecies = std::array<uint32_t, 5>{0, 1, 2, 4, 8}[rng() % 5];
    o.mAges = 1u << rng() % 7;
    o.mGenders = 1 + rng() % 3;
    gOutfits.push_back(this);
}

inline Outfit::~Outfit()
{
    const difftest::NotCounted bookkeeping;
    std::erase(gOutfits, this);
    Obj &o = **this;
    std::destroy_at(&o.mKeptSkins);
    std::destroy_at(&o.mKeptSkinsModel);
    std::destroy_at(&o.mOverridePartKeys);
    std::destroy_at(&o.mPartKeys);
    std::destroy_at(&o.mCoatShapeMod);
    std::destroy_at(&o.mPaccNames);
    std::destroy_at(&o.mPbdNames);
    std::destroy_at(&o.mPsdNames);
    std::destroy_at(&o.mCoatLayers);
    std::destroy_at(&o.mVariantCache);
    std::destroy_at(&o.mMannequinTextures);
}

inline void Outfit::Record(unsigned slot, const char *argKinds, uint32_t result, Handler fn)
{
    kinds[slot] = argKinds;
    ret[slot] = result;
    handler[slot] = fn;
    vtable[slot] = detail::kRecorders[slot](std::strlen(argKinds));
}

inline void LogPartKeys(const OutfitPartKeyMap &map)
{
    Ev(uint32_t(map.size()));
    for (const auto &[mapKey, keys] : map) {
        Ev(mapKey);
        LogKeys(keys);
    }
}

// The kept skins. A skin's time is the C runtime's clock(), the image's own (0x1ba00b) or ours: the original's is a stand-in's
// answer, ours is checked to lie between the clock before and after the call.
constexpr uint32_t kImageClock = 0x1234567;
inline uint32_t __cdecl StandClock() { return kImageClock; }
inline void LogKeptSkins(const nTSCASCore::KeptSkinMap &skins, bool original, uint32_t before, uint32_t after)
{
    for (const auto &[key, kept] : skins) {
        for (uint32_t word : {key.type, key.group, key.instance, key.resource}) Ev(word);
        Ev(svcfx::Norm(Word(kept.mModel)));
        Ev(SkinIndex(kept.mSkin.Get()));
        const bool now = original ? kept.mTakenOffAt == kImageClock : kept.mTakenOffAt >= before && kept.mTakenOffAt <= after;
        Ev(now ? 0x0c10c4 : kept.mTakenOffAt);
        Ev(uint32_t(kept.mExtensions.size()));
        for (const auto &entry : kept.mExtensions) Ev(svcfx::Norm(Word(entry.mOwner))), Ev(svcfx::Norm(Word(entry.mExtension.Get())));
    }
}

// Records the slots that add keys to lists: a plain list for each category and part, where the game's (0xb92f70) puts the
// new key by the catalog's word on it, without asking.
inline void RecordLists(Outfit &outfit)
{
    static const auto add = [](OutfitPartKeyMap &lists, const uint32_t *args, const ResourceKeyVector &keys) {
        for (uint32_t category = 1; category <= 0x1000; category <<= 1) {
            for (uint32_t part = 1; part <= 0x2000; part <<= 1) {
                if (!(args[0] & part) || !(args[1] & category)) continue;
                ResourceKeyVector &list = lists[OutfitPartMapKey(part, category)];
                list.insert(list.end(), keys.begin(), keys.end());
            }
        }
    };
    outfit.Record(70, "ddk", 0, [](Outfit &self, const uint32_t *args) -> uint32_t { // AddPartKey
        return add(self->mPartKeys, args, {*Pointer<const Key>(args[2])}), 0;
    });
    outfit.Record(71, "ddk", 0, [](Outfit &self, const uint32_t *args) -> uint32_t { // AddOverridePartKey
        return add(self->mOverridePartKeys, args, {*Pointer<const Key>(args[2])}), 0;
    });
    outfit.Record(72, "ddx", 0, [](Outfit &self, const uint32_t *args) -> uint32_t { // AddPartKeys
        if (!args[2]) return Ev(0xdead), 0;
        const ResourceKeyVector keys = *Pointer<const ResourceKeyVector>(args[2]);
        return LogKeys(keys), add(self->mPartKeys, args, keys), 0;
    });
}

// Every member; the plain ones by their bytes.
inline void LogMembers(Obj &o)
{
    const auto words = [&o](size_t from, size_t to) {
        for (; from < to; from += 4) Ev(shape::Word(&o, uint32_t(from)));
    };
    for (const auto &[kind, texture] : o.mMannequinTextures) Ev(kind), LogText(texture.ToChar());
    for (const auto &[kind, variant] : o.mVariantCache) Ev(uint32_t(kind)), Ev(variant);
    words(offsetof(Obj, mRefCount), offsetof(Obj, mCoatLayers));
    for (const auto &layer : o.mCoatLayers) LogText(layer.mTexture.ToChar()), LogText(layer.mMask.ToChar()), Ev(layer.mMaskAmount);
    for (const auto *names : {&o.mPsdNames, &o.mPbdNames, &o.mPaccNames}) {
        Ev(uint32_t(names->size()));
        for (const cRZString &name : *names) LogText(name.ToChar());
    }
    LogText(o.mCoatShapeMod.mName.ToChar());
    Ev(o.mCoatShapeMod.mName.mRefCount);
    Ev(Bits(o.mCoatShapeMod.mAmount));
    LogPartKeys(o.mPartKeys);
    LogPartKeys(o.mOverridePartKeys);
    Ev(svcfx::Norm(Word(o.mKeptSkinsModel.Get())));
    Ev(uint32_t(o.mKeptSkins.size())); // the entries: the tests of the functions that change them
    words(offsetof(Obj, mActiveCategory), sizeof(Obj));
}

inline void Outfit::Capture()
{
    Ev(0xca97);
    Ev(shape::Word(bytes, 0) == Word(vtable));
    for (uint32_t face : {4u, 8u}) Ev(shape::Word(bytes, face));
    LogMembers(**this);
    for (uint8_t byte : canary)
        if (byte != 0xa5) Ev(0xbad);
}

// Runs `act(rng, call)` for each seed and side: it builds its world from `rng`, calls `call` and logs what matters besides
// the calls. `call(args...)` is the original or our member and logs the heap blocks it left behind.
template <class Fn> struct Call;
template <class R, class... Args> struct Call<R(__thiscall *)(void *, Args...)> {
    using Fn = R(__thiscall *)(void *, Args...);
    Fn fn;
    bool original;
    R operator()(Outfit &outfit, Args... args) const
    {
        difftest::AllocationCounter counter;
        if constexpr (std::is_void_v<R>) {
            fn(outfit.bytes, args...);
            counter.Stop();
            Ev(uint32_t(counter.Blocks()));
        } else {
            const R result = fn(outfit.bytes, args...);
            counter.Stop();
            Ev(uint32_t(counter.Blocks()));
            return result;
        }
    }
};

template <class Fn, class Adapter, class Act>
void Check(difftest::Context &ctx, const char *name, uint32_t rva, Adapter ours, uint32_t trials, Act act)
{
    svcfx::AllocatorScope allocator; // the lists' (ResourceKeyVector's) blocks
    for (uint32_t seed = 0; seed < trials && ctx.failures.size() < 5; ++seed) {
        svcfx::Blob logs[2];
        for (int side = 0; side < 2; ++side) {
            svcfx::ResetAll();
            Rng rng(seed * 7919 + rva);
            act(rng, Call<Fn>{side == 0 ? ctx.Original<Fn>(rva) : reinterpret_cast<Fn>(ours), side == 0});
            logs[side] = svcfx::gEv;
        }
        svcfx::Same(ctx, logs[0], logs[1], name, seed);
    }
}

// The same for a function that takes no outfit: `act(rng, fn, original)` calls `fn`, the original or ours.
template <class Fn, class Act>
void CheckFunction(difftest::Context &ctx, const char *name, uint32_t rva, Fn ours, uint32_t trials, Act act)
{
    svcfx::AllocatorScope allocator;
    for (uint32_t seed = 0; seed < trials && ctx.failures.size() < 5; ++seed) {
        svcfx::Blob logs[2];
        for (int side = 0; side < 2; ++side) {
            svcfx::ResetAll();
            Rng rng(seed * 7919 + rva);
            act(rng, side == 0 ? ctx.Original<Fn>(rva) : ours, side == 0);
            logs[side] = svcfx::gEv;
        }
        svcfx::Same(ctx, logs[0], logs[1], name, seed);
    }
}

} // namespace outfitfx
