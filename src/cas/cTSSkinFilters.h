#pragma once
#include "cas/cTSSkinBase.h"
#include "cas/cTSSkinEntry.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZString.h"
#include "simantics/GscObjectFlags.h" // nTSCASCore::cITSSkinFilter

#include <cstddef>
#include <cstdint>

namespace ifaces {
class cITSSimOutfitData;
}

// The Create-a-Sim skin filters (RVAs 1.18.0.187): the predicates the skin catalog's queries take. Each criterion set on a
// filter narrows what its Accept lets through; one never set accepts everything.
//
//   cTSCommonSkinFilterBase (0x54)  the criteria every skin resource entry has: species, age, gender, parts, flags,
//                                   family and name
//   +- cTSSkinBaseFilter (0x58)     filters any entry (cITSSkinEntryBase)
//   |  +- cTSOverlayFilter (0x78)   also the skin and hair tone of texture and mesh overlays
//   +- cTSSkinFilter (0x7c)         filters skins (cITSSkinEntry): also category, skin tone and hair tone
//      +- cTSOutfitMatchSkinFilter (0x80)  the skins that fit an outfit, without its hidden ones
//
// Real classes with our vtables. The bodies are also hooked at their RVAs: the image's cMatchSkinToneFilter (0xe8b468),
// cSkinWithMaterialFilter (0xeba33c) and cTextureOverlayFilter (0xeba378) derive from these and inherit their slots, and
// other image code builds the filters and calls the setters.
namespace nTSCASCore {

// nTSCASCore::cITSSkinBaseFilter (vtable 0xdde514): a predicate on skin resource entries of any type.
class cITSSkinBaseFilter : public cIGZUnknown {
public:
    static constexpr uint32_t kInterfaceId = 0xaf9d7c41;

    virtual bool Accept(cITSSkinEntryBase *entry) = 0;       // slot 3
    virtual bool AcceptsType(uint32_t) { return true; }      // slot 4, 0x148260 (folded): whether to look at a type at all
};

// cITSSkinFilter (vtable 0xdd7b14), the predicate on skins, is declared in simantics/GscObjectFlags.h.
constexpr uint32_t kSkinFilterInterfaceId = 0x4f0491e7;

class cTSCommonSkinFilterBase : public cRZUnknown {
public:
    static constexpr uint32_t kVTable = 0xe884e8;

    // The bits of mCriteria: which members Accept looks at.
    enum Criterion : uint32_t {
        kSpecies = 0x001,
        kAges = 0x002,
        kGenders = 0x004,
        kParts = 0x008,
        kRequiredFlags = 0x010,
        kExcludedFlags = 0x020,
        kFamily = 0x040,
        kName = 0x080,
        kCategory = 0x100, // cTSSkinFilter's own from here
        kSkinTone = 0x200,
        kHairTone = 0x400,
    };

    cTSCommonSkinFilterBase();           // 0xb64d00
    ~cTSCommonSkinFilterBase() override; // 0x5f965e; slot 3, the deleting destructor 0xb64e90

    // Slot 6, 0xb65570: the outfit's species, ages and genders (nothing without an outfit).
    virtual void MatchOutfit(ifaces::cITSSimOutfitData *outfit);
    // Slot 7, 0xb652c0: every criterion off.
    virtual void Reset();

    // The setters. The first four are always criteria afterwards; the others only for a non-zero (non-empty) value.
    void SetSpecies(uint32_t mask);                      // 0xb65750
    void SetAges(uint32_t mask);                         // 0xb654f0
    void SetGenders(uint32_t mask);                      // 0xb655f0
    void SetFamily(const cGZPersistResourceKey &family); // 0xb65550
    void SetParts(uint32_t mask);                        // 0xb656d0
    void SetRequiredFlags(uint32_t flags);               // 0xb65670: an entry needs all of them
    void SetExcludedFlags(uint32_t flags);               // 0xb65530: an entry must have none of them
    void SetName(const char *name);                      // 0xb65690: compared without case

    // One criterion each; true when it is off.
    bool MatchesParts(uint32_t parts) const;                       // 0xb65810: a mask of 0 on either side matches too
    bool HasRequiredFlags(uint32_t flags) const;                   // 0xb657c0
    bool HasNoExcludedFlags(uint32_t flags) const;                 // 0xb65770
    bool MatchesFamily(const cGZPersistResourceKey &family) const; // 0xb65790
    bool MatchesName(const char *name) const;                      // 0xb657e0

