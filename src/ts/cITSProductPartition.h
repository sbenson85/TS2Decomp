#pragma once
// The interfaces of the catalogue's partitions: walls, half walls, fences and fence arches, which all stand on the edges
// between tiles. RVAs are 1.18.0.187; the ones beside a slot are the bodies of the class that has the state
// (ts/cTSProductPartition.h). Every interface is a virtual base of what derives from it.
#include "ts/cITSProduct.h"

#include <cstdint>

enum class PartitionKind : uint32_t {
    Wall = 0,
    Fence = 1,
    FenceArch = 2,
    HalfWall = 3,
    InvisibleWall = 4, // stops the light, and nothing is drawn (the script's invisibleLightBlocking)
    StageWall = 5,
    None = 0xffffffff,
};

// How far up a partition reaches (the script's verticalSpan). The partition manager keeps the partitions of the first
// three in a graph each.
enum class VerticalSpan : uint32_t {
    FixedHeight = 0,
    FloorToFloor = 1,
    FloorToRoof = 2,
    FloorToStairs = 3,
    FloorToFloorBasedCeiling = 4,
    Stage = 5, // stage walls only: no word of the script names it
    None = 0xffffffff,
};

enum class WallThickness : uint32_t {
    Standard = 0,
    None = 1,
    Unset = 0xffffffff,
};

// The tools a partition can be deleted with, one bit each.
namespace DeleteTools {
constexpr uint32_t kPartition = 1;
constexpr uint32_t kRoof = 2;
constexpr uint32_t kLevelRoom = 4;
constexpr uint32_t kModularStairs = 8;
} // namespace DeleteTools

// cITSProductPartition (44 slots of its own): what the build tools, the world and the lights ask a partition. Most of the
// setters have a script command of the same name (ts/cTSProductPartitionParser.h).
class cITSProductPartition : public virtual cITSProduct32BitGUID {
public:
    static constexpr uint32_t kIid = 0x8c9fedd0;

    // 0xc157bf (ret 4, the most-derived flag): out of line, as every interface's here.
    cITSProductPartition();

    virtual void SetPartitionId(uint32_t id) = 0;                           // 0  (0xc20462)
    virtual void SetKind(PartitionKind kind) = 0;                           // 1  (0x2b6de0)
    virtual void SetMayChangeSurface(bool may) = 0;                         // 2  (0xa0c2a0)
    virtual void SetMayAttachObjects(bool may) = 0;                         // 3  (0xa0c280)
    virtual void SetMayCutAway(bool may) = 0;                               // 4  (0xc2041a)
    virtual void SetRequiresFlatBottom(bool required) = 0;                 // 5  (0xc2043e)
    virtual void SetRequiresFlatTop(bool required) = 0;                    // 6  (0xc20450)
    virtual void SetSubmersible(bool submersible) = 0;                      // 7  (0xc204d4)
    virtual void SetMayPlaceDiagonally(bool may) = 0;                       // 8  (0xc2042c)
    virtual void SetVerticalSpan(VerticalSpan span) = 0;                    // 9  (0xa0e780)
    // UNKNOWN: slots 10 and 33 hold a set of bits: 0xf for a wall, 0xb a fence, 5 an arch, 0x10 an invisible wall, 0x20 a
    // stage wall. Slots 11 and 34 hold a number: 4 for walls and half walls, 1 for arches, 0 for fences. No call to the
    // getters was found but the copy's (0xc1ff57).
    virtual void SetUnidentifiedBits(uint32_t bits) = 0;                    // 10 (0x2b7710)
    virtual void SetUnidentifiedNumber(uint32_t number) = 0;                // 11 (0x9eeba0)
    virtual void SetBlocksLocomotion(bool blocks) = 0;                      // 12 (0xc2037b)
    virtual void SetBlocksPlacement(bool blocks) = 0;                       // 13 (0xc2038d)
    virtual void SetBearsLoad(bool bears) = 0;                              // 14 (0xc20357)
    virtual void SetBlocksLight(bool blocks) = 0;                           // 15 (0xc20369)
    virtual void SetHasLightMap(bool has) = 0;                              // 16 (0xa231d0)
    virtual void SetRendered(bool rendered) = 0;                            // 17 (0xc15e81)
    // 18 (0x9d97d0): which of the four catalogue entries of a wall this product is; each has its price and texts among the
    // product's variants.
    virtual void SetVariant(uint32_t variant) = 0;
    virtual void AddDeleteTools(uint32_t tools) = 0;                        // 19 (0xc1fe78)
    virtual void RemoveDeleteTools(uint32_t tools) = 0;                     // 20 (0xc2032b)
    virtual void SetRequiresSupportUnderneath(bool required) = 0;          // 21 (0xa232f0)
    // 22 (0xc1feba, a wall's 0xc207ff): interface `iid` of a new product that has all this one has.
    virtual void CreateCopy(uint32_t iid, void **out) = 0;
    // 23 (0x25f090): the number the world stores its partitions by; a half wall answers its fence's.
    virtual uint32_t GetPartitionId() = 0;
    virtual PartitionKind GetKind() = 0;                                    // 24 (0x259af0)
    virtual bool MayChangeSurface() = 0;                                    // 25 (0xa0bf50)
    virtual bool MayAttachObjects() = 0;                                    // 26 (0xa0bf40)
    virtual bool MayCutAway() = 0;                                          // 27 (0xc202b1)
    virtual bool RequiresFlatBottom() = 0;                                  // 28 (0xc2033f)
    virtual bool RequiresFlatTop() = 0;                                     // 29 (0xc2034b)
    virtual bool IsSubmersible() = 0;                                       // 30 (0xc204e6)
    virtual bool MayPlaceDiagonally() = 0;                                  // 31 (0xc202bd)
    virtual VerticalSpan GetVerticalSpan() = 0;                             // 32 (0x2b7350)
    virtual uint32_t GetUnidentifiedBits() = 0;                             // 33 (0x2b7410)
    virtual uint32_t GetUnidentifiedNumber() = 0;                           // 34 (0x9d3f10)
    virtual bool BlocksLocomotion() = 0;                                    // 35 (0xc1fea2)
    virtual bool BlocksPlacement() = 0;                                     // 36 (0xc1feae)
    virtual bool BearsLoad() = 0;                                           // 37 (0xc1fe8a)
    virtual bool BlocksLight() = 0;                                         // 38 (0xc1fe96)
    virtual bool HasLightMap() = 0;                                         // 39 (0xa22c80)
    virtual bool IsRendered() = 0;                                          // 40 (0xc15c4d)
    virtual uint32_t GetVariant() = 0;                                      // 41 (0x262980)
    virtual bool HasDeleteTools(uint32_t tools) = 0;                        // 42 (0xc204f2): any of them
    virtual bool RequiresSupportUnderneath() = 0;                           // 43 (0xa22ce0)
};

