// Differential tests for gscflags::ObjectFlags (0x57d860) and its internal filters/helpers
// (src/simantics/GscObjectFlags.h/.cpp).
//
// Tests:
//   - GscObjectFlags_Helpers (0x57c290, 0x57c2f0, 0x57cc80, 0x500450, 0x5a9ab0): RZAutoRef virtual-base & plain
//     constructors, HolderGet, ResourceKeysDiffer, and GZServiceAllocator::deallocate (cold & warm cache).
//   - GscObjectFlags_LoadSimOutfit (0x54ac80): null person / null info / null fileRef / GetResource 0 and 1 (with
//     junk upper bytes in return value), exact Key16 {0xac598eac, group, 1, 0} and iid 0xac598ea8.
//   - GscObjectFlags_Filters (0x57c770, 0x57e960, 0x57ce80, 0x57c800, 0x57d700, 0x57c8f0, 0x57d7b0): standalone-shape
//     construction, byte-exact field layout (normalising only the primary vtable word via vtpair; skipping unwritten
//     3-byte tail padding after bool mFound on cMonsterSkinFilter [+0x25..+0x27] and cWerewolfHairFilter [+0x15..+0x17]
//     as the original constructors never write those padding bytes), and full vtable slot dispatch on all 5 slots of all
//     3 filter classes (including deleting destructor with flags 0 & 1 and Release-to-delete via DeleteRecorder).
//   - GscObjectFlags_ObjectFlags (0x57d860): full end-to-end differential test over deterministic edge cases + 250
//     seeded worlds covering throw(0x1c) on missing cITSPerson, GetArgument(0) 0/nonzero/negative/junk-high-word,
//     early no-op when flag already matches, IsPersonObject false, LoadSimOutfit failure, enable/disable paths for
//     vampire (4), werewolf (0x40), other masks (0, 0x08, 0x44, 0x8000, junk upper 16 bits), real filter vtable
//     invocation inside FindType1Matching / RemoveMatchingPartKeys with 0/1/2+ candidates (forcing real
//     GZServiceAllocator allocations via svcfx::AllocatorScope), male/female werewolf hair branches, morph GUID text
//     calls, distinct 1st/2nd GetDataId answers for SaveSnapshot vs RunOutfitJob, RunOutfitJob failure, null vs non-null
//     virtual-base person model component, negative/zero/nonzero outfitKind and packed 0x77/0x78 shorts, exact event
//     log ordering, and final refcount/allocation parity.
#include "difftest.h"
#include "free_recorder.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "cas/cITSCASBodyPartSystem.h"
#include "cas/cTSCASSystem.h"
#include "cas/cTSSkinCatalog.h"
#include "game/game.h"
#include "gz/cGZPersistResourceKeyFilter.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/TokenObjectInfoStub.h"
#include "ifaces/cTSObjectStub.h"
#include "rz/RZAutoRef.h"
#include "rz/ServiceGetters.h"
#include "rz/cGZAllocatorService.h"
#include "simantics/GscObjectFlags.h"
#include "ts/cTSObjectFileRef.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

using nTSCASCore::SkinKey;
using nTSCASCore::SkinPtrVector;

// ---- Vtable pair registration for the three standalone-shape filter classes ----

class DummyOutfitForVt : public gscflags::cISimOutfitMasksView {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 0; }
    uint32_t GetAges() override { return 0; }
    uint32_t GetGenders() override { return 0; }
    uint32_t GetStyleMask() override { return 0; }
};

const void *OurOverlayKeyFilterVt()
{
    void *const saved = ts2_rva_10faf74;
    static int dummyCatalog = 0;
    ts2_rva_10faf74 = &dummyCatalog;
    gscflags::cMonsterNakedOverlayKeyFilter f(0);
    ts2_rva_10faf74 = saved;
    return shape::VTableAt(&f, 0);
}

const void *OurMonsterSkinFilterVt()
{
    DummyOutfitForVt outfit;
    gscflags::cMonsterSkinFilter f(0, &outfit, 0);
    return shape::VTableAt(&f, 0);
}

const void *OurWerewolfHairFilterVt()
{
    DummyOutfitForVt outfit;
    gscflags::cWerewolfHairFilter f(&outfit);
    return shape::VTableAt(&f, 0);
}

const vtpair::Entry kFilterVtPairs[] = {
    {"cMonsterNakedOverlayKeyFilter", gscflags::cMonsterNakedOverlayKeyFilter::kVTable, &OurOverlayKeyFilterVt},
    {"cMonsterSkinFilter", gscflags::cMonsterSkinFilter::kVTable, &OurMonsterSkinFilterVt},
    {"cWerewolfHairFilter", gscflags::cWerewolfHairFilter::kVTable, &OurWerewolfHairFilterVt},
};
REGISTER_VT_PAIRS(kFilterVtPairs);

// ---- Event log helpers ----

std::vector<uint32_t> gEvents;

void Log(std::initializer_list<uint32_t> words)
{
    for (uint32_t w : words) gEvents.push_back(w);
}

void LogKey(const SkinKey *k)
{
    if (!k) {
        gEvents.push_back(0xdead0000u);
        return;
    }
    gEvents.push_back(k->type);
    gEvents.push_back(k->group);
    gEvents.push_back(k->instance);
    gEvents.push_back(k->resource);
}

void LogText(const char *s)
{
    if (!s) {
        gEvents.push_back(0xdead0001u);
        return;
    }
    const size_t n = std::strlen(s);
    gEvents.push_back(static_cast<uint32_t>(n));
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; ++i) {
        h ^= static_cast<uint8_t>(s[i]);
        h *= 16777619u;
    }
    gEvents.push_back(h);
}

enum EventTag : uint32_t {
    kEvObjQI = 0x1001,
    kEvObjGetArg = 0x1002,
    kEvObjGetInfo = 0x1003,
    kEvObjFindModel = 0x1004,
    kEvPersonAddRef = 0x1101,
    kEvPersonRelease = 0x1102,
    kEvPersonGetObj = 0x1103,
    kEvPersonGetSimObj = 0x1104,
    kEvPersonGetData = 0x1105,
    kEvPersonSetData = 0x1106,
    kEvPersonIsMale = 0x1107,
    kEvInfoIsPerson = 0x1201,
    kEvInfoGetFileRef = 0x1202,
    kEvInfoGetDataId = 0x1203,
    kEvFileRefGetGroup = 0x1301,
    kEvPersistGetRes = 0x1401,
    kEvOutfitRelease = 0x1501,
    kEvOutfitGetAges = 0x1502,
    kEvOutfitGetGenders = 0x1503,
    kEvOutfitGetStyles = 0x1504,
    kEvOutfitAddPartKey = 0x1505,
    kEvOutfitSetPartKey = 0x1506,
    kEvOutfitRemoveMatching = 0x1507,
    kEvOutfitClearPartKeys = 0x1508,
    kEvCasShowFace = 0x1601,
    kEvCasRunOutfitJob = 0x1602,
    kEvCatalogFindType1 = 0x1701,
    kEvCatalogApplyEntry = 0x1702,
    kEvBodyApplyGuid = 0x1801,
    kEvBodySaveSnap = 0x1802,
    kEvBodyClearData = 0x1803,
    kEvPartAddRef = 0x1901,
    kEvPartRelease = 0x1902,
    kEvPartGetProps = 0x1903,
    kEvPartGetFamily = 0x1904,
    kEvPartGetParts = 0x1905,
    kEvPropsGetKey = 0x1a01,
    kEvPropsGetAges = 0x1a02,
    kEvPropsGetGenders = 0x1a03,
    kEvPropsGetStyles = 0x1a04,
    kEvPropsGetCats = 0x1a05,
    kEvModelApply = 0x1b01,
    kEvModelVBaseAddRef = 0x1b02,
    kEvModelVBaseRelease = 0x1b03,
    kEvAllocFree = 0x1c01,
    kEvAllocGetService = 0x1c02,
};

// ---- RAII guard for image globals (XC-initialised family GUIDs & cached service pointers) ----

struct MonsterGlobalsGuard {
    difftest::Context &ctx;
    SkinKey savedVampire{};
    SkinKey savedWerewolf{};
    SkinKey savedHair{};
    void *savedPersist = nullptr;
    void *savedCas = nullptr;
    void *savedCatalog = nullptr;
    void *savedBodyPart = nullptr;

    explicit MonsterGlobalsGuard(difftest::Context &c) : ctx(c)
    {
        savedVampire = *ctx.image.At<SkinKey>(0x10dbf20);
        savedWerewolf = *ctx.image.At<SkinKey>(0x10dbf30);
        savedHair = *ctx.image.At<SkinKey>(0x10dbf40);
        *ctx.image.At<SkinKey>(0x10dbf20) = gscflags::kVampireSkinFamilyGuid;
        *ctx.image.At<SkinKey>(0x10dbf30) = gscflags::kWerewolfSkinFamilyGuid;
        *ctx.image.At<SkinKey>(0x10dbf40) = gscflags::kWerewolfHairFamilyGuid;

        savedPersist = ts2_rva_10faf6c;
        savedCas = ts2_rva_10cc8ec;
        savedCatalog = ts2_rva_10faf74;
        savedBodyPart = ts2_rva_10faf70;
    }

    ~MonsterGlobalsGuard()
    {
        *ctx.image.At<SkinKey>(0x10dbf20) = savedVampire;
        *ctx.image.At<SkinKey>(0x10dbf30) = savedWerewolf;
        *ctx.image.At<SkinKey>(0x10dbf40) = savedHair;

        ts2_rva_10faf6c = savedPersist;
        ts2_rva_10cc8ec = savedCas;
        ts2_rva_10faf74 = savedCatalog;
        ts2_rva_10faf70 = savedBodyPart;
    }

    MonsterGlobalsGuard(const MonsterGlobalsGuard &) = delete;
    MonsterGlobalsGuard &operator=(const MonsterGlobalsGuard &) = delete;
};

// ---- Fake COM objects ----

class FakeUnknown : public cIGZUnknown {
public:
    uint32_t id = 0;
    int32_t refs = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        ++refs;
        Log({kEvPartAddRef, id, static_cast<uint32_t>(refs)});
        return static_cast<uint32_t>(refs);
    }
    uint32_t Release() override
    {
        --refs;
        Log({kEvPartRelease, id, static_cast<uint32_t>(refs)});
        return static_cast<uint32_t>(refs);
    }
};

// Virtual-base person model component (matches class 0xfa1c39f7 / iid 0x1a34f3f4 layout: vbptr at +4, entry 1 = offset
// to cIGZUnknown base).
class FakePersonModelComponent : public virtual cIGZUnknown {
public:
    uint32_t id = 77;
    int32_t refs = 1;

