#pragma once
// The catalogue's products as their users reach them (see the layout note on cITSCatalog, ts/cTSCatalog.h): each has its
// own table at +0, a virtual base table pointer at +4, and the faces below as virtual bases in this order (cIGZUnknown,
// the material face, the identity face).
#include <cstdint>

#include "gz/cIGZUnknown.h"
#include "world/WorldCatalog.h" // cIWallPartEntry

// Its placeholders have names of their own: a product face declaring the same name would override this one instead of
// getting a slot in its own table.
// Named from what the catalogue (cTSCatalog) does with the value, TENTATIVE; slot 28 is cProxyManager's (0x81cc10, 0x81c030).
class cIProductMaterial {
public:
    virtual void SetSideValues(uint32_t a, uint32_t b, uint32_t c) = 0; // slot 0
    virtual void UnidentifiedMaterialSlot1() = 0;
    virtual void UnidentifiedMaterialSlot2() = 0;
    virtual void UnidentifiedMaterialSlot3() = 0;
    virtual void UnidentifiedMaterialSlot4() = 0;
    virtual void UnidentifiedMaterialSlot5() = 0;
    virtual void UnidentifiedMaterialSlot6() = 0;
    virtual void SetKindOneFlag(uint32_t flag) = 0; // slot 7
    virtual void UnidentifiedMaterialSlot8() = 0;
    virtual void SetMaterialValue(uint32_t value) = 0; // slot 9
    virtual void UnidentifiedMaterialSlot10() = 0;
    virtual void UnidentifiedMaterialSlot11() = 0;
    virtual void UnidentifiedMaterialSlot12() = 0;
    virtual void NoteNamedMaterial() = 0; // slot 13
    virtual void UnidentifiedMaterialSlot14() = 0;
    virtual void SetObjectSortValue(uint32_t value) = 0; // slot 15
    virtual void SetFireplaceValue(uint32_t value) = 0; // slot 16
    virtual void UnidentifiedMaterialSlot17() = 0;
    virtual void UnidentifiedMaterialSlot18() = 0;
    virtual void UnidentifiedMaterialSlot19() = 0;
    virtual int32_t SortKey() = 0; // slot 20
    virtual float ScoreScale() = 0; // slot 21 (TENTATIVE): 0x7df140 scales SortKey() by it
    virtual float ScoreBase() = 0;  // slot 22 (TENTATIVE): 0x7df140 reports it beside the scaled key
    virtual void UnidentifiedMaterialSlot23() = 0;
    virtual void UnidentifiedMaterialSlot24() = 0;
    virtual void UnidentifiedMaterialSlot25() = 0;
    virtual bool GetSideValues(uint32_t side, uint32_t *a, uint32_t *b, uint32_t *c) = 0; // slot 26
    virtual void UnidentifiedMaterialSlot27() = 0;
    // slot 28: the product stands in for one that is not installed (cProxyManager replaces a pattern that says so).
    virtual bool IsSubstitute() = 0;
    virtual bool SortsFirst() = 0; // slot 29: the catalogue lists it before the others
    virtual void UnidentifiedMaterialSlot30() = 0;
    virtual const char *GetMaterialName() = 0; // slot 31
    virtual void UnidentifiedMaterialSlot32() = 0;
    virtual void UnidentifiedMaterialSlot33() = 0;
    virtual bool GetResource(uint32_t *resource) = 0; // slot 34
};

// Key is the value other things refer to the product by: a number, or for floor and wall patterns a name.
// ts/cITSProduct.h and ts/cITSProductPatternTerrain.h have the whole interfaces (cITSProduct32BitGUID,
// cITSProductStringID): slot 0 takes the key too, a number or a name.
template <class Key> class cIProductIdentity {
public:
    virtual void SetId(uint32_t id) = 0;      // slot 0
    virtual void SetDefaultKey(Key key) = 0;  // slot 1
    virtual Key GetKey() = 0;                 // slot 2
    virtual Key GetDefaultKey() = 0;          // slot 3: the product to use where this one is missing
    virtual bool HasOwnDefault() = 0;         // slot 4
};

// A floor or wall pattern (cITSCatalog::FindPattern).
// cITSProductPattern (ts/cITSProductPatternTerrain.h) is the whole interface: slots 0-5 set what slots 6-11 answer.
class cIPatternProduct : public virtual cIGZUnknown,
                         public virtual cIProductMaterial,
                         public virtual cIProductIdentity<const char *> {
public:
    virtual void UnidentifiedSlot0() = 0;
    virtual void UnidentifiedSlot1() = 0;
    virtual void UnidentifiedSlot2() = 0;
    virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;
    virtual void UnidentifiedSlot5() = 0;
    virtual uint32_t PatternType() = 0; // slot 6: the kind the catalogue counts by (TENTATIVE)
    virtual const char *PatternName() = 0; // slot 7: the name the world stores
    virtual const char *MaterialName() = 0; // slot 8: the surface material the floor is drawn with
    virtual const char *DisplayName() = 0; // slot 9: the name the world's tile query reports (empty for none) (TENTATIVE)
    virtual float RouteCost() = 0; // slot 10: tile route cost queried by WorldLotQueries::GetTileRouteCost (0x7df240)
    virtual const char *OrderingName() = 0; // slot 11: the text the catalogue sorts patterns by (TENTATIVE)
};

