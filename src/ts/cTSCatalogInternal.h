#pragma once
#include "game/vtable.h"
#include "ifaces/cITSPersistSystem.h"
#include "rz/ServiceGetters.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSContentRegistry.h"
#include "ifaces/cITSCatalogDefinition.h"
#include "ifaces/cITSCatalogDefinitionResource.h"
#include "ifaces/cITSCatalogDefinitionTable.h"
#include "ifaces/cITSCatalogExtra.h"
#include "ifaces/cITSCatalogFireplace.h"
#include "ifaces/cITSCatalogHalfWall.h"
#include "ifaces/cITSCatalogObject.h"
#include "ifaces/cITSCatalogParser.h"
#include "ifaces/cITSCatalogParserSession.h"
#include "ifaces/cITSCatalogRoof.h"
#include "ifaces/cITSCatalogTerrainBrush.h"
#include "ifaces/cITSCatalogTerrainPaint.h"
#include "ifaces/cITSCatalogUserTool.h"
#include "ifaces/cITSPersistDBSegment.h"
#include "ifaces/cITSProductAwning.h"
#include "ts/cITSCatalogProduct.h"
#include "world/WorldCatalog.h"

#include <algorithm>
#include <cstdint>
#include <cstring>

// What cTSCatalog.cpp (the core) and cTSCatalogLoad.cpp (loading) share: how a product's faces are reached, the keys the faces
// give, and the two sorts. Not for other files: the catalogue's callers use its cITSCatalog interface.

namespace tscatalog {

// A void * the game hands in (a slot argument or a fresh allocation) as the product it is.
inline cCatalogProduct *Product(void *pointer) { return static_cast<cCatalogProduct *>(pointer); }

// Face `index` of a product: its virtual base table pointer is at +4 and the faces are at +4 + vbtable[index].
// Resource parsers keep the pointer at +8 instead (ParserFace).
inline cCatalogProduct *Face(const cCatalogProduct *product, int index)
{
    const void *vbptrSlot = reinterpret_cast<const uint8_t *>(product) + 4;
    const void *vbtable = *static_cast<const void *const *>(vbptrSlot);
    const uint8_t *face = static_cast<const uint8_t *>(vbptrSlot) + static_cast<const int32_t *>(vbtable)[index];
    return reinterpret_cast<cCatalogProduct *>(const_cast<uint8_t *>(face));
}
inline void *ParserFace(const void *parser, int index)
{
    const void *vbptrSlot = static_cast<const uint8_t *>(parser) + 8;
    const void *vbtable = *static_cast<const void *const *>(vbptrSlot);
    return const_cast<uint8_t *>(static_cast<const uint8_t *>(vbptrSlot) + static_cast<const int32_t *>(vbtable)[index]);
}

// The same face, or null for a null product (the original's null-checked conversion).
inline cCatalogProduct *FaceOrNull(const cCatalogProduct *product, int index) { return product ? Face(product, index) : nullptr; }

// Face 1 of a product: its cIGZUnknown, which counts the references.
inline cIGZUnknown *CountedFace(const cCatalogProduct *product) { return As<cIGZUnknown>(Face(product, 1)); }

// The identity face's key (face 3 slot 2): a product's guid, or its name text for patterns and terrain paints.
inline uint32_t GuidOf(const cCatalogProduct *product) { return As<cIProductIdentity<uint32_t>>(Face(product, 3))->GetKey(); }
inline const char *NameOf(const cCatalogProduct *product) { return As<cIProductIdentity<const char *>>(Face(product, 3))->GetKey(); }
// The wall-part face's key (face 4 slot 23).
inline uint32_t PartKeyOf(const cCatalogProduct *product) { return As<cIWallPartEntry>(Face(product, 4))->PartKey(); }

// The persist system service the catalogue registers its factory with and asks for segments (0xb390c0), and the segment
// service that knows the segments' names (0xb38fb0).
inline ifaces::cITSPersistSystem *CatalogService()
{
    return As<ifaces::cITSPersistSystem>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
}
inline cITSContentRegistry *SegmentService()
{
    return As<cITSContentRegistry>(CachedServiceGetter<ts2_rva_10faf80, 0x0dc7057a, 0xcdb467ae>());
}

// The sort the loaders and slots 80 / 88 use (comparator 0xc0fb75): the products' material face (null for none), its sort key,
// signed. std::sort hands it the face-2 conversion of each element, b's first. The original dereferences the faces without a
// null check (0xc0fb75): the products it sorts always have a material face.
inline bool SortKeyLess(const ProductRef &a, const ProductRef &b)
{
    auto *faceB = As<cIProductMaterial>(FaceOrNull(b.Get(), 2));
    auto *faceA = As<cIProductMaterial>(FaceOrNull(a.Get(), 2));
    const int32_t keyA = faceA->SortKey();
    return keyA < faceB->SortKey();
}
inline void SortByKey(ProductVector &products)
{
    if (products.size() > 2) std::sort(products.begin(), products.end(), SortKeyLess);
}

// The pattern order (comparator 0xc143ab): _stricmp of the ordering names, b's name read first.
inline bool NameLess(const cCatalogProduct *a, const cCatalogProduct *b)
{
    const char *nameB = As<cIPatternProduct>(b)->OrderingName();
    const char *nameA = As<cIPatternProduct>(a)->OrderingName();
    return _stricmp(nameA, nameB) < 0;
}

// A product in a map, or null when the key is not there.
template <typename Map, typename Key> cCatalogProduct *FindIn(Map &map, const Key &key)
{
    auto it = map.find(key);
    return it == map.end() ? nullptr : it->second.Get();
}

} // namespace tscatalog
