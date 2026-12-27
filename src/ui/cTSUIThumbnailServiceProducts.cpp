// cTSUIThumbnailService: the pictures of the catalogue's products (slots 40..42; lane 261222zv).
//
// A product is asked for the interface of one kind after another until it has one; that kind says which picture shows it.
// The three slots ask for the kinds they know, each in its own order.
#include "ui/cTSUIThumbnailServiceProducts.h"
#include "rz/StringKeyParser.h"
#include "ui/cTSUIThumbnailService.h"

using namespace thumbproduct;

namespace {

constexpr uint32_t kFloorPattern = 1, kWallPattern = 2; // cIPatternProduct::PatternType
// Kinds that show a picture of their own.
constexpr uint32_t kOwnPictureDeck = 5;               // cIDeckFoundationEntry::PartKey
constexpr uint32_t kOwnPictureNeighborhoodObject = 3; // NeighborhoodObjectProduct::Kind

// The product as `Face`, or null when it is of another kind.
template <class Face> cRZAutoRefCount<Face> As(cIContentProduct *product, uint32_t iid = Face::kInterfaceId)
{
    cRZAutoRefCount<Face> face;
    product->QueryInterface(iid, face.AsPPVoid());
    return face;
}

// A picture's id has two words: the low one is the resource key's instance, the high one its resource. Numbers fill the
// low word (a signed one is extended); a name gives a hash for each.
template <class Named> uint64_t NameId(const cRZAutoRefCount<Named> &product)
{
    const uint64_t resource = StringKeyParser::Crc24(product->GetKey(), true);
    return resource << 32 | StringKeyParser::Crc32(product->GetKey(), true);
}
uint32_t Instance(uint64_t id) { return static_cast<uint32_t>(id); }
uint32_t Resource(uint64_t id) { return static_cast<uint32_t>(id >> 32); }

} // namespace

bool cTSUIThumbnailService::GetScaledProductThumbnail(cIProductMaterial *material, uint32_t width, uint32_t height,
                                                      uint32_t iid, void **out, bool useCache)
{
    if (!material) return false;
    if (mContext) mContext->SetProduct(material);
    auto *const product = static_cast<cIContentProduct *>(material);
    const auto own = [&](uint32_t variant) {
        return LoadScaledProductThumbnail(product, variant, width, height, iid, out);
    };
    const auto stored = [&](uint32_t type, uint64_t id) {
        return GetScaledThumbnail(type, mProductGroup, Instance(id), Resource(id), width, height, iid, out, useCache);
    };

    if (const auto object = As<ObjectProduct>(product))
        return RenderScaledSelectorThumbnail(object->GetSelector(), width, height, iid, out, useCache, 0);
    if (const auto pattern = As<cIPatternProduct>(product, kPatternProductIid)) {
        switch (pattern->PatternType()) {
        case kFloorPattern: return stored(kFloorPatternType, NameId(pattern));
        case kWallPattern: return stored(kWallPatternType, NameId(pattern));
        default: return false;
        }
    }
    if (const auto brush = As<TerrainSculptBrushProduct>(product)) return own(0);
    if (const auto paint = As<TerrainPaintProduct>(product)) return stored(kTerrainPaintType, NameId(paint));
    if (const auto fence = As<cIFenceProduct>(product)) return stored(kFenceType, fence->PartKey());
    if (const auto arch = As<FenceArchProduct>(product)) return stored(kFenceArchType, arch->PartKey());
    if (const auto deck = As<DeckFoundationProduct>(product))
        return deck->PartKey() == kOwnPictureDeck ? own(0) : stored(kDeckFoundationType, deck->GetKey());
    if (const auto awning = As<AwningProduct>(product)) return stored(kAwningType, awning->AwningKey());
    if (const auto stairs = As<ModularStairsProduct>(product)) return stored(kModularStairsType, stairs->GetKey());
    if (const auto wall = As<WallProduct>(product)) return own(wall->PictureVariant());
    if (const auto roof = As<RoofProduct>(product)) return own(0) || stored(kRoofType, roof->RoofKey());
    if (const auto pattern = As<cIRoofPatternProduct>(product, kRoofPatternProductIid))
        return stored(kRoofPatternType, static_cast<int32_t>(pattern->RoofPatternKey()));
    if (const auto fireplace = As<FireplaceProduct>(product)) return stored(kFireplaceType, fireplace->FireplaceKey());
    if (const auto tool = As<UserToolProduct>(product)) return own(0);
    if (const auto decoration = As<NeighborhoodObjectProduct>(product)) {
        if (decoration->Kind() == kOwnPictureNeighborhoodObject) return own(0);
        return GetScaledThumbnail(kNeighborhoodObjectType, mNeighborhoodObjectGroup, decoration->GetKey(), 0, width, height,
                                  iid, out, useCache);
    }
    return false;
}

