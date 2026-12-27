// Differential tests for nTSCASCore::cTSSkinEntry (4-face MI standalone-shape subclass of cTSSkinBase) and
// nTSCASCore::cTSTextureOverlayEntry (4-face MI standalone-shape subclass of cTSSkinBase).
//
// Coverage summary:
//   - REGISTER_VT_PAIRS for all 8 faces:
//       cTSSkinEntry: 0xe8a3f0/+0, 0xe8a474/+4, 0xe8a488/+8, 0xe8a4a0/+0x78
//       cTSTextureOverlayEntry: 0xe8a210/+0, 0xe8a294/+4, 0xe8a2a8/+8, 0xe8a2c0/+0x78
//   - cTSSkinEntry: ctor (0xb72640, narrowing skips unwritten struct padding at +0x19..+0x1b and +0x9e..+0x9f),
//     dtor (0xb72d10), deleting dtor slot 30 (0xb73120), all 4 faces & all vtable slots (QI 0xb7bcc0 + adjustor thunks
//     0xb7bcf1/0xb7bcf9/0xb7bd01, +0x78 slots 0x2b6ed0/0xb77065/0x18ea60/0x23e5c0/0x450f80/0x15f390/0x147770/0x4a4060/
//     0x4bcd20/0xb7af80/0xb7aae0), setters & AddMaterialOverride (0xb81790, 0xb81a90, 0xb73ff0, folded 0x739b90),
//     WriteToPropertySet (0xb78fd0), ReadFromPropertySet (0xb80400), CopyFrom (0xb76570), adapters.
//   - cTSTextureOverlayEntry: ctor (0xb727f0, narrowing skips unwritten struct padding at +0x19..+0x1b and +0xa6..+0xa7),
//     dtor (0xb72e30), deleting dtor slot 30 (0xb731a0), all 4 faces & all vtable slots (QI 0xb7bdc0 + adjustor thunks
//     0xb7bdf1/0xb7bdf9/0xb7be01, +0x78 slots 0x2b6ed0/0x1e0950/0xb77065/0x15e970/0x15f390/0x18ea60/0x23e5c0/0x16e970/
//     0x4a4060/0x4bcd20/0x229e40), setters (0xb817a0, folded 0x739b90/0xb81ce0/0xb81b30),
//     WriteToPropertySet (0xb79a10), ReadFromPropertySet (0xb81020), CopyFrom (0xb76860), adapters.

#include "cas/cTSSkinEntry.h"
#include "cas/cTSSkinMaterialOverride.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "gz/cGZAny.h"
#include "gz/cIGZPersistDBSegment.h"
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
#include <vector>

namespace {

using difftest::AllocationCounter;
using difftest::FreeRecorder;
using nTSCASCore::cITSSkinEntry;
using nTSCASCore::cITSSkinEntryBase;
using nTSCASCore::cITSSkinMaterialOverride;
using nTSCASCore::cITSTextureOverlayEntry;
using nTSCASCore::cTSSkinBase;
using nTSCASCore::cTSSkinEntry;
using nTSCASCore::cTSSkinEntryAdapters;
using nTSCASCore::cTSSkinMaterialOverride;
using nTSCASCore::cTSTextureOverlayEntry;
using nTSCASCore::cTSTextureOverlayEntryAdapters;
using nTSCASCore::MaterialOverrideList;
using nTSCASCore::ResourceKeyVector;

template <size_t FaceOffset> const void *SkinEntryOwnVTable()
{
    static const cTSSkinEntry probe;
    const void *vt = nullptr;
    std::memcpy(&vt, reinterpret_cast<const uint8_t *>(&probe) + FaceOffset, sizeof(vt));
    return vt;
}

template <size_t FaceOffset> const void *TexOverlayOwnVTable()
{
    static const cTSTextureOverlayEntry probe;
    const void *vt = nullptr;
    std::memcpy(&vt, reinterpret_cast<const uint8_t *>(&probe) + FaceOffset, sizeof(vt));
    return vt;
}

const vtpair::Entry kSkinAndTexOverlayVtPairs[] = {
    {"cTSSkinEntry", cTSSkinEntry::kPrimaryVTable, &SkinEntryOwnVTable<0>},
    {"cTSSkinEntry+4", cTSSkinEntry::kBinableVTable, &SkinEntryOwnVTable<4>},
    {"cTSSkinEntry+8", cTSSkinEntry::kSelfDescribingVTable, &SkinEntryOwnVTable<8>},
    {"cTSSkinEntry+120", cTSSkinEntry::kSkinEntryVTable, &SkinEntryOwnVTable<0x78>},
    {"cTSTextureOverlayEntry", cTSTextureOverlayEntry::kPrimaryVTable, &TexOverlayOwnVTable<0>},
    {"cTSTextureOverlayEntry+4", cTSTextureOverlayEntry::kBinableVTable, &TexOverlayOwnVTable<4>},
    {"cTSTextureOverlayEntry+8", cTSTextureOverlayEntry::kSelfDescribingVTable, &TexOverlayOwnVTable<8>},
    {"cTSTextureOverlayEntry+120", cTSTextureOverlayEntry::kTextureOverlayVTable, &TexOverlayOwnVTable<0x78>},
};
REGISTER_VT_PAIRS(kSkinAndTexOverlayVtPairs);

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

// ---- Builders / destroyers ----

void *BuildOrigSkin(void *mem)
{
    using Fn = void *(__thiscall *)(void *);
    return OrigFn<Fn>(0xb72640)(mem);
}

void DestroyOrigSkin(void *mem)
{
    using Fn = void(__thiscall *)(void *);
    OrigFn<Fn>(0xb72d10)(mem);
}

cTSSkinEntry *BuildOursSkin(void *mem) { return ::new (mem) cTSSkinEntry; }

void DestroyOursSkin(void *mem) { static_cast<cTSSkinEntry *>(mem)->cTSSkinEntry::~cTSSkinEntry(); }

void *BuildOrigTexOverlay(void *mem)
{
    using Fn = void *(__thiscall *)(void *);
    return OrigFn<Fn>(0xb727f0)(mem);
}

void DestroyOrigTexOverlay(void *mem)
{
    using Fn = void(__thiscall *)(void *);
    OrigFn<Fn>(0xb72e30)(mem);
}

cTSTextureOverlayEntry *BuildOursTexOverlay(void *mem) { return ::new (mem) cTSTextureOverlayEntry; }

void DestroyOursTexOverlay(void *mem)
{
    static_cast<cTSTextureOverlayEntry *>(mem)->cTSTextureOverlayEntry::~cTSTextureOverlayEntry();
}

// ---- Comparators ----

void CompareOverride(difftest::Context &ctx, const char *label, const void *origMem, const void *oursMem)
{
    const uint32_t ow = shape::Word(origMem, 0);
    const uint32_t nw = shape::Word(oursMem, 0);
    if (!vtpair::Same(ow, nw)) {
        ctx.Fail("%s: override vtable mismatch orig=0x%08x ours=0x%08x", label, ow, nw);
    }
    const auto *o = static_cast<const cTSSkinMaterialOverride *>(origMem);
    const auto *n = static_cast<const cTSSkinMaterialOverride *>(oursMem);
    if (o->mRefCount != n->mRefCount) ctx.Fail("%s: override mRefCount %u != %u", label, o->mRefCount, n->mRefCount);
    if (o->mShape != n->mShape) ctx.Fail("%s: override mShape %u != %u", label, o->mShape, n->mShape);
    if (o->mSubset != n->mSubset) {
        ctx.Fail("%s: override mSubset '%s' != '%s'", label, o->mSubset.c_str(), n->mSubset.c_str());
    }
    if (!SameKey(o->mResourceKey, n->mResourceKey)) ctx.Fail("%s: override mResourceKey mismatch", label);
}

void CompareSkinBaseFields(difftest::Context &ctx, const char *label, const cTSSkinBase *o, const cTSSkinBase *n)
{
    if (o->mRefCount != n->mRefCount) ctx.Fail("%s: mRefCount %u != %u", label, o->mRefCount, n->mRefCount);
    if (o->mVersion != n->mVersion) ctx.Fail("%s: mVersion %u != %u", label, o->mVersion, n->mVersion);
    if (o->mPriority != n->mPriority) ctx.Fail("%s: mPriority %d != %d", label, o->mPriority, n->mPriority);
    if (o->mProduct != n->mProduct) ctx.Fail("%s: mProduct %u != %u", label, o->mProduct, n->mProduct);
    if (o->mAge != n->mAge) ctx.Fail("%s: mAge %u != %u", label, o->mAge, n->mAge);
    if (o->mGender != n->mGender) ctx.Fail("%s: mGender %u != %u", label, o->mGender, n->mGender);
    if (o->mSpecies != n->mSpecies) ctx.Fail("%s: mSpecies %u != %u", label, o->mSpecies, n->mSpecies);
    if (o->mParts != n->mParts) ctx.Fail("%s: mParts %u != %u", label, o->mParts, n->mParts);
    if (o->mPetCoats != n->mPetCoats) ctx.Fail("%s: mPetCoats %u != %u", label, o->mPetCoats, n->mPetCoats);
    if (o->mFlags != n->mFlags) ctx.Fail("%s: mFlags %u != %u", label, o->mFlags, n->mFlags);
    if (FloatBits(o->mGenetic) != FloatBits(n->mGenetic)) {
        ctx.Fail("%s: mGenetic 0x%08x != 0x%08x", label, FloatBits(o->mGenetic), FloatBits(n->mGenetic));
    }
    if (o->mName != n->mName) ctx.Fail("%s: mName '%s' != '%s'", label, o->mName.c_str(), n->mName.c_str());
    if (o->mSkinType != n->mSkinType) ctx.Fail("%s: mSkinType %u != %u", label, o->mSkinType, n->mSkinType);
    if (!SameKey(o->mCreator, n->mCreator)) ctx.Fail("%s: mCreator mismatch", label);
    if (!SameKey(o->mFamily, n->mFamily)) ctx.Fail("%s: mFamily mismatch", label);
    if (!SameKey(o->mKey, n->mKey)) ctx.Fail("%s: mKey mismatch", label);
}

void CompareSkinEntry(difftest::Context &ctx, const char *label, const void *origMem, const void *oursMem)
{
    for (uint32_t off : kFaceOffsets) {
        const uint32_t ow = shape::Word(origMem, off);
        const uint32_t nw = shape::Word(oursMem, off);
        if (!vtpair::Same(ow, nw)) {
            ctx.Fail("%s: vtable+0x%x mismatch orig=0x%08x ours=0x%08x", label, off, ow, nw);
        }
    }
    const auto *o = static_cast<const cTSSkinEntry *>(origMem);
    const auto *n = static_cast<const cTSSkinEntry *>(oursMem);
    CompareSkinBaseFields(ctx, label, o, n);
    if (!SameKey(o->mSkinTone, n->mSkinTone)) ctx.Fail("%s: mSkinTone mismatch", label);
    if (!SameKey(o->mHairTone, n->mHairTone)) ctx.Fail("%s: mHairTone mismatch", label);
    if (o->mCategory != n->mCategory) ctx.Fail("%s: mCategory %u != %u", label, o->mCategory, n->mCategory);
    if (o->mShoe != n->mShoe) ctx.Fail("%s: mShoe %u != %u", label, o->mShoe, n->mShoe);
    if (o->mFitness != n->mFitness) ctx.Fail("%s: mFitness %u != %u", label, o->mFitness, n->mFitness);
    if (!SameKey(o->mResourceKey, n->mResourceKey)) ctx.Fail("%s: mResourceKey mismatch", label);
    if (!SameKey(o->mShapeKey, n->mShapeKey)) ctx.Fail("%s: mShapeKey mismatch", label);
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

void CompareTexOverlay(difftest::Context &ctx, const char *label, const void *origMem, const void *oursMem)
{
    for (uint32_t off : kFaceOffsets) {
        const uint32_t ow = shape::Word(origMem, off);
        const uint32_t nw = shape::Word(oursMem, off);
        if (!vtpair::Same(ow, nw)) {
            ctx.Fail("%s: vtable+0x%x mismatch orig=0x%08x ours=0x%08x", label, off, ow, nw);
        }
    }
    const auto *o = static_cast<const cTSTextureOverlayEntry *>(origMem);
    const auto *n = static_cast<const cTSTextureOverlayEntry *>(oursMem);
    CompareSkinBaseFields(ctx, label, o, n);
    if (!SameKey(o->mSkinTone, n->mSkinTone)) ctx.Fail("%s: mSkinTone mismatch", label);
    if (!SameKey(o->mHairTone, n->mHairTone)) ctx.Fail("%s: mHairTone mismatch", label);
    if (o->mLayer != n->mLayer) ctx.Fail("%s: mLayer %u != %u", label, o->mLayer, n->mLayer);
    if (o->mBin != n->mBin) ctx.Fail("%s: mBin %u != %u", label, o->mBin, n->mBin);
    if (o->mCategory != n->mCategory) ctx.Fail("%s: mCategory %u != %u", label, o->mCategory, n->mCategory);
    if (!SameKey(o->mMaterialKey, n->mMaterialKey)) ctx.Fail("%s: mMaterialKey mismatch", label);
    if (!SameKey(o->mMaskMaterialKey, n->mMaskMaterialKey)) ctx.Fail("%s: mMaskMaterialKey mismatch", label);
    if (o->mSubtype != n->mSubtype) ctx.Fail("%s: mSubtype %u != %u", label, o->mSubtype, n->mSubtype);
    if (o->mCoatColor != n->mCoatColor) ctx.Fail("%s: mCoatColor %u != %u", label, o->mCoatColor, n->mCoatColor);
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
                events.push_back(ev);
                return true;
            }
        }
        ev.found = false;
        events.push_back(ev);
        return false;
    }

    uint32_t GetCount() override { return static_cast<uint32_t>(entries.size()); }
    void CopyFrom(cIGZPropertySetT *) override {}
    const char *KeyToString(uint32_t, cIGZString *) override { return ""; }
};

