// What cTSWinProcCatalog (src/ui/cTSWinProcCatalog.h) shows: the products of the catalogue by kind and by sort. Built /O1
// as the game's.
#include "ui/cTSWinProcCatalog.h"

#include "app/AppInit.h" // IsOptionSet
#include "game/vtable.h"
#include "ifaces/cITSObjectDefinition.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters2.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSProductBuildStructures.h"
#include "ts/cITSProductCatalogObjects.h"
#include "ts/cITSProductPartition.h"
#include "ts/cITSProductPatternTerrain.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSObjectSelector.h"
#include "ui/BoolSettings.h"
#include "ui/CatalogProducts.h"
#include "ui/RoofTypes.h"
#include "ui/cTSUICollectionsSupport.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailFactoryBuildScene.h" // IsMansardToDiagonalRoofType

#include <cstring>

using ifaces::cITSObjectDefinition;
using nTSCatalogProducts::cITSProductNeighborhoodObject;

namespace {

// The build sorts and their subsorts (catalog_field::kBuildSort, kBuildSubsort).
enum BuildSort : uint32_t { kGeneral = 1, kGarden = 4, kOpenings = 8 };
enum GeneralSubsort : uint32_t {
    kColumns = 8,
    kStairs = 0x20,
    kPoolObjects = 0x40,
    kTallColumns = 0x100,
    kArches = 0x200,
    kDriveways = 0x400,
    kElevators = 0x800,
    kArchitectural = 0x1000,
};
enum GardenSubsort : uint32_t { kTrees = 1, kShrubs = 2, kFlowers = 4, kGardenObjects = 0x10 };
enum OpeningsSubsort : uint32_t {
    kDoors = 1,
    kTallWindows = 2,
    kWindows = 4,
    kGates = 8,
    kArchways = 0x10,
    kTallDoors = 0x100,
};

// The user tools the catalogue offers as products.
constexpr uint32_t kWaterTool = 0x8b71a04c;               // cTSUserToolWater (0x75100e asks for it)
constexpr uint32_t kTerrainBrushTool = 0xaae62c5b;

// cITSCatalog's types of pattern.
constexpr uint32_t kWallPattern = 0;
constexpr uint32_t kFloorPattern = 1;
constexpr const char *kAllPatterns = "all"; // instead of a subsort

// The variants of a wall that are only offered with the application's option 6.
// UNKNOWN: how these two differ from the first (0x751633 leaves them out unless the application was started with option
// 6).
constexpr uint32_t kUnidentifiedWallVariant2 = 2;
constexpr uint32_t kUnidentifiedWallVariant3 = 3;
constexpr uint32_t kOptionAllWalls = 6;

constexpr uint16_t kInventoryKey = 1; // of an object's entry, for cITSInventory::FindEntry
constexpr uint32_t kLotTypeMask = 31;

cITSCatalog *Catalog() { return TSGlobals() ? TSGlobals()->GetCatalog() : nullptr; }

// Hands `visit` each object of the catalogue with its definition, until it answers true; whether it did.
template <class Visit> bool AnyObject(Visit visit)
{
    cITSCatalog *const catalog = Catalog();
    const auto count = catalog ? static_cast<int32_t>(catalog->GetObjectCount()) : 0;
    for (int32_t i = 0; i < count; ++i) {
        auto *const object = static_cast<cITSProductObject *>(catalog->GetObjectAt(i));
        cITSObjectSelector *const selector = object ? object->GetSelector() : nullptr;
        cITSObjectDefinition *const definition = selector ? selector->GetDefinition() : nullptr;
        if (definition && visit(object, definition)) return true;
    }
    return false;
}

// The objects with one of the bits `mSort` in a field of their definition and, unless `mSubsort` is 0, one of those in
// another.
struct SortFilter {
    uint32_t mSortField;
    uint32_t mSort;
    uint32_t mSubsortField;
    uint32_t mSubsort;

