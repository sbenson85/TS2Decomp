#pragma once
// GenericSimCall supernatural/monster overlay flag handler (0x57d860) and its internal helpers/filters.
//
// `gscflags::ObjectFlags` (0x57d860, called by GenericSimCall cases 69 [vampire, mask 4] and 77 [werewolf, mask 0x40])
// toggles a PersonData 0x54 flag bit according to tree argument 0, updates the Sim's outfit overlay parts (categories 8
// and 1, part flags 0x800; plus werewolf hair category 1 for males), applies the corresponding face-morph GUIDs through
// the body-part system, runs outfit job kind 0xb, and notifies the person model component.
//
// Also owns the three standalone-shape filters (in an anonymous namespace in the original binary, exposed in `gscflags`
// for standalone-shape testing: cMonsterNakedOverlayKeyFilter, cMonsterSkinFilter, cWerewolfHairFilter) plus the small
// SimAntics/CAS helpers LoadSimOutfit (0x54ac80), ResourceKeysDiffer (0x500450), RZAutoRef virtual-base/plain holder
// helpers (0x57c290, 0x57c2f0, 0x57cc80), and GZServiceAllocator::deallocate (0x5a9ab0).
#include "cas/cTSSkinCatalog.h"
#include "gz/PadSlots.h"
#include "gz/cGZPersistResourceKeyFilter.h"
#include "gz/cIGZUnknown.h"
#include "rz/RZAutoRef.h"

#include <cstddef>
#include <cstdint>

namespace ifaces {
class cTSObject;
} // namespace ifaces

namespace nTSCASCore {

// Property set returned by a skin part's slot 3 (cTSPropertySet / iid 0x8c1571d6).
class cISkinPartProperties : public cIGZUnknown {
public:
    virtual SkinKey *GetResourceKey(SkinKey *out) = 0; // slot 3 (+0x0c)
};

class cISkinPartPropertiesMasks : public padslots::PadAfter<cISkinPartProperties, 15> {
public:
    virtual uint32_t GetAges() = 0;       // slot 19 (+0x4c)
    virtual uint32_t GetGenders() = 0;    // slot 20 (+0x50)
    virtual uint32_t GetStyles() = 0;     // slot 21 (+0x54)
    virtual uint32_t GetCategories() = 0; // slot 22 (+0x58)
};

// CAS skin part entry (iid 0xebcf3e20) returned by cITSSkinCatalog::FindType1Matching and ApplyEntry.
class cISkinPart : public cIGZUnknown {
public:
    virtual cISkinPartPropertiesMasks *GetProperties() = 0; // slot 3 (+0x0c)
    virtual const SkinKey *GetFamilyKey() = 0;              // slot 4 (+0x10)
};

class cISkinPartFull : public padslots::PadAfter<cISkinPart, 2> {
public:
    virtual uint16_t GetParts() = 0; // slot 7 (+0x1c)
};

// nTSCASCore::cITSSkinFilter (RTTI base of cMonsterSkinFilter, cWerewolfHairFilter, cTSSkinFilter).
// Five slots: cIGZUnknown (0..2), Accept (3), GetCategoryMask (4).
class cITSSkinFilter : public cIGZUnknown {
public:
    virtual bool Accept(cISkinPartFull *part) = 0; // slot 3 (+0x0c)
    virtual uint32_t GetCategoryMask() = 0;        // slot 4 (+0x10)
};

} // namespace nTSCASCore

