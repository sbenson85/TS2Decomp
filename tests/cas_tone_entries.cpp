// Differential tests for nTSCASCore::cTSSkinToneEntry and nTSCASCore::cTSHairToneEntry
// (4-face MI standalone-shape subclasses of nTSCASCore::cTSSkinBase).
//
// Coverage summary:
//   - REGISTER_VT_PAIRS for all 8 faces:
//       cTSSkinToneEntry: 0xe8a074/+0, 0xe8a0f8/+4, 0xe8a10c/+8, 0xe8a124/+0x78
//       cTSHairToneEntry: 0xe8a140/+0, 0xe8a1c4/+4, 0xe8a1d8/+8, 0xe8a1f0/+0x78
//   - cTSSkinToneEntry: ctor (0xb72790, narrowing skips unwritten 3B padding at +0x19..+0x1b in cTSSkinBase),
//     dtor (0xb72db0), deleting dtor slot 30 (0xb73170), adapters with trap vtables, all 4 faces & all vtable slots
//     (including QI 0xb7bd70 + adjustor thunks 0xb7bda1/0xb7bda9/0xb7bdb1, +0x78 slots GetSkinEntryBase/GetFamily/
//     GetPreview), folded SetPreview (0xb81bc0), WriteToPropertySet (0xb798f0), ReadFromPropertySet (0xb80f60),
//     CopyFrom (0xb767e0).
//   - cTSHairToneEntry: ctor (0xb71db0, narrowing skips unwritten 3B padding at +0x19..+0x1b in cTSSkinBase),
//     dtor (0xb72900), deleting dtor slot 30 (0xb72f80), adapters with trap vtables, all 4 faces & all vtable slots
//     (including QI 0xb7b9a0 + adjustor thunks 0xb7b9d1/0xb7b9d9/0xb7b9e1, +0x78 slots GetSkinEntryBase/GetFamily/
//     folded GetProxy 0x18ea60 / folded GetPreview 0x5623e0), SetPreview (0xb81b80) & folded SetProxy (0xb81c80),
//     WriteToPropertySet (0xb77070), ReadFromPropertySet (0xb7e600), CopyFrom (0xb75df0).

#include "cas/cTSHairToneEntry.h"
#include "cas/cTSSkinToneEntry.h"
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "gz/cGZAny.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZString.h"
#include "rz/ServiceGetters.h"
#include "rz/cRZString.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace {

using difftest::AllocationCounter;
using difftest::FreeRecorder;
using nTSCASCore::cITSHairToneEntry;
using nTSCASCore::cITSSkinEntryBase;
using nTSCASCore::cITSSkinToneEntry;
using nTSCASCore::cTSHairToneEntry;
using nTSCASCore::cTSHairToneEntryAdapters;
using nTSCASCore::cTSSkinBase;
using nTSCASCore::cTSSkinToneEntry;
using nTSCASCore::cTSSkinToneEntryAdapters;

template <size_t FaceOffset> const void *SkinToneOwnVTable()
{
    static const cTSSkinToneEntry probe;
    const void *vt = nullptr;
    std::memcpy(&vt, reinterpret_cast<const uint8_t *>(&probe) + FaceOffset, sizeof(vt));
    return vt;
}

template <size_t FaceOffset> const void *HairToneOwnVTable()
{
    static const cTSHairToneEntry probe;
    const void *vt = nullptr;
    std::memcpy(&vt, reinterpret_cast<const uint8_t *>(&probe) + FaceOffset, sizeof(vt));
    return vt;
}

const vtpair::Entry kToneEntryVtPairs[] = {
    {"cTSSkinToneEntry", cTSSkinToneEntry::kPrimaryVTable, &SkinToneOwnVTable<0>},
    {"cTSSkinToneEntry+4", cTSSkinToneEntry::kBinableVTable, &SkinToneOwnVTable<4>},
    {"cTSSkinToneEntry+8", cTSSkinToneEntry::kSelfDescribingVTable, &SkinToneOwnVTable<8>},
    {"cTSSkinToneEntry+120", cTSSkinToneEntry::kSkinToneVTable, &SkinToneOwnVTable<0x78>},
    {"cTSHairToneEntry", cTSHairToneEntry::kPrimaryVTable, &HairToneOwnVTable<0>},
    {"cTSHairToneEntry+4", cTSHairToneEntry::kBinableVTable, &HairToneOwnVTable<4>},
    {"cTSHairToneEntry+8", cTSHairToneEntry::kSelfDescribingVTable, &HairToneOwnVTable<8>},
    {"cTSHairToneEntry+120", cTSHairToneEntry::kHairToneVTable, &HairToneOwnVTable<0x78>},
};
REGISTER_VT_PAIRS(kToneEntryVtPairs);

constexpr uint32_t kFaceOffsets[4] = {0, 4, 8, 0x78};

cGZPersistResourceKey MakeKey(uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    return cGZPersistResourceKey{a, b, c, d};
}

bool SameKey(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b)
{
    return std::memcmp(&a, &b, sizeof(cGZPersistResourceKey)) == 0;
}

uint32_t FloatBits(float f)
{
    uint32_t b = 0;
    std::memcpy(&b, &f, sizeof(b));
    return b;
}

template <class Fn> Fn OrigFn(uint32_t rva) { return reinterpret_cast<Fn>(GameAddress<void>(rva)); }

template <class R, class... Args> R CallFaceSlot(void *obj, uint32_t faceOffset, unsigned slot, Args... args)
{
    uint8_t *face = static_cast<uint8_t *>(obj) + faceOffset;
    void *const *vt = nullptr;
    std::memcpy(&vt, face, sizeof(vt));
    using Fn = R(__thiscall *)(void *, Args...);
    return reinterpret_cast<Fn>(vt[slot])(face, args...);
}

// ---- Builders & destructors ----

void *BuildOrigSkinTone(void *mem)
{
    using Fn = void *(__thiscall *)(void *);
    return OrigFn<Fn>(0xb72790)(mem);
}

void DestroyOrigSkinTone(void *mem)
{
    using Fn = void(__thiscall *)(void *);
    OrigFn<Fn>(0xb72db0)(mem);
}

cTSSkinToneEntry *BuildOursSkinTone(void *mem) { return ::new (mem) cTSSkinToneEntry; }

void DestroyOursSkinTone(void *mem)
{
    static_cast<cTSSkinToneEntry *>(mem)->cTSSkinToneEntry::~cTSSkinToneEntry();
}

void *BuildOrigHairTone(void *mem)
{
    using Fn = void *(__thiscall *)(void *);
    return OrigFn<Fn>(0xb71db0)(mem);
}

void DestroyOrigHairTone(void *mem)
{
    using Fn = void(__thiscall *)(void *);
    OrigFn<Fn>(0xb72900)(mem);
}

cTSHairToneEntry *BuildOursHairTone(void *mem) { return ::new (mem) cTSHairToneEntry; }

void DestroyOursHairTone(void *mem)
{
    static_cast<cTSHairToneEntry *>(mem)->cTSHairToneEntry::~cTSHairToneEntry();
}

template <class Fn> std::vector<size_t> RecordFrees(Fn &&fn)
{
    FreeRecorder rec;
    fn();
    std::vector<size_t> sizes;
    sizes.reserve(rec.Count());
    for (size_t i = 0; i < rec.Count(); ++i) {
        sizes.push_back(rec.Size(i));
    }
    return sizes;
}

// ---- Comparators ----

