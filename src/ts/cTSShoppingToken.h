#pragma once
#include "cas/cTSMeshOverlayEntry.h" // ResourceKeyVector
#include "gz/cRZAutoRefCount.h"
#include "ts/cTSInventoryToken.h"

#include <cstddef>
#include <cstdint>

struct cGZPersistResourceKey;

// cTSShoppingToken (8 bytes, the game's vtable 0xdd3fcc): an inventory token read and written as the record of what a shop's
// rack holds: for whom, at what price, and the resource keys of the pieces. The token's own 16-bit properties hold it, the keys
// last, each as eight. It holds only a token that is such a record; a setter makes one when it holds none. Made on the stack
// and in cTSOCLShoppingCart. Lane 261226g. RVAs are 1.18.0.187.
class cTSShoppingToken {
public:
    static constexpr uint32_t kVTable = 0xdd3fcc; // the game's
    static constexpr uint32_t kGuid = 0x1085f757;

    // The products a record tells apart.
    enum Product : int16_t {
        kClothing = 1,
        kClothing2 = 2, // read as clothing, never written
        kCollars = 3,
    };

    cTSShoppingToken() = default;
    explicit cTSShoppingToken(cITSInventoryToken *token); // 0x54d950
    virtual ~cTSShoppingToken();                          // 0x54da10; slot 0, 0x54da60 (the scalar deleting destructor)
    cTSShoppingToken(const cTSShoppingToken &) = delete;
    cTSShoppingToken &operator=(const cTSShoppingToken &) = delete;

    cITSInventoryToken *Get() const { return mToken.Get(); } // folded 0x147a30
    bool IsEmpty() const { return !mToken; }                 // folded 0x54dd20
    void Set(cITSInventoryToken *token);                     // 0x54dae0
    void Clear();                                            // 0x54dac0

    // Without a token: 0, and false.
    uint16_t GetNeighborId() const;                               // 0x54dc80: the owner of the shop
    uint16_t GetProduct() const;                                  // 0x54dce0
    uint16_t GetCategoryIndex() const;                            // 0x54dca0
    uint16_t GetPrice() const;                                    // 0x54dcc0
    uint16_t GetSecondPrice() const;                              // 0x54dd00
    int32_t GetKeyCount() const;                                  // 0x54dc60
    bool GetKey(int16_t index, cGZPersistResourceKey *out) const; // 0x54db60: false, *out left alone, out of range

    void SetNeighborId(int16_t neighborId);                  // 0x54ded0
    void SetTotal(int32_t total);                            // 0x54df90
    void SetSecondTotal(int32_t total);                      // 0x54e0e0
    void SetProduct(int16_t product);                        // 0x54e080
    void SetCategory(int16_t category);                      // 0x54dd30
    void SetCategoryIndex(int16_t index);                    // 0x54df30
    void SetPrice(int16_t price);                            // 0x54e020
    void SetSecondPrice(int16_t price);                      // 0x54e170
    void SetKeys(const nTSCASCore::ResourceKeyVector &keys); // 0x54dd90: in place of those it has

private:
    uint16_t Property(int16_t property) const;
    void SetProperty(int16_t property, int16_t value);
    void SetAmount(int16_t property, int32_t amount);
    void MakeToken(); // unless it holds one

    cRZAutoRefCount<cITSInventoryToken> mToken; // +0x04
};
static_assert(sizeof(cTSShoppingToken) == 8);
