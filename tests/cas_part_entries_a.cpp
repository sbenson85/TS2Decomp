// Differential tests for nTSCASCore::cTSPartModifierEntry, nTSCASCore::cTSPartArchetypeEntry, and
// nTSCASCore::cTSPartBodyOptionEntry (4-face MI standalone-shape subclasses of nTSCASCore::cTSSkinBase).
//
// Coverage summary:
//   - REGISTER_VT_PAIRS for all 12 faces:
//       cTSPartModifierEntry:   0xe89eac/+0, 0xe89f30/+4, 0xe89f44/+8, 0xe89f5c/+0x78
//       cTSPartArchetypeEntry:  0xe89ddc/+0, 0xe89e60/+4, 0xe89e74/+8, 0xe89e8c/+0x78
//       cTSPartBodyOptionEntry: 0xe89fa4/+0, 0xe8a028/+4, 0xe8a03c/+8, 0xe8a054/+0x78
//   - cTSPartModifierEntry: ctor (0xb72060, narrowing skips unwritten 3B padding at +0x19..+0x1b in cTSSkinBase and
//     2B padding at +0xae..+0xaf in 0xb72060), dtor (0xb72a00), deleting dtor slot 30 (0xb73040), adapters with trap
//     vtables, all 4 faces & all vtable slots (QI 0xb7baf0 + thunks 0xb7bb21/0xb7bb29/0xb7bb31, +0x78 slots 3..16
//     including GetImageId 0xb7a6d0 and folded getters), non-virtual helpers (ClearImageIds 0xb75dd0, SetImageId
//     0xb81990, SetCompareAge 0xb817b0, SetCompareGender 0xb817c0, folded SetValidRange 0xa588d0, SetPositiveScale
//     0xb81b60, SetNegativeScale 0xb81b10, SetPositiveLimit 0xb81b40, SetNegativeLimit 0xb81af0), WriteToPropertySet
//     (0xb78020), ReadFromPropertySet (0xb7f610), CopyFrom (0xb761f0).
//   - cTSPartArchetypeEntry: ctor (0xb71f60, narrowing skips unwritten 3B padding at +0x19..+0x1b), dtor (0xb729c0),
//     deleting dtor slot 30 (0xb72fe0), adapters with trap vtables, all 4 faces & all vtable slots (QI 0xb7ba40 +
//     thunks 0xb7ba71/0xb7ba79/0xb7ba81, +0x78 slots 3..6), WriteToPropertySet (0xb77cd0), ReadFromPropertySet
//     (0xb7f2a0), CopyFrom (0xb760d0).
//   - cTSPartBodyOptionEntry: ctor (0xb71ff0, narrowing skips unwritten 3B padding at +0x19..+0x1b), dtor (0xb729e0),
//     deleting dtor slot 30 (0xb73010), adapters with trap vtables, all 4 faces & all vtable slots (QI 0xb7ba90 for
//     both 0xd1954459 and concrete class IID 0xd1954460 + thunks 0xb7bad8/0xb7bae0/0xb7bae8, +0x78 slots 3..6),
//     folded SetSubtype (0x230b00), WriteToPropertySet (0xb77e60), ReadFromPropertySet (0xb7f4c0), CopyFrom
//     (0xb76160).

