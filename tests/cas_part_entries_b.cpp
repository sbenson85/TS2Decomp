// Differential tests for nTSCASCore::cTSPartNeutralEntry and nTSCASCore::cTSPartRegionMaskEntry
// (4-face MI standalone-shape subclasses of nTSCASCore::cTSSkinBase).
//
// Coverage summary:
//   - REGISTER_VT_PAIRS for all 8 faces:
//       cTSPartNeutralEntry:    0xe89c48/+0, 0xe89ccc/+4, 0xe89ce0/+8, 0xe89cf8/+0x78
//       cTSPartRegionMaskEntry: 0xe89d10/+0, 0xe89d94/+4, 0xe89da8/+8, 0xe89dc0/+0x78
//   - cTSPartNeutralEntry: ctor (0xb72150, narrowing skips unwritten 3B padding at +0x19..+0x1b in cTSSkinBase),
//     dtor (0xb72a90), deleting dtor slot 30 (0xb73070), adapters with trap vtables, all 4 faces & all vtable slots
//     (including QI 0xb7bb40 + adjustor thunks 0xb7bb71/0xb7bb79/0xb7bb81, +0x78 slots GetSkinEntryBase/GetShapeKey),
//     WriteToPropertySet (0xb78700), shared ReadFromPropertySet (0xb7fd40), CopyFrom (0xb76360).
//   - cTSPartRegionMaskEntry: ctor (0xb721c0, narrowing skips unwritten 3B padding at +0x19..+0x1b in cTSSkinBase),
//     dtor (0xb72ab0), deleting dtor slot 30 (0xb730a0), adapters with trap vtables, all 4 faces & all vtable slots
//     (including QI 0xb7bb90 + adjustor thunks 0xb7bbc1/0xb7bbc9/0xb7bbd1, +0x78 slots GetSkinEntryBase/GetShapeKey/
//     GetFamily), WriteToPropertySet (0xb78820), shared ReadFromPropertySet (0xb7fd40), CopyFrom (0xb763e0).

#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSPartNeutralEntry.h"
#include "cas/cTSPartRegionMaskEntry.h"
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
using nTSCASCore::cITSPartNeutralEntry;
using nTSCASCore::cITSPartRegionMaskEntry;
using nTSCASCore::cITSSkinEntryBase;
using nTSCASCore::cTSPartNeutralEntry;
using nTSCASCore::cTSPartNeutralEntryAdapters;
using nTSCASCore::cTSPartRegionMaskEntry;
using nTSCASCore::cTSPartRegionMaskEntryAdapters;
using nTSCASCore::cTSSkinBase;
using nTSCASCore::ResourceKeyVector;

template <size_t FaceOffset> const void *PartNeutralOwnVTable()
{
    static const cTSPartNeutralEntry probe;
    const void *vt = nullptr;
    std::memcpy(&vt, reinterpret_cast<const uint8_t *>(&probe) + FaceOffset, sizeof(vt));
    return vt;
}

template <size_t FaceOffset> const void *PartRegionMaskOwnVTable()
{
    static const cTSPartRegionMaskEntry probe;
    const void *vt = nullptr;
    std::memcpy(&vt, reinterpret_cast<const uint8_t *>(&probe) + FaceOffset, sizeof(vt));
    return vt;
}

const vtpair::Entry kPartEntryVtPairs[] = {
    {"cTSPartNeutralEntry", cTSPartNeutralEntry::kPrimaryVTable, &PartNeutralOwnVTable<0>},
    {"cTSPartNeutralEntry+4", cTSPartNeutralEntry::kBinableVTable, &PartNeutralOwnVTable<4>},
    {"cTSPartNeutralEntry+8", cTSPartNeutralEntry::kSelfDescribingVTable, &PartNeutralOwnVTable<8>},
    {"cTSPartNeutralEntry+120", cTSPartNeutralEntry::kPartNeutralVTable, &PartNeutralOwnVTable<0x78>},
    {"cTSPartRegionMaskEntry", cTSPartRegionMaskEntry::kPrimaryVTable, &PartRegionMaskOwnVTable<0>},
    {"cTSPartRegionMaskEntry+4", cTSPartRegionMaskEntry::kBinableVTable, &PartRegionMaskOwnVTable<4>},
    {"cTSPartRegionMaskEntry+8", cTSPartRegionMaskEntry::kSelfDescribingVTable, &PartRegionMaskOwnVTable<8>},
    {"cTSPartRegionMaskEntry+120", cTSPartRegionMaskEntry::kPartRegionMaskVTable, &PartRegionMaskOwnVTable<0x78>},
};
REGISTER_VT_PAIRS(kPartEntryVtPairs);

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

void *BuildOrigPartNeutral(void *mem)
{
    using Fn = void *(__thiscall *)(void *);
    return OrigFn<Fn>(0xb72150)(mem);
}

void DestroyOrigPartNeutral(void *mem)
{
    using Fn = void(__thiscall *)(void *);
    OrigFn<Fn>(0xb72a90)(mem);
}

cTSPartNeutralEntry *BuildOursPartNeutral(void *mem) { return ::new (mem) cTSPartNeutralEntry; }

void DestroyOursPartNeutral(void *mem)
{
    static_cast<cTSPartNeutralEntry *>(mem)->cTSPartNeutralEntry::~cTSPartNeutralEntry();
}

void *BuildOrigPartRegionMask(void *mem)
{
    using Fn = void *(__thiscall *)(void *);
    return OrigFn<Fn>(0xb721c0)(mem);
}

void DestroyOrigPartRegionMask(void *mem)
{
    using Fn = void(__thiscall *)(void *);
    OrigFn<Fn>(0xb72ab0)(mem);
}

cTSPartRegionMaskEntry *BuildOursPartRegionMask(void *mem) { return ::new (mem) cTSPartRegionMaskEntry; }