    // UNKNOWN: slots 0..7 of person model component interface 0x1a34f3f4 (class 0xfa1c39f7); 0x57d860 only calls
    // slot 8 (ApplyAgeAndOutfit) and releases through the virtual cIGZUnknown base.
    virtual void UnidentifiedSlot0() {}
    virtual void UnidentifiedSlot1() {}
    virtual void UnidentifiedSlot2() {}
    virtual void UnidentifiedSlot3() {}
    virtual void UnidentifiedSlot4() {}
    virtual void UnidentifiedSlot5() {}
    virtual void UnidentifiedSlot6() {}
    virtual void UnidentifiedSlot7() {}
    virtual void ApplyAgeAndOutfit(int32_t outfitKind, uint32_t hasPacked, uint32_t outfitPacked, uint32_t mode,
                                   uint32_t flag)
    {
        Log({kEvModelApply, id, static_cast<uint32_t>(outfitKind), hasPacked, outfitPacked, mode, flag});
    }

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        ++refs;
        Log({kEvModelVBaseAddRef, id, static_cast<uint32_t>(refs)});
        return static_cast<uint32_t>(refs);
    }
    uint32_t Release() override
    {
        --refs;
        Log({kEvModelVBaseRelease, id, static_cast<uint32_t>(refs)});
        return static_cast<uint32_t>(refs);
    }
};

class FakeSkinPartProperties : public nTSCASCore::cISkinPartPropertiesMasks {
public:
    uint32_t id = 0;
    SkinKey resourceKey{};
    uint32_t ages = 0;
    uint32_t genders = 0;
    uint32_t styles = 0;
    uint32_t categories = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 0; }

    SkinKey *GetResourceKey(SkinKey *out) override
    {
        *out = resourceKey;
        Log({kEvPropsGetKey, id});
        LogKey(out);
        return out;
    }
    uint32_t GetAges() override
    {
        Log({kEvPropsGetAges, id, ages});
        return ages;
    }
    uint32_t GetGenders() override
    {
        Log({kEvPropsGetGenders, id, genders});
        return genders;
    }
    uint32_t GetStyles() override
    {
        Log({kEvPropsGetStyles, id, styles});
        return styles;
    }
    uint32_t GetCategories() override
    {
        Log({kEvPropsGetCats, id, categories});
        return categories;
    }
};

class FakeSkinPart : public nTSCASCore::cISkinPartFull {
public:
    uint32_t id = 0;
    int32_t refs = 1;
    FakeSkinPartProperties props;
    SkinKey familyKey{};
    uint16_t parts = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        ++refs;
        Log({kEvPartAddRef, id, static_cast<uint32_t>(refs)});
        return static_cast<uint32_t>(refs);
    }
    uint32_t Release() override
    {
        --refs;
        Log({kEvPartRelease, id, static_cast<uint32_t>(refs)});
        return static_cast<uint32_t>(refs);
    }
    nTSCASCore::cISkinPartPropertiesMasks *GetProperties() override
    {
        Log({kEvPartGetProps, id});
        return &props;
    }
    const SkinKey *GetFamilyKey() override
    {
        Log({kEvPartGetFamily, id});
        return &familyKey;
    }
    uint16_t GetParts() override
    {
        Log({kEvPartGetParts, id, parts});
        return parts;
    }
};

class FakeFileRef : public cITSObjectFileRef {
public:
    uint32_t group = 0x12345678u;

    [[noreturn]] void Unasked(const char *slot) const
    {
        std::fprintf(stderr, "FakeFileRef unexpected %s\n", slot);
        std::abort();
    }
    bool QueryInterface(uint32_t, void **) override { Unasked("QI"); }
    uint32_t AddRef() override { Unasked("AddRef"); }
    uint32_t Release() override { Unasked("Release"); }
    int32_t CreatePackageFile(cIGZString *) override { Unasked("CreatePackageFile"); }
    int32_t DeletePackageFile(cIGZString *) override { Unasked("DeletePackageFile"); }
    int32_t Open(uint32_t, uint32_t) override { Unasked("Open"); }
    int32_t BindFile(cIGZString *, uint32_t) override { Unasked("BindFile"); }
    int32_t Reopen() override { Unasked("Reopen"); }
    int32_t Close(bool) override { Unasked("Close"); }
    bool HasWritableSegment() override { Unasked("HasWritableSegment"); }
    uint32_t GetPackedFileKind() override { Unasked("GetPackedFileKind"); }
    uint32_t GetGroup() override
    {
        Log({kEvFileRefGetGroup, group});
        return group;
    }
    int32_t GetPath(cIGZString *) override { Unasked("GetPath"); }
    void GetFileName(cIGZString *) override { Unasked("GetFileName"); }
    int32_t GetDisplayName(cIGZString *) override { Unasked("GetDisplayName"); }
    void SetName(cIGZString *) override { Unasked("SetName"); }
    bool IsOpen() override { Unasked("IsOpen"); }
    uint32_t GetPackedFileGroup() override { Unasked("GetPackedFileGroup"); }
    bool OpenRecordByKey(const cGZPersistResourceKey *, cITSPersistDBRecord **) override { Unasked("OpenRecordByKey"); }
    bool OpenRecord(uint32_t, uint32_t, cITSPersistDBRecord **) override { Unasked("OpenRecord"); }
    bool GetResourceName(uint32_t, uint32_t, cIGZString *) override { Unasked("GetResourceName"); }
    bool OpenRecordByName(uint32_t, cIGZString *, cITSPersistDBRecord **) override { Unasked("OpenRecordByName"); }
    bool GetInstanceForName(uint32_t, cIGZString *, uint16_t *) override { Unasked("GetInstanceForName"); }
    void GetRecordName(cITSPersistDBRecord *, cIGZString *) override { Unasked("GetRecordName"); }
    void GetRecordInstance(cITSPersistDBRecord *, uint16_t *) override { Unasked("GetRecordInstance"); }
    void GetRecordType(cITSPersistDBRecord *, uint32_t *) override { Unasked("GetRecordType"); }
    void MakeUniqueName(uint32_t, cIGZString *) override { Unasked("MakeUniqueName"); }
    int32_t AddRecord(cITSPersistDBRecord *, uint32_t, uint32_t, cIGZString *, uint32_t) override { Unasked("AddRecord"); }
    int32_t CommitRecord(cITSPersistDBRecord *) override { Unasked("CommitRecord"); }
    int32_t DeleteRecord(cITSPersistDBRecord *) override { Unasked("DeleteRecord"); }
    int32_t CommitRecordAs(cITSPersistDBRecord *, uint32_t, uint32_t, cIGZString *, uint32_t) override
    {
        Unasked("CommitRecordAs");
    }
};

class FakeObjectInfo : public ifaces::TokenObjectInfoStub<FakeObjectInfo> {
public:
    bool isPerson = true;
    void *fileRef = nullptr;
    uint32_t dataId1 = 0x101u;
    uint32_t dataId2 = 0x202u;
    uint32_t dataIdCalls = 0;

    [[noreturn]] void Unasked(const char *iface, const char *slot) const
    {
        std::fprintf(stderr, "FakeObjectInfo unexpected %s::%s\n", iface, slot);
        std::abort();
    }
    bool IsPersonObject() override
    {
        Log({kEvInfoIsPerson, isPerson ? 1u : 0u});
        return isPerson;
    }
    void *GetFileRef() override
    {
        Log({kEvInfoGetFileRef, fileRef ? 1u : 0u});
        return fileRef;
    }
    uint32_t GetDataId() override
    {
        const uint32_t ans = (dataIdCalls++ == 0) ? dataId1 : dataId2;
        Log({kEvInfoGetDataId, dataIdCalls, ans});
        return ans;
    }
};

class FakePersistSystem : public gscflags::cIPersistResourceLookup {
public:
    void *outfitResult = nullptr;
    uint8_t getResReturn = 1;
    bool writeOutOnFail = false;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 0; }
    uint8_t GetResource(const SkinKey *key, uint32_t typeId, void **out, uint32_t flagA, uint32_t flagB) override
    {
        Log({kEvPersistGetRes, key->type, key->group, key->instance, key->resource, typeId, flagA, flagB,
             static_cast<uint32_t>(getResReturn)});
        if (out && (getResReturn != 0 || writeOutOnFail)) *out = outfitResult;
        return getResReturn;
    }
};

class FakeOutfitData : public gscflags::cISimOutfitOverlayView {
public:
    int32_t refs = 1;
    uint32_t ages = 0x08u;
    uint32_t genders = 0x02u;
    uint32_t styles = 0x01u;
    std::vector<SkinKey> overlayKeysToProbe;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return static_cast<uint32_t>(++refs); }
    uint32_t Release() override
    {
        --refs;
        Log({kEvOutfitRelease, static_cast<uint32_t>(refs)});
        return static_cast<uint32_t>(refs);
    }
    uint32_t GetAges() override
    {
        Log({kEvOutfitGetAges, ages});
        return ages;
    }
    uint32_t GetGenders() override
    {
        Log({kEvOutfitGetGenders, genders});
        return genders;
    }
    uint32_t GetStyleMask() override
    {
        Log({kEvOutfitGetStyles, styles});
        return styles;
    }
    void AddPartKey(uint32_t category, uint32_t partFlags, const SkinKey *key) override
    {
        Log({kEvOutfitAddPartKey, category, partFlags});
        LogKey(key);
    }
    void SetPartKey(uint32_t category, uint32_t partFlags, const SkinKey *key) override
    {
        Log({kEvOutfitSetPartKey, category, partFlags});
        LogKey(key);
    }
    uint32_t RemoveMatchingPartKeys(uint32_t category, uint32_t partFlags, cIGZPersistResourceKeyFilter *filter) override
    {
        Log({kEvOutfitRemoveMatching, category, partFlags});
        uint32_t removed = 0;
        for (const SkinKey &k : overlayKeysToProbe) {
            const bool inc = filter->IsKeyIncluded(&k.type);
            Log({kEvOutfitRemoveMatching, 0xeeu, inc ? 1u : 0u});
            if (inc) ++removed;
        }
        return removed;
    }
    void ClearPartKeys(uint32_t category, uint32_t partFlags) override
    {
        Log({kEvOutfitClearPartKeys, category, partFlags});
    }
};

class FakeSimObject : public ifaces::cTSObjectStub<FakeSimObject> {
public:
    void *personFace = nullptr;
    int16_t arg0 = 1;
    FakeObjectInfo *info = nullptr;
    void *modelComponent = nullptr;

    [[noreturn]] void Unasked(const char *iface, const char *slot) const
    {
        std::fprintf(stderr, "FakeSimObject unexpected %s::%s\n", iface, slot);
        std::abort();
    }
    uint8_t QueryInterface(uint32_t interfaceId, void **out) override
    {
        Log({kEvObjQI, interfaceId, personFace ? 1u : 0u});
        if (out) *out = personFace;
        return personFace ? 1u : 0u;
    }
    int16_t GetArgument(uint32_t index) override
    {
        Log({kEvObjGetArg, index, static_cast<uint16_t>(arg0)});
        return arg0;
    }
    ifaces::TokenObjectInfo *GetObjectInfo() override
    {
        Log({kEvObjGetInfo, info ? 1u : 0u});
        return info;
    }
    uint8_t FindModelInterface(uint32_t classId, uint32_t iid, void **out) override
    {
        Log({kEvObjFindModel, classId, iid, modelComponent ? 1u : 0u});
        if (out) *out = modelComponent;
        return modelComponent ? 1u : 0u;
    }
};