template <class Fn> std::vector<size_t> RecordFrees(Fn &&fn)
{
    FreeRecorder rec;
    fn();
    rec.Stop();
    std::vector<size_t> sizes(rec.Count());
    if (!sizes.empty()) {
        rec.SortedSizes(sizes.data(), sizes.size());
    }
    return sizes;
}

// ---- Logging CopyFrom sources ----

class LoggingSkinSource : public cTSSkinEntry {
public:
    std::vector<std::string> callLog;
    bool exposeSkinFace = true;

    LoggingSkinSource() { callLog.reserve(32); }

    bool QueryInterface(uint32_t iid, void **out) override
    {
        callLog.push_back("QI");
        if (iid == cITSSkinEntry::kInterfaceId) {
            if (!exposeSkinFace) return false;
            *out = static_cast<cITSSkinEntry *>(this);
            AddRef();
            return true;
        }
        return cTSSkinBase::QueryInterface(iid, out);
    }

    const cGZPersistResourceKey *GetSkinTone() override
    {
        callLog.push_back("GetSkinTone");
        return cTSSkinEntry::GetSkinTone();
    }
    const cGZPersistResourceKey *GetHairTone() override
    {
        callLog.push_back("GetHairTone");
        return cTSSkinEntry::GetHairTone();
    }
    uint16_t GetCategory() override
    {
        callLog.push_back("GetCategory");
        return cTSSkinEntry::GetCategory();
    }
    uint32_t GetShoe() override
    {
        callLog.push_back("GetShoe");
        return cTSSkinEntry::GetShoe();
    }
    uint32_t GetFitness() override
    {
        callLog.push_back("GetFitness");
        return cTSSkinEntry::GetFitness();
    }
    cGZPersistResourceKey GetResourceKey() override
    {
        callLog.push_back("GetResourceKey");
        return cTSSkinEntry::GetResourceKey();
    }
    cGZPersistResourceKey GetShapeKey() override
    {
        callLog.push_back("GetShapeKey");
        return cTSSkinEntry::GetShapeKey();
    }
    void GetMaterialOverrides(MaterialOverrideList &out) override
    {
        callLog.push_back("GetMaterialOverrides");
        cTSSkinEntry::GetMaterialOverrides(out);
    }
};

class LoggingTexOverlaySource : public cTSTextureOverlayEntry {
public:
    std::vector<std::string> callLog;
    bool exposeTexFace = true;

    LoggingTexOverlaySource() { callLog.reserve(32); }

    bool QueryInterface(uint32_t iid, void **out) override
    {
        callLog.push_back("QI");
        if (iid == cITSTextureOverlayEntry::kInterfaceId) {
            if (!exposeTexFace) return false;
            *out = static_cast<cITSTextureOverlayEntry *>(this);
            AddRef();
            return true;
        }
        return cTSSkinBase::QueryInterface(iid, out);
    }

    uint32_t GetSubtype() override
    {
        callLog.push_back("GetSubtype");
        return cTSTextureOverlayEntry::GetSubtype();
    }
    const cGZPersistResourceKey *GetSkinTone() override
    {
        callLog.push_back("GetSkinTone");
        return cTSTextureOverlayEntry::GetSkinTone();
    }
    const cGZPersistResourceKey *GetHairTone() override
    {
        callLog.push_back("GetHairTone");
        return cTSTextureOverlayEntry::GetHairTone();
    }
    uint32_t GetLayer() override
    {
        callLog.push_back("GetLayer");
        return cTSTextureOverlayEntry::GetLayer();
    }
    uint32_t GetBin() override
    {
        callLog.push_back("GetBin");
        return cTSTextureOverlayEntry::GetBin();
    }
    uint16_t GetCategory() override
    {
        callLog.push_back("GetCategory");
        return cTSTextureOverlayEntry::GetCategory();
    }
    cGZPersistResourceKey GetMaterialKey() override
    {
        callLog.push_back("GetMaterialKey");
        return cTSTextureOverlayEntry::GetMaterialKey();
    }
    cGZPersistResourceKey GetMaskMaterialKey() override
    {
        callLog.push_back("GetMaskMaterialKey");
        return cTSTextureOverlayEntry::GetMaskMaterialKey();
    }
    uint32_t GetCoatColor() override
    {
        callLog.push_back("GetCoatColor");
        return cTSTextureOverlayEntry::GetCoatColor();
    }
};

// ============================================================================
// cTSSkinEntry tests
// ============================================================================

DIFF_TEST(cas_skin_entry_CtorDtor, 0xb72640)
{
    std::mt19937 rng(0x26121801);
    alignas(8) uint8_t origBuf[sizeof(cTSSkinEntry)];
    alignas(8) uint8_t oursBuf[sizeof(cTSSkinEntry)];
    for (size_t i = 0; i < sizeof(origBuf); ++i) {
        origBuf[i] = oursBuf[i] = static_cast<uint8_t>(rng());
    }

    void *origRet = BuildOrigSkin(origBuf);
    cTSSkinEntry *oursRet = BuildOursSkin(oursBuf);
    if (origRet != origBuf || oursRet != reinterpret_cast<cTSSkinEntry *>(oursBuf)) {
        ctx.Fail("ctor return pointer mismatch");
    }
    CompareSkinEntry(ctx, "Ctor", origBuf, oursBuf);
    if (oursRet->mSkinType != cTSSkinEntry::kSkinTypeSkin) {
        ctx.Fail("mSkinType=%u expected 1", oursRet->mSkinType);
    }

    // Dtor with 0 overrides
    auto oFrees0 = RecordFrees([&] { DestroyOrigSkin(origBuf); });
    auto nFrees0 = RecordFrees([&] { DestroyOursSkin(oursBuf); });
    if (oFrees0 != nFrees0) ctx.Fail("Dtor(0 overrides) free sizes mismatch");

    // Dtor with 2 overrides + heap mName
    BuildOrigSkin(origBuf);
    auto *oursObj = BuildOursSkin(oursBuf);
    auto *origObj = static_cast<cTSSkinEntry *>(static_cast<void *>(origBuf));
    origObj->mName = oursObj->mName = "long_skin_entry_name_exceeding_sso_buffer";
    using AddOvFn = void(__thiscall *)(void *, cITSSkinMaterialOverride *);
    for (uint32_t i = 0; i < 2; ++i) {
        cTSSkinMaterialOverride src;
        src.SetShape(10 + i);
        src.SetSubset("long_override_subset_name_for_heap_free");
        src.SetResourceKey(MakeKey(1 + i, 2 + i, 3 + i, 4 + i));
        OrigFn<AddOvFn>(0xb73ff0)(origBuf, &src);
        oursObj->AddMaterialOverride(&src);
    }
    auto oFrees2 = RecordFrees([&] { DestroyOrigSkin(origBuf); });
    auto nFrees2 = RecordFrees([&] { DestroyOursSkin(oursBuf); });
    if (oFrees2 != nFrees2) {
        ctx.Fail("Dtor(2 overrides) free sizes mismatch (%zu vs %zu)", oFrees2.size(), nFrees2.size());
    }

    // Deleting destructor slot 30 (0xb73120): flags=0 (destruct only) and flags=1 (destruct + free 0xd4)
    for (uint32_t flags : {0u, 1u}) {
        void *om = ::operator new(sizeof(cTSSkinEntry));
        void *nm = ::operator new(sizeof(cTSSkinEntry));
        BuildOrigSkin(om);
        auto *no = BuildOursSkin(nm);
        auto *oo = static_cast<cTSSkinEntry *>(om);
        oo->mName = no->mName = "long_deleting_dtor_skin_name_heap";

        void *oRet = nullptr;
        void *nRet = nullptr;
        auto oFrees = RecordFrees([&] { oRet = CallFaceSlot<void *>(om, 0, 30, flags); });
        auto nFrees = RecordFrees([&] { nRet = CallFaceSlot<void *>(nm, 0, 30, flags); });
        if (oRet != om || nRet != nm) ctx.Fail("DeletingDtor(%u) return ptr mismatch", flags);
        if (oFrees != nFrees) {
            ctx.Fail("DeletingDtor(%u) free sizes mismatch (%zu vs %zu)", flags, oFrees.size(), nFrees.size());
        }
        if ((flags & 1u) == 0) {
            ::operator delete(om, sizeof(cTSSkinEntry));
            ::operator delete(nm, sizeof(cTSSkinEntry));
        }
    }
}

