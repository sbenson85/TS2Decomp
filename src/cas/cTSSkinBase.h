#pragma once
#include "game/owned.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZSelfDescribing.h"
#include "gz/cIGZUnknown.h"

#include <cstddef>
#include <cstdint>
#include <string>

class cIGZPersistDBSegment;

// nTSCASCore::cTSSkinBase (0x78 bytes, RVAs 1.18.0.187): base class for all 10 Create-a-Sim skin/overlay/modifier
// resource entries (cTSSkinEntry, cTSMeshOverlayEntry, cTSTextureOverlayEntry, cTSPartModifierEntry, etc.).
//
// Standalone shape (docs/standalone-shape.md): real 3-face multiple-inheritance class deriving from its RTTI
// interfaces in exact subobject order:
//   +0: nTSCASCore::cITSSkinEntryBase : cIGZPersistResource : cIGZUnknown (vtable 0xe89b98, 32 slots; IID 0x8c1571d6)
//   +4: nTSCASCore::cITSBinableResource : cIGZUnknown                     (vtable 0xe89c1c,  4 slots; IID 0xb1096a8c)
//   +8: cIGZSelfDescribing : cIGZUnknown                                  (vtable 0xe89c30,  5 slots; IID 0x51f85085)
//
// Constructor 0xb72230 and destructor 0xb72ad0 are hooked via placement-new / direct-dtor adapters so the 10
// unreplaced subclasses construct and destroy their cTSSkinBase subobject through our code. Deleting destructor slot
// 30 (0xb730d0) is referenced only by cTSSkinBase's unused game vtable (trapped under Hooks.nTSCASCore_cTSSkinBase_Ctor).
// Non-folded virtual slots and the +4 GetProduct adjustor thunk (0xb7b76c) remain hooked via cTSSkinBaseAdapters while
// unreplaced subclasses still inherit them in their game vtables.

// 0x10d9f54: shared 16-byte all-zero resource key / GUID storage returned by GetZeroResourceKey (0x4f8e50).
TS2_OWNED_STATIC(cGZPersistResourceKey, 10d9f54);

namespace nTSCASCore {

inline cGZPersistResourceKey &ZeroResourceKeyStorage() { return ts2_rva_10d9f54; }

// 0x4f8e50 (__cdecl): returns the shared 16-byte all-zero resource key / GUID.
__declspec(noinline) const cGZPersistResourceKey *__cdecl GetZeroResourceKey();

// nTSCASCore::cITSBinableResource (IID 0xb1096a8c): 4-slot face at +4 on cTSSkinBase.
class cITSBinableResource : public cIGZUnknown {
public:
    static constexpr uint32_t kInterfaceId = 0xb1096a8c;

    virtual uint16_t GetProduct() = 0; // slot 3 (ret 0, ax)
};

// nTSCASCore::cITSSkinEntryBase (IID 0x8c1571d6): 31-slot primary interface at +0 on cTSSkinBase (slots 0..11 from
// cIGZPersistResource, slots 12..30 here; cTSSkinBase adds CopyFrom at slot 31).
class cITSSkinEntryBase : public cIGZPersistResource {
public:
    static constexpr uint32_t kInterfaceId = 0x8c1571d6;

    virtual uint32_t GetSkinType() = 0;                                                                   // slot 12
    virtual const char *GetName() = 0;                                                                    // slot 13
    virtual uint32_t GetVersion() = 0;                                                                    // slot 14
    virtual uint16_t GetProduct() = 0;                                                                    // slot 15
    virtual const cGZPersistResourceKey *GetCreator() = 0;                                                // slot 16
    virtual const cGZPersistResourceKey *GetFamily() = 0;                                                 // slot 17
    virtual bool IsCustomContent() = 0;                                                                   // slot 18
    virtual uint32_t GetAge() = 0;                                                                        // slot 19
    virtual uint32_t GetGender() = 0;                                                                     // slot 20
    virtual uint32_t GetSpecies() = 0;                                                                    // slot 21
    virtual uint32_t GetParts() = 0;                                                                      // slot 22
    virtual uint32_t GetPetCoats() = 0;                                                                   // slot 23
    virtual float GetGenetic() = 0;                                                                       // slot 24
    virtual uint32_t GetFlags() = 0;                                                                      // slot 25
    virtual int16_t GetPriority() = 0;                                                                    // slot 26
    virtual void SetProduct(uint16_t product) = 0;                                                        // slot 27
    virtual void WriteToPropertySet(cIGZPropertySetString *props, void *context) = 0;                     // slot 28
    virtual void ReadFromPropertySet(cIGZPropertySetString *props, void *context,
                                     cIGZPersistDBSegment *segment) = 0;                                  // slot 29
    virtual ~cITSSkinEntryBase() = default;                                                               // slot 30
};

class cTSSkinBase : public cITSSkinEntryBase, public cITSBinableResource, public cIGZSelfDescribing {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe89b98;        // +0 cITSSkinEntryBase (32 slots)
    static constexpr uint32_t kBinableVTable = 0xe89c1c;        // +4 cITSBinableResource (4 slots)
    static constexpr uint32_t kSelfDescribingVTable = 0xe89c30; // +8 cIGZSelfDescribing (5 slots)