    bool Takes(cITSObjectDefinition *definition) const
    {
        return (definition->GetField(mSortField) & mSort) != 0 &&
               (mSubsort == 0 || (definition->GetField(mSubsortField) & mSubsort) != 0);
    }
};

SortFilter BuildFilter(uint32_t sort, uint32_t subsort)
{
    return {catalog_field::kBuildSort, sort, catalog_field::kBuildSubsort, subsort};
}
SortFilter RoomFilter(uint32_t room, uint32_t function)
{
    return {catalog_field::kRoomSort, room, catalog_field::kFunctionSort, function};
}
SortFilter CommunityFilter(uint32_t sort, uint32_t function)
{
    return {catalog_field::kCommunitySort, sort, catalog_field::kFunctionSort, function};
}
SortFilter FunctionFilter(uint32_t sort, uint32_t subsort)
{
    return {catalog_field::kFunctionSort, sort, catalog_field::kFunctionSubsort, subsort};
}

// The subsort of the patterns of a kind, null for a kind that isn't one of patterns.
const char *WallSubsortOf(CatalogKind kind)
{
    switch (kind) {
    case CatalogKind::BrickWalls: return "brick";
    case CatalogKind::MasonryWalls: return "masonry";
    case CatalogKind::SidingWalls: return "siding";
    case CatalogKind::PouredWalls: return "poured";
    case CatalogKind::PaintWalls: return "paint";
    case CatalogKind::WallpaperWalls: return "wallpaper";
    case CatalogKind::TileWalls: return "tile";
    case CatalogKind::PanelingWalls: return "paneling";
    case CatalogKind::OtherWalls: return "other";
    default: return nullptr;
    }
}
const char *FloorSubsortOf(CatalogKind kind)
{
    switch (kind) {
    case CatalogKind::StoneFloors: return "stone";
    case CatalogKind::BrickFloors: return "brick";
    case CatalogKind::WoodFloors: return "wood";
    case CatalogKind::CarpetFloors: return "carpet";
    case CatalogKind::LinoleumFloors: return "lino";
    case CatalogKind::TileFloors: return "tile";
    case CatalogKind::PouredFloors: return "poured";
    case CatalogKind::OtherFloors: return "other";
    default: return nullptr;
    }
}

bool IsInSubsort(cITSProductPattern *pattern, const char *subsort)
{
    return std::strcmp(subsort, pattern->GetSubsort()) == 0 || std::strcmp(subsort, kAllPatterns) == 0;
}

} // namespace

// ---- adding products -------------------------------------------------------------------------------------------------

void cTSWinProcCatalog::AddProduct(cITSProduct *product)
{
    if (!product || !product->IsVisibleInCatalog() || product->IsDeprecated()) return;
    if (product->SortsFirst() && !mAllowsCustomContent) return;
    mProducts.emplace_back(product);
}

void cTSWinProcCatalog::AddUserTool(uint32_t toolClass)
{
    if (cITSCatalog *const catalog = Catalog())
        AddProduct(static_cast<cITSProductUserToolProxy *>(catalog->FindUserTool(toolClass)));
}

template <class Product, class Filter>
void cTSWinProcCatalog::AddProducts(uint32_t (cITSCatalog::*count)(), void *(cITSCatalog::*at)(uint32_t), Filter takes)
{
    cITSCatalog *const catalog = Catalog();
    if (!catalog) return;
    const auto total = static_cast<int32_t>((catalog->*count)());
    for (int32_t i = 0; i < total; ++i) {
        auto *const product = static_cast<Product *>((catalog->*at)(i));
        if (takes(product)) AddProduct(product);
    }
}

template <class Product>
void cTSWinProcCatalog::AddProducts(uint32_t (cITSCatalog::*count)(), void *(cITSCatalog::*at)(uint32_t))
{
    AddProducts<Product>(count, at, [](Product *) { return true; });
}

template <class Filter> void cTSWinProcCatalog::AddObjects(Filter takes)
{
    AnyObject([this, takes](cITSProductObject *object, cITSObjectDefinition *definition) {
        if (takes(definition)) AddProduct(object);
        return false;
    });
}

void cTSWinProcCatalog::AddPatterns(uint32_t type, const char *subsort)
{
    cITSCatalog *const catalog = Catalog();
    if (!catalog) return;
    const auto count = static_cast<int32_t>(catalog->GetPatternCount(type));
    for (int32_t i = 0; i < count; ++i) {
        auto *const pattern = static_cast<cITSProductPattern *>(catalog->GetPatternAt(type, i));
        if (IsInSubsort(pattern, subsort)) AddProduct(pattern);
    }
}

// ---- by kind ---------------------------------------------------------------------------------------------------------