DIFF_TEST(cas_skin_entry_AllVTableSlots, 0xb7bcc0)
{
    svcfx::AllocatorScope allocScope;
    alignas(8) uint8_t origBuf[sizeof(cTSSkinEntry)];
    alignas(8) uint8_t oursBuf[sizeof(cTSSkinEntry)];
    BuildOrigSkin(origBuf);
    auto *oursObj = BuildOursSkin(oursBuf);
    auto *origObj = static_cast<cTSSkinEntry *>(static_cast<void *>(origBuf));

    // Populate fields on both sides
    origObj->mVersion = oursObj->mVersion = 6;
    origObj->mPriority = oursObj->mPriority = -17;
    origObj->mProduct = oursObj->mProduct = 3;
    origObj->mAge = oursObj->mAge = 0x18;
    origObj->mGender = oursObj->mGender = 2;
    origObj->mSpecies = oursObj->mSpecies = 1;
    origObj->mParts = oursObj->mParts = 0x07;
    origObj->mPetCoats = oursObj->mPetCoats = 0x05;
    origObj->mFlags = oursObj->mFlags = 0x42;
    origObj->mGenetic = oursObj->mGenetic = 0.75f;
    origObj->mName = oursObj->mName = "SkinSlotTest";
    origObj->mCreator = oursObj->mCreator = MakeKey(1, 2, 3, 4);
    origObj->mFamily = oursObj->mFamily = MakeKey(5, 6, 7, 8);
    origObj->mKey = oursObj->mKey = MakeKey(9, 10, 11, 12);
    origObj->mSkinTone = oursObj->mSkinTone = MakeKey(0x11, 0x22, 0x33, 0x44);
    origObj->mHairTone = oursObj->mHairTone = MakeKey(0x55, 0x66, 0x77, 0x88);
    origObj->mCategory = oursObj->mCategory = 0x9123;
    origObj->mShoe = oursObj->mShoe = 0x12345678;
    origObj->mFitness = oursObj->mFitness = 0x87654321;
    origObj->mResourceKey = oursObj->mResourceKey = MakeKey(0xaa, 0xbb, 0xcc, 0xdd);
    origObj->mShapeKey = oursObj->mShapeKey = MakeKey(0xee, 0xff, 0x10, 0x20);

    // QueryInterface across all 4 faces (+0, +4, +8, +0x78)
    const uint32_t iids[] = {
        cTSSkinBase::kUnknownIid,
        cTSSkinBase::kPersistResourceIid,
        cITSSkinEntryBase::kInterfaceId,
        nTSCASCore::cITSBinableResource::kInterfaceId,
        cTSSkinBase::kSelfDescribingIid,
        cITSSkinEntry::kInterfaceId,
        cITSTextureOverlayEntry::kInterfaceId,
        0xdeadbeefu,
    };
    for (uint32_t faceOff : kFaceOffsets) {
        for (uint32_t iid : iids) {
            void *oOut = reinterpret_cast<void *>(static_cast<uintptr_t>(0x11111111));
            void *nOut = reinterpret_cast<void *>(static_cast<uintptr_t>(0x11111111));
            const bool oOk = CallFaceSlot<bool>(origBuf, faceOff, 0, iid, &oOut);
            const bool nOk = CallFaceSlot<bool>(oursBuf, faceOff, 0, iid, &nOut);
            if (oOk != nOk) ctx.Fail("QI(+0x%x, 0x%x): ret %d != %d", faceOff, iid, oOk, nOk);
            if (oOk) {
                const ptrdiff_t oDelta = static_cast<uint8_t *>(oOut) - origBuf;
                const ptrdiff_t nDelta = static_cast<uint8_t *>(nOut) - oursBuf;
                if (oDelta != nDelta) {
                    ctx.Fail("QI(+0x%x, 0x%x): offset %td != %td", faceOff, iid, oDelta, nDelta);
                }
            } else if (oOut != nOut) {
                ctx.Fail("QI(+0x%x, 0x%x): modified out on failure", faceOff, iid);
            }
            if (origObj->mRefCount != oursObj->mRefCount) {
                ctx.Fail("QI(+0x%x, 0x%x): refcount %u != %u", faceOff, iid, origObj->mRefCount, oursObj->mRefCount);
            }
        }
    }

    // AddRef & Release through all 4 faces (non-deleting)
    for (uint32_t faceOff : kFaceOffsets) {
        const uint32_t oa = CallFaceSlot<uint32_t>(origBuf, faceOff, 1);
        const uint32_t na = CallFaceSlot<uint32_t>(oursBuf, faceOff, 1);
        if (oa != na) ctx.Fail("AddRef(+0x%x): %u != %u", faceOff, oa, na);
        const uint32_t orl = CallFaceSlot<uint32_t>(origBuf, faceOff, 2);
        const uint32_t nrl = CallFaceSlot<uint32_t>(oursBuf, faceOff, 2);
        if (orl != nrl) ctx.Fail("Release(+0x%x): %u != %u", faceOff, orl, nrl);
    }

    // +4 slot 3 (GetProduct) & +8 slots 3..4 (Describe, DescribeMore)
    if (CallFaceSlot<uint16_t>(origBuf, 4, 3) != CallFaceSlot<uint16_t>(oursBuf, 4, 3)) {
        ctx.Fail("+4 GetProduct mismatch");
    }
    cRZString oDesc, nDesc;
    if (CallFaceSlot<bool>(origBuf, 8, 3, static_cast<cIGZString *>(&oDesc)) !=
            CallFaceSlot<bool>(oursBuf, 8, 3, static_cast<cIGZString *>(&nDesc)) ||
        std::strcmp(oDesc.ToChar(), nDesc.ToChar()) != 0) {
        ctx.Fail("+8 Describe mismatch");
    }
    if (CallFaceSlot<bool>(origBuf, 8, 4, static_cast<void *>(&oDesc)) !=
            CallFaceSlot<bool>(oursBuf, 8, 4, static_cast<void *>(&nDesc)) ||
        std::strcmp(oDesc.ToChar(), nDesc.ToChar()) != 0) {
        ctx.Fail("+8 DescribeMore mismatch");
    }

    // +0x78 slots 3..13
    {
        auto *ob = CallFaceSlot<cITSSkinEntryBase *>(origBuf, 0x78, 3);
        auto *nb = CallFaceSlot<cITSSkinEntryBase *>(oursBuf, 0x78, 3);
        if (reinterpret_cast<uint8_t *>(ob) != origBuf || reinterpret_cast<uint8_t *>(nb) != oursBuf) {
            ctx.Fail("+0x78 slot 3 GetSkinEntryBase mismatch");
        }
    }
    {
        const auto *of = CallFaceSlot<const cGZPersistResourceKey *>(origBuf, 0x78, 4);
        const auto *nf = CallFaceSlot<const cGZPersistResourceKey *>(oursBuf, 0x78, 4);
        if (!SameKey(*of, *nf) || reinterpret_cast<const uint8_t *>(of) - origBuf !=
                                      reinterpret_cast<const uint8_t *>(nf) - oursBuf) {
            ctx.Fail("+0x78 slot 4 GetFamily mismatch");
        }
    }
    {
        const auto *os = CallFaceSlot<const cGZPersistResourceKey *>(origBuf, 0x78, 5);
        const auto *ns = CallFaceSlot<const cGZPersistResourceKey *>(oursBuf, 0x78, 5);
        if (!SameKey(*os, *ns)) ctx.Fail("+0x78 slot 5 GetSkinTone mismatch");
    }
    {
        const auto *oh = CallFaceSlot<const cGZPersistResourceKey *>(origBuf, 0x78, 6);
        const auto *nh = CallFaceSlot<const cGZPersistResourceKey *>(oursBuf, 0x78, 6);
        if (!SameKey(*oh, *nh)) ctx.Fail("+0x78 slot 6 GetHairTone mismatch");
    }
    if (CallFaceSlot<uint16_t>(origBuf, 0x78, 7) != CallFaceSlot<uint16_t>(oursBuf, 0x78, 7)) {
        ctx.Fail("+0x78 slot 7 GetCategory mismatch");
    }
    if (CallFaceSlot<uint32_t>(origBuf, 0x78, 8) != CallFaceSlot<uint32_t>(oursBuf, 0x78, 8)) {
        ctx.Fail("+0x78 slot 8 GetShoe mismatch");
    }
    if (CallFaceSlot<uint32_t>(origBuf, 0x78, 9) != CallFaceSlot<uint32_t>(oursBuf, 0x78, 9)) {
        ctx.Fail("+0x78 slot 9 GetFitness mismatch");
    }
    if (!SameKey(CallFaceSlot<cGZPersistResourceKey>(origBuf, 0x78, 10),
                 CallFaceSlot<cGZPersistResourceKey>(oursBuf, 0x78, 10))) {
        ctx.Fail("+0x78 slot 10 GetResourceKey mismatch");
    }
    if (!SameKey(CallFaceSlot<cGZPersistResourceKey>(origBuf, 0x78, 11),
                 CallFaceSlot<cGZPersistResourceKey>(oursBuf, 0x78, 11))) {
        ctx.Fail("+0x78 slot 11 GetShapeKey mismatch");
    }

    // Slot 13 HasMaterialOverrides (empty) & slot 12 GetMaterialOverrides (empty, clearing pre-existing elements)
    if (CallFaceSlot<bool>(origBuf, 0x78, 13) != CallFaceSlot<bool>(oursBuf, 0x78, 13) ||
        CallFaceSlot<bool>(oursBuf, 0x78, 13)) {
        ctx.Fail("+0x78 slot 13 HasMaterialOverrides(empty) mismatch");
    }
    MaterialOverrideList oList, nList;
    oList.push_back(nullptr);
    nList.push_back(nullptr);
    CallFaceSlot<void>(origBuf, 0x78, 12, &oList);
    CallFaceSlot<void>(oursBuf, 0x78, 12, &nList);
    if (!oList.empty() || !nList.empty()) ctx.Fail("+0x78 slot 12 GetMaterialOverrides(empty) did not clear out");

    // Add 3 overrides (crossing reallocation) and re-check slots 12 & 13
    using AddOvFn = void(__thiscall *)(void *, cITSSkinMaterialOverride *);
    for (uint32_t i = 0; i < 3; ++i) {
        cTSSkinMaterialOverride src;
        src.SetShape(20 + i);
        src.SetSubset(i == 1 ? "long_subset_for_slot12_test" : "s");
        src.SetResourceKey(MakeKey(i, i + 1, i + 2, i + 3));
        OrigFn<AddOvFn>(0xb73ff0)(origBuf, &src);
        oursObj->AddMaterialOverride(&src);
    }
    if (CallFaceSlot<bool>(origBuf, 0x78, 13) != CallFaceSlot<bool>(oursBuf, 0x78, 13) ||
        !CallFaceSlot<bool>(oursBuf, 0x78, 13)) {
        ctx.Fail("+0x78 slot 13 HasMaterialOverrides(non-empty) mismatch");
    }
    oList.clear();
    nList.clear();
    CallFaceSlot<void>(origBuf, 0x78, 12, &oList);
    CallFaceSlot<void>(oursBuf, 0x78, 12, &nList);
    if (oList.size() != 3 || nList.size() != 3) {
        ctx.Fail("+0x78 slot 12 size mismatch %zu vs %zu", oList.size(), nList.size());
    } else {
        for (size_t i = 0; i < 3; ++i) {
            CompareOverride(ctx, "GetMaterialOverrides", oList[i], nList[i]);
        }
    }

    DestroyOrigSkin(origBuf);
    DestroyOursSkin(oursBuf);

    // Final Release through +0x78 face deletes object cleanly
    void *om = ::operator new(sizeof(cTSSkinEntry));
    void *nm = ::operator new(sizeof(cTSSkinEntry));
    BuildOrigSkin(om);
    auto *no = BuildOursSkin(nm);
    auto *oo = static_cast<cTSSkinEntry *>(om);
    oo->mRefCount = no->mRefCount = 1;
    uint32_t oRet = 0, nRet = 0;
    auto oFrees = RecordFrees([&] { oRet = CallFaceSlot<uint32_t>(om, 0x78, 2); });
    auto nFrees = RecordFrees([&] { nRet = CallFaceSlot<uint32_t>(nm, 0x78, 2); });
    if (oRet != 0 || nRet != 0 || oFrees != nFrees) ctx.Fail("Release(+0x78) delete mismatch");
}