namespace gscflags {

constexpr uint16_t kMonsterFlagVampire = 0x0004u;
constexpr uint16_t kMonsterFlagWerewolf = 0x0040u;

// Family GUIDs initialised once at startup by XC slots 317..319 (0x10dbf20, 0x10dbf30, 0x10dbf40; StaticInitContainers.cpp).
// Verified read-only after startup via xrefs.
constexpr nTSCASCore::SkinKey kVampireSkinFamilyGuid{0x13ae91e7u, 0xb8254559u, 0x82a30eadu, 0x8e8dd7fdu};
constexpr nTSCASCore::SkinKey kWerewolfSkinFamilyGuid{0xc309c93au, 0x2c224c85u, 0xaa56b0b6u, 0xef2cada0u};
constexpr nTSCASCore::SkinKey kWerewolfHairFamilyGuid{0xd5f7826au, 0x2667410du, 0xaa084ae8u, 0x90d8fda8u};

// Typed view of cITSPersistSystem (iid 0x9af5e924) slot 5 (+0x14, GetResource) taking SkinKey directly so this TU
// does not introduce a global ::Key16 struct definition.
class cIPersistResourceLookup : public padslots::PadAfter<cIGZUnknown, 2> {
public:
    virtual uint8_t GetResource(const nTSCASCore::SkinKey *key, uint32_t iid, void **out, uint32_t flagA,
                                uint32_t flagB) = 0; // slot 5 (+0x14)
};

// Typed view of nTSCASCore::cTSSimOutfitData (iid 0xac598ea8, primary vtable 0xe8b25c) covering the slots reached by
// ObjectFlags (0x57d860) and its skin/hair filters: ages (22, 0x145520), genders (23, 0x169f60), style mask (24,
// 0xba9f80; masked against property set slot 21 GetStyles in 0x57d700/0x57d7b0), and overlay/part-key mutators
// (70, 74, 80, 83).
class cISimOutfitMasksView : public padslots::PadAfter<cIGZUnknown, 19> {
public:
    virtual uint32_t GetAges() = 0;      // slot 22 (+0x58, 0x145520)
    virtual uint32_t GetGenders() = 0;   // slot 23 (+0x5c, 0x169f60)
    virtual uint32_t GetStyleMask() = 0; // slot 24 (+0x60, 0xba9f80)
};
class cISimOutfitAddView : public padslots::PadAfter<cISimOutfitMasksView, 45> {
public:
    virtual void AddPartKey(uint32_t category, uint32_t partFlags, const nTSCASCore::SkinKey *key) = 0; // slot 70 (+0x118)
};
class cISimOutfitSetView : public padslots::PadAfter<cISimOutfitAddView, 3> {
public:
    virtual void SetPartKey(uint32_t category, uint32_t partFlags, const nTSCASCore::SkinKey *key) = 0; // slot 74 (+0x128)
};
class cISimOutfitRemoveView : public padslots::PadAfter<cISimOutfitSetView, 5> {
public:
    virtual uint32_t RemoveMatchingPartKeys(uint32_t category, uint32_t partFlags,
                                            cIGZPersistResourceKeyFilter *filter) = 0; // slot 80 (+0x140)
};
class cISimOutfitOverlayView : public padslots::PadAfter<cISimOutfitRemoveView, 2> {
public:
    virtual void ClearPartKeys(uint32_t category, uint32_t partFlags) = 0; // slot 83 (+0x14c)
};

// cMonsterNakedOverlayKeyFilter (vtable 0xdd7b8c, 0x1c bytes, derives from cGZPersistResourceKeyFilter).
// Built only on the stack of ObjectFlags (0x57d860) when clearing a monster overlay. Accepts a resource key when the
// skin catalog resolves it to a skin part (iid 0xebcf3e20) whose family key equals mFamilyKey.
class cMonsterNakedOverlayKeyFilter : public cGZPersistResourceKeyFilter {
public:
    static constexpr uint32_t kVTable = 0xdd7b8c;

    explicit cMonsterNakedOverlayKeyFilter(uint16_t mask); // 0x57c770
    ~cMonsterNakedOverlayKeyFilter() override = default;   // 0x57ce80 (deleting)

    bool IsKeyIncluded(const uint32_t *key) override; // slot 3, 0x57e960

private:
    nTSCASCore::cITSSkinCatalog *mSkinCatalog; // +0x08
    nTSCASCore::SkinKey mFamilyKey{};          // +0x0c

    static void CheckLayout()
    {
        static_assert(offsetof(cMonsterNakedOverlayKeyFilter, mSkinCatalog) == 0x08,
                      "cMonsterNakedOverlayKeyFilter::mSkinCatalog");
        static_assert(offsetof(cMonsterNakedOverlayKeyFilter, mFamilyKey) == 0x0c,
                      "cMonsterNakedOverlayKeyFilter::mFamilyKey");
    }
};
static_assert(sizeof(cMonsterNakedOverlayKeyFilter) == 0x1c, "cMonsterNakedOverlayKeyFilter size");

// cMonsterSkinFilter (vtable 0xdd7b5c, 0x28 bytes, derives from nTSCASCore::cITSSkinFilter).
// Built only on the stack of ObjectFlags (0x57d860) when enabling a monster overlay. Accepts the first skin part
// matching the outfit's age/gender/style masks, category mask (or 0), part flags 0x800 (or 0), and mFamilyKey.
class cMonsterSkinFilter : public nTSCASCore::cITSSkinFilter {
public:
    static constexpr uint32_t kVTable = 0xdd7b5c;

    cMonsterSkinFilter(uint16_t mask, cISimOutfitMasksView *outfit, uint32_t categoryMask); // 0x57c800

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, folded 0x1474b0
    uint32_t AddRef() override;                              // slot 1, folded 0x6c6b0
    uint32_t Release() override;                             // slot 2, folded 0x6c6b0
    bool Accept(nTSCASCore::cISkinPartFull *part) override;  // slot 3, 0x57d700
    uint32_t GetCategoryMask() override;                     // slot 4, folded 0x149cf0

private:
    uint32_t mAges = 0;               // +0x04
    uint32_t mGenders = 0;            // +0x08
    uint32_t mStyles = 0;             // +0x0c
    uint32_t mCategoryMask = 0;       // +0x10
    nTSCASCore::SkinKey mFamilyKey{}; // +0x14
    bool mFound = false;              // +0x24