void cTSWinProcCatalog::ShowKind(CatalogKind kind)
{
    mCollection = nullptr;
    mProducts.clear();
    SetFlags(kFlagRowMajor, true);
    mIsFilling = true;
    cITSWinProcCatalog *const catalog = this;
    switch (kind) {
    case CatalogKind::Walls:
        SetFlags(kFlagRowMajor, false);
        ShowWalls();
        break;
    case CatalogKind::WallPatterns: ShowWallPatterns(kAllPatterns); break;
    case CatalogKind::Fireplaces: ShowFireplaces(); break;
    case CatalogKind::FloorPatterns: ShowFloorPatterns(kAllPatterns); break;
    case CatalogKind::Doors: catalog->ShowBuildSort(kOpenings, kDoors); break;
    case CatalogKind::Roofs: ShowBasicRoofs(); break;
    case CatalogKind::DecksAndFoundations:
        SetFlags(kFlagRowMajor, false);
        ShowDecksAndFoundations();
        break;
    case CatalogKind::TerrainPaints: ShowTerrainPaints(); break;
    case CatalogKind::Water: AddUserTool(kWaterTool); break;
    case CatalogKind::TerrainBrushes:
        AddUserTool(kTerrainBrushTool);
        ShowTerrainBrushes();
        break;
    case CatalogKind::MansardToDiagonalRoofs: ShowMansardToDiagonalRoofs(); break;
    case CatalogKind::RoofPatterns: ShowRoofPatterns(); break;
    case CatalogKind::StairObjects: catalog->ShowBuildSort(kGeneral, kStairs); break;
    case CatalogKind::ModularStairs: ShowModularStairs(); break;
    case CatalogKind::FencesAndArches:
        ShowFences();
        ShowFenceArches();
        break;
    case CatalogKind::Columns: catalog->ShowBuildSort(kGeneral, kColumns); break;
    case CatalogKind::TallWindows: catalog->ShowBuildSort(kOpenings, kTallWindows); break;
    case CatalogKind::Windows: catalog->ShowBuildSort(kOpenings, kWindows); break;
    case CatalogKind::Gates: catalog->ShowBuildSort(kOpenings, kGates); break;
    case CatalogKind::Archways: catalog->ShowBuildSort(kOpenings, kArchways); break;
    case CatalogKind::DoorsAndWindows:
        for (const uint32_t subsort : {kDoors, kTallWindows, kWindows, kArchways, kTallDoors})
            catalog->ShowBuildSort(kOpenings, subsort);
        break;
    case CatalogKind::Trees: catalog->ShowBuildSort(kGarden, kTrees); break;
    case CatalogKind::Shrubs: catalog->ShowBuildSort(kGarden, kShrubs); break;
    case CatalogKind::Flowers: catalog->ShowBuildSort(kGarden, kFlowers); break;
    case CatalogKind::Garden: catalog->ShowBuildSort(kGarden, 0); break;
    case CatalogKind::BrickWalls:
    case CatalogKind::MasonryWalls:
    case CatalogKind::SidingWalls:
    case CatalogKind::PouredWalls:
    case CatalogKind::PaintWalls:
    case CatalogKind::WallpaperWalls:
    case CatalogKind::TileWalls:
    case CatalogKind::PanelingWalls:
    case CatalogKind::OtherWalls: ShowWallPatterns(WallSubsortOf(kind)); break;
    case CatalogKind::StoneFloors:
    case CatalogKind::BrickFloors:
    case CatalogKind::WoodFloors:
    case CatalogKind::CarpetFloors:
    case CatalogKind::LinoleumFloors:
    case CatalogKind::TileFloors:
    case CatalogKind::PouredFloors:
    case CatalogKind::OtherFloors: ShowFloorPatterns(FloorSubsortOf(kind)); break;
    case CatalogKind::Pools:
        ShowPools();
        catalog->ShowBuildSort(kGeneral, kPoolObjects);
        break;
    case CatalogKind::TallColumns: catalog->ShowBuildSort(kGeneral, kTallColumns); break;
    case CatalogKind::ArchObjects: catalog->ShowBuildSort(kGeneral, kArches); break;
    case CatalogKind::TallDoors: catalog->ShowBuildSort(kOpenings, kTallDoors); break;
    case CatalogKind::HalfWalls: ShowHalfWalls(); break;
    case CatalogKind::Driveways: catalog->ShowBuildSort(kGeneral, kDriveways); break;
    case CatalogKind::Elevators: catalog->ShowBuildSort(kGeneral, kElevators); break;
    case CatalogKind::Awnings: ShowAwnings(); break;
    case CatalogKind::ApartmentTools: ShowApartmentTools(); break;
    case CatalogKind::ArchitecturalObjects: catalog->ShowBuildSort(kGeneral, kArchitectural); break;
    case CatalogKind::NeighborhoodFlora: ShowNeighborhoodObjects(NeighborhoodObjectKind::Flora); break;
    case CatalogKind::NeighborhoodStone: ShowNeighborhoodObjects(NeighborhoodObjectKind::Stone); break;
    case CatalogKind::NeighborhoodLandmarks: ShowNeighborhoodObjects(NeighborhoodObjectKind::Landmark); break;
    case CatalogKind::NeighborhoodEffects: ShowNeighborhoodObjects(NeighborhoodObjectKind::Effects); break;
    case CatalogKind::NeighborhoodMisc: ShowNeighborhoodObjects(NeighborhoodObjectKind::Misc); break;
    default: break;
    }
    mIsFilling = false;
    Refresh();
}

