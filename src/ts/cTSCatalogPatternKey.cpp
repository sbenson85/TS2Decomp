#include "ts/cTSCatalogPatternKey.h"

#include "gz/cIBaseParser.h"
#include "gz/cIGZExceptionBase.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/ServiceGetters.h"
#include "rz/cRZString.h"
#include "ts/cTSCatalogInternal.h"
#include "ts/cTSProductCatalogObjects.h"
#include "ts/cTSProductPartition.h"
#include "ts/cTSProductPatternTerrain.h"
#include "ts/cTSString.h"
#include "ts/cTSStringSet.h"
#include "world/cITSPatternEntryBase.h"
#include "world/cTSCANHEntry.h"
#include "world/cTSFenceEntry.h"
#include "world/cTSProductPatternEntry.h"
#include "world/cTSRoofPatternEntry.h"
#include "world/cTSTerrainPaintEntry.h"

#include <cstdlib>

namespace tscatalog {

void __cdecl ReadCatalogFile(void *parser, const char *path)
{
    auto *const script = static_cast<nGZCommandParser::cIBaseParser *>(ParserFace(parser, 2));
    script->Reset();
    try {
        script->RunFile(path, 0);
    } catch (const cIGZExceptionBase &) {
        // A mistake in a script costs what follows it in that file.
    }
}

namespace {

// The resource types of the entries that become products.
constexpr uint32_t kPatternType = 0xcca8e925, kRoofPatternType = 0xaca8ea06, kNeighborhoodObjectType = 0x6d619378,
                   kTerrainPaintType = 0x4dcadb7e, kFenceType = 0x2cb230b8;

// An entry's texts in its string set.
constexpr uint32_t kNameText = 1, kDescriptionText = 2, kPriceText = 3;
constexpr int32_t kCurrentLanguage = -1, kDefaultLanguage = 0;

// What a pattern without a value of its own is worth to the catalogue (ApplyMaterialValue).
constexpr uint32_t kFloorMaterialValue = 0xe, kWallMaterialValue = 0x19;

// Prices of what the catalogue has no price for.
constexpr uint32_t kNoPrice = 0xffffffff, kTerrainPaintPrice = 1;

// What every kind of entry gives its product.
struct EntryFacts {
    cITSPatternEntryBase *entry;
    uint32_t group; // the key's, which orders the catalogue
    cRZString name, description;
    uint32_t price = 0;
    cRZString fileName; // the package the entry is in; empty when none has it
    float scoreScale = 1.0f, scoreBase = 0.0f;