DIFF_TEST(cas_skin_entry_SettersAndAddOverride, 0xb73ff0)
{
    alignas(8) uint8_t origBuf[sizeof(cTSSkinEntry)];
    alignas(8) uint8_t oursBuf[sizeof(cTSSkinEntry)];
    BuildOrigSkin(origBuf);
    auto *oursObj = BuildOursSkin(oursBuf);

    using SetU32Fn = void(__thiscall *)(void *, uint32_t);
    using SetKeyFn = void(__thiscall *)(void *, const cGZPersistResourceKey *);

    // SetCategory (0xb81790): test with junk upper bits
    OrigFn<SetU32Fn>(0xb81790)(origBuf, 0xdeadbeef);
    oursObj->SetCategory(static_cast<uint16_t>(0xdeadbeef));
    CompareSkinEntry(ctx, "SetCategory", origBuf, oursBuf);

    // SetShoe (0x739b90 folded)
    OrigFn<SetU32Fn>(0x739b90)(origBuf, 0x33445566);
    oursObj->SetShoe(0x33445566);
    CompareSkinEntry(ctx, "SetShoe", origBuf, oursBuf);

    // SetFitness (0x470710 folded)
    OrigFn<SetU32Fn>(0x470710)(origBuf, 0x778899aa);
    oursObj->SetFitness(0x778899aa);
    CompareSkinEntry(ctx, "SetFitness", origBuf, oursBuf);

    // SetResourceKey (0xb81a90) & SetShapeKey (0xb81a30 folded)
    const cGZPersistResourceKey k1 = MakeKey(1, 2, 3, 4);
    const cGZPersistResourceKey k2 = MakeKey(5, 6, 7, 8);
    OrigFn<SetKeyFn>(0xb81a90)(origBuf, &k1);
    oursObj->SetResourceKey(k1);
    CompareSkinEntry(ctx, "SetResourceKey", origBuf, oursBuf);

    OrigFn<SetKeyFn>(0xb81a30)(origBuf, &k2);
    oursObj->SetShapeKey(k2);
    CompareSkinEntry(ctx, "SetShapeKey", origBuf, oursBuf);

    // AddMaterialOverride (0xb73ff0): 5 appends crossing reallocations + deep clone check
    using AddOvFn = void(__thiscall *)(void *, cITSSkinMaterialOverride *);
    for (uint32_t i = 0; i < 5; ++i) {
        cTSSkinMaterialOverride src;
        src.SetShape(50 + i);
        src.SetSubset(i % 2 == 0 ? "sub" : "long_subset_string_exceeding_sso_limit");
        src.SetResourceKey(MakeKey(i, i * 3, i * 5, i * 7));
        OrigFn<AddOvFn>(0xb73ff0)(origBuf, &src);
        oursObj->AddMaterialOverride(&src);
        src.SetShape(9999);
        src.SetSubset("mutated");
        CompareSkinEntry(ctx, "AddMaterialOverride", origBuf, oursBuf);
    }

    DestroyOrigSkin(origBuf);
    DestroyOursSkin(oursBuf);
}

DIFF_TEST(cas_skin_entry_WriteToPropertySet, 0xb78fd0)
{
    svcfx::AllocatorScope allocScope;
    FakePersistSystem fakePersist = FakePersistSystem::Make();
    PersistSystemScope persistScope(&fakePersist);

    // Mode 0: skinType==1 ("skin"), context==nullptr, 0 overrides
    // Mode 1: skinType==3 (skip "type"), context!=nullptr with pre-existing & duplicate keys, 2 overrides
    for (int mode = 0; mode < 2; ++mode) {
        alignas(8) uint8_t origBuf[sizeof(cTSSkinEntry)];
        alignas(8) uint8_t oursBuf[sizeof(cTSSkinEntry)];
        BuildOrigSkin(origBuf);
        auto *oursObj = BuildOursSkin(oursBuf);
        auto *origObj = static_cast<cTSSkinEntry *>(static_cast<void *>(origBuf));

        origObj->mName = oursObj->mName = "SkinWriteTest";
        origObj->mSkinTone = oursObj->mSkinTone = MakeKey(0x11112222, 0x33334444, 0x55556666, 0x77778888);
        origObj->mHairTone = oursObj->mHairTone = MakeKey(0xaaaa1111, 0xbbbb2222, 0xcccc3333, 0xdddd4444);
        origObj->mCategory = oursObj->mCategory = (mode == 0) ? 0x0007u : 0x10ffu;
        origObj->mShoe = oursObj->mShoe = (mode == 0) ? 0u : 4u;
        origObj->mFitness = oursObj->mFitness = (mode == 0) ? 1u : 3u;
        origObj->mSkinType = oursObj->mSkinType = (mode == 0) ? 1u : 3u;
        origObj->mResourceKey = oursObj->mResourceKey = MakeKey(10, 20, 30, 40);
        origObj->mShapeKey = oursObj->mShapeKey = MakeKey(50, 60, 70, 80);

        if (mode == 1) {
            using AddOvFn = void(__thiscall *)(void *, cITSSkinMaterialOverride *);
            cTSSkinMaterialOverride ov0;
            ov0.SetShape(0);
            ov0.SetSubset("body");
            ov0.SetResourceKey(MakeKey(10, 20, 30, 40)); // duplicate of mResourceKey
            OrigFn<AddOvFn>(0xb73ff0)(origBuf, &ov0);
            oursObj->AddMaterialOverride(&ov0);

            cTSSkinMaterialOverride ov1;
            ov1.SetShape(2);
            ov1.SetSubset("very_long_override_subset_name_for_heap_path");
            ov1.SetResourceKey(MakeKey(90, 91, 92, 93));
            OrigFn<AddOvFn>(0xb73ff0)(origBuf, &ov1);
            oursObj->AddMaterialOverride(&ov1);
        }

        FakePropertySet origProps;
        FakePropertySet oursProps;
        ResourceKeyVector origKeys;
        ResourceKeyVector oursKeys;
        if (mode == 1) {
            origKeys.push_back(MakeKey(1, 1, 1, 1));
            oursKeys.push_back(MakeKey(1, 1, 1, 1));
        }

        void *oCtx = (mode == 0) ? nullptr : static_cast<void *>(&origKeys);
        void *nCtx = (mode == 0) ? nullptr : static_cast<void *>(&oursKeys);

        int64_t oBlocks = 0;
        {
            AllocationCounter origAlloc;
            CallFaceSlot<void>(origBuf, 0, 28, static_cast<cIGZPropertySetString *>(&origProps), oCtx);
            oBlocks = origAlloc.Blocks();
        }

        int64_t nBlocks = 0;
        {
            AllocationCounter oursAlloc;
            CallFaceSlot<void>(oursBuf, 0, 28, static_cast<cIGZPropertySetString *>(&oursProps), nCtx);
            nBlocks = oursAlloc.Blocks();
        }

        if (origProps.events != oursProps.events) {
            ctx.Fail("WriteToPropertySet(mode=%d): property events mismatch (%zu vs %zu)", mode,
                     origProps.events.size(), oursProps.events.size());
        }
        if (origKeys.size() != oursKeys.size()) {
            ctx.Fail("WriteToPropertySet(mode=%d): keyList size %zu != %zu", mode, origKeys.size(), oursKeys.size());
        } else {
            for (size_t i = 0; i < origKeys.size(); ++i) {
                if (!SameKey(origKeys[i], oursKeys[i])) {
                    ctx.Fail("WriteToPropertySet(mode=%d): keyList[%zu] mismatch", mode, i);
                }
            }
        }
        if (oBlocks != nBlocks) {
            ctx.Fail("WriteToPropertySet(mode=%d): AllocationCounter blocks %lld != %lld", mode, oBlocks, nBlocks);
        }

        DestroyOrigSkin(origBuf);
        DestroyOursSkin(oursBuf);
    }
}

