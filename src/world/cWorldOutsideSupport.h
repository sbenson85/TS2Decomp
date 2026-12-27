#pragma once
// nTSWorld::cWorldOutsideSupport (framework class 0xb21f9b20; size 0x60): which tile quadrants of the lot are out of
// doors, and the points precipitation falls on. The world database makes it (its slot 100); sounds, effects and object
// placement ask it. Method names are ours.
#include "rz/GameAllocator.h"
#include "rz/cRZRefCount.h"
#include "world/c3DArray.h"
#include "world/cWorldDB.h" // cIWorldObject, WorldTile, WorldPoint

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nTSWorld {

// A point precipitation lands on.
struct SamplePoint {
    float x, y, z;
};
using SamplePoints = std::vector<SamplePoint, GZServiceAllocator<SamplePoint>>; // as handed in by the lot skirt

// The interface (iid 0xb21f9b25; the face at +8). Positions are x, y and the level (WorldPoint).
class cIWorldOutsideSupport : public cIWorldObject {
public:
    virtual void Rebuild() = 0;                        // 5
    virtual void Clear() = 0;                          // 6: the grid is emptied
    virtual void SetShownLevel(int32_t level) = 0;     // 7: roof samples above this level are hidden
    virtual void SetRoofsShown(bool shown) = 0;        // 8
    virtual bool IsOutsideAt(const WorldPoint *position) = 0;                  // 9
    virtual bool IsOutside(const WorldTile *tile) = 0;                    // 10
    virtual bool IsOpenFloorAt(const WorldPoint *position, bool *blocked) = 0; // 11
    // 12: outside and not marked kCovered; `blocked` (optional): either mark is set.
    virtual bool IsOpenFloor(const WorldTile *tile, bool *blocked) = 0;
    virtual bool IsSnowedOnAt(const WorldPoint *position) = 0;   // 13
    virtual bool IsSnowedOn(const WorldTile *tile) = 0;     // 14
    virtual int32_t SnowAt(const WorldPoint *position) = 0;      // 15
    // 16: the snow's intensity there (0: none; 2 only where the snow can lie).
    virtual int32_t Snow(const WorldTile *tile) = 0;
    // 17, 18: the next of the surface points and of the basement points, below the world when it is not to be shown.
    // Slot 17 reads the surface arrays unchecked: its caller (the particle colliders, WorldColliders.cpp) runs on a
    // built lot, where Rebuild (FindSurfaceHeights) or the lot skirt's slot 19 call has sized them.
    virtual void NextSurfacePoint(SamplePoint *out) = 0;
    virtual void NextBasementPoint(SamplePoint *out) = 0;
    // 19: at most kSurfacePoints of them; the one caller (cLotSkirtBuild.cpp) hands in exactly that many.
    virtual void SetSurfacePositions(const SamplePoints *positions) = 0;
};

class cWorldOutsideSupport : public cRZUnknown, public cIWorldOutsideSupport {
public:
    static constexpr uint32_t kClassId = 0xb21f9b20;
    static constexpr uint32_t kIID = 0xb21f9b25;
    static constexpr uint32_t kSurfacePoints = 20000;
    static constexpr uint32_t kBasementPoints = 1000;
    static constexpr float kHidden = 10000.0f;  // taken off a point's height
    static constexpr float kRoofGap = 0.001f;
    // A tile's byte in the grid: bits 1, 2, 4, 8 are its outside quadrants.
    static constexpr uint8_t kBlocked = 0x10;
    static constexpr uint8_t kCovered = 0x20;
    // A surface point's flag byte: its level, and whether it is on a roof.
    static constexpr uint8_t kLevelMask = 0x7f;
    static constexpr uint8_t kOnRoof = 0x80;

    // The destructor (0x81d350; deleting form 0x81d3f0) is the compiler's.
    bool QueryInterface(uint32_t riid, void **out) override; // 0x81df10
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }

    bool Init() override { return true; } // folded 0x144910
    bool Shutdown() override;             // 0x81e0e0
    void Rebuild() override;              // 0x81e110
    void Clear() override;                // 0x81d6c0
    void SetShownLevel(int32_t level) override { mShownLevel = level; } // folded 0x1e5370
    void SetRoofsShown(bool shown) override { mRoofsShown = shown; }    // 0x6b7da0
    bool IsOutsideAt(const WorldPoint *position) override;                   // 0x81dd90
    bool IsOutside(const WorldTile *tile) override;                     // 0x81dd20
    bool IsOpenFloorAt(const WorldPoint *position, bool *blocked) override;  // 0x81dcf0
    bool IsOpenFloor(const WorldTile *tile, bool *blocked) override;    // 0x81dc60
    bool IsSnowedOnAt(const WorldPoint *position) override;                  // 0x81de10
    bool IsSnowedOn(const WorldTile *tile) override;                    // 0x81ddc0
    int32_t SnowAt(const WorldPoint *position) override;                     // 0x81dc30
    int32_t Snow(const WorldTile *tile) override;                       // 0x81d9f0
    void NextSurfacePoint(SamplePoint *out) override;                   // 0x81dea0
    void NextBasementPoint(SamplePoint *out) override;                  // 0x81de40
    void SetSurfacePositions(const SamplePoints *positions) override;                   // 0x81d410

    // The steps of Rebuild.
    void SizeGrid();                               // 0x81e490: to the lot's size, when it has none
    void MarkOpenRooms(int32_t level);             // 0x81e540: the rooms of a level below the top one
    void MarkOpenRoom(uint32_t room, int32_t level); // 0x81d480
    void FindSurfaceHeights();                     // 0x81d830
    void ScatterBasementPoints();                  // 0x81d6d0

    bool InGrid(const WorldTile &tile) const;

    ByteGrid mGrid;                          // +0x0c
    SamplePoints mSurfacePoints;             // +0x2c
    std::vector<uint8_t> mSurfaceFlags;      // +0x38
    SamplePoints mBasementPoints;            // +0x44
    int32_t mNextSurface = 0;                // +0x50
    int32_t mNextBasement = 0;               // +0x54
    int32_t mShownLevel = 0;                 // +0x58
    bool mRoofsShown = false;                // +0x5c
};
static_assert(sizeof(cWorldOutsideSupport) == 0x60, "cWorldOutsideSupport");
static_assert(offsetof(cWorldOutsideSupport, mGrid) == 0x0c && offsetof(cWorldOutsideSupport, mSurfacePoints) == 0x2c &&
                  offsetof(cWorldOutsideSupport, mSurfaceFlags) == 0x38 &&
                  offsetof(cWorldOutsideSupport, mBasementPoints) == 0x44 &&
                  offsetof(cWorldOutsideSupport, mNextSurface) == 0x50,
              "cWorldOutsideSupport members");

// The hook at the factory (0x81d980): the object's face at +8.
struct cWorldOutsideSupportAdapters {
    static cIWorldOutsideSupport *__cdecl Create();
};

} // namespace nTSWorld