// cITSProductWall (4 slots of its own). The RVAs are cTSProductWall's bodies.
class cITSProductWall : public virtual cITSProductPartition {
public:
    static constexpr uint32_t kIid = 0x09da4246;

    cITSProductWall(); // 0xc1707b

    virtual void SetDefaultPatternName(const char *name) = 0; // 0 (0xc20afa): kept in lower case
    virtual void SetThickness(WallThickness thickness) = 0;   // 1 (0x9f3220)
    virtual const char *GetDefaultPatternName() = 0;          // 2 (0xc2090d)
    virtual WallThickness GetThickness() = 0;                 // 3 (0x9d9280)
};

// cITSProductFence (12 slots of its own). The RVAs are cTSProductFence's bodies. The models' names are kept in lower case.
class cITSProductFence : public virtual cITSProductPartition {
public:
    static constexpr uint32_t kIid = 0xaad51b06;

    cITSProductFence(); // 0xc1577c

    virtual void SetRailModelName(const char *name) = 0;     // 0  (0xc15f2f)
    virtual void SetDiagRailModelName(const char *name) = 0; // 1  (0xc15e2d)
    virtual void SetPostModelName(const char *name) = 0;     // 2  (0xc15ef1)
    // 3 (0xa231f0): a post at both ends of a run and at every `tiles`th tile between them (0x792716); 0 for the ends only.
    virtual void SetPostSpacing(uint32_t tiles) = 0;
    // 4 (0xa231d0) and 5 (0xc15e81): no script command sets either.
    virtual void SetIgnoredBySunHeight(bool ignored) = 0;
    virtual void SetDividesRooms(bool divides) = 0;
    virtual const char *GetRailModelName() = 0;              // 6  (0xc15d45)
    virtual const char *GetDiagRailModelName() = 0;          // 7  (0xc15bec)
    virtual const char *GetPostModelName() = 0;              // 8  (0xc15cb7)
    virtual uint32_t GetPostSpacing() = 0;                   // 9  (0x9d9580)
    virtual bool IsIgnoredBySunHeight() = 0;                 // 10 (0xa22c80): the sun's height map leaves the fence out
    virtual bool DividesRooms() = 0;                         // 11 (0xc15c4d): as a wall that bears load does
};

// cITSProductHalfWall (1 slot of its own): a low wall with a fence's rail on top, and a fence itself to the world.
class cITSProductHalfWall : public virtual cITSProductWall, public virtual cITSProductFence {
public:
    static constexpr uint32_t kIid = 0x2f415e24;

    cITSProductHalfWall(); // 0xc1701c

    virtual void SetFence(cITSProductFence *fence) = 0; // 0 (0xc17752)
};

// cITSProductFenceArch (8 slots of its own): the models of an arch between fences, their names kept in lower case. The RVAs
// are cTSProductFenceArch's bodies.
class cITSProductFenceArch : public virtual cITSProductPartition {
public:
    static constexpr uint32_t kIid = 0x0b4ce79b;

    cITSProductFenceArch(); // 0xc22506

    virtual void SetCenterModelName(const char *name) = 0;   // 0 (0xc22b5a)
    virtual void SetEastModelName(const char *name) = 0;     // 1 (0xc22b7f)
    virtual void SetWestModelName(const char *name) = 0;     // 2 (0xc22bc6)
    virtual void SetArchPostModelName(const char *name) = 0; // 3 (0xc22ba4)
    virtual const char *GetCenterModelName() = 0;            // 4 (0xc228b8)
    virtual const char *GetEastModelName() = 0;              // 5 (0xc228cb)
    virtual const char *GetWestModelName() = 0;              // 6 (0xc228ee)
    virtual const char *GetArchPostModelName() = 0;          // 7 (0xc228de)
};