class FakePerson : public gscflags::cIPersonOverlayView {
public:
    int32_t refs = 1;
    FakeSimObject *simObject = nullptr;
    uint16_t monsterFlags = 0;
    uint16_t outfitKind = 0;
    uint16_t sourceLow = 0;
    uint16_t sourceHigh = 0;
    uint8_t isMale = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        ++refs;
        Log({kEvPersonAddRef, static_cast<uint32_t>(refs)});
        return static_cast<uint32_t>(refs);
    }
    uint32_t Release() override
    {
        --refs;
        Log({kEvPersonRelease, static_cast<uint32_t>(refs)});
        return static_cast<uint32_t>(refs);
    }
    ifaces::cTSObject *GetObject() override
    {
        Log({kEvPersonGetObj});
        return simObject;
    }
    ifaces::cTSObject *GetSimObject() override
    {
        Log({kEvPersonGetSimObj});
        return simObject;
    }
    uint16_t GetPersonData(uint32_t field, uint32_t flag) override
    {
        uint16_t val = 0;
        if (field == 0x54u) val = monsterFlags;
        else if (field == 0x08u) val = outfitKind;
        else if (field == 0x77u) val = sourceLow;
        else if (field == 0x78u) val = sourceHigh;
        Log({kEvPersonGetData, field, flag, val});
        return val;
    }
    void SetPersonData(uint32_t field, uint32_t value, uint32_t flag) override
    {
        Log({kEvPersonSetData, field, value, flag});
        if (field == 0x54u) monsterFlags = static_cast<uint16_t>(value);
    }
    uint8_t IsMale() override
    {
        Log({kEvPersonIsMale, isMale});
        return isMale;
    }
};

class FakeCASSystem : public nTSCASCore::cITSCASSystem {
public:
    bool runJobReturn = true;

    [[noreturn]] void Unasked(const char *slot) const
    {
        std::fprintf(stderr, "FakeCASSystem unexpected %s\n", slot);
        std::abort();
    }
    bool QueryInterface(uint32_t, void **) override { Unasked("QI"); }
    uint32_t AddRef() override { Unasked("AddRef"); }
    uint32_t Release() override { Unasked("Release"); }
    uint32_t GetEditedSimId() override { Unasked("GetEditedSimId"); }
    void SetEditedSimId(uint32_t) override { Unasked("SetEditedSimId"); }
    int32_t CreateSim(int32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, void *, uint32_t) override
    {
        Unasked("CreateSim");
    }
    int32_t CreateChild(int32_t, int32_t, uint32_t, uint32_t) override { Unasked("CreateChild"); }
    bool SetEditedSim(void *) override { Unasked("SetEditedSim"); }
    bool RunOutfitJob(uint32_t source, uint32_t kind, const SkinKey *keyA, const SkinKey *keyB, uint32_t flag) override
    {
        Log({kEvCasRunOutfitJob, source, kind, keyA ? 1u : 0u, keyB ? 1u : 0u, flag, runJobReturn ? 1u : 0u});
        return runJobReturn;
    }
    bool FixOutfitParts(uint32_t, uint32_t) override { Unasked("FixOutfitParts"); }
    bool ApplySpecialOutfit(const SkinKey *, uint32_t, uint32_t) override { Unasked("ApplySpecialOutfit"); }
    bool IsIdle() override { Unasked("IsIdle"); }
    bool GetResult(uint32_t, bool *) override { Unasked("GetResult"); }
    bool IsNotDefault(const SkinKey *) override { Unasked("IsNotDefault"); }
    bool RefreshContent(const SkinKey *) override { Unasked("RefreshContent"); }
    bool IsCustomOrNotDefault(const SkinKey *) override { Unasked("IsCustomOrNotDefault"); }
    bool DeleteContent(const SkinKey *) override { Unasked("DeleteContent"); }
    bool ResetCaches() override { Unasked("ResetCaches"); }
    bool FillTypeCaches() override { Unasked("FillTypeCaches"); }
    bool FindBinByName(const char *, uint32_t, void **) override { Unasked("FindBinByName"); }
    bool FillNames(void *, void *) override { Unasked("FillNames"); }
    void ReloadOutfits(void *) override { Unasked("ReloadOutfits"); }
    bool HasFragments(uint32_t, int32_t, uint32_t, uint32_t, const SkinKey *, const SkinKey *, uint32_t) override
    {
        Unasked("HasFragments");
    }
    int32_t QueryFragments(void *, nTSCASCore::CASItemVector *, uint32_t, int32_t, const SkinKey *, const SkinKey *,
                           uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) override
    {
        Unasked("QueryFragments");
    }
    bool LoadResource(const SkinKey *, uint32_t, void **) override { Unasked("LoadResource"); }
    bool FilterFragments(void *, nTSCASCore::CASItemVector *, uint32_t, uint32_t, uint32_t, const SkinKey *,
                         const SkinKey *, uint32_t) override
    {
        Unasked("FilterFragments");
    }
    bool GetCosmetics(void *, nTSCASCore::CASItemVector *, uint32_t, uint32_t, uint32_t, const SkinKey *,
                      const SkinKey *, const SkinKey *, uint32_t, uint32_t) override
    {
        Unasked("GetCosmetics");
    }
    bool GetArchetypes(void *, nTSCASCore::CASItemVector *, uint32_t, uint32_t, uint32_t) override
    {
        Unasked("GetArchetypes");
    }
    bool GetModifiers(void *, nTSCASCore::CASItemVector *, uint32_t, uint32_t, uint32_t) override
    {
        Unasked("GetModifiers");
    }
    bool GetSkinTones(void *, nTSCASCore::CASItemVector *, uint32_t, uint32_t, uint32_t, uint32_t) override
    {
        Unasked("GetSkinTones");
    }
    bool GetBodyOptions(void *, nTSCASCore::CASItemVector *, uint32_t, uint32_t, uint32_t, uint32_t) override
    {
        Unasked("GetBodyOptions");
    }
    bool GetSkinFragments(void *, nTSCASCore::CASItemVector *, uint32_t, uint32_t, const SkinKey *, const SkinKey *,
                          uint32_t, uint32_t, uint32_t, uint32_t, const SkinKey *) override
    {
        Unasked("GetSkinFragments");
    }
    void *FindSkinPart(uint32_t, void *, uint32_t, uint32_t, const SkinKey *, const SkinKey *, uint32_t) override
    {
        Unasked("FindSkinPart");
    }
    bool ApplyParts(void *, const SkinKey *, uint32_t) override { Unasked("ApplyParts"); }
    void *FindMeshOverlay(uint32_t, void *, uint32_t, uint32_t, const SkinKey *, const SkinKey *) override
    {
        Unasked("FindMeshOverlay");
    }
    bool ApplyMeshOverlay(void *, const SkinKey *, uint32_t, uint32_t) override { Unasked("ApplyMeshOverlay"); }
    bool ShowFace(void *sim, uint32_t show) override
    {
        Log({kEvCasShowFace, sim ? 1u : 0u, show});
        return true;
    }
    bool ExportFace(const char *, void *, uint32_t, uint32_t) override { Unasked("ExportFace"); }
    bool FindFaceOverlay(void *, uint32_t) override { Unasked("FindFaceOverlay"); }
    void *PickRandomOutfit(uint32_t, uint32_t, uint32_t, uint32_t) override { Unasked("PickRandomOutfit"); }
};

class FakeSkinCatalog : public nTSCASCore::cITSSkinCatalog {
public:
    std::vector<FakeSkinPart *> candidates;
    std::vector<FakeSkinPart *> applyParts;
    bool applyReturnOnMiss = false;
    bool writeOutOnApplyMiss = false;

