// Differential tests for nTSCASCore::cTSSkinMaterialOverride (single-face standalone-shape) and
// nTSCASCore::cTSMeshOverlayEntry (4-face MI standalone-shape subclass of cTSSkinBase), plus
// nTSCASCore::FindOrAddResourceKey (0xb7ae80).
//
// Coverage summary:
//   - REGISTER_VT_PAIRS for all 5 faces (cTSSkinMaterialOverride 0xe89b78; cTSMeshOverlayEntry 0xe8a2fc/+0,
//     0xe8a380/+4, 0xe8a394/+8, 0xe8a3ac/+0x78).
//   - cTSSkinMaterialOverride: ctor (0xb72730), dtor (0xb72d50), deleting dtor slot 6 (0xb73150), all 7 vtable slots
//     (0xb7bd40, 0xb740d0, 0xb81510, 0x147a30, 0x15e820, folded 0xb81760), SetSubset (0xb81cf0), folded SetResourceKey
//     (0xb81cb0), CopyFrom (0xb76790).
//   - FindOrAddResourceKey (0xb7ae80): null vector, append, dedup across all 4 key dwords, reallocation growth.
//   - cTSMeshOverlayEntry: ctor (0xb71e40, narrowing skips unwritten struct padding at +0x19..+0x1b and +0xa2..+0xa3),
//     dtor (0xb72980), deleting dtor slot 30 (0xb72fb0), all 4 faces & all vtable slots (including QI 0xb7b9f0 +
//     adjustor thunks 0xb7ba21/0xb7ba29/0xb7ba31, +0x78 slots 0xb74900/0x1547e0/0xb82180/0xb7af00/0xb7af10/0xb7af20),
//     non-virtual setters (0xb81780, 0xb81a50, 0xb81a70, 0xb81c90, 0xb81cc0, folded 0x4a71d0/0x739a30),
//     AddMaterialOverride (0xb73f30), WriteToPropertySet (0xb77240), ReadFromPropertySet (0xb7e730), CopyFrom (0xb75e80).

#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSSkinMaterialOverride.h"
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "gz/cGZAny.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZString.h"
#include "logging_property_set.h"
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
#include <vector>