void CompareSkinBaseFields(difftest::Context &ctx, const char *label, const cTSSkinBase *o, const cTSSkinBase *n)
{
    // Skipping unwritten 3-byte struct padding at +0x19..+0x1b (neither 0xb72230 nor our ctor writes it).
    if (o->mRefCount != n->mRefCount) ctx.Fail("%s: mRefCount %u != %u", label, o->mRefCount, n->mRefCount);
    if (o->mVersion != n->mVersion) ctx.Fail("%s: mVersion %u != %u", label, o->mVersion, n->mVersion);
    if (o->mPriority != n->mPriority) ctx.Fail("%s: mPriority %d != %d", label, o->mPriority, n->mPriority);
    if (o->mProduct != n->mProduct) ctx.Fail("%s: mProduct %u != %u", label, o->mProduct, n->mProduct);
    if (o->mAge != n->mAge) ctx.Fail("%s: mAge %u != %u", label, o->mAge, n->mAge);
    if (o->mGender != n->mGender) ctx.Fail("%s: mGender %u != %u", label, o->mGender, n->mGender);
    if (o->mSpecies != n->mSpecies) ctx.Fail("%s: mSpecies %u != %u", label, o->mSpecies, n->mSpecies);
    if (o->mParts != n->mParts) ctx.Fail("%s: mParts 0x%x != 0x%x", label, o->mParts, n->mParts);
    if (o->mPetCoats != n->mPetCoats) ctx.Fail("%s: mPetCoats 0x%x != 0x%x", label, o->mPetCoats, n->mPetCoats);
    if (o->mFlags != n->mFlags) ctx.Fail("%s: mFlags 0x%x != 0x%x", label, o->mFlags, n->mFlags);
    if (FloatBits(o->mGenetic) != FloatBits(n->mGenetic))
        ctx.Fail("%s: mGenetic 0x%08x != 0x%08x", label, FloatBits(o->mGenetic), FloatBits(n->mGenetic));
    if (o->mName != n->mName) ctx.Fail("%s: mName '%s' != '%s'", label, o->mName.c_str(), n->mName.c_str());
    if (o->mSkinType != n->mSkinType) ctx.Fail("%s: mSkinType %u != %u", label, o->mSkinType, n->mSkinType);
    if (!SameKey(o->mCreator, n->mCreator)) ctx.Fail("%s: mCreator mismatch", label);
    if (!SameKey(o->mFamily, n->mFamily)) ctx.Fail("%s: mFamily mismatch", label);
    if (!SameKey(o->mKey, n->mKey)) ctx.Fail("%s: mKey mismatch", label);
}

void CompareSkinTone(difftest::Context &ctx, const char *label, const void *origMem, const void *oursMem)
{
    for (unsigned f = 0; f < 4; ++f) {
        const uint32_t ow = shape::Word(origMem, kFaceOffsets[f]);
        const uint32_t nw = shape::Word(oursMem, kFaceOffsets[f]);
        if (!vtpair::Same(ow, nw)) {
            ctx.Fail("%s: face +%u vtable mismatch orig=0x%08x ours=0x%08x", label, kFaceOffsets[f], ow, nw);
            return;
        }
    }
    const auto *o = static_cast<const cTSSkinToneEntry *>(origMem);
    const auto *n = static_cast<const cTSSkinToneEntry *>(oursMem);
    CompareSkinBaseFields(ctx, label, o, n);
    if (o->mPreview != n->mPreview) {
        ctx.Fail("%s: mPreview '%s' != '%s'", label, o->mPreview.c_str(), n->mPreview.c_str());
    }
    if (o->mPreview.capacity() != n->mPreview.capacity()) {
        ctx.Fail("%s: mPreview capacity %zu != %zu", label, o->mPreview.capacity(), n->mPreview.capacity());
    }
}

void CompareHairTone(difftest::Context &ctx, const char *label, const void *origMem, const void *oursMem)
{
    for (unsigned f = 0; f < 4; ++f) {
        const uint32_t ow = shape::Word(origMem, kFaceOffsets[f]);
        const uint32_t nw = shape::Word(oursMem, kFaceOffsets[f]);
        if (!vtpair::Same(ow, nw)) {
            ctx.Fail("%s: face +%u vtable mismatch orig=0x%08x ours=0x%08x", label, kFaceOffsets[f], ow, nw);
            return;
        }
    }
    const auto *o = static_cast<const cTSHairToneEntry *>(origMem);
    const auto *n = static_cast<const cTSHairToneEntry *>(oursMem);
    CompareSkinBaseFields(ctx, label, o, n);
    if (!SameKey(o->mProxy, n->mProxy)) ctx.Fail("%s: mProxy mismatch", label);
    if (o->mPreview != n->mPreview) {
        ctx.Fail("%s: mPreview '%s' != '%s'", label, o->mPreview.c_str(), n->mPreview.c_str());
    }
    if (o->mPreview.capacity() != n->mPreview.capacity()) {
        ctx.Fail("%s: mPreview capacity %zu != %zu", label, o->mPreview.capacity(), n->mPreview.capacity());
    }
}

// ---- Fake persist system & property set ----

struct FakePersistSystem {
    void *const *vtable;
    uint32_t getMgrCalls = 0;

    static void *__fastcall GetResourceManager(FakePersistSystem *self, void *)
    {
        ++self->getMgrCalls;
        return nullptr;
    }

    static FakePersistSystem Make()
    {
        static void *const kVt[4] = {nullptr, nullptr, nullptr,
                                     reinterpret_cast<void *>(&FakePersistSystem::GetResourceManager)};
        return FakePersistSystem{kVt, 0};
    }
};

struct PersistSystemScope {
    void *saved;
    explicit PersistSystemScope(FakePersistSystem *fake) : saved(ts2_rva_10faf6c) { ts2_rva_10faf6c = fake; }
    ~PersistSystemScope() { ts2_rva_10faf6c = saved; }
};

struct PropEvent {
    enum class Kind { Set, Remove, Get, Has };
    Kind kind;
    std::string key;
    uint32_t anyType = 0;
    uint32_t u32Val = 0;
    int32_t i32Val = 0;
    uint32_t f32Bits = 0;
    std::string strVal;
    bool found = false;

    bool operator==(const PropEvent &o) const
    {
        return kind == o.kind && key == o.key && anyType == o.anyType && u32Val == o.u32Val && i32Val == o.i32Val &&
               f32Bits == o.f32Bits && strVal == o.strVal && found == o.found;
    }
};

struct FakePropEntry {
    uint32_t typeId = 0;
    uint32_t u32Val = 0;
    int32_t i32Val = 0;
    float f32Val = 0.0f;
    std::string strVal;
};

class FakePropertySet : public cIGZPropertySetString {
public:
    std::vector<PropEvent> events;
    std::vector<std::pair<std::string, FakePropEntry>> entries;

    FakePropertySet() { events.reserve(64); }

