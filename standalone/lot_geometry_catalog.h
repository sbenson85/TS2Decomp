#pragma once
// lot_geometry's catalogue: cITSCatalog (ts/cTSCatalog.h) over the game's own catalogue scripts, read when the program
// runs from every product's TSData/Res/Catalog/Scripts, and the packaged products beside them (Catalog/Patterns). It
// stands in for cTSCatalog, whose loaders still call the original's product classes (so linking it would bring the
// image back), and answers only what a lot's load and geometry ask: the patterns, partitions (walls, fences, half walls,
// fence arches), deck foundations, roof patterns and terrain paints. Any other slot stops the program and names itself.
// A product's catalogue texts, prices and thumbnails are not read.
#include "gz/cIGZUnknown.h"
#include "ts/cITSCatalogProduct.h"
#include "ts/cTSCatalog.h"
#include "world/WorldCatalog.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace lotcatalog {

// What an unused slot would answer with, were it to return: it stops the program instead.
struct Aborts {
    template <class T> operator T() const { return T{}; }
};
[[noreturn]] inline Aborts Unasked(const char *object, const char *call)
{
    std::fprintf(stderr, "lot_geometry: an unexpected %s call, %s\n", object, call);
    std::abort();
}

#pragma warning(push)
#pragma warning(disable : 4250) // the mix-ins below implement their virtual base's slots by dominance, on purpose

// ---- the products ----