    [[noreturn]] void Unasked(const char *slot) const
    {
        std::fprintf(stderr, "FakeSkinCatalog unexpected %s\n", slot);
        std::abort();
    }
    bool QueryInterface(uint32_t, void **) override { Unasked("QI"); }
    uint32_t AddRef() override { Unasked("AddRef"); }
    uint32_t Release() override { Unasked("Release"); }
    uint32_t CountOfType(uint32_t) override { Unasked("CountOfType"); }
    uint32_t TotalCount() override { Unasked("TotalCount"); }
    uint32_t MappedId1(uint32_t) override { Unasked("MappedId1"); }
    uint32_t MappedId2(uint32_t) override { Unasked("MappedId2"); }
    bool AddResource(void *, void *) override { Unasked("AddResource"); }
    bool RemoveResource(void *) override { Unasked("RemoveResource"); }
    uint32_t Reload() override { Unasked("Reload"); }
    void ClearAll() override { Unasked("ClearAll"); }
    void FindType1(SkinPtrVector *, uint8_t, uint8_t, const SkinKey *, const SkinKey *, uint8_t, uint32_t, uint16_t,
                   const SkinKey *) override
    {
        Unasked("FindType1");
    }
    void FindType1Matching(SkinPtrVector *out, void *predicatePtr, bool append, int32_t max) override
    {
        auto *const pred = static_cast<nTSCASCore::cITSSkinFilter *>(predicatePtr);
        const uint32_t catMask = pred->GetCategoryMask();
        Log({kEvCatalogFindType1, catMask, append ? 1u : 0u, static_cast<uint32_t>(max)});
        if (!append) out->clear();
        for (FakeSkinPart *cand : candidates) {
            const bool accepted = pred->Accept(cand);
            Log({kEvCatalogFindType1, 0xaau, cand->id, accepted ? 1u : 0u});
            if (accepted) {
                out->push_back(cand);
                if (max >= 0 && static_cast<int32_t>(out->size()) >= max) break;
            }
        }
    }
    void FindPropsMatching(SkinPtrVector *, void *, bool, int32_t) override { Unasked("FindPropsMatching"); }
    void FindType2(SkinPtrVector *, uint8_t, uint8_t, uint8_t, uint32_t, const SkinKey *) override
    {
        Unasked("FindType2");
    }
    void FindType2Matching(SkinPtrVector *, void *, bool, int32_t) override { Unasked("FindType2Matching"); }
    bool HasType2(const SkinKey *) override { Unasked("HasType2"); }
    void FindType3(SkinPtrVector *, uint8_t, uint8_t, uint8_t, uint32_t, const SkinKey *) override
    {
        Unasked("FindType3");
    }
    void FindType3Matching(SkinPtrVector *, void *, bool, int32_t) override { Unasked("FindType3Matching"); }
    bool HasType3(const SkinKey *) override { Unasked("HasType3"); }
    void FindOverlayProps(SkinPtrVector *, uint8_t, uint8_t, uint8_t, const SkinKey *, const SkinKey *, const SkinKey *,
                          uint16_t) override
    {
        Unasked("FindOverlayProps");
    }
    void FindOverlayPropsMatching(SkinPtrVector *, void *, bool, int32_t) override
    {
        Unasked("FindOverlayPropsMatching");
    }
    void FindType5(SkinPtrVector *, uint8_t, uint8_t, uint8_t, const SkinKey *, const SkinKey *, const SkinKey *,
                   uint16_t, uint16_t) override
    {
        Unasked("FindType5");
    }
    void FindType5Any(SkinPtrVector *, uint8_t, uint8_t, uint8_t, const SkinKey *, const SkinKey *, const SkinKey *,
                      uint16_t) override
    {
        Unasked("FindType5Any");
    }
    void FindType5Matching(SkinPtrVector *, void *, bool, int32_t) override { Unasked("FindType5Matching"); }
    void FindType4(SkinPtrVector *, uint8_t, uint8_t, uint8_t, const SkinKey *, const SkinKey *, const SkinKey *,
                   uint16_t, uint16_t) override
    {
        Unasked("FindType4");
    }
    void FindType4Matching(SkinPtrVector *, void *, bool, int32_t) override { Unasked("FindType4Matching"); }
    void FindType6(SkinPtrVector *, uint8_t, uint8_t, uint8_t, uint16_t) override { Unasked("FindType6"); }
    void FindType6Matching(SkinPtrVector *, void *, bool, int32_t) override { Unasked("FindType6Matching"); }
    void FindType7(SkinPtrVector *, uint8_t, uint8_t, uint8_t, uint16_t, const SkinKey *) override
    {
        Unasked("FindType7");
    }
    void FindType7Matching(SkinPtrVector *, void *, bool, int32_t) override { Unasked("FindType7Matching"); }
    void FindType8(SkinPtrVector *, uint8_t, uint8_t, uint8_t, uint16_t, const SkinKey *) override
    {
        Unasked("FindType8");
    }
    void FindType8Matching(SkinPtrVector *, void *, bool, int32_t) override { Unasked("FindType8Matching"); }
    void FindType9(SkinPtrVector *, uint8_t, uint8_t, uint8_t, uint16_t, const SkinKey *) override
    {
        Unasked("FindType9");
    }
    void FindType9Matching(SkinPtrVector *, void *, bool, int32_t) override { Unasked("FindType9Matching"); }
    void FindType10(SkinPtrVector *, uint8_t, uint8_t, uint8_t, uint16_t, const SkinKey *) override
    {
        Unasked("FindType10");
    }
    void FindType10Matching(SkinPtrVector *, void *, bool, int32_t) override { Unasked("FindType10Matching"); }
    bool ApplyEntry(const SkinKey *key, uint32_t iid, void **out) override
    {
        Log({kEvCatalogApplyEntry, iid});
        LogKey(key);
        for (FakeSkinPart *part : applyParts) {
            if (key && !gscflags::ResourceKeysDiffer(&part->props.resourceKey, key)) {
                ++part->refs;
                if (out) *out = part;
                return true;
            }
        }
        if (writeOutOnApplyMiss && !applyParts.empty() && out) {
            ++applyParts[0]->refs;
            *out = applyParts[0];
        }
        return applyReturnOnMiss;
    }
    bool PickRandomType1(SkinKey *, void *) override { Unasked("PickRandomType1"); }
    bool PickRandomProps(SkinKey *, void *) override { Unasked("PickRandomProps"); }
    bool AddSource(void *, bool) override { Unasked("AddSource"); }
    bool RemoveSource(void *) override { Unasked("RemoveSource"); }
    bool HasSource(void *) override { Unasked("HasSource"); }
    void GetSourceNames(ContentServiceStrings *) override { Unasked("GetSourceNames"); }
    bool GetCurrentSourceName(cIGZString *) override { Unasked("GetCurrentSourceName"); }
    bool SelectSource(const char *) override { Unasked("SelectSource"); }
    bool IsSourceOpen(const char *) override { Unasked("IsSourceOpen"); }
    void ClearCurrentSource() override { Unasked("ClearCurrentSource"); }
};

class FakeBodyPartSystem : public nTSCASCore::cITSCASBodyPartSystem {
public:
    [[noreturn]] void Unasked(const char *slot) const
    {
        std::fprintf(stderr, "FakeBodyPartSystem unexpected %s\n", slot);
        std::abort();
    }
    bool QueryInterface(uint32_t, void **) override { Unasked("QI"); }
    uint32_t AddRef() override { Unasked("AddRef"); }
    uint32_t Release() override { Unasked("Release"); }
    void ClearData(uint32_t flags) override { Log({kEvBodyClearData, flags}); }
    void LoadFaceData() override { Unasked("LoadFaceData"); }
    void ImportPartData(void *, const char *) override { Unasked("ImportPartData"); }
    void EraseAgeName(const char *) override { Unasked("EraseAgeName"); }
    bool HasAgeName(const char *) override { Unasked("HasAgeName"); }
    bool HasActiveMorph(const char *) override { Unasked("HasActiveMorph"); }
    void ResetState() override { Unasked("ResetState"); }
    void ClearRegionMasks() override { Unasked("ClearRegionMasks"); }
    const char *GetText() override { Unasked("GetText"); }
    void SaveSnapshot(int32_t id) override { Log({kEvBodySaveSnap, static_cast<uint32_t>(id)}); }
    bool RestoreSnapshot(int32_t) override { Unasked("RestoreSnapshot"); }
    void PopEntry(uint32_t) override { Unasked("PopEntry"); }
    void RedoEntry() override { Unasked("RedoEntry"); }
    void ClearStacks() override { Unasked("ClearStacks"); }
    bool ClearPartWeight(int32_t, int32_t) override { Unasked("ClearPartWeight"); }
    int32_t StackCount() override { Unasked("StackCount"); }
    int32_t RedoStackCount() override { Unasked("RedoStackCount"); }
    void RefreshPart(uint32_t, uint32_t, uint32_t) override { Unasked("RefreshPart"); }
    void VisitIds(uint32_t, uint32_t) override { Unasked("VisitIds"); }
    void ApplyAll(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) override { Unasked("ApplyAll"); }
    void ApplyAllPasses(uint32_t, uint32_t, uint32_t, uint32_t) override { Unasked("ApplyAllPasses"); }
    void ApplyPart(uint32_t, uint32_t, uint32_t, uint8_t, uint8_t, uint8_t, uint8_t, uint8_t, uint8_t,
                   uint8_t) override
    {
        Unasked("ApplyPart");
    }
    bool RebuildPartMaterials(uint32_t, uint32_t, uint32_t, uint8_t) override { Unasked("RebuildPartMaterials"); }
    const char *CreateSkinMaterial(const char *, cIGZUnknown *, const char *, uint32_t, uint8_t) override
    {
        Unasked("CreateSkinMaterial");
    }
    const char *CreateHairMaterial(const char *, cIGZUnknown *, const char *, uint32_t, uint32_t, uint32_t, uint32_t,
                                   uint8_t) override
    {
        Unasked("CreateHairMaterial");
    }
    void ApplyOutfitProperties(const char *, uint8_t) override { Unasked("ApplyOutfitProperties"); }
    void CopyFrom(void *, uint8_t, uint8_t, uint8_t, uint8_t, uint8_t, uint8_t) override { Unasked("CopyFrom"); }
    uint8_t ApplyToAllParts(void *) override { Unasked("ApplyToAllParts"); }
    void RefreshGeometry(uint32_t, uint32_t, uint32_t, uint32_t) override { Unasked("RefreshGeometry"); }
    void PushMarker() override { Unasked("PushMarker"); }
    void PushKind5(const void *) override { Unasked("PushKind5"); }
    bool ItemsMatchNewestKind5(const nTSCASCore::BodyPartItemVector *) override { Unasked("ItemsMatchNewestKind5"); }
    void PushKind6(const nTSCASCore::NamedWeight *) override { Unasked("PushKind6"); }
    bool MatchesNewestKind6(const nTSCASCore::NamedWeight *) override { Unasked("MatchesNewestKind6"); }
    void ApplyPartGuid(const uint32_t *, uint8_t, uint8_t) override { Unasked("ApplyPartGuid"); }
    void ApplyGuidText(const char *text, uint32_t a, uint32_t b) override
    {
        Log({kEvBodyApplyGuid, a, b});
        LogText(text);
    }
    void ClearGuidPartWeights(const uint32_t *) override { Unasked("ClearGuidPartWeights"); }
    uint32_t IsGuidApplied(uint32_t, uint32_t, const char *) override { Unasked("IsGuidApplied"); }
    void ApplyModifierTexts(const nTSCASCore::NameVector *) override { Unasked("ApplyModifierTexts"); }
    void ExportModifierTexts(nTSCASCore::NameVector *) override { Unasked("ExportModifierTexts"); }
    void ApplyNamesValue0B(const nTSCASCore::NameVector *) override { Unasked("ApplyNamesValue0B"); }
    void CollectNamesValue0B(nTSCASCore::NameVector *) override { Unasked("CollectNamesValue0B"); }
    void ApplyNamesValue5(const nTSCASCore::NameVector *) override { Unasked("ApplyNamesValue5"); }
    void CollectNamesValue5(nTSCASCore::NameVector *) override { Unasked("CollectNamesValue5"); }
    void PushKind0(const char *) override { Unasked("PushKind0"); }
    void AddMorph(const char *, float, uint8_t) override { Unasked("AddMorph"); }
    void AddNamedWeight(const char *, float) override { Unasked("AddNamedWeight"); }
    float SumNamedWeights(const char *, uint32_t) override { Unasked("SumNamedWeights"); }
    float TopMorphWeight(const char *) override { Unasked("TopMorphWeight"); }
    void *GetPart(uint32_t, uint32_t, uint32_t) override { Unasked("GetPart"); }
    void CollectLinkedParts(uint32_t, uint32_t, uint32_t, ::ServiceRefVector *, nTSCASCore::IdVector *,
                            nTSCASCore::GuidVector *) override
    {
        Unasked("CollectLinkedParts");
    }
    void StoreBlockB8(const void *) override { Unasked("StoreBlockB8"); }
    const void *GetBlockB8() override { Unasked("GetBlockB8"); }
    void StoreBlockD8(const void *) override { Unasked("StoreBlockD8"); }
    const void *GetBlockD8() override { Unasked("GetBlockD8"); }
    void StoreKey(uint32_t, const void *) override { Unasked("StoreKey"); }
    const void *GetKey(uint32_t) override { Unasked("GetKey"); }
    void StoreDword108(uint32_t) override { Unasked("StoreDword108"); }
    uint32_t GetDword108() override { Unasked("GetDword108"); }
    void StoreByte10C(uint8_t) override { Unasked("StoreByte10C"); }
    void CheckRegionPairs(void *, void *, const nTSCASCore::ServiceStringVector *,
                          nTSCASCore::ServiceStringVector *) override
    {
        Unasked("CheckRegionPairs");
    }
    void SetOffsetLimits(uint32_t, uint32_t, const char *, const char *, float, float) override { Unasked("SetOffsetLimits"); }
    void GetOffsetLimits(uint32_t, uint32_t, const char *, const char *, float *, float *) override { Unasked("GetOffsetLimits"); }
    void CollectRecordTexts(nTSCASCore::ServiceStringVector *) override { Unasked("CollectRecordTexts"); }
    void StoreByte129(uint8_t) override { Unasked("StoreByte129"); }
    void SetByte120(uint8_t) override { Unasked("SetByte120"); }
    uint8_t GetByte120() override { Unasked("GetByte120"); }
    uint32_t ByteGate120(int32_t) override { Unasked("ByteGate120"); }
    void SetAge(uint32_t) override { Unasked("SetAge"); }
    uint32_t AgeMask() override { Unasked("AgeMask"); }
    nTSCASCore::IdVector *GetIds() override { Unasked("GetIds"); }
    void StoreBlockC8(const void *) override { Unasked("StoreBlockC8"); }
    const void *GetBlockC8() override { Unasked("GetBlockC8"); }
    void ExportPointDeltas(void *, void *) override { Unasked("ExportPointDeltas"); }
    void ExportPointPositions(void *, void *) override { Unasked("ExportPointPositions"); }
    void ExportPositionsByUv(void *, void *, uint32_t) override { Unasked("ExportPositionsByUv"); }
    void Unused79(uint32_t, uint32_t, uint32_t, uint32_t) override { Unasked("Unused79"); }
    bool AverageWeightedOffset(uint32_t, uint32_t, uint32_t, const char *, float *) override
    {
        Unasked("AverageWeightedOffset");
    }
    uint8_t ApplyToChildren(uint32_t, uint32_t, void *) override { Unasked("ApplyToChildren"); }
    bool ApplyBoneAdjusts(uint32_t, uint32_t, uint32_t, void *) override { Unasked("ApplyBoneAdjusts"); }
    bool GetNodeTransform(uint32_t, uint32_t, const char *, void *, void *) override { Unasked("GetNodeTransform"); }
    bool ExportFaceObj(const char *, uint32_t, uint32_t) override { Unasked("ExportFaceObj"); }
    void ReportVertexIds(const char *, void *) override { Unasked("ReportVertexIds"); }
    void ReportGroupVertexIds(const char *, uint32_t, void *) override { Unasked("ReportGroupVertexIds"); }
    void ReportRegionMasks(const char *, void *) override { Unasked("ReportRegionMasks"); }
    void ReportBones(void *) override { Unasked("ReportBones"); }
};