    void PutUint(const char *k, uint32_t v)
    {
        FakePropEntry e{};
        e.typeId = gzany::kTypeUint32;
        e.u32Val = v;
        entries.push_back({k, e});
    }
    void PutString(const char *k, const char *v)
    {
        FakePropEntry e{};
        e.typeId = gzany::kTypeString;
        e.strVal = v;
        entries.push_back({k, e});
    }

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }

    bool SetProperty(const GZServiceString *key, void *value) override
    {
        auto *any = static_cast<cIGZAny *>(value);
        PropEvent ev{};
        ev.kind = PropEvent::Kind::Set;
        ev.key = key->c_str();
        ev.anyType = any->GetType();
        if (ev.anyType == gzany::kTypeUint32) {
            ev.u32Val = static_cast<gz::AnyUint32 *>(any)->mValue;
        } else if (ev.anyType == gzany::kTypeSint32) {
            ev.i32Val = static_cast<gz::AnySint32 *>(any)->mValue;
        } else if (ev.anyType == gzany::kTypeFloat32) {
            ev.f32Bits = FloatBits(static_cast<gz::AnyFloat32 *>(any)->mValue);
        } else if (ev.anyType == gzany::kTypeString) {
            cIGZString *s = static_cast<gz::AnyString *>(any)->mString;
            ev.strVal = s ? s->ToChar() : "<null>";
        }
        events.push_back(ev);
        return true;
    }

    bool RemoveProperty(const GZServiceString *key) override
    {
        PropEvent ev{};
        ev.kind = PropEvent::Kind::Remove;
        ev.key = key->c_str();
        events.push_back(ev);
        return true;
    }

    void Clear() override {}
    bool GetFirst(GZServiceString *, void **) override { return false; }
    bool GetNext(GZServiceString *, void **) override { return false; }
    void *GetProperty(const GZServiceString *) override { return nullptr; }

    bool GetPropertyValue(const GZServiceString *key, void *out) override
    {
        auto *any = static_cast<cIGZAny *>(out);
        PropEvent ev{};
        ev.kind = PropEvent::Kind::Get;
        ev.key = key->c_str();
        ev.anyType = any->GetType();
        for (const auto &kv : entries) {
            if (kv.first == ev.key && kv.second.typeId == ev.anyType) {
                ev.found = true;
                if (ev.anyType == gzany::kTypeUint32) {
                    static_cast<gz::AnyUint32 *>(any)->mValue = kv.second.u32Val;
                    ev.u32Val = kv.second.u32Val;
                } else if (ev.anyType == gzany::kTypeSint32) {
                    static_cast<gz::AnySint32 *>(any)->mValue = kv.second.i32Val;
                    ev.i32Val = kv.second.i32Val;
                } else if (ev.anyType == gzany::kTypeFloat32) {
                    static_cast<gz::AnyFloat32 *>(any)->mValue = kv.second.f32Val;
                    ev.f32Bits = FloatBits(kv.second.f32Val);
                } else if (ev.anyType == gzany::kTypeString) {
                    auto *as = static_cast<gz::AnyString *>(any);
                    auto *fresh = new cRZString();
                    fresh->AddRef();
                    fresh->FromChar(kv.second.strVal.c_str());
                    if (as->mString) as->mString->Release();
                    as->mString = fresh;
                    ev.strVal = kv.second.strVal;
                }
                events.push_back(ev);
                return true;
            }
        }
        ev.found = false;
        events.push_back(ev);
        return false;
    }

    bool HasProperty(const GZServiceString *key) override
    {
        PropEvent ev{};
        ev.kind = PropEvent::Kind::Has;
        ev.key = key->c_str();
        for (const auto &kv : entries) {
            if (kv.first == ev.key) {
                ev.found = true;
                break;
            }
        }
        events.push_back(ev);
        return ev.found;
    }

    uint32_t GetCount() override { return static_cast<uint32_t>(entries.size()); }
    void CopyFrom(cIGZPropertySetT *) override {}
    const char *KeyToString(uint32_t, cIGZString *) override { return ""; }
};

void ComparePropEvents(difftest::Context &ctx, const char *label, const std::vector<PropEvent> &a,
                       const std::vector<PropEvent> &b)
{
    if (a.size() != b.size()) {
        ctx.Fail("%s: event count %zu != %zu", label, a.size(), b.size());
        return;
    }
    for (size_t i = 0; i < a.size(); ++i) {
        if (!(a[i] == b[i])) {
            ctx.Fail("%s: event[%zu] mismatch (orig key='%s' kind=%d str='%s' vs ours key='%s' kind=%d str='%s')",
                     label, i, a[i].key.c_str(), static_cast<int>(a[i].kind), a[i].strVal.c_str(), b[i].key.c_str(),
                     static_cast<int>(b[i].kind), b[i].strVal.c_str());
            return;
        }
    }
}

// ============================================================================
// Tests: nTSCASCore::cTSSkinToneEntry
// ============================================================================

DIFF_TEST(cas_tone_entries_SkinTone_CtorDtor, 0xb72790)
{
    std::mt19937 rng(0x261218f1);
    for (int trial = 0; trial < 4; ++trial) {
        alignas(8) uint8_t origBuf[sizeof(cTSSkinToneEntry)];
        alignas(8) uint8_t oursBuf[sizeof(cTSSkinToneEntry)];
        for (size_t i = 0; i < sizeof(origBuf); ++i) {
            uint8_t b = static_cast<uint8_t>(rng());
            origBuf[i] = b;
            oursBuf[i] = b;
        }
        void *ro = BuildOrigSkinTone(origBuf);
        cTSSkinToneEntry *rn = BuildOursSkinTone(oursBuf);
        if (ro != origBuf || rn != reinterpret_cast<cTSSkinToneEntry *>(oursBuf)) {
            ctx.Fail("SkinTone ctor return ptr mismatch");
            return;
        }
        CompareSkinTone(ctx, "SkinTone ctor", origBuf, oursBuf);

        // Populate heap mPreview on odd trials to test heap-free path in dtor
        if (trial % 2 == 1) {
            using SetPreviewFn = void(__thiscall *)(void *, const char *);
            const char *longStr = "skintone_preview_long_heap_allocated_string";
            OrigFn<SetPreviewFn>(0xb81bc0)(origBuf, longStr);
            rn->SetPreview(longStr);
            CompareSkinTone(ctx, "SkinTone pre-dtor", origBuf, oursBuf);
        }

        auto oFrees = RecordFrees([&] { DestroyOrigSkinTone(origBuf); });
        auto nFrees = RecordFrees([&] { DestroyOursSkinTone(oursBuf); });
        if (oFrees != nFrees) {
            ctx.Fail("SkinTone dtor trial %d: free sizes mismatch (%zu vs %zu)", trial, oFrees.size(), nFrees.size());
            return;
        }
    }

    // Deleting destructor slot 30 (0xb73170): flags=0 (destruct only) and flags=1 (destruct + free 0x94)
    for (uint32_t flags : {0u, 1u}) {
        void *om = ::operator new(sizeof(cTSSkinToneEntry));
        void *nm = ::operator new(sizeof(cTSSkinToneEntry));
        BuildOrigSkinTone(om);
        auto *no = BuildOursSkinTone(nm);
        static_cast<cTSSkinToneEntry *>(om)->mPreview = "skintone_deleting_dtor_heap_string";
        no->mPreview = "skintone_deleting_dtor_heap_string";

        void *oRet = nullptr;
        void *nRet = nullptr;
        auto oFrees = RecordFrees([&] { oRet = CallFaceSlot<void *, uint32_t>(om, 0, 30, flags); });
        auto nFrees = RecordFrees([&] { nRet = CallFaceSlot<void *, uint32_t>(nm, 0, 30, flags); });

        if (oRet != om || nRet != nm) ctx.Fail("SkinTone deleting dtor flags=%u ret ptr mismatch", flags);
        if (oFrees != nFrees) ctx.Fail("SkinTone deleting dtor flags=%u free sizes mismatch", flags);
        if (flags == 0) {
            ::operator delete(om, sizeof(cTSSkinToneEntry));
            ::operator delete(nm, sizeof(cTSSkinToneEntry));
        }
    }

    // Adapters: Construct + Destruct (with trap vtables installed to prove Destruct never dispatches virtually)
    {
        alignas(8) uint8_t adBuf[sizeof(cTSSkinToneEntry)];
        cTSSkinToneEntry *ad =
            cTSSkinToneEntryAdapters::Construct(reinterpret_cast<cTSSkinToneEntry *>(adBuf), nullptr);
        if (ad != reinterpret_cast<cTSSkinToneEntry *>(adBuf)) {
            ctx.Fail("SkinTone Construct adapter return ptr mismatch");
            return;
        }
        ad->SetPreview("adapter_skintone_heap_string_for_dtor");
        static uint32_t trapHits = 0;
        trapHits = 0;
        void *trapVt[32];
        for (void *&slot : trapVt) slot = shape::TrapFor<shape::Count<trapHits>>(0);
        for (uint32_t faceOff : kFaceOffsets) shape::VTableAt(ad, faceOff) = trapVt;
        auto frees = RecordFrees([&] { cTSSkinToneEntryAdapters::Destruct(ad, nullptr); });
        if (trapHits != 0) {
            ctx.Fail("SkinTone Destruct adapter dispatched virtually (%u trap hits)", trapHits);
        }
        if (frees.empty()) {
            ctx.Fail("SkinTone Destruct adapter did not free heap mPreview");
        }
    }
}