DIFF_TEST(cas_skin_entry_ReadFromPropertySet, 0xb80400)
{
    svcfx::AllocatorScope allocScope;

    auto runCase = [&](const char *label, const FakePropertySet &seedProps, const ResourceKeyVector *seedKeys,
                       cIGZPersistDBSegment *seg) {
        alignas(8) uint8_t origBuf[sizeof(cTSSkinEntry)];
        alignas(8) uint8_t oursBuf[sizeof(cTSSkinEntry)];
        BuildOrigSkin(origBuf);
        BuildOursSkin(oursBuf);

        FakePropertySet oProps;
        oProps.entries = seedProps.entries;
        FakePropertySet nProps;
        nProps.entries = seedProps.entries;

        ResourceKeyVector oKeys, nKeys;
        void *oCtx = nullptr;
        void *nCtx = nullptr;
        if (seedKeys != nullptr) {
            oKeys = *seedKeys;
            nKeys = *seedKeys;
            oCtx = &oKeys;
            nCtx = &nKeys;
        }

        int64_t oBlocks = 0;
        {
            AllocationCounter origAlloc;
            CallFaceSlot<void>(origBuf, 0, 29, static_cast<cIGZPropertySetString *>(&oProps), oCtx, seg);
            oBlocks = origAlloc.Blocks();
        }
        int64_t nBlocks = 0;
        {
            AllocationCounter oursAlloc;
            CallFaceSlot<void>(oursBuf, 0, 29, static_cast<cIGZPropertySetString *>(&nProps), nCtx, seg);
            nBlocks = oursAlloc.Blocks();
        }

        CompareSkinEntry(ctx, label, origBuf, oursBuf);
        if (oProps.events != nProps.events) {
            ctx.Fail("%s: property events mismatch (%zu vs %zu)", label, oProps.events.size(), nProps.events.size());
        }
        if (oBlocks != nBlocks) {
            ctx.Fail("%s: AllocationCounter blocks %lld != %lld", label, oBlocks, nBlocks);
        }
        if (oKeys.size() != nKeys.size()) {
            ctx.Fail("%s: keyList size %zu != %zu", label, oKeys.size(), nKeys.size());
        } else {
            for (size_t i = 0; i < oKeys.size(); ++i) {
                if (!SameKey(oKeys[i], nKeys[i])) {
                    ctx.Fail("%s: keyList[%zu] mismatch", label, i);
                }
            }
        }

        DestroyOrigSkin(origBuf);
        DestroyOursSkin(oursBuf);
    };

    // Case 0: empty property set, null context
    {
        FakePropertySet p;
        runCase("Read(empty)", p, nullptr, nullptr);
    }

    // Case 1: v1 age migration via "outfit", non-zero creator; v1 category migration (parts==1, cat&1);
    //         legacy resourcerestypeid path; 2 overrides (context==nullptr -> legacy overrideNresource)
    {
        FakePropertySet p;
        p.PutUint("version", 1);
        p.PutUint("outfit", 1);
        p.PutUint("age", 0x08);
        p.PutString("creator", "11223344-5566-7788-99aa-bbccddeeff00");
        p.PutUint("category", 0x0003);
        p.PutUint("shoe", 2);
        p.PutUint("fitness", 1);
        p.PutUint("resourcerestypeid", 0x11111111);
        p.PutUint("resourcegroupid", 0x22222222);
        p.PutUint("resourceinstanceid", 0x33333333);
        p.PutUint("resourceresourceid", 0x44444444);
        p.PutUint("shaperestypeid", 0x55555555);
        p.PutUint("shapegroupid", 0x66666666);
        p.PutUint("shapeinstanceid", 0x77777777);
        p.PutUint("shaperesourceid", 0x88888888);
        p.PutString("skintone", "01020304-0506-0708-090a-0b0c0d0e0f10");
        p.PutString("hairtone", "a1a2a3a4-b1b2-c1c2-d1d2-e1e2e3e4e5e6");
        p.PutUint("numoverrides", 2);
        p.PutUint("override0shape", 0);
        p.PutString("override0subset", "top");
        p.PutUint("override0resourcerestypeid", 0xaaaa0001);
        p.PutUint("override0resourcegroupid", 0xaaaa0002);
        p.PutUint("override0resourceinstanceid", 0xaaaa0003);
        // override1 has missing shape/subset to exercise false branches
        runCase("Read(v1_outfit_legacy)", p, nullptr, nullptr);
    }

    // Case 2: v1 age migration via "parts" (no "outfit") with zero creator (should NOT set 0x40)
    {
        FakePropertySet p;
        p.PutUint("version", 1);
        p.PutUint("parts", 1);
        p.PutUint("age", 0x08);
        p.PutString("creator", "00000000-0000-0000-0000-000000000000");
        p.PutUint("category", 0x0002); // bit 0 clear -> no 0x1000 migration
        runCase("Read(v1_parts_zero_creator)", p, nullptr, nullptr);
    }

    // Case 3: v5 category migration rule 2: version < 6, parts == 2, cat & 1, gender power-of-2 (2) -> |= 0x1000
    //         Also indexed context path with valid/out-of-range indices and override keyidx + fallback
    {
        FakePropertySet p;
        p.PutUint("version", 5);
        p.PutUint("parts", 2);
        p.PutUint("gender", 2);
        p.PutUint("category", 0x0005);
        p.PutUint("resourcekeyidx", 0);
        p.PutUint("shapekeyidx", 1);
        p.PutUint("numoverrides", 2);
        p.PutUint("override0shape", 1);
        p.PutString("override0subset", "bottom");
        p.PutUint("override0resourcekeyidx", 1);
        p.PutUint("override1shape", 2);
        p.PutString("override1subset", "shoes");
        p.PutUint("override1resourcekeyidx", 99); // out of range -> fallback to legacy
        p.PutUint("override1resourcerestypeid", 0xbbbb0001);

        ResourceKeyVector keys;
        keys.push_back(MakeKey(10, 11, 12, 13));
        keys.push_back(MakeKey(20, 21, 22, 23));
        runCase("Read(v5_parts2_indexed)", p, &keys, nullptr);
    }

    // Case 4: v5 parts==2 gender non-power-of-2 (3) and gender==0 -> NO 0x1000 migration; out-of-range keyidx
    for (uint32_t g : {0u, 3u}) {
        FakePropertySet p;
        p.PutUint("version", 5);
        p.PutUint("parts", 2);
        p.PutUint("gender", g);
        p.PutUint("category", 0x0001);
        p.PutUint("resourcekeyidx", 5); // out of range
        p.PutUint("shapekeyidx", 5);    // out of range
        ResourceKeyVector keys;
        keys.push_back(MakeKey(1, 2, 3, 4));
        runCase(g == 0 ? "Read(v5_gender0)" : "Read(v5_gender3)", p, &keys, nullptr);
    }

    // Case 5: v4 parts==1 cat&1 -> migrates (boundary for <5); v5 parts==1 cat&1 -> does NOT migrate;
    //         v6 parts==2 gender==1 -> NO 0x1000 migration; v1 parts==1 age without 0x08
    {
        FakePropertySet p;
        p.PutUint("version", 4);
        p.PutUint("parts", 1);
        p.PutUint("category", 0x0001);
        runCase("Read(v4_parts1_migrate)", p, nullptr, nullptr);
    }
    {
        FakePropertySet p;
        p.PutUint("version", 5);
        p.PutUint("parts", 1);
        p.PutUint("category", 0x0001);
        runCase("Read(v5_parts1_no_migrate)", p, nullptr, nullptr);
    }
    {
        FakePropertySet p;
        p.PutUint("version", 6);
        p.PutUint("parts", 2);
        p.PutUint("gender", 1);
        p.PutUint("category", 0x0001);
        p.PutUint("numoverrides", 0);
        runCase("Read(v6_no_migrate)", p, nullptr, nullptr);
    }
    {
        FakePropertySet p;
        p.PutUint("version", 1);
        p.PutUint("parts", 1);
        p.PutUint("age", 0x04);
        p.PutString("creator", "11223344-5566-7788-99aa-bbccddeeff00");
        runCase("Read(v1_age_no_bit3)", p, nullptr, nullptr);
    }
}

DIFF_TEST(cas_skin_entry_CopyFrom, 0xb76570)
{
    svcfx::AllocatorScope allocScope;

    // Case 1: LoggingSkinSource with 2 overrides -> verify exact call order and deep copy
    {
        alignas(8) uint8_t origBuf[sizeof(cTSSkinEntry)];
        alignas(8) uint8_t oursBuf[sizeof(cTSSkinEntry)];
        BuildOrigSkin(origBuf);
        auto *oursObj = BuildOursSkin(oursBuf);

        // Pre-populate destination with 1 override to ensure clear() releases it
        using AddOvFn = void(__thiscall *)(void *, cITSSkinMaterialOverride *);
        cTSSkinMaterialOverride existing;
        existing.SetShape(99);
        existing.SetSubset("existing_override_to_be_replaced");
        OrigFn<AddOvFn>(0xb73ff0)(origBuf, &existing);
        oursObj->AddMaterialOverride(&existing);

        LoggingSkinSource srcOrig;
        LoggingSkinSource srcOurs;
        auto fillSrc = [](LoggingSkinSource &s) {
            s.mRefCount = 1;
            s.mName = "CopyFromSkinSource";
            s.mSkinTone = MakeKey(1, 2, 3, 4);
            s.mHairTone = MakeKey(5, 6, 7, 8);
            s.mCategory = 0x1234;
            s.mShoe = 7;
            s.mFitness = 2;
            s.mResourceKey = MakeKey(9, 10, 11, 12);
            s.mShapeKey = MakeKey(13, 14, 15, 16);
            cTSSkinMaterialOverride ov0, ov1;
            ov0.SetShape(1);
            ov0.SetSubset("sub0");
            ov0.SetResourceKey(MakeKey(100, 101, 102, 103));
            ov1.SetShape(2);
            ov1.SetSubset("long_subset_for_copyfrom_override_1");
            ov1.SetResourceKey(MakeKey(200, 201, 202, 203));
            s.AddMaterialOverride(&ov0);
            s.AddMaterialOverride(&ov1);
        };
        fillSrc(srcOrig);
        fillSrc(srcOurs);

        auto oFrees1 = RecordFrees([&] {
            CallFaceSlot<void>(origBuf, 0, 31, static_cast<cITSSkinEntryBase *>(&srcOrig));
        });
        auto nFrees1 = RecordFrees([&] {
            CallFaceSlot<void>(oursBuf, 0, 31, static_cast<cITSSkinEntryBase *>(&srcOurs));
        });

        CompareSkinEntry(ctx, "CopyFrom(skin)", origBuf, oursBuf);
        if (oFrees1 != nFrees1) {
            ctx.Fail("CopyFrom(skin): free sizes mismatch (%zu vs %zu)", oFrees1.size(), nFrees1.size());
        }
        if (srcOrig.callLog != srcOurs.callLog) ctx.Fail("CopyFrom(skin): callLog mismatch");
        if (srcOrig.mRefCount != 1 || srcOurs.mRefCount != 1) ctx.Fail("CopyFrom(skin): leaked source refcount");

        // Self-copy safety: copy onto itself (keep refcount >= 1 so QI+Release does not delete stack object)
        auto *origObj = static_cast<cTSSkinEntry *>(static_cast<void *>(origBuf));
        origObj->mRefCount = oursObj->mRefCount = 1;
        auto oFreesSelf = RecordFrees([&] {
            CallFaceSlot<void>(origBuf, 0, 31, static_cast<cITSSkinEntryBase *>(static_cast<void *>(origBuf)));
        });
        auto nFreesSelf = RecordFrees([&] {
            CallFaceSlot<void>(oursBuf, 0, 31, static_cast<cITSSkinEntryBase *>(oursObj));
        });
        CompareSkinEntry(ctx, "CopyFrom(self)", origBuf, oursBuf);
        if (oFreesSelf != nFreesSelf) {
            ctx.Fail("CopyFrom(self): free sizes mismatch (%zu vs %zu)", oFreesSelf.size(), nFreesSelf.size());
        }

        // Source without cITSSkinEntry interface -> base fields copied, skin fields untouched
        LoggingSkinSource baseOnlyOrig;
        LoggingSkinSource baseOnlyOurs;
        baseOnlyOrig.exposeSkinFace = false;
        baseOnlyOurs.exposeSkinFace = false;
        baseOnlyOrig.mName = baseOnlyOurs.mName = "BaseOnlySource";
        baseOnlyOrig.mShoe = baseOnlyOurs.mShoe = 0x9999;
        auto oFreesBase = RecordFrees([&] {
            CallFaceSlot<void>(origBuf, 0, 31, static_cast<cITSSkinEntryBase *>(&baseOnlyOrig));
        });
        auto nFreesBase = RecordFrees([&] {
            CallFaceSlot<void>(oursBuf, 0, 31, static_cast<cITSSkinEntryBase *>(&baseOnlyOurs));
        });
        CompareSkinEntry(ctx, "CopyFrom(baseOnly)", origBuf, oursBuf);
        if (oFreesBase != nFreesBase) {
            ctx.Fail("CopyFrom(baseOnly): free sizes mismatch (%zu vs %zu)", oFreesBase.size(), nFreesBase.size());
        }

        DestroyOrigSkin(origBuf);
        DestroyOursSkin(oursBuf);
    }
}