void cTSWinProcCatalog::ShowWalls()
{
    AddProducts<cITSProductWall>(&cITSCatalog::GetWallCount, &cITSCatalog::GetWallAt, [](cITSProductWall *wall) {
        const uint32_t variant = wall->GetVariant();
        return (variant != kUnidentifiedWallVariant2 && variant != kUnidentifiedWallVariant3) ||
               static_cast<uint8_t>(appinit::IsOptionSet(kOptionAllWalls)) != 0;
    });
    Refresh();
}

void cTSWinProcCatalog::ShowHalfWalls()
{
    AddProducts<cITSProductHalfWall>(&cITSCatalog::GetHalfWallCount, &cITSCatalog::GetHalfWallAt);
    Refresh();
}

void cTSWinProcCatalog::ShowFences()
{
    AddProducts<cITSProductFence>(&cITSCatalog::GetFenceCount, &cITSCatalog::GetFenceAt,
                                  [](cITSProductFence *fence) { return !fence->DividesRooms(); });
    Refresh();
}

void cTSWinProcCatalog::ShowFenceArches()
{
    AddProducts<cITSProductFenceArch>(&cITSCatalog::GetFenceArchCount, &cITSCatalog::GetFenceArchAt);
    Refresh();
}

void cTSWinProcCatalog::ShowDecksAndFoundations()
{
    AddProducts<cITSProductDeckFoundation>(
        &cITSCatalog::GetDeckFoundationCount, &cITSCatalog::GetDeckFoundationAt,
        [](cITSProductDeckFoundation *deck) { return deck->GetKind() != DeckKind::Pool; });
    Refresh();
}

void cTSWinProcCatalog::ShowPools()
{
    AddProducts<cITSProductDeckFoundation>(
        &cITSCatalog::GetDeckFoundationCount, &cITSCatalog::GetDeckFoundationAt,
        [](cITSProductDeckFoundation *deck) { return deck->GetKind() == DeckKind::Pool; });
    Refresh();
}

void cTSWinProcCatalog::ShowModularStairs()
{
    AddProducts<cITSProductModularStairs>(&cITSCatalog::GetStairsCount, &cITSCatalog::GetStairsAt);
    Refresh();
}

void cTSWinProcCatalog::ShowFireplaces()
{
    AddProducts<cITSProductFireplace>(&cITSCatalog::GetFireplaceCount, &cITSCatalog::GetFireplaceAt);
    Refresh();
}

void cTSWinProcCatalog::ShowAwnings()
{
    AddProducts<cITSProductAwning>(&cITSCatalog::GetAwningCount, &cITSCatalog::GetAwningAt);
    Refresh();
}

void cTSWinProcCatalog::ShowBasicRoofs()
{
    AddProducts<cITSProductRoof>(&cITSCatalog::GetRoofCount, &cITSCatalog::GetRoofAt, [](cITSProductRoof *roof) {
        return IsBasicRoofType(roof->GetRoofId()) && !IsApartmentRoofType(roof->GetRoofId());
    });
    Refresh();
}

void cTSWinProcCatalog::ShowMansardToDiagonalRoofs()
{
    AddProducts<cITSProductRoof>(&cITSCatalog::GetRoofCount, &cITSCatalog::GetRoofAt, [](cITSProductRoof *roof) {
        return thumbscene::IsMansardToDiagonalRoofType(static_cast<int32_t>(roof->GetRoofId()));
    });
    Refresh();
}