void DestroyOursPartRegionMask(void *mem)
{
    static_cast<cTSPartRegionMaskEntry *>(mem)->cTSPartRegionMaskEntry::~cTSPartRegionMaskEntry();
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

template <class T>
void ComparePartEntry(difftest::Context &ctx, const char *label, const void *origMem, const void *oursMem)
{
    for (unsigned f = 0; f < 4; ++f) {
        const uint32_t ow = shape::Word(origMem, kFaceOffsets[f]);
        const uint32_t nw = shape::Word(oursMem, kFaceOffsets[f]);
        if (!vtpair::Same(ow, nw)) {
            ctx.Fail("%s: face +%u vtable mismatch orig=0x%08x ours=0x%08x", label, kFaceOffsets[f], ow, nw);
            return;
        }
    }
    const auto *o = static_cast<const T *>(origMem);
    const auto *n = static_cast<const T *>(oursMem);
    CompareSkinBaseFields(ctx, label, o, n);
    if (!SameKey(o->mShapeKey, n->mShapeKey)) {
        ctx.Fail("%s: mShapeKey mismatch", label);
    }
}

void CompareKeyVectors(difftest::Context &ctx, const char *label, const ResourceKeyVector &a,
                       const ResourceKeyVector &b)
{
    if (a.size() != b.size()) {
        ctx.Fail("%s: keyList size %zu != %zu", label, a.size(), b.size());
        return;
    }
    for (size_t i = 0; i < a.size(); ++i) {
        if (!SameKey(a[i], b[i])) {
            ctx.Fail("%s: keyList[%zu] mismatch", label, i);
            return;
        }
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
            ctx.Fail("%s: event[%zu] mismatch (orig key='%s' kind=%d u32=%u str='%s' vs ours key='%s' kind=%d u32=%u "
                     "str='%s')",
                     label, i, a[i].key.c_str(), static_cast<int>(a[i].kind), a[i].u32Val, a[i].strVal.c_str(),
                     b[i].key.c_str(), static_cast<int>(b[i].kind), b[i].u32Val, b[i].strVal.c_str());
            return;
        }
    }
}

// ============================================================================
// Tests: nTSCASCore::cTSPartNeutralEntry
// ============================================================================

DIFF_TEST(cas_part_entries_b_PartNeutral_CtorDtor, 0xb72150)
{
    std::mt19937 rng(0x261218a1);
    for (int trial = 0; trial < 4; ++trial) {
        alignas(8) uint8_t origBuf[sizeof(cTSPartNeutralEntry)];
        alignas(8) uint8_t oursBuf[sizeof(cTSPartNeutralEntry)];
        for (size_t i = 0; i < sizeof(origBuf); ++i) {
            uint8_t b = static_cast<uint8_t>(rng());
            origBuf[i] = b;
            oursBuf[i] = b;
        }
        void *ro = BuildOrigPartNeutral(origBuf);
        cTSPartNeutralEntry *rn = BuildOursPartNeutral(oursBuf);
        if (ro != origBuf || rn != reinterpret_cast<cTSPartNeutralEntry *>(oursBuf)) {
            ctx.Fail("PartNeutral ctor return ptr mismatch");
            return;
        }
        ComparePartEntry<cTSPartNeutralEntry>(ctx, "PartNeutral ctor", origBuf, oursBuf);

        // Populate heap mName on odd trials to test heap-free path in dtor
        if (trial % 2 == 1) {
            const char *longName = "part_neutral_long_heap_allocated_entry_name";
            reinterpret_cast<cTSPartNeutralEntry *>(origBuf)->mName = longName;
            rn->mName = longName;
            ComparePartEntry<cTSPartNeutralEntry>(ctx, "PartNeutral pre-dtor", origBuf, oursBuf);
        }

        auto oFrees = RecordFrees([&] { DestroyOrigPartNeutral(origBuf); });
        auto nFrees = RecordFrees([&] { DestroyOursPartNeutral(oursBuf); });
        if (oFrees != nFrees) {
            ctx.Fail("PartNeutral dtor trial %d: free sizes mismatch (%zu vs %zu)", trial, oFrees.size(),
                     nFrees.size());
            return;
        }
    }

    // Deleting destructor slot 30 (0xb73070): flags=0 (destruct only) and flags=1 (destruct + free 0x8c)
    for (uint32_t flags : {0u, 1u}) {
        void *om = ::operator new(sizeof(cTSPartNeutralEntry));
        void *nm = ::operator new(sizeof(cTSPartNeutralEntry));
        BuildOrigPartNeutral(om);
        auto *no = BuildOursPartNeutral(nm);
        static_cast<cTSPartNeutralEntry *>(om)->mName = "part_neutral_deleting_dtor_heap_name";
        no->mName = "part_neutral_deleting_dtor_heap_name";

        void *oRet = nullptr;
        void *nRet = nullptr;
        auto oFrees = RecordFrees([&] { oRet = CallFaceSlot<void *, uint32_t>(om, 0, 30, flags); });
        auto nFrees = RecordFrees([&] { nRet = CallFaceSlot<void *, uint32_t>(nm, 0, 30, flags); });

        if (oRet != om || nRet != nm) ctx.Fail("PartNeutral deleting dtor flags=%u ret ptr mismatch", flags);
        if (oFrees != nFrees) ctx.Fail("PartNeutral deleting dtor flags=%u free sizes mismatch", flags);
        if (flags == 0) {
            ::operator delete(om, sizeof(cTSPartNeutralEntry));
            ::operator delete(nm, sizeof(cTSPartNeutralEntry));
        }
    }

    // Adapters: Construct + Destruct (with trap vtables installed to prove Destruct never dispatches virtually)
    {
        alignas(8) uint8_t adBuf[sizeof(cTSPartNeutralEntry)];
        cTSPartNeutralEntry *ad =
            cTSPartNeutralEntryAdapters::Construct(reinterpret_cast<cTSPartNeutralEntry *>(adBuf), nullptr);
        if (ad != reinterpret_cast<cTSPartNeutralEntry *>(adBuf)) {
            ctx.Fail("PartNeutral Construct adapter return ptr mismatch");
            return;
        }
        ad->mName = "adapter_part_neutral_heap_name_for_dtor";
        static uint32_t trapHits = 0;
        trapHits = 0;
        void *trapVt[32];
        for (void *&slot : trapVt) slot = shape::TrapFor<shape::Count<trapHits>>(0);
        for (uint32_t faceOff : kFaceOffsets) shape::VTableAt(ad, faceOff) = trapVt;
        auto frees = RecordFrees([&] { cTSPartNeutralEntryAdapters::Destruct(ad, nullptr); });
        if (trapHits != 0) {
            ctx.Fail("PartNeutral Destruct adapter dispatched virtually (%u trap hits)", trapHits);
        }
        if (frees.empty()) {
            ctx.Fail("PartNeutral Destruct adapter did not free heap mName");
        }
    }
}