    void SetCriteria(uint32_t bits, bool on);                                                 // 0xb65430
    bool MasksOverlap(uint32_t a, uint32_t b) const;                                          // 0xb65410: 0 is "any"
    bool KeysMatch(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b) const;     // 0xb65380: zero is "any"

    uint32_t mCriteria;            // +0x08
    uint32_t mSpecies;             // +0x0c
    uint32_t mAges;                // +0x10
    uint32_t mGenders;             // +0x14
    uint32_t mParts;               // +0x18
    uint32_t mRequiredFlags;       // +0x1c
    uint32_t mExcludedFlags;       // +0x20
    cGZPersistResourceKey mFamily; // +0x24
    cRZString mName;               // +0x34

protected:
    bool Has(Criterion criterion) const { return (mCriteria & criterion) != 0; }
    // All the criteria above on one entry (inlined in both Accepts of the original).
    bool MatchesEntry(cITSSkinEntryBase *entry) const;
};
static_assert(sizeof(cTSCommonSkinFilterBase) == 0x54, "cTSCommonSkinFilterBase size");
static_assert(offsetof(cTSCommonSkinFilterBase, mCriteria) == 0x08 && offsetof(cTSCommonSkinFilterBase, mFamily) == 0x24 &&
                  offsetof(cTSCommonSkinFilterBase, mName) == 0x34,
              "cTSCommonSkinFilterBase layout");

class cTSSkinBaseFilter : public cTSCommonSkinFilterBase, public cITSSkinBaseFilter {
public:
    static constexpr uint32_t kVTable = 0xdde904;
    static constexpr uint32_t kFilterVTable = 0xdde928; // the cITSSkinBaseFilter face at +0x54

    cTSSkinBaseFilter(); // 0x5f94cd; slot 3, the deleting destructor 0x5f97eb

    bool QueryInterface(uint32_t iid, void **out) override; // slot 0, 0xb65460 (+0x54 thunk 0x5fb486)
    uint32_t AddRef() override;                             // slot 1, cRZUnknown's
    uint32_t Release() override;                            // slot 2, cRZUnknown's

    bool Accept(cITSSkinEntryBase *entry) override; // +0x54 slot 3, 0xb650a0
};
static_assert(sizeof(cTSSkinBaseFilter) == 0x58, "cTSSkinBaseFilter size");

class cTSOverlayFilter : public cTSSkinBaseFilter {
public:
    static constexpr uint32_t kVTable = 0xdde940;
    static constexpr uint32_t kFilterVTable = 0xdde964;

    cTSOverlayFilter(); // 0x5f9494; slot 3, the deleting destructor 0x5f97cc

    void Reset() override;                          // slot 7, 0xb65320
    bool Accept(cITSSkinEntryBase *entry) override; // +0x54 slot 3, 0xb64f50

    void SetSkinTone(const cGZPersistResourceKey &tone); // 0xb656f0 (folded with cTSSkinBase::SetFamily, hooked there)
    void SetHairTone(const cGZPersistResourceKey &tone); // 0xb65610

    cGZPersistResourceKey mSkinTone; // +0x58  zero: any
    cGZPersistResourceKey mHairTone; // +0x68  zero: any
};
static_assert(sizeof(cTSOverlayFilter) == 0x78, "cTSOverlayFilter size");
static_assert(offsetof(cTSOverlayFilter, mSkinTone) == 0x58 && offsetof(cTSOverlayFilter, mHairTone) == 0x68,
              "cTSOverlayFilter layout");

class cTSSkinFilter : public cTSCommonSkinFilterBase, public cITSSkinFilter {
public:
    static constexpr uint32_t kVTable = 0xe8850c;
    static constexpr uint32_t kFilterVTable = 0xe88530; // the cITSSkinFilter face at +0x54

    explicit cTSSkinFilter(uint32_t parts); // 0xb64e00; slot 3, the deleting destructor 0xb64ee0

    bool QueryInterface(uint32_t iid, void **out) override; // slot 0, 0xb654a0 (+0x54 thunk 0xb654d9)
    uint32_t AddRef() override;                             // slot 1, cRZUnknown's
    uint32_t Release() override;                            // slot 2, cRZUnknown's

    void MatchOutfit(ifaces::cITSSimOutfitData *outfit) override; // slot 6, 0xb655b0: also its skin and hair tone
    void Reset() override;                                        // slot 7, 0xb65350

    // +0x54 slot 3, 0xb65160. `skin` is the skin's cITSSkinEntry face, which the interface's declaration knows by its
    // SimAntics view.
    bool Accept(cISkinPartFull *skin) override;
    uint32_t GetCategoryMask() override; // +0x54 slot 4, 0x9d3f10 (4 bytes, never hooked): the parts asked for