void cTSWinProcCatalog::ShowRoofPatterns()
{
    AddProducts<cITSProductRoofPattern>(&cITSCatalog::GetRoofPatternCount, &cITSCatalog::GetRoofPatternAt);
    Refresh();
}

void cTSWinProcCatalog::ShowTerrainPaints()
{
    AddProducts<nTSCatalogProducts::cITSProductTerrainPaint>(&cITSCatalog::GetTerrainPaintCount, &cITSCatalog::GetTerrainPaintAt);
    Refresh();
}

void cTSWinProcCatalog::ShowTerrainBrushes()
{
    AddProducts<cITSProductTerrainSculptBrush>(&cITSCatalog::GetTerrainBrushCount, &cITSCatalog::GetTerrainBrushAt);
    Refresh();
}

void cTSWinProcCatalog::ShowWallPatterns(const char *subsort)
{
    AddPatterns(kWallPattern, subsort);
    Refresh();
}

void cTSWinProcCatalog::ShowFloorPatterns(const char *subsort)
{
    AddPatterns(kFloorPattern, subsort);
    Refresh();
}

void cTSWinProcCatalog::ShowNeighborhoodObjects(NeighborhoodObjectKind kind)
{
    AddProducts<cITSProductNeighborhoodObject>(
        &cITSCatalog::GetExtraCount, &cITSCatalog::GetExtraAt,
        [kind](cITSProductNeighborhoodObject *object) { return object->GetKind() == kind; });
    Refresh();
}

// The garden's objects and, on the lot of an apartment building itself, the fences that divide rooms and the roofs for it.
void cTSWinProcCatalog::ShowApartmentTools()
{
    if (!Catalog()) return;
    const bool isBusiness = UsesBusinessPrices();
    static_cast<cITSWinProcCatalog *>(this)->ShowBuildSort(kGarden, kGardenObjects);
    bool isDisabledInApartment = false;
    bool isDisabledOnBaseLot = false;
    ReadBoolSetting("aptSubLotSpecificToolsDisabled", &isDisabledInApartment);
    ReadBoolSetting("aptBaseLotSpecificToolsDisabled", &isDisabledOnBaseLot);
    if (isBusiness || isDisabledInApartment || isDisabledOnBaseLot) return;
    AddProducts<cITSProductFence>(&cITSCatalog::GetFenceCount, &cITSCatalog::GetFenceAt,
                                  [](cITSProductFence *fence) { return fence->DividesRooms(); });
    AddProducts<cITSProductRoof>(&cITSCatalog::GetRoofCount, &cITSCatalog::GetRoofAt,
                                 [](cITSProductRoof *roof) { return IsApartmentRoofType(roof->GetRoofId()); });
}

bool cTSWinProcCatalog::HasKind(CatalogKind kind)
{
    const char *const subsort = WallSubsortOf(kind);
    cITSCatalog *const catalog = subsort ? Catalog() : nullptr;
    const auto count = catalog ? static_cast<int32_t>(catalog->GetPatternCount(kWallPattern)) : 0;
    for (int32_t i = 0; i < count; ++i) {
        if (IsInSubsort(static_cast<cITSProductPattern *>(catalog->GetPatternAt(kWallPattern, i)), subsort)) return true;
    }
    return false;
}

// ---- by sort ---------------------------------------------------------------------------------------------------------

// Whether the family may have the object: some are only for who has one in the lot's or the neighbourhood's inventory.
bool cTSWinProcCatalog::IsUnlocked(cITSObjectDefinition *definition)
{
    if (!definition) return false;
    if (definition->GetField(catalog_field::kNeedsInventory) == 0) return true;
    if (!mLotInventory) return false;
    const auto guid = static_cast<uint32_t>(definition->GetField(catalog_field::kGuid));
    return mLotInventory->FindEntry(guid, kInventoryKey) != mLotInventory->EntriesEnd() ||
           mNeighborhoodInventory->FindEntry(guid, kInventoryKey) != mNeighborhoodInventory->EntriesEnd();
}

bool cTSWinProcCatalog::IsOffered(cITSObjectDefinition *definition)
{
    if (!IsUnlocked(definition)) return false;
    const uint32_t lotType = As<cITSGameStateController>(GetGameStateController())->CurrentLot()->GetLotType();
    return (definition->GetField(catalog_field::kExcludedLotTypes) & (1 << (lotType & kLotTypeMask))) == 0;
}