DIFF_TEST(cas_tone_entries_SkinTone_AllVTableSlots, 0xb7bd70)
{
    alignas(8) uint8_t origBuf[sizeof(cTSSkinToneEntry)];
    alignas(8) uint8_t oursBuf[sizeof(cTSSkinToneEntry)];
    BuildOrigSkinTone(origBuf);
    auto *oursObj = BuildOursSkinTone(oursBuf);
    auto *origObj = reinterpret_cast<cTSSkinToneEntry *>(origBuf);

    // Populate fields for getter checks
    origObj->mFamily = oursObj->mFamily = MakeKey(0x11112222, 0x33334444, 0x55556666, 0x77778888);
    origObj->mCreator = oursObj->mCreator = MakeKey(0xaaaa0001, 0xbbbb0002, 0xcccc0003, 0xdddd0004);
    origObj->mName = oursObj->mName = "SkinToneName";
    origObj->mPreview = oursObj->mPreview = "skintone_preview_sso";

    // QueryInterface across all 4 faces (+0 0xb7bd70, +4 0xb7bda1, +8 0xb7bda9, +0x78 0xb7bdb1)
    const uint32_t iids[] = {
        cTSSkinBase::kUnknownIid,
        cTSSkinBase::kPersistResourceIid,
        cITSSkinEntryBase::kInterfaceId,
        nTSCASCore::cITSBinableResource::kInterfaceId,
        cTSSkinBase::kSelfDescribingIid,
        cITSSkinToneEntry::kInterfaceId,
        cITSHairToneEntry::kInterfaceId, // unknown to SkinTone -> false
        0x12345678u,                     // unknown -> false
    };
    for (uint32_t faceOff : kFaceOffsets) {
        for (uint32_t iid : iids) {
            void *oOut = reinterpret_cast<void *>(0xdeadbeef);
            void *nOut = reinterpret_cast<void *>(0xdeadbeef);
            const bool oRes = CallFaceSlot<bool, uint32_t, void **>(origBuf, faceOff, 0, iid, &oOut);
            const bool nRes = CallFaceSlot<bool, uint32_t, void **>(oursBuf, faceOff, 0, iid, &nOut);
            if (oRes != nRes) {
                ctx.Fail("SkinTone QI face+%u iid=0x%08x: %d != %d", faceOff, iid, oRes, nRes);
                return;
            }
            if (oRes) {
                const ptrdiff_t oDelta = static_cast<uint8_t *>(oOut) - origBuf;
                const ptrdiff_t nDelta = static_cast<uint8_t *>(nOut) - oursBuf;
                if (oDelta != nDelta) {
                    ctx.Fail("SkinTone QI face+%u iid=0x%08x: offset %td != %td", faceOff, iid, oDelta, nDelta);
                    return;
                }
            } else if (oOut != nOut) {
                ctx.Fail("SkinTone QI face+%u iid=0x%08x: out modified differently", faceOff, iid);
                return;
            }
            CompareSkinTone(ctx, "SkinTone QI", origBuf, oursBuf);
        }
    }

    // AddRef / Release (refcount > 1) via all 4 faces
    for (uint32_t faceOff : kFaceOffsets) {
        const uint32_t oAdd = CallFaceSlot<uint32_t>(origBuf, faceOff, 1);
        const uint32_t nAdd = CallFaceSlot<uint32_t>(oursBuf, faceOff, 1);
        if (oAdd != nAdd) ctx.Fail("SkinTone AddRef face+%u: %u != %u", faceOff, oAdd, nAdd);

        const uint32_t oRel = CallFaceSlot<uint32_t>(origBuf, faceOff, 2);
        const uint32_t nRel = CallFaceSlot<uint32_t>(oursBuf, faceOff, 2);
        if (oRel != nRel) ctx.Fail("SkinTone Release face+%u: %u != %u", faceOff, oRel, nRel);
    }

    // +0x78 slot 3: GetSkinEntryBase (0x2b6ed0)
    {
        auto *oBase = CallFaceSlot<cITSSkinEntryBase *>(origBuf, 0x78, 3);
        auto *nBase = CallFaceSlot<cITSSkinEntryBase *>(oursBuf, 0x78, 3);
        if (reinterpret_cast<uint8_t *>(oBase) != origBuf || reinterpret_cast<uint8_t *>(nBase) != oursBuf) {
            ctx.Fail("SkinTone +0x78 slot 3 GetSkinEntryBase pointer mismatch");
        }
    }

    // +0x78 slot 4: GetFamily (adjustor thunk -> 0x238ec0) and +0 slot 17
    {
        auto *oFam = CallFaceSlot<const cGZPersistResourceKey *>(origBuf, 0x78, 4);
        auto *nFam = CallFaceSlot<const cGZPersistResourceKey *>(oursBuf, 0x78, 4);
        if (!SameKey(*oFam, *nFam) || (reinterpret_cast<const uint8_t *>(oFam) - origBuf) != 0x58 ||
            (reinterpret_cast<const uint8_t *>(nFam) - oursBuf) != 0x58) {
            ctx.Fail("SkinTone +0x78 slot 4 GetFamily mismatch");
        }
    }

    // +0x78 slot 5: GetPreview (0xb7b760) for SSO and heap strings
    for (const char *text : {"", "short_sso", "long_heap_skintone_preview_string_value"}) {
        origObj->mPreview = text;
        oursObj->mPreview = text;
        const char *oPrev = CallFaceSlot<const char *>(origBuf, 0x78, 5);
        const char *nPrev = CallFaceSlot<const char *>(oursBuf, 0x78, 5);
        if (std::strcmp(oPrev, nPrev) != 0) {
            ctx.Fail("SkinTone +0x78 slot 5 GetPreview '%s' != '%s'", oPrev, nPrev);
        }
    }

    DestroyOrigSkinTone(origBuf);
    DestroyOursSkinTone(oursBuf);

    // Release -> delete via +0x78 face
    {
        void *om = ::operator new(sizeof(cTSSkinToneEntry));
        void *nm = ::operator new(sizeof(cTSSkinToneEntry));
        BuildOrigSkinTone(om);
        auto *no = BuildOursSkinTone(nm);
        static_cast<cTSSkinToneEntry *>(om)->mRefCount = 1;
        no->mRefCount = 1;

        uint32_t oRet = 0;
        uint32_t nRet = 0;
        auto oFrees = RecordFrees([&] { oRet = CallFaceSlot<uint32_t>(om, 0x78, 2); });
        auto nFrees = RecordFrees([&] { nRet = CallFaceSlot<uint32_t>(nm, 0x78, 2); });
        if (oRet != 0 || nRet != 0 || oFrees != nFrees) {
            ctx.Fail("SkinTone Release(+0x78) delete mismatch");
        }
    }
}