    static constexpr uint32_t kUnknownIid = 0x00000001;
    static constexpr uint32_t kPersistResourceIid = 0x456b8f1d;
    static constexpr uint32_t kSelfDescribingIid = 0x51f85085;
    static constexpr uint16_t kDefaultVersion = 6;
    static constexpr uint16_t kDefaultProduct = 0xffff;

    cTSSkinBase();           // 0xb72230
    ~cTSSkinBase() override; // 0xb72ad0; deleting destructor slot 30 (0xb730d0)

    // cIGZUnknown (shared across all 3 faces; compiler emits +4 and +8 adjustor thunks)
    bool QueryInterface(uint32_t iid, void **out) override; // slot 0, 0xb7bbe0 (hooked in QueryInterfaces.cpp)
    uint32_t AddRef() override;                             // slot 1, 0x15e520 (shared folded body, implemented here, unhooked)
    uint32_t Release() override;                            // slot 2, 0xb814e0

    // cIGZPersistResource (primary face +0, slots 3..11)
    cGZPersistResourceKey GetKey() override;                  // slot 3, 0xb7a6f0 (folded, verified)
    bool SetKey(const cGZPersistResourceKey &key) override;   // slot 4, 0xb81a20 (folded, verified)
    uint32_t GetType() override;                              // slot 5, 0x254bb0 (4B folded)
    uint32_t GetGroup() override;                             // slot 6, 0x255730 (4B folded)
    uint32_t GetInstance() override;                          // slot 7, 0x1d3db0 (4B folded)
    bool SetType(uint32_t type) override;                     // slot 8, 0x4cb370 (folded, verified)
    bool SetGroup(uint32_t group) override;                   // slot 9, 0xb81960
    bool SetInstance(uint32_t instance) override;             // slot 10, 0x95ea90 (folded, verified)
    uint32_t GetRefCount() override;                          // slot 11, 0x145770 (4B folded, verified)

    // cITSSkinEntryBase (primary face +0, slots 12..29; slot 30 is ~cTSSkinBase above)
    uint32_t GetSkinType() override;                                                     // slot 12, 0x1674d0 (4B)
    const char *GetName() override;                                                      // slot 13, 0xb7afe0
    uint32_t GetVersion() override;                                                      // slot 14, 0x1630e0 (5B)
    uint16_t GetProduct() override;                                                      // slot 15, 0x1ebbc0 (+4 slot 3 0xb7b76c)
    const cGZPersistResourceKey *GetCreator() override;                                  // slot 16, 0x225280 (4B)
    const cGZPersistResourceKey *GetFamily() override;                                   // slot 17, 0x238ec0 (4B)
    bool IsCustomContent() override;                                                     // slot 18, 0xb7ac70
    uint32_t GetAge() override;                                                          // slot 19, 0xb748f0
    uint32_t GetGender() override;                                                       // slot 20, 0xb7a150
    uint32_t GetSpecies() override;                                                      // slot 21, 0xb821b0
    uint32_t GetParts() override;                                                        // slot 22, 0x147d00 (4B)
    uint32_t GetPetCoats() override;                                                     // slot 23, 0x15e550 (4B)
    float GetGenetic() override;                                                         // slot 24, 0x450b70 (4B)
    uint32_t GetFlags() override;                                                        // slot 25, 0x15e970 (4B)
    int16_t GetPriority() override;                                                      // slot 26, 0x451040 (5B folded)
    void SetProduct(uint16_t product) override;                                          // slot 27, 0xb81c10
    void WriteToPropertySet(cIGZPropertySetString *props, void *context) override;       // slot 28, 0xb78940
    void ReadFromPropertySet(cIGZPropertySetString *props, void *context,
                             cIGZPersistDBSegment *segment) override;                    // slot 29, 0xb7fec0

    // Primary face +0, slot 31
    virtual void CopyFrom(cITSSkinEntryBase *source); // slot 31, 0xb76460

    // cIGZSelfDescribing (face +8, slots 3..4)
    bool Describe(void *target) override;     // face +8 slot 3, 0xb7a700
    bool DescribeMore(void *target) override; // face +8 slot 4, 0x18a7a0 (5B folded, verified)

    // Non-virtual setters (hooked at their original RVAs for unreplaced subclasses / callers)
    __declspec(noinline) void SetFamily(const cGZPersistResourceKey &family);   // 0xb656f0
    void SetAge(uint32_t age);                             // 0xb81770
    void SetCreator(const cGZPersistResourceKey &creator); // 0xb817d0
    void SetGender(uint32_t gender);                       // 0xb81940
    void SetGenetic(float genetic);                        // 0xb81950
    void SetName(const char *name);                        // 0xb81ab0
    void SetPriority(int16_t priority);                    // 0xb81c00