    static void CheckLayout()
    {
        static_assert(offsetof(cMonsterSkinFilter, mCategoryMask) == 0x10, "cMonsterSkinFilter::mCategoryMask");
        static_assert(offsetof(cMonsterSkinFilter, mFamilyKey) == 0x14, "cMonsterSkinFilter::mFamilyKey");
        static_assert(offsetof(cMonsterSkinFilter, mFound) == 0x24, "cMonsterSkinFilter::mFound");
    }
};
static_assert(sizeof(cMonsterSkinFilter) == 0x28, "cMonsterSkinFilter size");

// cWerewolfHairFilter (vtable 0xdd7b74, 0x18 bytes, derives from nTSCASCore::cITSSkinFilter).
// Built only on the stack of ObjectFlags (0x57d860) when enabling werewolf mode (mask 0x40) on a male Sim.
class cWerewolfHairFilter : public nTSCASCore::cITSSkinFilter {
public:
    static constexpr uint32_t kVTable = 0xdd7b74;

    explicit cWerewolfHairFilter(cISimOutfitMasksView *outfit); // 0x57c8f0

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, folded 0x1474b0
    uint32_t AddRef() override;                              // slot 1, folded 0x6c6b0
    uint32_t Release() override;                             // slot 2, folded 0x6c6b0
    bool Accept(nTSCASCore::cISkinPartFull *part) override;  // slot 3, 0x57d7b0
    uint32_t GetCategoryMask() override;                     // slot 4, folded 0x149cf0

private:
    uint32_t mAges = 0;         // +0x04
    uint32_t mGenders = 0;      // +0x08
    uint32_t mStyles = 0;       // +0x0c
    uint32_t mCategoryMask = 1; // +0x10
    bool mFound = false;        // +0x14

    static void CheckLayout()
    {
        static_assert(offsetof(cWerewolfHairFilter, mCategoryMask) == 0x10, "cWerewolfHairFilter::mCategoryMask");
        static_assert(offsetof(cWerewolfHairFilter, mFound) == 0x14, "cWerewolfHairFilter::mFound");
    }
};
static_assert(sizeof(cWerewolfHairFilter) == 0x18, "cWerewolfHairFilter size");

// Typed view of the cITSPerson interface (iid 0x5a69d3d5, vtable 0xdcf430 at cTSPerson +0x2f0) covering the slots
// reached by LoadSimOutfit (0x54ac80) and ObjectFlags (0x57d860): slots 7 (0x512840), 8 (0x512840), 10 (GetPersonData),
// 11 (SetPersonData), and 36 (0x51c0b0, IsMale). Kept local to avoid breaking standalone hand-written cITSPerson stubs.
class cIPersonObjectAccess : public padslots::PadAfter<cIGZUnknown, 4> {
public:
    virtual ifaces::cTSObject *GetObject() = 0;    // slot 7 (+0x1c, 0x512840)
    virtual ifaces::cTSObject *GetSimObject() = 0; // slot 8 (+0x20, 0x512840)
};
class cIPersonDataAccess : public padslots::PadAfter<cIPersonObjectAccess, 1> {
public:
    virtual uint16_t GetPersonData(uint32_t field, uint32_t flag) = 0;            // slot 10 (+0x28)
    virtual void SetPersonData(uint32_t field, uint32_t value, uint32_t flag) = 0; // slot 11 (+0x2c)
};
class cIPersonOverlayView : public padslots::PadAfter<cIPersonDataAccess, 24> {
public:
    virtual uint8_t IsMale() = 0; // slot 36 (+0x90, 0x51c0b0)
};

// 0x57d860 (__thiscall on cTSObject, ret 4): toggles monster overlay flags (PersonData 0x54) and updates outfit/morphs.
// Throws int16_t(0x1c) when `simObject` does not implement cITSPerson (0x5a69d3d5). Returns 1 on success/no-op, 0 on failure.
__declspec(noinline) uint32_t ObjectFlags(ifaces::cTSObject *simObject, uint16_t mask);

// 0x54ac80 (__cdecl): loads a Sim's outfit resource {0xac598eac, fileRef->GetGroup(), 1, 0} (iid 0xac598ea8) into `outOutfit`.
__declspec(noinline) bool __cdecl LoadSimOutfit(cIPersonOverlayView *person, void **outOutfit);

// 0x500450 (__thiscall on SkinKey, ret 4): returns true when any of the 4 resource-key dwords differ.
bool ResourceKeysDiffer(const nTSCASCore::SkinKey *lhs, const nTSCASCore::SkinKey *rhs);

// RVA hook adapters (src/hook/tables/GscObjectFlags.cpp).
struct GscObjectFlagsAdapters {
    static uint32_t __fastcall ObjectFlags(ifaces::cTSObject *object, void *, uint16_t mask);                           // 0x57d860
    static RZAutoRef *__fastcall ConstructVirtualBaseRef(RZAutoRef *self, void *, void *object);                        // 0x57c290
    static RZAutoRef *__fastcall ConstructRefHolder(RZAutoRef *self, void *, void *object);                             // 0x57c2f0
    static void *__fastcall HolderGet(const RZAutoRef *self, void *);                                                   // 0x57cc80
    static bool __fastcall ResourceKeysDiffer(const nTSCASCore::SkinKey *lhs, void *, const nTSCASCore::SkinKey *rhs);  // 0x500450
    static void __fastcall DeallocateViaAllocatorService(void *allocator, void *, void *block, uint32_t count);         // 0x5a9ab0
};

} // namespace gscflags