DIFF_TEST(cas_tone_entries_SkinTone_SetPreview, 0xb81bc0)
{
    alignas(8) uint8_t origBuf[sizeof(cTSSkinToneEntry)];
    alignas(8) uint8_t oursBuf[sizeof(cTSSkinToneEntry)];
    BuildOrigSkinTone(origBuf);
    auto *oursObj = BuildOursSkinTone(oursBuf);

    using SetPreviewFn = void(__thiscall *)(void *, const char *);
    const char *inputs[] = {
        nullptr,                                        // null on empty SSO
        "abc",                                          // short SSO
        nullptr,                                        // null on non-empty SSO
        "longer_than_fifteen_bytes_skintone_preview",   // heap alloc
        nullptr,                                        // null on heap (clears without freeing buffer)
        "",                                             // empty string
        "another_heap_allocated_skintone_preview_name", // heap alloc again
        "tiny",                                         // overwrite heap with short
    };
    for (const char *s : inputs) {
        OrigFn<SetPreviewFn>(0xb81bc0)(origBuf, s);
        oursObj->SetPreview(s);
        CompareSkinTone(ctx, "SkinTone SetPreview", origBuf, oursBuf);
    }

    // Self-aliasing SetPreview(GetPreview())
    {
        const char *oSelf = CallFaceSlot<const char *>(origBuf, 0x78, 5);
        const char *nSelf = CallFaceSlot<const char *>(oursBuf, 0x78, 5);
        OrigFn<SetPreviewFn>(0xb81bc0)(origBuf, oSelf);
        oursObj->SetPreview(nSelf);
        CompareSkinTone(ctx, "SkinTone SetPreview(self)", origBuf, oursBuf);
    }

    DestroyOrigSkinTone(origBuf);
    DestroyOursSkinTone(oursBuf);
}

DIFF_TEST(cas_tone_entries_SkinTone_WriteReadCopy, 0xb798f0)
{
    svcfx::AllocatorScope allocScope;
    FakePersistSystem fakePersist = FakePersistSystem::Make();
    PersistSystemScope persistScope(&fakePersist);

    // 1. WriteToPropertySet (0xb798f0): skinType == 2 ("skintone") and skinType != 2 (no "type")
    for (int mode = 0; mode < 2; ++mode) {
        alignas(8) uint8_t origBuf[sizeof(cTSSkinToneEntry)];
        alignas(8) uint8_t oursBuf[sizeof(cTSSkinToneEntry)];
        BuildOrigSkinTone(origBuf);
        auto *oursObj = BuildOursSkinTone(oursBuf);
        auto *origObj = reinterpret_cast<cTSSkinToneEntry *>(origBuf);

        origObj->mName = oursObj->mName = "SkinToneWriteTest";
        origObj->mSkinType = oursObj->mSkinType = (mode == 0) ? 2u : 9u;
        origObj->mPreview = oursObj->mPreview =
            (mode == 0) ? "skintone_preview_long_heap_name" : "short_prev";

        FakePropertySet origProps;
        FakePropertySet oursProps;

        {
            AllocationCounter ac;
            CallFaceSlot<void, cIGZPropertySetString *, void *>(origBuf, 0, 28, &origProps, nullptr);
            int64_t origDelta = ac.Blocks();
            CallFaceSlot<void, cIGZPropertySetString *, void *>(oursBuf, 0, 28, &oursProps, nullptr);
            int64_t oursDelta = ac.Blocks() - origDelta;
            if (origDelta != oursDelta) {
                ctx.Fail("SkinTone WriteToPropertySet mode=%d: alloc delta %lld != %lld", mode, origDelta, oursDelta);
            }
        }

        ComparePropEvents(ctx, mode == 0 ? "SkinToneWriteA" : "SkinToneWriteB", origProps.events, oursProps.events);
        CompareSkinTone(ctx, mode == 0 ? "SkinToneWriteA" : "SkinToneWriteB", origBuf, oursBuf);

        DestroyOrigSkinTone(origBuf);
        DestroyOursSkinTone(oursBuf);
    }

    // 2. ReadFromPropertySet (0xb80f60): with "preview" present and absent
    for (int mode = 0; mode < 2; ++mode) {
        alignas(8) uint8_t origBuf[sizeof(cTSSkinToneEntry)];
        alignas(8) uint8_t oursBuf[sizeof(cTSSkinToneEntry)];
        BuildOrigSkinTone(origBuf);
        auto *oursObj = BuildOursSkinTone(oursBuf);
        auto *origObj = reinterpret_cast<cTSSkinToneEntry *>(origBuf);

        origObj->mPreview = oursObj->mPreview = "existing_preview_value";

        FakePropertySet origProps;
        FakePropertySet oursProps;
        origProps.PutString("name", "ReadSkinTone");
        oursProps.PutString("name", "ReadSkinTone");
        if (mode == 0) {
            origProps.PutString("preview", "loaded_skintone_preview_heap_string");
            oursProps.PutString("preview", "loaded_skintone_preview_heap_string");
        }

        {
            AllocationCounter ac;
            CallFaceSlot<void, cIGZPropertySetString *, void *, cIGZPersistDBSegment *>(origBuf, 0, 29, &origProps,
                                                                                        nullptr, nullptr);
            int64_t origDelta = ac.Blocks();
            CallFaceSlot<void, cIGZPropertySetString *, void *, cIGZPersistDBSegment *>(oursBuf, 0, 29, &oursProps,
                                                                                        nullptr, nullptr);
            int64_t oursDelta = ac.Blocks() - origDelta;
            if (origDelta != oursDelta) {
                ctx.Fail("SkinTone ReadFromPropertySet mode=%d: alloc delta %lld != %lld", mode, origDelta, oursDelta);
            }
        }

        ComparePropEvents(ctx, mode == 0 ? "SkinToneReadPresent" : "SkinToneReadAbsent", origProps.events,
                          oursProps.events);
        CompareSkinTone(ctx, mode == 0 ? "SkinToneReadPresent" : "SkinToneReadAbsent", origBuf, oursBuf);

        DestroyOrigSkinTone(origBuf);
        DestroyOursSkinTone(oursBuf);
    }

    // 3. CopyFrom (0xb767e0): matching cTSSkinToneEntry, non-matching cTSSkinBase, and self-copy
    {
        alignas(8) uint8_t origDst[sizeof(cTSSkinToneEntry)];
        alignas(8) uint8_t oursDst[sizeof(cTSSkinToneEntry)];
        BuildOrigSkinTone(origDst);
        auto *oursDstObj = BuildOursSkinTone(oursDst);

        // 3a. Matching cTSSkinToneEntry source
        cTSSkinToneEntry src;
        src.mRefCount = 5;
        src.mName = "SrcSkinTone";
        src.mFamily = MakeKey(1, 2, 3, 4);
        src.mPreview = "copied_skintone_preview_heap_string";

        CallFaceSlot<void, cITSSkinEntryBase *>(origDst, 0, 31, static_cast<cITSSkinEntryBase *>(&src));
        if (src.mRefCount != 5) ctx.Fail("SkinTone CopyFrom(orig) leaked source refcount: %u", src.mRefCount);
        CallFaceSlot<void, cITSSkinEntryBase *>(oursDst, 0, 31, static_cast<cITSSkinEntryBase *>(&src));
        if (src.mRefCount != 5) ctx.Fail("SkinTone CopyFrom(ours) leaked source refcount: %u", src.mRefCount);
        CompareSkinTone(ctx, "SkinTone CopyFrom(match)", origDst, oursDst);

        // 3b. Non-matching cTSSkinBase source (QI for cITSSkinToneEntry returns false; mPreview preserved)
        cTSSkinBase baseSrc;
        baseSrc.mRefCount = 3;
        baseSrc.mName = "BaseOnlySource";
        CallFaceSlot<void, cITSSkinEntryBase *>(origDst, 0, 31, static_cast<cITSSkinEntryBase *>(&baseSrc));
        CallFaceSlot<void, cITSSkinEntryBase *>(oursDst, 0, 31, static_cast<cITSSkinEntryBase *>(&baseSrc));
        if (baseSrc.mRefCount != 3) ctx.Fail("SkinTone CopyFrom(base) changed source refcount: %u", baseSrc.mRefCount);
        CompareSkinTone(ctx, "SkinTone CopyFrom(base)", origDst, oursDst);

        // 3c. Self-copy
        reinterpret_cast<cTSSkinToneEntry *>(origDst)->mRefCount = 2;
        oursDstObj->mRefCount = 2;
        CallFaceSlot<void, cITSSkinEntryBase *>(origDst, 0, 31,
                                                static_cast<cITSSkinEntryBase *>(
                                                    reinterpret_cast<cTSSkinToneEntry *>(origDst)));
        CallFaceSlot<void, cITSSkinEntryBase *>(oursDst, 0, 31, static_cast<cITSSkinEntryBase *>(oursDstObj));
        CompareSkinTone(ctx, "SkinTone CopyFrom(self)", origDst, oursDst);

        DestroyOrigSkinTone(origDst);
        DestroyOursSkinTone(oursDst);
    }
}

