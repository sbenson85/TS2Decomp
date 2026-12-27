#pragma once
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZRefCount.h"
#include "ts/cTSFamily.h"
#include "ts/cTSShoppingToken.h"
#include "ui/cITSShoppingCart.h"

#include <cstddef>
#include <cstdint>
#include <set>

// The shopping carts of the clothing, jewelry and collar dialogs (interfaces: ui/cITSShoppingCart.h). Lane 261226g. RVAs are
// 1.18.0.187.

// cTSShoppingCartBase (0x34 bytes, the game's vtables 0xdca670 at +0 and 0xdca68c at +8): the pieces picked, for whom and at
// what price each.
class cTSShoppingCartBase : public cRZUnknown, public cITSShoppingCart {
public:
    static constexpr uint32_t kVTable = 0xdca670; // the game's
    static constexpr uint32_t kCartVTable = 0xdca68c;

    struct KeyLess {
        bool operator()(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b) const
        {
            if (a.type != b.type) return a.type < b.type;
            if (a.group != b.group) return a.group < b.group;
            if (a.resource != b.resource) return a.resource < b.resource;
            return a.instance < b.instance;
        }
    };
    using Keys = std::set<cGZPersistResourceKey, KeyLess>;

    ~cTSShoppingCartBase() noexcept override = default; // +0 slot 3, 0x47f2a0 (the scalar deleting destructor)

    bool QueryInterface(uint32_t riid, void **out) override { return cRZUnknown::QueryInterface(riid, out); } // slot 0
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }   // slot 1, folded
    uint32_t Release() override { return cRZUnknown::Release(); } // slot 2, folded

    // cITSShoppingCart (face at +8)
    void SetNeighbor(int16_t neighborId) override;                             // slot 3, 0x4800c0
    void SetPerson(cITSPerson *person) override;                               // slot 4, 0x480140
    void SetProductType(uint32_t type) override { mProductType = type; }       // slot 5, folded 0x1f9ac0
    void SetCategoryIndex(int32_t index) override { mCategoryIndex = index; }  // slot 6, folded 0x229f50
    void SetCategory(uint32_t category) override { mCategory = category; }     // slot 7, folded 0x458280
    void SetPrice(int32_t price) override { mPrice = price; }                  // slot 8, folded 0x47fc80
    void SetFlags(uint32_t mask, bool on) override;                            // slot 9, 0x480090
    bool IsEmpty() override { return mKeys.empty(); }                          // slot 10, 0x47fd80
    bool Contains(const cGZPersistResourceKey *key) override;                  // slot 12, 0x47f810
    bool IsOwned(const cGZPersistResourceKey *key) override;                   // slot 13, 0x47fd90
    bool CanAdd(const cGZPersistResourceKey *key) override;                    // slot 14, 0x47f3b0
    int32_t GetCategoryIndex() override { return mCategoryIndex; }             // slot 15, folded 0x147d00
    uint32_t GetCategory() override { return mCategory; }                      // slot 16, folded 0x15e550
    int32_t GetPrice() override { return mPrice; }                             // slot 17, folded 0x148ba0
    int32_t GetTotal() override;                                               // slot 18, 0x47fb30
    int32_t GetCount() override { return static_cast<int32_t>(mKeys.size()); } // slot 19, folded 0x149cf0
    void GetKeys(nTSCASCore::ResourceKeyVector *out) override;                 // slot 21, 0x47fad0
    int32_t GetNeighborId() override { return mNeighborId; }                   // slot 22, folded 0x46390
    uint32_t GetFamilyId() override;                                           // slot 23, 0x47fb10
    void AddKey(const cGZPersistResourceKey *key) override;                    // slot 24, 0x47f310
    bool RemoveKey(const cGZPersistResourceKey *key) override;                 // slot 25, 0x480000
    void Clear() override;                                                     // slot 26, 0x47f550

    cRZAutoRefCount<cITSFamily> mFamily; // +0x0c: the shopper's
    int32_t mNeighborId = 0;             // +0x10
    Keys mKeys;                          // +0x14
    int32_t mFunds = 0;                  // +0x1c: the family's as the shopper was set
    int32_t mPrice = 1;                  // +0x20
    int32_t mCategoryIndex = 0;          // +0x24
    uint32_t mCategory = 0;              // +0x28
    uint32_t mFlags = 0;                 // +0x2c
    uint32_t mProductType = kClothing;   // +0x30

protected:
    cTSShoppingCartBase() = default;

