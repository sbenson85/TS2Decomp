#pragma once
#include "cas/cTSMeshOverlayEntry.h" // ResourceKeyVector
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cITSPerson;

// What a Sim is about to buy in a shop and what it costs (iid 0xd1ccc541, 28 slots): the clothes of the clothing dialog, the
// jewelry or the pets' collars of theirs. Two classes answer it (ts/cTSShoppingCart.h): cTSShoppingCart sells to a family,
// cTSOCLShoppingCart ("own a clothing line") stocks a rack of the family's own shop.
class cITSShoppingCart : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xd1ccc541;
    static constexpr uint32_t kSimCartClassId = 0xf1ccc548;
    static constexpr uint32_t kBusinessCartClassId = 0x31d1ad09;
    static constexpr uint32_t kFlagIgnoreFunds = 1;

    enum ProductType : uint32_t {
        kClothing = 0,
        kCollars = 1,
    };

    virtual void SetNeighbor(int16_t neighborId) = 0;               // slot 3: the shopper, whose family pays
    virtual void SetPerson(cITSPerson *person) = 0;                 // slot 4: the same, for a Sim on the lot
    virtual void SetProductType(uint32_t type) = 0;                 // slot 5: a ProductType
    virtual void SetCategoryIndex(int32_t index) = 0;               // slot 6
    virtual void SetCategory(uint32_t category) = 0;                // slot 7: one outfit category bit
    virtual void SetPrice(int32_t price) = 0;                       // slot 8: of one piece
    virtual void SetFlags(uint32_t mask, bool on) = 0;              // slot 9
    virtual bool IsEmpty() = 0;                                     // slot 10
    virtual bool CanCheckOut() = 0;                                 // slot 11
    virtual bool Contains(const cGZPersistResourceKey *key) = 0;    // slot 12
    virtual bool IsOwned(const cGZPersistResourceKey *key) = 0;     // slot 13
    virtual bool CanAdd(const cGZPersistResourceKey *key) = 0;      // slot 14
    virtual int32_t GetCategoryIndex() = 0;                         // slot 15
    virtual uint32_t GetCategory() = 0;                             // slot 16
    virtual int32_t GetPrice() = 0;                                 // slot 17
    virtual int32_t GetTotal() = 0;                                 // slot 18
    virtual int32_t GetCount() = 0;                                 // slot 19
    virtual int32_t GetChangedCount() = 0;                          // slot 20: against what was there already
    virtual void GetKeys(nTSCASCore::ResourceKeyVector *out) = 0;   // slot 21
    virtual int32_t GetNeighborId() = 0;                            // slot 22
    virtual uint32_t GetFamilyId() = 0;                             // slot 23: 0 without one
    virtual void AddKey(const cGZPersistResourceKey *key) = 0;      // slot 24: if CanAdd says so
    virtual bool RemoveKey(const cGZPersistResourceKey *key) = 0;   // slot 25: whether it was there
    virtual void Clear() = 0;                                       // slot 26
    virtual bool CheckOut() = 0;                                    // slot 27: pays for them and hands them over
};

// The business's cart (cITSOCLShoppingCart, iid 0xf1d1b6bf, 11 slots). What a rack holds is a token in the inventory of the
// shop's lot (ts/cTSShoppingToken.h).
class cITSOCLShoppingCart : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xf1d1b6bf;

    virtual void LoadToken(int32_t index) = 0;                // slot 3: what the lot's token with this number holds
    virtual void LoadPlan() = 0;                              // slot 4: what the rack with these prices already holds
    virtual void SetSecondPrice(int32_t price) = 0;           // slot 5
    virtual void SetCapacity(int32_t capacity) = 0;           // slot 6: how many new pieces there is room for
    virtual int32_t GetSecondPrice() = 0;                     // slot 7
    virtual int32_t GetSecondTotal() = 0;                     // slot 8
    virtual const cITSShoppingCart *AsShoppingCart() const = 0; // slot 9
    virtual cITSShoppingCart *AsShoppingCart() = 0;           // slot 10
};
