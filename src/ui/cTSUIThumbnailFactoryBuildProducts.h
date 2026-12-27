#pragma once
// The build catalogue's products as the build thumbnail factories (ui/cTSUIThumbnailFactoryBuild.h) look at them: each
// kind's own interface up to the names of the models that show it. ts/cITSCatalogProduct.h describes how a product's
// faces lie; the names are set by the product parsers' script commands, given beside each slot.
#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"
#include "world/WorldCatalog.h" // cIFenceFace, cIFenceArchFace

#include <cstdint>

namespace buildproduct {

struct NoSlots {};

// The face every product has after its cIGZUnknown (cIProductMaterial, ts/cITSCatalogProduct.h), with its slot 18 as
// 0xc1ed45 answers it: the text of one of the product's names.
// UNKNOWN: which of the names 0xc1ed45 answers. The factories hand it to cITSSGSystem::FindModel, which does not read it.
class cIProductText : public padslots::PadAfter<NoSlots, 18> {
public:
    virtual const char *GetNameText() = 0; // slot 18
};

// The faces every kind has, after `OwnSlots` own slots nobody here calls.
template <int OwnSlots>
class Product : public padslots::PadAfter<NoSlots, OwnSlots>,
                public virtual cIGZUnknown,
                public virtual cIProductText {};

// cITSCatalog::FindFenceByKey / GetDefaultFence.
class FenceProduct : public cIFenceFace, public virtual cIGZUnknown, public virtual cIProductText {};

// cITSCatalog::FindHalfWallByKey: a half wall is topped by a fence, its last face.
// UNKNOWN: what slot 0 of its own face and the slots of the three faces in between are; AddSubject (0x733354) calls none.
class cIHalfWallIdentityFace : public padslots::PadAfter<NoSlots, 1> {};
class cIHalfWallPartitionFace : public padslots::PadAfter<NoSlots, 2> {};
class cIHalfWallWallFace : public padslots::PadAfter<NoSlots, 3> {};
class HalfWallProduct : public Product<1>,
                        public virtual cIHalfWallIdentityFace,
                        public virtual cIHalfWallPartitionFace,
                        public virtual cIHalfWallWallFace,
                        public virtual FenceProduct {};

// cITSCatalog::FindFenceArchByKey.
class FenceArchProduct : public cIFenceArchFace, public virtual cIGZUnknown, public virtual cIProductText {};

// cITSCatalog::FindAwningByKey.
class AwningProduct : public Product<22> {
public:
    virtual const char *HCapPoleModelName() = 0; // slot 22 (0xc23e77), set by slot 9: an awning's half end with its poles
};

// cITSCatalog::FindRoof. A dormer is a roof product that keeps its model's name where the others keep the name of their
// default roof pattern.
class RoofProduct : public Product<5> {
public:
    virtual const char *DefaultRoofPatternName() = 0; // slot 5 (0xc1522b), set by slot 1
};

// cITSCatalog::FindFireplace: the names of the objects a fireplace is built of (empty for a part it does not have).
class FireplaceProduct : public Product<7> {
public:
    virtual const char *MantleObjectName() = 0;        // slot 7 (0xc23ea3), set by slot 1
    virtual const char *ChimneyHearthObjectName() = 0; // slot 8 (0xc23e51), set by slot 2
    virtual const char *ChimneyTopObjectName() = 0;    // slot 9 (0xc23e64), set by slot 3
};

// cITSCatalog::FindStairs.
class ModularStairsProduct : public Product<1> {
public:
    // The objects a flight is built of; the names are ours, from where the picture puts them.
    enum Part : uint32_t { kMiddlePart = 2, kTopPart = 3, kBottomPart = 4 };
    virtual uint32_t PartObjectId(uint32_t part) = 0; // slot 1 (0xc23a19): 0 without one, and for a part past 4
};

} // namespace buildproduct