// A roof pattern (cITSCatalog::FindRoofPattern).
// cITSProductRoofPattern (ts/cITSProductCatalogObjects.h) is the whole interface: slots 0-6 set what slots 7-13
// answer.
class cIRoofPatternProduct : public virtual cIGZUnknown,
                             public virtual cIProductMaterial,
                             public virtual cIProductIdentity<uint32_t> {
public:
    virtual void UnidentifiedSlot0() = 0;
    virtual void UnidentifiedSlot1() = 0;
    virtual void UnidentifiedSlot2() = 0;
    virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;
    virtual void UnidentifiedSlot5() = 0;
    virtual void UnidentifiedSlot6() = 0;
    virtual uint32_t RoofPatternKey() = 0; // slot 7: the key the catalogue files it under (TENTATIVE)
    virtual const char *TopTexture() = 0;          // slot 8
    virtual const char *TopNormalMapTexture() = 0; // slot 9: null when it has none
    virtual bool IsTopNormalMapEnabled() = 0;      // slot 10
    virtual const char *UnderTexture() = 0;        // slot 11
    virtual const char *EdgesTexture() = 0;        // slot 12
    virtual const char *TrimTexture() = 0;         // slot 13
};

// A wall part (cITSCatalog::FindWallPartByKey).
// cITSProductPartition (ts/cITSProductPartition.h) is the whole interface; none of its slots past cIWallPartEntry's
// is called through this one.
class cIWallPartProduct : public cIWallPartEntry,
                          public virtual cIGZUnknown,
                          public virtual cIProductMaterial,
                          public virtual cIProductIdentity<uint32_t> {};

// A deck foundation part (cITSCatalog::FindDeckFoundationByKey).
// cITSProductDeckFoundation (ts/cITSProductBuildStructures.h) is the whole interface; callers through this view and its
// cIDeckFoundationEntry base use slots 10-13 (cTSCatalogLoad.cpp, cTSCatalog.cpp, 0x7ddeb0, WorldCatalog) and
// cIProductMaterial::SortKey (slot 20).
class cIDeckFoundationProduct : public cIDeckFoundationEntry,
                                public virtual cIGZUnknown,
                                public virtual cIProductMaterial,
                                public virtual cIProductIdentity<uint32_t> {};

// What a wall part answers for interface kInterfaceId: the pattern its new walls get on both sides.
// It is cITSProductWall (ts/cITSProductPartition.h), whose slots 0 and 1 set the pattern and the thickness;
// ApplyWallParts (0x81c350) calls only slot 2.
class cIWallPatternDefault : public virtual cIGZUnknown {
public:
    static constexpr uint32_t kInterfaceId = 0x09da4246;
    virtual void UnidentifiedSlot0() = 0;
    virtual void UnidentifiedSlot1() = 0;
    virtual const char *DefaultPatternName() = 0; // slot 2
};

// A catalogue terrain paint as cITSCatalog::GetTerrainPaintAt / FindTerrainPaint answer it: cTSProductTerrainPaint's
// cITSProductTerrainPaint face (vtable 0xe92cb0, the product + 396).
// nTSCatalogProducts::cITSProductTerrainPaint (ts/cITSProductPatternTerrain.h) is the whole interface: slots 0-3 set
// the name, sound suffix, brush width and flags, 5 and 6 answer the suffix and the width. The world terrain
// (0x804870) and the terrain's paint materials (0x296920) call 4 and 7.
class cITSProductTerrainPaint : public virtual cIGZUnknown {
public:
    virtual void UnidentifiedPaintSlot0() = 0;
    virtual void UnidentifiedPaintSlot1() = 0;
    virtual void UnidentifiedPaintSlot2() = 0;
    virtual void UnidentifiedPaintSlot3() = 0;
    virtual const char *GetName() = 0;           // slot 4 (0xc1632a): the product's name string
    virtual void UnidentifiedPaintSlot5() = 0;
    virtual void UnidentifiedPaintSlot6() = 0;
    virtual bool TestFlags(uint8_t mask) = 0;    // slot 7 (0xc162e9): any of the mask's bits in the product's flags
};