class FakeAllocatorService : public cIGZAllocatorService {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 0; }
    void *Allocate(uint32_t size) override { return std::malloc(size ? size : 1); }
    void Free(void *block) override
    {
        Log({kEvAllocFree, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(block))});
    }
    void *Reallocate(void *block, uint32_t size) override { return std::realloc(block, size); }
};

FakeAllocatorService *gStandAllocator = nullptr;
void *__cdecl StandGetAllocatorService()
{
    Log({kEvAllocGetService});
    return gStandAllocator;
}

bool FailEventDiff(difftest::Context &ctx, const char *label, const std::vector<uint32_t> &a,
                   const std::vector<uint32_t> &b)
{
    if (a == b) return true;
    size_t i = 0;
    const size_t m = a.size() < b.size() ? a.size() : b.size();
    while (i < m && a[i] == b[i]) ++i;
    ctx.Fail("%s: event log mismatch at [%zu] (orig size %zu, ours size %zu, orig=0x%x, ours=0x%x)", label, i,
             a.size(), b.size(), i < a.size() ? a[i] : 0u, i < b.size() ? b[i] : 0u);
    return false;
}

} // namespace

// ============================================================================================================
// 1. Small helpers: 0x57c290, 0x57c2f0, 0x57cc80, 0x500450, 0x5a9ab0
// ============================================================================================================

DIFF_TEST(GscObjectFlags_Helpers, 0x57c290)
{
    using CtorVbFn = RZAutoRef *(__thiscall *)(RZAutoRef *, void *);
    using CtorRefFn = RZAutoRef *(__thiscall *)(RZAutoRef *, void *);
    using GetFn = void *(__thiscall *)(const RZAutoRef *);
    using DiffFn = uint8_t(__thiscall *)(const SkinKey *, const SkinKey *);
    using DeallocFn = void(__thiscall *)(void *, void *, uint32_t);

    auto origCtorVb = ctx.Original<CtorVbFn>(0x57c290);
    auto origCtorRef = ctx.Original<CtorRefFn>(0x57c2f0);
    auto origGet = ctx.Original<GetFn>(0x57cc80);
    auto origDiff = ctx.Original<DiffFn>(0x500450);
    auto origDealloc = ctx.Original<DeallocFn>(0x5a9ab0);

    // 0x57c290: ConstructVirtualBase (null & non-null virtual base object)
    for (int nonNull = 0; nonNull < 2; ++nonNull) {
        FakePersonModelComponent compA;
        FakePersonModelComponent compB;
        RZAutoRef refA{reinterpret_cast<void *>(0xdeadbeefu)};
        RZAutoRef refB{reinterpret_cast<void *>(0xdeadbeefu)};

        gEvents.clear();
        RZAutoRef *rA = origCtorVb(&refA, nonNull ? static_cast<void *>(&compA) : nullptr);
        auto evA = gEvents;

        gEvents.clear();
        RZAutoRef *rB = gscflags::GscObjectFlagsAdapters::ConstructVirtualBaseRef(
            &refB, nullptr, nonNull ? static_cast<void *>(&compB) : nullptr);
        auto evB = gEvents;

        if (rA != &refA || rB != &refB) {
            ctx.Fail("0x57c290 return mismatch");
            return;
        }
        if ((refA.mObject != nullptr) != (refB.mObject != nullptr) || compA.refs != compB.refs) {
            ctx.Fail("0x57c290 state mismatch (nonNull=%d)", nonNull);
            return;
        }
        if (!FailEventDiff(ctx, "0x57c290", evA, evB)) return;
    }

    // 0x57c2f0: RefHolder_Construct (null & non-null cIGZUnknown)
    for (int nonNull = 0; nonNull < 2; ++nonNull) {
        FakeUnknown uA;
        FakeUnknown uB;
        uA.id = uB.id = 9;
        RZAutoRef refA{reinterpret_cast<void *>(0x12345678u)};
        RZAutoRef refB{reinterpret_cast<void *>(0x12345678u)};

        gEvents.clear();
        RZAutoRef *rA = origCtorRef(&refA, nonNull ? static_cast<void *>(&uA) : nullptr);
        auto evA = gEvents;

        gEvents.clear();
        RZAutoRef *rB = gscflags::GscObjectFlagsAdapters::ConstructRefHolder(
            &refB, nullptr, nonNull ? static_cast<void *>(&uB) : nullptr);
        auto evB = gEvents;

        if (rA != &refA || rB != &refB || (refA.mObject != nullptr) != (refB.mObject != nullptr) || uA.refs != uB.refs) {
            ctx.Fail("0x57c2f0 state mismatch");
            return;
        }
        if (!FailEventDiff(ctx, "0x57c2f0", evA, evB)) return;
    }

    // 0x57cc80: HolderGet
    for (uintptr_t ptrVal : {uintptr_t(0), uintptr_t(0x13572468u), uintptr_t(0xabcdef01u)}) {
        RZAutoRef ref{reinterpret_cast<void *>(ptrVal)};
        void *rA = origGet(&ref);
        void *rB = gscflags::GscObjectFlagsAdapters::HolderGet(&ref, nullptr);
        if (rA != rB) {
            ctx.Fail("0x57cc80 mismatch for 0x%x", static_cast<uint32_t>(ptrVal));
            return;
        }
    }

    // 0x500450: ResourceKeysDiffer (equal and differing in each of the 4 words)
    const SkinKey base{0x11223344u, 0x55667788u, 0x99aabbccu, 0xddeeff00u};
    for (int diffWord = -1; diffWord < 4; ++diffWord) {
        SkinKey other = base;
        if (diffWord == 0) other.type ^= 1u;
        if (diffWord == 1) other.group ^= 0x80000000u;
        if (diffWord == 2) other.instance ^= 0x100u;
        if (diffWord == 3) other.resource ^= 0x40u;
        const uint8_t rA = origDiff(&base, &other);
        const uint8_t rB = gscflags::GscObjectFlagsAdapters::ResourceKeysDiffer(&base, nullptr, &other) ? 1u : 0u;
        if (rA != rB) {
            ctx.Fail("0x500450 mismatch diffWord=%d orig=%u ours=%u", diffWord, rA, rB);
            return;
        }
    }

    // 0x5a9ab0: DeallocateViaAllocatorService (cold cache init + warm cache reuse)
    {
        FakeAllocatorService fakeAlloc;
        gStandAllocator = &fakeAlloc;
        shape::StandIn getAllocPatch{0x1be693, &GetAllocatorService, &StandGetAllocatorService};

        void *const savedService = HelpersCachedAllocatorService();
        const int savedGuard = HelpersCachedAllocatorServiceGuard();

        auto runSeq = [&](bool original) {
            HelpersCachedAllocatorService() = nullptr;
            HelpersCachedAllocatorServiceGuard() = 0;
            gEvents.clear();
            int dummyAllocObj = 0;
            void *const blk1 = reinterpret_cast<void *>(0x44441000u);
            void *const blk2 = reinterpret_cast<void *>(0x44442000u);
            if (original) {
                origDealloc(&dummyAllocObj, blk1, 4u);
                origDealloc(&dummyAllocObj, blk2, 16u);
            } else {
                gscflags::GscObjectFlagsAdapters::DeallocateViaAllocatorService(&dummyAllocObj, nullptr, blk1, 4u);
                gscflags::GscObjectFlagsAdapters::DeallocateViaAllocatorService(&dummyAllocObj, nullptr, blk2, 16u);
            }
            return gEvents;
        };

        auto evA = runSeq(true);
        auto evB = runSeq(false);

        HelpersCachedAllocatorService() = savedService;
        HelpersCachedAllocatorServiceGuard() = savedGuard;
        gStandAllocator = nullptr;

        if (!FailEventDiff(ctx, "0x5a9ab0", evA, evB)) return;
    }
}

// ============================================================================================================
// 2. LoadSimOutfit (0x54ac80)
// ============================================================================================================

