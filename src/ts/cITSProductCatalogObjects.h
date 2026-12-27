#pragma once
// The interfaces of four kinds of catalogue product: roof patterns, the user tools the catalogue offers beside its objects,
// the objects themselves and the neighbourhood's decorations. RVAs are 1.18.0.187; the ones beside a slot are the bodies of
// the class that has the state (ts/cTSProductCatalogObjects.h). Every interface is a virtual base of what derives from it.
#include "ts/cITSProduct.h"

#include <cstdint>

class cIGZString;
class cITSObjectSelector;

// cITSProductRoofPattern (14 slots of its own): the textures of a roof. "Under" is the roof's lower side.
class cITSProductRoofPattern : public virtual cITSProduct32BitGUID {
public:
    static constexpr uint32_t kIid = 0xcbd7624f;

    // 0xc1652a (ret 4, the most-derived flag): out of line, as every interface's here.
    cITSProductRoofPattern();

    virtual void SetRoofPatternId(uint32_t id) = 0;       // 0  (0xc16ad6)
    virtual void SetTopTexture(const char *name) = 0;     // 1  (0xc16a4e)
    virtual void SetTopBumpTexture(const char *name) = 0; // 2  (0xc16a29)
    virtual void SetMayUseBump(bool mayUseBump) = 0;      // 3  (0xa232f0)
    virtual void SetUnderTexture(const char *name) = 0;   // 4  (0xc16a95)
    virtual void SetEdgesTexture(const char *name) = 0;   // 5  (0xc151d7)
    virtual void SetTrimTexture(const char *name) = 0;    // 6  (0xc16a73)
    virtual uint32_t GetRoofPatternId() = 0;              // 7  (0xc16b1e)
    virtual const char *GetTopTexture() = 0;              // 8  (0xc16942)
    virtual const char *GetTopBumpTexture() = 0;          // 9  (0xc1692f)
    virtual bool MayUseBump() = 0;                        // 10 (0xa22ce0)
    virtual const char *GetUnderTexture() = 0;            // 11 (0xc14fb3)
    virtual const char *GetEdgesTexture() = 0;            // 12 (0xc15233)
    virtual const char *GetTrimTexture() = 0;             // 13 (0xc16955)
};

// cITSProductUserToolProxy (2 slots of its own): a catalogue entry that picks up a user tool instead of an object.
class cITSProductUserToolProxy : public virtual cITSProduct {
public:
    static constexpr uint32_t kIid = 0xec716b82;

    cITSProductUserToolProxy(); // 0xc24c47

    virtual void SetUserToolClassId(uint32_t classId) = 0; // 0 (0xc24e43): its hexadecimal digits are the key text
    virtual uint32_t GetUserToolClassId() = 0;             // 1 (0x2b6340)
};

// cITSProductObject (2 slots of its own): an object of the buy or build catalogue.
class cITSProductObject : public virtual cITSProduct {
public:
    static constexpr uint32_t kIid = 0x69da3f9f;

    cITSProductObject(); // 0xc15249

    // 0 (0xc155d8): the object, counted; the whole catalogue entry is taken from it. Never null.
    virtual void SetSelector(cITSObjectSelector *selector) = 0;
    virtual cITSObjectSelector *GetSelector() = 0; // 1 (0x2b6340)
};

// What a neighbourhood decoration is, as a package's "sort" property names it: flora has an occupant class of its own, the
// others are props.
enum class NeighborhoodObjectKind : uint32_t {
    Flora = 0,
    Stone = 1,
    Landmark = 2,
    Effects = 3,
    Misc = 4,
};

// Where a decoration can be put.
enum class NeighborhoodPlacementSurface : uint32_t {
    Land = 0,
    Water = 1,
    Any = 2,
};

// In a namespace of its own because ts/cTSNHoodOccupant.h has a partial view of this interface under the same name, which the
// neighbourhood's occupants and tools still use: one program cannot have both as ::cITSProductNeighborhoodObject.
namespace nTSCatalogProducts {

// cITSProductNeighborhoodObject (14 slots of its own): a decoration of the neighbourhood. The catalogue makes them from
// packages (0xc13814-0xc13bfb); the flags are the package properties "allowedinlot", "removeonlotplop" and "allowedonroad".
class cITSProductNeighborhoodObject : public virtual cITSProduct32BitGUID {
public:
    static constexpr uint32_t kIid = 0x2c649910;

    cITSProductNeighborhoodObject(); // 0xc16b51

    virtual void SetKind(NeighborhoodObjectKind kind) = 0;                       // 0  (0x2b6d00)
    virtual void SetModelName(const cIGZString &name) = 0;                       // 1  (0xc16f88)
    virtual void SetAllowedInLot(bool allowed) = 0;                              // 2  (0xc16eeb)
    virtual void SetRemovedOnLotPlop(bool removed) = 0;                          // 3  (0xc16fc4)
    virtual void SetAllowedOnRoad(bool allowed) = 0;                             // 4  (0xc16efd)
    virtual void SetPlacementSurface(NeighborhoodPlacementSurface surface) = 0; // 5  (0xa232a0)
    virtual void SetHeight(float height) = 0;                                    // 6  (0xa103c0)
    virtual NeighborhoodObjectKind GetKind() = 0;                                // 7  (0x25f090)
    virtual const cIGZString *GetModelName() = 0;                                // 8  (0xc16e57)
    virtual bool IsAllowedInLot() = 0;                                           // 9  (0xc16d8f)
    virtual bool IsRemovedOnLotPlop() = 0;                                       // 10 (0xc16ff7)
    virtual bool IsAllowedOnRoad() = 0;                                          // 11 (0xc16d9b)
    virtual NeighborhoodPlacementSurface GetPlacementSurface() = 0;              // 12 (0x2629a0)
    // 13 (0xa101c0): the model's height; negative until an occupant has measured the model.
    virtual float GetHeight() = 0;
};

} // namespace nTSCatalogProducts