#define LOT_UNASKED(name)                                                                                              \
    void name() override { Unasked("product", #name); }

// The catalogue keeps its products for the whole run: nothing is counted.
class Product : public virtual cIGZUnknown {
public:
    bool QueryInterface(uint32_t iid, void **out) override
    {
        if (iid != 1) return false;
        *out = static_cast<cIGZUnknown *>(this);
        return true;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
};

class MaterialFace : public virtual cIProductMaterial {
public:
    bool IsSubstitute() override { return false; }
    bool SortsFirst() override { return false; }
    int32_t SortKey() override { return 0; }
    bool GetResource(uint32_t *) override { return false; }
    const char *GetMaterialName() override { return mMaterial.c_str(); }

    void SetSideValues(uint32_t, uint32_t, uint32_t) override { Unasked("product", "SetSideValues"); }
    void SetKindOneFlag(uint32_t) override { Unasked("product", "SetKindOneFlag"); }
    void SetMaterialValue(uint32_t) override { Unasked("product", "SetMaterialValue"); }
    void SetObjectSortValue(uint32_t) override { Unasked("product", "SetObjectSortValue"); }
    void SetFireplaceValue(uint32_t) override { Unasked("product", "SetFireplaceValue"); }
    bool GetSideValues(uint32_t, uint32_t *, uint32_t *, uint32_t *) override
    {
        return Unasked("product", "GetSideValues");
    }
    LOT_UNASKED(NoteNamedMaterial)
    LOT_UNASKED(UnidentifiedMaterialSlot1)
    LOT_UNASKED(UnidentifiedMaterialSlot2)
    LOT_UNASKED(UnidentifiedMaterialSlot3)
    LOT_UNASKED(UnidentifiedMaterialSlot4)
    LOT_UNASKED(UnidentifiedMaterialSlot5)
    LOT_UNASKED(UnidentifiedMaterialSlot6)
    LOT_UNASKED(UnidentifiedMaterialSlot8)
    LOT_UNASKED(UnidentifiedMaterialSlot10)
    LOT_UNASKED(UnidentifiedMaterialSlot11)
    LOT_UNASKED(UnidentifiedMaterialSlot12)
    LOT_UNASKED(UnidentifiedMaterialSlot14)
    LOT_UNASKED(UnidentifiedMaterialSlot17)
    LOT_UNASKED(UnidentifiedMaterialSlot18)
    LOT_UNASKED(UnidentifiedMaterialSlot19)
    float ScoreScale() override
    {
        Unasked("product", "ScoreScale");
        return 0.0f;
    }
    float ScoreBase() override
    {
        Unasked("product", "ScoreBase");
        return 0.0f;
    }
    LOT_UNASKED(UnidentifiedMaterialSlot23)
    LOT_UNASKED(UnidentifiedMaterialSlot24)
    LOT_UNASKED(UnidentifiedMaterialSlot25)
    LOT_UNASKED(UnidentifiedMaterialSlot27)
    LOT_UNASKED(UnidentifiedMaterialSlot30)
    LOT_UNASKED(UnidentifiedMaterialSlot32)
    LOT_UNASKED(UnidentifiedMaterialSlot33)

    std::string mMaterial;
};

// Every product here is installed, so each is its own default.
class NumberIdentity : public virtual cIProductIdentity<uint32_t> {
public:
    void SetId(uint32_t) override { Unasked("product", "SetId"); }
    void SetDefaultKey(uint32_t) override { Unasked("product", "SetDefaultKey"); }
    uint32_t GetKey() override { return mKey; }
    uint32_t GetDefaultKey() override { return mKey; }
    bool HasOwnDefault() override { return false; }

    uint32_t mKey = 0xffffffff;
};

class NameIdentity : public virtual cIProductIdentity<const char *> {
public:
    void SetId(uint32_t) override { Unasked("product", "SetId"); }
    void SetDefaultKey(const char *) override { Unasked("product", "SetDefaultKey"); }
    const char *GetKey() override { return mName.c_str(); }
    const char *GetDefaultKey() override { return mName.c_str(); }
    bool HasOwnDefault() override { return false; }

    std::string mName;
};

class Pattern final : public cIPatternProduct, public Product, public MaterialFace, public NameIdentity {
public:
    uint32_t PatternType() override { return mType; }
    const char *PatternName() override { return mName.c_str(); }
    const char *MaterialName() override { return mMaterial.c_str(); }
    const char *DisplayName() override { return ""; }
    float RouteCost() override { return mRouteCost; }
    const char *OrderingName() override { return mName.c_str(); }
    LOT_UNASKED(UnidentifiedSlot0)
    LOT_UNASKED(UnidentifiedSlot1)
    LOT_UNASKED(UnidentifiedSlot2)
    LOT_UNASKED(UnidentifiedSlot3)
    LOT_UNASKED(UnidentifiedSlot4)
    LOT_UNASKED(UnidentifiedSlot5)

    uint32_t mType = 0;
    float mRouteCost = 1.0f;
};

// What a partition script sets. The defaults are a wall product's; Fence and FenceArch start from their own.
struct PartitionRules {
    int32_t kind = 0;
    int32_t graphRole = 1; // verticalSpan
    bool mayChangeSurface = true, mayAttachObjects = true, mayCutAway = true;
    bool requiresFlatBottom = true, requiresFlatTop = true;
    bool blocksLocomotion = true, blocksPlacement = true, bearsLoad = true, blocksLight = true;
    bool notRendered = false;
};

constexpr int32_t kStageWall = 5; // the kind and the role of a stage's wall: filed with the stage walls only

// The mix-ins are ordinary bases, so that Partition itself is the fourth virtual base of a fence or an arch.
class Partition : public cIWallPartProduct, public Product, public MaterialFace, public NumberIdentity {
public:
    uint32_t PartKey() override { return mKey; }
    int32_t Kind() override { return mRules.kind; }
    uint8_t UnidentifiedQueryA() override { return mRules.mayChangeSurface; }
    uint8_t UnidentifiedQueryB() override { return mRules.mayAttachObjects; }
    uint8_t UnidentifiedQueryC() override { return mRules.mayCutAway; }
    uint8_t UnidentifiedQueryD() override { return mRules.requiresFlatBottom; }
    uint8_t UnidentifiedQueryE() override { return mRules.requiresFlatTop; }
    int32_t GraphRole() override { return mRules.graphRole; }
    uint8_t IsSolid() override { return mRules.blocksLocomotion; }
    uint8_t DividesRoomKind2() override { return mRules.blocksPlacement; }
    uint8_t DividesRoomKind1() override { return mRules.bearsLoad; }
    uint8_t DividesRoomKind0() override { return mRules.blocksLight; }
    uint8_t UsesRoleGraphs() override { return !mRules.notRendered; }
    void SetSide(uint32_t) override { Unasked("partition", "SetSide"); }
    void CreatePart(uint32_t, void **) override { Unasked("partition", "CreatePart"); }
    LOT_UNASKED(UnidentifiedSlot0)
    LOT_UNASKED(UnidentifiedSlot1)
    LOT_UNASKED(UnidentifiedSlot2)
    LOT_UNASKED(UnidentifiedSlot3)
    LOT_UNASKED(UnidentifiedSlot4)
    LOT_UNASKED(UnidentifiedSlot5)
    LOT_UNASKED(UnidentifiedSlot6)
    LOT_UNASKED(UnidentifiedSlot7)
    LOT_UNASKED(UnidentifiedSlot8)
    LOT_UNASKED(UnidentifiedSlot9)
    LOT_UNASKED(UnidentifiedSlot10)
    LOT_UNASKED(UnidentifiedSlot11)
    LOT_UNASKED(UnidentifiedSlot12)
    LOT_UNASKED(UnidentifiedSlot13)
    LOT_UNASKED(UnidentifiedSlot14)
    LOT_UNASKED(UnidentifiedSlot15)
    LOT_UNASKED(UnidentifiedSlot16)
    LOT_UNASKED(UnidentifiedSlot17)
    LOT_UNASKED(UnidentifiedSlot19)
    LOT_UNASKED(UnidentifiedSlot20)
    LOT_UNASKED(UnidentifiedSlot21)
    LOT_UNASKED(UnidentifiedSlot30)
    LOT_UNASKED(UnidentifiedSlot31)
    LOT_UNASKED(UnidentifiedSlot33)
    LOT_UNASKED(UnidentifiedSlot34)
    LOT_UNASKED(UnidentifiedSlot39)

    PartitionRules mRules;
};

class Wall final : public Partition, public cIWallPatternDefault {
public:
    bool QueryInterface(uint32_t iid, void **out) override
    {
        if (iid != cIWallPatternDefault::kInterfaceId) return Product::QueryInterface(iid, out);
        *out = static_cast<cIWallPatternDefault *>(this);
        return true;
    }
    const char *DefaultPatternName() override { return mDefaultPattern.c_str(); }
    LOT_UNASKED(UnidentifiedSlot0)
    LOT_UNASKED(UnidentifiedSlot1)

    std::string mDefaultPattern;
};

// A fence's face and its wall-part face both have a DividesRoomKind1, and a fence answers them differently: this gives the
// fence face's its own name. No data here: a fence's virtual-base table must follow its first vtable pointer directly.
class FenceFace : public cIFenceFace {
public:
    virtual bool IsGreenhouse() = 0;
    uint8_t DividesRoomKind1() final { return IsGreenhouse(); }
    void AdoptHalfWall(void *) override { Unasked("fence", "AdoptHalfWall"); }
    LOT_UNASKED(UnidentifiedSlot0)
    LOT_UNASKED(UnidentifiedSlot1)
    LOT_UNASKED(UnidentifiedSlot2)
    LOT_UNASKED(UnidentifiedSlot4)
    LOT_UNASKED(UnidentifiedSlot5)
};

// A fence or an arch: its own face first, then four virtual bases in the order cFenceManager's view of one
// (cIFenceProduct, world/cFenceManager.cpp) lists them. The wall-part face comes with Partition.
class Fence final : public FenceFace,
                    public virtual cIGZUnknown,
                    public virtual cIProductMaterial,
                    public virtual cIProductIdentity<uint32_t>,
                    public virtual Partition {
public:
    Fence()
    {
        mRules.kind = 1;
        mRules.graphRole = 0;
        mRules.mayChangeSurface = mRules.mayCutAway = false;
        mRules.requiresFlatBottom = mRules.requiresFlatTop = false;
        mRules.bearsLoad = mRules.blocksLight = false;
    }
    const char *RailModelName() override { return mRailModel.c_str(); }
    const char *DiagRailModelName() override { return mDiagRailModel.c_str(); }
    const char *Name() override { return mPostModel.c_str(); }
    uint32_t Resource() override { return mPostTileSpacing; }
    uint8_t HasNoSunHeight() override { return mNoShadow; }
    bool IsGreenhouse() override { return mGreenhouse; }

    std::string mRailModel, mDiagRailModel, mPostModel;
    uint32_t mPostTileSpacing = 0;
    bool mNoShadow = false, mGreenhouse = false; // packaged fences only
};

class HalfWallFace {
public:
    virtual void UnidentifiedHalfWallSlot0() = 0;
};

// A packaged fence that is a half wall: a wall part of its own under the fence's key, with a wall's default pattern and
// the fence's models. Six virtual bases in the order cFenceManager and HalfWallFence (world/WorldCatalog.cpp) use.
class HalfWall final : public HalfWallFace,
                       public virtual cIGZUnknown,
                       public virtual cIProductMaterial,
                       public virtual cIProductIdentity<uint32_t>,
                       public virtual Partition,
                       public virtual cIWallPatternDefault,
                       public virtual FenceFace {
public:
    HalfWall()
    {
        mRules.kind = 3;
        mRules.graphRole = 0;
        mRules.mayAttachObjects = mRules.mayCutAway = false;
        mRules.requiresFlatTop = false;
        mRules.bearsLoad = mRules.blocksLight = false;
    }
    bool QueryInterface(uint32_t iid, void **out) override
    {
        if (iid != cIWallPatternDefault::kInterfaceId) return Product::QueryInterface(iid, out);
        *out = static_cast<cIWallPatternDefault *>(this);
        return true;
    }
    const char *DefaultPatternName() override { return "blank"; }
    const char *RailModelName() override { return mFence.RailModelName(); }
    const char *DiagRailModelName() override { return mFence.DiagRailModelName(); }
    const char *Name() override { return mFence.Name(); }
    uint32_t Resource() override { return mFence.Resource(); }
    uint8_t HasNoSunHeight() override { return mFence.HasNoSunHeight(); }
    bool IsGreenhouse() override { return mFence.IsGreenhouse(); }
    LOT_UNASKED(UnidentifiedHalfWallSlot0)
    LOT_UNASKED(UnidentifiedSlot0)
    LOT_UNASKED(UnidentifiedSlot1)

    Fence mFence;
};

class FenceArch final : public cIFenceArchFace,
                        public virtual cIGZUnknown,
                        public virtual cIProductMaterial,
                        public virtual cIProductIdentity<uint32_t>,
                        public virtual Partition {
public:
    FenceArch()
    {
        mRules.kind = 2;
        mRules.graphRole = 0;
        mRules.mayChangeSurface = mRules.mayAttachObjects = mRules.mayCutAway = false;
        mRules.requiresFlatTop = false;
        mRules.blocksPlacement = false;
    }
    const char *CenterModelName() override { return mCenterModel.c_str(); }
    const char *EastModelName() override { return mEastModel.c_str(); }
    const char *WestModelName() override { return mWestModel.c_str(); }
    const char *ArchPostModelName() override { return mPostModel.c_str(); }
    LOT_UNASKED(UnidentifiedSlot0)
    LOT_UNASKED(UnidentifiedSlot1)
    LOT_UNASKED(UnidentifiedSlot2)
    LOT_UNASKED(UnidentifiedSlot3)

    std::string mCenterModel, mEastModel, mWestModel, mPostModel;
};

class DeckFoundation final : public cIDeckFoundationProduct,
                             public Product,
                             public MaterialFace,
                             public NumberIdentity {
public:
    uint32_t DeckKind() override { return mKind; }
    uint32_t PartKey() override { return mKey; }
    void SetSide(uint32_t) override { Unasked("deck", "SetSide"); }
    void CreatePart(uint32_t, void **) override { Unasked("deck", "CreatePart"); }
    LOT_UNASKED(UnidentifiedSlot0)
    LOT_UNASKED(UnidentifiedSlot1)
    LOT_UNASKED(UnidentifiedSlot2)
    LOT_UNASKED(UnidentifiedSlot3)
    LOT_UNASKED(UnidentifiedSlot4)
    LOT_UNASKED(UnidentifiedSlot5)
    LOT_UNASKED(UnidentifiedSlot6)
    LOT_UNASKED(UnidentifiedSlot7)
    LOT_UNASKED(UnidentifiedSlot8)
    LOT_UNASKED(UnidentifiedSlot9)

    uint32_t mKind = 0;
};

class RoofPattern final : public cIRoofPatternProduct, public Product, public MaterialFace, public NumberIdentity {
public:
    uint32_t RoofPatternKey() override { return mKey; }
    const char *TopTexture() override { return mTop.c_str(); }
    const char *TopNormalMapTexture() override { return mBump.empty() ? nullptr : mBump.c_str(); }
    bool IsTopNormalMapEnabled() override { return mUseBump; }
    const char *UnderTexture() override { return mUnder.c_str(); }
    const char *EdgesTexture() override { return mEdges.c_str(); }
    const char *TrimTexture() override { return mTrim.c_str(); }
    LOT_UNASKED(UnidentifiedSlot0)
    LOT_UNASKED(UnidentifiedSlot1)
    LOT_UNASKED(UnidentifiedSlot2)
    LOT_UNASKED(UnidentifiedSlot3)
    LOT_UNASKED(UnidentifiedSlot4)
    LOT_UNASKED(UnidentifiedSlot5)
    LOT_UNASKED(UnidentifiedSlot6)

    std::string mTop, mBump, mUnder, mEdges, mTrim;
    bool mUseBump = false;
};

class TerrainPaint final : public cITSProductTerrainPaint, public Product {
public:
    const char *GetName() override { return mName.c_str(); }
    // No paint is hidden. UNKNOWN: which script command hides one; a hidden paint only goes without a material, which a
    // lot that does not use the paint never misses.
    bool TestFlags(uint8_t) override { return false; }
    LOT_UNASKED(UnidentifiedPaintSlot0)
    LOT_UNASKED(UnidentifiedPaintSlot1)
    LOT_UNASKED(UnidentifiedPaintSlot2)
    LOT_UNASKED(UnidentifiedPaintSlot3)
    LOT_UNASKED(UnidentifiedPaintSlot5)
    LOT_UNASKED(UnidentifiedPaintSlot6)

    std::string mName;
};

#undef LOT_UNASKED

inline bool SameName(const std::string &a, const char *b) { return _stricmp(a.c_str(), b) == 0; }
template <class T> bool HasKey(const T &item, uint32_t key) { return item.mKey == key; }
template <class T> bool HasName(const T &item, const char *name) { return SameName(item.mName, name); }

// The products of one kind in the order they were first defined, a later product's definition replacing an earlier one.
template <class T, class Key> class Shelf {
public:
    using Matches = bool (*)(const T &, Key);
    Shelf(Matches matches) : mMatches(matches) {}

    T *Find(Key key) const
    {
        for (const std::unique_ptr<T> &item : mItems)
            if (mMatches(*item, key)) return item.get();
        return nullptr;
    }
    T *Define(Key key)
    {
        for (std::unique_ptr<T> &item : mItems) {
            if (!mMatches(*item, key)) continue;
            if (mDefault == item.get()) mDefault = nullptr;
            item = std::make_unique<T>();
            return item.get();
        }
        mItems.push_back(std::make_unique<T>());
        return mItems.back().get();
    }
    T *At(uint32_t index) const { return index < mItems.size() ? mItems[index].get() : nullptr; }
    uint32_t Count() const { return uint32_t(mItems.size()); }
    // The one marked `default`, if any.
    T *Default() const { return mDefault; }
    void SetDefault(T *item) { mDefault = item; }

private:
    Matches mMatches;
    std::vector<std::unique_ptr<T>> mItems;
    T *mDefault = nullptr;
};

// ---- the catalogue ----

class ScriptCatalog : public cITSCatalog {
public:
    static constexpr uint32_t kWallPattern = 0;
    static constexpr uint32_t kFloorPattern = 1;

    // Reads the catalogue scripts in `directory`: each product's in turn, the base game's first.
    void ReadScripts(const std::string &directory)
    {
        ReadScript(directory + "wallPatterns.txt", [this](const Line &line) { ReadPattern(line); });
        ReadScript(directory + "floorPatterns.txt", [this](const Line &line) { ReadPattern(line); });
        ReadScript(directory + "walls.txt", [this](const Line &line) { ReadWall(line); });
        ReadScript(directory + "fences.txt", [this](const Line &line) { ReadFence(line); });
        ReadScript(directory + "fenceArches.txt", [this](const Line &line) { ReadFenceArch(line); });
        ReadScript(directory + "deckFoundations.txt", [this](const Line &line) { ReadDeckFoundation(line); });
        ReadScript(directory + "roofPatterns.txt", [this](const Line &line) { ReadRoofPattern(line); });
        ReadScript(directory + "terrainPaints.txt", [this](const Line &line) { ReadTerrainPaint(line); });
    }

    Pattern *DefinePattern(uint32_t type, const char *name, const char *material)
    {
        Pattern *const pattern = mPatterns[type].Define(name);
        pattern->mType = type;
        pattern->mName = name;
        pattern->mMaterial = material;
        return pattern;
    }

    // The resource types of the packaged products: each resource is a property set, whose `type` says what it makes.
    static constexpr uint32_t kPackagedTypes[] = {0xcca8e925, 0x2cb230b8, 0xaca8ea06, 0x4dcadb7e};

    void ReadPackagedProduct(const std::string &properties)
    {
        const std::string type = PropertyText(properties, "type");
        const uint32_t guid = PropertyNumber(properties, "guid");
        if (!guid) return;
        if (type == "wall" || type == "floor") ReadPackagedPattern(properties, type == "wall", guid);
        if (type == "fence") ReadPackagedFence(properties, guid);
        if (type == "roof") ReadPackagedRoofPattern(properties, guid);
        if (type == "terrainPaint") {
            const std::string name = PropertyText(properties, "texturetname");
            mTerrainPaints.Define(name.c_str())->mName = name;
        }
    }

    bool QueryInterface(uint32_t iid, void **out) override
    {
        if (iid != 1 && iid != kCatalogInterfaceId) return false;
        *out = this;
        return true;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }

    void *FindPattern(uint32_t type, const char *name, bool orDefault) override
    {
        if (type >= kPatternTypes || !name) return nullptr; // no name: a tile without a floor
        Pattern *pattern = mPatterns[type].Find(name);
        if (!pattern && orDefault) pattern = mPatterns[type].Default();
        return Face<cIPatternProduct>(pattern);
    }
    void *GetDefaultPattern(uint32_t type) override
    {
        return type < kPatternTypes ? Face<cIPatternProduct>(mPatterns[type].Default()) : nullptr;
    }
    uint32_t GetPatternCount(uint32_t type) override { return type < kPatternTypes ? mPatterns[type].Count() : 0; }
    void *GetPatternAt(uint32_t type, uint32_t index) override
    {
        return type < kPatternTypes ? Face<cIPatternProduct>(mPatterns[type].At(index)) : nullptr;
    }

    void *FindWallPartByKey(uint32_t key) override
    {
        if (Wall *const wall = mWalls.Find(key)) return Face<cIWallPartProduct>(wall);
        if (Fence *const fence = mFences.Find(key)) return Face<cIWallPartProduct>(fence);
        if (HalfWall *const halfWall = mHalfWalls.Find(key)) return Face<cIWallPartProduct>(halfWall);
        if (FenceArch *const arch = mFenceArches.Find(key)) return Face<cIWallPartProduct>(arch);
        if (mUnknownParts.insert(key).second)
            std::fprintf(stderr, "lot_geometry: no wall, fence, half wall or arch 0x%08x in the catalogue\n", unsigned(key));
        return nullptr;
    }
    void *FindWallByKey(uint32_t key) override { return Face<cIWallPatternDefault>(mWalls.Find(key)); }

    uint32_t GetFenceCount() override { return mFences.Count(); }
    void *GetFenceAt(uint32_t index) override { return Face<cIFenceFace>(mFences.At(index)); }
    void *FindFenceByKey(uint32_t key, bool orDefault) override
    {
        Fence *const fence = mFences.Find(key);
        return Face<cIFenceFace>((fence || !orDefault) ? fence : mFences.Default());
    }
    void *GetDefaultFence() override { return Face<cIFenceFace>(mFences.Default()); }
    uint32_t GetHalfWallCount() override { return mHalfWalls.Count(); }
    void *GetHalfWallAt(uint32_t index) override { return Face<HalfWallFace>(mHalfWalls.At(index)); }
    void *FindHalfWallByKey(uint32_t key) override { return Face<HalfWallFace>(mHalfWalls.Find(key)); }
    uint32_t GetFenceArchCount() override { return mFenceArches.Count(); }
    void *GetFenceArchAt(uint32_t index) override { return Face<cIFenceArchFace>(mFenceArches.At(index)); }
    void *FindFenceArchByKey(uint32_t key, bool orDefault) override
    {
        FenceArch *const arch = mFenceArches.Find(key);
        return Face<cIFenceArchFace>((arch || !orDefault) ? arch : mFenceArches.Default());
    }
    void *GetDefaultFenceArch() override { return Face<cIFenceArchFace>(mFenceArches.Default()); }

    uint32_t GetDeckFoundationCount() override { return mDeckFoundations.Count(); }
    void *GetDeckFoundationAt(uint32_t index) override
    {
        return Face<cIDeckFoundationProduct>(mDeckFoundations.At(index));
    }
    void *FindDeckFoundationByKey(uint32_t key) override
    {
        return Face<cIDeckFoundationProduct>(mDeckFoundations.Find(key));
    }

    uint32_t GetRoofPatternCount() override { return mRoofPatterns.Count(); }
    void *GetRoofPatternAt(uint32_t index) override { return Face<cIRoofPatternProduct>(mRoofPatterns.At(index)); }
    void *FindRoofPattern(uint32_t key, bool orDefault) override
    {
        RoofPattern *const pattern = mRoofPatterns.Find(key);
        return Face<cIRoofPatternProduct>((pattern || !orDefault) ? pattern : mRoofPatterns.Default());
    }
    void *GetDefaultRoofPattern() override { return Face<cIRoofPatternProduct>(mRoofPatterns.Default()); }

    uint32_t GetTerrainPaintCount() override { return mTerrainPaints.Count(); }
    void *GetTerrainPaintAt(uint32_t index) override
    {
        return Face<cITSProductTerrainPaint>(mTerrainPaints.At(index));
    }
    void *FindTerrainPaint(const char *name) override
    {
        return name ? Face<cITSProductTerrainPaint>(mTerrainPaints.Find(name)) : nullptr;
    }

    // Never asked for by a lot's load or geometry.
    void Init() override { Unasked("catalogue", "Init"); }
    void Shutdown() override { Unasked("catalogue", "Shutdown"); }
    void Load() override { Unasked("catalogue", "Load"); }
    void Unload() override { Unasked("catalogue", "Unload"); }
    void ParsePatternKeysFrom(void *) override { Unasked("catalogue", "ParsePatternKeysFrom"); }
    bool AllSegmentsOfKindOne(void *) override { return Unasked("catalogue", "AllSegmentsOfKindOne"); }
    bool FindFirstKnownSegment(void *, void **) override { return Unasked("catalogue", "FindFirstKnownSegment"); }
    void AddPattern(uint32_t, void *) override { Unasked("catalogue", "AddPattern"); }
    uint32_t GetObjectCount() override { return Unasked("catalogue", "GetObjectCount"); }
    bool AddObject(void *) override { return Unasked("catalogue", "AddObject"); }
    void *GetObjectAt(uint32_t) override { return Unasked("catalogue", "GetObjectAt"); }
    void *FindObject(const void *) override { return Unasked("catalogue", "FindObject"); }
    bool RemoveObject(void *) override { return Unasked("catalogue", "RemoveObject"); }
    uint32_t GetWallPartCount() override { return Unasked("catalogue", "GetWallPartCount"); }
    void *GetWallPartAt(uint32_t) override { return Unasked("catalogue", "GetWallPartAt"); }
    void *FindWallPart(uint32_t) override { return Unasked("catalogue", "FindWallPart"); }
    uint32_t GetWallCount() override { return Unasked("catalogue", "GetWallCount"); }
    void *GetWallAt(uint32_t) override { return Unasked("catalogue", "GetWallAt"); }
    void *FindWall(uint32_t) override { return Unasked("catalogue", "FindWall"); }
    bool RemoveFence(void *) override { return Unasked("catalogue", "RemoveFence"); }
    void *FindDeckFoundation(uint32_t) override { return Unasked("catalogue", "FindDeckFoundation"); }
    bool RemovePattern(void *) override { return Unasked("catalogue", "RemovePattern"); }
    uint32_t GetTerrainBrushCount() override { return Unasked("catalogue", "GetTerrainBrushCount"); }
    void *GetTerrainBrushAt(uint32_t) override { return Unasked("catalogue", "GetTerrainBrushAt"); }
    void *FindTerrainBrush(const char *) override { return Unasked("catalogue", "FindTerrainBrush"); }
    bool RemoveTerrainPaint(void *) override { return Unasked("catalogue", "RemoveTerrainPaint"); }
    uint32_t GetStairsCount() override { return Unasked("catalogue", "GetStairsCount"); }
    void *GetStairsAt(uint32_t) override { return Unasked("catalogue", "GetStairsAt"); }
    void *FindStairs(uint32_t) override { return Unasked("catalogue", "FindStairs"); }
    uint32_t GetFireplaceCount() override { return Unasked("catalogue", "GetFireplaceCount"); }
    void *GetFireplaceAt(uint32_t) override { return Unasked("catalogue", "GetFireplaceAt"); }
    void *FindFireplace(uint32_t) override { return Unasked("catalogue", "FindFireplace"); }
    uint32_t GetAwningCount() override { return Unasked("catalogue", "GetAwningCount"); }
    void *GetAwningAt(uint32_t) override { return Unasked("catalogue", "GetAwningAt"); }
    void *FindAwning(uint32_t) override { return Unasked("catalogue", "FindAwning"); }
    void *FindAwningByKey(uint32_t) override { return Unasked("catalogue", "FindAwningByKey"); }
    uint32_t GetRoofCount() override { return Unasked("catalogue", "GetRoofCount"); }
    void *GetRoofAt(uint32_t) override { return Unasked("catalogue", "GetRoofAt"); }
    void *FindRoof(uint32_t) override { return Unasked("catalogue", "FindRoof"); }
    bool RemoveRoofPattern(void *) override { return Unasked("catalogue", "RemoveRoofPattern"); }
    uint32_t GetExtraCount() override { return Unasked("catalogue", "GetExtraCount"); }
    void *GetExtraAt(uint32_t) override { return Unasked("catalogue", "GetExtraAt"); }
    void *FindExtra(uint32_t) override { return Unasked("catalogue", "FindExtra"); }
    void *GetRandomRootExtra() override { return Unasked("catalogue", "GetRandomRootExtra"); }
    bool RemoveExtra(void *) override { return Unasked("catalogue", "RemoveExtra"); }
    uint32_t GetUserToolCount() override { return Unasked("catalogue", "GetUserToolCount"); }
    void *GetUserToolAt(uint32_t) override { return Unasked("catalogue", "GetUserToolAt"); }
    void *FindUserTool(uint32_t) override { return Unasked("catalogue", "FindUserTool"); }
    uint32_t UnidentifiedSlot78() override { return Unasked("catalogue", "UnidentifiedSlot78"); }
    float GetValueScale() override { return Unasked("catalogue", "GetValueScale"); }
    bool SortFences() override { return Unasked("catalogue", "SortFences"); }
    void AddRoofPattern(void *) override { Unasked("catalogue", "AddRoofPattern"); }
    void AddFence(void *, bool) override { Unasked("catalogue", "AddFence"); }
    void AddHalfWall(void *) override { Unasked("catalogue", "AddHalfWall"); }
    void AddExtra(void *) override { Unasked("catalogue", "AddExtra"); }
    void AddTerrainPaint(void *) override { Unasked("catalogue", "AddTerrainPaint"); }
    void ParseHeldPatternKeys() override { Unasked("catalogue", "ParseHeldPatternKeys"); }
    void AddObjectsFromDefinitions() override { Unasked("catalogue", "AddObjectsFromDefinitions"); }
    void LoadPatterns(uint32_t, GZStringList *) override { Unasked("catalogue", "LoadPatterns"); }
    void LoadTerrainBrushes(GZStringList *) override { Unasked("catalogue", "LoadTerrainBrushes"); }
    void LoadTerrainPaints(GZStringList *) override { Unasked("catalogue", "LoadTerrainPaints"); }
    void LoadWallsAndFences() override { Unasked("catalogue", "LoadWallsAndFences"); }
    void LoadWalls(GZStringList *) override { Unasked("catalogue", "LoadWalls"); }
    void LoadFences(GZStringList *) override { Unasked("catalogue", "LoadFences"); }
    void LoadFenceArches(GZStringList *) override { Unasked("catalogue", "LoadFenceArches"); }
    void LoadDeckFoundations(GZStringList *) override { Unasked("catalogue", "LoadDeckFoundations"); }
    void LoadModularStairs(GZStringList *) override { Unasked("catalogue", "LoadModularStairs"); }
    void LoadFireplaces(GZStringList *) override { Unasked("catalogue", "LoadFireplaces"); }
    void LoadAwnings(GZStringList *) override { Unasked("catalogue", "LoadAwnings"); }
    void LoadRoofs(GZStringList *) override { Unasked("catalogue", "LoadRoofs"); }
    void LoadRoofPatterns(GZStringList *) override { Unasked("catalogue", "LoadRoofPatterns"); }
    void LoadUserToolProxies(GZStringList *) override { Unasked("catalogue", "LoadUserToolProxies"); }
    void ResolveWallPartKeys() override { Unasked("catalogue", "ResolveWallPartKeys"); }
    void ApplyDefaultPattern(uint32_t) override { Unasked("catalogue", "ApplyDefaultPattern"); }
    void ApplyDefaultRoofPattern() override { Unasked("catalogue", "ApplyDefaultRoofPattern"); }
    void ApplyMaterialValues() override { Unasked("catalogue", "ApplyMaterialValues"); }
    void ApplyPatternMaterialValues() override { Unasked("catalogue", "ApplyPatternMaterialValues"); }
    void ApplyFenceMaterialValues() override { Unasked("catalogue", "ApplyFenceMaterialValues"); }
    void ApplyFenceArchMaterialValues() override { Unasked("catalogue", "ApplyFenceArchMaterialValues"); }
    void ApplyRoofPatternMaterialValues() override { Unasked("catalogue", "ApplyRoofPatternMaterialValues"); }

private:
    static constexpr uint32_t kCatalogInterfaceId = 0xdadba5f9;
    static constexpr uint32_t kPatternTypes = 2;

    // The catalogue answers untyped pointers: a product as the face its users cast the answer to.
    template <class Iface, class T> static void *Face(T *product)
    {
        return product ? static_cast<void *>(static_cast<Iface *>(product)) : nullptr;
    }

    static std::string LowerCase(std::string text)
    {
        for (char &c : text)
            c = char(std::tolower(static_cast<unsigned char>(c)));
        return text;
    }

    // A property's value as text, or an empty string. A property set is either XML, `<Any... key="name" ...>text</Any...>`
    // (the names and values asked for hold no escapes), or the binary form ReadBinaryProperty reads.
    static std::string PropertyText(const std::string &properties, const char *name)
    {
        if (properties.compare(0, 4, "\xe0\x50\xe7\xcb") == 0) return ReadBinaryProperty(properties, name);
        const size_t key = properties.find(std::string("key=\"") + name + "\"");
        const size_t start = key == std::string::npos ? key : properties.find('>', key);
        if (start == std::string::npos || properties[start - 1] == '/') return {};
        return properties.substr(start + 1, properties.find('<', start) - start - 1);
    }
    static uint32_t PropertyNumber(const std::string &properties, const char *name)
    {
        return std::strtoul(PropertyText(properties, name).c_str(), nullptr, 0);
    }

    // The binary form: a u32 signature, a u16 version and a u32 count, then each property's value type, name and value.
    // Strings are a u32 length and their characters.
    static std::string ReadBinaryProperty(const std::string &properties, const char *name)
    {
        constexpr uint32_t kString = 0x0b8bea18, kUint32 = 0xeb61e4f7, kFloat = 0xabc78708, kBool = 0xcba908e1;
        size_t at = 6;
        const auto number = [&] {
            uint32_t value = 0;
            if (at + sizeof(value) <= properties.size()) std::memcpy(&value, properties.data() + at, sizeof(value));
            at += sizeof(value);
            return value;
        };
        const auto text = [&] {
            const uint32_t length = number();
            if (at > properties.size() || length > properties.size() - at) {
                at = properties.size();
                return std::string();
            }
            at += length;
            return properties.substr(at - length, length);
        };

        number(); // the count: the properties end with the data
        while (at < properties.size()) {
            const uint32_t type = number();
            const bool wanted = text() == name;
            std::string value;
            if (type == kString) {
                value = text();
            } else if (type == kUint32) {
                value = std::to_string(number());
            } else if (type == kFloat) {
                const uint32_t bits = number();
                float real;
                std::memcpy(&real, &bits, sizeof(real));
                value = std::to_string(real);
            } else if (type == kBool && at < properties.size()) {
                value = properties[at++] ? "1" : "0";
            } else {
                std::fprintf(stderr, "lot_geometry: a packaged product has a value of type 0x%08x\n", unsigned(type));
                return {};
            }
            if (wanted) return value;
        }
        return {};
    }

    // A packaged pattern's name is its GUID in hexadecimal.
    void ReadPackagedPattern(const std::string &properties, bool isWall, uint32_t guid)
    {
        char name[16];
        std::snprintf(name, sizeof(name), "%x", unsigned(guid));
        Pattern *const pattern = DefinePattern(isWall ? kWallPattern : kFloorPattern, name,
                                               LowerCase(PropertyText(properties, "material")).c_str());
        const std::string cost = PropertyText(properties, "routingcost");
        if (!cost.empty()) pattern->mRouteCost = float(std::atof(cost.c_str()));
    }

    // A fence, or the half wall made from one (cTSFenceEntry 0xca3690 and the catalogue's AddHalfWall).
    void ReadPackagedFence(const std::string &properties, uint32_t guid)
    {
        const auto isSet = [&](const char *name) { return PropertyNumber(properties, name) != 0; };
        Fence *fence;
        if (isSet("ishalfwall")) {
            HalfWall *const halfWall = mHalfWalls.Define(guid);
            halfWall->mKey = guid;
            fence = &halfWall->mFence;
        } else {
            fence = mFences.Define(guid);
        }
        fence->mKey = guid;
        fence->mRailModel = LowerCase(PropertyText(properties, "rail"));
        fence->mDiagRailModel = LowerCase(PropertyText(properties, "diagrail"));
        fence->mPostModel = LowerCase(PropertyText(properties, "post"));
        fence->mPostTileSpacing = PropertyNumber(properties, "posttilespacing");
        fence->mNoShadow = isSet("noshadow");
        fence->mGreenhouse = isSet("isgreenhouse");
        fence->mRules.blocksLocomotion = PropertyNumber(properties, "maywalkover") != 1;
        fence->mRules.bearsLoad = fence->mRules.requiresFlatBottom = isSet("bearsload");
    }

    void ReadPackagedRoofPattern(const std::string &properties, uint32_t guid)
    {
        RoofPattern *const pattern = mRoofPatterns.Define(guid);
        pattern->mKey = guid;
        pattern->mTop = PropertyText(properties, "texturetop");
        pattern->mBump = PropertyText(properties, "texturetopbump");
        pattern->mUseBump = PropertyNumber(properties, "mayusebump") != 0;
        pattern->mUnder = PropertyText(properties, "textureunder");
        pattern->mEdges = PropertyText(properties, "textureedges");
        pattern->mTrim = PropertyText(properties, "texturetrim");
    }

    // A script line: the command and its arguments, quotes off.
    struct Line {
        std::vector<std::string> words;

        bool Is(const char *command) const { return SameName(words[0], command); }
        const char *Text() const { return words.size() > 1 ? words[1].c_str() : ""; }
        uint32_t Number() const { return std::strtoul(Text(), nullptr, 0); }
        bool Bool() const { return SameName(Text(), "true"); }
        std::string Lower() const { return LowerCase(Text()); }
    };

    static void ReadScript(const std::string &path, const std::function<void(const Line &)> &read)
    {
        std::ifstream file(path);
        if (!file) { // not every product has every script
            std::fprintf(stderr, "lot_geometry: no catalogue script %s\n", path.c_str());
            return;
        }
        for (std::string text; std::getline(file, text);) {
            Line line;
            for (size_t at = 0; at < text.size() && text[at] != '#';) {
                if (std::isspace(static_cast<unsigned char>(text[at]))) {
                    ++at;
                } else if (text[at] == '"') {
                    const size_t end = (std::min)(text.find('"', at + 1), text.size());
                    line.words.push_back(text.substr(at + 1, end - at - 1));
                    at = end + 1;
                } else {
                    const size_t end = (std::min)(text.find_first_of(" \t\r\"#", at), text.size());
                    line.words.push_back(text.substr(at, end - at));
                    at = end;
                }
            }
            if (!line.words.empty()) read(line);
        }
    }

    // A pattern's name and material are lower case in the game's catalogue (cTSProductStringID's SetId 0xc1f7a7,
    // cTSProductPattern's SetMaterial 0xc1510d), and a lot keeps the name as the catalogue spells it.
    void ReadPattern(const Line &line)
    {
        if (line.Is("wallPattern") || line.Is("floorPattern")) {
            mPattern = DefinePattern(line.Is("wallPattern") ? kWallPattern : kFloorPattern,
                                     line.Lower().c_str(), "");
        } else if (!mPattern) {
            return;
        } else if (line.Is("material")) {
            mPattern->mMaterial = line.Lower();
        } else if (line.Is("routingCost")) {
            mPattern->mRouteCost = float(std::atof(line.Text()));
        } else if (line.Is("default")) {
            mPatterns[mPattern->mType].SetDefault(mPattern);
        }
    }

    // The settings every partition script shares.
    static void ReadPartition(const Line &line, PartitionRules &rules)
    {
        static constexpr struct {
            const char *command;
            bool PartitionRules::*rule;
        } kRules[] = {
            {"mayChangeSurface", &PartitionRules::mayChangeSurface},
            {"mayAttachObjects", &PartitionRules::mayAttachObjects},
            {"mayCutAway", &PartitionRules::mayCutAway},
            {"requiresFlatBottom", &PartitionRules::requiresFlatBottom},
            {"requiresFlatTop", &PartitionRules::requiresFlatTop},
            {"blocksLocomotion", &PartitionRules::blocksLocomotion},
            {"blocksPlacement", &PartitionRules::blocksPlacement},
            {"bearsLoad", &PartitionRules::bearsLoad},
            {"blocksLight", &PartitionRules::blocksLight},
        };
        static constexpr struct {
            const char *span;
            int32_t graphRole;
        } kSpans[] = {{"fixedHeight", 0}, {"floorToFloor", 1}, {"floorToRoof", 2}, {"floorToFloorBasedCeiling", 4}};

        for (const auto &entry : kRules)
            if (line.Is(entry.command)) rules.*entry.rule = line.Bool();
        if (line.Is("notRendered")) rules.notRendered = true;
        if (line.Is("verticalSpan"))
            for (const auto &entry : kSpans)
                if (SameName(line.Text(), entry.span)) rules.graphRole = entry.graphRole;
    }

    void ReadWall(const Line &line)
    {
        if (line.Is("wall")) {
            mWall = mWalls.Define(line.Number());
            mWall->mKey = line.Number();
        } else if (!mWall) {
            return;
        } else if (line.Is("defaultPattern")) {
            mWall->mDefaultPattern = line.Text();
        } else if (line.Is("stageWall")) {
            mWall->mRules.kind = mWall->mRules.graphRole = kStageWall;
        } else {
            ReadPartition(line, mWall->mRules);
        }
    }

    void ReadFence(const Line &line)
    {
        if (line.Is("fence")) {
            mFence = mFences.Define(line.Number());
            mFence->mKey = line.Number();
        } else if (!mFence) {
            return;
        } else if (line.Is("railModel")) {
            mFence->mRailModel = line.Text();
        } else if (line.Is("diagRailModel")) {
            mFence->mDiagRailModel = line.Text();
        } else if (line.Is("postModel")) {
            mFence->mPostModel = line.Text();
        } else if (line.Is("default")) {
            mFences.SetDefault(mFence);
        } else {
            ReadPartition(line, mFence->mRules);
        }
    }

    void ReadFenceArch(const Line &line)
    {
        if (line.Is("fenceArch")) {
            mFenceArch = mFenceArches.Define(line.Number());
            mFenceArch->mKey = line.Number();
        } else if (!mFenceArch) {
            return;
        } else if (line.Is("archCenterModel")) {
            mFenceArch->mCenterModel = line.Lower();
        } else if (line.Is("archEastModel")) {
            mFenceArch->mEastModel = line.Lower();
        } else if (line.Is("archWestModel")) {
            mFenceArch->mWestModel = line.Lower();
        } else if (line.Is("archPostModel")) {
            mFenceArch->mPostModel = line.Lower();
        } else if (line.Is("default")) {
            mFenceArches.SetDefault(mFenceArch);
        } else {
            ReadPartition(line, mFenceArch->mRules);
        }
    }

    void ReadDeckFoundation(const Line &line)
    {
        static constexpr const char *kKinds[] = {"", "deck", "foundation", "pool", "stage"};
        for (uint32_t kind = 1; kind < std::size(kKinds); ++kind) {
            if (!line.Is(kKinds[kind])) continue;
            DeckFoundation *const deck = mDeckFoundations.Define(line.Number());
            deck->mKey = line.Number();
            deck->mKind = kind;
        }
    }

    void ReadRoofPattern(const Line &line)
    {
        if (line.Is("roofPattern")) {
            mRoofPattern = mRoofPatterns.Define(line.Number());
            mRoofPattern->mKey = line.Number();
        } else if (!mRoofPattern) {
            return;
        } else if (line.Is("rooftop")) {
            mRoofPattern->mTop = line.Text();
        } else if (line.Is("rooftopbump")) {
            mRoofPattern->mBump = line.Text();
        } else if (line.Is("mayUseBump")) {
            mRoofPattern->mUseBump = line.Bool();
        } else if (line.Is("roofunder")) {
            mRoofPattern->mUnder = line.Text();
        } else if (line.Is("roofedges")) {
            mRoofPattern->mEdges = line.Text();
        } else if (line.Is("rooftrim")) {
            mRoofPattern->mTrim = line.Text();
        } else if (line.Is("default")) {
            mRoofPatterns.SetDefault(mRoofPattern);
        }
    }

    void ReadTerrainPaint(const Line &line)
    {
        if (line.Is("terrainPaint")) mTerrainPaints.Define(line.Text())->mName = line.Text();
    }

    Shelf<Pattern, const char *> mPatterns[kPatternTypes] = {HasName<Pattern>, HasName<Pattern>};
    Shelf<Wall, uint32_t> mWalls{HasKey<Wall>};
    Shelf<Fence, uint32_t> mFences{HasKey<Fence>};
    Shelf<HalfWall, uint32_t> mHalfWalls{HasKey<HalfWall>};
    Shelf<FenceArch, uint32_t> mFenceArches{HasKey<FenceArch>};
    Shelf<DeckFoundation, uint32_t> mDeckFoundations{HasKey<DeckFoundation>};
    Shelf<RoofPattern, uint32_t> mRoofPatterns{HasKey<RoofPattern>};
    Shelf<TerrainPaint, const char *> mTerrainPaints{HasName<TerrainPaint>};
    std::set<uint32_t> mUnknownParts; // asked for and not defined: each is named once

    // The product whose block a script is in.
    Pattern *mPattern = nullptr;
    Wall *mWall = nullptr;
    Fence *mFence = nullptr;
    FenceArch *mFenceArch = nullptr;
    RoofPattern *mRoofPattern = nullptr;
};

#pragma warning(pop)

} // namespace lotcatalog