private:
    void SetFamily(cITSFamily *family); // and its funds
};
static_assert(offsetof(cTSShoppingCartBase, mFamily) == 0x0c);
static_assert(offsetof(cTSShoppingCartBase, mKeys) == 0x14);
static_assert(offsetof(cTSShoppingCartBase, mFunds) == 0x1c);
static_assert(offsetof(cTSShoppingCartBase, mProductType) == 0x30);
static_assert(sizeof(cTSShoppingCartBase) == 0x34);

// cTSShoppingCart (0x34 bytes, the game's vtables 0xdca700 and 0xdca71c): what a family buys. COM class 0xf1ccc548, made only by
// the factory Create.
class cTSShoppingCart : public cTSShoppingCartBase {
public:
    static constexpr uint32_t kVTable = 0xdca700; // the game's
    static constexpr uint32_t kCartVTable = 0xdca71c;

    static cITSShoppingCart *__cdecl Create(); // 0x47f9c0: the COM factory, a new one, not counted

    cTSShoppingCart() = default;
    ~cTSShoppingCart() noexcept override = default; // +0 slot 3, 0x47f220 (the scalar deleting destructor)

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x47ffa0 (+8 thunk 0x47ffdf)

    bool CanCheckOut() override { return !IsEmpty(); }        // slot 11, 0x47fd70
    int32_t GetChangedCount() override { return GetCount(); } // slot 20, 0x47fb00
    bool CheckOut() override; // slot 27, 0x47f790: the family owns the pieces from now on; false without a family
};
static_assert(sizeof(cTSShoppingCart) == 0x34);

// cTSOCLShoppingCart (0x50 bytes, the game's vtables 0xdca790, 0xdca7ac and, at +0x34, 0xdca820): what a rack in the family's
// own shop is stocked with, kept as a token in the inventory of the shop's lot. COM class 0x31d1ad09, made only by the factory
// Create.
class cTSOCLShoppingCart : public cTSShoppingCartBase, public cITSOCLShoppingCart {
public:
    static constexpr uint32_t kVTable = 0xdca790; // the game's
    static constexpr uint32_t kCartVTable = 0xdca7ac;
    static constexpr uint32_t kOCLVTable = 0xdca820;

    static cITSOCLShoppingCart *__cdecl Create(); // 0x47f870: the COM factory, a new one, not counted

    cTSOCLShoppingCart() = default;
    ~cTSOCLShoppingCart() noexcept override = default; // +0 slot 3, 0x47f190 (the scalar deleting destructor)

    bool QueryInterface(uint32_t riid, void **out) override;               // slot 0, 0x47ff40
    uint32_t AddRef() override { return cTSShoppingCartBase::AddRef(); }   // slot 1, folded
    uint32_t Release() override { return cTSShoppingCartBase::Release(); } // slot 2, folded

    // cITSShoppingCart (face at +8)
    bool CanCheckOut() override;                            // slot 11, 0x47fc90: other pieces than the rack's
    bool CanAdd(const cGZPersistResourceKey *key) override; // slot 14, 0x47f350
    int32_t GetChangedCount() override;                     // slot 20, 0x47faf0
    bool CheckOut() override; // slot 27, 0x47f560: stocks the rack; false without a shopper or an inventory

    // cITSOCLShoppingCart (face at +0x34)
    void LoadToken(int32_t index) override;                                  // slot 3, 0x47fdb0
    void LoadPlan() override;                                                // slot 4, 0x47fe20
    void SetSecondPrice(int32_t price) override { mSecondPrice = price; }    // slot 5, folded 0x20daf0
    void SetCapacity(int32_t capacity) override { mCapacity = capacity; }    // slot 6, folded 0x47fc80
    int32_t GetSecondPrice() override { return mSecondPrice; }               // slot 7, folded 0x149d00
    int32_t GetSecondTotal() override;                                       // slot 8, 0x47fb40
    const cITSShoppingCart *AsShoppingCart() const override { return this; } // slot 9, 0x47f340
    cITSShoppingCart *AsShoppingCart() override { return this; }             // slot 10, 0x47f340

    cTSShoppingToken mToken;  // +0x38: the rack's record; none for a new one
    Keys mStocked;            // +0x40: what the rack holds
    int32_t mSecondPrice = 1; // +0x48
    int32_t mCapacity = 0;    // +0x4c: for how many new pieces there is room

private:
    void LoadFromToken(cITSInventoryToken *token); // 0x47fb60
};
static_assert(offsetof(cTSOCLShoppingCart, mToken) == 0x38);
static_assert(offsetof(cTSOCLShoppingCart, mStocked) == 0x40);
static_assert(offsetof(cTSOCLShoppingCart, mSecondPrice) == 0x48);
static_assert(sizeof(cTSOCLShoppingCart) == 0x50);