DIFF_TEST(GscObjectFlags_LoadSimOutfit, 0x54ac80)
{
    using LoadFn = uint8_t(__cdecl *)(gscflags::cIPersonOverlayView *, void **);
    auto origLoad = ctx.Original<LoadFn>(0x54ac80);

    MonsterGlobalsGuard guard(ctx);

    FakePersistSystem persist;
    ts2_rva_10faf6c = &persist;

    struct Case {
        bool nullPerson;
        bool nullInfo;
        bool nullFileRef;
        uint32_t group;
        uint8_t persistRet;
    };
    const Case cases[] = {
        {true, false, false, 0, 1},
        {false, true, false, 0, 1},
        {false, false, true, 0, 1},
        {false, false, false, 0x11223344u, 0},
        {false, false, false, 0xaabbccddu, 1},
    };

    for (size_t ci = 0; ci < sizeof(cases) / sizeof(cases[0]); ++ci) {
        const Case &tc = cases[ci];
        FakeFileRef fileRef;
        fileRef.group = tc.group;
        FakeObjectInfo info;
        info.fileRef = tc.nullFileRef ? nullptr : &fileRef;
        FakeSimObject simObj;
        simObj.info = tc.nullInfo ? nullptr : &info;
        FakePerson person;
        person.simObject = &simObj;

        int sentinelOutfit = 0;
        persist.outfitResult = &sentinelOutfit;
        persist.getResReturn = tc.persistRet;

        void *outA = reinterpret_cast<void *>(0x55555555u);
        void *outB = reinterpret_cast<void *>(0x55555555u);

        gEvents.clear();
        const uint8_t rA = origLoad(tc.nullPerson ? nullptr : &person, &outA);
        auto evA = gEvents;

        gEvents.clear();
        const uint8_t rB = gscflags::LoadSimOutfit(tc.nullPerson ? nullptr : &person, &outB) ? 1u : 0u;
        auto evB = gEvents;

        if ((rA != 0) != (rB != 0) || outA != outB) {
            ctx.Fail("0x54ac80 case %zu mismatch: rA=%u rB=%u outA=%p outB=%p", ci, rA, rB, outA, outB);
            return;
        }
        if (!FailEventDiff(ctx, "0x54ac80", evA, evB)) return;
    }
}

// ============================================================================================================
// 3. Standalone-shape filter classes:
//    - cMonsterNakedOverlayKeyFilter (0x57c770, 0x57e960, 0x57ce80)
//    - cMonsterSkinFilter (0x57c800, 0x57d700)
//    - cWerewolfHairFilter (0x57c8f0, 0x57d7b0)
// ============================================================================================================

DIFF_TEST(GscObjectFlags_Filters, 0x57c770)
{
    using OverlayCtorFn = void *(__thiscall *)(void *, uint32_t);
    using SkinCtorFn = void *(__thiscall *)(void *, uint32_t, gscflags::cISimOutfitMasksView *, uint32_t);
    using HairCtorFn = void *(__thiscall *)(void *, gscflags::cISimOutfitMasksView *);

    auto origOverlayCtor = ctx.Original<OverlayCtorFn>(0x57c770);
    auto origSkinCtor = ctx.Original<SkinCtorFn>(0x57c800);
    auto origHairCtor = ctx.Original<HairCtorFn>(0x57c8f0);

    MonsterGlobalsGuard guard(ctx);

    FakeSkinCatalog catalog;
    ts2_rva_10faf74 = &catalog;

    // ---- A. cMonsterNakedOverlayKeyFilter (0x57c770, 0x57e960, 0x57ce80) ----
    for (uint32_t rawMask : {0x00000004u, 0xabcd0004u, 0x00000040u, 0xbeef0040u, 0x00000000u, 0x00000044u}) {
        alignas(8) uint8_t bufA[sizeof(gscflags::cMonsterNakedOverlayKeyFilter)];
        alignas(8) uint8_t bufB[sizeof(gscflags::cMonsterNakedOverlayKeyFilter)];
        std::memset(bufA, 0xaa, sizeof(bufA));
        std::memset(bufB, 0xaa, sizeof(bufB));

        void *retA = origOverlayCtor(bufA, rawMask);
        auto *objB = ::new (bufB) gscflags::cMonsterNakedOverlayKeyFilter(static_cast<uint16_t>(rawMask));
        if (retA != bufA || static_cast<void *>(objB) != bufB) {
            ctx.Fail("0x57c770 return mismatch");
            return;
        }
        const size_t diff = vtpair::FirstDiffBytes(bufA, bufB, sizeof(bufA));
        if (diff != sizeof(bufA)) {
            ctx.Fail("0x57c770 byte diff at +0x%zx for mask=0x%x", diff, rawMask);
            return;
        }

        // Slots 0..2: QueryInterface, AddRef (to 3), Release (down to 1)
        auto *fA = reinterpret_cast<cIGZPersistResourceKeyFilter *>(bufA);
        auto *fB = static_cast<cIGZPersistResourceKeyFilter *>(objB);
        for (uint32_t iid : {1u, cGZPersistResourceKeyFilter::kIid, 0x99999999u}) {
            void *qA = reinterpret_cast<void *>(0x1111u);
            void *qB = reinterpret_cast<void *>(0x1111u);
            const bool bA = fA->QueryInterface(iid, &qA);
            const bool bB = fB->QueryInterface(iid, &qB);
            if (bA != bB || (qA == bufA) != (qB == bufB)) {
                ctx.Fail("cMonsterNakedOverlayKeyFilter QI mismatch iid=0x%x", iid);
                return;
            }
        }
        if (fA->AddRef() != fB->AddRef() || fA->Release() != fB->Release()) {
            ctx.Fail("cMonsterNakedOverlayKeyFilter AddRef/Release mismatch");
            return;
        }

        // Slot 3: IsKeyIncluded (0x57e960)
        FakeSkinPart pVamp, pWolf, pDiff[4];
        pVamp.id = 1;
        pVamp.props.resourceKey = {1, 2, 3, 4};
        pVamp.familyKey = gscflags::kVampireSkinFamilyGuid;
        pWolf.id = 2;
        pWolf.props.resourceKey = {5, 6, 7, 8};
        pWolf.familyKey = gscflags::kWerewolfSkinFamilyGuid;
        catalog.applyParts = {&pVamp, &pWolf};
        for (int w = 0; w < 4; ++w) {
            pDiff[w].id = 10 + w;
            pDiff[w].props.resourceKey = {100u + w, 2, 3, 4};
            pDiff[w].familyKey = (static_cast<uint16_t>(rawMask) == 4)
                                     ? gscflags::kVampireSkinFamilyGuid
                                     : (static_cast<uint16_t>(rawMask) == 0x40 ? gscflags::kWerewolfSkinFamilyGuid
                                                                               : SkinKey{});
            if (w == 0) pDiff[w].familyKey.type ^= 1u;
            if (w == 1) pDiff[w].familyKey.group ^= 1u;
            if (w == 2) pDiff[w].familyKey.instance ^= 1u;
            if (w == 3) pDiff[w].familyKey.resource ^= 1u;
            catalog.applyParts.push_back(&pDiff[w]);
        }

        const SkinKey missKey{99, 99, 99, 99};
        const SkinKey *probeKeys[] = {&pVamp.props.resourceKey,   &pWolf.props.resourceKey,
                                      &pDiff[0].props.resourceKey, &pDiff[1].props.resourceKey,
                                      &pDiff[2].props.resourceKey, &pDiff[3].props.resourceKey,
                                      &missKey};
        for (bool writeOnMiss : {false, true}) {
            catalog.writeOutOnApplyMiss = writeOnMiss;
            for (const SkinKey *pk : probeKeys) {
                const int32_t refsBefore = pVamp.refs;
                gEvents.clear();
                const bool incA = fA->IsKeyIncluded(&pk->type);
                auto evA = gEvents;

                gEvents.clear();
                const bool incB = fB->IsKeyIncluded(&pk->type);
                auto evB = gEvents;

                if (incA != incB || pVamp.refs != refsBefore) {
                    ctx.Fail("0x57e960 mismatch mask=0x%x writeOnMiss=%d incA=%d incB=%d", rawMask, writeOnMiss, incA,
                             incB);
                    return;
                }
                if (!FailEventDiff(ctx, "0x57e960", evA, evB)) return;
            }
        }
        catalog.writeOutOnApplyMiss = false;

        // Slot 4: Deleting destructor (0x57ce80) with flags = 0 (no free)
        using DelDtorFn = void *(__thiscall *)(void *, uint32_t);
        const auto *const vtA = static_cast<void *const *>(shape::VTableAt(bufA, 0));
        const auto *const vtB = static_cast<void *const *>(shape::VTableAt(bufB, 0));
        void *dA = reinterpret_cast<DelDtorFn>(vtA[4])(bufA, 0u);
        void *dB = reinterpret_cast<DelDtorFn>(vtB[4])(bufB, 0u);
        if (dA != bufA || dB != bufB) {
            ctx.Fail("0x57ce80(0) return mismatch");
            return;
        }
        // After base dtor, primary vtable must be cGZPersistResourceKeyFilter's on both sides.
        if (!vtpair::Same(shape::VTableAt(bufA, 0), shape::VTableAt(bufB, 0))) {
            ctx.Fail("0x57ce80(0) left wrong base vtable");
            return;
        }
    }

    // Slot 4 deleting destructor (0x57ce80) with flags = 1 (sized delete 0x1c) via Release() from refcount 1
    {
        auto *heapA = ::operator new(sizeof(gscflags::cMonsterNakedOverlayKeyFilter));
        auto *heapB = ::operator new(sizeof(gscflags::cMonsterNakedOverlayKeyFilter));
        origOverlayCtor(heapA, 4u);
        auto *objB = ::new (heapB) gscflags::cMonsterNakedOverlayKeyFilter(4u);

        auto *fA = reinterpret_cast<cIGZPersistResourceKeyFilter *>(heapA);
        auto *fB = static_cast<cIGZPersistResourceKeyFilter *>(objB);
        fA->AddRef();
        fB->AddRef();

        // flags = 1 deletes the 0x1c-byte heap block cleanly on both sides
        const uint32_t relA = fA->Release();
        const uint32_t relB = fB->Release();
        if (relA != relB || relA != 0u) {
            ctx.Fail("0x57ce80(1) Release-to-delete mismatch: %u vs %u", relA, relB);
            return;
        }
    }

    // ---- B. cMonsterSkinFilter (0x57c800, 0x57d700) ----
    {
        FakeOutfitData outfit;
        outfit.ages = 0x14u;
        outfit.genders = 0x03u;
        outfit.styles = 0x05u;

        for (uint32_t rawMask : {0x00000004u, 0x99990004u, 0x00000040u, 0x77770040u, 0x00000012u}) {
            alignas(8) uint8_t bufA[sizeof(gscflags::cMonsterSkinFilter)];
            alignas(8) uint8_t bufB[sizeof(gscflags::cMonsterSkinFilter)];
            std::memset(bufA, 0xcc, sizeof(bufA));
            std::memset(bufB, 0xcc, sizeof(bufB));

            gEvents.clear();
            void *retA = origSkinCtor(bufA, rawMask, &outfit, 8u);
            auto evA = gEvents;

            gEvents.clear();
            auto *objB = ::new (bufB) gscflags::cMonsterSkinFilter(static_cast<uint16_t>(rawMask), &outfit, 8u);
            auto evB = gEvents;

            if (retA != bufA || static_cast<void *>(objB) != bufB) {
                ctx.Fail("0x57c800 return mismatch");
                return;
            }
            if (!FailEventDiff(ctx, "0x57c800", evA, evB)) return;
            // Compare bytes 0..0x24 (bytes 0x25..0x27 are unwritten tail padding after bool mFound).
            const size_t diff = vtpair::FirstDiffBytes(bufA, bufB, 0x25);
            if (diff != 0x25) {
                ctx.Fail("0x57c800 byte diff at +0x%zx for mask=0x%x", diff, rawMask);
                return;
            }

            auto *fA = reinterpret_cast<nTSCASCore::cITSSkinFilter *>(bufA);
            auto *fB = static_cast<nTSCASCore::cITSSkinFilter *>(objB);
            void *qiOut = nullptr;
            if (fA->QueryInterface(1u, &qiOut) != fB->QueryInterface(1u, &qiOut) || fA->AddRef() != fB->AddRef() ||
                fA->Release() != fB->Release() || fA->GetCategoryMask() != fB->GetCategoryMask()) {
                ctx.Fail("cMonsterSkinFilter slots 0/1/2/4 mismatch");
                return;
            }

            // Exercise every branch of Accept (0x57d700)
            const SkinKey targetFamily = (static_cast<uint16_t>(rawMask) == 4)
                                             ? gscflags::kVampireSkinFamilyGuid
                                             : (static_cast<uint16_t>(rawMask) == 0x40
                                                    ? gscflags::kWerewolfSkinFamilyGuid
                                                    : SkinKey{});

            auto makePart = [&](uint32_t id, uint32_t a, uint32_t g, uint32_t s, uint32_t c, uint16_t p, SkinKey fk) {
                FakeSkinPart part;
                part.id = id;
                part.props.id = id;
                part.props.ages = a;
                part.props.genders = g;
                part.props.styles = s;
                part.props.categories = c;
                part.parts = p;
                part.familyKey = fk;
                return part;
            };

            SkinKey badFamily = targetFamily;
            badFamily.resource ^= 1u;

            std::vector<FakeSkinPart> parts;
            parts.push_back(makePart(1, 0x02u, 0x01u, 0x01u, 0x08u, 0x800u, targetFamily)); // ages miss
            parts.push_back(makePart(2, 0x04u, 0x08u, 0x01u, 0x08u, 0x800u, targetFamily)); // genders miss
            parts.push_back(makePart(3, 0x04u, 0x01u, 0x02u, 0x08u, 0x800u, targetFamily)); // styles miss
            parts.push_back(makePart(4, 0x04u, 0x01u, 0x01u, 0x04u, 0x800u, targetFamily)); // categories miss (nonzero)
            parts.push_back(makePart(5, 0x04u, 0x01u, 0x01u, 0x00u, 0x400u, targetFamily)); // parts miss (nonzero, no 0x800)
            parts.push_back(makePart(6, 0x04u, 0x01u, 0x01u, 0x00u, 0x000u, badFamily));    // family miss (cat=0, parts=0 pass)
            parts.push_back(makePart(7, 0x10u, 0x02u, 0x04u, 0x08u, 0x1800u, targetFamily)); // MATCH -> sets mFound=1
            parts.push_back(makePart(8, 0x10u, 0x02u, 0x04u, 0x08u, 0x800u, targetFamily));  // rejected: mFound already 1

            // Null part first
            if (fA->Accept(nullptr) != fB->Accept(nullptr)) {
                ctx.Fail("0x57d700 null mismatch");
                return;
            }
            for (FakeSkinPart &p : parts) {
                gEvents.clear();
                const bool aA = fA->Accept(&p);
                auto lA = gEvents;
                gEvents.clear();
                const bool aB = fB->Accept(&p);
                auto lB = gEvents;
                if (aA != aB) {
                    ctx.Fail("0x57d700 accept mismatch part=%u mask=0x%x", p.id, rawMask);
                    return;
                }
                if (!FailEventDiff(ctx, "0x57d700", lA, lB)) return;
            }
            if (vtpair::FirstDiffBytes(bufA, bufB, 0x25) != 0x25) {
                ctx.Fail("0x57d700 post-Accept state mismatch");
                return;
            }
        }
    }

    // ---- C. cWerewolfHairFilter (0x57c8f0, 0x57d7b0) ----
    {
        FakeOutfitData outfit;
        outfit.ages = 0x20u;
        outfit.genders = 0x02u;
        outfit.styles = 0x01u;

        alignas(8) uint8_t bufA[sizeof(gscflags::cWerewolfHairFilter)];
        alignas(8) uint8_t bufB[sizeof(gscflags::cWerewolfHairFilter)];
        std::memset(bufA, 0xdd, sizeof(bufA));
        std::memset(bufB, 0xdd, sizeof(bufB));

        gEvents.clear();
        void *retA = origHairCtor(bufA, &outfit);
        auto evA = gEvents;
        gEvents.clear();
        auto *objB = ::new (bufB) gscflags::cWerewolfHairFilter(&outfit);
        auto evB = gEvents;

        if (retA != bufA || static_cast<void *>(objB) != bufB) {
            ctx.Fail("0x57c8f0 return mismatch");
            return;
        }
        if (!FailEventDiff(ctx, "0x57c8f0", evA, evB)) return;
        // Bytes 0..0x14 (0x15..0x17 are unwritten tail padding after bool mFound).
        if (vtpair::FirstDiffBytes(bufA, bufB, 0x15) != 0x15) {
            ctx.Fail("0x57c8f0 layout mismatch");
            return;
        }

        auto *fA = reinterpret_cast<nTSCASCore::cITSSkinFilter *>(bufA);
        auto *fB = static_cast<nTSCASCore::cITSSkinFilter *>(objB);
        void *qiOut = nullptr;
        if (fA->QueryInterface(1u, &qiOut) != fB->QueryInterface(1u, &qiOut) || fA->AddRef() != fB->AddRef() ||
            fA->Release() != fB->Release() || fA->GetCategoryMask() != fB->GetCategoryMask() ||
            fB->GetCategoryMask() != 1u) {
            ctx.Fail("cWerewolfHairFilter slots 0/1/2/4 mismatch");
            return;
        }

        auto makeHairPart = [&](uint32_t id, uint32_t a, uint32_t g, uint32_t s, uint32_t c, SkinKey fk) {
            FakeSkinPart part;
            part.id = id;
            part.props.id = id;
            part.props.ages = a;
            part.props.genders = g;
            part.props.styles = s;
            part.props.categories = c;
            part.parts = 0x123u; // NOT checked by werewolf hair filter
            part.familyKey = fk;
            return part;
        };

        SkinKey badHair = gscflags::kWerewolfHairFamilyGuid;
        badHair.type ^= 1u;

        std::vector<FakeSkinPart> parts;
        parts.push_back(makeHairPart(1, 0x01u, 0x02u, 0x01u, 0x01u, gscflags::kWerewolfHairFamilyGuid)); // ages miss
        parts.push_back(makeHairPart(2, 0x20u, 0x01u, 0x01u, 0x01u, gscflags::kWerewolfHairFamilyGuid)); // genders miss
        parts.push_back(makeHairPart(3, 0x20u, 0x02u, 0x08u, 0x01u, gscflags::kWerewolfHairFamilyGuid)); // styles miss
        parts.push_back(makeHairPart(4, 0x20u, 0x02u, 0x01u, 0x02u, gscflags::kWerewolfHairFamilyGuid)); // cat miss (want bit 0)
        parts.push_back(makeHairPart(5, 0x20u, 0x02u, 0x01u, 0x00u, badHair));                            // family miss (cat=0 passes)
        parts.push_back(makeHairPart(6, 0x20u, 0x02u, 0x01u, 0x03u, gscflags::kWerewolfHairFamilyGuid)); // MATCH
        parts.push_back(makeHairPart(7, 0x20u, 0x02u, 0x01u, 0x01u, gscflags::kWerewolfHairFamilyGuid)); // rejected: mFound=1

        if (fA->Accept(nullptr) != fB->Accept(nullptr)) {
            ctx.Fail("0x57d7b0 null mismatch");
            return;
        }
        for (FakeSkinPart &p : parts) {
            gEvents.clear();
            const bool aA = fA->Accept(&p);
            auto lA = gEvents;
            gEvents.clear();
            const bool aB = fB->Accept(&p);
            auto lB = gEvents;
            if (aA != aB) {
                ctx.Fail("0x57d7b0 accept mismatch part=%u", p.id);
                return;
            }
            if (!FailEventDiff(ctx, "0x57d7b0", lA, lB)) return;
        }
        if (vtpair::FirstDiffBytes(bufA, bufB, 0x15) != 0x15) {
            ctx.Fail("0x57d7b0 post-Accept state mismatch");
            return;
        }
    }
}