DIFF_TEST(cas_part_entries_b_PartNeutral_AllVTableSlots, 0xb7bb40)
{
    alignas(8) uint8_t origBuf[sizeof(cTSPartNeutralEntry)];
    alignas(8) uint8_t oursBuf[sizeof(cTSPartNeutralEntry)];
    BuildOrigPartNeutral(origBuf);
    auto *oursObj = BuildOursPartNeutral(oursBuf);
    auto *origObj = reinterpret_cast<cTSPartNeutralEntry *>(origBuf);

    origObj->mFamily = oursObj->mFamily = MakeKey(0x11112222, 0x33334444, 0x55556666, 0x77778888);
    origObj->mShapeKey = oursObj->mShapeKey = MakeKey(0x12340001, 0x56780002, 0x9abc0003, 0xdef00004);
    origObj->mName = oursObj->mName = "PartNeutralName";

    // QueryInterface across all 4 faces (+0 0xb7bb40, +4 0xb7bb71, +8 0xb7bb79, +0x78 0xb7bb81)
    const uint32_t iids[] = {
        cTSSkinBase::kUnknownIid,
        cTSSkinBase::kPersistResourceIid,
        cITSSkinEntryBase::kInterfaceId,
        nTSCASCore::cITSBinableResource::kInterfaceId,
        cTSSkinBase::kSelfDescribingIid,
        cITSPartNeutralEntry::kInterfaceId,
        cITSPartRegionMaskEntry::kInterfaceId, // unknown to PartNeutral -> false
        0x12345678u,                           // unknown -> false
    };
    for (uint32_t faceOff : kFaceOffsets) {
        for (uint32_t iid : iids) {
            void *oOut = reinterpret_cast<void *>(0xdeadbeef);
            void *nOut = reinterpret_cast<void *>(0xdeadbeef);
            const bool oRes = CallFaceSlot<bool, uint32_t, void **>(origBuf, faceOff, 0, iid, &oOut);
            const bool nRes = CallFaceSlot<bool, uint32_t, void **>(oursBuf, faceOff, 0, iid, &nOut);
            if (oRes != nRes) {
                ctx.Fail("PartNeutral QI face+%u iid=0x%08x: %d != %d", faceOff, iid, oRes, nRes);
                return;
            }
            if (oRes) {
                const ptrdiff_t oDelta = static_cast<uint8_t *>(oOut) - origBuf;
                const ptrdiff_t nDelta = static_cast<uint8_t *>(nOut) - oursBuf;
                if (oDelta != nDelta) {
                    ctx.Fail("PartNeutral QI face+%u iid=0x%08x: offset %td != %td", faceOff, iid, oDelta, nDelta);
                    return;
                }
            } else if (oOut != nOut) {
                ctx.Fail("PartNeutral QI face+%u iid=0x%08x: out modified differently", faceOff, iid);
                return;
            }
            ComparePartEntry<cTSPartNeutralEntry>(ctx, "PartNeutral QI", origBuf, oursBuf);
        }
    }

    // AddRef / Release (refcount > 1) via all 4 faces
    for (uint32_t faceOff : kFaceOffsets) {
        const uint32_t oAdd = CallFaceSlot<uint32_t>(origBuf, faceOff, 1);
        const uint32_t nAdd = CallFaceSlot<uint32_t>(oursBuf, faceOff, 1);
        if (oAdd != nAdd) ctx.Fail("PartNeutral AddRef face+%u: %u != %u", faceOff, oAdd, nAdd);

        const uint32_t oRel = CallFaceSlot<uint32_t>(origBuf, faceOff, 2);
        const uint32_t nRel = CallFaceSlot<uint32_t>(oursBuf, faceOff, 2);
        if (oRel != nRel) ctx.Fail("PartNeutral Release face+%u: %u != %u", faceOff, oRel, nRel);
    }

    // +0x78 slot 3: GetSkinEntryBase (0x2b6ed0)
    {
        auto *oBase = CallFaceSlot<cITSSkinEntryBase *>(origBuf, 0x78, 3);
        auto *nBase = CallFaceSlot<cITSSkinEntryBase *>(oursBuf, 0x78, 3);
        if (reinterpret_cast<uint8_t *>(oBase) != origBuf || reinterpret_cast<uint8_t *>(nBase) != oursBuf) {
            ctx.Fail("PartNeutral +0x78 slot 3 GetSkinEntryBase pointer mismatch");
        }
    }

    // +0x78 slot 4: GetShapeKey (0x18ea60)
    {
        auto *oKey = CallFaceSlot<const cGZPersistResourceKey *>(origBuf, 0x78, 4);
        auto *nKey = CallFaceSlot<const cGZPersistResourceKey *>(oursBuf, 0x78, 4);
        if (!SameKey(*oKey, *nKey) || (reinterpret_cast<const uint8_t *>(oKey) - origBuf) != 0x7c ||
            (reinterpret_cast<const uint8_t *>(nKey) - oursBuf) != 0x7c) {
            ctx.Fail("PartNeutral +0x78 slot 4 GetShapeKey mismatch");
        }
    }

    DestroyOrigPartNeutral(origBuf);
    DestroyOursPartNeutral(oursBuf);

    // Release -> delete via +0x78 face
    {
        void *om = ::operator new(sizeof(cTSPartNeutralEntry));
        void *nm = ::operator new(sizeof(cTSPartNeutralEntry));
        BuildOrigPartNeutral(om);
        auto *no = BuildOursPartNeutral(nm);
        static_cast<cTSPartNeutralEntry *>(om)->mRefCount = 1;
        no->mRefCount = 1;

        uint32_t oRet = 0;
        uint32_t nRet = 0;
        auto oFrees = RecordFrees([&] { oRet = CallFaceSlot<uint32_t>(om, 0x78, 2); });
        auto nFrees = RecordFrees([&] { nRet = CallFaceSlot<uint32_t>(nm, 0x78, 2); });
        if (oRet != 0 || nRet != 0 || oFrees != nFrees) {
            ctx.Fail("PartNeutral Release(+0x78) delete mismatch");
        }
    }
}

