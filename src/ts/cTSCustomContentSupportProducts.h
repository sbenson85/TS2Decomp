#pragma once
// The catalogue products cTSCustomContentSupport looks at when the player removes custom content (slots 22 and 24) and when it
// lists what a lot is built of (slot 13), as its callers and cITSCatalog hand them over (ts/cITSCatalogProduct.h
// has the ones other code already uses).
#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/GameAllocator.h" // GZServiceAllocator
#include "ts/cITSCatalogProduct.h"

#include <cstdint>
#include <set>

class cIGZPersistDBSegment;
class cITSObjectSelector;

using SelectorSet = std::set<cITSObjectSelector *, std::less<cITSObjectSelector *>, GZServiceAllocator<cITSObjectSelector *>>;

// The object definitions (cITSGlobals::GetObjectDefTable, a cTSObjectFolder) as cTSCustomContentSupport calls them.
class ObjectDefinitionsLeadView : public padslots::PadAfter<cIGZUnknown, 18> {
public:
    // slot 21: of a definition that is one piece of a larger object, the lead piece's; null for others
    virtual cITSObjectSelector *FindLead(cITSObjectSelector *selector) = 0;
};
class ObjectDefinitionsSegmentView : public padslots::PadAfter<ObjectDefinitionsLeadView, 4> {
public:
    // slot 26: the selectors of the definitions in the package, loaded from it
    virtual void AddDefinitionsFrom(cIGZPersistDBSegment *package, SelectorSet *added) = 0;
    virtual bool RemoveDefinition(cITSObjectSelector *selector) = 0; // slot 27
};
class ObjectDefinitionsView : public padslots::PadAfter<ObjectDefinitionsSegmentView, 27> {
public:
    // slot 55: the selectors of the definitions with this resource group
    virtual void GetDefinitionsOfGroup(uint32_t group, SelectorSet *found) = 0;
};

// The field of an object's definition (cITSObjectDefinition::GetField) that marks what the game itself puts in every lot.
constexpr uint32_t kGlobalSimObjectField = 0x2a;

// A product by its material face, which is also how it is asked for its other interfaces: the face the custom content
// service is given, the catalogue looks segments up by and the removed set holds.
class cIContentProduct : public cIProductMaterial, public virtual cIGZUnknown {};

// An object product.
// ts/cITSProductCatalogObjects.h has the whole interface (cITSProductObject): slot 0 sets the selector. Slot 23
// (0x390be0) calls slot 1.
class cIObjectProduct : public virtual cIGZUnknown, public virtual cIContentProduct {
public:
    static constexpr uint32_t kInterfaceId = 0x69da3f9f;
    virtual void UnidentifiedObjectSlot0() = 0;
    virtual cITSObjectSelector *GetSelector() = 0; // of the definition it sells
};

// A fence, whose wall part key is what the world stores its fences by.
// ts/cITSProductPartition.h has the whole interface (cITSProductFence, 12 slots of its own); slots 22 and 24
// (0x390400, 0x397730) reach only the faces.
class cIFenceProduct : public virtual cIGZUnknown,
                       public virtual cIContentProduct,
                       public virtual cIProductIdentity<uint32_t>,
                       public virtual cIWallPartEntry {
public:
    static constexpr uint32_t kInterfaceId = 0xaad51b06;
    virtual void SetRailModelName(const char *name) = 0;
};

// A half wall (cITSCatalog::FindHalfWallByKey), which has a fence of its own on top (0x399331 reaches it).
// ts/cITSProductPartition.h has the whole interfaces (cITSProductHalfWall, whose wall face is cITSProductWall); slot
// 13 (0x398a30) reaches only the faces.
class cIHalfWallFace {
public:
    virtual void SetDefaultPatternName(const char *name) = 0;
};
class cIHalfWallProduct : public virtual cIGZUnknown,
                          public virtual cIContentProduct,
                          public virtual cIProductIdentity<uint32_t>,
                          public virtual cIWallPartEntry,
                          public virtual cIHalfWallFace,
                          public virtual cIFenceProduct {
public:
    virtual void UnidentifiedHalfWallSlot0() = 0;
};

// A fence arch (cITSCatalog::FindFenceArchByKey) and a terrain paint (FindTerrainPaint) by the faces those answer.
class cIFenceArchProduct : public cIFenceArchFace, public virtual cIGZUnknown, public virtual cIContentProduct {};
class cITerrainPaintProduct : public cITSProductTerrainPaint, public virtual cIContentProduct {};

// A neighbourhood decoration (cITSCatalog::FindExtra).
// ts/cITSProductCatalogObjects.h has the whole interface (cITSProductNeighborhoodObject, 14 slots of its own); slot
// 24 (0x397730) only hands it on to the occupant manager and the catalogue.
class cIExtraProduct : public virtual cIGZUnknown {
public:
    static constexpr uint32_t kInterfaceId = 0x2c649910;
    virtual void SetKind(uint32_t kind) = 0;
};

constexpr uint32_t kPatternProductIid = 0xe9da450e;      // cIPatternProduct
constexpr uint32_t kRoofPatternProductIid = 0xcbd7624f;  // cIRoofPatternProduct
constexpr uint32_t kTerrainPaintProductIid = 0x8b8d69b7; // cITSProductTerrainPaint

// Counted products in address order.
struct ProductAddressLess {
    template <class Product>
    bool operator()(const cRZAutoRefCount<Product> &a, const cRZAutoRefCount<Product> &b) const
    {
        return a.Get() < b.Get();
    }
};

// The products slot 24 removed, for its caller to take off the screen (nodes from the allocator service: insert 0x38da20,
// _Erase_tree 0x38ccf0).
using ContentProductRef = cRZAutoRefCount<cIContentProduct>;
using ContentProductSet = std::set<ContentProductRef, ProductAddressLess, GZServiceAllocator<ContentProductRef>>;
static_assert(sizeof(ContentProductSet) == 8, "MSVC 14.40 set");