// ============================================================================
// cTSTextureOverlayEntry tests
// ============================================================================

DIFF_TEST(cas_texture_overlay_entry_CtorDtor, 0xb727f0)
{
    std::mt19937 rng(0x26121802);
    alignas(8) uint8_t origBuf[sizeof(cTSTextureOverlayEntry)];
    alignas(8) uint8_t oursBuf[sizeof(cTSTextureOverlayEntry)];
    for (size_t i = 0; i < sizeof(origBuf); ++i) {
        origBuf[i] = oursBuf[i] = static_cast<uint8_t>(rng());
    }

    void *origRet = BuildOrigTexOverlay(origBuf);
    cTSTextureOverlayEntry *oursRet = BuildOursTexOverlay(oursBuf);
    if (origRet != origBuf || oursRet != reinterpret_cast<cTSTextureOverlayEntry *>(oursBuf)) {
        ctx.Fail("ctor return pointer mismatch");
    }
    CompareTexOverlay(ctx, "Ctor", origBuf, oursBuf);
    if (oursRet->mSkinType != cTSTextureOverlayEntry::kSkinTypeTextureOverlay) {
        ctx.Fail("mSkinType=%u expected 4", oursRet->mSkinType);
    }

    auto *origObj = static_cast<cTSTextureOverlayEntry *>(static_cast<void *>(origBuf));
    origObj->mName = oursRet->mName = "long_texture_overlay_name_for_dtor_check";
    auto oFrees = RecordFrees([&] { DestroyOrigTexOverlay(origBuf); });
    auto nFrees = RecordFrees([&] { DestroyOursTexOverlay(oursBuf); });
    if (oFrees != nFrees) ctx.Fail("Dtor free sizes mismatch");

    // Deleting destructor slot 30 (0xb731a0): flags=0 and flags=1 (frees 0xd0)
    for (uint32_t flags : {0u, 1u}) {
        void *om = ::operator new(sizeof(cTSTextureOverlayEntry));
        void *nm = ::operator new(sizeof(cTSTextureOverlayEntry));
        BuildOrigTexOverlay(om);
        auto *no = BuildOursTexOverlay(nm);
        auto *oo = static_cast<cTSTextureOverlayEntry *>(om);
        oo->mName = no->mName = "long_deleting_dtor_texoverlay_name";

        void *oRet = nullptr;
        void *nRet = nullptr;
        auto oDel = RecordFrees([&] { oRet = CallFaceSlot<void *>(om, 0, 30, flags); });
        auto nDel = RecordFrees([&] { nRet = CallFaceSlot<void *>(nm, 0, 30, flags); });
        if (oRet != om || nRet != nm) ctx.Fail("DeletingDtor(%u) return ptr mismatch", flags);
        if (oDel != nDel) ctx.Fail("DeletingDtor(%u) free sizes mismatch", flags);
        if ((flags & 1u) == 0) {
            ::operator delete(om, sizeof(cTSTextureOverlayEntry));
            ::operator delete(nm, sizeof(cTSTextureOverlayEntry));
        }
    }
}

DIFF_TEST(cas_texture_overlay_entry_AllVTableSlots, 0xb7bdc0)
{
    alignas(8) uint8_t origBuf[sizeof(cTSTextureOverlayEntry)];
    alignas(8) uint8_t oursBuf[sizeof(cTSTextureOverlayEntry)];
    BuildOrigTexOverlay(origBuf);
    auto *oursObj = BuildOursTexOverlay(oursBuf);
    auto *origObj = static_cast<cTSTextureOverlayEntry *>(static_cast<void *>(origBuf));

    origObj->mProduct = oursObj->mProduct = 5;
    origObj->mName = oursObj->mName = "TexOverlaySlotTest";
    origObj->mFamily = oursObj->mFamily = MakeKey(1, 2, 3, 4);
    origObj->mSkinTone = oursObj->mSkinTone = MakeKey(0x10, 0x20, 0x30, 0x40);
    origObj->mHairTone = oursObj->mHairTone = MakeKey(0x50, 0x60, 0x70, 0x80);
    origObj->mLayer = oursObj->mLayer = 0x11223344;
    origObj->mBin = oursObj->mBin = 0x55667788;
    origObj->mCategory = oursObj->mCategory = 0xa55a;
    origObj->mMaterialKey = oursObj->mMaterialKey = MakeKey(0xaa, 0xbb, 0xcc, 0xdd);
    origObj->mMaskMaterialKey = oursObj->mMaskMaterialKey = MakeKey(0xee, 0xff, 0x01, 0x02);
    origObj->mSubtype = oursObj->mSubtype = 0x13579bdf;
    origObj->mCoatColor = oursObj->mCoatColor = 0x2468ace0;

    // QueryInterface across all 4 faces (+0, +4, +8, +0x78)
    const uint32_t iids[] = {
        cTSSkinBase::kUnknownIid,
        cTSSkinBase::kPersistResourceIid,
        cITSSkinEntryBase::kInterfaceId,
        nTSCASCore::cITSBinableResource::kInterfaceId,
        cTSSkinBase::kSelfDescribingIid,
        cITSTextureOverlayEntry::kInterfaceId,
        cITSSkinEntry::kInterfaceId,
        0xdeadbeefu,
    };
    for (uint32_t faceOff : kFaceOffsets) {
        for (uint32_t iid : iids) {
            void *oOut = reinterpret_cast<void *>(static_cast<uintptr_t>(0x22222222));
            void *nOut = reinterpret_cast<void *>(static_cast<uintptr_t>(0x22222222));
            const bool oOk = CallFaceSlot<bool>(origBuf, faceOff, 0, iid, &oOut);
            const bool nOk = CallFaceSlot<bool>(oursBuf, faceOff, 0, iid, &nOut);
            if (oOk != nOk) ctx.Fail("QI(+0x%x, 0x%x): ret %d != %d", faceOff, iid, oOk, nOk);
            if (oOk) {
                const ptrdiff_t oDelta = static_cast<uint8_t *>(oOut) - origBuf;
                const ptrdiff_t nDelta = static_cast<uint8_t *>(nOut) - oursBuf;
                if (oDelta != nDelta) {
                    ctx.Fail("QI(+0x%x, 0x%x): offset %td != %td", faceOff, iid, oDelta, nDelta);
                }
            } else if (oOut != nOut) {
                ctx.Fail("QI(+0x%x, 0x%x): modified out on failure", faceOff, iid);
            }
            if (origObj->mRefCount != oursObj->mRefCount) {
                ctx.Fail("QI(+0x%x, 0x%x): refcount %u != %u", faceOff, iid, origObj->mRefCount, oursObj->mRefCount);
            }
        }
    }

    // AddRef & Release across all 4 faces
    for (uint32_t faceOff : kFaceOffsets) {
        if (CallFaceSlot<uint32_t>(origBuf, faceOff, 1) != CallFaceSlot<uint32_t>(oursBuf, faceOff, 1)) {
            ctx.Fail("AddRef(+0x%x) mismatch", faceOff);
        }
        if (CallFaceSlot<uint32_t>(origBuf, faceOff, 2) != CallFaceSlot<uint32_t>(oursBuf, faceOff, 2)) {
            ctx.Fail("Release(+0x%x) mismatch", faceOff);
        }
    }

    // +4 slot 3 (GetProduct) & +8 slots 3..4 (Describe, DescribeMore)
    if (CallFaceSlot<uint16_t>(origBuf, 4, 3) != CallFaceSlot<uint16_t>(oursBuf, 4, 3)) {
        ctx.Fail("+4 GetProduct mismatch");
    }
    cRZString oDesc, nDesc;
    if (CallFaceSlot<bool>(origBuf, 8, 3, static_cast<cIGZString *>(&oDesc)) !=
            CallFaceSlot<bool>(oursBuf, 8, 3, static_cast<cIGZString *>(&nDesc)) ||
        std::strcmp(oDesc.ToChar(), nDesc.ToChar()) != 0) {
        ctx.Fail("+8 Describe mismatch");
    }
    if (CallFaceSlot<bool>(origBuf, 8, 4, static_cast<void *>(&oDesc)) !=
            CallFaceSlot<bool>(oursBuf, 8, 4, static_cast<void *>(&nDesc)) ||
        std::strcmp(oDesc.ToChar(), nDesc.ToChar()) != 0) {
        ctx.Fail("+8 DescribeMore mismatch");
    }

    // +0x78 slots 3..13
    {
        auto *ob = CallFaceSlot<cITSSkinEntryBase *>(origBuf, 0x78, 3);
        auto *nb = CallFaceSlot<cITSSkinEntryBase *>(oursBuf, 0x78, 3);
        if (reinterpret_cast<uint8_t *>(ob) != origBuf || reinterpret_cast<uint8_t *>(nb) != oursBuf) {
            ctx.Fail("+0x78 slot 3 GetSkinEntryBase mismatch");
        }
    }
    if (CallFaceSlot<uint32_t>(origBuf, 0x78, 4) != CallFaceSlot<uint32_t>(oursBuf, 0x78, 4)) {
        ctx.Fail("+0x78 slot 4 GetSubtype mismatch");
    }
    {
        const auto *of = CallFaceSlot<const cGZPersistResourceKey *>(origBuf, 0x78, 5);
        const auto *nf = CallFaceSlot<const cGZPersistResourceKey *>(oursBuf, 0x78, 5);
        if (!SameKey(*of, *nf) || reinterpret_cast<const uint8_t *>(of) - origBuf !=
                                      reinterpret_cast<const uint8_t *>(nf) - oursBuf) {
            ctx.Fail("+0x78 slot 5 GetFamily mismatch");
        }
    }
    if (CallFaceSlot<uint32_t>(origBuf, 0x78, 6) != CallFaceSlot<uint32_t>(oursBuf, 0x78, 6)) {
        ctx.Fail("+0x78 slot 6 GetLayer mismatch");
    }
    if (CallFaceSlot<uint32_t>(origBuf, 0x78, 7) != CallFaceSlot<uint32_t>(oursBuf, 0x78, 7)) {
        ctx.Fail("+0x78 slot 7 GetBin mismatch");
    }
    if (!SameKey(*CallFaceSlot<const cGZPersistResourceKey *>(origBuf, 0x78, 8),
                 *CallFaceSlot<const cGZPersistResourceKey *>(oursBuf, 0x78, 8))) {
        ctx.Fail("+0x78 slot 8 GetSkinTone mismatch");
    }
    if (!SameKey(*CallFaceSlot<const cGZPersistResourceKey *>(origBuf, 0x78, 9),
                 *CallFaceSlot<const cGZPersistResourceKey *>(oursBuf, 0x78, 9))) {
        ctx.Fail("+0x78 slot 9 GetHairTone mismatch");
    }
    if (CallFaceSlot<uint32_t>(origBuf, 0x78, 10) != CallFaceSlot<uint32_t>(oursBuf, 0x78, 10)) {
        ctx.Fail("+0x78 slot 10 GetCoatColor mismatch");
    }
    if (!SameKey(CallFaceSlot<cGZPersistResourceKey>(origBuf, 0x78, 11),
                 CallFaceSlot<cGZPersistResourceKey>(oursBuf, 0x78, 11))) {
        ctx.Fail("+0x78 slot 11 GetMaterialKey mismatch");
    }
    if (!SameKey(CallFaceSlot<cGZPersistResourceKey>(origBuf, 0x78, 12),
                 CallFaceSlot<cGZPersistResourceKey>(oursBuf, 0x78, 12))) {
        ctx.Fail("+0x78 slot 12 GetMaskMaterialKey mismatch");
    }
    if (CallFaceSlot<uint16_t>(origBuf, 0x78, 13) != CallFaceSlot<uint16_t>(oursBuf, 0x78, 13)) {
        ctx.Fail("+0x78 slot 13 GetCategory mismatch");
    }

    DestroyOrigTexOverlay(origBuf);
    DestroyOursTexOverlay(oursBuf);

    // Final Release through +0x78 face
    void *om = ::operator new(sizeof(cTSTextureOverlayEntry));
    void *nm = ::operator new(sizeof(cTSTextureOverlayEntry));
    BuildOrigTexOverlay(om);
    auto *no = BuildOursTexOverlay(nm);
    auto *oo = static_cast<cTSTextureOverlayEntry *>(om);
    oo->mRefCount = no->mRefCount = 1;
    uint32_t oRet = 0, nRet = 0;
    auto oFrees = RecordFrees([&] { oRet = CallFaceSlot<uint32_t>(om, 0x78, 2); });
    auto nFrees = RecordFrees([&] { nRet = CallFaceSlot<uint32_t>(nm, 0x78, 2); });
    if (oRet != 0 || nRet != 0 || oFrees != nFrees) ctx.Fail("Release(+0x78) delete mismatch");
}