DIFF_TEST(cas_part_entries_b_PartNeutral_WriteReadCopy, 0xb78700)
{
    svcfx::AllocatorScope allocScope;
    FakePersistSystem fakePersist = FakePersistSystem::Make();
    PersistSystemScope persistScope(&fakePersist);

    // 1. WriteToPropertySet (0xb78700):
    //    mode 0: skinType==6 ("faceneutral"), non-null keyList with pre-existing keys (appends new key)
    //    mode 1: skinType==6 ("faceneutral"), non-null keyList containing shape key (returns existing nonzero index)
    //    mode 2: skinType!=6 (no "type" written), null context (returns 0)
    for (int mode = 0; mode < 3; ++mode) {
        alignas(8) uint8_t origBuf[sizeof(cTSPartNeutralEntry)];
        alignas(8) uint8_t oursBuf[sizeof(cTSPartNeutralEntry)];
        BuildOrigPartNeutral(origBuf);
        auto *oursObj = BuildOursPartNeutral(oursBuf);
        auto *origObj = reinterpret_cast<cTSPartNeutralEntry *>(origBuf);

        const cGZPersistResourceKey shapeKey = MakeKey(0xac506764, 0x1c0532fa, 0x44445555, 0x00000001);
        origObj->mName = oursObj->mName = "PartNeutralWriteTest";
        origObj->mSkinType = oursObj->mSkinType = (mode == 2) ? 9u : 6u;
        origObj->mShapeKey = oursObj->mShapeKey = shapeKey;

        ResourceKeyVector origKeys;
        ResourceKeyVector oursKeys;
        if (mode == 0 || mode == 1) {
            origKeys.push_back(MakeKey(1, 2, 3, 4));
            oursKeys.push_back(MakeKey(1, 2, 3, 4));
            if (mode == 1) {
                origKeys.push_back(shapeKey);
                oursKeys.push_back(shapeKey);
            }
        }
        void *origCtx = (mode == 2) ? nullptr : static_cast<void *>(&origKeys);
        void *oursCtx = (mode == 2) ? nullptr : static_cast<void *>(&oursKeys);

        FakePropertySet origProps;
        FakePropertySet oursProps;

        {
            AllocationCounter ac;
            CallFaceSlot<void, cIGZPropertySetString *, void *>(origBuf, 0, 28, &origProps, origCtx);
            int64_t origDelta = ac.Blocks();
            CallFaceSlot<void, cIGZPropertySetString *, void *>(oursBuf, 0, 28, &oursProps, oursCtx);
            int64_t oursDelta = ac.Blocks() - origDelta;
            if (origDelta != oursDelta) {
                ctx.Fail("PartNeutral WriteToPropertySet mode=%d: alloc delta %lld != %lld", mode, origDelta,
                         oursDelta);
            }
        }

        ComparePropEvents(ctx, "PartNeutralWrite", origProps.events, oursProps.events);
        CompareKeyVectors(ctx, "PartNeutralWrite", origKeys, oursKeys);
        ComparePartEntry<cTSPartNeutralEntry>(ctx, "PartNeutralWrite", origBuf, oursBuf);

        DestroyOrigPartNeutral(origBuf);
        DestroyOursPartNeutral(oursBuf);
    }

    // 2. ReadFromPropertySet (0xb7fd40):
    //    mode 0: legacy path ("shaperestypeid" present) -> ReadResourceKeyFromPropertySet("shape")
    //    mode 1: indexed path, in-bounds index 1
    //    mode 2: indexed path, out-of-bounds index == keyList.size() (mShapeKey preserved)
    //    mode 3: indexed path, "shapekeyidx" absent (mShapeKey preserved)
    //    mode 4: null context, "shaperestypeid" absent (early return, mShapeKey preserved)
    for (int mode = 0; mode < 5; ++mode) {
        alignas(8) uint8_t origBuf[sizeof(cTSPartNeutralEntry)];
        alignas(8) uint8_t oursBuf[sizeof(cTSPartNeutralEntry)];
        BuildOrigPartNeutral(origBuf);
        auto *oursObj = BuildOursPartNeutral(oursBuf);
        auto *origObj = reinterpret_cast<cTSPartNeutralEntry *>(origBuf);

        const cGZPersistResourceKey sentinel = MakeKey(0xfeed0001, 0xfeed0002, 0xfeed0003, 0xfeed0004);
        origObj->mShapeKey = oursObj->mShapeKey = sentinel;

        ResourceKeyVector keys;
        keys.push_back(MakeKey(0x10, 0x20, 0x30, 0x40));
        keys.push_back(MakeKey(0x50, 0x60, 0x70, 0x80));

        FakePropertySet origProps;
        FakePropertySet oursProps;
        origProps.PutString("name", "ReadPartNeutral");
        oursProps.PutString("name", "ReadPartNeutral");
        if (mode == 0) {
            origProps.PutUint("shaperestypeid", 0xac506764u);
            oursProps.PutUint("shaperestypeid", 0xac506764u);
            origProps.PutUint("shapegroupid", 0x1c0532fau);
            oursProps.PutUint("shapegroupid", 0x1c0532fau);
            origProps.PutUint("shapeid", 0x778899aau);
            oursProps.PutUint("shapeid", 0x778899aau);
        } else if (mode == 1) {
            origProps.PutUint("shapekeyidx", 1u);
            oursProps.PutUint("shapekeyidx", 1u);
        } else if (mode == 2) {
            origProps.PutUint("shapekeyidx", 2u);
            oursProps.PutUint("shapekeyidx", 2u);
        }
        void *ctxPtr = (mode == 4) ? nullptr : static_cast<void *>(&keys);

        {
            AllocationCounter ac;
            CallFaceSlot<void, cIGZPropertySetString *, void *, cIGZPersistDBSegment *>(origBuf, 0, 29, &origProps,
                                                                                        ctxPtr, nullptr);
            int64_t origDelta = ac.Blocks();
            CallFaceSlot<void, cIGZPropertySetString *, void *, cIGZPersistDBSegment *>(oursBuf, 0, 29, &oursProps,
                                                                                        ctxPtr, nullptr);
            int64_t oursDelta = ac.Blocks() - origDelta;
            if (origDelta != oursDelta) {
                ctx.Fail("PartNeutral ReadFromPropertySet mode=%d: alloc delta %lld != %lld", mode, origDelta,
                         oursDelta);
            }
        }

        ComparePropEvents(ctx, "PartNeutralRead", origProps.events, oursProps.events);
        ComparePartEntry<cTSPartNeutralEntry>(ctx, "PartNeutralRead", origBuf, oursBuf);

        DestroyOrigPartNeutral(origBuf);
        DestroyOursPartNeutral(oursBuf);
    }

    // 3. CopyFrom (0xb76360): matching cTSPartNeutralEntry, cTSSkinBase, cTSPartRegionMaskEntry, and self-copy
    {
        alignas(8) uint8_t origDst[sizeof(cTSPartNeutralEntry)];
        alignas(8) uint8_t oursDst[sizeof(cTSPartNeutralEntry)];
        BuildOrigPartNeutral(origDst);
        auto *oursDstObj = BuildOursPartNeutral(oursDst);

        // 3a. Matching cTSPartNeutralEntry source (original-built source for original oracle, ours for ours)
        alignas(8) uint8_t origSrcBuf[sizeof(cTSPartNeutralEntry)];
        BuildOrigPartNeutral(origSrcBuf);
        auto *origSrc = reinterpret_cast<cTSPartNeutralEntry *>(origSrcBuf);
        origSrc->mRefCount = 5;
        origSrc->mName = "SrcPartNeutral";
        origSrc->mFamily = MakeKey(1, 2, 3, 4);
        origSrc->mShapeKey = MakeKey(0xaa, 0xbb, 0xcc, 0xdd);

        cTSPartNeutralEntry oursSrc;
        oursSrc.mRefCount = 5;
        oursSrc.mName = "SrcPartNeutral";
        oursSrc.mFamily = MakeKey(1, 2, 3, 4);
        oursSrc.mShapeKey = MakeKey(0xaa, 0xbb, 0xcc, 0xdd);

        CallFaceSlot<void, cITSSkinEntryBase *>(origDst, 0, 31, static_cast<cITSSkinEntryBase *>(origSrc));
        if (origSrc->mRefCount != 5)
            ctx.Fail("PartNeutral CopyFrom(orig) leaked source refcount: %u", origSrc->mRefCount);
        CallFaceSlot<void, cITSSkinEntryBase *>(oursDst, 0, 31, static_cast<cITSSkinEntryBase *>(&oursSrc));
        if (oursSrc.mRefCount != 5)
            ctx.Fail("PartNeutral CopyFrom(ours) leaked source refcount: %u", oursSrc.mRefCount);
        ComparePartEntry<cTSPartNeutralEntry>(ctx, "PartNeutral CopyFrom(match)", origDst, oursDst);
        DestroyOrigPartNeutral(origSrcBuf);

        // 3b. Non-matching cTSSkinBase source (QI fails; mShapeKey preserved)
        cTSSkinBase baseSrc;
        baseSrc.mRefCount = 3;
        baseSrc.mName = "BaseOnlySource";
        CallFaceSlot<void, cITSSkinEntryBase *>(origDst, 0, 31, static_cast<cITSSkinEntryBase *>(&baseSrc));
        CallFaceSlot<void, cITSSkinEntryBase *>(oursDst, 0, 31, static_cast<cITSSkinEntryBase *>(&baseSrc));
        if (baseSrc.mRefCount != 3) ctx.Fail("PartNeutral CopyFrom(base) changed refcount: %u", baseSrc.mRefCount);
        ComparePartEntry<cTSPartNeutralEntry>(ctx, "PartNeutral CopyFrom(base)", origDst, oursDst);

        // 3c. Non-matching cTSPartRegionMaskEntry source (QI for cITSPartNeutralEntry fails; mShapeKey preserved)
        cTSPartRegionMaskEntry otherSrc;
        otherSrc.mRefCount = 4;
        otherSrc.mShapeKey = MakeKey(9, 9, 9, 9);
        CallFaceSlot<void, cITSSkinEntryBase *>(origDst, 0, 31, static_cast<cITSSkinEntryBase *>(&otherSrc));
        CallFaceSlot<void, cITSSkinEntryBase *>(oursDst, 0, 31, static_cast<cITSSkinEntryBase *>(&otherSrc));
        if (otherSrc.mRefCount != 4) ctx.Fail("PartNeutral CopyFrom(other) changed refcount: %u", otherSrc.mRefCount);
        ComparePartEntry<cTSPartNeutralEntry>(ctx, "PartNeutral CopyFrom(other)", origDst, oursDst);

        // 3d. Self-copy
        reinterpret_cast<cTSPartNeutralEntry *>(origDst)->mRefCount = 2;
        oursDstObj->mRefCount = 2;
        CallFaceSlot<void, cITSSkinEntryBase *>(
            origDst, 0, 31, static_cast<cITSSkinEntryBase *>(reinterpret_cast<cTSPartNeutralEntry *>(origDst)));
        CallFaceSlot<void, cITSSkinEntryBase *>(oursDst, 0, 31, static_cast<cITSSkinEntryBase *>(oursDstObj));
        ComparePartEntry<cTSPartNeutralEntry>(ctx, "PartNeutral CopyFrom(self)", origDst, oursDst);

        DestroyOrigPartNeutral(origDst);
        DestroyOursPartNeutral(oursDst);
    }
}