// ============================================================================
// Tests: nTSCASCore::cTSHairToneEntry
// ============================================================================

DIFF_TEST(cas_tone_entries_HairTone_CtorDtor, 0xb71db0)
{
    std::mt19937 rng(0x261218f2);
    for (int trial = 0; trial < 4; ++trial) {
        alignas(8) uint8_t origBuf[sizeof(cTSHairToneEntry)];
        alignas(8) uint8_t oursBuf[sizeof(cTSHairToneEntry)];
        for (size_t i = 0; i < sizeof(origBuf); ++i) {
            uint8_t b = static_cast<uint8_t>(rng());
            origBuf[i] = b;
            oursBuf[i] = b;
        }
        void *ro = BuildOrigHairTone(origBuf);
        cTSHairToneEntry *rn = BuildOursHairTone(oursBuf);
        if (ro != origBuf || rn != reinterpret_cast<cTSHairToneEntry *>(oursBuf)) {
            ctx.Fail("HairTone ctor return ptr mismatch");
            return;
        }
        CompareHairTone(ctx, "HairTone ctor", origBuf, oursBuf);

        if (trial % 2 == 1) {
            using SetPreviewFn = void(__thiscall *)(void *, const char *);
            const char *longStr = "hairtone_preview_long_heap_allocated_string";
            OrigFn<SetPreviewFn>(0xb81b80)(origBuf, longStr);
            rn->SetPreview(longStr);
            CompareHairTone(ctx, "HairTone pre-dtor", origBuf, oursBuf);
        }

        auto oFrees = RecordFrees([&] { DestroyOrigHairTone(origBuf); });
        auto nFrees = RecordFrees([&] { DestroyOursHairTone(oursBuf); });
        if (oFrees != nFrees) {
            ctx.Fail("HairTone dtor trial %d: free sizes mismatch (%zu vs %zu)", trial, oFrees.size(), nFrees.size());
            return;
        }
    }

    // Deleting destructor slot 30 (0xb72f80): flags=0 (destruct only) and flags=1 (destruct + free 0xa4)
    for (uint32_t flags : {0u, 1u}) {
        void *om = ::operator new(sizeof(cTSHairToneEntry));
        void *nm = ::operator new(sizeof(cTSHairToneEntry));
        BuildOrigHairTone(om);
        auto *no = BuildOursHairTone(nm);
        static_cast<cTSHairToneEntry *>(om)->mPreview = "hairtone_deleting_dtor_heap_string";
        no->mPreview = "hairtone_deleting_dtor_heap_string";

        void *oRet = nullptr;
        void *nRet = nullptr;
        auto oFrees = RecordFrees([&] { oRet = CallFaceSlot<void *, uint32_t>(om, 0, 30, flags); });
        auto nFrees = RecordFrees([&] { nRet = CallFaceSlot<void *, uint32_t>(nm, 0, 30, flags); });

        if (oRet != om || nRet != nm) ctx.Fail("HairTone deleting dtor flags=%u ret ptr mismatch", flags);
        if (oFrees != nFrees) ctx.Fail("HairTone deleting dtor flags=%u free sizes mismatch", flags);
        if (flags == 0) {
            ::operator delete(om, sizeof(cTSHairToneEntry));
            ::operator delete(nm, sizeof(cTSHairToneEntry));
        }
    }

    // Adapters: Construct + Destruct (with trap vtables installed to prove Destruct never dispatches virtually)
    {
        alignas(8) uint8_t adBuf[sizeof(cTSHairToneEntry)];
        cTSHairToneEntry *ad =
            cTSHairToneEntryAdapters::Construct(reinterpret_cast<cTSHairToneEntry *>(adBuf), nullptr);
        if (ad != reinterpret_cast<cTSHairToneEntry *>(adBuf)) {
            ctx.Fail("HairTone Construct adapter return ptr mismatch");
            return;
        }
        ad->SetPreview("adapter_hairtone_heap_string_for_dtor");
        static uint32_t trapHits = 0;
        trapHits = 0;
        void *trapVt[32];
        for (void *&slot : trapVt) slot = shape::TrapFor<shape::Count<trapHits>>(0);
        for (uint32_t faceOff : kFaceOffsets) shape::VTableAt(ad, faceOff) = trapVt;
        auto frees = RecordFrees([&] { cTSHairToneEntryAdapters::Destruct(ad, nullptr); });
        if (trapHits != 0) {
            ctx.Fail("HairTone Destruct adapter dispatched virtually (%u trap hits)", trapHits);
        }
        if (frees.empty()) {
            ctx.Fail("HairTone Destruct adapter did not free heap mPreview");
        }
    }
}

