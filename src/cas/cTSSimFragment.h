#pragma once
#include "cas/cTSMeshOverlayEntry.h" // ResourceKeyVector
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPropertySet.h"

#include <cstddef>
#include <cstdint>

class cIGZPersistDBSegment;

// nTSCASCore::cTSSimFragment (0x74 bytes, vtable 0xe8ad90, /O2, RVAs 1.18.0.187): files one object (an outfit, a skin
// entry, a lot's object) in one bin (cas/cTSBinInfo.h) of a Create-a-Sim or lot collection catalogue: the bin's key, the
// object's key, its icon and name, who made it and where it sorts. A resource of record type 0x0c560f39 ("BINX"), stored
// as a string-keyed property set.
//
// Standalone shape (docs/standalone-shape.md). The game builds fragments in cTSBinInfoFactory::CreateInstanceByType
// (0xb89520), in cTSBinCatalog::RenumberLayer (0xb8aee0), both ours, and in Create, whose address cTSCASCOMDirector
// registers: every fragment carries our vtable and no slot needs a hook.
namespace nTSCASCore {

// nTSCASCore::cITSSimFragment (iid 0x0c560f33): the fragment's interface, after the persist resource's twelve slots.
class cITSSimFragment : public cIGZPersistResource {
public:
    static constexpr uint32_t kInterfaceId = 0x0c560f33;

    virtual void SetIconKey(const cGZPersistResourceKey &key) = 0;      // slot 12
    virtual const cGZPersistResourceKey &GetIconKey() = 0;              // slot 13
    virtual void SetStringSetKey(const cGZPersistResourceKey &key) = 0; // slot 14
    virtual const cGZPersistResourceKey &GetStringSetKey() = 0;         // slot 15
    virtual void SetStringIndex(uint16_t index) = 0;                    // slot 16: the name's entry in the string set
    virtual uint16_t GetStringIndex() = 0;                              // slot 17
    virtual void SetBinKey(const cGZPersistResourceKey &key) = 0;       // slot 18
    virtual const cGZPersistResourceKey &GetBinKey() = 0;               // slot 19
    virtual void SetObjectKey(const cGZPersistResourceKey &key) = 0;    // slot 20: another object has another product
    virtual const cGZPersistResourceKey &GetObjectKey() = 0;            // slot 21
    virtual void SetCreator(const cGZPersistResourceKey &creator) = 0;  // slot 22
    virtual const cGZPersistResourceKey &GetCreator() = 0;              // slot 23: zero for the game's own fragments
    virtual void SetSortIndex(int32_t index) = 0;                       // slot 24
    virtual int32_t GetSortIndex() = 0;                                 // slot 25
    virtual void SetProduct(uint16_t product) = 0;                      // slot 26
    virtual uint16_t GetProduct() = 0;                                  // slot 27: the object's, asked of it when not known
    // Resource keys are stored as indices into `keyList`, the record's own list; without one every index is 0.
    virtual void SaveToPropertySet(cIGZPropertySetString *set, ResourceKeyVector *keyList) = 0; // slot 28
    virtual void LoadFromPropertySet(cIGZPropertySetString *set, const ResourceKeyVector *keyList,
                                     cIGZPersistDBSegment *segment) = 0; // slot 29
};

class cTSSimFragment : public cITSSimFragment {
public:
    static constexpr uint32_t kVTable = 0xe8ad90;
    static constexpr uint16_t kNoProduct = 0xffff;

    static cTSSimFragment *__cdecl Create(); // 0xb8b2f0

    cTSSimFragment(); // 0xb86ea0
    // 0xb871d0. Not virtual in the original: Release destroys the fragment as this class (no class derives from it).
    ~cTSSimFragment();
    cTSSimFragment(const cTSSimFragment &) = delete;
    cTSSimFragment &operator=(const cTSSimFragment &) = delete;

    // cIGZUnknown
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0xb8dd80
    uint32_t AddRef() override;                              // slot 1, folded 0x148fb0
    uint32_t Release() override;                             // slot 2, 0xb8fd90