// ============================================================================
// Tests: nTSCASCore::cTSPartRegionMaskEntry
// ============================================================================

DIFF_TEST(cas_part_entries_b_PartRegionMask_CtorDtor, 0xb721c0)
{
    std::mt19937 rng(0x261218b2);
    for (int trial = 0; trial < 4; ++trial) {
        alignas(8) uint8_t origBuf[sizeof(cTSPartRegionMaskEntry)];
        alignas(8) uint8_t oursBuf[sizeof(cTSPartRegionMaskEntry)];
        for (size_t i = 0; i < sizeof(origBuf); ++i) {
            uint8_t b = static_cast<uint8_t>(rng());
            origBuf[i] = b;
            oursBuf[i] = b;
        }
        void *ro = BuildOrigPartRegionMask(origBuf);
        cTSPartRegionMaskEntry *rn = BuildOursPartRegionMask(oursBuf);
        if (ro != origBuf || rn != reinterpret_cast<cTSPartRegionMaskEntry *>(oursBuf)) {
            ctx.Fail("PartRegionMask ctor return ptr mismatch");
            return;
        }
        ComparePartEntry<cTSPartRegionMaskEntry>(ctx, "PartRegionMask ctor", origBuf, oursBuf);

        // Populate heap mName on odd trials to test heap-free path in dtor
        if (trial % 2 == 1) {
            const char *longName = "part_region_mask_long_heap_allocated_entry_name";
            reinterpret_cast<cTSPartRegionMaskEntry *>(origBuf)->mName = longName;
            rn->mName = longName;
            ComparePartEntry<cTSPartRegionMaskEntry>(ctx, "PartRegionMask pre-dtor", origBuf, oursBuf);
        }

        auto oFrees = RecordFrees([&] { DestroyOrigPartRegionMask(origBuf); });
        auto nFrees = RecordFrees([&] { DestroyOursPartRegionMask(oursBuf); });
        if (oFrees != nFrees) {
            ctx.Fail("PartRegionMask dtor trial %d: free sizes mismatch (%zu vs %zu)", trial, oFrees.size(),
                     nFrees.size());
            return;
        }
    }

    // Deleting destructor slot 30 (0xb730a0): flags=0 (destruct only) and flags=1 (destruct + free 0x8c)
    for (uint32_t flags : {0u, 1u}) {
        void *om = ::operator new(sizeof(cTSPartRegionMaskEntry));
        void *nm = ::operator new(sizeof(cTSPartRegionMaskEntry));
        BuildOrigPartRegionMask(om);
        auto *no = BuildOursPartRegionMask(nm);
        static_cast<cTSPartRegionMaskEntry *>(om)->mName = "part_region_mask_deleting_dtor_heap_name";
        no->mName = "part_region_mask_deleting_dtor_heap_name";

        void *oRet = nullptr;
        void *nRet = nullptr;
        auto oFrees = RecordFrees([&] { oRet = CallFaceSlot<void *, uint32_t>(om, 0, 30, flags); });
        auto nFrees = RecordFrees([&] { nRet = CallFaceSlot<void *, uint32_t>(nm, 0, 30, flags); });

        if (oRet != om || nRet != nm) ctx.Fail("PartRegionMask deleting dtor flags=%u ret ptr mismatch", flags);
        if (oFrees != nFrees) ctx.Fail("PartRegionMask deleting dtor flags=%u free sizes mismatch", flags);
        if (flags == 0) {
            ::operator delete(om, sizeof(cTSPartRegionMaskEntry));
            ::operator delete(nm, sizeof(cTSPartRegionMaskEntry));
        }
    }

    // Adapters: Construct + Destruct (with trap vtables installed to prove Destruct never dispatches virtually)
    {
        alignas(8) uint8_t adBuf[sizeof(cTSPartRegionMaskEntry)];
        cTSPartRegionMaskEntry *ad =
            cTSPartRegionMaskEntryAdapters::Construct(reinterpret_cast<cTSPartRegionMaskEntry *>(adBuf), nullptr);
        if (ad != reinterpret_cast<cTSPartRegionMaskEntry *>(adBuf)) {
            ctx.Fail("PartRegionMask Construct adapter return ptr mismatch");
            return;
        }
        ad->mName = "adapter_part_region_mask_heap_name_for_dtor";
        static uint32_t trapHits = 0;
        trapHits = 0;
        void *trapVt[32];
        for (void *&slot : trapVt) slot = shape::TrapFor<shape::Count<trapHits>>(0);
        for (uint32_t faceOff : kFaceOffsets) shape::VTableAt(ad, faceOff) = trapVt;
        auto frees = RecordFrees([&] { cTSPartRegionMaskEntryAdapters::Destruct(ad, nullptr); });
        if (trapHits != 0) {
            ctx.Fail("PartRegionMask Destruct adapter dispatched virtually (%u trap hits)", trapHits);
        }
        if (frees.empty()) {
            ctx.Fail("PartRegionMask Destruct adapter did not free heap mName");
        }
    }
}

