#pragma once
// The catalogue's products as cTSUIThumbnailService looks at them: each kind's own interface up to the slot that says which
// picture shows it. ts/cITSCatalogProduct.h describes how a product's faces lie; ts/cTSCustomContentSupportProducts.h has
// the kinds used elsewhere too.
#include "gz/PadSlots.h"
#include "ts/cITSCatalogProduct.h"
#include "ts/cTSCustomContentSupportProducts.h"

#include <cstdint>

class cITSObjectSelector;

namespace thumbproduct {

struct NoSlots {};

// The faces every kind has, after `OwnSlots` own slots nobody here calls. `Key` is a GUID or the product's name.
template <int OwnSlots, class Key>
class Product : public padslots::PadAfter<NoSlots, OwnSlots>,
                public virtual cIGZUnknown,
                public virtual cIContentProduct,
                public virtual cIProductIdentity<Key> {};

class ObjectProduct : public cIObjectProduct {
public:
    virtual cITSObjectSelector *GetSelector() = 0; // 1
};

class TerrainSculptBrushProduct : public Product<1, uint32_t> {
public:
    static constexpr uint32_t kInterfaceId = 0x8b968389;
};

class TerrainPaintProduct : public Product<1, const char *> {
public:
    static constexpr uint32_t kInterfaceId = kTerrainPaintProductIid;
};

// A fence arch stands in the walls' place as a fence does.
class FenceArchProduct : public Product<1, uint32_t>, public virtual cIWallPartEntry {
public:
    static constexpr uint32_t kInterfaceId = 0x0b4ce79b;
};

class DeckFoundationProduct : public cIDeckFoundationProduct {
public:
    static constexpr uint32_t kInterfaceId = 0x2acd1426;
};

class AwningProduct : public Product<13, uint32_t> {
public:
    static constexpr uint32_t kInterfaceId = 0x5036a9c9;
    virtual int32_t AwningKey() = 0; // 13
};

class ModularStairsProduct : public Product<1, uint32_t> {
public:
    static constexpr uint32_t kInterfaceId = 0x2b394006;
};

class WallPartEntry : public cIWallPartEntry {
public:
    virtual uint32_t PictureVariant() = 0; // 41: which of the product's own pictures shows it
};
class WallProduct : public Product<1, uint32_t>, public virtual WallPartEntry {
public:
    static constexpr uint32_t kInterfaceId = 0x09da4246;
};

class RoofProduct : public Product<4, uint32_t> {
public:
    static constexpr uint32_t kInterfaceId = 0x8b79864b;
    virtual int32_t RoofKey() = 0; // 4
};

class FireplaceProduct : public Product<6, uint32_t> {
public:
    static constexpr uint32_t kInterfaceId = 0x4b5f3733;
    virtual int32_t FireplaceKey() = 0; // 6
};

class UserToolProduct : public Product<1, uint32_t> {
public:
    static constexpr uint32_t kInterfaceId = 0xec716b82;
};

class NeighborhoodObjectProduct : public Product<7, uint32_t> {
public:
    static constexpr uint32_t kInterfaceId = cIExtraProduct::kInterfaceId;
    virtual uint32_t Kind() = 0; // 7
};

} // namespace thumbproduct