// ============================================================================================================
// 4. Full end-to-end differential test of ObjectFlags (0x57d860)
// ============================================================================================================

DIFF_TEST(GscObjectFlags_ObjectFlags, 0x57d860)
{
    using ObjFlagsFn = uint32_t(__thiscall *)(ifaces::cTSObject *, uint32_t);
    auto origObjFlags = ctx.Original<ObjFlagsFn>(0x57d860);

    svcfx::AllocatorScope allocScope;
    MonsterGlobalsGuard guard(ctx);

    struct WorldConfig {
        bool hasPerson = true;
        int16_t arg0 = 1;
        uint32_t rawMask = 4u;
        uint16_t initialFlags = 0u;
        bool isPersonObject = true;
        bool hasOutfit = true;
        uint8_t isMale = 0u;
        bool hasOverlayMatch = true;
        bool hasHairMatch = true;
        bool runJobOk = true;
        bool hasModelComp = true;
        uint16_t outfitKind = 3u;
        uint16_t sourceLow = 0x1234u;
        uint16_t sourceHigh = 0x5678u;
        uint32_t group = 0x77001122u;
        uint32_t dataId1 = 0x1001u;
        uint32_t dataId2 = 0x2002u;
    };

    std::vector<WorldConfig> configs;
    // Deterministic edge-case matrix covering every branch
    {
        WorldConfig c;
        c.hasPerson = false;
        configs.push_back(c); // throws 0x1c
    }
    {
        WorldConfig c;
        c.arg0 = 1;
        c.rawMask = 4u;
        c.initialFlags = 4u;
        configs.push_back(c); // enable already set -> no-op returns 1
    }
    {
        WorldConfig c;
        c.arg0 = 0;
        c.rawMask = 0x40u;
        c.initialFlags = 0x04u;
        configs.push_back(c); // disable already clear -> no-op returns 1
    }
    {
        WorldConfig c;
        c.arg0 = 1;
        c.rawMask = 0x44u;
        c.initialFlags = 0x04u; // partially set -> must NOT short-circuit
        configs.push_back(c);
    }
    {
        WorldConfig c;
        c.isPersonObject = false;
        configs.push_back(c); // non-person -> returns 1 without SetPersonData
    }
    {
        WorldConfig c;
        c.hasOutfit = false;
        configs.push_back(c); // LoadSimOutfit fails -> returns 0 after SetPersonData
    }
    {
        WorldConfig c;
        c.arg0 = 1;
        c.rawMask = 0xabcd0004u; // Vampire enable with junk high word
        c.initialFlags = 0x0040u;
        configs.push_back(c);
    }
    {
        WorldConfig c;
        c.arg0 = 0;
        c.rawMask = 0xbeef0004u; // Vampire disable with junk high word
        c.initialFlags = 0x0044u;
        configs.push_back(c);
    }
    {
        WorldConfig c;
        c.arg0 = -1;
        c.rawMask = 0x0040u; // Werewolf enable, male, hair match + overlay match
        c.isMale = 1u;
        c.sourceLow = 0u;
        c.sourceHigh = 0u; // packed == 0 -> hasPacked == 0
        c.outfitKind = static_cast<uint16_t>(-5);
        configs.push_back(c);
    }
    {
        WorldConfig c;
        c.arg0 = 1;
        c.rawMask = 0x0040u; // Werewolf enable, male, NO overlay match, NO hair match
        c.isMale = 1u;
        c.hasOverlayMatch = false;
        c.hasHairMatch = false;
        configs.push_back(c);
    }
    {
        WorldConfig c;
        c.arg0 = 1;
        c.rawMask = 0x0040u; // Werewolf enable, female (skips hair)
        c.isMale = 0u;
        configs.push_back(c);
    }
    {
        WorldConfig c;
        c.arg0 = 0;
        c.rawMask = 0x0040u; // Werewolf disable, male (calls ClearPartKeys)
        c.initialFlags = 0x0040u;
        c.isMale = 1u;
        configs.push_back(c);
    }
    {
        WorldConfig c;
        c.arg0 = 0;
        c.rawMask = 0x0040u; // Werewolf disable, female (skips ClearPartKeys)
        c.initialFlags = 0x0040u;
        c.isMale = 0u;
        configs.push_back(c);
    }
    {
        WorldConfig c;
        c.arg0 = 1;
        c.rawMask = 0x0008u; // Other mask (no morph GUIDs, zero family key)
        c.runJobOk = false;  // RunOutfitJob fails -> returns 0, skips ClearData & model component
        configs.push_back(c);
    }
    {
        WorldConfig c;
        c.arg0 = 1;
        c.rawMask = 0x0040u;
        c.isMale = 1u;
        c.hasModelComp = false; // null model component -> skips ApplyAgeAndOutfit
        configs.push_back(c);
    }
    {
        WorldConfig c;
        c.arg0 = 1;
        c.rawMask = 0x8000u; // high bit mask (tests sign-extension of mask & low/high shorts)
        c.initialFlags = 0x0000u;
        c.sourceLow = 0xffffu;
        c.sourceHigh = 0x0000u; // packed = 0x0000ffff (not sign-extended!)
        configs.push_back(c);
    }

    // 250 seeded worlds
    std::mt19937 rng(0x261218u);
    const uint16_t kMaskChoices[] = {4u, 0x40u, 4u, 0x40u, 0x08u, 0x44u, 0x8000u, 0u};
    for (int s = 0; s < 250; ++s) {
        WorldConfig c;
        c.hasPerson = (rng() % 16) != 0;
        c.arg0 = (rng() % 2) ? static_cast<int16_t>((rng() % 5) - 2) : 0;
        if (c.arg0 == 0 && (rng() % 2)) c.arg0 = static_cast<int16_t>(rng() | 1u);
        const uint16_t lowMask = kMaskChoices[rng() % (sizeof(kMaskChoices) / sizeof(kMaskChoices[0]))];
        c.rawMask = (static_cast<uint32_t>(rng() & 0xffffu) << 16) | lowMask;
        c.initialFlags = static_cast<uint16_t>(rng() & 0xffffu);
        c.isPersonObject = (rng() % 8) != 0;
        c.hasOutfit = (rng() % 8) != 0;
        c.isMale = static_cast<uint8_t>(rng() % 2);
        c.hasOverlayMatch = (rng() % 3) != 0;
        c.hasHairMatch = (rng() % 3) != 0;
        c.runJobOk = (rng() % 6) != 0;
        c.hasModelComp = (rng() % 4) != 0;
        c.outfitKind = static_cast<uint16_t>(rng() & 0xffffu);
        c.sourceLow = (rng() % 4 == 0) ? 0u : static_cast<uint16_t>(rng() & 0xffffu);
        c.sourceHigh = (rng() % 4 == 0) ? 0u : static_cast<uint16_t>(rng() & 0xffffu);
        c.group = rng();
        c.dataId1 = rng();
        c.dataId2 = rng();
        configs.push_back(c);
    }

    struct SideResult {
        bool threw = false;
        int16_t thrownCode = 0;
        uint32_t ret = 0;
        uint16_t finalFlags = 0;
        int32_t personRefs = 0;
        int32_t outfitRefs = 0;
        int32_t modelRefs = 0;
        std::vector<uint32_t> events;
    };

    auto runSide = [&](const WorldConfig &tc, bool original) {
        FakePersistSystem persist;
        FakeCASSystem casSys;
        FakeSkinCatalog catalog;
        FakeBodyPartSystem bodyPartSys;

        ts2_rva_10faf6c = &persist;
        ts2_rva_10cc8ec = &casSys;
        ts2_rva_10faf74 = &catalog;
        ts2_rva_10faf70 = &bodyPartSys;

        FakeFileRef fileRef;
        fileRef.group = tc.group;

        FakeObjectInfo info;
        info.isPerson = tc.isPersonObject;
        info.fileRef = &fileRef;
        info.dataId1 = tc.dataId1;
        info.dataId2 = tc.dataId2;

        FakePersonModelComponent modelComp;
        modelComp.id = 88;
        modelComp.refs = 1;

        FakeOutfitData outfit;
        outfit.refs = 1;
        outfit.ages = 0x08u;
        outfit.genders = 0x02u;
        outfit.styles = 0x01u;

        // Build candidate parts (non-matching + optional matching overlay parts for cat 8 & cat 1 + werewolf hair)
        FakeSkinPart missPart, vampCat8, vampCat1, wolfCat8, wolfCat1, zeroCat8, hairPart;
        auto initPart = [](FakeSkinPart &p, uint32_t id, uint32_t cat, uint16_t pflags, SkinKey fam, SkinKey res) {
            p.id = id;
            p.refs = 1;
            p.props.id = id;
            p.props.ages = 0x08u;
            p.props.genders = 0x02u;
            p.props.styles = 0x01u;
            p.props.categories = cat;
            p.props.resourceKey = res;
            p.parts = pflags;
            p.familyKey = fam;
        };
        initPart(missPart, 1, 8u, 0x400u, gscflags::kVampireSkinFamilyGuid, {0xau, 1u, 1u, 1u});
        initPart(vampCat8, 2, 8u, 0x800u, gscflags::kVampireSkinFamilyGuid, {0xau, 2u, 2u, 2u});
        initPart(vampCat1, 3, 1u, 0x800u, gscflags::kVampireSkinFamilyGuid, {0xau, 3u, 3u, 3u});
        initPart(wolfCat8, 4, 8u, 0x800u, gscflags::kWerewolfSkinFamilyGuid, {0xbu, 4u, 4u, 4u});
        initPart(wolfCat1, 5, 1u, 0x800u, gscflags::kWerewolfSkinFamilyGuid, {0xbu, 5u, 5u, 5u});
        initPart(zeroCat8, 6, 0u, 0x000u, SkinKey{}, {0xcu, 6u, 6u, 6u});
        initPart(hairPart, 7, 1u, 0x0123u, gscflags::kWerewolfHairFamilyGuid, {0xdu, 7u, 7u, 7u});

        catalog.candidates.push_back(&missPart);
        if (tc.hasOverlayMatch) {
            catalog.candidates.push_back(&vampCat8);
            catalog.candidates.push_back(&vampCat1);
            catalog.candidates.push_back(&wolfCat8);
            catalog.candidates.push_back(&wolfCat1);
            catalog.candidates.push_back(&zeroCat8);
        }
        if (tc.hasHairMatch) {
            catalog.candidates.push_back(&hairPart);
        }

        catalog.applyParts = {&vampCat8, &wolfCat8, &zeroCat8};
        outfit.overlayKeysToProbe = {vampCat8.props.resourceKey, wolfCat8.props.resourceKey, SkinKey{9u, 9u, 9u, 9u}};

        persist.outfitResult = tc.hasOutfit ? static_cast<void *>(&outfit) : nullptr;
        persist.getResReturn = tc.hasOutfit ? 1u : 0u;
        casSys.runJobReturn = tc.runJobOk;

        FakeSimObject simObj;
        FakePerson person;
        person.refs = 1;
        person.simObject = &simObj;
        person.monsterFlags = tc.initialFlags;
        person.outfitKind = tc.outfitKind;
        person.sourceLow = tc.sourceLow;
        person.sourceHigh = tc.sourceHigh;
        person.isMale = tc.isMale;

        simObj.personFace = tc.hasPerson ? static_cast<void *>(&person) : nullptr;
        simObj.arg0 = tc.arg0;
        simObj.info = &info;
        simObj.modelComponent = tc.hasModelComp ? static_cast<void *>(&modelComp) : nullptr;

        SideResult res;
        gEvents.clear();
        try {
            if (original) {
                res.ret = origObjFlags(&simObj, tc.rawMask);
            } else {
                res.ret = gscflags::GscObjectFlagsAdapters::ObjectFlags(&simObj, nullptr,
                                                                        static_cast<uint16_t>(tc.rawMask));
            }
        } catch (int16_t code) {
            res.threw = true;
            res.thrownCode = code;
        }
        res.finalFlags = person.monsterFlags;
        res.personRefs = person.refs;
        res.outfitRefs = outfit.refs;
        res.modelRefs = modelComp.refs;
        res.events = gEvents;
        return res;
    };

    for (size_t i = 0; i < configs.size(); ++i) {
        const SideResult a = runSide(configs[i], true);
        const SideResult b = runSide(configs[i], false);

        if (a.threw != b.threw || a.thrownCode != b.thrownCode || a.ret != b.ret || a.finalFlags != b.finalFlags ||
            a.personRefs != b.personRefs || a.outfitRefs != b.outfitRefs || a.modelRefs != b.modelRefs) {
            ctx.Fail("0x57d860 case %zu mismatch: threw=(%d/%d code %d/%d) ret=(%u/%u) flags=(0x%x/0x%x) "
                     "refs=(p %d/%d o %d/%d m %d/%d)",
                     i, a.threw, b.threw, a.thrownCode, b.thrownCode, a.ret, b.ret, a.finalFlags, b.finalFlags,
                     a.personRefs, b.personRefs, a.outfitRefs, b.outfitRefs, a.modelRefs, b.modelRefs);
            return;
        }
        if (!FailEventDiff(ctx, "0x57d860", a.events, b.events)) return;
    }
}