#include "cas/cTSMeshOverlayEntry.h" // nTSCASCore::ResourceKeyVector
#include "cas/cTSPartArchetypeEntry.h"
#include "cas/cTSPartBodyOptionEntry.h"
#include "cas/cTSPartModifierEntry.h"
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
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <new>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace {

using difftest::AllocationCounter;
using difftest::FreeRecorder;
using nTSCASCore::cITSPartArchetypeEntry;
using nTSCASCore::cITSPartBodyOptionEntry;
using nTSCASCore::cITSPartModifierEntry;
using nTSCASCore::cITSSkinEntryBase;
using nTSCASCore::cTSPartArchetypeEntry;
using nTSCASCore::cTSPartArchetypeEntryAdapters;
using nTSCASCore::cTSPartBodyOptionEntry;
using nTSCASCore::cTSPartBodyOptionEntryAdapters;
using nTSCASCore::cTSPartModifierEntry;
using nTSCASCore::cTSPartModifierEntryAdapters;
using nTSCASCore::cTSSkinBase;
using nTSCASCore::ResourceKeyVector;

template <class T, size_t FaceOffset> const void *OwnVTable()
{
    static const T probe;
    const void *vt = nullptr;
    std::memcpy(&vt, reinterpret_cast<const uint8_t *>(&probe) + FaceOffset, sizeof(vt));
    return vt;
}

const vtpair::Entry kPartEntryVtPairs[] = {
    {"cTSPartModifierEntry", cTSPartModifierEntry::kPrimaryVTable, &OwnVTable<cTSPartModifierEntry, 0>},
    {"cTSPartModifierEntry+4", cTSPartModifierEntry::kBinableVTable, &OwnVTable<cTSPartModifierEntry, 4>},
    {"cTSPartModifierEntry+8", cTSPartModifierEntry::kSelfDescribingVTable, &OwnVTable<cTSPartModifierEntry, 8>},
    {"cTSPartModifierEntry+120", cTSPartModifierEntry::kPartModifierVTable, &OwnVTable<cTSPartModifierEntry, 0x78>},
    {"cTSPartArchetypeEntry", cTSPartArchetypeEntry::kPrimaryVTable, &OwnVTable<cTSPartArchetypeEntry, 0>},
    {"cTSPartArchetypeEntry+4", cTSPartArchetypeEntry::kBinableVTable, &OwnVTable<cTSPartArchetypeEntry, 4>},
    {"cTSPartArchetypeEntry+8", cTSPartArchetypeEntry::kSelfDescribingVTable, &OwnVTable<cTSPartArchetypeEntry, 8>},
    {"cTSPartArchetypeEntry+120", cTSPartArchetypeEntry::kPartArchetypeVTable, &OwnVTable<cTSPartArchetypeEntry, 0x78>},
    {"cTSPartBodyOptionEntry", cTSPartBodyOptionEntry::kPrimaryVTable, &OwnVTable<cTSPartBodyOptionEntry, 0>},
    {"cTSPartBodyOptionEntry+4", cTSPartBodyOptionEntry::kBinableVTable, &OwnVTable<cTSPartBodyOptionEntry, 4>},
    {"cTSPartBodyOptionEntry+8", cTSPartBodyOptionEntry::kSelfDescribingVTable, &OwnVTable<cTSPartBodyOptionEntry, 8>},
    {"cTSPartBodyOptionEntry+120", cTSPartBodyOptionEntry::kPartBodyOptionVTable,
     &OwnVTable<cTSPartBodyOptionEntry, 0x78>},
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

void *BuildOrigModifier(void *mem) { return OrigFn<void *(__thiscall *)(void *)>(0xb72060)(mem); }
void DestroyOrigModifier(void *mem) { OrigFn<void(__thiscall *)(void *)>(0xb72a00)(mem); }
cTSPartModifierEntry *BuildOursModifier(void *mem) { return ::new (mem) cTSPartModifierEntry; }
void DestroyOursModifier(void *mem) { static_cast<cTSPartModifierEntry *>(mem)->cTSPartModifierEntry::~cTSPartModifierEntry(); }

void *BuildOrigArchetype(void *mem) { return OrigFn<void *(__thiscall *)(void *)>(0xb71f60)(mem); }
void DestroyOrigArchetype(void *mem) { OrigFn<void(__thiscall *)(void *)>(0xb729c0)(mem); }
cTSPartArchetypeEntry *BuildOursArchetype(void *mem) { return ::new (mem) cTSPartArchetypeEntry; }
void DestroyOursArchetype(void *mem) { static_cast<cTSPartArchetypeEntry *>(mem)->cTSPartArchetypeEntry::~cTSPartArchetypeEntry(); }

void *BuildOrigBodyOption(void *mem) { return OrigFn<void *(__thiscall *)(void *)>(0xb71ff0)(mem); }
void DestroyOrigBodyOption(void *mem) { OrigFn<void(__thiscall *)(void *)>(0xb729e0)(mem); }
cTSPartBodyOptionEntry *BuildOursBodyOption(void *mem) { return ::new (mem) cTSPartBodyOptionEntry; }
void DestroyOursBodyOption(void *mem) { static_cast<cTSPartBodyOptionEntry *>(mem)->cTSPartBodyOptionEntry::~cTSPartBodyOptionEntry(); }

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

bool CompareVTables4(difftest::Context &ctx, const char *label, const void *origMem, const void *oursMem)
{
    for (unsigned f = 0; f < 4; ++f) {
        const uint32_t ow = shape::Word(origMem, kFaceOffsets[f]);
        const uint32_t nw = shape::Word(oursMem, kFaceOffsets[f]);
        if (!vtpair::Same(ow, nw)) {
            ctx.Fail("%s: face +%u vtable mismatch orig=0x%08x ours=0x%08x", label, kFaceOffsets[f], ow, nw);
            return false;
        }
    }
    return true;
}

void CompareModifier(difftest::Context &ctx, const char *label, const void *origMem, const void *oursMem)
{
    if (!CompareVTables4(ctx, label, origMem, oursMem)) return;
    const auto *o = static_cast<const cTSPartModifierEntry *>(origMem);
    const auto *n = static_cast<const cTSPartModifierEntry *>(oursMem);
    CompareSkinBaseFields(ctx, label, o, n);
    if (!SameKey(o->mShapeKey, n->mShapeKey)) ctx.Fail("%s: mShapeKey mismatch", label);
    if (!SameKey(o->mSkelKey, n->mSkelKey)) ctx.Fail("%s: mSkelKey mismatch", label);
    if (o->mImageIds != n->mImageIds) {
        ctx.Fail("%s: mImageIds mismatch (orig=%zu ours=%zu)", label, o->mImageIds.size(), n->mImageIds.size());
    }
    // Skipping unwritten 2-byte struct padding at +0xae..+0xaf (0xb72060 writes only 16-bit mValidRange at +0xac).
    if (o->mCompareAge != n->mCompareAge) ctx.Fail("%s: mCompareAge %u != %u", label, o->mCompareAge, n->mCompareAge);
    if (o->mCompareGender != n->mCompareGender)
        ctx.Fail("%s: mCompareGender %u != %u", label, o->mCompareGender, n->mCompareGender);
    if (o->mValidRange != n->mValidRange) ctx.Fail("%s: mValidRange %u != %u", label, o->mValidRange, n->mValidRange);
    if (FloatBits(o->mPositiveScale) != FloatBits(n->mPositiveScale))
        ctx.Fail("%s: mPositiveScale 0x%08x != 0x%08x", label, FloatBits(o->mPositiveScale), FloatBits(n->mPositiveScale));
    if (FloatBits(o->mNegativeScale) != FloatBits(n->mNegativeScale))
        ctx.Fail("%s: mNegativeScale 0x%08x != 0x%08x", label, FloatBits(o->mNegativeScale), FloatBits(n->mNegativeScale));
    if (FloatBits(o->mPositiveLimit) != FloatBits(n->mPositiveLimit))
        ctx.Fail("%s: mPositiveLimit 0x%08x != 0x%08x", label, FloatBits(o->mPositiveLimit), FloatBits(n->mPositiveLimit));
    if (FloatBits(o->mNegativeLimit) != FloatBits(n->mNegativeLimit))
        ctx.Fail("%s: mNegativeLimit 0x%08x != 0x%08x", label, FloatBits(o->mNegativeLimit), FloatBits(n->mNegativeLimit));
    if (o->mGroupIndex != n->mGroupIndex) ctx.Fail("%s: mGroupIndex %u != %u", label, o->mGroupIndex, n->mGroupIndex);
}

void CompareArchetype(difftest::Context &ctx, const char *label, const void *origMem, const void *oursMem)
{
    if (!CompareVTables4(ctx, label, origMem, oursMem)) return;
    const auto *o = static_cast<const cTSPartArchetypeEntry *>(origMem);
    const auto *n = static_cast<const cTSPartArchetypeEntry *>(oursMem);
    CompareSkinBaseFields(ctx, label, o, n);
    if (!SameKey(o->mShapeKey, n->mShapeKey)) ctx.Fail("%s: mShapeKey mismatch", label);
    if (!SameKey(o->mSkelKey, n->mSkelKey)) ctx.Fail("%s: mSkelKey mismatch", label);
}

void CompareBodyOption(difftest::Context &ctx, const char *label, const void *origMem, const void *oursMem)
{
    if (!CompareVTables4(ctx, label, origMem, oursMem)) return;
    const auto *o = static_cast<const cTSPartBodyOptionEntry *>(origMem);
    const auto *n = static_cast<const cTSPartBodyOptionEntry *>(oursMem);
    CompareSkinBaseFields(ctx, label, o, n);
    if (!SameKey(o->mSkelKey, n->mSkelKey)) ctx.Fail("%s: mSkelKey mismatch", label);
    if (o->mSubtype != n->mSubtype) ctx.Fail("%s: mSubtype %u != %u", label, o->mSubtype, n->mSubtype);
}

void CompareKeyVectors(difftest::Context &ctx, const char *label, const ResourceKeyVector &a, const ResourceKeyVector &b)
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

    FakePropertySet() { events.reserve(96); }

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

void __fastcall TrapSlot(void *, void *) { std::abort(); }

void *TrapVTable()
{
    static void *kTrap[32] = {
        reinterpret_cast<void *>(&TrapSlot), reinterpret_cast<void *>(&TrapSlot), reinterpret_cast<void *>(&TrapSlot),
        reinterpret_cast<void *>(&TrapSlot), reinterpret_cast<void *>(&TrapSlot), reinterpret_cast<void *>(&TrapSlot),
        reinterpret_cast<void *>(&TrapSlot), reinterpret_cast<void *>(&TrapSlot), reinterpret_cast<void *>(&TrapSlot),
        reinterpret_cast<void *>(&TrapSlot), reinterpret_cast<void *>(&TrapSlot), reinterpret_cast<void *>(&TrapSlot),
        reinterpret_cast<void *>(&TrapSlot), reinterpret_cast<void *>(&TrapSlot), reinterpret_cast<void *>(&TrapSlot),
        reinterpret_cast<void *>(&TrapSlot), reinterpret_cast<void *>(&TrapSlot), reinterpret_cast<void *>(&TrapSlot),
        reinterpret_cast<void *>(&TrapSlot), reinterpret_cast<void *>(&TrapSlot), reinterpret_cast<void *>(&TrapSlot),
        reinterpret_cast<void *>(&TrapSlot), reinterpret_cast<void *>(&TrapSlot), reinterpret_cast<void *>(&TrapSlot),
        reinterpret_cast<void *>(&TrapSlot), reinterpret_cast<void *>(&TrapSlot), reinterpret_cast<void *>(&TrapSlot),
        reinterpret_cast<void *>(&TrapSlot), reinterpret_cast<void *>(&TrapSlot), reinterpret_cast<void *>(&TrapSlot),
        reinterpret_cast<void *>(&TrapSlot), reinterpret_cast<void *>(&TrapSlot),
    };
    return kTrap;
}

void ComparePropEvents(difftest::Context &ctx, const char *label, const std::vector<PropEvent> &a,
                       const std::vector<PropEvent> &b)
{
    if (a.size() != b.size()) {
        ctx.Fail("%s: event count %zu != %zu", label, a.size(), b.size());
        return;
    }
    for (size_t i = 0; i < a.size(); ++i) {
        if (!(a[i] == b[i])) {
            ctx.Fail("%s: event[%zu] mismatch (orig key='%s' type=%u u32=0x%x f32=0x%x str='%s' found=%d vs ours "
                     "key='%s' type=%u u32=0x%x f32=0x%x str='%s' found=%d)",
                     label, i, a[i].key.c_str(), a[i].anyType, a[i].u32Val, a[i].f32Bits, a[i].strVal.c_str(),
                     static_cast<int>(a[i].found), b[i].key.c_str(), b[i].anyType, b[i].u32Val, b[i].f32Bits,
                     b[i].strVal.c_str(), static_cast<int>(b[i].found));
            return;
        }
    }
}

void SeedCommonBaseFields(cTSSkinBase *entry, uint32_t seed)
{
    entry->mVersion = static_cast<uint16_t>(1 + (seed % 6));
    entry->mPriority = static_cast<int16_t>(static_cast<int32_t>(seed * 37) - 500);
    entry->mProduct = static_cast<uint16_t>(seed & 0xffff);
    entry->mAge = static_cast<uint8_t>(seed & 0x7f);
    entry->mGender = static_cast<uint8_t>((seed >> 3) & 0x03);
    entry->mSpecies = static_cast<uint8_t>((seed >> 5) & 0x07);
    entry->mParts = 0x100 + seed;
    entry->mPetCoats = (seed & 1) ? 0u : (0x20u + seed);
    entry->mFlags = 0x05u | (seed & 0xff);
    entry->mGenetic = (seed % 5) * 0.25f;
    entry->mName = (seed & 2) ? "short" : "a_longer_cas_part_entry_name_over_sso";
    entry->mCreator = MakeKey(seed + 1, seed + 2, seed + 3, seed + 4);
    entry->mFamily = MakeKey(seed + 11, seed + 12, seed + 13, seed + 14);
    entry->mKey = MakeKey(seed + 21, seed + 22, seed + 23, seed + 24);
}

// ============================================================================
// 1. cTSPartModifierEntry tests
// ============================================================================

DIFF_TEST(cas_part_entries_a_Modifier_CtorDtor, 0xb72060)
{
    std::mt19937 rng(0x26121801u);
    alignas(16) uint8_t origBuf[sizeof(cTSPartModifierEntry)];
    alignas(16) uint8_t oursBuf[sizeof(cTSPartModifierEntry)];

    for (int trial = 0; trial < 4; ++trial) {
        for (size_t i = 0; i < sizeof(origBuf); ++i) {
            const uint8_t b = static_cast<uint8_t>(rng() & 0xff);
            origBuf[i] = b;
            oursBuf[i] = b;
        }
        void *oRet = BuildOrigModifier(origBuf);
        void *nRet = BuildOursModifier(oursBuf);
        if (oRet != origBuf || nRet != oursBuf) ctx.Fail("ctor return pointer mismatch");
        CompareModifier(ctx, "ctor", origBuf, oursBuf);

        // Populate mName and mImageIds to verify destructor frees match exactly.
        auto *o = reinterpret_cast<cTSPartModifierEntry *>(origBuf);
        auto *n = reinterpret_cast<cTSPartModifierEntry *>(oursBuf);
        if (trial >= 1) {
            o->mName = "heap_allocated_part_modifier_name_long";
            n->mName = "heap_allocated_part_modifier_name_long";
        }
        if (trial >= 2) {
            const uint32_t count = (trial == 2) ? 1u : 12u;
            for (uint32_t i = 0; i < count; ++i) {
                OrigFn<void(__thiscall *)(void *, uint32_t, uint32_t)>(0xb81990)(origBuf, i, 0x100u + i);
                n->SetImageId(i, 0x100u + i);
            }
        }
        const auto oFrees = RecordFrees([&] { DestroyOrigModifier(origBuf); });
        const auto nFrees = RecordFrees([&] { DestroyOursModifier(oursBuf); });
        if (oFrees != nFrees) ctx.Fail("dtor FreeRecorder mismatch on trial %d", trial);
    }

    // Deleting destructor (slot 30, 0xb73040): flags=0 and flags=1.
    for (uint32_t flags : {0u, 1u}) {
        void *oMem = ::operator new(sizeof(cTSPartModifierEntry));
        void *nMem = ::operator new(sizeof(cTSPartModifierEntry));
        BuildOrigModifier(oMem);
        BuildOursModifier(nMem);
        OrigFn<void(__thiscall *)(void *, uint32_t, uint32_t)>(0xb81990)(oMem, 2, 0x555u);
        static_cast<cTSPartModifierEntry *>(nMem)->SetImageId(2, 0x555u);

        void *oRet = nullptr;
        void *nRet = nullptr;
        const auto oFrees = RecordFrees([&] { oRet = CallFaceSlot<void *>(oMem, 0, 30, flags); });
        const auto nFrees = RecordFrees([&] { nRet = CallFaceSlot<void *>(nMem, 0, 30, flags); });
        if (oRet != oMem || nRet != nMem) ctx.Fail("deleting dtor return mismatch flags=%u", flags);
        if (oFrees != nFrees) ctx.Fail("deleting dtor FreeRecorder mismatch flags=%u", flags);
        if (flags == 0) {
            ::operator delete(oMem);
            ::operator delete(nMem);
        }
    }

    // Adapters test: Construct and Destruct (with trap vtables on Destruct to prove no virtual dispatch).
    {
        alignas(16) uint8_t buf[sizeof(cTSPartModifierEntry)];
        std::memset(buf, 0xcc, sizeof(buf));
        cTSPartModifierEntry *p = cTSPartModifierEntryAdapters::Construct(
            reinterpret_cast<cTSPartModifierEntry *>(buf), nullptr);
        if (p != reinterpret_cast<cTSPartModifierEntry *>(buf)) ctx.Fail("adapter Construct return mismatch");
        p->SetImageId(3, 0x777u);
        p->mName = "adapter_destruct_heap_string_over_sso_limit";
        for (uint32_t off : kFaceOffsets) {
            void *trap = TrapVTable();
            std::memcpy(buf + off, &trap, sizeof(trap));
        }
        cTSPartModifierEntryAdapters::Destruct(p, nullptr);
    }
}

DIFF_TEST(cas_part_entries_a_Modifier_AllVTableSlots, 0xb7baf0)
{
    alignas(16) uint8_t origBuf[sizeof(cTSPartModifierEntry)];
    alignas(16) uint8_t oursBuf[sizeof(cTSPartModifierEntry)];
    BuildOrigModifier(origBuf);
    BuildOursModifier(oursBuf);

    auto *o = reinterpret_cast<cTSPartModifierEntry *>(origBuf);
    auto *n = reinterpret_cast<cTSPartModifierEntry *>(oursBuf);
    SeedCommonBaseFields(o, 11);
    SeedCommonBaseFields(n, 11);
    o->mShapeKey = n->mShapeKey = MakeKey(1, 2, 3, 4);
    o->mSkelKey = n->mSkelKey = MakeKey(5, 6, 7, 8);
    o->mCompareAge = n->mCompareAge = 0x1234;
    o->mCompareGender = n->mCompareGender = 0x5678;
    o->mValidRange = n->mValidRange = 0x0007;
    o->mPositiveScale = n->mPositiveScale = 2.25f;
    o->mNegativeScale = n->mNegativeScale = -0.75f;
    o->mPositiveLimit = n->mPositiveLimit = 3.5f;
    o->mNegativeLimit = n->mNegativeLimit = -4.25f;
    o->mGroupIndex = n->mGroupIndex = 0xdeadbeefu;

    // QueryInterface across all 4 faces (covering 0xb7baf0 and adjustor thunks 0xb7bb21/0xb7bb29/0xb7bb31).
    const uint32_t iids[] = {
        cTSSkinBase::kUnknownIid,
        cTSSkinBase::kPersistResourceIid,
        cITSSkinEntryBase::kInterfaceId,
        nTSCASCore::cITSBinableResource::kInterfaceId,
        cTSSkinBase::kSelfDescribingIid,
        cITSPartModifierEntry::kInterfaceId,
        0x11223344u,
    };
    for (uint32_t faceOff : kFaceOffsets) {
        for (uint32_t iid : iids) {
            void *oOut = reinterpret_cast<void *>(0x11111111u);
            void *nOut = reinterpret_cast<void *>(0x11111111u);
            const bool oOk = CallFaceSlot<bool>(origBuf, faceOff, 0, iid, &oOut);
            const bool nOk = CallFaceSlot<bool>(oursBuf, faceOff, 0, iid, &nOut);
            if (oOk != nOk) ctx.Fail("Modifier QI face+%u iid=0x%x bool mismatch", faceOff, iid);
            if (oOk) {
                const ptrdiff_t oDelta = static_cast<uint8_t *>(oOut) - origBuf;
                const ptrdiff_t nDelta = static_cast<uint8_t *>(nOut) - oursBuf;
                if (oDelta != nDelta)
                    ctx.Fail("Modifier QI face+%u iid=0x%x delta %td != %td", faceOff, iid, oDelta, nDelta);
            } else if (oOut != nOut) {
                ctx.Fail("Modifier QI miss modified out");
            }
            if (o->mRefCount != n->mRefCount) ctx.Fail("Modifier QI refcount mismatch");
        }
        const uint32_t oAdd = CallFaceSlot<uint32_t>(origBuf, faceOff, 1);
        const uint32_t nAdd = CallFaceSlot<uint32_t>(oursBuf, faceOff, 1);
        if (oAdd != nAdd) ctx.Fail("Modifier AddRef face+%u mismatch", faceOff);
        const uint32_t oRel = CallFaceSlot<uint32_t>(origBuf, faceOff, 2);
        const uint32_t nRel = CallFaceSlot<uint32_t>(oursBuf, faceOff, 2);
        if (oRel != nRel) ctx.Fail("Modifier Release face+%u mismatch", faceOff);
    }

    // +0x78 slots 3..16
    {
        auto *oBase = CallFaceSlot<cITSSkinEntryBase *>(origBuf, 0x78, 3);
        auto *nBase = CallFaceSlot<cITSSkinEntryBase *>(oursBuf, 0x78, 3);
        if (reinterpret_cast<uint8_t *>(oBase) != origBuf || reinterpret_cast<uint8_t *>(nBase) != oursBuf)
            ctx.Fail("Modifier slot 3 GetSkinEntryBase mismatch");

        if (!SameKey(*CallFaceSlot<const cGZPersistResourceKey *>(origBuf, 0x78, 4),
                     *CallFaceSlot<const cGZPersistResourceKey *>(oursBuf, 0x78, 4)))
            ctx.Fail("Modifier slot 4 GetShapeKey mismatch");
        if (!SameKey(*CallFaceSlot<const cGZPersistResourceKey *>(origBuf, 0x78, 5),
                     *CallFaceSlot<const cGZPersistResourceKey *>(oursBuf, 0x78, 5)))
            ctx.Fail("Modifier slot 5 GetSkelKey mismatch");
        if (CallFaceSlot<uint32_t>(origBuf, 0x78, 6) != CallFaceSlot<uint32_t>(oursBuf, 0x78, 6))
            ctx.Fail("Modifier slot 6 GetGroupIndex mismatch");
        if (CallFaceSlot<uint16_t>(origBuf, 0x78, 7) != CallFaceSlot<uint16_t>(oursBuf, 0x78, 7))
            ctx.Fail("Modifier slot 7 GetCompareAge mismatch");
        if (CallFaceSlot<uint16_t>(origBuf, 0x78, 8) != CallFaceSlot<uint16_t>(oursBuf, 0x78, 8))
            ctx.Fail("Modifier slot 8 GetCompareGender mismatch");
        if (CallFaceSlot<uint16_t>(origBuf, 0x78, 9) != CallFaceSlot<uint16_t>(oursBuf, 0x78, 9))
            ctx.Fail("Modifier slot 9 GetValidRange mismatch");
        if (!SameKey(*CallFaceSlot<const cGZPersistResourceKey *>(origBuf, 0x78, 10),
                     *CallFaceSlot<const cGZPersistResourceKey *>(oursBuf, 0x78, 10)))
            ctx.Fail("Modifier slot 10 GetFamily mismatch");

        // Empty mImageIds: count=0, GetImageId(0) == 0.
        if (CallFaceSlot<uint32_t>(origBuf, 0x78, 11) != CallFaceSlot<uint32_t>(oursBuf, 0x78, 11))
            ctx.Fail("Modifier slot 11 empty GetImageIdCount mismatch");
        if (CallFaceSlot<uint32_t>(origBuf, 0x78, 12, 0u) != CallFaceSlot<uint32_t>(oursBuf, 0x78, 12, 0u))
            ctx.Fail("Modifier slot 12 empty GetImageId(0) mismatch");

        // Non-empty mImageIds: test in-bounds, boundary, and out-of-bounds.
        const uint32_t vals[3] = {0x111u, 0x222u, 0x333u};
        for (uint32_t i = 0; i < 3; ++i) {
            OrigFn<void(__thiscall *)(void *, uint32_t, uint32_t)>(0xb81990)(origBuf, i, vals[i]);
            n->SetImageId(i, vals[i]);
        }
        if (CallFaceSlot<uint32_t>(origBuf, 0x78, 11) != CallFaceSlot<uint32_t>(oursBuf, 0x78, 11))
            ctx.Fail("Modifier slot 11 GetImageIdCount mismatch");
        for (uint32_t idx : {0u, 1u, 2u, 3u, 99u}) {
            const uint32_t ov = CallFaceSlot<uint32_t>(origBuf, 0x78, 12, idx);
            const uint32_t nv = CallFaceSlot<uint32_t>(oursBuf, 0x78, 12, idx);
            if (ov != nv) ctx.Fail("Modifier slot 12 GetImageId(%u) 0x%x != 0x%x", idx, ov, nv);
        }

        // Deterministic boundary check: after ClearImageIds(), capacity retains non-zero leftover values at index 0.
        OrigFn<void(__thiscall *)(void *)>(0xb75dd0)(origBuf);
        n->ClearImageIds();
        if (CallFaceSlot<uint32_t>(origBuf, 0x78, 12, 0u) != CallFaceSlot<uint32_t>(oursBuf, 0x78, 12, 0u))
            ctx.Fail("Modifier slot 12 post-clear GetImageId(0) mismatch");

        if (FloatBits(CallFaceSlot<float>(origBuf, 0x78, 13)) != FloatBits(CallFaceSlot<float>(oursBuf, 0x78, 13)))
            ctx.Fail("Modifier slot 13 GetPositiveScale mismatch");
        if (FloatBits(CallFaceSlot<float>(origBuf, 0x78, 14)) != FloatBits(CallFaceSlot<float>(oursBuf, 0x78, 14)))
            ctx.Fail("Modifier slot 14 GetNegativeScale mismatch");
        if (FloatBits(CallFaceSlot<float>(origBuf, 0x78, 15)) != FloatBits(CallFaceSlot<float>(oursBuf, 0x78, 15)))
            ctx.Fail("Modifier slot 15 GetPositiveLimit mismatch");
        if (FloatBits(CallFaceSlot<float>(origBuf, 0x78, 16)) != FloatBits(CallFaceSlot<float>(oursBuf, 0x78, 16)))
            ctx.Fail("Modifier slot 16 GetNegativeLimit mismatch");
    }

    DestroyOrigModifier(origBuf);
    DestroyOursModifier(oursBuf);
}

DIFF_TEST(cas_part_entries_a_Modifier_SettersAndImageIds, 0xb81990)
{
    alignas(16) uint8_t origBuf[sizeof(cTSPartModifierEntry)];
    alignas(16) uint8_t oursBuf[sizeof(cTSPartModifierEntry)];
    BuildOrigModifier(origBuf);
    BuildOursModifier(oursBuf);
    auto *n = reinterpret_cast<cTSPartModifierEntry *>(oursBuf);

    // Non-virtual setters (with junk upper bits on 16-bit setters).
    OrigFn<void(__thiscall *)(void *, uint32_t)>(0xb817b0)(origBuf, 0xdead1234u);
    n->SetCompareAge(0x1234u);
    OrigFn<void(__thiscall *)(void *, uint32_t)>(0xb817c0)(origBuf, 0xbeef5678u);
    n->SetCompareGender(0x5678u);
    OrigFn<void(__thiscall *)(void *, uint32_t)>(0xa588d0)(origBuf, 0xcafe0009u);
    n->SetValidRange(0x0009u);
    OrigFn<void(__thiscall *)(void *, float)>(0xb81b60)(origBuf, 1.75f);
    n->SetPositiveScale(1.75f);
    OrigFn<void(__thiscall *)(void *, float)>(0xb81b10)(origBuf, -0.5f);
    n->SetNegativeScale(-0.5f);
    OrigFn<void(__thiscall *)(void *, float)>(0xb81b40)(origBuf, 2.5f);
    n->SetPositiveLimit(2.5f);
    OrigFn<void(__thiscall *)(void *, float)>(0xb81af0)(origBuf, -3.25f);
    n->SetNegativeLimit(-3.25f);
    CompareModifier(ctx, "setters", origBuf, oursBuf);

    // ClearImageIds on empty vector.
    OrigFn<void(__thiscall *)(void *)>(0xb75dd0)(origBuf);
    n->ClearImageIds();
    CompareModifier(ctx, "clear_empty", origBuf, oursBuf);

    // SetImageId: sparse growth, overwrite in-bounds, further growth with reallocation, then ClearImageIds.
    const std::pair<uint32_t, uint32_t> ops[] = {
        {0u, 0x10u},
        {3u, 0x30u},
        {1u, 0x11u},
        {2u, 0x22u},
        {10u, 0xaau},
        {3u, 0x33u},
    };
    for (const auto &op : ops) {
        OrigFn<void(__thiscall *)(void *, uint32_t, uint32_t)>(0xb81990)(origBuf, op.first, op.second);
        n->SetImageId(op.first, op.second);
        CompareModifier(ctx, "set_image_id", origBuf, oursBuf);
    }

    OrigFn<void(__thiscall *)(void *)>(0xb75dd0)(origBuf);
    n->ClearImageIds();
    CompareModifier(ctx, "clear_nonempty", origBuf, oursBuf);

    // Re-add after clear (exercises growth within existing capacity).
    OrigFn<void(__thiscall *)(void *, uint32_t, uint32_t)>(0xb81990)(origBuf, 2u, 0x99u);
    n->SetImageId(2u, 0x99u);
    CompareModifier(ctx, "set_after_clear", origBuf, oursBuf);

    DestroyOrigModifier(origBuf);
    DestroyOursModifier(oursBuf);
}

DIFF_TEST(cas_part_entries_a_Modifier_WriteToPropertySet, 0xb78020)
{
    svcfx::AllocatorScope allocScope;
    FakePersistSystem fakePersist = FakePersistSystem::Make();
    PersistSystemScope persistScope(&fakePersist);

    // Warm one-time allocator/string paths before AllocationCounter checks.
    {
        alignas(16) uint8_t warmBuf[sizeof(cTSPartModifierEntry)];
        BuildOursModifier(warmBuf);
        FakePropertySet warmProps;
        CallFaceSlot<void>(warmBuf, 0, 28, static_cast<cIGZPropertySetString *>(&warmProps), static_cast<void *>(nullptr));
        DestroyOursModifier(warmBuf);
    }

    struct Case {
        uint32_t skinType;
        bool useContext;
        bool duplicateKeys;
        uint32_t numImages;
    };
    const Case cases[] = {
        {cTSPartModifierEntry::kSkinTypeFaceModifier, true, false, 0},
        {cTSPartModifierEntry::kSkinTypeFaceModifier, true, true, 3},
        {0u, false, false, 1},
        {cTSPartModifierEntry::kSkinTypeFaceModifier, true, false, 5},
    };

    for (size_t ci = 0; ci < std::size(cases); ++ci) {
        const auto &tc = cases[ci];
        alignas(16) uint8_t origBuf[sizeof(cTSPartModifierEntry)];
        alignas(16) uint8_t oursBuf[sizeof(cTSPartModifierEntry)];
        BuildOrigModifier(origBuf);
        BuildOursModifier(oursBuf);

        auto *o = reinterpret_cast<cTSPartModifierEntry *>(origBuf);
        auto *n = reinterpret_cast<cTSPartModifierEntry *>(oursBuf);
        SeedCommonBaseFields(o, static_cast<uint32_t>(ci + 1));
        SeedCommonBaseFields(n, static_cast<uint32_t>(ci + 1));
        o->mSkinType = n->mSkinType = tc.skinType;
        o->mShapeKey = n->mShapeKey = MakeKey(0x10 + static_cast<uint32_t>(ci), 0x20, 0x30, 0x40);
        o->mSkelKey = n->mSkelKey = tc.duplicateKeys ? o->mShapeKey : MakeKey(0x50, 0x60, 0x70, 0x80);
        o->mCompareAge = n->mCompareAge = static_cast<uint16_t>(0x100 + ci);
        o->mCompareGender = n->mCompareGender = static_cast<uint16_t>(0x200 + ci);
        o->mValidRange = n->mValidRange = static_cast<uint16_t>(3 + ci);
        o->mPositiveScale = n->mPositiveScale = 1.25f + static_cast<float>(ci);
        o->mNegativeScale = n->mNegativeScale = -0.5f - static_cast<float>(ci);
        o->mPositiveLimit = n->mPositiveLimit = 2.0f + static_cast<float>(ci);
        o->mNegativeLimit = n->mNegativeLimit = -2.5f - static_cast<float>(ci);
        o->mGroupIndex = n->mGroupIndex = 7u + static_cast<uint32_t>(ci);
        for (uint32_t i = 0; i < tc.numImages; ++i) {
            OrigFn<void(__thiscall *)(void *, uint32_t, uint32_t)>(0xb81990)(origBuf, i, 0x9000u + i * 17u);
            n->SetImageId(i, 0x9000u + i * 17u);
        }

        FakePropertySet origProps;
        FakePropertySet oursProps;
        ResourceKeyVector origKeys;
        ResourceKeyVector oursKeys;
        if (tc.useContext) {
            origKeys.push_back(MakeKey(0xaa, 0xbb, 0xcc, 0xdd));
            oursKeys.push_back(MakeKey(0xaa, 0xbb, 0xcc, 0xdd));
        }

        fakePersist.getMgrCalls = 0;
        int64_t oDelta = 0;
        {
            AllocationCounter ac;
            CallFaceSlot<void>(origBuf, 0, 28, static_cast<cIGZPropertySetString *>(&origProps),
                               tc.useContext ? static_cast<void *>(&origKeys) : nullptr);
            oDelta = ac.Blocks();
        }
        const uint32_t oMgrCalls = fakePersist.getMgrCalls;

        fakePersist.getMgrCalls = 0;
        int64_t nDelta = 0;
        {
            AllocationCounter ac;
            CallFaceSlot<void>(oursBuf, 0, 28, static_cast<cIGZPropertySetString *>(&oursProps),
                               tc.useContext ? static_cast<void *>(&oursKeys) : nullptr);
            nDelta = ac.Blocks();
        }
        if (oMgrCalls != fakePersist.getMgrCalls) {
            ctx.Fail("Modifier WriteToPropertySet getMgrCalls %u != %u", oMgrCalls, fakePersist.getMgrCalls);
        }

        CompareModifier(ctx, "WriteToPropertySet", origBuf, oursBuf);
        ComparePropEvents(ctx, "WriteToPropertySet", origProps.events, oursProps.events);
        CompareKeyVectors(ctx, "WriteToPropertySet", origKeys, oursKeys);
        if (oDelta != nDelta) {
            ctx.Fail("Modifier WriteToPropertySet alloc delta %lld != %lld on case %zu", oDelta, nDelta, ci);
        }

        DestroyOrigModifier(origBuf);
        DestroyOursModifier(oursBuf);
    }
}

DIFF_TEST(cas_part_entries_a_Modifier_ReadFromPropertySet, 0xb7f610)
{
    svcfx::AllocatorScope allocScope;

    ResourceKeyVector keyTable;
    keyTable.push_back(MakeKey(0x11, 0x22, 0x33, 0x44));
    keyTable.push_back(MakeKey(0x55, 0x66, 0x77, 0x88));

    // Case 0: indexed context, full properties, numimages=3 with a gap at image1id, version=1 & age bit 3 set.
    // Case 1: legacy shaperestypeid path TOGETHER with shapekeyidx=1 & skelkeyidx=0 (must NOT fall through to indexed
    //         path; shape comes only from legacy, skel stays untouched), version=1 & age bit 3 clear.
    // Case 2: context == nullptr, version=6 & age bit 3 set, numimages=0, pre-existing mImageIds cleared.
    // Case 3: indexed context with out-of-range shapekeyidx & skelkeyidx, missing optional properties.
    for (int ci = 0; ci < 4; ++ci) {
        alignas(16) uint8_t origBuf[sizeof(cTSPartModifierEntry)];
        alignas(16) uint8_t oursBuf[sizeof(cTSPartModifierEntry)];
        BuildOrigModifier(origBuf);
        BuildOursModifier(oursBuf);
        auto *n = reinterpret_cast<cTSPartModifierEntry *>(oursBuf);

        // Pre-populate mImageIds to verify ClearImageIds runs unconditionally.
        OrigFn<void(__thiscall *)(void *, uint32_t, uint32_t)>(0xb81990)(origBuf, 0, 0xdeadbeefu);
        n->SetImageId(0, 0xdeadbeefu);

        FakePropertySet origProps;
        FakePropertySet oursProps;
        auto putAll = [&](auto fn) {
            fn(origProps);
            fn(oursProps);
        };

        void *ctxPtr = &keyTable;
        if (ci == 0) {
            putAll([](FakePropertySet &p) {
                p.PutUint("version", 1);
                p.PutUint("age", 0x08);
                p.PutUint("shapekeyidx", 0);
                p.PutUint("skelkeyidx", 1);
                p.PutUint("numimages", 3);
                p.PutUint("image0id", 0x101u);
                // image1id intentionally absent to test sparse SetImageId(2, ...)
                p.PutUint("image2id", 0x303u);
                p.PutUint("groupindex", 42);
                p.PutUint("compareage", 0x0018);
                p.PutUint("comparegender", 0x0002);
                p.PutUint("validrange", 0x0005);
                p.PutFloat("positivescale", 1.75f);
                p.PutFloat("negativescale", 0.5f);
                p.PutFloat("positivelimit", 2.25f);
                p.PutFloat("negativelimit", -1.75f);
            });
        } else if (ci == 1) {
            putAll([](FakePropertySet &p) {
                p.PutUint("version", 1);
                p.PutUint("age", 0x04);
                p.PutUint("shaperestypeid", 0x12345678u);
                p.PutUint("shaperesgroupid", 0x9abcdef0u);
                p.PutUint("shaperesid", 0x11112222u);
                p.PutUint("shaperesinstid", 0x33334444u);
                p.PutUint("shapekeyidx", 1);
                p.PutUint("skelkeyidx", 0);
            });
        } else if (ci == 2) {
            ctxPtr = nullptr;
            putAll([](FakePropertySet &p) {
                p.PutUint("version", 6);
                p.PutUint("age", 0x08);
                p.PutUint("numimages", 0);
            });
        } else {
            putAll([](FakePropertySet &p) {
                p.PutUint("shapekeyidx", 99);
                p.PutUint("skelkeyidx", 2);
            });
        }

        CallFaceSlot<void>(origBuf, 0, 29, static_cast<cIGZPropertySetString *>(&origProps), ctxPtr,
                           static_cast<cIGZPersistDBSegment *>(nullptr));
        CallFaceSlot<void>(oursBuf, 0, 29, static_cast<cIGZPropertySetString *>(&oursProps), ctxPtr,
                           static_cast<cIGZPersistDBSegment *>(nullptr));

        CompareModifier(ctx, "ReadFromPropertySet", origBuf, oursBuf);
        ComparePropEvents(ctx, "ReadFromPropertySet", origProps.events, oursProps.events);

        DestroyOrigModifier(origBuf);
        DestroyOursModifier(oursBuf);
    }
}

DIFF_TEST(cas_part_entries_a_Modifier_CopyFrom, 0xb761f0)
{
    alignas(16) uint8_t srcBuf[sizeof(cTSPartModifierEntry)];
    BuildOursModifier(srcBuf);
    auto *src = reinterpret_cast<cTSPartModifierEntry *>(srcBuf);
    src->AddRef();
    SeedCommonBaseFields(src, 77);
    src->mShapeKey = MakeKey(1, 2, 3, 4);
    src->mSkelKey = MakeKey(5, 6, 7, 8);
    src->mCompareAge = 0x11;
    src->mCompareGender = 0x22;
    src->mValidRange = 0x33;
    src->mPositiveScale = 2.0f;
    src->mNegativeScale = -1.25f;
    src->mPositiveLimit = 4.0f;
    src->mNegativeLimit = -3.5f;
    src->mGroupIndex = 99;
    src->SetImageId(0, 0xaau);
    src->SetImageId(1, 0xbbu);
    src->SetImageId(2, 0xccu);

    // 1. Copy from matching cTSPartModifierEntry (with non-empty destination mImageIds).
    {
        alignas(16) uint8_t origBuf[sizeof(cTSPartModifierEntry)];
        alignas(16) uint8_t oursBuf[sizeof(cTSPartModifierEntry)];
        BuildOrigModifier(origBuf);
        BuildOursModifier(oursBuf);
        OrigFn<void(__thiscall *)(void *, uint32_t, uint32_t)>(0xb81990)(origBuf, 4, 0x999u);
        reinterpret_cast<cTSPartModifierEntry *>(oursBuf)->SetImageId(4, 0x999u);

        CallFaceSlot<void>(origBuf, 0, 31, static_cast<cITSSkinEntryBase *>(src));
        CallFaceSlot<void>(oursBuf, 0, 31, static_cast<cITSSkinEntryBase *>(src));
        CompareModifier(ctx, "CopyFrom_match", origBuf, oursBuf);

        DestroyOrigModifier(origBuf);
        DestroyOursModifier(oursBuf);
    }

    // 2. Copy from non-matching cTSSkinBase (QI for cITSPartModifierEntry returns false).
    {
        cTSSkinBase plainSrc;
        SeedCommonBaseFields(&plainSrc, 88);
        alignas(16) uint8_t origBuf[sizeof(cTSPartModifierEntry)];
        alignas(16) uint8_t oursBuf[sizeof(cTSPartModifierEntry)];
        BuildOrigModifier(origBuf);
        BuildOursModifier(oursBuf);
        reinterpret_cast<cTSPartModifierEntry *>(origBuf)->mGroupIndex = 123;
        reinterpret_cast<cTSPartModifierEntry *>(oursBuf)->mGroupIndex = 123;

        CallFaceSlot<void>(origBuf, 0, 31, static_cast<cITSSkinEntryBase *>(&plainSrc));
        CallFaceSlot<void>(oursBuf, 0, 31, static_cast<cITSSkinEntryBase *>(&plainSrc));
        CompareModifier(ctx, "CopyFrom_nonmatch", origBuf, oursBuf);

        DestroyOrigModifier(origBuf);
        DestroyOursModifier(oursBuf);
    }

    // 3. Copy from matching cTSPartModifierEntry with 0 image IDs.
    {
        src->ClearImageIds();
        alignas(16) uint8_t origBuf[sizeof(cTSPartModifierEntry)];
        alignas(16) uint8_t oursBuf[sizeof(cTSPartModifierEntry)];
        BuildOrigModifier(origBuf);
        BuildOursModifier(oursBuf);
        OrigFn<void(__thiscall *)(void *, uint32_t, uint32_t)>(0xb81990)(origBuf, 1, 0x555u);
        reinterpret_cast<cTSPartModifierEntry *>(oursBuf)->SetImageId(1, 0x555u);

        CallFaceSlot<void>(origBuf, 0, 31, static_cast<cITSSkinEntryBase *>(src));
        CallFaceSlot<void>(oursBuf, 0, 31, static_cast<cITSSkinEntryBase *>(src));
        CompareModifier(ctx, "CopyFrom_empty_images", origBuf, oursBuf);

        DestroyOrigModifier(origBuf);
        DestroyOursModifier(oursBuf);
    }

    DestroyOursModifier(srcBuf);
}

// ============================================================================
// 2. cTSPartArchetypeEntry tests
// ============================================================================

DIFF_TEST(cas_part_entries_a_Archetype_CtorDtor, 0xb71f60)
{
    std::mt19937 rng(0x26121802u);
    alignas(16) uint8_t origBuf[sizeof(cTSPartArchetypeEntry)];
    alignas(16) uint8_t oursBuf[sizeof(cTSPartArchetypeEntry)];

    for (int trial = 0; trial < 3; ++trial) {
        for (size_t i = 0; i < sizeof(origBuf); ++i) {
            const uint8_t b = static_cast<uint8_t>(rng() & 0xff);
            origBuf[i] = b;
            oursBuf[i] = b;
        }
        void *oRet = BuildOrigArchetype(origBuf);
        void *nRet = BuildOursArchetype(oursBuf);
        if (oRet != origBuf || nRet != oursBuf) ctx.Fail("Archetype ctor return mismatch");
        CompareArchetype(ctx, "ctor", origBuf, oursBuf);

        if (trial >= 1) {
            reinterpret_cast<cTSPartArchetypeEntry *>(origBuf)->mName = "archetype_heap_string_over_sso";
            reinterpret_cast<cTSPartArchetypeEntry *>(oursBuf)->mName = "archetype_heap_string_over_sso";
        }
        const auto oFrees = RecordFrees([&] { DestroyOrigArchetype(origBuf); });
        const auto nFrees = RecordFrees([&] { DestroyOursArchetype(oursBuf); });
        if (oFrees != nFrees) ctx.Fail("Archetype dtor FreeRecorder mismatch");
    }

    for (uint32_t flags : {0u, 1u}) {
        void *oMem = ::operator new(sizeof(cTSPartArchetypeEntry));
        void *nMem = ::operator new(sizeof(cTSPartArchetypeEntry));
        BuildOrigArchetype(oMem);
        BuildOursArchetype(nMem);
        void *oRet = nullptr;
        void *nRet = nullptr;
        const auto oFrees = RecordFrees([&] { oRet = CallFaceSlot<void *>(oMem, 0, 30, flags); });
        const auto nFrees = RecordFrees([&] { nRet = CallFaceSlot<void *>(nMem, 0, 30, flags); });
        if (oRet != oMem || nRet != nMem) ctx.Fail("Archetype deleting dtor return mismatch");
        if (oFrees != nFrees) ctx.Fail("Archetype deleting dtor FreeRecorder mismatch");
        if (flags == 0) {
            ::operator delete(oMem);
            ::operator delete(nMem);
        }
    }

    // Adapters test with trap vtables on Destruct.
    {
        alignas(16) uint8_t buf[sizeof(cTSPartArchetypeEntry)];
        std::memset(buf, 0xaa, sizeof(buf));
        cTSPartArchetypeEntry *p = cTSPartArchetypeEntryAdapters::Construct(
            reinterpret_cast<cTSPartArchetypeEntry *>(buf), nullptr);
        if (p != reinterpret_cast<cTSPartArchetypeEntry *>(buf)) ctx.Fail("Archetype adapter Construct mismatch");
        p->mName = "archetype_adapter_heap_string_over_sso";
        for (uint32_t off : kFaceOffsets) {
            void *trap = TrapVTable();
            std::memcpy(buf + off, &trap, sizeof(trap));
        }
        cTSPartArchetypeEntryAdapters::Destruct(p, nullptr);
    }
}

DIFF_TEST(cas_part_entries_a_Archetype_AllVTableSlots, 0xb7ba40)
{
    alignas(16) uint8_t origBuf[sizeof(cTSPartArchetypeEntry)];
    alignas(16) uint8_t oursBuf[sizeof(cTSPartArchetypeEntry)];
    BuildOrigArchetype(origBuf);
    BuildOursArchetype(oursBuf);

    auto *o = reinterpret_cast<cTSPartArchetypeEntry *>(origBuf);
    auto *n = reinterpret_cast<cTSPartArchetypeEntry *>(oursBuf);
    SeedCommonBaseFields(o, 21);
    SeedCommonBaseFields(n, 21);
    o->mShapeKey = n->mShapeKey = MakeKey(0xa1, 0xa2, 0xa3, 0xa4);
    o->mSkelKey = n->mSkelKey = MakeKey(0xb1, 0xb2, 0xb3, 0xb4);

    const uint32_t iids[] = {
        cTSSkinBase::kUnknownIid,
        cTSSkinBase::kPersistResourceIid,
        cITSSkinEntryBase::kInterfaceId,
        nTSCASCore::cITSBinableResource::kInterfaceId,
        cTSSkinBase::kSelfDescribingIid,
        cITSPartArchetypeEntry::kInterfaceId,
        0x55667788u,
    };
    for (uint32_t faceOff : kFaceOffsets) {
        for (uint32_t iid : iids) {
            void *oOut = reinterpret_cast<void *>(0x22222222u);
            void *nOut = reinterpret_cast<void *>(0x22222222u);
            const bool oOk = CallFaceSlot<bool>(origBuf, faceOff, 0, iid, &oOut);
            const bool nOk = CallFaceSlot<bool>(oursBuf, faceOff, 0, iid, &nOut);
            if (oOk != nOk) ctx.Fail("Archetype QI face+%u iid=0x%x bool mismatch", faceOff, iid);
            if (oOk) {
                const ptrdiff_t oDelta = static_cast<uint8_t *>(oOut) - origBuf;
                const ptrdiff_t nDelta = static_cast<uint8_t *>(nOut) - oursBuf;
                if (oDelta != nDelta)
                    ctx.Fail("Archetype QI face+%u iid=0x%x delta %td != %td", faceOff, iid, oDelta, nDelta);
            } else if (oOut != nOut) {
                ctx.Fail("Archetype QI miss modified out");
            }
            if (o->mRefCount != n->mRefCount) ctx.Fail("Archetype QI refcount mismatch");
        }
        if (CallFaceSlot<uint32_t>(origBuf, faceOff, 1) != CallFaceSlot<uint32_t>(oursBuf, faceOff, 1))
            ctx.Fail("Archetype AddRef face+%u mismatch", faceOff);
        if (CallFaceSlot<uint32_t>(origBuf, faceOff, 2) != CallFaceSlot<uint32_t>(oursBuf, faceOff, 2))
            ctx.Fail("Archetype Release face+%u mismatch", faceOff);
    }

    // +0x78 slots 3..6
    auto *oBase = CallFaceSlot<cITSSkinEntryBase *>(origBuf, 0x78, 3);
    auto *nBase = CallFaceSlot<cITSSkinEntryBase *>(oursBuf, 0x78, 3);
    if (reinterpret_cast<uint8_t *>(oBase) != origBuf || reinterpret_cast<uint8_t *>(nBase) != oursBuf)
        ctx.Fail("Archetype slot 3 GetSkinEntryBase mismatch");
    if (!SameKey(*CallFaceSlot<const cGZPersistResourceKey *>(origBuf, 0x78, 4),
                 *CallFaceSlot<const cGZPersistResourceKey *>(oursBuf, 0x78, 4)))
        ctx.Fail("Archetype slot 4 GetShapeKey mismatch");
    if (!SameKey(*CallFaceSlot<const cGZPersistResourceKey *>(origBuf, 0x78, 5),
                 *CallFaceSlot<const cGZPersistResourceKey *>(oursBuf, 0x78, 5)))
        ctx.Fail("Archetype slot 5 GetSkelKey mismatch");
    if (!SameKey(*CallFaceSlot<const cGZPersistResourceKey *>(origBuf, 0x78, 6),
                 *CallFaceSlot<const cGZPersistResourceKey *>(oursBuf, 0x78, 6)))
        ctx.Fail("Archetype slot 6 GetFamily mismatch");

    DestroyOrigArchetype(origBuf);
    DestroyOursArchetype(oursBuf);
}

DIFF_TEST(cas_part_entries_a_Archetype_WriteReadCopy, 0xb77cd0)
{
    svcfx::AllocatorScope allocScope;
    FakePersistSystem fakePersist = FakePersistSystem::Make();
    PersistSystemScope persistScope(&fakePersist);

    // WriteToPropertySet: skinType==8 vs !=8, context null vs non-null, duplicate vs distinct keys.
    for (int ci = 0; ci < 3; ++ci) {
        alignas(16) uint8_t origBuf[sizeof(cTSPartArchetypeEntry)];
        alignas(16) uint8_t oursBuf[sizeof(cTSPartArchetypeEntry)];
        BuildOrigArchetype(origBuf);
        BuildOursArchetype(oursBuf);

        auto *o = reinterpret_cast<cTSPartArchetypeEntry *>(origBuf);
        auto *n = reinterpret_cast<cTSPartArchetypeEntry *>(oursBuf);
        SeedCommonBaseFields(o, 30 + ci);
        SeedCommonBaseFields(n, 30 + ci);
        o->mSkinType = n->mSkinType = (ci == 1) ? 0u : cTSPartArchetypeEntry::kSkinTypeFaceArchetype;
        o->mShapeKey = n->mShapeKey = MakeKey(10 + ci, 20, 30, 40);
        o->mSkelKey = n->mSkelKey = (ci == 2) ? o->mShapeKey : MakeKey(50, 60, 70, 80);

        FakePropertySet origProps;
        FakePropertySet oursProps;
        ResourceKeyVector origKeys;
        ResourceKeyVector oursKeys;
        const bool useCtx = (ci != 1);

        fakePersist.getMgrCalls = 0;
        int64_t oDelta = 0;
        {
            AllocationCounter ac;
            CallFaceSlot<void>(origBuf, 0, 28, static_cast<cIGZPropertySetString *>(&origProps),
                               useCtx ? static_cast<void *>(&origKeys) : nullptr);
            oDelta = ac.Blocks();
        }
        const uint32_t oMgrCalls = fakePersist.getMgrCalls;

        fakePersist.getMgrCalls = 0;
        int64_t nDelta = 0;
        {
            AllocationCounter ac;
            CallFaceSlot<void>(oursBuf, 0, 28, static_cast<cIGZPropertySetString *>(&oursProps),
                               useCtx ? static_cast<void *>(&oursKeys) : nullptr);
            nDelta = ac.Blocks();
        }
        if (oMgrCalls != fakePersist.getMgrCalls) {
            ctx.Fail("WriteToPropertySet getMgrCalls %u != %u", oMgrCalls, fakePersist.getMgrCalls);
        }

        CompareArchetype(ctx, "Archetype_Write", origBuf, oursBuf);
        ComparePropEvents(ctx, "Archetype_Write", origProps.events, oursProps.events);
        CompareKeyVectors(ctx, "Archetype_Write", origKeys, oursKeys);
        if (oDelta != nDelta) ctx.Fail("Archetype Write alloc delta %lld != %lld", oDelta, nDelta);

        DestroyOrigArchetype(origBuf);
        DestroyOursArchetype(oursBuf);
    }

    // ReadFromPropertySet: legacy shaperestypeid, indexed context valid, indexed context OOB/missing, null context.
    ResourceKeyVector keyTable;
    keyTable.push_back(MakeKey(1, 2, 3, 4));
    keyTable.push_back(MakeKey(5, 6, 7, 8));
    for (int ci = 0; ci < 4; ++ci) {
        alignas(16) uint8_t origBuf[sizeof(cTSPartArchetypeEntry)];
        alignas(16) uint8_t oursBuf[sizeof(cTSPartArchetypeEntry)];
        BuildOrigArchetype(origBuf);
        BuildOursArchetype(oursBuf);

        FakePropertySet origProps;
        FakePropertySet oursProps;
        auto putAll = [&](auto fn) {
            fn(origProps);
            fn(oursProps);
        };
        void *ctxPtr = &keyTable;
        if (ci == 0) {
            putAll([](FakePropertySet &p) {
                p.PutUint("shaperestypeid", 0x100u);
                p.PutUint("shaperesgroupid", 0x200u);
                p.PutUint("shaperesid", 0x300u);
                p.PutUint("shaperesinstid", 0x400u);
                // Present alongside legacy keys to prove early return skips indexed shapekeyidx/skelkeyidx.
                p.PutUint("shapekeyidx", 1);
                p.PutUint("skelkeyidx", 0);
            });
        } else if (ci == 1) {
            putAll([](FakePropertySet &p) {
                p.PutUint("shapekeyidx", 1);
                p.PutUint("skelkeyidx", 0);
            });
        } else if (ci == 2) {
            putAll([](FakePropertySet &p) {
                p.PutUint("shapekeyidx", 2); // OOB
                p.PutUint("skelkeyidx", 5);  // OOB
            });
        } else {
            ctxPtr = nullptr;
            putAll([](FakePropertySet &p) { p.PutUint("shapekeyidx", 0); });
        }

        CallFaceSlot<void>(origBuf, 0, 29, static_cast<cIGZPropertySetString *>(&origProps), ctxPtr,
                           static_cast<cIGZPersistDBSegment *>(nullptr));
        CallFaceSlot<void>(oursBuf, 0, 29, static_cast<cIGZPropertySetString *>(&oursProps), ctxPtr,
                           static_cast<cIGZPersistDBSegment *>(nullptr));
        CompareArchetype(ctx, "Archetype_Read", origBuf, oursBuf);
        ComparePropEvents(ctx, "Archetype_Read", origProps.events, oursProps.events);

        DestroyOrigArchetype(origBuf);
        DestroyOursArchetype(oursBuf);
    }

    // CopyFrom: matching cTSPartArchetypeEntry and non-matching cTSSkinBase.
    {
        cTSPartArchetypeEntry src;
        src.AddRef();
        SeedCommonBaseFields(&src, 44);
        src.mShapeKey = MakeKey(11, 22, 33, 44);
        src.mSkelKey = MakeKey(55, 66, 77, 88);

        cTSSkinBase plainSrc;
        SeedCommonBaseFields(&plainSrc, 45);

        for (int match = 0; match < 2; ++match) {
            alignas(16) uint8_t origBuf[sizeof(cTSPartArchetypeEntry)];
            alignas(16) uint8_t oursBuf[sizeof(cTSPartArchetypeEntry)];
            BuildOrigArchetype(origBuf);
            BuildOursArchetype(oursBuf);

            cITSSkinEntryBase *s = match ? static_cast<cITSSkinEntryBase *>(&src)
                                         : static_cast<cITSSkinEntryBase *>(&plainSrc);
            CallFaceSlot<void>(origBuf, 0, 31, s);
            CallFaceSlot<void>(oursBuf, 0, 31, s);
            CompareArchetype(ctx, match ? "Archetype_CopyMatch" : "Archetype_CopyNonMatch", origBuf, oursBuf);

            DestroyOrigArchetype(origBuf);
            DestroyOursArchetype(oursBuf);
        }
    }
}

// ============================================================================
// 3. cTSPartBodyOptionEntry tests
// ============================================================================

DIFF_TEST(cas_part_entries_a_BodyOption_CtorDtor, 0xb71ff0)
{
    std::mt19937 rng(0x26121803u);
    alignas(16) uint8_t origBuf[sizeof(cTSPartBodyOptionEntry)];
    alignas(16) uint8_t oursBuf[sizeof(cTSPartBodyOptionEntry)];

    for (int trial = 0; trial < 3; ++trial) {
        for (size_t i = 0; i < sizeof(origBuf); ++i) {
            const uint8_t b = static_cast<uint8_t>(rng() & 0xff);
            origBuf[i] = b;
            oursBuf[i] = b;
        }
        void *oRet = BuildOrigBodyOption(origBuf);
        void *nRet = BuildOursBodyOption(oursBuf);
        if (oRet != origBuf || nRet != oursBuf) ctx.Fail("BodyOption ctor return mismatch");
        CompareBodyOption(ctx, "ctor", origBuf, oursBuf);

        if (trial >= 1) {
            reinterpret_cast<cTSPartBodyOptionEntry *>(origBuf)->mName = "bodyoption_heap_string_over_sso";
            reinterpret_cast<cTSPartBodyOptionEntry *>(oursBuf)->mName = "bodyoption_heap_string_over_sso";
        }
        const auto oFrees = RecordFrees([&] { DestroyOrigBodyOption(origBuf); });
        const auto nFrees = RecordFrees([&] { DestroyOursBodyOption(oursBuf); });
        if (oFrees != nFrees) ctx.Fail("BodyOption dtor FreeRecorder mismatch");
    }

    for (uint32_t flags : {0u, 1u}) {
        void *oMem = ::operator new(sizeof(cTSPartBodyOptionEntry));
        void *nMem = ::operator new(sizeof(cTSPartBodyOptionEntry));
        BuildOrigBodyOption(oMem);
        BuildOursBodyOption(nMem);
        void *oRet = nullptr;
        void *nRet = nullptr;
        const auto oFrees = RecordFrees([&] { oRet = CallFaceSlot<void *>(oMem, 0, 30, flags); });
        const auto nFrees = RecordFrees([&] { nRet = CallFaceSlot<void *>(nMem, 0, 30, flags); });
        if (oRet != oMem || nRet != nMem) ctx.Fail("BodyOption deleting dtor return mismatch");
        if (oFrees != nFrees) ctx.Fail("BodyOption deleting dtor FreeRecorder mismatch");
        if (flags == 0) {
            ::operator delete(oMem);
            ::operator delete(nMem);
        }
    }

    // Adapters test with trap vtables on Destruct.
    {
        alignas(16) uint8_t buf[sizeof(cTSPartBodyOptionEntry)];
        std::memset(buf, 0xbb, sizeof(buf));
        cTSPartBodyOptionEntry *p = cTSPartBodyOptionEntryAdapters::Construct(
            reinterpret_cast<cTSPartBodyOptionEntry *>(buf), nullptr);
        if (p != reinterpret_cast<cTSPartBodyOptionEntry *>(buf)) ctx.Fail("BodyOption adapter Construct mismatch");
        p->mName = "bodyoption_adapter_heap_string_over_sso";
        for (uint32_t off : kFaceOffsets) {
            void *trap = TrapVTable();
            std::memcpy(buf + off, &trap, sizeof(trap));
        }
        cTSPartBodyOptionEntryAdapters::Destruct(p, nullptr);
    }
}

DIFF_TEST(cas_part_entries_a_BodyOption_AllVTableSlots, 0xb7ba90)
{
    alignas(16) uint8_t origBuf[sizeof(cTSPartBodyOptionEntry)];
    alignas(16) uint8_t oursBuf[sizeof(cTSPartBodyOptionEntry)];
    BuildOrigBodyOption(origBuf);
    BuildOursBodyOption(oursBuf);

    auto *o = reinterpret_cast<cTSPartBodyOptionEntry *>(origBuf);
    auto *n = reinterpret_cast<cTSPartBodyOptionEntry *>(oursBuf);
    SeedCommonBaseFields(o, 31);
    SeedCommonBaseFields(n, 31);
    o->mSkelKey = n->mSkelKey = MakeKey(0xc1, 0xc2, 0xc3, 0xc4);

    // Folded SetSubtype (0x230b00) differential check.
    OrigFn<void(__thiscall *)(void *, uint32_t)>(0x230b00)(origBuf, 0xfeedfaceu);
    n->SetSubtype(0xfeedfaceu);
    CompareBodyOption(ctx, "SetSubtype", origBuf, oursBuf);

    // QueryInterface across all 4 faces: includes BOTH cITSPartBodyOptionEntry (0xd1954459 -> +0x78) and concrete
    // class IID (0xd1954460 -> +0).
    const uint32_t iids[] = {
        cTSSkinBase::kUnknownIid,
        cTSSkinBase::kPersistResourceIid,
        cITSSkinEntryBase::kInterfaceId,
        nTSCASCore::cITSBinableResource::kInterfaceId,
        cTSSkinBase::kSelfDescribingIid,
        cITSPartBodyOptionEntry::kInterfaceId,
        cTSPartBodyOptionEntry::kClassId,
        0x99aabbccu,
    };
    for (uint32_t faceOff : kFaceOffsets) {
        for (uint32_t iid : iids) {
            void *oOut = reinterpret_cast<void *>(0x33333333u);
            void *nOut = reinterpret_cast<void *>(0x33333333u);
            const bool oOk = CallFaceSlot<bool>(origBuf, faceOff, 0, iid, &oOut);
            const bool nOk = CallFaceSlot<bool>(oursBuf, faceOff, 0, iid, &nOut);
            if (oOk != nOk) ctx.Fail("BodyOption QI face+%u iid=0x%x bool mismatch", faceOff, iid);
            if (oOk) {
                const ptrdiff_t oDelta = static_cast<uint8_t *>(oOut) - origBuf;
                const ptrdiff_t nDelta = static_cast<uint8_t *>(nOut) - oursBuf;
                if (oDelta != nDelta)
                    ctx.Fail("BodyOption QI face+%u iid=0x%x delta %td != %td", faceOff, iid, oDelta, nDelta);
            } else if (oOut != nOut) {
                ctx.Fail("BodyOption QI miss modified out");
            }
            if (o->mRefCount != n->mRefCount) ctx.Fail("BodyOption QI refcount mismatch");
        }
        if (CallFaceSlot<uint32_t>(origBuf, faceOff, 1) != CallFaceSlot<uint32_t>(oursBuf, faceOff, 1))
            ctx.Fail("BodyOption AddRef face+%u mismatch", faceOff);
        if (CallFaceSlot<uint32_t>(origBuf, faceOff, 2) != CallFaceSlot<uint32_t>(oursBuf, faceOff, 2))
            ctx.Fail("BodyOption Release face+%u mismatch", faceOff);
    }

    // +0x78 slots 3..6
    auto *oBase = CallFaceSlot<cITSSkinEntryBase *>(origBuf, 0x78, 3);
    auto *nBase = CallFaceSlot<cITSSkinEntryBase *>(oursBuf, 0x78, 3);
    if (reinterpret_cast<uint8_t *>(oBase) != origBuf || reinterpret_cast<uint8_t *>(nBase) != oursBuf)
        ctx.Fail("BodyOption slot 3 GetSkinEntryBase mismatch");
    if (CallFaceSlot<uint32_t>(origBuf, 0x78, 4) != CallFaceSlot<uint32_t>(oursBuf, 0x78, 4))
        ctx.Fail("BodyOption slot 4 GetSubtype mismatch");
    if (!SameKey(*CallFaceSlot<const cGZPersistResourceKey *>(origBuf, 0x78, 5),
                 *CallFaceSlot<const cGZPersistResourceKey *>(oursBuf, 0x78, 5)))
        ctx.Fail("BodyOption slot 5 GetSkelKey mismatch");
    if (!SameKey(*CallFaceSlot<const cGZPersistResourceKey *>(origBuf, 0x78, 6),
                 *CallFaceSlot<const cGZPersistResourceKey *>(oursBuf, 0x78, 6)))
        ctx.Fail("BodyOption slot 6 GetFamily mismatch");

    DestroyOrigBodyOption(origBuf);
    DestroyOursBodyOption(oursBuf);
}

DIFF_TEST(cas_part_entries_a_BodyOption_WriteReadCopy, 0xb77e60)
{
    svcfx::AllocatorScope allocScope;
    FakePersistSystem fakePersist = FakePersistSystem::Make();
    PersistSystemScope persistScope(&fakePersist);

    // WriteToPropertySet: all-zero skelKey (RemoveProperty), each of the 4 words individually non-zero, skinType==10
    // vs !=10, context null vs non-null.
    const cGZPersistResourceKey skelKeys[] = {
        MakeKey(0, 0, 0, 0),
        MakeKey(1, 0, 0, 0),
        MakeKey(0, 2, 0, 0),
        MakeKey(0, 0, 3, 0),
        MakeKey(0, 0, 0, 4),
    };
    for (size_t ci = 0; ci < std::size(skelKeys); ++ci) {
        alignas(16) uint8_t origBuf[sizeof(cTSPartBodyOptionEntry)];
        alignas(16) uint8_t oursBuf[sizeof(cTSPartBodyOptionEntry)];
        BuildOrigBodyOption(origBuf);
        BuildOursBodyOption(oursBuf);

        auto *o = reinterpret_cast<cTSPartBodyOptionEntry *>(origBuf);
        auto *n = reinterpret_cast<cTSPartBodyOptionEntry *>(oursBuf);
        SeedCommonBaseFields(o, 50 + static_cast<uint32_t>(ci));
        SeedCommonBaseFields(n, 50 + static_cast<uint32_t>(ci));
        o->mSkinType = n->mSkinType = (ci == 2) ? 0u : cTSPartBodyOptionEntry::kSkinTypeBodyOption;
        o->mSkelKey = n->mSkelKey = skelKeys[ci];
        o->mSubtype = n->mSubtype = 0x100u + static_cast<uint32_t>(ci);

        FakePropertySet origProps;
        FakePropertySet oursProps;
        ResourceKeyVector origKeys;
        ResourceKeyVector oursKeys;
        const bool useCtx = (ci != 3);

        fakePersist.getMgrCalls = 0;
        int64_t oDelta = 0;
        {
            AllocationCounter ac;
            CallFaceSlot<void>(origBuf, 0, 28, static_cast<cIGZPropertySetString *>(&origProps),
                               useCtx ? static_cast<void *>(&origKeys) : nullptr);
            oDelta = ac.Blocks();
        }
        const uint32_t oMgrCalls = fakePersist.getMgrCalls;

        fakePersist.getMgrCalls = 0;
        int64_t nDelta = 0;
        {
            AllocationCounter ac;
            CallFaceSlot<void>(oursBuf, 0, 28, static_cast<cIGZPropertySetString *>(&oursProps),
                               useCtx ? static_cast<void *>(&oursKeys) : nullptr);
            nDelta = ac.Blocks();
        }
        if (oMgrCalls != fakePersist.getMgrCalls) {
            ctx.Fail("WriteToPropertySet getMgrCalls %u != %u", oMgrCalls, fakePersist.getMgrCalls);
        }

        CompareBodyOption(ctx, "BodyOption_Write", origBuf, oursBuf);
        ComparePropEvents(ctx, "BodyOption_Write", origProps.events, oursProps.events);
        CompareKeyVectors(ctx, "BodyOption_Write", origKeys, oursKeys);
        if (oDelta != nDelta) ctx.Fail("BodyOption Write alloc delta %lld != %lld", oDelta, nDelta);

        DestroyOrigBodyOption(origBuf);
        DestroyOursBodyOption(oursBuf);
    }

    // ReadFromPropertySet: context valid, context OOB, context null, subtype present vs absent.
    ResourceKeyVector keyTable;
    keyTable.push_back(MakeKey(0x21, 0x22, 0x23, 0x24));
    for (int ci = 0; ci < 3; ++ci) {
        alignas(16) uint8_t origBuf[sizeof(cTSPartBodyOptionEntry)];
        alignas(16) uint8_t oursBuf[sizeof(cTSPartBodyOptionEntry)];
        BuildOrigBodyOption(origBuf);
        BuildOursBodyOption(oursBuf);

        FakePropertySet origProps;
        FakePropertySet oursProps;
        auto putAll = [&](auto fn) {
            fn(origProps);
            fn(oursProps);
        };
        void *ctxPtr = (ci == 2) ? nullptr : static_cast<void *>(&keyTable);
        if (ci == 0) {
            putAll([](FakePropertySet &p) {
                p.PutUint("skelkeyidx", 0);
                p.PutUint("subtype", 0x777u);
            });
        } else if (ci == 1) {
            putAll([](FakePropertySet &p) {
                p.PutUint("skelkeyidx", 1); // OOB
            });
        } else {
            putAll([](FakePropertySet &p) {
                p.PutUint("skelkeyidx", 0);
                p.PutUint("subtype", 0x888u);
            });
        }

        CallFaceSlot<void>(origBuf, 0, 29, static_cast<cIGZPropertySetString *>(&origProps), ctxPtr,
                           static_cast<cIGZPersistDBSegment *>(nullptr));
        CallFaceSlot<void>(oursBuf, 0, 29, static_cast<cIGZPropertySetString *>(&oursProps), ctxPtr,
                           static_cast<cIGZPersistDBSegment *>(nullptr));
        CompareBodyOption(ctx, "BodyOption_Read", origBuf, oursBuf);
        ComparePropEvents(ctx, "BodyOption_Read", origProps.events, oursProps.events);

        DestroyOrigBodyOption(origBuf);
        DestroyOursBodyOption(oursBuf);
    }

    // CopyFrom: matching cTSPartBodyOptionEntry and non-matching cTSSkinBase.
    {
        cTSPartBodyOptionEntry src;
        src.AddRef();
        SeedCommonBaseFields(&src, 60);
        src.mSkelKey = MakeKey(0x91, 0x92, 0x93, 0x94);
        src.mSubtype = 0x55443322u;

        cTSSkinBase plainSrc;
        SeedCommonBaseFields(&plainSrc, 61);

        for (int match = 0; match < 2; ++match) {
            alignas(16) uint8_t origBuf[sizeof(cTSPartBodyOptionEntry)];
            alignas(16) uint8_t oursBuf[sizeof(cTSPartBodyOptionEntry)];
            BuildOrigBodyOption(origBuf);
            BuildOursBodyOption(oursBuf);

            cITSSkinEntryBase *s = match ? static_cast<cITSSkinEntryBase *>(&src)
                                         : static_cast<cITSSkinEntryBase *>(&plainSrc);
            CallFaceSlot<void>(origBuf, 0, 31, s);
            CallFaceSlot<void>(oursBuf, 0, 31, s);
            CompareBodyOption(ctx, match ? "BodyOption_CopyMatch" : "BodyOption_CopyNonMatch", origBuf, oursBuf);

            DestroyOrigBodyOption(origBuf);
            DestroyOursBodyOption(oursBuf);
        }
    }
}

} // namespace