    // The entry's interface of its kind.
    template <class Interface> cRZAutoRefCount<Interface> As() const
    {
        cRZAutoRefCount<Interface> face;
        entry->QueryInterface(Interface::kIid, face.AsPPVoid());
        return face;
    }
};

// A text of the game's string tables.
cRZString TableText(uint16_t table, uint16_t entry, uint32_t group)
{
    // cTSString is built and destroyed by hand (ts/cTSString.h).
    alignas(cTSString) uint8_t storage[sizeof(cTSString)];
    auto *const loader = reinterpret_cast<cTSString *>(storage);
    loader->Construct(table, entry, group, cTSString::kStringTableType);
    cRZString text(loader->AsInterface()->ToChar());
    loader->Destruct();
    return text;
}

void SetCommonFacts(cITSProduct &product, const EntryFacts &facts, cTSCatalog &catalog)
{
    product.SetSortValue(facts.group);
    product.SetSortsFirst(catalog.AllSegmentsOfKindOne(&product));
}

void SetScore(cITSProduct &product, const EntryFacts &facts)
{
    product.SetScoreScale(facts.scoreScale);
    product.SetScoreBase(facts.scoreBase);
}

void SetFileName(cITSProduct &product, const EntryFacts &facts)
{
    if (!facts.fileName.IsEmpty()) product.SetFileName(facts.fileName.ToChar());
}

bool IsDeprecated(const EntryFacts &facts) { return facts.entry->GetDeprecated() == 1; }
bool ShowsInCatalog(const EntryFacts &facts) { return facts.entry->GetShowInCatalog() == 1; }

// Floors and walls.
void AddPatternProduct(const EntryFacts &facts, cTSCatalog &catalog)
{
    const cRZAutoRefCount<cTSProductPattern> product(new cTSProductPattern);
    const auto entry = facts.As<cITSProductPatternEntry>();

    // Known by its guid's digits: in decimal for the first version of the entries, in hexadecimal since.
    cRZString id;
    id.Sprintf(facts.entry->GetVersion() ? "%x" : "%d", facts.entry->GetGuid());

    SetCommonFacts(*product.Get(), facts, catalog);
    product->SetPatternName(id.ToChar());
    product->SetMaterialName(entry->GetMaterial());
    product->SetPatternFileName(entry->GetFileName());
    product->SetSubsort(entry->GetSubsort());
    product->SetVisibleInCatalog(ShowsInCatalog(facts));
    product->SetCatalogText(facts.name.ToChar(), facts.description.ToChar(), facts.price);
    product->SetDeprecated(IsDeprecated(facts));
    SetScore(*product.Get(), facts);
    SetFileName(*product.Get(), facts);

    PatternType type;
    uint32_t materialValue;
    switch (facts.entry->GetPatternKind()) {
    case kPatternKindFloor:
        type = PatternType::Floor;
        materialValue = kFloorMaterialValue;
        product->SetSurfaceType(entry->GetSurfaceType());
        product->SetRoutingCost(entry->GetRoutingCost());
        break;
    case kPatternKindWall:
        type = PatternType::Wall;
        materialValue = kWallMaterialValue;
        break;
    default:
        return;
    }
    product->SetPatternType(type);
    cTSCatalog::ApplyMaterialValue(reinterpret_cast<cCatalogProduct *>(static_cast<cITSProduct *>(product.Get())), materialValue);
    // The catalogue's two pattern lists: 1 the floors, 0 the walls.
    catalog.AddPattern(type == PatternType::Floor ? 1 : 0, static_cast<cITSProductPattern *>(product.Get()));
}

void AddRoofPatternProduct(const EntryFacts &facts, cTSCatalog &catalog)
{
    const auto entry = facts.As<cITSRoofPatternEntry>();
    const cRZAutoRefCount<cTSProductRoofPattern> product(new cTSProductRoofPattern);
    SetCommonFacts(*product.Get(), facts, catalog);
    product->SetDeprecated(IsDeprecated(facts));
    product->SetCatalogText(facts.name.ToChar(), facts.description.ToChar(), facts.price);
    product->SetMayUseBump(entry->MayUseBump() == 1);
    product->SetRoofPatternId(facts.entry->GetGuid());
    product->SetTopTexture(entry->GetTopTexture());
    product->SetTopBumpTexture(entry->GetTopBumpTexture());
    product->SetUnderTexture(entry->GetUnderTexture());
    product->SetEdgesTexture(entry->GetEdgeTexture());
    product->SetTrimTexture(entry->GetTrimTexture());
    SetScore(*product.Get(), facts);
    SetFileName(*product.Get(), facts);
    catalog.AddRoofPattern(static_cast<cITSProductRoofPattern *>(product.Get()));
}

void AddNeighborhoodObjectProduct(const EntryFacts &facts, cTSCatalog &catalog)
{
    const cRZAutoRefCount<cTSProductNeighborhoodObject> product(new cTSProductNeighborhoodObject);
    const auto entry = facts.As<cITSCANHEntry>();
    SetCommonFacts(*product.Get(), facts, catalog);
    product->SetGuid(facts.entry->GetGuid());
    product->SetVisibleInCatalog(ShowsInCatalog(facts));
    product->SetAllowedInLot(entry->IsAllowedInLot() == 1);
    product->SetRemovedOnLotPlop(entry->GetRemoveOnLotPlop() == 1);
    product->SetModelName(cRZString(entry->GetModelName()));

    // A decoration without a description has a standard one.
    if (facts.description.IsEmpty())
        product->SetCatalogText(facts.name.ToChar(), TableText(0x86, 0x30, 0x7f3a262a).ToChar(), kNoPrice);
    else
        product->SetCatalogText(facts.name.ToChar(), facts.description.ToChar(), kNoPrice);

    const uint32_t surface = entry->GetPlacementSurface();
    if (surface <= static_cast<uint32_t>(NeighborhoodPlacementSurface::Any))
        product->SetPlacementSurface(static_cast<NeighborhoodPlacementSurface>(surface));

    static constexpr struct {
        const char *name;
        NeighborhoodObjectKind kind;
    } kSorts[] = {
        {"flora", NeighborhoodObjectKind::Flora},       {"stone", NeighborhoodObjectKind::Stone},
        {"landmark", NeighborhoodObjectKind::Landmark}, {"effects", NeighborhoodObjectKind::Effects},
        {"misc", NeighborhoodObjectKind::Misc},
    };
    const cRZString sort(entry->GetSort());
    for (const auto &known : kSorts) {
        if (sort.IsEqual(known.name, true)) {
            product->SetKind(known.kind);
            break;
        }
    }

    // Effects have a picture of their own; the others are drawn from their models.
    if (product->GetKind() == NeighborhoodObjectKind::Effects)
        product->SetThumbnailResource(0, entry->GetThumbnailGroup(), entry->GetThumbnailInstance());
    else
        product->SetThumbnailResource(0, 0, 0);
    product->SetAllowedOnRoad(entry->IsAllowedOnRoad() == 1);
    catalog.AddExtra(static_cast<nTSCatalogProducts::cITSProductNeighborhoodObject *>(product.Get()));
}

void AddTerrainPaintProduct(const EntryFacts &facts, cTSCatalog &catalog)
{
    const cRZAutoRefCount<cTSProductTerrainPaint> product(new cTSProductTerrainPaint);
    const auto entry = facts.As<cITSTerrainPaintEntry>();
    SetCommonFacts(*product.Get(), facts, catalog);
    product->SetBrushWidth(static_cast<float>(entry->GetBrushWidth()));
    product->SetVisibleInCatalog(ShowsInCatalog(facts));
    product->SetSoundSuffix(entry->GetSoundSuffix());
    product->SetFlags(TerrainPaintFlag::kHasSoundSuffix);
    product->SetName(entry->GetTextureName());
    SetScore(*product.Get(), facts);
    product->SetDeprecated(IsDeprecated(facts));

    // The description ends in a note of the game's.
    cRZString description(facts.description);
    description.Append("\n\n");
    description.Append(TableText(0x91, 0x15, 0x7f606c7a));
    product->SetCatalogText(facts.name.ToChar(), description.ToChar(), kTerrainPaintPrice);
    catalog.AddTerrainPaint(static_cast<nTSCatalogProducts::cITSProductTerrainPaint *>(product.Get()));
}

void AddFenceProduct(const EntryFacts &facts, cTSCatalog &catalog)
{
    const cRZAutoRefCount<cTSProductFence> product(new cTSProductFence);
    const auto entry = facts.As<cITSFenceEntry>();
    SetCommonFacts(*product.Get(), facts, catalog);
    product->SetDeprecated(IsDeprecated(facts));
    product->SetCatalogText(facts.name.ToChar(), facts.description.ToChar(), facts.price);
    product->SetVisibleInCatalog(ShowsInCatalog(facts));
    product->SetBlocksLocomotion(entry->MayWalkOver() != 1);
    product->SetPartitionId(facts.entry->GetGuid());
    product->SetRailModelName(entry->GetRailModel());
    product->SetDiagRailModelName(entry->GetDiagonalRailModel());
    product->SetPostModelName(entry->GetPostModel());
    SetScore(*product.Get(), facts);
    product->SetPostSpacing(entry->GetPostSpacing());

    const bool bearsLoad = entry->BearsLoad() != 0;
    product->SetBearsLoad(bearsLoad);
    product->SetRequiresFlatBottom(bearsLoad);
    product->SetIgnoredBySunHeight(entry->HasNoShadow() != 0);
    const bool greenhouse = entry->IsGreenhouse() != 0;
    product->SetDividesRooms(greenhouse);
    product->SetMayPlaceDiagonally(!greenhouse);
    SetFileName(*product.Get(), facts);

    if (entry->IsHalfWall())
        catalog.AddHalfWall(product.Get()); // the half wall made of this fence; it takes the object, not an interface
    else
        catalog.AddFence(static_cast<cITSProductFence *>(product.Get()), false);
}

} // namespace

void __cdecl AddPatternEntryProduct(const cGZPersistResourceKey *key, cTSCatalog *catalog)
{
    cRZAutoRefCount<cIGZPersistResourceManager> manager;
    QueryServiceInto<kPersistResourceManagerService, kPersistResourceManagerIid>(manager.AsPPVoid());

    cRZAutoRefCount<cITSPatternEntryBase> entry;
    if (!manager->GetResource(*key, cITSPatternEntryBase::kIid, entry.AsPPVoid(), 0, 0)) return;
    cRZAutoRefCount<cITSStringSet> strings;
    if (!manager->GetResource(entry->GetStringSetKey(), cITSStringSet::kIid, strings.AsPPVoid(), 0, 0)) return;

    EntryFacts facts{entry.Get(), key->group};
    facts.name = strings->GetString(kNameText, kCurrentLanguage)->ToChar();
    facts.description = strings->GetString(kDescriptionText, kCurrentLanguage)->ToChar();
    facts.price = static_cast<uint32_t>(std::atoi(strings->GetString(kPriceText, kDefaultLanguage)->ToChar()));
    if (entry->GetVersion() > 1) { // older entries have no scores
        facts.scoreScale = entry->GetNicenessMultiplier();
        facts.scoreBase = entry->GetCrapScore();
    }
    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    if (manager->FindSegmentWithKey(*key, segment.AsOut())) segment->GetPath(facts.fileName);

    switch (key->type) {
    case kPatternType: AddPatternProduct(facts, *catalog); break;
    case kRoofPatternType: AddRoofPatternProduct(facts, *catalog); break;
    case kNeighborhoodObjectType: AddNeighborhoodObjectProduct(facts, *catalog); break;
    case kTerrainPaintType: AddTerrainPaintProduct(facts, *catalog); break;
    case kFenceType: AddFenceProduct(facts, *catalog); break;
    }
}

} // namespace tscatalog