namespace {

using difftest::AllocationCounter;
using difftest::FreeRecorder;
using nTSCASCore::cITSMeshOverlayEntry;
using nTSCASCore::cITSSkinEntryBase;
using nTSCASCore::cITSSkinMaterialOverride;
using nTSCASCore::cTSMeshOverlayEntry;
using nTSCASCore::cTSMeshOverlayEntryAdapters;
using nTSCASCore::cTSSkinBase;
using nTSCASCore::cTSSkinMaterialOverride;
using nTSCASCore::cTSSkinMaterialOverrideAdapters;
using nTSCASCore::FindOrAddResourceKey;
using nTSCASCore::MaterialOverrideList;
using nTSCASCore::ResourceKeyVector;

const void *MatOverrideOwnVTable()
{
    static const cTSSkinMaterialOverride probe;
    const void *vt = nullptr;
    std::memcpy(&vt, &probe, sizeof(vt));
    return vt;
}

template <size_t FaceOffset> const void *MeshOverlayOwnVTable()
{
    static const cTSMeshOverlayEntry probe;
    const void *vt = nullptr;
    std::memcpy(&vt, reinterpret_cast<const uint8_t *>(&probe) + FaceOffset, sizeof(vt));
    return vt;
}

const vtpair::Entry kMeshOverlayVtPairs[] = {
    {"cTSSkinMaterialOverride", cTSSkinMaterialOverride::kPrimaryVTable, &MatOverrideOwnVTable},
    {"cTSMeshOverlayEntry", cTSMeshOverlayEntry::kPrimaryVTable, &MeshOverlayOwnVTable<0>},
    {"cTSMeshOverlayEntry+4", cTSMeshOverlayEntry::kBinableVTable, &MeshOverlayOwnVTable<4>},
    {"cTSMeshOverlayEntry+8", cTSMeshOverlayEntry::kSelfDescribingVTable, &MeshOverlayOwnVTable<8>},
    {"cTSMeshOverlayEntry+120", cTSMeshOverlayEntry::kMeshOverlayVTable, &MeshOverlayOwnVTable<0x78>},
};
REGISTER_VT_PAIRS(kMeshOverlayVtPairs);

constexpr uint32_t kOverlayFaceOffsets[4] = {0, 4, 8, 0x78};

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

// ---- Original / ours builders ----

void *BuildOrigOverride(void *mem)
{
    using Fn = void *(__thiscall *)(void *);
    return OrigFn<Fn>(0xb72730)(mem);
}

void DestroyOrigOverride(void *mem)
{
    using Fn = void(__thiscall *)(void *);
    OrigFn<Fn>(0xb72d50)(mem);
}

cTSSkinMaterialOverride *BuildOursOverride(void *mem) { return ::new (mem) cTSSkinMaterialOverride; }

void DestroyOursOverride(void *mem)
{
    static_cast<cTSSkinMaterialOverride *>(mem)->cTSSkinMaterialOverride::~cTSSkinMaterialOverride();
}

void *BuildOrigOverlay(void *mem)
{
    using Fn = void *(__thiscall *)(void *);
    return OrigFn<Fn>(0xb71e40)(mem);
}

void DestroyOrigOverlay(void *mem)
{
    using Fn = void(__thiscall *)(void *);
    OrigFn<Fn>(0xb72980)(mem);
}

cTSMeshOverlayEntry *BuildOursOverlay(void *mem) { return ::new (mem) cTSMeshOverlayEntry; }

void DestroyOursOverlay(void *mem)
{
    static_cast<cTSMeshOverlayEntry *>(mem)->cTSMeshOverlayEntry::~cTSMeshOverlayEntry();
}

// ---- Comparators ----

void CompareOverride(difftest::Context &ctx, const char *label, const void *origMem, const void *oursMem)
{
    const uint32_t ow = shape::Word(origMem, 0);
    const uint32_t nw = shape::Word(oursMem, 0);
    if (!vtpair::Same(ow, nw)) {
        ctx.Fail("%s: vtable mismatch orig=0x%08x ours=0x%08x", label, ow, nw);
        return;
    }
    const auto *o = static_cast<const cTSSkinMaterialOverride *>(origMem);
    const auto *n = static_cast<const cTSSkinMaterialOverride *>(oursMem);
    if (o->mShape != n->mShape) ctx.Fail("%s: mShape %u != %u", label, o->mShape, n->mShape);
    if (o->mSubset != n->mSubset) ctx.Fail("%s: mSubset '%s' != '%s'", label, o->mSubset.c_str(), n->mSubset.c_str());
    if (!SameKey(o->mResourceKey, n->mResourceKey)) ctx.Fail("%s: mResourceKey mismatch", label);
    if (o->mRefCount != n->mRefCount) ctx.Fail("%s: mRefCount %u != %u", label, o->mRefCount, n->mRefCount);
}

void CompareOverlay(difftest::Context &ctx, const char *label, const void *origMem, const void *oursMem)
{
    for (unsigned f = 0; f < 4; ++f) {
        const uint32_t ow = shape::Word(origMem, kOverlayFaceOffsets[f]);
        const uint32_t nw = shape::Word(oursMem, kOverlayFaceOffsets[f]);
        if (!vtpair::Same(ow, nw)) {
            ctx.Fail("%s: face +%u vtable mismatch orig=0x%08x ours=0x%08x", label, kOverlayFaceOffsets[f], ow, nw);
            return;
        }
    }
    const auto *o = static_cast<const cTSMeshOverlayEntry *>(origMem);
    const auto *n = static_cast<const cTSMeshOverlayEntry *>(oursMem);

    // cTSSkinBase fields (skipping unwritten padding at +0x19..+0x1b)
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

    // cTSMeshOverlayEntry fields (skipping unwritten padding at +0xa2..+0xa3)
    if (!SameKey(o->mSkinTone, n->mSkinTone)) ctx.Fail("%s: mSkinTone mismatch", label);
    if (!SameKey(o->mHairTone, n->mHairTone)) ctx.Fail("%s: mHairTone mismatch", label);
    if (o->mBin != n->mBin) ctx.Fail("%s: mBin 0x%x != 0x%x", label, o->mBin, n->mBin);
    if (o->mCategory != n->mCategory) ctx.Fail("%s: mCategory 0x%x != 0x%x", label, o->mCategory, n->mCategory);
    if (o->mCoatColor != n->mCoatColor) ctx.Fail("%s: mCoatColor 0x%x != 0x%x", label, o->mCoatColor, n->mCoatColor);
    if (o->mSubtype != n->mSubtype) ctx.Fail("%s: mSubtype 0x%x != 0x%x", label, o->mSubtype, n->mSubtype);
    if (!SameKey(o->mResourceKey, n->mResourceKey)) ctx.Fail("%s: mResourceKey mismatch", label);
    if (!SameKey(o->mShapeKey, n->mShapeKey)) ctx.Fail("%s: mShapeKey mismatch", label);
    if (!SameKey(o->mMaskResourceKey, n->mMaskResourceKey)) ctx.Fail("%s: mMaskResourceKey mismatch", label);
    if (!SameKey(o->mMaskShapeKey, n->mMaskShapeKey)) ctx.Fail("%s: mMaskShapeKey mismatch", label);

    if (o->mOverrides.size() != n->mOverrides.size()) {
        ctx.Fail("%s: mOverrides.size %zu != %zu", label, o->mOverrides.size(), n->mOverrides.size());
        return;
    }
    for (size_t i = 0; i < o->mOverrides.size(); ++i) {
        cITSSkinMaterialOverride *oo = o->mOverrides[i].Get();
        cITSSkinMaterialOverride *no = n->mOverrides[i].Get();
        if ((oo == nullptr) != (no == nullptr)) {
            ctx.Fail("%s: mOverrides[%zu] null mismatch", label, i);
            continue;
        }
        if (oo != nullptr) {
            CompareOverride(ctx, label, oo, no);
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

    FakePropertySet() { events.reserve(128); }

    void PutUint(const char *k, uint32_t v)
    {
        FakePropEntry e{};
        e.typeId = gzany::kTypeUint32;
        e.u32Val = v;
        entries.push_back({k, e});
    }
    void PutSint(const char *k, int32_t v)
    {
        FakePropEntry e{};
        e.typeId = gzany::kTypeSint32;
        e.i32Val = v;
        entries.push_back({k, e});
    }
    void PutFloat(const char *k, float v)
    {
        FakePropEntry e{};
        e.typeId = gzany::kTypeFloat32;
        e.f32Val = v;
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
            ctx.Fail("%s: event[%zu] mismatch (orig key='%s' kind=%d vs ours key='%s' kind=%d)", label, i,
                     a[i].key.c_str(), static_cast<int>(a[i].kind), b[i].key.c_str(), static_cast<int>(b[i].kind));
            return;
        }
    }
}

// ---- Logging cITSSkinMaterialOverride fake ----

class LoggingOverrideSource : public cITSSkinMaterialOverride {
public:
    uint32_t shape = 42;
    std::string subset = "hair_alpha_long_subset_name_for_heap";
    bool returnNullSubset = false;
    cGZPersistResourceKey resourceKey = MakeKey(0x10203040, 0x50607080, 0x90a0b0c0, 0xd0e0f001);
    std::vector<uint32_t> callLog;

    LoggingOverrideSource() { callLog.reserve(8); }

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t GetShape() override
    {
        callLog.push_back(3);
        return shape;
    }
    const char *GetSubset() override
    {
        callLog.push_back(4);
        return returnNullSubset ? nullptr : subset.c_str();
    }
    cGZPersistResourceKey GetResourceKey() override
    {
        callLog.push_back(5);
        return resourceKey;
    }
};

// ---- Logging cITSSkinEntryBase + cITSMeshOverlayEntry fake for CopyFrom ----

class LoggingOverlaySource : public cITSSkinEntryBase, public cITSMeshOverlayEntry {
public:
    bool exposeOverlayIface = true;
    uint32_t refCount = 1;
    cGZPersistResourceKey key = MakeKey(0x11111111, 0x22222222, 0x33333333, 0x44444444);
    cGZPersistResourceKey creator = MakeKey(0, 0, 0, 0);
    cGZPersistResourceKey family = MakeKey(0xaaaa0001, 0xbbbb0002, 0xcccc0003, 0xdddd0004);
    uint32_t skinType = 5;
    std::string name = "OverlayCopySourceName";
    uint32_t version = 6;
    uint16_t product = 7;
    uint32_t age = 0x18;
    uint32_t gender = 2;
    uint32_t species = 1;
    uint32_t parts = 0x10;
    uint32_t petCoats = 0;
    float genetic = 0.5f;
    uint32_t flags = 3;
    int16_t priority = 12;

    uint32_t subtype = 99;
    cGZPersistResourceKey skinTone = MakeKey(0x01020304, 0x05060708, 0x090a0b0c, 0x0d0e0f10);
    cGZPersistResourceKey hairTone = MakeKey(0x11121314, 0x15161718, 0x191a1b1c, 0x1d1e1f20);
    uint32_t bin = 0x44556677;
    uint16_t category = 0x1234;
    uint32_t coatColor = 0x8899aabb;
    cGZPersistResourceKey resourceKey = MakeKey(0x21, 0x22, 0x23, 0x24);
    cGZPersistResourceKey shapeKey = MakeKey(0x31, 0x32, 0x33, 0x34);
    cGZPersistResourceKey maskResourceKey = MakeKey(0x41, 0x42, 0x43, 0x44);
    cGZPersistResourceKey maskShapeKey = MakeKey(0x51, 0x52, 0x53, 0x54);
    std::vector<cITSSkinMaterialOverride *> overrides;
    std::vector<uint32_t> callLog;

    LoggingOverlaySource() { callLog.reserve(64); }

    bool QueryInterface(uint32_t iid, void **out) override
    {
        callLog.push_back(0);
        if (exposeOverlayIface && iid == cITSMeshOverlayEntry::kInterfaceId) {
            *out = static_cast<cITSMeshOverlayEntry *>(this);
            AddRef();
            return true;
        }
        return false;
    }
    uint32_t AddRef() override { return ++refCount; }
    uint32_t Release() override { return --refCount; }

    cGZPersistResourceKey GetKey() override { return key; }
    bool SetKey(const cGZPersistResourceKey &) override { return false; }
    uint32_t GetType() override { return key.type; }
    uint32_t GetGroup() override { return key.group; }
    uint32_t GetInstance() override { return key.instance; }
    bool SetType(uint32_t) override { return false; }
    bool SetGroup(uint32_t) override { return false; }
    bool SetInstance(uint32_t) override { return false; }
    uint32_t GetRefCount() override { return refCount; }
    uint32_t GetSkinType() override { return skinType; }
    const char *GetName() override { return name.c_str(); }
    uint32_t GetVersion() override { return version; }
    uint16_t GetProduct() override { return product; }
    const cGZPersistResourceKey *GetCreator() override { return &creator; }
    const cGZPersistResourceKey *GetFamily() override { return &family; }
    bool IsCustomContent() override { return product == 0; }
    uint32_t GetAge() override { return age; }
    uint32_t GetGender() override { return gender; }
    uint32_t GetSpecies() override { return species; }
    uint32_t GetParts() override { return parts; }
    uint32_t GetPetCoats() override { return petCoats; }
    float GetGenetic() override { return genetic; }
    uint32_t GetFlags() override { return flags; }
    int16_t GetPriority() override { return priority; }
    void SetProduct(uint16_t) override {}
    void WriteToPropertySet(cIGZPropertySetString *, void *) override {}
    void ReadFromPropertySet(cIGZPropertySetString *, void *, cIGZPersistDBSegment *) override {}

    cITSSkinEntryBase *GetSkinEntryBase() override { return this; }
    uint32_t GetSubtype() override
    {
        callLog.push_back(104);
        return subtype;
    }
    uint32_t GetBin() override
    {
        callLog.push_back(106);
        return bin;
    }
    const cGZPersistResourceKey *GetSkinTone() override
    {
        callLog.push_back(107);
        return &skinTone;
    }
    const cGZPersistResourceKey *GetHairTone() override
    {
        callLog.push_back(108);
        return &hairTone;
    }
    uint32_t GetCoatColor() override
    {
        callLog.push_back(109);
        return coatColor;
    }
    uint16_t GetCategory() override
    {
        callLog.push_back(110);
        return category;
    }
    cGZPersistResourceKey GetResourceKey() override
    {
        callLog.push_back(111);
        return resourceKey;
    }
    cGZPersistResourceKey GetShapeKey() override
    {
        callLog.push_back(112);
        return shapeKey;
    }
    cGZPersistResourceKey GetMaskResourceKey() override
    {
        callLog.push_back(113);
        return maskResourceKey;
    }
    cGZPersistResourceKey GetMaskShapeKey() override
    {
        callLog.push_back(114);
        return maskShapeKey;
    }
    void GetMaterialOverrides(MaterialOverrideList &out) override
    {
        callLog.push_back(115);
        out.clear();
        for (auto *ov : overrides) out.push_back(ov);
    }
};

template <class Fn> std::vector<size_t> RecordFrees(Fn &&fn)
{
    size_t sizes[32]{};
    FreeRecorder rec;
    fn();
    rec.Stop();
    const size_t n = rec.SortedSizes(sizes, 32);
    return std::vector<size_t>(sizes, sizes + n);
}

// ---- Tests: cTSSkinMaterialOverride ----

DIFF_TEST(cas_skin_material_override_CtorDtor, 0xb72730)
{
    std::mt19937 rng(0x26121801);
    for (int trial = 0; trial < 8; ++trial) {
        alignas(8) uint8_t origBuf[sizeof(cTSSkinMaterialOverride)];
        alignas(8) uint8_t oursBuf[sizeof(cTSSkinMaterialOverride)];
        for (size_t i = 0; i < sizeof(origBuf); ++i) {
            uint8_t b = static_cast<uint8_t>(rng());
            origBuf[i] = b;
            oursBuf[i] = b;
        }
        void *ro = BuildOrigOverride(origBuf);
        cTSSkinMaterialOverride *rn = BuildOursOverride(oursBuf);
        if (ro != origBuf || rn != reinterpret_cast<cTSSkinMaterialOverride *>(oursBuf)) {
            ctx.Fail("ctor return pointer mismatch");
            return;
        }
        CompareOverride(ctx, "ctor", origBuf, oursBuf);

        // Destructor on SSO, heap, and >0x1000 big-alloc strings
        if (trial == 1) {
            static_cast<cTSSkinMaterialOverride *>(static_cast<void *>(origBuf))->mSubset = "short";
            rn->mSubset = "short";
        } else if (trial == 2) {
            std::string heapStr(48, 'x');
            static_cast<cTSSkinMaterialOverride *>(static_cast<void *>(origBuf))->mSubset = heapStr;
            rn->mSubset = heapStr;
        } else if (trial == 3) {
            std::string bigStr(5000, 'B');
            static_cast<cTSSkinMaterialOverride *>(static_cast<void *>(origBuf))->mSubset = bigStr;
            rn->mSubset = bigStr;
        }

        auto origFrees = RecordFrees([&] { DestroyOrigOverride(origBuf); });
        auto oursFrees = RecordFrees([&] { DestroyOursOverride(oursBuf); });
        if (origFrees != oursFrees) {
            ctx.Fail("dtor trial %d: free sizes mismatch (%zu vs %zu)", trial, origFrees.size(), oursFrees.size());
            return;
        }
    }

    // Deleting destructor slot 6 (0xb73150): flags=0 and flags=1
    for (uint32_t flags : {0u, 1u}) {
        void *origMem = ::operator new(sizeof(cTSSkinMaterialOverride));
        void *oursMem = ::operator new(sizeof(cTSSkinMaterialOverride));
        BuildOrigOverride(origMem);
        auto *oursObj = BuildOursOverride(oursMem);
        static_cast<cTSSkinMaterialOverride *>(origMem)->mSubset = "deleting_dtor_heap_string_test";
        oursObj->mSubset = "deleting_dtor_heap_string_test";

        void *ro = nullptr;
        void *rn = nullptr;
        auto origFrees = RecordFrees([&] { ro = CallFaceSlot<void *, uint32_t>(origMem, 0, 6, flags); });
        auto oursFrees = RecordFrees([&] { rn = CallFaceSlot<void *, uint32_t>(oursMem, 0, 6, flags); });

        if (ro != origMem || rn != oursMem) {
            ctx.Fail("deldtor flags=%u: return ptr mismatch", flags);
        }
        if (origFrees != oursFrees) {
            ctx.Fail("deldtor flags=%u: free sizes mismatch (%zu vs %zu)", flags, origFrees.size(), oursFrees.size());
        }
        if (flags == 0) {
            ::operator delete(origMem, sizeof(cTSSkinMaterialOverride));
            ::operator delete(oursMem, sizeof(cTSSkinMaterialOverride));
        }
    }
}

DIFF_TEST(cas_skin_material_override_AllVTableSlots, 0xb7bd40)
{
    alignas(8) uint8_t origBuf[sizeof(cTSSkinMaterialOverride)];
    alignas(8) uint8_t oursBuf[sizeof(cTSSkinMaterialOverride)];
    BuildOrigOverride(origBuf);
    auto *oursObj = BuildOursOverride(oursBuf);
    auto *origObj = static_cast<cTSSkinMaterialOverride *>(static_cast<void *>(origBuf));

    origObj->mShape = 0x13572468;
    oursObj->mShape = 0x13572468;
    origObj->mSubset = "subset_heap_value_longer_than_15";
    oursObj->mSubset = "subset_heap_value_longer_than_15";
    origObj->mResourceKey = MakeKey(0xaa11bb22, 0xcc33dd44, 0xee55ff66, 0x77889900);
    oursObj->mResourceKey = origObj->mResourceKey;

    // Slot 0: QueryInterface
    for (uint32_t iid : {0x00000001u, cITSSkinMaterialOverride::kInterfaceId, 0xdeadbeefu, 0u}) {
        void *oOut = reinterpret_cast<void *>(0x12345678);
        void *nOut = reinterpret_cast<void *>(0x12345678);
        bool orv = CallFaceSlot<bool, uint32_t, void **>(origBuf, 0, 0, iid, &oOut);
        bool nrv = CallFaceSlot<bool, uint32_t, void **>(oursBuf, 0, 0, iid, &nOut);
        if (orv != nrv) ctx.Fail("QI iid=0x%x: ret %d != %d", iid, orv, nrv);
        if (orv) {
            if (oOut != origBuf || nOut != oursBuf) ctx.Fail("QI iid=0x%x: out ptr mismatch", iid);
        } else {
            if (oOut != reinterpret_cast<void *>(0x12345678) || nOut != reinterpret_cast<void *>(0x12345678))
                ctx.Fail("QI iid=0x%x: out modified on failure", iid);
        }
        CompareOverride(ctx, "QI", origBuf, oursBuf);
    }

    // Slot 1: AddRef
    uint32_t oa = CallFaceSlot<uint32_t>(origBuf, 0, 1);
    uint32_t na = CallFaceSlot<uint32_t>(oursBuf, 0, 1);
    if (oa != na) ctx.Fail("AddRef: %u != %u", oa, na);

    // Slot 3: GetShape
    if (CallFaceSlot<uint32_t>(origBuf, 0, 3) != CallFaceSlot<uint32_t>(oursBuf, 0, 3))
        ctx.Fail("GetShape mismatch");

    // Slot 4: GetSubset (heap and SSO)
    if (std::strcmp(CallFaceSlot<const char *>(origBuf, 0, 4), CallFaceSlot<const char *>(oursBuf, 0, 4)) != 0)
        ctx.Fail("GetSubset heap mismatch");
    origObj->mSubset = "sso";
    oursObj->mSubset = "sso";
    if (std::strcmp(CallFaceSlot<const char *>(origBuf, 0, 4), CallFaceSlot<const char *>(oursBuf, 0, 4)) != 0)
        ctx.Fail("GetSubset SSO mismatch");

    // Slot 5: GetResourceKey (0xb81760 folded)
    cGZPersistResourceKey ok = CallFaceSlot<cGZPersistResourceKey>(origBuf, 0, 5);
    cGZPersistResourceKey nk = CallFaceSlot<cGZPersistResourceKey>(oursBuf, 0, 5);
    if (!SameKey(ok, nk)) ctx.Fail("GetResourceKey mismatch");

    DestroyOrigOverride(origBuf);
    DestroyOursOverride(oursBuf);

    // Slot 2: Release (decrement and delete paths: refcounts 3->2, 2->1, 1->0, 0->0)
    for (uint32_t startRef : {3u, 2u, 1u, 0u}) {
        void *om = ::operator new(sizeof(cTSSkinMaterialOverride));
        void *nm = ::operator new(sizeof(cTSSkinMaterialOverride));
        BuildOrigOverride(om);
        auto *no = BuildOursOverride(nm);
        auto *oo = static_cast<cTSSkinMaterialOverride *>(om);
        oo->mRefCount = startRef;
        no->mRefCount = startRef;

        uint32_t oRet = 0;
        uint32_t nRet = 0;
        auto oFrees = RecordFrees([&] { oRet = CallFaceSlot<uint32_t>(om, 0, 2); });
        auto nFrees = RecordFrees([&] { nRet = CallFaceSlot<uint32_t>(nm, 0, 2); });

        if (oRet != nRet) ctx.Fail("Release(%u): ret %u != %u", startRef, oRet, nRet);
        if (oFrees != nFrees) ctx.Fail("Release(%u): free sizes mismatch (%zu vs %zu)", startRef, oFrees.size(), nFrees.size());
        if (startRef >= 2) {
            CompareOverride(ctx, "Release", om, nm);
            DestroyOrigOverride(om);
            DestroyOursOverride(nm);
            ::operator delete(om, sizeof(cTSSkinMaterialOverride));
            ::operator delete(nm, sizeof(cTSSkinMaterialOverride));
        }
    }
}

DIFF_TEST(cas_skin_material_override_SettersAndCopyFrom, 0xb76790)
{
    alignas(8) uint8_t origBuf[sizeof(cTSSkinMaterialOverride)];
    alignas(8) uint8_t oursBuf[sizeof(cTSSkinMaterialOverride)];
    BuildOrigOverride(origBuf);
    auto *oursObj = BuildOursOverride(oursBuf);

    // SetSubset (0xb81cf0): SSO -> heap -> null -> empty -> heap -> SSO
    using SetSubsetFn = void(__thiscall *)(void *, const char *);
    const char *inputs[] = {"abc", "longer_than_fifteen_bytes_heap_alloc", nullptr, "", "another_heap_string_value",
                            "short", nullptr};
    for (const char *s : inputs) {
        OrigFn<SetSubsetFn>(0xb81cf0)(origBuf, s);
        oursObj->SetSubset(s);
        CompareOverride(ctx, "SetSubset", origBuf, oursBuf);
    }

    // SetResourceKey (0xb81cb0 folded)
    using SetKeyFn = void(__thiscall *)(void *, const cGZPersistResourceKey *);
    cGZPersistResourceKey k = MakeKey(0x01020304, 0x05060708, 0x090a0b0c, 0x0d0e0f10);
    OrigFn<SetKeyFn>(0xb81cb0)(origBuf, &k);
    oursObj->SetResourceKey(k);
    CompareOverride(ctx, "SetResourceKey", origBuf, oursBuf);

    // CopyFrom (0xb76790) with logging source (normal + null subset)
    using CopyFromFn = void(__thiscall *)(void *, cITSSkinMaterialOverride *);
    for (bool nullSub : {false, true}) {
        LoggingOverrideSource srcOrig;
        LoggingOverrideSource srcOurs;
        srcOrig.returnNullSubset = nullSub;
        srcOurs.returnNullSubset = nullSub;
        OrigFn<CopyFromFn>(0xb76790)(origBuf, &srcOrig);
        oursObj->CopyFrom(&srcOurs);
        CompareOverride(ctx, nullSub ? "CopyFrom(null)" : "CopyFrom", origBuf, oursBuf);
        if (srcOrig.callLog != srcOurs.callLog) {
            ctx.Fail("CopyFrom callLog mismatch");
        }
    }

    // Adapters: Construct / Destruct
    alignas(8) uint8_t adBuf[sizeof(cTSSkinMaterialOverride)];
    cTSSkinMaterialOverride *adObj = cTSSkinMaterialOverrideAdapters::Construct(
        reinterpret_cast<cTSSkinMaterialOverride *>(adBuf), nullptr);
    if (adObj != reinterpret_cast<cTSSkinMaterialOverride *>(adBuf)) ctx.Fail("Construct adapter ptr mismatch");
    adObj->SetSubset("adapter_heap_string_for_dtor_check");
    cTSSkinMaterialOverrideAdapters::Destruct(adObj, nullptr);

    DestroyOrigOverride(origBuf);
    DestroyOursOverride(oursBuf);
}

// ---- Tests: FindOrAddResourceKey (0xb7ae80) ----

DIFF_TEST(cas_mesh_overlay_entry_FindOrAddResourceKey, 0xb7ae80)
{
    svcfx::AllocatorScope allocScope;
    using OrigFindFn = uint32_t(__cdecl *)(const cGZPersistResourceKey *, ResourceKeyVector *);
    auto origFind = OrigFn<OrigFindFn>(0xb7ae80);

    // Null vector -> 0
    cGZPersistResourceKey k0 = MakeKey(1, 2, 3, 4);
    if (origFind(&k0, nullptr) != FindOrAddResourceKey(&k0, nullptr)) {
        ctx.Fail("FindOrAddResourceKey(nullptr) mismatch");
    }

    ResourceKeyVector origVec;
    ResourceKeyVector oursVec;

    const cGZPersistResourceKey seq[] = {
        MakeKey(0x10, 0x20, 0x30, 0x40),
        MakeKey(0x10, 0x20, 0x30, 0x40), // exact duplicate -> 0
        MakeKey(0x11, 0x20, 0x30, 0x40), // diff type -> 1
        MakeKey(0x10, 0x21, 0x30, 0x40), // diff group -> 2
        MakeKey(0x10, 0x20, 0x31, 0x40), // diff instance -> 3
        MakeKey(0x10, 0x20, 0x30, 0x41), // diff instanceHigh -> 4
        MakeKey(0x10, 0x20, 0x31, 0x40), // duplicate of index 3 -> 3
        MakeKey(0xaa, 0xbb, 0xcc, 0xdd), // 5
        MakeKey(0x01, 0x02, 0x03, 0x04), // 6
        MakeKey(0x05, 0x06, 0x07, 0x08), // 7
        MakeKey(0x09, 0x0a, 0x0b, 0x0c), // 8
    };

    for (size_t i = 0; i < sizeof(seq) / sizeof(seq[0]); ++i) {
        uint32_t oi = origFind(&seq[i], &origVec);
        uint32_t ni = FindOrAddResourceKey(&seq[i], &oursVec);
        if (oi != ni) {
            ctx.Fail("FindOrAddResourceKey[%zu]: %u != %u", i, oi, ni);
            return;
        }
        if (origVec.size() != oursVec.size()) {
            ctx.Fail("FindOrAddResourceKey[%zu]: size %zu != %zu", i, origVec.size(), oursVec.size());
            return;
        }
    }
    for (size_t i = 0; i < origVec.size(); ++i) {
        if (!SameKey(origVec[i], oursVec[i])) {
            ctx.Fail("FindOrAddResourceKey: entry[%zu] mismatch", i);
        }
    }
}

// ---- Tests: cTSMeshOverlayEntry ----

DIFF_TEST(cas_mesh_overlay_entry_CtorDtor, 0xb71e40)
{
    std::mt19937 rng(0x26121802);
    for (int trial = 0; trial < 6; ++trial) {
        alignas(8) uint8_t origBuf[sizeof(cTSMeshOverlayEntry)];
        alignas(8) uint8_t oursBuf[sizeof(cTSMeshOverlayEntry)];
        for (size_t i = 0; i < sizeof(origBuf); ++i) {
            uint8_t b = static_cast<uint8_t>(rng());
            origBuf[i] = b;
            oursBuf[i] = b;
        }
        void *ro = BuildOrigOverlay(origBuf);
        cTSMeshOverlayEntry *rn = BuildOursOverlay(oursBuf);
        if (ro != origBuf || rn != reinterpret_cast<cTSMeshOverlayEntry *>(oursBuf)) {
            ctx.Fail("overlay ctor return ptr mismatch");
            return;
        }
        CompareOverlay(ctx, "overlay ctor", origBuf, oursBuf);

        // Add overrides before dtor on later trials
        using AddOvFn = void(__thiscall *)(void *, cITSSkinMaterialOverride *);
        for (int k = 0; k < trial; ++k) {
            cTSSkinMaterialOverride ov;
            ov.SetShape(static_cast<uint32_t>(k + 1));
            ov.SetSubset(k % 2 == 0 ? "short" : "override_subset_heap_allocated_string");
            ov.SetResourceKey(MakeKey(k + 1u, k + 2u, k + 3u, k + 4u));
            OrigFn<AddOvFn>(0xb73f30)(origBuf, &ov);
            rn->AddMaterialOverride(&ov);
        }
        CompareOverlay(ctx, "overlay pre-dtor", origBuf, oursBuf);

        auto oFrees = RecordFrees([&] { DestroyOrigOverlay(origBuf); });
        auto nFrees = RecordFrees([&] { DestroyOursOverlay(oursBuf); });
        if (oFrees != nFrees) {
            ctx.Fail("overlay dtor trial %d: free sizes mismatch (%zu vs %zu)", trial, oFrees.size(), nFrees.size());
            return;
        }
    }

    // Deleting destructor slot 30 (0xb72fb0): flags=0 and flags=1
    for (uint32_t flags : {0u, 1u}) {
        void *om = ::operator new(sizeof(cTSMeshOverlayEntry));
        void *nm = ::operator new(sizeof(cTSMeshOverlayEntry));
        BuildOrigOverlay(om);
        auto *no = BuildOursOverlay(nm);

        cTSSkinMaterialOverride ov;
        ov.SetShape(7);
        ov.SetSubset("deleting_dtor_override_subset_heap");
        using AddOvFn = void(__thiscall *)(void *, cITSSkinMaterialOverride *);
        OrigFn<AddOvFn>(0xb73f30)(om, &ov);
        no->AddMaterialOverride(&ov);

        void *ro = nullptr;
        void *rn = nullptr;
        auto oFrees = RecordFrees([&] { ro = CallFaceSlot<void *, uint32_t>(om, 0, 30, flags); });
        auto nFrees = RecordFrees([&] { rn = CallFaceSlot<void *, uint32_t>(nm, 0, 30, flags); });

        if (ro != om || rn != nm) ctx.Fail("overlay deldtor flags=%u: ret ptr mismatch", flags);
        if (oFrees != nFrees) {
            ctx.Fail("overlay deldtor flags=%u: free sizes mismatch (%zu vs %zu)", flags, oFrees.size(), nFrees.size());
        }
        if (flags == 0) {
            ::operator delete(om, sizeof(cTSMeshOverlayEntry));
            ::operator delete(nm, sizeof(cTSMeshOverlayEntry));
        }
    }

    // Adapters: Construct / Destruct
    alignas(8) uint8_t adBuf[sizeof(cTSMeshOverlayEntry)];
    cTSMeshOverlayEntry *adObj =
        cTSMeshOverlayEntryAdapters::Construct(reinterpret_cast<cTSMeshOverlayEntry *>(adBuf), nullptr);
    if (adObj != reinterpret_cast<cTSMeshOverlayEntry *>(adBuf)) ctx.Fail("overlay Construct adapter ptr mismatch");
    cTSMeshOverlayEntryAdapters::Destruct(adObj, nullptr);
}

DIFF_TEST(cas_mesh_overlay_entry_AllVTableSlots, 0xb7b9f0)
{
    svcfx::AllocatorScope allocScope;

    alignas(8) uint8_t origBuf[sizeof(cTSMeshOverlayEntry)];
    alignas(8) uint8_t oursBuf[sizeof(cTSMeshOverlayEntry)];
    BuildOrigOverlay(origBuf);
    auto *oursObj = BuildOursOverlay(oursBuf);
    auto *origObj = static_cast<cTSMeshOverlayEntry *>(static_cast<void *>(origBuf));

    // Populate all fields identically
    origObj->mFamily = oursObj->mFamily = MakeKey(0xf1, 0xf2, 0xf3, 0xf4);
    origObj->mSkinTone = oursObj->mSkinTone = MakeKey(0x11, 0x12, 0x13, 0x14);
    origObj->mHairTone = oursObj->mHairTone = MakeKey(0x21, 0x22, 0x23, 0x24);
    origObj->mBin = oursObj->mBin = 0x12345678;
    origObj->mCategory = oursObj->mCategory = 0xabcd;
    origObj->mCoatColor = oursObj->mCoatColor = 0x87654321;
    origObj->mSubtype = oursObj->mSubtype = 0x0badf00d;
    origObj->mResourceKey = oursObj->mResourceKey = MakeKey(0x31, 0x32, 0x33, 0x34);
    origObj->mShapeKey = oursObj->mShapeKey = MakeKey(0x41, 0x42, 0x43, 0x44);
    origObj->mMaskResourceKey = oursObj->mMaskResourceKey = MakeKey(0x51, 0x52, 0x53, 0x54);
    origObj->mMaskShapeKey = oursObj->mMaskShapeKey = MakeKey(0x61, 0x62, 0x63, 0x64);

    // QueryInterface across ALL 4 faces (+0, +4, +8, +0x78) for all IIDs + unknown
    const uint32_t iids[] = {
        cTSSkinBase::kUnknownIid,
        cTSSkinBase::kPersistResourceIid,
        cITSSkinEntryBase::kInterfaceId,
        nTSCASCore::cITSBinableResource::kInterfaceId,
        cTSSkinBase::kSelfDescribingIid,
        cITSMeshOverlayEntry::kInterfaceId,
        0xdeadbeefu,
    };
    for (uint32_t faceOff : kOverlayFaceOffsets) {
        for (uint32_t iid : iids) {
            void *oOut = reinterpret_cast<void *>(0x55555555);
            void *nOut = reinterpret_cast<void *>(0x55555555);
            bool orv = CallFaceSlot<bool, uint32_t, void **>(origBuf, faceOff, 0, iid, &oOut);
            bool nrv = CallFaceSlot<bool, uint32_t, void **>(oursBuf, faceOff, 0, iid, &nOut);
            if (orv != nrv) {
                ctx.Fail("QI face+%u iid=0x%x: ret %d != %d", faceOff, iid, orv, nrv);
                return;
            }
            if (orv) {
                ptrdiff_t oDelta = static_cast<uint8_t *>(oOut) - origBuf;
                ptrdiff_t nDelta = static_cast<uint8_t *>(nOut) - oursBuf;
                if (oDelta != nDelta) {
                    ctx.Fail("QI face+%u iid=0x%x: delta %td != %td", faceOff, iid, oDelta, nDelta);
                    return;
                }
            }
        }
        // AddRef through each face
        uint32_t oa = CallFaceSlot<uint32_t>(origBuf, faceOff, 1);
        uint32_t na = CallFaceSlot<uint32_t>(oursBuf, faceOff, 1);
        if (oa != na) ctx.Fail("AddRef face+%u: %u != %u", faceOff, oa, na);

        // Release (decrement) through each face
        uint32_t orel = CallFaceSlot<uint32_t>(origBuf, faceOff, 2);
        uint32_t nrel = CallFaceSlot<uint32_t>(oursBuf, faceOff, 2);
        if (orel != nrel) ctx.Fail("Release face+%u: %u != %u", faceOff, orel, nrel);
    }

    // +0x78 face slots 3..14
    {
        void *osb = CallFaceSlot<void *>(origBuf, 0x78, 3);
        void *nsb = CallFaceSlot<void *>(oursBuf, 0x78, 3);
        if (osb != origBuf || nsb != oursBuf) ctx.Fail("+0x78 slot 3 GetSkinEntryBase mismatch");

        if (CallFaceSlot<uint32_t>(origBuf, 0x78, 4) != CallFaceSlot<uint32_t>(oursBuf, 0x78, 4))
            ctx.Fail("+0x78 slot 4 GetSubtype mismatch");

        const auto *ofam = CallFaceSlot<const cGZPersistResourceKey *>(origBuf, 0x78, 5);
        const auto *nfam = CallFaceSlot<const cGZPersistResourceKey *>(oursBuf, 0x78, 5);
        if ((reinterpret_cast<const uint8_t *>(ofam) - origBuf) != (reinterpret_cast<const uint8_t *>(nfam) - oursBuf) ||
            !SameKey(*ofam, *nfam))
            ctx.Fail("+0x78 slot 5 GetFamily mismatch");

        if (CallFaceSlot<uint32_t>(origBuf, 0x78, 6) != CallFaceSlot<uint32_t>(oursBuf, 0x78, 6))
            ctx.Fail("+0x78 slot 6 GetBin mismatch");

        const auto *ost = CallFaceSlot<const cGZPersistResourceKey *>(origBuf, 0x78, 7);
        const auto *nst = CallFaceSlot<const cGZPersistResourceKey *>(oursBuf, 0x78, 7);
        if ((reinterpret_cast<const uint8_t *>(ost) - origBuf) != (reinterpret_cast<const uint8_t *>(nst) - oursBuf) ||
            !SameKey(*ost, *nst))
            ctx.Fail("+0x78 slot 7 GetSkinTone mismatch");

        const auto *oht = CallFaceSlot<const cGZPersistResourceKey *>(origBuf, 0x78, 8);
        const auto *nht = CallFaceSlot<const cGZPersistResourceKey *>(oursBuf, 0x78, 8);
        if ((reinterpret_cast<const uint8_t *>(oht) - origBuf) != (reinterpret_cast<const uint8_t *>(nht) - oursBuf) ||
            !SameKey(*oht, *nht))
            ctx.Fail("+0x78 slot 8 GetHairTone mismatch");

        if (CallFaceSlot<uint32_t>(origBuf, 0x78, 9) != CallFaceSlot<uint32_t>(oursBuf, 0x78, 9))
            ctx.Fail("+0x78 slot 9 GetCoatColor mismatch");

        if (CallFaceSlot<uint16_t>(origBuf, 0x78, 10) != CallFaceSlot<uint16_t>(oursBuf, 0x78, 10))
            ctx.Fail("+0x78 slot 10 GetCategory mismatch");

        if (!SameKey(CallFaceSlot<cGZPersistResourceKey>(origBuf, 0x78, 11),
                     CallFaceSlot<cGZPersistResourceKey>(oursBuf, 0x78, 11)))
            ctx.Fail("+0x78 slot 11 GetResourceKey mismatch");

        if (!SameKey(CallFaceSlot<cGZPersistResourceKey>(origBuf, 0x78, 12),
                     CallFaceSlot<cGZPersistResourceKey>(oursBuf, 0x78, 12)))
            ctx.Fail("+0x78 slot 12 GetShapeKey mismatch");

        if (!SameKey(CallFaceSlot<cGZPersistResourceKey>(origBuf, 0x78, 13),
                     CallFaceSlot<cGZPersistResourceKey>(oursBuf, 0x78, 13)))
            ctx.Fail("+0x78 slot 13 GetMaskResourceKey mismatch");

        if (!SameKey(CallFaceSlot<cGZPersistResourceKey>(origBuf, 0x78, 14),
                     CallFaceSlot<cGZPersistResourceKey>(oursBuf, 0x78, 14)))
            ctx.Fail("+0x78 slot 14 GetMaskShapeKey mismatch");
    }

    // +0x78 slot 15: GetMaterialOverrides (0xb7af20) — clears non-empty out, then copies 0 and 3 overrides
    {
        MaterialOverrideList oList;
        MaterialOverrideList nList;
        oList.push_back(reinterpret_cast<cITSSkinMaterialOverride *>(0x1234));
        nList.push_back(reinterpret_cast<cITSSkinMaterialOverride *>(0x1234));
        CallFaceSlot<void, MaterialOverrideList *>(origBuf, 0x78, 15, &oList);
        CallFaceSlot<void, MaterialOverrideList *>(oursBuf, 0x78, 15, &nList);
        if (!oList.empty() || !nList.empty()) ctx.Fail("GetMaterialOverrides(empty) did not clear out");

        using AddOvFn = void(__thiscall *)(void *, cITSSkinMaterialOverride *);
        for (uint32_t i = 0; i < 3; ++i) {
            cTSSkinMaterialOverride ov;
            ov.SetShape(i + 10);
            ov.SetSubset("ov_subset");
            ov.SetResourceKey(MakeKey(i, i + 1, i + 2, i + 3));
            OrigFn<AddOvFn>(0xb73f30)(origBuf, &ov);
            oursObj->AddMaterialOverride(&ov);
        }
        CallFaceSlot<void, MaterialOverrideList *>(origBuf, 0x78, 15, &oList);
        CallFaceSlot<void, MaterialOverrideList *>(oursBuf, 0x78, 15, &nList);
        if (oList.size() != 3 || nList.size() != 3) {
            ctx.Fail("GetMaterialOverrides(3): size %zu != %zu", oList.size(), nList.size());
        } else {
            for (size_t i = 0; i < 3; ++i) {
                CompareOverride(ctx, "GetMaterialOverrides[i]", oList[i], nList[i]);
            }
        }
    }

    DestroyOrigOverlay(origBuf);
    DestroyOursOverlay(oursBuf);

    // Release -> delete via +0x78 face
    {
        void *om = ::operator new(sizeof(cTSMeshOverlayEntry));
        void *nm = ::operator new(sizeof(cTSMeshOverlayEntry));
        BuildOrigOverlay(om);
        auto *no = BuildOursOverlay(nm);
        static_cast<cTSMeshOverlayEntry *>(om)->mRefCount = 1;
        no->mRefCount = 1;

        uint32_t oRet = 0;
        uint32_t nRet = 0;
        auto oFrees = RecordFrees([&] { oRet = CallFaceSlot<uint32_t>(om, 0x78, 2); });
        auto nFrees = RecordFrees([&] { nRet = CallFaceSlot<uint32_t>(nm, 0x78, 2); });

        if (oRet != 0 || nRet != 0 || oFrees != nFrees) {
            ctx.Fail("Release(+0x78) delete mismatch");
        }
    }
}

DIFF_TEST(cas_mesh_overlay_entry_SettersAndAddOverride, 0xb73f30)
{
    alignas(8) uint8_t origBuf[sizeof(cTSMeshOverlayEntry)];
    alignas(8) uint8_t oursBuf[sizeof(cTSMeshOverlayEntry)];
    BuildOrigOverlay(origBuf);
    auto *oursObj = BuildOursOverlay(oursBuf);

    using SetU32Fn = void(__thiscall *)(void *, uint32_t);
    using SetKeyFn = void(__thiscall *)(void *, const cGZPersistResourceKey *);

    // SetSubtype (0x4a71d0 folded)
    OrigFn<SetU32Fn>(0x4a71d0)(origBuf, 0x11223344);
    oursObj->SetSubtype(0x11223344);
    CompareOverlay(ctx, "SetSubtype", origBuf, oursBuf);

    // SetBin (0x739a30 folded)
    OrigFn<SetU32Fn>(0x739a30)(origBuf, 0x55667788);
    oursObj->SetBin(0x55667788);
    CompareOverlay(ctx, "SetBin", origBuf, oursBuf);

    // SetCategory (0xb81780) — pass high bits to verify uint16_t truncation
    OrigFn<SetU32Fn>(0xb81780)(origBuf, 0xdeadbeef);
    oursObj->SetCategory(static_cast<uint16_t>(0xdeadbeef));
    CompareOverlay(ctx, "SetCategory", origBuf, oursBuf);

    const cGZPersistResourceKey k1 = MakeKey(1, 2, 3, 4);
    const cGZPersistResourceKey k2 = MakeKey(5, 6, 7, 8);
    const cGZPersistResourceKey k3 = MakeKey(9, 10, 11, 12);
    const cGZPersistResourceKey k4 = MakeKey(13, 14, 15, 16);

    OrigFn<SetKeyFn>(0xb81c90)(origBuf, &k1);
    oursObj->SetResourceKey(k1);
    CompareOverlay(ctx, "SetResourceKey", origBuf, oursBuf);

    OrigFn<SetKeyFn>(0xb81cc0)(origBuf, &k2);
    oursObj->SetShapeKey(k2);
    CompareOverlay(ctx, "SetShapeKey", origBuf, oursBuf);

    OrigFn<SetKeyFn>(0xb81a50)(origBuf, &k3);
    oursObj->SetMaskResourceKey(k3);
    CompareOverlay(ctx, "SetMaskResourceKey", origBuf, oursBuf);

    OrigFn<SetKeyFn>(0xb81a70)(origBuf, &k4);
    oursObj->SetMaskShapeKey(k4);
    CompareOverlay(ctx, "SetMaskShapeKey", origBuf, oursBuf);

    // AddMaterialOverride (0xb73f30): 5 appends crossing reallocations, verify deep copy
    using AddOvFn = void(__thiscall *)(void *, cITSSkinMaterialOverride *);
    for (uint32_t i = 0; i < 5; ++i) {
        cTSSkinMaterialOverride src;
        src.SetShape(100 + i);
        src.SetSubset(i % 2 == 0 ? "s" : "long_subset_string_to_test_heap_copy");
        src.SetResourceKey(MakeKey(i, i * 2, i * 3, i * 4));
        OrigFn<AddOvFn>(0xb73f30)(origBuf, &src);
        oursObj->AddMaterialOverride(&src);
        // Mutate source after adding to verify deep clone
        src.SetShape(9999);
        src.SetSubset("mutated");
        CompareOverlay(ctx, "AddMaterialOverride", origBuf, oursBuf);
    }

    DestroyOrigOverlay(origBuf);
    DestroyOursOverlay(oursBuf);
}

DIFF_TEST(cas_mesh_overlay_entry_WriteToPropertySet, 0xb77240)
{
    svcfx::AllocatorScope allocScope;
    FakePersistSystem fakePersist = FakePersistSystem::Make();
    PersistSystemScope persistScope(&fakePersist);

    // Case A: skinType==5 ("meshoverlay"), coatColor==0 (RemoveProperty), context==nullptr, 0 overrides
    // Case B: skinType==7 (no "type"), coatColor!=0 (SetProperty), context!=nullptr with shared keys, 2 overrides
    for (int mode = 0; mode < 2; ++mode) {
        alignas(8) uint8_t origBuf[sizeof(cTSMeshOverlayEntry)];
        alignas(8) uint8_t oursBuf[sizeof(cTSMeshOverlayEntry)];
        BuildOrigOverlay(origBuf);
        auto *oursObj = BuildOursOverlay(oursBuf);
        auto *origObj = static_cast<cTSMeshOverlayEntry *>(static_cast<void *>(origBuf));

        origObj->mName = oursObj->mName = "MeshOverlayTest";
        origObj->mSkinTone = oursObj->mSkinTone = MakeKey(0x11112222, 0x33334444, 0x55556666, 0x77778888);
        origObj->mHairTone = oursObj->mHairTone = MakeKey(0xaaaa1111, 0xbbbb2222, 0xcccc3333, 0xdddd4444);
        origObj->mSubtype = oursObj->mSubtype = (mode == 0) ? 0u : 5u;
        origObj->mBin = oursObj->mBin = (mode == 0) ? 0u : 0x42u;
        origObj->mCategory = oursObj->mCategory = (mode == 0) ? 0x0007u : 0x10ffu;
        origObj->mCoatColor = oursObj->mCoatColor = (mode == 0) ? 0u : 0x00ff8844u;
        origObj->mSkinType = oursObj->mSkinType = (mode == 0) ? 5u : 7u;

        const cGZPersistResourceKey kRes = MakeKey(0x100, 0x200, 0x300, 0x400);
        const cGZPersistResourceKey kShape = MakeKey(0x101, 0x201, 0x301, 0x401);
        const cGZPersistResourceKey kMaskRes = kRes; // duplicate to exercise FindOrAddResourceKey dedup
        const cGZPersistResourceKey kMaskShape = MakeKey(0x102, 0x202, 0x302, 0x402);
        origObj->mResourceKey = oursObj->mResourceKey = kRes;
        origObj->mShapeKey = oursObj->mShapeKey = kShape;
        origObj->mMaskResourceKey = oursObj->mMaskResourceKey = kMaskRes;
        origObj->mMaskShapeKey = oursObj->mMaskShapeKey = kMaskShape;

        if (mode == 1) {
            using AddOvFn = void(__thiscall *)(void *, cITSSkinMaterialOverride *);
            cTSSkinMaterialOverride ov0;
            ov0.SetShape(0);
            ov0.SetSubset("hair");
            ov0.SetResourceKey(kShape); // existing key -> index 1
            OrigFn<AddOvFn>(0xb73f30)(origBuf, &ov0);
            oursObj->AddMaterialOverride(&ov0);

            cTSSkinMaterialOverride ov1;
            ov1.SetShape(3);
            ov1.SetSubset("hair_alpha_long_subset_name_for_heap");
            ov1.SetResourceKey(MakeKey(0x900, 0x901, 0x902, 0x903)); // new key -> index 3
            OrigFn<AddOvFn>(0xb73f30)(origBuf, &ov1);
            oursObj->AddMaterialOverride(&ov1);
        }

        FakePropertySet origProps;
        FakePropertySet oursProps;
        ResourceKeyVector origKeys;
        ResourceKeyVector oursKeys;
        void *origCtx = (mode == 0) ? nullptr : static_cast<void *>(&origKeys);
        void *oursCtx = (mode == 0) ? nullptr : static_cast<void *>(&oursKeys);

        {
            const uint32_t callsBefore = fakePersist.getMgrCalls;
            AllocationCounter ac;
            CallFaceSlot<void, cIGZPropertySetString *, void *>(origBuf, 0, 28, &origProps, origCtx);
            int64_t origDelta = ac.Blocks();
            const uint32_t origPersistCalls = fakePersist.getMgrCalls - callsBefore;
            CallFaceSlot<void, cIGZPropertySetString *, void *>(oursBuf, 0, 28, &oursProps, oursCtx);
            int64_t oursDelta = ac.Blocks() - origDelta;
            const uint32_t oursPersistCalls = fakePersist.getMgrCalls - callsBefore - origPersistCalls;
            if (origPersistCalls == 0 || origPersistCalls != oursPersistCalls) {
                ctx.Fail("WriteToPropertySet mode=%d: GetResourceManager calls %u != %u", mode, origPersistCalls,
                         oursPersistCalls);
            }
            if (origDelta != oursDelta) {
                ctx.Fail("WriteToPropertySet mode=%d: alloc delta %lld != %lld", mode, origDelta, oursDelta);
            }
        }

        ComparePropEvents(ctx, mode == 0 ? "WriteA" : "WriteB", origProps.events, oursProps.events);
        CompareOverlay(ctx, mode == 0 ? "WriteA" : "WriteB", origBuf, oursBuf);
        if (origKeys.size() != oursKeys.size()) {
            ctx.Fail("Write mode=%d: keyList size %zu != %zu", mode, origKeys.size(), oursKeys.size());
        } else {
            for (size_t i = 0; i < origKeys.size(); ++i) {
                if (!SameKey(origKeys[i], oursKeys[i])) ctx.Fail("Write mode=%d: keyList[%zu] mismatch", mode, i);
            }
        }

        DestroyOrigOverlay(origBuf);
        DestroyOursOverlay(oursBuf);
    }
}

DIFF_TEST(cas_mesh_overlay_entry_ReadFromPropertySet, 0xb7e730)
{
    svcfx::AllocatorScope allocScope;

    auto runCase = [&](const char *label, const FakePropertySet &propsTemplate, const ResourceKeyVector *keys,
                       cIGZPersistDBSegment *segment) {
        alignas(8) uint8_t origBuf[sizeof(cTSMeshOverlayEntry)];
        alignas(8) uint8_t oursBuf[sizeof(cTSMeshOverlayEntry)];
        BuildOrigOverlay(origBuf);
        BuildOursOverlay(oursBuf);

        FakePropertySet origProps = propsTemplate;
        FakePropertySet oursProps = propsTemplate;
        void *ctxPtr = const_cast<ResourceKeyVector *>(keys);

        CallFaceSlot<void, cIGZPropertySetString *, void *, cIGZPersistDBSegment *>(origBuf, 0, 29, &origProps, ctxPtr,
                                                                                    segment);
        CallFaceSlot<void, cIGZPropertySetString *, void *, cIGZPersistDBSegment *>(oursBuf, 0, 29, &oursProps, ctxPtr,
                                                                                    segment);

        ComparePropEvents(ctx, label, origProps.events, oursProps.events);
        CompareOverlay(ctx, label, origBuf, oursBuf);

        DestroyOrigOverlay(origBuf);
        DestroyOursOverlay(oursBuf);
    };

    ResourceKeyVector keys;
    keys.push_back(MakeKey(0x10, 0x20, 0x30, 0x40));
    keys.push_back(MakeKey(0x11, 0x21, 0x31, 0x41));
    keys.push_back(MakeKey(0x12, 0x22, 0x32, 0x42));
    keys.push_back(MakeKey(0x13, 0x23, 0x33, 0x43));

    // Case 1: modern indexed path, version=1 (triggers category | 0x1000 AND age | 0x40), 2 overrides (valid idx + OOB fallback)
    {
        FakePropertySet p;
        p.PutUint("version", 1);
        p.PutUint("age", 0x08); // bit 3 set, bit 2 clear -> base leaves bit 6 clear, overlay sets | 0x40!
        p.PutUint("subtype", 3);
        p.PutUint("bin", 0x99);
        p.PutUint("category", 0x0003); // bit 0 set + version < 6 -> | 0x1000
        p.PutString("skintone", "01020304-0506-0708-090a-0b0c0d0e0f10");
        p.PutString("hairtone", "11121314-1516-1718-191a-1b1c1d1e1f20");
        p.PutUint("coatcolor", 0x123456);
        p.PutUint("resourcekeyidx", 0);
        p.PutUint("shapekeyidx", 1);
        p.PutUint("maskresourcekeyidx", 2);
        p.PutUint("maskshapekeyidx", 3);
        p.PutUint("numoverrides", 2);
        p.PutUint("override0shape", 1);
        p.PutString("override0subset", "hair");
        p.PutUint("override0resourcekeyidx", 2);
        p.PutUint("override1shape", 2);
        p.PutString("override1subset", "long_subset_override_name_heap_alloc");
        p.PutUint("override1resourcekeyidx", 99); // OOB -> falls back to ReadResourceKeyFromPropertySet
        p.PutUint("override1resourcerestypeid", 0xaa000001);
        p.PutUint("override1resourcegroupid", 0xbb000002);
        p.PutUint("override1resourceid", 0xcc000003);
        runCase("ReadIndexedV1", p, &keys, nullptr);
    }

    // Case 2: version=6 (no category migration, no v1 age migration), OOB key indices skipped, missing override props
    {
        FakePropertySet p;
        p.PutUint("version", 6);
        p.PutUint("age", 0x08);
        p.PutUint("category", 0x0001); // version == 6 -> must NOT add 0x1000
        p.PutUint("resourcekeyidx", 10); // OOB
        p.PutUint("shapekeyidx", 10);    // OOB
        p.PutUint("maskresourcekeyidx", 10);
        p.PutUint("maskshapekeyidx", 10);
        p.PutUint("numoverrides", 1);
        runCase("ReadIndexedV6OOB", p, &keys, nullptr);
    }

    // Case 3: version=5, category bit 0 CLEAR (must NOT add 0x1000), version=1 age bit 3 CLEAR (must NOT add 0x40)
    {
        FakePropertySet p;
        p.PutUint("version", 1);
        p.PutUint("age", 0x04); // bit 3 clear
        p.PutUint("category", 0x0002); // bit 0 clear
        runCase("ReadV1NoMigrate", p, nullptr, nullptr);
    }

    // Case 4: legacy path (HasProperty("resourcerestypeid") == true), context == nullptr
    {
        FakePropertySet p;
        p.PutUint("version", 2);
        p.PutUint("resourcerestypeid", 0x01);
        p.PutUint("resourcegroupid", 0x02);
        p.PutUint("resourceid", 0x03);
        p.PutUint("shaperestypeid", 0x11);
        p.PutUint("shapegroupid", 0x12);
        p.PutUint("shapeid", 0x13);
        p.PutUint("maskresourcerestypeid", 0x21);
        p.PutUint("maskresourcegroupid", 0x22);
        p.PutUint("maskresourceid", 0x23);
        p.PutUint("maskshaperestypeid", 0x31);
        p.PutUint("maskshapegroupid", 0x32);
        p.PutUint("maskshapeid", 0x33);
        p.PutUint("numoverrides", 1);
        p.PutUint("override0shape", 5);
        p.PutString("override0subset", "legacy_sub");
        p.PutUint("override0resourcerestypeid", 0x41);
        p.PutUint("override0resourcegroupid", 0x42);
        p.PutUint("override0resourceid", 0x43);
        runCase("ReadLegacy", p, nullptr, nullptr);
    }

    // Case 5: non-null cIGZPersistDBSegment forwarding with kOwnFileGroup (0xffffffff) in legacy keys & override fallback
    {
        svcfx::ResetAll();
        svcfx::Globals globals;
        std::mt19937 segRng(0x26121855);
        propfx::KeyServices::Install(globals, segRng, 0x7f112233u);
        auto *seg = reinterpret_cast<cIGZPersistDBSegment *>(propfx::KeyServices::Segment());

        FakePropertySet p;
        p.PutUint("version", 6);
        p.PutUint("resourcerestypeid", 0x01);
        p.PutUint("resourcegroupid", 0xffffffffu);
        p.PutUint("resourceid", 0x03);
        p.PutUint("shaperestypeid", 0x11);
        p.PutUint("shapegroupid", 0xffffffffu);
        p.PutUint("shapeid", 0x13);
        p.PutUint("maskresourcerestypeid", 0x21);
        p.PutUint("maskresourcegroupid", 0xffffffffu);
        p.PutUint("maskresourceid", 0x23);
        p.PutUint("maskshaperestypeid", 0x31);
        p.PutUint("maskshapegroupid", 0xffffffffu);
        p.PutUint("maskshapeid", 0x33);
        p.PutUint("numoverrides", 1);
        p.PutUint("override0shape", 9);
        p.PutString("override0subset", "seg_override");
        p.PutUint("override0resourcerestypeid", 0x41);
        p.PutUint("override0resourcegroupid", 0xffffffffu);
        p.PutUint("override0resourceid", 0x43);
        runCase("ReadLegacyWithSegment", p, nullptr, seg);
    }
}

DIFF_TEST(cas_mesh_overlay_entry_CopyFrom, 0xb75e80)
{
    svcfx::AllocatorScope allocScope;

    // Case A: source does NOT expose cITSMeshOverlayEntry -> only cTSSkinBase copied
    // Case B: source exposes cITSMeshOverlayEntry with 2 overrides, replacing 1 existing override
    for (bool expose : {false, true}) {
        alignas(8) uint8_t origBuf[sizeof(cTSMeshOverlayEntry)];
        alignas(8) uint8_t oursBuf[sizeof(cTSMeshOverlayEntry)];
        BuildOrigOverlay(origBuf);
        auto *oursObj = BuildOursOverlay(oursBuf);

        // Pre-populate 1 override to verify old overrides are released
        cTSSkinMaterialOverride existing;
        existing.SetShape(77);
        existing.SetSubset("old_override_to_be_cleared_heap_str");
        using AddOvFn = void(__thiscall *)(void *, cITSSkinMaterialOverride *);
        OrigFn<AddOvFn>(0xb73f30)(origBuf, &existing);
        oursObj->AddMaterialOverride(&existing);

        cTSSkinMaterialOverride ov1;
        ov1.SetShape(1);
        ov1.SetSubset("sub1");
        ov1.SetResourceKey(MakeKey(1, 2, 3, 4));
        cTSSkinMaterialOverride ov2;
        ov2.SetShape(2);
        ov2.SetSubset("sub2_long_heap_allocated_override_name");
        ov2.SetResourceKey(MakeKey(5, 6, 7, 8));

        LoggingOverlaySource srcOrig;
        LoggingOverlaySource srcOurs;
        srcOrig.exposeOverlayIface = srcOurs.exposeOverlayIface = expose;
        srcOrig.overrides = srcOurs.overrides = {&ov1, &ov2};

        CallFaceSlot<void, cITSSkinEntryBase *>(origBuf, 0, 31, &srcOrig);
        CallFaceSlot<void, cITSSkinEntryBase *>(oursBuf, 0, 31, &srcOurs);

        CompareOverlay(ctx, expose ? "CopyFrom(overlay)" : "CopyFrom(baseOnly)", origBuf, oursBuf);
        if (srcOrig.callLog != srcOurs.callLog) {
            ctx.Fail("CopyFrom(expose=%d): callLog mismatch", expose);
        }
        if (srcOrig.refCount != 1 || srcOurs.refCount != 1) {
            ctx.Fail("CopyFrom(expose=%d): source refCount leaked (%u / %u)", expose, srcOrig.refCount,
                     srcOurs.refCount);
        }

        DestroyOrigOverlay(origBuf);
        DestroyOursOverlay(oursBuf);
    }

    // Case C: self-copy (CopyFrom(self)) with 2 overrides — must not UAF
    {
        alignas(8) uint8_t origBuf[sizeof(cTSMeshOverlayEntry)];
        alignas(8) uint8_t oursBuf[sizeof(cTSMeshOverlayEntry)];
        BuildOrigOverlay(origBuf);
        auto *oursObj = BuildOursOverlay(oursBuf);
        auto *origObj = static_cast<cTSMeshOverlayEntry *>(static_cast<void *>(origBuf));
        origObj->mRefCount = oursObj->mRefCount = 2;
        origObj->mSubtype = oursObj->mSubtype = 123;

        cTSSkinMaterialOverride ov;
        ov.SetShape(9);
        ov.SetSubset("self_copy_override_heap_allocated_str");
        ov.SetResourceKey(MakeKey(9, 8, 7, 6));
        using AddOvFn = void(__thiscall *)(void *, cITSSkinMaterialOverride *);
        OrigFn<AddOvFn>(0xb73f30)(origBuf, &ov);
        oursObj->AddMaterialOverride(&ov);

        CallFaceSlot<void, cITSSkinEntryBase *>(origBuf, 0, 31, origObj);
        CallFaceSlot<void, cITSSkinEntryBase *>(oursBuf, 0, 31, oursObj);
        CompareOverlay(ctx, "CopyFrom(self)", origBuf, oursBuf);

        DestroyOrigOverlay(origBuf);
        DestroyOursOverlay(oursBuf);
    }
}

} // namespace
