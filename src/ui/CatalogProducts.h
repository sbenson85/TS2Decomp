#pragma once
#include "gz/cRZAutoRefCount.h"

#include <cstdint>

class cITSProduct;

// What the build and buy catalogue asks of its products (RVAs 1.18.0.187).

// Fields of an object's definition (ifaces::cITSObjectDefinition::GetField) that say where the catalogue lists it. The
// sorts are sets of bits; an object can be in several.
namespace catalog_field {
constexpr uint32_t kNeedsInventory = 0x10;  // not 0: only offered to who has it in an inventory
constexpr uint32_t kRoomSort = 0x27;
constexpr uint32_t kFunctionSort = 0x28;
constexpr uint32_t kBusinessFlags = 0x3c;   // bit 0: not for sale to a business
constexpr uint32_t kBuildSort = 0x45;
constexpr uint32_t kBuildSubsort = 0x4a;
constexpr uint32_t kFunctionSubsort = 0x5e;
constexpr uint32_t kCommunitySort = 0x64;
constexpr uint32_t kExcludedLotTypes = 0x69; // a bit for each type of lot it isn't offered on
constexpr uint32_t kGuid = 0xca;
} // namespace catalog_field

// Whether the game is in the neighbourhood, or on its way to or from it. Inline in the game (0x54d7e0, 0x7522c6).
bool IsInNeighborhood();

// 0x54d7e0 (__cdecl): whether the prices are those of the lot's business: its view is open, and not the
// neighbourhood.
bool __cdecl UsesBusinessPrices();

// 0x54c470 (__cdecl): whether the active family can pay for the product. Anything goes without an active family, and what
// costs nothing; nothing for null.
bool __cdecl CanAfford(cITSProduct *product, bool usesBusinessPrice);

// 0x54d730 (__cdecl): whether a business can buy the product; true for one that isn't an object, false for null.
bool __cdecl IsForSaleToBusinesses(cITSProduct *product);

// 0x54b0f0 / 0x54b1a0 (__cdecl): whether the catalogue of a community lot, or of a home, has a place for the product: it
// is a build object or in one of that catalogue's sorts. True for one that isn't an object.
bool __cdecl IsForCommunityLots(cITSProduct *product);
bool __cdecl IsForHomes(cITSProduct *product);

// The hook-ABI forwarder (__thiscall as __fastcall) of a counted reference's copy constructor, for the game's own vectors of
// products.
struct CatalogProductsAdapters {
    using ProductRef = cRZAutoRefCount<cITSProduct>;
    static ProductRef *__fastcall CopyProductRef(ProductRef *self, void *, const ProductRef &other); // 0x5dd982
};
