// What the build and buy catalogue asks of its products (src/ui/CatalogProducts.h). Built /O2 as the game's.
#include "ui/CatalogProducts.h"

#include "game/vtable.h" // As
#include "ifaces/cITSFamily.h"
#include "ifaces/cITSObjectDefinition.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters2.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSProduct.h"
#include "ts/cTSCustomContentSupportProducts.h" // cIObjectProduct
#include "ts/cTSGameStateController.h"          // the modes
#include "ts/cTSObjectSelector.h"
#include "ts/cTSSimulator.h"
#include "ts/TSNeighborhoodHelpers.h" // PriceForLotBusiness
#include "ui/RewardProducts.h"        // ObjectProductOf
#include "ui/cTSMainToolbar.h"

#include <new>

namespace {

constexpr int32_t kBusinessView = 2; // cITSMainToolbar::SeasonView
constexpr int32_t kNotForBusinesses = 1; // of catalog_field::kBusinessFlags

cITSGameStateController *GameState() { return As<cITSGameStateController>(GetGameStateController()); }

// Null unless the product is an object with a definition.
ifaces::cITSObjectDefinition *DefinitionOf(const cRZAutoRefCount<cIObjectProduct> &object)
{
    cITSObjectSelector *const selector = object ? object->GetSelector() : nullptr;
    return selector ? selector->GetDefinition() : nullptr;
}

bool IsListedIn(cITSProduct *product, uint32_t sortField)
{
    const cRZAutoRefCount<cIObjectProduct> object = ObjectProductOf(product);
    ifaces::cITSObjectDefinition *const definition = DefinitionOf(object);
    return !definition || definition->GetField(catalog_field::kBuildSort) != 0 || definition->GetField(sortField) != 0;
}

} // namespace

bool IsInNeighborhood()
{
    cITSGameStateController *const state = GameState();
    if (!state) return false;
    switch (state->GetModeId()) {
    case cTSGameStateController::kModeStartup:
    case cTSGameStateController::kModeEnteringNeighborhood:
    case cTSGameStateController::kModeNeighborhood:
    case cTSGameStateController::kModeLeavingNeighborhood: return true;
    default: return false;
    }
}

bool __cdecl UsesBusinessPrices()
{
    return !IsInNeighborhood() && static_cast<cITSMainToolbar *>(GetCachedSingletonB())->SeasonView() == kBusinessView;
}

bool __cdecl CanAfford(cITSProduct *product, bool usesBusinessPrice)
{
    if (!product) return false;
    if (GameState() && !GameState()->GetActiveFamily()) return true;
    auto price = static_cast<int32_t>(product->GetPrice());
    if (price < 1) return true;
    auto *const simulator = static_cast<cITSSimulator *>(GetCachedSimulator());
    if (!simulator) return false;
    if (usesBusinessPrice) price = PriceForLotBusiness(price);
    if (auto *const state = TSGlobals()->GetGameStateController()) {
        if (ifaces::cITSFamily *const family = As<cITSGameStateController>(state)->GetActiveFamily())
            price = family->ScaleByLotModifiers(price);
    }
    return price <= simulator->GetFamilyFunds();
}

bool __cdecl IsForSaleToBusinesses(cITSProduct *product)
{
    if (!product) return false;
    const cRZAutoRefCount<cIObjectProduct> object = ObjectProductOf(product);
    ifaces::cITSObjectDefinition *const definition = DefinitionOf(object);
    return !definition || (definition->GetWordField(catalog_field::kBusinessFlags) & kNotForBusinesses) == 0;
}

bool __cdecl IsForCommunityLots(cITSProduct *product) { return IsListedIn(product, catalog_field::kCommunitySort); }

bool __cdecl IsForHomes(cITSProduct *product) { return IsListedIn(product, catalog_field::kRoomSort); }

CatalogProductsAdapters::ProductRef *__fastcall CatalogProductsAdapters::CopyProductRef(ProductRef *self, void *,
                                                                                       const ProductRef &other)
{
    return ::new (self) ProductRef(other);
}
