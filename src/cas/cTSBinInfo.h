#pragma once
#include "cas/cTSMeshOverlayEntry.h" // ResourceKeyVector
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPropertySet.h"

#include <cstddef>
#include <cstdint>

class cIGZPersistDBSegment;

// nTSCASCore::cTSBinInfo (0x5c bytes, vtable 0xe8ad14, /O2, RVAs 1.18.0.187): one bin of a Create-a-Sim or lot collection
// catalogue: what kind of thing the bin holds, its icon, the string set and entry of its name, who made it and where it
// sorts. A resource of record type 0x6c4f359d ("COLL"), stored as a string-keyed property set.
//
// Standalone shape (docs/standalone-shape.md). The game builds bins in cTSBinInfoFactory::CreateInstanceByType (0xb89520,
// ours) and in Create, whose address cTSCASCOMDirector registers: every bin carries our vtable and no slot needs a hook.
namespace nTSCASCore {

// What a bin holds: the bits of its type mask. A bin is stored with one of them, by name.
enum BinType : uint32_t {
    kBinGameSim = 0x1,
    kBinGameHead = 0x2,
    kBinToolSim = 0x4,
    kBinGenetics = 0x8,
    kBinCosmetics = 0x10,
    kBinArchetype = 0x20,
    kBinModifier = 0x40,
    kBinClothing = 0x80,
    kBinCollection = 0x100,
    kBinGameNpcSim = 0x200,
    kBinCommunityLotCollection = 0x400,
    kBinLotCollection = 0x500,
    kBinToolModifier = 0x1000,
    kBinGamePetBreed = 0x2000,
    kBinGamePetCoat = 0x4000,
    kBinGameBodyOptions = 0x8000,
    kBinBreedCollection = 0x10000,
    kBinSpecialOutfit = 0x20000,
    kBinHiddenPetBreed = 0x40000,
};

// nTSCASCore::cITSBinInfo (iid 0x6c4f3599): the bin's interface, after the persist resource's twelve slots.
class cITSBinInfo : public cIGZPersistResource {
public:
    static constexpr uint32_t kInterfaceId = 0x6c4f3599;

    virtual uint32_t GetTypeMask() = 0;                              // slot 12
    virtual void SetTypeMask(uint32_t mask) = 0;                     // slot 13
    virtual const cGZPersistResourceKey &GetIconKey() = 0;           // slot 14
    virtual void SetIconKey(const cGZPersistResourceKey &key) = 0;   // slot 15
    virtual const cGZPersistResourceKey &GetStringSetKey() = 0;      // slot 16
    virtual void SetStringSetKey(const cGZPersistResourceKey &key) = 0; // slot 17
    virtual const cGZPersistResourceKey &GetCreator() = 0;           // slot 18: zero for the game's own bins
    virtual void SetCreator(const cGZPersistResourceKey &creator) = 0; // slot 19
    virtual uint16_t GetProduct() = 0;                               // slot 20
    virtual void SetProduct(uint16_t product) = 0;                   // slot 21
    virtual int32_t GetSortIndex() = 0;                              // slot 22
    virtual void SetSortIndex(int32_t index) = 0;                    // slot 23
    // Resource keys are stored as indices into `keyList`, the record's own list; without one every index is 0.
    virtual void SaveToPropertySet(cIGZPropertySetString *set, ResourceKeyVector *keyList) = 0; // slot 24
    virtual void LoadFromPropertySet(cIGZPropertySetString *set, const ResourceKeyVector *keyList,
                                     cIGZPersistDBSegment *segment) = 0; // slot 25
    virtual void SetFlags(uint32_t flags) = 0;                       // slot 26
    virtual uint32_t GetFlags() = 0;                                 // slot 27
    virtual void SetStringIndex(uint16_t index) = 0;                 // slot 28
    virtual uint16_t GetStringIndex() = 0;                           // slot 29
};

class cTSBinInfo : public cITSBinInfo {
public:
    static constexpr uint32_t kVTable = 0xe8ad14;
    static constexpr uint16_t kNoProduct = 0xffff;

    static cTSBinInfo *__cdecl Create(); // 0xb8b2d0