DIFF_TEST(cas_tone_entries_HairTone_AllVTableSlots, 0xb7b9a0)
{
    alignas(8) uint8_t origBuf[sizeof(cTSHairToneEntry)];
    alignas(8) uint8_t oursBuf[sizeof(cTSHairToneEntry)];
    BuildOrigHairTone(origBuf);
    auto *oursObj = BuildOursHairTone(oursBuf);
    auto *origObj = reinterpret_cast<cTSHairToneEntry *>(origBuf);

    origObj->mFamily = oursObj->mFamily = MakeKey(0x11112222, 0x33334444, 0x55556666, 0x77778888);
    origObj->mProxy = oursObj->mProxy = MakeKey(0xdeadbeef, 0xcafebabe, 0x01020304, 0x05060708);
    origObj->mName = oursObj->mName = "HairToneName";
    origObj->mPreview = oursObj->mPreview = "hairtone_preview_sso";

    // QueryInterface across all 4 faces (+0 0xb7b9a0, +4 0xb7b9d1, +8 0xb7b9d9, +0x78 0xb7b9e1)
    const uint32_t iids[] = {
        cTSSkinBase::kUnknownIid,
        cTSSkinBase::kPersistResourceIid,
        cITSSkinEntryBase::kInterfaceId,
        nTSCASCore::cITSBinableResource::kInterfaceId,
        cTSSkinBase::kSelfDescribingIid,
        cITSHairToneEntry::kInterfaceId,
        cITSSkinToneEntry::kInterfaceId, // unknown to HairTone -> false
        0x87654321u,                     // unknown -> false
    };
    for (uint32_t faceOff : kFaceOffsets) {
        for (uint32_t iid : iids) {
            void *oOut = reinterpret_cast<void *>(0xdeadbeef);
            void *nOut = reinterpret_cast<void *>(0xdeadbeef);
            const bool oRes = CallFaceSlot<bool, uint32_t, void **>(origBuf, faceOff, 0, iid, &oOut);
            const bool nRes = CallFaceSlot<bool, uint32_t, void **>(oursBuf, faceOff, 0, iid, &nOut);
            if (oRes != nRes) {
                ctx.Fail("HairTone QI face+%u iid=0x%08x: %d != %d", faceOff, iid, oRes, nRes);
                return;
            }
            if (oRes) {
                const ptrdiff_t oDelta = static_cast<uint8_t *>(oOut) - origBuf;
                const ptrdiff_t nDelta = static_cast<uint8_t *>(nOut) - oursBuf;
                if (oDelta != nDelta) {
                    ctx.Fail("HairTone QI face+%u iid=0x%08x: offset %td != %td", faceOff, iid, oDelta, nDelta);
                    return;
                }
            } else if (oOut != nOut) {
                ctx.Fail("HairTone QI face+%u iid=0x%08x: out modified differently", faceOff, iid);
                return;
            }
            CompareHairTone(ctx, "HairTone QI", origBuf, oursBuf);
        }
    }

    // AddRef / Release (refcount > 1) via all 4 faces
    for (uint32_t faceOff : kFaceOffsets) {
        const uint32_t oAdd = CallFaceSlot<uint32_t>(origBuf, faceOff, 1);
        const uint32_t nAdd = CallFaceSlot<uint32_t>(oursBuf, faceOff, 1);
        if (oAdd != nAdd) ctx.Fail("HairTone AddRef face+%u: %u != %u", faceOff, oAdd, nAdd);

        const uint32_t oRel = CallFaceSlot<uint32_t>(origBuf, faceOff, 2);
        const uint32_t nRel = CallFaceSlot<uint32_t>(oursBuf, faceOff, 2);
        if (oRel != nRel) ctx.Fail("HairTone Release face+%u: %u != %u", faceOff, oRel, nRel);
    }

    // +0x78 slot 3: GetSkinEntryBase (0x2b6ed0)
    {
        auto *oBase = CallFaceSlot<cITSSkinEntryBase *>(origBuf, 0x78, 3);
        auto *nBase = CallFaceSlot<cITSSkinEntryBase *>(oursBuf, 0x78, 3);
        if (reinterpret_cast<uint8_t *>(oBase) != origBuf || reinterpret_cast<uint8_t *>(nBase) != oursBuf) {
            ctx.Fail("HairTone +0x78 slot 3 GetSkinEntryBase pointer mismatch");
        }
    }

    // +0x78 slot 4: GetFamily (adjustor thunk -> 0x238ec0)
    {
        auto *oFam = CallFaceSlot<const cGZPersistResourceKey *>(origBuf, 0x78, 4);
        auto *nFam = CallFaceSlot<const cGZPersistResourceKey *>(oursBuf, 0x78, 4);
        if (!SameKey(*oFam, *nFam) || (reinterpret_cast<const uint8_t *>(oFam) - origBuf) != 0x58 ||
            (reinterpret_cast<const uint8_t *>(nFam) - oursBuf) != 0x58) {
            ctx.Fail("HairTone +0x78 slot 4 GetFamily mismatch");
        }
    }

    // +0x78 slot 5: GetProxy (0x18ea60 folded)
    {
        auto *oProxy = CallFaceSlot<const cGZPersistResourceKey *>(origBuf, 0x78, 5);
        auto *nProxy = CallFaceSlot<const cGZPersistResourceKey *>(oursBuf, 0x78, 5);
        if (!SameKey(*oProxy, *nProxy) || (reinterpret_cast<const uint8_t *>(oProxy) - origBuf) != 0x7c ||
            (reinterpret_cast<const uint8_t *>(nProxy) - oursBuf) != 0x7c) {
            ctx.Fail("HairTone +0x78 slot 5 GetProxy mismatch");
        }
    }

    // +0x78 slot 6: GetPreview (0x5623e0 folded) for SSO and heap strings
    for (const char *text : {"", "short_sso", "long_heap_hairtone_preview_string_value"}) {
        origObj->mPreview = text;
        oursObj->mPreview = text;
        const char *oPrev = CallFaceSlot<const char *>(origBuf, 0x78, 6);
        const char *nPrev = CallFaceSlot<const char *>(oursBuf, 0x78, 6);
        if (std::strcmp(oPrev, nPrev) != 0) {
            ctx.Fail("HairTone +0x78 slot 6 GetPreview '%s' != '%s'", oPrev, nPrev);
        }
    }

    DestroyOrigHairTone(origBuf);
    DestroyOursHairTone(oursBuf);

    // Release -> delete via +0x78 face
    {
        void *om = ::operator new(sizeof(cTSHairToneEntry));
        void *nm = ::operator new(sizeof(cTSHairToneEntry));
        BuildOrigHairTone(om);
        auto *no = BuildOursHairTone(nm);
        static_cast<cTSHairToneEntry *>(om)->mRefCount = 1;
        no->mRefCount = 1;

        uint32_t oRet = 0;
        uint32_t nRet = 0;
        auto oFrees = RecordFrees([&] { oRet = CallFaceSlot<uint32_t>(om, 0x78, 2); });
        auto nFrees = RecordFrees([&] { nRet = CallFaceSlot<uint32_t>(nm, 0x78, 2); });
        if (oRet != 0 || nRet != 0 || oFrees != nFrees) {
            ctx.Fail("HairTone Release(+0x78) delete mismatch");
        }
    }
}

DIFF_TEST(cas_tone_entries_HairTone_Setters, 0xb81b80)
{
    alignas(8) uint8_t origBuf[sizeof(cTSHairToneEntry)];
    alignas(8) uint8_t oursBuf[sizeof(cTSHairToneEntry)];
    BuildOrigHairTone(origBuf);
    auto *oursObj = BuildOursHairTone(oursBuf);

    // SetPreview (0xb81b80)
    using SetPreviewFn = void(__thiscall *)(void *, const char *);
    const char *inputs[] = {
        nullptr,
        "xyz",
        nullptr,
        "longer_than_fifteen_bytes_hairtone_preview",
        nullptr,
        "",
        "another_heap_allocated_hairtone_preview_name",
        "tiny",
    };
    for (const char *s : inputs) {
        OrigFn<SetPreviewFn>(0xb81b80)(origBuf, s);
        oursObj->SetPreview(s);
        CompareHairTone(ctx, "HairTone SetPreview", origBuf, oursBuf);
    }

    // Self-aliasing SetPreview(GetPreview())
    {
        const char *oSelf = CallFaceSlot<const char *>(origBuf, 0x78, 6);
        const char *nSelf = CallFaceSlot<const char *>(oursBuf, 0x78, 6);
        OrigFn<SetPreviewFn>(0xb81b80)(origBuf, oSelf);
        oursObj->SetPreview(nSelf);
        CompareHairTone(ctx, "HairTone SetPreview(self)", origBuf, oursBuf);
    }

    // SetProxy (0xb81c80 folded)
    using SetProxyFn = void(__thiscall *)(void *, const cGZPersistResourceKey *);
    const cGZPersistResourceKey k = MakeKey(0x01020304, 0x05060708, 0x090a0b0c, 0x0d0e0f10);
    OrigFn<SetProxyFn>(0xb81c80)(origBuf, &k);
    oursObj->SetProxy(k);
    CompareHairTone(ctx, "HairTone SetProxy", origBuf, oursBuf);

    DestroyOrigHairTone(origBuf);
    DestroyOursHairTone(oursBuf);
}