// ORIGINAL-BUG: 0x728d95 knows no awnings, and asks for a stored picture of every deck, also of the kind that shows its own.
// GetScaledProductThumbnail (0x728316) has both.
bool cTSUIThumbnailService::GetProductThumbnail(cIProductMaterial *material, uint32_t iid, void **out)
{
    if (!material) return false;
    if (mContext) mContext->SetProduct(material);
    auto *const product = static_cast<cIContentProduct *>(material);
    const auto own = [&](uint32_t variant) { return LoadProductThumbnail(product, variant, iid, out); };
    const auto stored = [&](uint32_t type, uint64_t id) {
        return GetThumbnail(type, mProductGroup, Instance(id), Resource(id), iid, out, 0, nullptr);
    };

    if (const auto object = As<ObjectProduct>(product)) return RenderSelectorThumbnail(object->GetSelector(), iid, out, 0);
    if (const auto pattern = As<cIPatternProduct>(product, kPatternProductIid)) {
        switch (pattern->PatternType()) {
        case kFloorPattern: return stored(kFloorPatternType, NameId(pattern));
        case kWallPattern: return stored(kWallPatternType, NameId(pattern));
        default: return false;
        }
    }
    if (const auto brush = As<TerrainSculptBrushProduct>(product)) return own(0);
    if (const auto paint = As<TerrainPaintProduct>(product)) return stored(kTerrainPaintType, NameId(paint));
    if (const auto fence = As<cIFenceProduct>(product)) return stored(kFenceType, fence->PartKey());
    if (const auto arch = As<FenceArchProduct>(product)) return stored(kFenceArchType, arch->PartKey());
    if (const auto deck = As<DeckFoundationProduct>(product)) return stored(kDeckFoundationType, deck->GetKey());
    if (const auto stairs = As<ModularStairsProduct>(product)) return stored(kModularStairsType, stairs->GetKey());
    if (const auto wall = As<WallProduct>(product)) return own(wall->PictureVariant());
    if (const auto roof = As<RoofProduct>(product)) return own(0) || stored(kRoofType, roof->RoofKey());
    if (const auto pattern = As<cIRoofPatternProduct>(product, kRoofPatternProductIid))
        return stored(kRoofPatternType, static_cast<int32_t>(pattern->RoofPatternKey()));
    if (const auto fireplace = As<FireplaceProduct>(product)) return stored(kFireplaceType, fireplace->FireplaceKey());
    if (const auto tool = As<UserToolProduct>(product)) return own(0);
    if (const auto decoration = As<NeighborhoodObjectProduct>(product)) {
        if (decoration->Kind() == kOwnPictureNeighborhoodObject) return own(0);
        return GetThumbnail(kNeighborhoodObjectType, mNeighborhoodObjectGroup, decoration->GetKey(), 0, iid, out, 0, nullptr);
    }
    return false;
}

// Kinds that only show a picture of their own have none to remove.
bool cTSUIThumbnailService::RemoveProductThumbnail(cIProductMaterial *material)
{
    if (!material) return false;
    auto *const product = static_cast<cIContentProduct *>(material);
    const auto remove = [&](uint32_t type, uint64_t id) {
        return RemoveThumbnail(type, mProductGroup, Instance(id), Resource(id));
    };

    if (const auto object = As<ObjectProduct>(product)) return RemoveObjectThumbnail(object->GetSelector(), nullptr, nullptr);
    if (const auto pattern = As<cIPatternProduct>(product, kPatternProductIid)) {
        switch (pattern->PatternType()) {
        case kFloorPattern: return remove(kFloorPatternType, NameId(pattern));
        case kWallPattern: return remove(kWallPatternType, NameId(pattern));
        default: return false;
        }
    }
    if (const auto paint = As<TerrainPaintProduct>(product)) return remove(kTerrainPaintType, NameId(paint));
    if (const auto fence = As<cIFenceProduct>(product)) return remove(kFenceType, fence->PartKey());
    if (const auto arch = As<FenceArchProduct>(product)) return remove(kFenceArchType, arch->PartKey());
    if (const auto deck = As<DeckFoundationProduct>(product)) return remove(kDeckFoundationType, deck->GetKey());
    if (const auto stairs = As<ModularStairsProduct>(product)) return remove(kModularStairsType, stairs->GetKey());
    if (const auto roof = As<RoofProduct>(product)) return remove(kRoofType, roof->RoofKey());
    if (const auto pattern = As<cIRoofPatternProduct>(product, kRoofPatternProductIid))
        return remove(kRoofPatternType, static_cast<int32_t>(pattern->RoofPatternKey()));
    if (const auto fireplace = As<FireplaceProduct>(product)) return remove(kFireplaceType, fireplace->FireplaceKey());
    if (const auto decoration = As<NeighborhoodObjectProduct>(product))
        return RemoveThumbnail(kNeighborhoodObjectType, mNeighborhoodObjectGroup, decoration->GetKey(), 0);
    if (const auto awning = As<AwningProduct>(product)) return remove(kAwningType, awning->AwningKey());
    return false;
}

// ---- the game's vtable slots -----------------------------------------------------------------------------------------

bool __fastcall cTSUIThumbnailServiceAdapters::GetScaledProductThumbnail(Face *face, void *, cIProductMaterial *product,
                                                                         uint32_t width, uint32_t height, uint32_t iid,
                                                                         void **out, bool useCache)
{
    return static_cast<Service *>(face)->Service::GetScaledProductThumbnail(product, width, height, iid, out, useCache);
}

bool __fastcall cTSUIThumbnailServiceAdapters::GetProductThumbnail(Face *face, void *, cIProductMaterial *product,
                                                                   uint32_t iid, void **out)
{
    return static_cast<Service *>(face)->Service::GetProductThumbnail(product, iid, out);
}

bool __fastcall cTSUIThumbnailServiceAdapters::RemoveProductThumbnail(Face *face, void *, cIProductMaterial *product)
{
    return static_cast<Service *>(face)->Service::RemoveProductThumbnail(product);
}