    cTSBinInfo(); // 0xb86e30
    // 0xb871c0. Not virtual in the original: Release destroys the bin as this class (no class derives from it).
    ~cTSBinInfo();
    cTSBinInfo(const cTSBinInfo &) = delete;
    cTSBinInfo &operator=(const cTSBinInfo &) = delete;

    // cIGZUnknown
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0xb8dd50
    uint32_t AddRef() override;                              // slot 1, folded 0x148fb0
    uint32_t Release() override;                             // slot 2, 0xb8fd60

    // cIGZPersistResource: the bin's own key (all folded with other classes' accessors)
    cGZPersistResourceKey GetKey() override;                // slot 3, 0x470df0
    bool SetKey(const cGZPersistResourceKey &key) override; // slot 4, 0x471210
    uint32_t GetType() override;                            // slot 5, 0x147770
    uint32_t GetGroup() override;                           // slot 6, 0x1457d0
    uint32_t GetInstance() override;                        // slot 7, 0x147800
    bool SetType(uint32_t type) override;                   // slot 8, 0x471250
    bool SetGroup(uint32_t group) override;                 // slot 9, 0x4711f0
    bool SetInstance(uint32_t instance) override;           // slot 10, 0x471200
    uint32_t GetRefCount() override;                        // slot 11, 0x147a30

    // cITSBinInfo
    uint32_t GetTypeMask() override;                               // slot 12, folded 0x46390
    void SetTypeMask(uint32_t mask) override;                      // slot 13, folded 0x14a260
    const cGZPersistResourceKey &GetIconKey() override;            // slot 14, folded 0x44c520
    void SetIconKey(const cGZPersistResourceKey &key) override;    // slot 15, 0xb907e0
    const cGZPersistResourceKey &GetStringSetKey() override;       // slot 16, folded 0x1d3f80
    void SetStringSetKey(const cGZPersistResourceKey &key) override; // slot 17, 0xb90920
    const cGZPersistResourceKey &GetCreator() override;            // slot 18, folded 0x57ea10
    void SetCreator(const cGZPersistResourceKey &creator) override; // slot 19, 0xb90790
    uint16_t GetProduct() override;                                // slot 20, folded 0x46bf40
    void SetProduct(uint16_t product) override;                    // slot 21, 0xb90830: 0 for a bin with a creator
    int32_t GetSortIndex() override;                               // slot 22, folded 0x15e550
    void SetSortIndex(int32_t index) override;                     // slot 23, folded 0x458280
    void SaveToPropertySet(cIGZPropertySetString *set, ResourceKeyVector *keyList) override; // slot 24, 0xb89b60
    void LoadFromPropertySet(cIGZPropertySetString *set, const ResourceKeyVector *keyList,
                             cIGZPersistDBSegment *segment) override; // slot 25, 0xb8e0d0
    void SetFlags(uint32_t flags) override;                        // slot 26, folded 0x1f9ac0
    uint32_t GetFlags() override;                                  // slot 27, folded 0x15f390
    void SetStringIndex(uint16_t index) override;                  // slot 28, folded 0x451d00
    uint16_t GetStringIndex() override;                            // slot 29, folded 0x450f80

    uint32_t mRefCount = 0;                // +0x04
    uint32_t mTypeMask = 0;                // +0x08  BinType bits
    cGZPersistResourceKey mCreator{};      // +0x0c
    uint16_t mProduct = kNoProduct;        // +0x1c
    int32_t mSortIndex = 0;                // +0x20
    uint16_t mStringIndex = 0;             // +0x24  the name's entry in the string set
    uint32_t mFlags = 0;                   // +0x28
    cGZPersistResourceKey mKey{};          // +0x2c
    cGZPersistResourceKey mIconKey{};      // +0x3c
    cGZPersistResourceKey mStringSetKey{}; // +0x4c
};
static_assert(sizeof(cTSBinInfo) == 0x5c, "cTSBinInfo size");
static_assert(offsetof(cTSBinInfo, mCreator) == 0x0c && offsetof(cTSBinInfo, mProduct) == 0x1c, "cTSBinInfo layout");
static_assert(offsetof(cTSBinInfo, mStringIndex) == 0x24 && offsetof(cTSBinInfo, mKey) == 0x2c, "cTSBinInfo layout");
static_assert(offsetof(cTSBinInfo, mStringSetKey) == 0x4c, "cTSBinInfo layout");

} // namespace nTSCASCore