DIFF_TEST(cas_texture_overlay_entry_Setters, 0xb817a0)
{
    alignas(8) uint8_t origBuf[sizeof(cTSTextureOverlayEntry)];
    alignas(8) uint8_t oursBuf[sizeof(cTSTextureOverlayEntry)];
    BuildOrigTexOverlay(origBuf);
    auto *oursObj = BuildOursTexOverlay(oursBuf);

    using SetU32Fn = void(__thiscall *)(void *, uint32_t);
    using SetKeyFn = void(__thiscall *)(void *, const cGZPersistResourceKey *);

    // SetCategory (0xb817a0) with upper junk bits
    OrigFn<SetU32Fn>(0xb817a0)(origBuf, 0xfeedbeef);
    oursObj->SetCategory(static_cast<uint16_t>(0xfeedbeef));
    CompareTexOverlay(ctx, "SetCategory", origBuf, oursBuf);

    // SetBin (0x739b90 folded)
    OrigFn<SetU32Fn>(0x739b90)(origBuf, 0x11223344);
    oursObj->SetBin(0x11223344);
    CompareTexOverlay(ctx, "SetBin", origBuf, oursBuf);

    // SetSubtype (0xb81ce0 folded)
    OrigFn<SetU32Fn>(0xb81ce0)(origBuf, 0x55667788);
    oursObj->SetSubtype(0x55667788);
    CompareTexOverlay(ctx, "SetSubtype", origBuf, oursBuf);

    // SetCoatColor (0xb81b30 folded)
    OrigFn<SetU32Fn>(0xb81b30)(origBuf, 0x99aabbcc);
    oursObj->SetCoatColor(0x99aabbcc);
    CompareTexOverlay(ctx, "SetCoatColor", origBuf, oursBuf);

    // SetMaterialKey (0xb81a90)
    const cGZPersistResourceKey mk = MakeKey(11, 22, 33, 44);
    OrigFn<SetKeyFn>(0xb81a90)(origBuf, &mk);
    oursObj->SetMaterialKey(mk);
    CompareTexOverlay(ctx, "SetMaterialKey", origBuf, oursBuf);

    DestroyOrigTexOverlay(origBuf);
    DestroyOursTexOverlay(oursBuf);
}

DIFF_TEST(cas_texture_overlay_entry_WriteToPropertySet, 0xb79a10)
{
    svcfx::AllocatorScope allocScope;
    FakePersistSystem fakePersist = FakePersistSystem::Make();
    PersistSystemScope persistScope(&fakePersist);

    // Test all combinations:
    //  0: skinType==4 ("textureoverlay"), zero maskMaterialKey (Remove), coatColor==0 (Remove), context==nullptr
    //  1..4: each of the 4 dwords of maskMaterialKey non-zero individually (Set), coatColor!=0 (Set), skinType!=4
    for (int mode = 0; mode < 5; ++mode) {
        alignas(8) uint8_t origBuf[sizeof(cTSTextureOverlayEntry)];
        alignas(8) uint8_t oursBuf[sizeof(cTSTextureOverlayEntry)];
        BuildOrigTexOverlay(origBuf);
        auto *oursObj = BuildOursTexOverlay(oursBuf);
        auto *origObj = static_cast<cTSTextureOverlayEntry *>(static_cast<void *>(origBuf));

        origObj->mName = oursObj->mName = "TexOverlayWrite";
        origObj->mSkinTone = oursObj->mSkinTone = MakeKey(0x11112222, 0x33334444, 0x55556666, 0x77778888);
        origObj->mHairTone = oursObj->mHairTone = MakeKey(0xaaaa1111, 0xbbbb2222, 0xcccc3333, 0xdddd4444);
        origObj->mSubtype = oursObj->mSubtype = static_cast<uint32_t>(mode + 1);
        origObj->mLayer = oursObj->mLayer = 10 + static_cast<uint32_t>(mode);
        origObj->mBin = oursObj->mBin = 20 + static_cast<uint32_t>(mode);
        origObj->mCategory = oursObj->mCategory = 0x0007u;
        origObj->mSkinType = oursObj->mSkinType = (mode == 0) ? 4u : 9u;
        origObj->mMaterialKey = oursObj->mMaterialKey = MakeKey(1, 2, 3, 4);
        origObj->mCoatColor = oursObj->mCoatColor = (mode == 0) ? 0u : 0x00ff0088u;

        cGZPersistResourceKey maskKey{};
        if (mode == 1) maskKey.type = 1;
        if (mode == 2) maskKey.group = 1;
        if (mode == 3) maskKey.instance = 1;
        if (mode == 4) maskKey.resource = 1;
        origObj->mMaskMaterialKey = oursObj->mMaskMaterialKey = maskKey;

        FakePropertySet origProps;
        FakePropertySet oursProps;
        ResourceKeyVector origKeys;
        ResourceKeyVector oursKeys;
        if (mode > 0) {
            origKeys.push_back(MakeKey(1, 2, 3, 4));
            oursKeys.push_back(MakeKey(1, 2, 3, 4));
        }

        void *oCtx = (mode == 0) ? nullptr : static_cast<void *>(&origKeys);
        void *nCtx = (mode == 0) ? nullptr : static_cast<void *>(&oursKeys);

        int64_t oBlocks = 0;
        {
            AllocationCounter origAlloc;
            CallFaceSlot<void>(origBuf, 0, 28, static_cast<cIGZPropertySetString *>(&origProps), oCtx);
            oBlocks = origAlloc.Blocks();
        }

        int64_t nBlocks = 0;
        {
            AllocationCounter oursAlloc;
            CallFaceSlot<void>(oursBuf, 0, 28, static_cast<cIGZPropertySetString *>(&oursProps), nCtx);
            nBlocks = oursAlloc.Blocks();
        }

        if (origProps.events != oursProps.events) {
            ctx.Fail("WriteToPropertySet(mode=%d): events mismatch", mode);
        }
        if (origKeys.size() != oursKeys.size()) {
            ctx.Fail("WriteToPropertySet(mode=%d): keyList size %zu != %zu", mode, origKeys.size(), oursKeys.size());
        } else {
            for (size_t i = 0; i < origKeys.size(); ++i) {
                if (!SameKey(origKeys[i], oursKeys[i])) {
                    ctx.Fail("WriteToPropertySet(mode=%d): keyList[%zu] mismatch", mode, i);
                }
            }
        }
        if (oBlocks != nBlocks) {
            ctx.Fail("WriteToPropertySet(mode=%d): AllocationCounter blocks %lld != %lld", mode, oBlocks, nBlocks);
        }

        DestroyOrigTexOverlay(origBuf);
        DestroyOursTexOverlay(oursBuf);
    }
}