DIFF_TEST(cas_part_entries_b_PartRegionMask_AllVTableSlots, 0xb7bb90)
{
    alignas(8) uint8_t origBuf[sizeof(cTSPartRegionMaskEntry)];
    alignas(8) uint8_t oursBuf[sizeof(cTSPartRegionMaskEntry)];
    BuildOrigPartRegionMask(origBuf);
    auto *oursObj = BuildOursPartRegionMask(oursBuf);
    auto *origObj = reinterpret_cast<cTSPartRegionMaskEntry *>(origBuf);

    origObj->mFamily = oursObj->mFamily = MakeKey(0x22223333, 0x44445555, 0x66667777, 0x88889999);
    origObj->mShapeKey = oursObj->mShapeKey = MakeKey(0xdead0001, 0xbeef0002, 0xcafe0003, 0xbabe0004);
    origObj->mName = oursObj->mName = "PartRegionMaskName";

    // QueryInterface across all 4 faces (+0 0xb7bb90, +4 0xb7bbc1, +8 0xb7bbc9, +0x78 0xb7bbd1)
    const uint32_t iids[] = {
        cTSSkinBase::kUnknownIid,
        cTSSkinBase::kPersistResourceIid,
        cITSSkinEntryBase::kInterfaceId,
        nTSCASCore::cITSBinableResource::kInterfaceId,
        cTSSkinBase::kSelfDescribingIid,
        cITSPartRegionMaskEntry::kInterfaceId,
        cITSPartNeutralEntry::kInterfaceId, // unknown to PartRegionMask -> false
        0x12345678u,                        // unknown -> false
    };
    for (uint32_t faceOff : kFaceOffsets) {
        for (uint32_t iid : iids) {
            void *oOut = reinterpret_cast<void *>(0xdeadbeef);
            void *nOut = reinterpret_cast<void *>(0xdeadbeef);
            const bool oRes = CallFaceSlot<bool, uint32_t, void **>(origBuf, faceOff, 0, iid, &oOut);
            const bool nRes = CallFaceSlot<bool, uint32_t, void **>(oursBuf, faceOff, 0, iid, &nOut);
            if (oRes != nRes) {
                ctx.Fail("PartRegionMask QI face+%u iid=0x%08x: %d != %d", faceOff, iid, oRes, nRes);
                return;
            }
            if (oRes) {
                const ptrdiff_t oDelta = static_cast<uint8_t *>(oOut) - origBuf;
                const ptrdiff_t nDelta = static_cast<uint8_t *>(nOut) - oursBuf;
                if (oDelta != nDelta) {
                    ctx.Fail("PartRegionMask QI face+%u iid=0x%08x: offset %td != %td", faceOff, iid, oDelta, nDelta);
                    return;
                }
            } else if (oOut != nOut) {
                ctx.Fail("PartRegionMask QI face+%u iid=0x%08x: out modified differently", faceOff, iid);
                return;
            }
            ComparePartEntry<cTSPartRegionMaskEntry>(ctx, "PartRegionMask QI", origBuf, oursBuf);
        }
    }

    // AddRef / Release (refcount > 1) via all 4 faces
    for (uint32_t faceOff : kFaceOffsets) {
        const uint32_t oAdd = CallFaceSlot<uint32_t>(origBuf, faceOff, 1);
        const uint32_t nAdd = CallFaceSlot<uint32_t>(oursBuf, faceOff, 1);
        if (oAdd != nAdd) ctx.Fail("PartRegionMask AddRef face+%u: %u != %u", faceOff, oAdd, nAdd);

        const uint32_t oRel = CallFaceSlot<uint32_t>(origBuf, faceOff, 2);
        const uint32_t nRel = CallFaceSlot<uint32_t>(oursBuf, faceOff, 2);
        if (oRel != nRel) ctx.Fail("PartRegionMask Release face+%u: %u != %u", faceOff, oRel, nRel);
    }

    // +0x78 slot 3: GetSkinEntryBase (0x2b6ed0)
    {
        auto *oBase = CallFaceSlot<cITSSkinEntryBase *>(origBuf, 0x78, 3);
        auto *nBase = CallFaceSlot<cITSSkinEntryBase *>(oursBuf, 0x78, 3);
        if (reinterpret_cast<uint8_t *>(oBase) != origBuf || reinterpret_cast<uint8_t *>(nBase) != oursBuf) {
            ctx.Fail("PartRegionMask +0x78 slot 3 GetSkinEntryBase pointer mismatch");
        }
    }

    // +0x78 slot 4: GetShapeKey (0x18ea60)
    {
        auto *oKey = CallFaceSlot<const cGZPersistResourceKey *>(origBuf, 0x78, 4);
        auto *nKey = CallFaceSlot<const cGZPersistResourceKey *>(oursBuf, 0x78, 4);
        if (!SameKey(*oKey, *nKey) || (reinterpret_cast<const uint8_t *>(oKey) - origBuf) != 0x7c ||
            (reinterpret_cast<const uint8_t *>(nKey) - oursBuf) != 0x7c) {
            ctx.Fail("PartRegionMask +0x78 slot 4 GetShapeKey mismatch");
        }
    }

    // +0x78 slot 5: GetFamily (adjustor thunk 0xb77065 -> 0x238ec0) and +0 slot 17
    {
        auto *oFam = CallFaceSlot<const cGZPersistResourceKey *>(origBuf, 0x78, 5);
        auto *nFam = CallFaceSlot<const cGZPersistResourceKey *>(oursBuf, 0x78, 5);
        if (!SameKey(*oFam, *nFam) || (reinterpret_cast<const uint8_t *>(oFam) - origBuf) != 0x58 ||
            (reinterpret_cast<const uint8_t *>(nFam) - oursBuf) != 0x58) {
            ctx.Fail("PartRegionMask +0x78 slot 5 GetFamily mismatch");
        }
        auto *oFam0 = CallFaceSlot<const cGZPersistResourceKey *>(origBuf, 0, 17);
        auto *nFam0 = CallFaceSlot<const cGZPersistResourceKey *>(oursBuf, 0, 17);
        if (oFam0 != oFam || nFam0 != nFam) {
            ctx.Fail("PartRegionMask +0 slot 17 GetFamily mismatch");
        }
    }

    DestroyOrigPartRegionMask(origBuf);
    DestroyOursPartRegionMask(oursBuf);

    // Release -> delete via +0x78 face
    {
        void *om = ::operator new(sizeof(cTSPartRegionMaskEntry));
        void *nm = ::operator new(sizeof(cTSPartRegionMaskEntry));
        BuildOrigPartRegionMask(om);
        auto *no = BuildOursPartRegionMask(nm);
        static_cast<cTSPartRegionMaskEntry *>(om)->mRefCount = 1;
        no->mRefCount = 1;

        uint32_t oRet = 0;
        uint32_t nRet = 0;
        auto oFrees = RecordFrees([&] { oRet = CallFaceSlot<uint32_t>(om, 0x78, 2); });
        auto nFrees = RecordFrees([&] { nRet = CallFaceSlot<uint32_t>(nm, 0x78, 2); });
        if (oRet != 0 || nRet != 0 || oFrees != nFrees) {
            ctx.Fail("PartRegionMask Release(+0x78) delete mismatch");
        }
    }
}