// The sorts by function leave out what has no room sort. For a community lot they have what is in one of its sorts as
// well, and only that unless the lot is run as a business.
bool cTSWinProcCatalog::IsInFunctionSort(cITSObjectDefinition *definition, uint32_t sort, uint32_t subsort,
                                         bool isBusiness)
{
    const bool isInRoomSort = definition->GetField(catalog_field::kRoomSort) != 0;
    const bool isForThisCommunityLot =
        mIsForCommunityLot && definition->GetField(catalog_field::kCommunitySort) != 0;
    if (!isInRoomSort && !isForThisCommunityLot) return false;
    if (mIsForCommunityLot && !isBusiness && !isForThisCommunityLot) return false;
    return FunctionFilter(sort, subsort).Takes(definition) && IsOffered(definition);
}

void cTSWinProcCatalog::ShowFunctionSort(uint32_t sort, uint32_t subsort)
{
    mCollection = nullptr;
    mProducts.clear();
    const bool isBusiness = UsesBusinessPrices();
    AddObjects([=, this](cITSObjectDefinition *definition) {
        return IsInFunctionSort(definition, sort, subsort, isBusiness);
    });
    Refresh();
}

void cTSWinProcCatalog::ShowBuildSort(uint32_t sort, uint32_t subsort)
{
    mCollection = nullptr;
    if (!mIsFilling) mProducts.clear();
    AddObjects([filter = BuildFilter(sort, subsort), this](cITSObjectDefinition *definition) {
        return IsOffered(definition) && filter.Takes(definition);
    });
    Refresh();
}

void cTSWinProcCatalog::ShowRoomSort(uint32_t room, uint32_t function)
{
    mCollection = nullptr;
    mProducts.clear();
    AddObjects([filter = RoomFilter(room, function), this](cITSObjectDefinition *definition) {
        return filter.Takes(definition) && IsOffered(definition);
    });
    Refresh();
}

void cTSWinProcCatalog::ShowCommunitySort(uint32_t sort, uint32_t function)
{
    mCollection = nullptr;
    mProducts.clear();
    AddObjects([filter = CommunityFilter(sort, function), this](cITSObjectDefinition *definition) {
        return filter.Takes(definition) && IsOffered(definition);
    });
    Refresh();
}

bool cTSWinProcCatalog::HasFunctionSort(uint32_t sort, uint32_t subsort)
{
    const bool isBusiness = UsesBusinessPrices();
    return AnyObject([=, this](cITSProductObject *, cITSObjectDefinition *definition) {
        return IsInFunctionSort(definition, sort, subsort, isBusiness);
    });
}

bool cTSWinProcCatalog::HasRoomSort(uint32_t room, uint32_t function)
{
    return AnyObject([filter = RoomFilter(room, function), this](cITSProductObject *, cITSObjectDefinition *definition) {
        return filter.Takes(definition) && IsOffered(definition);
    });
}

bool cTSWinProcCatalog::HasCommunitySort(uint32_t sort, uint32_t function)
{
    return AnyObject(
        [filter = CommunityFilter(sort, function), this](cITSProductObject *, cITSObjectDefinition *definition) {
            return filter.Takes(definition) && IsOffered(definition);
        });
}

// Unlike ShowBuildSort, whether the objects are offered on this lot doesn't matter here.
bool cTSWinProcCatalog::HasBuildSort(uint32_t sort, uint32_t subsort)
{
    return AnyObject([filter = BuildFilter(sort, subsort)](cITSProductObject *, cITSObjectDefinition *definition) {
        return filter.Takes(definition);
    });
}

// ---- a collection ----------------------------------------------------------------------------------------------------

void cTSWinProcCatalog::ShowCollection(cIGZUnknown *collection)
{
    mCollection = collection;
    mProducts.clear();
    cITSUIServiceManager *const services = GetUIServiceManager();
    auto *const collections = services ? static_cast<cITSUICollectionsSupport *>(services->GetService7()) : nullptr;
    if (!collections) return;
    if (const nTSCASCore::BinList *const items = collections->GetCollectionItemsPtr(collection)) {
        for (const nTSCASCore::BinRef &item : *items) {
            if (!item) continue;
            const CollectionItemId *const id = static_cast<cITSCollectionFragment *>(item.Get())->GetItemId();
            if (cITSProductBase *const product = collections->FindProductForItemId(id))
                AddProduct(As<cITSProduct>(product));
        }
    }
    Refresh();
}