    // cIGZPersistResource: the fragment's own key (all folded with other classes' accessors)
    cGZPersistResourceKey GetKey() override;                // slot 3, 0x147790
    bool SetKey(const cGZPersistResourceKey &key) override; // slot 4, 0x47d420
    uint32_t GetType() override;                            // slot 5, 0x149cf0
    uint32_t GetGroup() override;                           // slot 6, 0x149d00
    uint32_t GetInstance() override;                        // slot 7, 0x148ba0
    bool SetType(uint32_t type) override;                   // slot 8, 0x1eec40
    bool SetGroup(uint32_t group) override;                 // slot 9, 0x47d410
    bool SetInstance(uint32_t instance) override;           // slot 10, 0x1f5270
    uint32_t GetRefCount() override;                        // slot 11, 0x147a30

    // cITSSimFragment
    void SetIconKey(const cGZPersistResourceKey &key) override;      // slot 12, folded 0xb81cb0
    const cGZPersistResourceKey &GetIconKey() override;              // slot 13, folded 0x1758b0
    void SetStringSetKey(const cGZPersistResourceKey &key) override; // slot 14, folded 0xb90930
    const cGZPersistResourceKey &GetStringSetKey() override;         // slot 15, folded 0x1c6e40
    void SetStringIndex(uint16_t index) override;                    // slot 16, 0xb90910
    uint16_t GetStringIndex() override;                              // slot 17, 0xb90a40
    void SetBinKey(const cGZPersistResourceKey &key) override;       // slot 18, 0xb90780
    const cGZPersistResourceKey &GetBinKey() override;               // slot 19, folded 0x1c8800
    void SetObjectKey(const cGZPersistResourceKey &key) override;    // slot 20, 0xb907f0
    const cGZPersistResourceKey &GetObjectKey() override;            // slot 21, folded 0x60abb0
    void SetCreator(const cGZPersistResourceKey &creator) override;  // slot 22, 0xb907a0
    const cGZPersistResourceKey &GetCreator() override;              // slot 23, folded 0x208280
    void SetSortIndex(int32_t index) override;                       // slot 24, folded 0x14a260
    int32_t GetSortIndex() override;                                 // slot 25, folded 0x46390
    void SetProduct(uint16_t product) override;                      // slot 26, 0xb90900
    uint16_t GetProduct() override;                                  // slot 27, 0xb8dce0
    void SaveToPropertySet(cIGZPropertySetString *set, ResourceKeyVector *keyList) override; // slot 28, 0xb8a400
    void LoadFromPropertySet(cIGZPropertySetString *set, const ResourceKeyVector *keyList,
                             cIGZPersistDBSegment *segment) override; // slot 29, 0xb8ed20

    // 0xb90d60: the product of the object itself; none when it can't be loaded or has none to tell.
    void LookUpProduct();

    uint32_t mRefCount = 0;                // +0x04
    int32_t mSortIndex = 0;                // +0x08
    uint16_t mProduct = kNoProduct;        // +0x0c
    bool mProductUnknown = true;           // +0x0e  GetProduct has to look it up
    cGZPersistResourceKey mKey{};          // +0x10
    cGZPersistResourceKey mIconKey{};      // +0x20
    cGZPersistResourceKey mStringSetKey{}; // +0x30
    cGZPersistResourceKey mBinKey{};       // +0x40
    cGZPersistResourceKey mObjectKey{};    // +0x50
    cGZPersistResourceKey mCreator{};      // +0x60
    uint16_t mStringIndex = 0;             // +0x70
};
static_assert(sizeof(cTSSimFragment) == 0x74, "cTSSimFragment size");
static_assert(offsetof(cTSSimFragment, mSortIndex) == 0x08 && offsetof(cTSSimFragment, mProduct) == 0x0c, "cTSSimFragment layout");
static_assert(offsetof(cTSSimFragment, mProductUnknown) == 0x0e && offsetof(cTSSimFragment, mKey) == 0x10, "cTSSimFragment layout");
static_assert(offsetof(cTSSimFragment, mIconKey) == 0x20 && offsetof(cTSSimFragment, mStringSetKey) == 0x30, "cTSSimFragment layout");
static_assert(offsetof(cTSSimFragment, mBinKey) == 0x40 && offsetof(cTSSimFragment, mObjectKey) == 0x50, "cTSSimFragment layout");
static_assert(offsetof(cTSSimFragment, mCreator) == 0x60 && offsetof(cTSSimFragment, mStringIndex) == 0x70, "cTSSimFragment layout");

} // namespace nTSCASCore