DIFF_TEST(cas_part_entries_b_PartRegionMask_WriteReadCopy, 0xb78820)
{
    svcfx::AllocatorScope allocScope;
    FakePersistSystem fakePersist = FakePersistSystem::Make();
    PersistSystemScope persistScope(&fakePersist);

    // 1. WriteToPropertySet (0xb78820):
    //    mode 0: skinType==7 ("faceregion"), non-null keyList with pre-existing keys (appends new key)
    //    mode 1: skinType==7 ("faceregion"), non-null keyList containing shape key (returns existing nonzero index)
    //    mode 2: skinType!=7 (no "type" written), null context (returns 0)
    for (int mode = 0; mode < 3; ++mode) {
        alignas(8) uint8_t origBuf[sizeof(cTSPartRegionMaskEntry)];
        alignas(8) uint8_t oursBuf[sizeof(cTSPartRegionMaskEntry)];
        BuildOrigPartRegionMask(origBuf);
        auto *oursObj = BuildOursPartRegionMask(oursBuf);
        auto *origObj = reinterpret_cast<cTSPartRegionMaskEntry *>(origBuf);

        const cGZPersistResourceKey shapeKey = MakeKey(0xac506764, 0x1c0532fa, 0x66667777, 0x00000002);
        origObj->mName = oursObj->mName = "PartRegionMaskWriteTest";
        origObj->mSkinType = oursObj->mSkinType = (mode == 2) ? 9u : 7u;
        origObj->mShapeKey = oursObj->mShapeKey = shapeKey;

        ResourceKeyVector origKeys;
        ResourceKeyVector oursKeys;
        if (mode == 0 || mode == 1) {
            origKeys.push_back(MakeKey(10, 20, 30, 40));
            oursKeys.push_back(MakeKey(10, 20, 30, 40));
            if (mode == 1) {
                origKeys.push_back(shapeKey);
                oursKeys.push_back(shapeKey);
            }
        }
        void *origCtx = (mode == 2) ? nullptr : static_cast<void *>(&origKeys);
        void *oursCtx = (mode == 2) ? nullptr : static_cast<void *>(&oursKeys);

        FakePropertySet origProps;
        FakePropertySet oursProps;

        {
            AllocationCounter ac;
            CallFaceSlot<void, cIGZPropertySetString *, void *>(origBuf, 0, 28, &origProps, origCtx);
            int64_t origDelta = ac.Blocks();
            CallFaceSlot<void, cIGZPropertySetString *, void *>(oursBuf, 0, 28, &oursProps, oursCtx);
            int64_t oursDelta = ac.Blocks() - origDelta;
            if (origDelta != oursDelta) {
                ctx.Fail("PartRegionMask WriteToPropertySet mode=%d: alloc delta %lld != %lld", mode, origDelta,
                         oursDelta);
            }
        }

        ComparePropEvents(ctx, "PartRegionMaskWrite", origProps.events, oursProps.events);
        CompareKeyVectors(ctx, "PartRegionMaskWrite", origKeys, oursKeys);
        ComparePartEntry<cTSPartRegionMaskEntry>(ctx, "PartRegionMaskWrite", origBuf, oursBuf);

        DestroyOrigPartRegionMask(origBuf);
        DestroyOursPartRegionMask(oursBuf);
    }

    // 2. ReadFromPropertySet (0xb7fd40): all 5 modes on cTSPartRegionMaskEntry
    for (int mode = 0; mode < 5; ++mode) {
        alignas(8) uint8_t origBuf[sizeof(cTSPartRegionMaskEntry)];
        alignas(8) uint8_t oursBuf[sizeof(cTSPartRegionMaskEntry)];
        BuildOrigPartRegionMask(origBuf);
        auto *oursObj = BuildOursPartRegionMask(oursBuf);
        auto *origObj = reinterpret_cast<cTSPartRegionMaskEntry *>(origBuf);

        const cGZPersistResourceKey sentinel = MakeKey(0xcafe0001, 0xcafe0002, 0xcafe0003, 0xcafe0004);
        origObj->mShapeKey = oursObj->mShapeKey = sentinel;

        ResourceKeyVector keys;
        keys.push_back(MakeKey(0x11, 0x22, 0x33, 0x44));
        keys.push_back(MakeKey(0x55, 0x66, 0x77, 0x88));

        FakePropertySet origProps;
        FakePropertySet oursProps;
        origProps.PutString("name", "ReadPartRegionMask");
        oursProps.PutString("name", "ReadPartRegionMask");
        if (mode == 0) {
            origProps.PutUint("shaperestypeid", 0xac506764u);
            oursProps.PutUint("shaperestypeid", 0xac506764u);
            origProps.PutUint("shapegroupid", 0x1c0532fau);
            oursProps.PutUint("shapegroupid", 0x1c0532fau);
            origProps.PutUint("shapeid", 0x11223344u);
            oursProps.PutUint("shapeid", 0x11223344u);
        } else if (mode == 1) {
            origProps.PutUint("shapekeyidx", 1u);
            oursProps.PutUint("shapekeyidx", 1u);
        } else if (mode == 2) {
            origProps.PutUint("shapekeyidx", 2u);
            oursProps.PutUint("shapekeyidx", 2u);
        }
        void *ctxPtr = (mode == 4) ? nullptr : static_cast<void *>(&keys);

        {
            AllocationCounter ac;
            CallFaceSlot<void, cIGZPropertySetString *, void *, cIGZPersistDBSegment *>(origBuf, 0, 29, &origProps,
                                                                                        ctxPtr, nullptr);
            int64_t origDelta = ac.Blocks();
            CallFaceSlot<void, cIGZPropertySetString *, void *, cIGZPersistDBSegment *>(oursBuf, 0, 29, &oursProps,
                                                                                        ctxPtr, nullptr);
            int64_t oursDelta = ac.Blocks() - origDelta;
            if (origDelta != oursDelta) {
                ctx.Fail("PartRegionMask ReadFromPropertySet mode=%d: alloc delta %lld != %lld", mode, origDelta,
                         oursDelta);
            }
        }

        ComparePropEvents(ctx, "PartRegionMaskRead", origProps.events, oursProps.events);
        ComparePartEntry<cTSPartRegionMaskEntry>(ctx, "PartRegionMaskRead", origBuf, oursBuf);

        DestroyOrigPartRegionMask(origBuf);
        DestroyOursPartRegionMask(oursBuf);
    }

    // 3. CopyFrom (0xb763e0): matching cTSPartRegionMaskEntry, cTSSkinBase, cTSPartNeutralEntry, and self-copy
    {
        alignas(8) uint8_t origDst[sizeof(cTSPartRegionMaskEntry)];
        alignas(8) uint8_t oursDst[sizeof(cTSPartRegionMaskEntry)];
        BuildOrigPartRegionMask(origDst);
        auto *oursDstObj = BuildOursPartRegionMask(oursDst);

        // 3a. Matching cTSPartRegionMaskEntry source (original-built source for original oracle, ours for ours)
        alignas(8) uint8_t origSrcBuf[sizeof(cTSPartRegionMaskEntry)];
        BuildOrigPartRegionMask(origSrcBuf);
        auto *origSrc = reinterpret_cast<cTSPartRegionMaskEntry *>(origSrcBuf);
        origSrc->mRefCount = 5;
        origSrc->mName = "SrcPartRegionMask";
        origSrc->mFamily = MakeKey(5, 6, 7, 8);
        origSrc->mShapeKey = MakeKey(0x11, 0x22, 0x33, 0x44);

        cTSPartRegionMaskEntry oursSrc;
        oursSrc.mRefCount = 5;
        oursSrc.mName = "SrcPartRegionMask";
        oursSrc.mFamily = MakeKey(5, 6, 7, 8);
        oursSrc.mShapeKey = MakeKey(0x11, 0x22, 0x33, 0x44);

        CallFaceSlot<void, cITSSkinEntryBase *>(origDst, 0, 31, static_cast<cITSSkinEntryBase *>(origSrc));
        if (origSrc->mRefCount != 5)
            ctx.Fail("PartRegionMask CopyFrom(orig) leaked source refcount: %u", origSrc->mRefCount);
        CallFaceSlot<void, cITSSkinEntryBase *>(oursDst, 0, 31, static_cast<cITSSkinEntryBase *>(&oursSrc));
        if (oursSrc.mRefCount != 5)
            ctx.Fail("PartRegionMask CopyFrom(ours) leaked source refcount: %u", oursSrc.mRefCount);
        ComparePartEntry<cTSPartRegionMaskEntry>(ctx, "PartRegionMask CopyFrom(match)", origDst, oursDst);
        DestroyOrigPartRegionMask(origSrcBuf);

        // 3b. Non-matching cTSSkinBase source (QI fails; mShapeKey preserved)
        cTSSkinBase baseSrc;
        baseSrc.mRefCount = 3;
        baseSrc.mName = "BaseOnlySource";
        CallFaceSlot<void, cITSSkinEntryBase *>(origDst, 0, 31, static_cast<cITSSkinEntryBase *>(&baseSrc));
        CallFaceSlot<void, cITSSkinEntryBase *>(oursDst, 0, 31, static_cast<cITSSkinEntryBase *>(&baseSrc));
        if (baseSrc.mRefCount != 3) ctx.Fail("PartRegionMask CopyFrom(base) changed refcount: %u", baseSrc.mRefCount);
        ComparePartEntry<cTSPartRegionMaskEntry>(ctx, "PartRegionMask CopyFrom(base)", origDst, oursDst);

        // 3c. Non-matching cTSPartNeutralEntry source (QI for cITSPartRegionMaskEntry fails; mShapeKey preserved)
        cTSPartNeutralEntry otherSrc;
        otherSrc.mRefCount = 4;
        otherSrc.mShapeKey = MakeKey(8, 8, 8, 8);
        CallFaceSlot<void, cITSSkinEntryBase *>(origDst, 0, 31, static_cast<cITSSkinEntryBase *>(&otherSrc));
        CallFaceSlot<void, cITSSkinEntryBase *>(oursDst, 0, 31, static_cast<cITSSkinEntryBase *>(&otherSrc));
        if (otherSrc.mRefCount != 4)
            ctx.Fail("PartRegionMask CopyFrom(other) changed refcount: %u", otherSrc.mRefCount);
        ComparePartEntry<cTSPartRegionMaskEntry>(ctx, "PartRegionMask CopyFrom(other)", origDst, oursDst);

        // 3d. Self-copy
        reinterpret_cast<cTSPartRegionMaskEntry *>(origDst)->mRefCount = 2;
        oursDstObj->mRefCount = 2;
        CallFaceSlot<void, cITSSkinEntryBase *>(
            origDst, 0, 31, static_cast<cITSSkinEntryBase *>(reinterpret_cast<cTSPartRegionMaskEntry *>(origDst)));
        CallFaceSlot<void, cITSSkinEntryBase *>(oursDst, 0, 31, static_cast<cITSSkinEntryBase *>(oursDstObj));
        ComparePartEntry<cTSPartRegionMaskEntry>(ctx, "PartRegionMask CopyFrom(self)", origDst, oursDst);

        DestroyOrigPartRegionMask(origDst);
        DestroyOursPartRegionMask(oursDst);
    }
}

} // namespace