    // Criteria only for a non-zero value.
    void SetCategory(uint32_t mask);                     // 0xb65510
    void SetSkinTone(const cGZPersistResourceKey &tone); // 0xb65700
    void SetHairTone(const cGZPersistResourceKey &tone); // 0xb65620

    uint32_t mCategory;              // +0x58
    cGZPersistResourceKey mSkinTone; // +0x5c
    cGZPersistResourceKey mHairTone; // +0x6c
};
static_assert(sizeof(cTSSkinFilter) == 0x7c, "cTSSkinFilter size");
static_assert(offsetof(cTSSkinFilter, mCategory) == 0x58 && offsetof(cTSSkinFilter, mSkinTone) == 0x5c &&
                  offsetof(cTSSkinFilter, mHairTone) == 0x6c,
              "cTSSkinFilter layout");

class cTSOutfitMatchSkinFilter : public cTSSkinFilter {
public:
    static constexpr uint32_t kVTable = 0xe88548;
    static constexpr uint32_t kFilterVTable = 0xe8856c;

    // 0xb64d90; slot 3, the deleting destructor 0xb64eb0 (not hooked: the image's cTextureOverlayFilter, 0xeba378, shares it).
    cTSOutfitMatchSkinFilter(ifaces::cITSSimOutfitData *outfit, uint32_t parts, uint32_t category);

    bool Accept(cISkinPartFull *skin) override; // +0x54 slot 3, 0xb64f00

    bool mRequireFlag4; // +0x7c  only skins with entry flag 4 (off after construction)
};
static_assert(sizeof(cTSOutfitMatchSkinFilter) == 0x80, "cTSOutfitMatchSkinFilter size");
static_assert(offsetof(cTSOutfitMatchSkinFilter, mRequireFlag4) == 0x7c, "cTSOutfitMatchSkinFilter layout");

// The RVA hooks' entry points for constructors, destructors and slots (docs/standalone-shape.md, step 6): `this` in ecx,
// the dummy edx, the stack arguments. Qualified calls, so objects of the image's derived classes never loop back.
struct cTSSkinFilterAdapters {
    static cTSCommonSkinFilterBase *__fastcall ConstructCommon(void *memory, void *);
    static cTSSkinBaseFilter *__fastcall ConstructSkinBase(void *memory, void *);
    static cTSOverlayFilter *__fastcall ConstructOverlay(void *memory, void *);
    static cTSSkinFilter *__fastcall ConstructSkin(void *memory, void *, uint32_t parts);
    static cTSOutfitMatchSkinFilter *__fastcall ConstructOutfitMatch(void *memory, void *, ifaces::cITSSimOutfitData *outfit,
                                                                     uint32_t parts, uint32_t category);

    static void __fastcall DestructCommon(cTSCommonSkinFilterBase *self, void *);
    static void *__fastcall DeleteCommon(cTSCommonSkinFilterBase *self, void *, uint32_t flags);
    static void *__fastcall DeleteSkinBase(cTSSkinBaseFilter *self, void *, uint32_t flags);
    static void *__fastcall DeleteOverlay(cTSOverlayFilter *self, void *, uint32_t flags);
    static void *__fastcall DeleteSkin(cTSSkinFilter *self, void *, uint32_t flags);

    static bool __fastcall SkinBaseQueryInterface(cTSSkinBaseFilter *self, void *, uint32_t iid, void **out);
    static bool __fastcall SkinQueryInterface(cTSSkinFilter *self, void *, uint32_t iid, void **out);
    static void __fastcall CommonMatchOutfit(cTSCommonSkinFilterBase *self, void *, ifaces::cITSSimOutfitData *outfit);
    static void __fastcall SkinMatchOutfit(cTSSkinFilter *self, void *, ifaces::cITSSimOutfitData *outfit);
    static void __fastcall CommonReset(cTSCommonSkinFilterBase *self, void *);
    static void __fastcall OverlayReset(cTSOverlayFilter *self, void *);
    static void __fastcall SkinReset(cTSSkinFilter *self, void *);

    static bool __fastcall SkinBaseAccept(cITSSkinBaseFilter *face, void *, cITSSkinEntryBase *entry);
    static bool __fastcall OverlayAccept(cITSSkinBaseFilter *face, void *, cITSSkinEntryBase *entry);
    static bool __fastcall SkinAccept(cITSSkinFilter *face, void *, cISkinPartFull *skin);
    static bool __fastcall OutfitMatchAccept(cITSSkinFilter *face, void *, cISkinPartFull *skin);
};

} // namespace nTSCASCore