DIFF_TEST(cas_tone_entries_HairTone_WriteReadCopy, 0xb77070)
{
    svcfx::AllocatorScope allocScope;
    FakePersistSystem fakePersist = FakePersistSystem::Make();
    PersistSystemScope persistScope(&fakePersist);

    // 1. WriteToPropertySet (0xb77070): skinType == 3 ("hairtone") and skinType != 3 (no "type")
    for (int mode = 0; mode < 2; ++mode) {
        alignas(8) uint8_t origBuf[sizeof(cTSHairToneEntry)];
        alignas(8) uint8_t oursBuf[sizeof(cTSHairToneEntry)];
        BuildOrigHairTone(origBuf);
        auto *oursObj = BuildOursHairTone(oursBuf);
        auto *origObj = reinterpret_cast<cTSHairToneEntry *>(origBuf);

        origObj->mName = oursObj->mName = "HairToneWriteTest";
        origObj->mSkinType = oursObj->mSkinType = (mode == 0) ? 3u : 8u;
        origObj->mProxy = oursObj->mProxy = (mode == 0) ? MakeKey(0x11223344, 0x55667788, 0x99aabbcc, 0xddeeff00)
                                                        : MakeKey(0, 0, 0, 0);
        origObj->mPreview = oursObj->mPreview =
            (mode == 0) ? "hairtone_preview_long_heap_name" : "short_prev";

        FakePropertySet origProps;
        FakePropertySet oursProps;

        {
            AllocationCounter ac;
            CallFaceSlot<void, cIGZPropertySetString *, void *>(origBuf, 0, 28, &origProps, nullptr);
            int64_t origDelta = ac.Blocks();
            CallFaceSlot<void, cIGZPropertySetString *, void *>(oursBuf, 0, 28, &oursProps, nullptr);
            int64_t oursDelta = ac.Blocks() - origDelta;
            if (origDelta != oursDelta) {
                ctx.Fail("HairTone WriteToPropertySet mode=%d: alloc delta %lld != %lld", mode, origDelta, oursDelta);
            }
        }

        ComparePropEvents(ctx, mode == 0 ? "HairToneWriteA" : "HairToneWriteB", origProps.events, oursProps.events);
        CompareHairTone(ctx, mode == 0 ? "HairToneWriteA" : "HairToneWriteB", origBuf, oursBuf);

        DestroyOrigHairTone(origBuf);
        DestroyOursHairTone(oursBuf);
    }

    // 2. ReadFromPropertySet (0xb7e600):
    //    mode 0: both "preview" and "proxy" present
    //    mode 1: neither "preview" nor "proxy" present -> proxy falls back to *GetFamily()!
    for (int mode = 0; mode < 2; ++mode) {
        alignas(8) uint8_t origBuf[sizeof(cTSHairToneEntry)];
        alignas(8) uint8_t oursBuf[sizeof(cTSHairToneEntry)];
        BuildOrigHairTone(origBuf);
        auto *oursObj = BuildOursHairTone(oursBuf);
        auto *origObj = reinterpret_cast<cTSHairToneEntry *>(origBuf);

        origObj->mPreview = oursObj->mPreview = "existing_hair_preview";
        origObj->mProxy = oursObj->mProxy = MakeKey(0xaa, 0xbb, 0xcc, 0xdd);

        FakePropertySet origProps;
        FakePropertySet oursProps;
        origProps.PutString("name", "ReadHairTone");
        oursProps.PutString("name", "ReadHairTone");
        origProps.PutString("family", "11112222-3333-4444-5555-666677778888");
        oursProps.PutString("family", "11112222-3333-4444-5555-666677778888");
        if (mode == 0) {
            origProps.PutString("preview", "loaded_hairtone_preview_heap_string");
            oursProps.PutString("preview", "loaded_hairtone_preview_heap_string");
            origProps.PutString("proxy", "aabbccdd-1122-3344-5566-77889900aabb");
            oursProps.PutString("proxy", "aabbccdd-1122-3344-5566-77889900aabb");
        }

        {
            AllocationCounter ac;
            CallFaceSlot<void, cIGZPropertySetString *, void *, cIGZPersistDBSegment *>(origBuf, 0, 29, &origProps,
                                                                                        nullptr, nullptr);
            int64_t origDelta = ac.Blocks();
            CallFaceSlot<void, cIGZPropertySetString *, void *, cIGZPersistDBSegment *>(oursBuf, 0, 29, &oursProps,
                                                                                        nullptr, nullptr);
            int64_t oursDelta = ac.Blocks() - origDelta;
            if (origDelta != oursDelta) {
                ctx.Fail("HairTone ReadFromPropertySet mode=%d: alloc delta %lld != %lld", mode, origDelta, oursDelta);
            }
        }

        ComparePropEvents(ctx, mode == 0 ? "HairToneReadBoth" : "HairToneReadFallback", origProps.events,
                          oursProps.events);
        CompareHairTone(ctx, mode == 0 ? "HairToneReadBoth" : "HairToneReadFallback", origBuf, oursBuf);

        DestroyOrigHairTone(origBuf);
        DestroyOursHairTone(oursBuf);
    }

    // 3. CopyFrom (0xb75df0): matching cTSHairToneEntry, non-matching cTSSkinBase, and self-copy
    {
        alignas(8) uint8_t origDst[sizeof(cTSHairToneEntry)];
        alignas(8) uint8_t oursDst[sizeof(cTSHairToneEntry)];
        BuildOrigHairTone(origDst);
        auto *oursDstObj = BuildOursHairTone(oursDst);

        // 3a. Matching cTSHairToneEntry source
        cTSHairToneEntry src;
        src.mRefCount = 5;
        src.mName = "SrcHairTone";
        src.mFamily = MakeKey(1, 2, 3, 4);
        src.mProxy = MakeKey(0x10, 0x20, 0x30, 0x40);
        src.mPreview = "copied_hairtone_preview_heap_string";

        CallFaceSlot<void, cITSSkinEntryBase *>(origDst, 0, 31, static_cast<cITSSkinEntryBase *>(&src));
        if (src.mRefCount != 5) ctx.Fail("HairTone CopyFrom(orig) leaked source refcount: %u", src.mRefCount);
        CallFaceSlot<void, cITSSkinEntryBase *>(oursDst, 0, 31, static_cast<cITSSkinEntryBase *>(&src));
        if (src.mRefCount != 5) ctx.Fail("HairTone CopyFrom(ours) leaked source refcount: %u", src.mRefCount);
        CompareHairTone(ctx, "HairTone CopyFrom(match)", origDst, oursDst);

        // 3b. Non-matching cTSSkinBase source (QI for cITSHairToneEntry returns false; mProxy/mPreview preserved)
        cTSSkinBase baseSrc;
        baseSrc.mRefCount = 3;
        baseSrc.mName = "BaseOnlySource";
        CallFaceSlot<void, cITSSkinEntryBase *>(origDst, 0, 31, static_cast<cITSSkinEntryBase *>(&baseSrc));
        CallFaceSlot<void, cITSSkinEntryBase *>(oursDst, 0, 31, static_cast<cITSSkinEntryBase *>(&baseSrc));
        if (baseSrc.mRefCount != 3) ctx.Fail("HairTone CopyFrom(base) changed source refcount: %u", baseSrc.mRefCount);
        CompareHairTone(ctx, "HairTone CopyFrom(base)", origDst, oursDst);

        // 3c. Self-copy
        reinterpret_cast<cTSHairToneEntry *>(origDst)->mRefCount = 2;
        oursDstObj->mRefCount = 2;
        CallFaceSlot<void, cITSSkinEntryBase *>(origDst, 0, 31,
                                                static_cast<cITSSkinEntryBase *>(
                                                    reinterpret_cast<cTSHairToneEntry *>(origDst)));
        CallFaceSlot<void, cITSSkinEntryBase *>(oursDst, 0, 31, static_cast<cITSSkinEntryBase *>(oursDstObj));
        CompareHairTone(ctx, "HairTone CopyFrom(self)", origDst, oursDst);

        DestroyOrigHairTone(origDst);
        DestroyOursHairTone(oursDst);
    }
}

} // namespace