DIFF_TEST(cas_texture_overlay_entry_ReadFromPropertySet, 0xb81020)
{
    svcfx::AllocatorScope allocScope;

    auto runCase = [&](const char *label, const FakePropertySet &seedProps, const ResourceKeyVector *seedKeys,
                       cIGZPersistDBSegment *seg) {
        alignas(8) uint8_t origBuf[sizeof(cTSTextureOverlayEntry)];
        alignas(8) uint8_t oursBuf[sizeof(cTSTextureOverlayEntry)];
        BuildOrigTexOverlay(origBuf);
        BuildOursTexOverlay(oursBuf);

        FakePropertySet oProps;
        oProps.entries = seedProps.entries;
        FakePropertySet nProps;
        nProps.entries = seedProps.entries;

        ResourceKeyVector oKeys, nKeys;
        void *oCtx = nullptr;
        void *nCtx = nullptr;
        if (seedKeys != nullptr) {
            oKeys = *seedKeys;
            nKeys = *seedKeys;
            oCtx = &oKeys;
            nCtx = &nKeys;
        }

        int64_t oBlocks = 0;
        {
            AllocationCounter origAlloc;
            CallFaceSlot<void>(origBuf, 0, 29, static_cast<cIGZPropertySetString *>(&oProps), oCtx, seg);
            oBlocks = origAlloc.Blocks();
        }
        int64_t nBlocks = 0;
        {
            AllocationCounter oursAlloc;
            CallFaceSlot<void>(oursBuf, 0, 29, static_cast<cIGZPropertySetString *>(&nProps), nCtx, seg);
            nBlocks = oursAlloc.Blocks();
        }

        CompareTexOverlay(ctx, label, origBuf, oursBuf);
        if (oProps.events != nProps.events) {
            ctx.Fail("%s: property events mismatch (%zu vs %zu)", label, oProps.events.size(), nProps.events.size());
        }
        if (oBlocks != nBlocks) {
            ctx.Fail("%s: AllocationCounter blocks %lld != %lld", label, oBlocks, nBlocks);
        }
        if (oKeys.size() != nKeys.size()) {
            ctx.Fail("%s: keyList size %zu != %zu", label, oKeys.size(), nKeys.size());
        } else {
            for (size_t i = 0; i < oKeys.size(); ++i) {
                if (!SameKey(oKeys[i], nKeys[i])) {
                    ctx.Fail("%s: keyList[%zu] mismatch", label, i);
                }
            }
        }

        DestroyOrigTexOverlay(origBuf);
        DestroyOursTexOverlay(oursBuf);
    };

    // Case 0: empty property set
    {
        FakePropertySet p;
        runCase("Read(empty)", p, nullptr, nullptr);
    }

    // Case 1: v1 with age bit 3 -> |= 0x40, category bit 0 -> |= 0x1000, BOTH legacy materialrestypeid AND context
    //         present (verifies independent if, not else-if!)
    {
        FakePropertySet p;
        p.PutUint("version", 1);
        p.PutUint("age", 0x08);
        p.PutUint("subtype", 3);
        p.PutUint("bin", 7);
        p.PutUint("layer", 2);
        p.PutUint("category", 0x0003);
        p.PutUint("coatcolor", 0x00aabbcc);
        p.PutUint("materialrestypeid", 0x11111111);
        p.PutUint("materialgroupid", 0x22222222);
        p.PutUint("materialinstanceid", 0x33333333);
        p.PutUint("materialresourceid", 0x44444444);
        p.PutUint("materialkeyidx", 0);
        p.PutUint("maskMaterialkeyidx", 1);
        p.PutString("skintone", "01020304-0506-0708-090a-0b0c0d0e0f10");
        p.PutString("hairtone", "a1a2a3a4-b1b2-c1c2-d1d2-e1e2e3e4e5e6");

        ResourceKeyVector keys;
        keys.push_back(MakeKey(100, 101, 102, 103));
        keys.push_back(MakeKey(200, 201, 202, 203));
        runCase("Read(v1_both_legacy_and_indexed)", p, &keys, nullptr);
    }

    // Case 2: legacy only (context==nullptr), v6 (no category migration), age without bit 3
    {
        FakePropertySet p;
        p.PutUint("version", 6);
        p.PutUint("age", 0x04);
        p.PutUint("category", 0x0001);
        p.PutUint("materialrestypeid", 0x55555555);
        p.PutUint("materialgroupid", 0x66666666);
        p.PutUint("materialinstanceid", 0x77777777);
        p.PutUint("materialresourceid", 0x88888888);
        runCase("Read(v6_legacy_only)", p, nullptr, nullptr);
    }

    // Case 3: context!=nullptr, out-of-range key indices, v5 category with bit 0 set (boundary for <6) & clear,
    //         v1 age without bit 3
    {
        FakePropertySet p;
        p.PutUint("version", 5);
        p.PutUint("category", 0x0001);
        runCase("Read(v5_cat_bit0_migrate)", p, nullptr, nullptr);
    }
    {
        FakePropertySet p;
        p.PutUint("version", 5);
        p.PutUint("category", 0x0002);
        p.PutUint("materialkeyidx", 10);
        p.PutUint("maskMaterialkeyidx", 10);
        ResourceKeyVector keys;
        keys.push_back(MakeKey(1, 2, 3, 4));
        runCase("Read(v5_oob_indices)", p, &keys, nullptr);
    }
    {
        FakePropertySet p;
        p.PutUint("version", 1);
        p.PutUint("age", 0x08);
        runCase("Read(v1_age_migrate_only)", p, nullptr, nullptr);
    }
    {
        FakePropertySet p;
        p.PutUint("version", 1);
        p.PutUint("age", 0x04);
        runCase("Read(v1_age_no_bit3)", p, nullptr, nullptr);
    }
}

DIFF_TEST(cas_texture_overlay_entry_CopyFrom, 0xb76860)
{
    alignas(8) uint8_t origBuf[sizeof(cTSTextureOverlayEntry)];
    alignas(8) uint8_t oursBuf[sizeof(cTSTextureOverlayEntry)];
    BuildOrigTexOverlay(origBuf);
    auto *oursObj = BuildOursTexOverlay(oursBuf);

    LoggingTexOverlaySource srcOrig;
    LoggingTexOverlaySource srcOurs;
    auto fillSrc = [](LoggingTexOverlaySource &s) {
        s.mRefCount = 1;
        s.mName = "CopyFromTexSource";
        s.mSkinTone = MakeKey(1, 2, 3, 4);
        s.mHairTone = MakeKey(5, 6, 7, 8);
        s.mLayer = 12;
        s.mBin = 34;
        s.mCategory = 0x5678;
        s.mMaterialKey = MakeKey(9, 10, 11, 12);
        s.mMaskMaterialKey = MakeKey(13, 14, 15, 16);
        s.mSubtype = 7;
        s.mCoatColor = 0x00112233;
    };
    fillSrc(srcOrig);
    fillSrc(srcOurs);

    int64_t oBlocks = 0;
    auto oFrees = RecordFrees([&] {
        AllocationCounter alloc;
        CallFaceSlot<void>(origBuf, 0, 31, static_cast<cITSSkinEntryBase *>(&srcOrig));
        oBlocks = alloc.Blocks();
    });
    int64_t nBlocks = 0;
    auto nFrees = RecordFrees([&] {
        AllocationCounter alloc;
        CallFaceSlot<void>(oursBuf, 0, 31, static_cast<cITSSkinEntryBase *>(&srcOurs));
        nBlocks = alloc.Blocks();
    });
    CompareTexOverlay(ctx, "CopyFrom(tex)", origBuf, oursBuf);
    if (oFrees != nFrees) ctx.Fail("CopyFrom(tex): free sizes mismatch");
    if (oBlocks != nBlocks) ctx.Fail("CopyFrom(tex): AllocationCounter blocks %lld != %lld", oBlocks, nBlocks);
    if (srcOrig.callLog != srcOurs.callLog) ctx.Fail("CopyFrom(tex): callLog mismatch");
    if (srcOrig.mRefCount != 1 || srcOurs.mRefCount != 1) ctx.Fail("CopyFrom(tex): leaked source refcount");

    // Self-copy (keep refcount >= 1 so QI+Release does not delete stack object)
    auto *origObj = static_cast<cTSTextureOverlayEntry *>(static_cast<void *>(origBuf));
    origObj->mRefCount = oursObj->mRefCount = 1;
    auto oFreesSelf = RecordFrees([&] {
        CallFaceSlot<void>(origBuf, 0, 31, static_cast<cITSSkinEntryBase *>(static_cast<void *>(origBuf)));
    });
    auto nFreesSelf = RecordFrees([&] {
        CallFaceSlot<void>(oursBuf, 0, 31, static_cast<cITSSkinEntryBase *>(oursObj));
    });
    CompareTexOverlay(ctx, "CopyFrom(self)", origBuf, oursBuf);
    if (oFreesSelf != nFreesSelf) ctx.Fail("CopyFrom(self): free sizes mismatch");

    // Source without cITSTextureOverlayEntry face
    LoggingTexOverlaySource baseOnlyOrig;
    LoggingTexOverlaySource baseOnlyOurs;
    baseOnlyOrig.exposeTexFace = false;
    baseOnlyOurs.exposeTexFace = false;
    baseOnlyOrig.mName = baseOnlyOurs.mName = "BaseOnlyTexSource";
    baseOnlyOrig.mLayer = baseOnlyOurs.mLayer = 999;
    auto oFreesBase = RecordFrees([&] {
        CallFaceSlot<void>(origBuf, 0, 31, static_cast<cITSSkinEntryBase *>(&baseOnlyOrig));
    });
    auto nFreesBase = RecordFrees([&] {
        CallFaceSlot<void>(oursBuf, 0, 31, static_cast<cITSSkinEntryBase *>(&baseOnlyOurs));
    });
    CompareTexOverlay(ctx, "CopyFrom(baseOnly)", origBuf, oursBuf);
    if (oFreesBase != nFreesBase) ctx.Fail("CopyFrom(baseOnly): free sizes mismatch");

    DestroyOrigTexOverlay(origBuf);
    DestroyOursTexOverlay(oursBuf);
}

DIFF_TEST(cas_skin_and_texture_overlay_Adapters, 0xb72d10)
{
    // cTSSkinEntryAdapters Construct / Destruct (trap vtables installed before Destruct prove non-virtual dispatch)
    alignas(8) uint8_t skinBuf[sizeof(cTSSkinEntry)];
    cTSSkinEntry *skin = cTSSkinEntryAdapters::Construct(reinterpret_cast<cTSSkinEntry *>(skinBuf), nullptr);
    if (skin != reinterpret_cast<cTSSkinEntry *>(skinBuf)) ctx.Fail("cTSSkinEntry Construct adapter ptr mismatch");
    skin->mName = "long_skin_adapter_name_heap_alloc";
    cTSSkinMaterialOverride ov;
    ov.SetShape(1);
    ov.SetSubset("adapter_sub");
    skin->AddMaterialOverride(&ov);
    auto *trapFn = +[](void *, void *) { std::abort(); };
    void *trapSlots[32];
    for (void *&slot : trapSlots) {
        slot = reinterpret_cast<void *>(trapFn);
    }
    for (uint32_t off : kFaceOffsets) {
        shape::VTableAt(skinBuf, off) = trapSlots;
    }
    cTSSkinEntryAdapters::Destruct(skin, nullptr);

    // cTSTextureOverlayEntryAdapters Construct / Destruct
    alignas(8) uint8_t texBuf[sizeof(cTSTextureOverlayEntry)];
    cTSTextureOverlayEntry *tex =
        cTSTextureOverlayEntryAdapters::Construct(reinterpret_cast<cTSTextureOverlayEntry *>(texBuf), nullptr);
    if (tex != reinterpret_cast<cTSTextureOverlayEntry *>(texBuf)) {
        ctx.Fail("cTSTextureOverlayEntry Construct adapter ptr mismatch");
    }
    tex->mName = "long_tex_adapter_name_heap_alloc";
    for (uint32_t off : kFaceOffsets) {
        shape::VTableAt(texBuf, off) = trapSlots;
    }
    cTSTextureOverlayEntryAdapters::Destruct(tex, nullptr);
}

} // namespace