    // Inline setters (folded in the image onto other verified classes)
    void SetVersion(uint16_t version) { mVersion = version; }
    void SetSpecies(uint32_t species) { mSpecies = static_cast<uint8_t>(species); }
    void SetParts(uint32_t parts) { mParts = parts; }
    void SetPetCoats(uint32_t petCoats) { mPetCoats = petCoats; }
    void SetFlags(uint32_t flags) { mFlags = flags; }
    void SetSkinType(uint32_t skinType) { mSkinType = skinType; }

    // Fields (0x00..0x0b are the 3 interface vtable pointers)
    uint32_t mRefCount;               // +0x0c
    uint16_t mVersion;                // +0x10
    int16_t mPriority;                // +0x12
    uint16_t mProduct;                // +0x14
    uint8_t mAge;                     // +0x16
    uint8_t mGender;                  // +0x17
    uint8_t mSpecies;                 // +0x18 (3 bytes padding at +0x19..+0x1b)
    uint32_t mParts;                  // +0x1c
    uint32_t mPetCoats;               // +0x20
    uint32_t mFlags;                  // +0x24
    float mGenetic;                   // +0x28
    std::string mName;                // +0x2c (0x18 bytes)
    uint32_t mSkinType;               // +0x44
    cGZPersistResourceKey mCreator;   // +0x48 (0x10 bytes)
    cGZPersistResourceKey mFamily;    // +0x58 (0x10 bytes)
    cGZPersistResourceKey mKey;       // +0x68 (0x10 bytes)
};

static_assert(sizeof(cTSSkinBase) == 0x78, "cTSSkinBase size");
static_assert(offsetof(cTSSkinBase, mRefCount) == 0x0c);
static_assert(offsetof(cTSSkinBase, mVersion) == 0x10);
static_assert(offsetof(cTSSkinBase, mPriority) == 0x12);
static_assert(offsetof(cTSSkinBase, mProduct) == 0x14);
static_assert(offsetof(cTSSkinBase, mAge) == 0x16);
static_assert(offsetof(cTSSkinBase, mGender) == 0x17);
static_assert(offsetof(cTSSkinBase, mSpecies) == 0x18);
static_assert(offsetof(cTSSkinBase, mParts) == 0x1c);
static_assert(offsetof(cTSSkinBase, mPetCoats) == 0x20);
static_assert(offsetof(cTSSkinBase, mFlags) == 0x24);
static_assert(offsetof(cTSSkinBase, mGenetic) == 0x28);
static_assert(offsetof(cTSSkinBase, mName) == 0x2c);
static_assert(offsetof(cTSSkinBase, mSkinType) == 0x44);
static_assert(offsetof(cTSSkinBase, mCreator) == 0x48);
static_assert(offsetof(cTSSkinBase, mFamily) == 0x58);
static_assert(offsetof(cTSSkinBase, mKey) == 0x68);

// Non-virtual RVA hook adapters (docs/standalone-shape.md step 6): every adapter dispatches with a qualified call so
// objects carrying the game's vtable (including unreplaced subclasses) never loop back into the hook.
struct cTSSkinBaseAdapters {
    static cTSSkinBase *__fastcall Construct(cTSSkinBase *memory, void *);
    static void __fastcall Destruct(cTSSkinBase *self, void *);
    static uint32_t __fastcall Release(cTSSkinBase *self, void *);
    static bool __fastcall SetGroup(cTSSkinBase *self, void *, uint32_t group);
    static const char *__fastcall GetName(cTSSkinBase *self, void *);
    static bool __fastcall IsCustomContent(cTSSkinBase *self, void *);
    static uint32_t __fastcall GetAge(cTSSkinBase *self, void *);
    static uint32_t __fastcall GetGender(cTSSkinBase *self, void *);
    static uint32_t __fastcall GetSpecies(cTSSkinBase *self, void *);
    static void __fastcall SetProduct(cTSSkinBase *self, void *, uint16_t product);
    static void __fastcall WriteToPropertySet(cTSSkinBase *self, void *, cIGZPropertySetString *props, void *context);
    static void __fastcall ReadFromPropertySet(cTSSkinBase *self, void *, cIGZPropertySetString *props, void *context,
                                               cIGZPersistDBSegment *segment);
    static void __fastcall CopyFrom(cTSSkinBase *self, void *, cITSSkinEntryBase *source);
    static uint16_t __fastcall BinableGetProduct(cITSBinableResource *face, void *);
    static bool __fastcall Describe(cIGZSelfDescribing *face, void *, void *target);
    // Folded 0xb656f0 adapter (also called by unreplaced overlay filter on untyped void *):
    static __declspec(noinline) void __fastcall SetFamily(void *self, void *, const void *src);
};

} // namespace nTSCASCore
