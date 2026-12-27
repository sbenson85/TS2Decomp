#pragma once
// nTSWorld::cWorldRoof (framework class 0xab9406aa; size 0x50): the lot's roofs, kept per level and keyed by id. The
// world database makes it (its slot 36 hands out the +8 face) and saves and loads it with itself; build mode adds and
// removes roofs, and the lighting, shadow and wall code ask it for heights, normals and gable ends. Method names are
// ours.
#include "gz/cIGZSerializable.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/GameAllocator.h"
#include "rz/cRZRefCount.h"
#include "world/cBaseRoofType.h"
#include "world/cWorldDB.h" // cIWorldLayer, cIWorldDB, WorldPoint, WorldRef

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace nTSWorld {

using RoofIds = std::vector<int32_t, GZServiceAllocator<int32_t>>;

// The interface (iid 0xab9406b1; the face at +8). Points are {x, y, level} (WorldPoint); corners a and b are three
// words too, x, y and the level as a float-sized integer word read by the roof types (tRoofCorner).
class cIWorldRoof : public cIWorldLayer {
public:
    virtual void PostAllRoofsChanged() = 0; // 8: a "changed" message for every roof
    // 9: a roof of `type` (1 to 22) between the corners a and b; id -1 takes the next one. The id, or -1 for an unknown
    // type. Posts the "added" message and the "changed" ones around its level.
    virtual int32_t AddRoof(const tRoofCorner *a, const tRoofCorner *b, int32_t type, float pitch,
                            uint32_t unidentifiedWord, int32_t id) = 0;
    // 10: as 9 at the layer's pitch, posting nothing.
    virtual int32_t AddRoofQuietly(const tRoofCorner *a, const tRoofCorner *b, int32_t type, uint32_t unidentifiedWord,
                                   int32_t id) = 0;
    virtual void PostRefresh() = 0;                  // 11: the "refresh" message
    virtual bool RemoveRoof(int32_t id) = 0;         // 12: DeleteRoof, then the "changed" messages around its level
    virtual bool DeleteRoof(int32_t id) = 0;         // 13: removed, with the "removed" (and support) messages
    // 14: the roof layer's is the folded `return false` 0x18a7a0, and nothing calls it.
    virtual bool UnidentifiedSlot14(uint32_t unidentified) = 0;
    virtual bool PostLevelChanged(int32_t level) = 0; // 15: "changed" for the roofs two levels either side
    virtual void SetRoofPattern(uint32_t key) = 0;    // 16
    virtual void SetPitch(float pitch) = 0;           // 17: every roof (but types 7, 9 and 22) re-pitched
    virtual void SetRoofPitch(int32_t id, float pitch) = 0; // 18
    virtual void SetVisible(bool visible) = 0;        // 19: stores the flag and posts the visibility message
    virtual bool IsVisible() = 0;                     // 20
    virtual uint32_t GetRoofCount() = 0;              // 21
    // 22: the highest roof over the point among the roofs on its level (with gableEndsOnly, only those whose gable end
    // the point is on, and only roofs with gable ends decide whether any counted); the ground one level up when none
    // counts.
    virtual float CeilingHeightAt(const WorldPoint *point, bool gableEndsOnly) = 0;
    // 23: as 22 (without the flag), a height of -FLT_MAX (no roof there) not counted.
    virtual float RoofCeilingHeightAt(const WorldPoint *point) = 0;
    // 24: the highest CeilingHeightAt over the levels that have a roof at (x, y); *outLevel the level that gave it.
    virtual float TopRoofHeight(float x, float y, int32_t *outLevel, bool includeEaves) = 0;
    virtual tRoofObject *GetRoof(int32_t id) = 0;     // 25: null when there is none
    // 26: the ids on the level (nearby: the level below to two above); appended.
    virtual void GetRoofIdsOnLevel(RoofIds *out, int32_t level, bool nearby) = 0;
    virtual void GetRoofIdsOfType(RoofIds *out, int32_t level, int32_t type) = 0; // 27
    virtual void GetAllRoofIds(RoofIds *out) = 0;     // 28
    // 29: the ids on the level whose roof overlaps the rectangle.
    virtual void ListRoofsInRect(RoofIds *out, int32_t level, float x0, float x1, float y0, float y1) = 0;
    // 30: the roof's height at (x, y) (interpolated or the cell's), 0 for an id not held.
    virtual float RoofHeightAt(int32_t id, float x, float y, int32_t level, bool interpolate) = 0;
    virtual bool HasRoofAt(const WorldPoint *point, bool includeEaves) = 0;      // 31
    virtual bool RoofContainsPoint(int32_t id, const float *point) = 0;          // 32
    virtual uint8_t RidgeEdgesAt(int32_t id, float x, float y, int32_t level) = 0; // 33
    virtual uint8_t HipEdgesAt(int32_t id, float x, float y, int32_t level) = 0;   // 34
    virtual bool IsOverEavesAt(int32_t id, float x, float y) = 0;                // 35
    virtual bool HasGableEnds(int32_t id) = 0;                                   // 36
    virtual bool IsOnAnyGableEnd(const WorldPoint *point) = 0;                   // 37
    virtual uint32_t GetRoofPattern() = 0;                                       // 38
    virtual bool IsOnGableEnd(int32_t id, const WorldPoint *point) = 0;          // 39
    // 40: false when a roof over the point (or the level below) lies between 0.1 and `clearance` above the ground.
    virtual bool IsClearOfRoofs(float clearance, const WorldPoint *point, bool nearCorners) = 0;
    virtual bool TileUnderRoof(const int32_t *tile) = 0;                         // 41: inside a type 6 roof's walls
    virtual float GetPitch() = 0;                                                // 42
    // 43: the mean of the distinct normals of the roofs meeting at the top of (x, y); false for fewer than two.
    virtual bool RoofNormalAt(float x, float y, int32_t level, float *normal) = 0;
    // 44: the roof's normal at (x, y) when its height there is `height`.
    virtual bool SurfaceNormalAt(int32_t id, float x, float y, float height, float *normal) = 0;
};

class cWorldRoof : public cRZUnknown, public cIWorldRoof, public cIGZSerializable {
public:
    static constexpr uint32_t kClassId = 0xab9406aa;
    static constexpr uint32_t kIID = 0xab9406b1;
    static constexpr uint32_t kSerializableIID = 0xe4fda3d4;
    static constexpr uint32_t kLevelSlots = 16;
    static constexpr uint32_t kAddedMessage = 0x8b994da6;
    static constexpr uint32_t kChangedMessage = 0xcb9d88e3;
    static constexpr uint32_t kRemovedMessage = 0xab994dc0;
    static constexpr uint32_t kSupportMessage = 0x2c706877;
    static constexpr uint32_t kRefreshMessage = 0xed3df029;
    static constexpr uint32_t kVisibilityMessage = 0xac6c30cb;

    cWorldRoof() = default;    // 0x80d0e0
    ~cWorldRoof() noexcept override = default; // 0x80d300 (deleting form 0x80d370)

    bool QueryInterface(uint32_t riid, void **out) override; // 0x80f370 (thunks 0x80f3bb, 0x80f3c3)
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }

    bool Init() override;              // 0x80e8d0
    bool Shutdown() override;          // 0x810270
    // Write, Load and Reset leave a constant / a success flag in eax; their only callers (cWorldDB's Write, Load and
    // Reset, through cIWorldLayer, shared with the pools) discard it.
    void Write(void *writer) override; // 0x80ff70 (folded with the pools') eax-ignored: cWorldDB discards it
    void Load(void *segment) override; // 0x80f1b0 (folded with the pools') eax-ignored: cWorldDB discards it
    void Reset() override;             // 0x80e970 eax-ignored: cWorldDB discards it
    void PostAllRoofsChanged() override; // 0x8102b0
    int32_t AddRoof(const tRoofCorner *a, const tRoofCorner *b, int32_t type, float pitch, uint32_t unidentifiedWord,
                    int32_t id) override; // 0x80d410
    int32_t AddRoofQuietly(const tRoofCorner *a, const tRoofCorner *b, int32_t type, uint32_t unidentifiedWord,
                           int32_t id) override; // 0x80dd90
    void PostRefresh() override;                 // 0x810420
    bool RemoveRoof(int32_t id) override;        // 0x80f580
    bool DeleteRoof(int32_t id) override;        // 0x80f5f0
    bool UnidentifiedSlot14(uint32_t) override { return false; } // 0x18a7a0 (folded)
    bool PostLevelChanged(int32_t level) override;               // 0x8104c0
    void SetRoofPattern(uint32_t key) override { mPattern = key; } // 0x20c6f0 (folded)
    void SetPitch(float pitch) override;                         // 0x810090
    void SetRoofPitch(int32_t id, float pitch) override;         // 0x80ffa0
    void SetVisible(bool visible) override;                      // 0x810170
    bool IsVisible() override { return mVisible != 0; }          // 0x44c530 (folded)
    uint32_t GetRoofCount() override { return static_cast<uint32_t>(mRoofLevels.size()); } // 0x147d00 (folded)
    float CeilingHeightAt(const WorldPoint *point, bool gableEndsOnly) override; // 0x80fc30
    float RoofCeilingHeightAt(const WorldPoint *point) override;                 // 0x80fd90
    float TopRoofHeight(float x, float y, int32_t *outLevel, bool includeEaves) override; // 0x80fb50
    tRoofObject *GetRoof(int32_t id) override;                                   // 0x80fed0
    void GetRoofIdsOnLevel(RoofIds *out, int32_t level, bool nearby) override;   // 0x80d570
    void GetRoofIdsOfType(RoofIds *out, int32_t level, int32_t type) override;   // 0x80d680
    void GetAllRoofIds(RoofIds *out) override;                                   // 0x80d390
    void ListRoofsInRect(RoofIds *out, int32_t level, float x0, float x1, float y0, float y1) override; // 0x80ddc0
    float RoofHeightAt(int32_t id, float x, float y, int32_t level, bool interpolate) override;          // 0x80e650
    bool HasRoofAt(const WorldPoint *point, bool includeEaves) override;         // 0x80e9c0
    bool RoofContainsPoint(int32_t id, const float *point) override;             // 0x80f0a0
    uint8_t RidgeEdgesAt(int32_t id, float x, float y, int32_t level) override;  // 0x80eff0
    uint8_t HipEdgesAt(int32_t id, float x, float y, int32_t level) override;    // 0x80ef40
    bool IsOverEavesAt(int32_t id, float x, float y) override;                   // 0x80eb40
    bool HasGableEnds(int32_t id) override;                                      // 0x80f150
    bool IsOnAnyGableEnd(const WorldPoint *point) override;                      // 0x80ea50
    uint32_t GetRoofPattern() override { return mPattern; }                      // 0x1674b0 (folded)
    bool IsOnGableEnd(int32_t id, const WorldPoint *point) override;             // 0x80ebf0
    bool IsClearOfRoofs(float clearance, const WorldPoint *point, bool nearCorners) override; // 0x80e2d0
    bool TileUnderRoof(const int32_t *tile) override;                            // 0x80e490
    float GetPitch() override { return mPitch; }                                 // 0x1547a0 (folded)
    bool RoofNormalAt(float x, float y, int32_t level, float *normal) override;  // 0x80deb0
    bool SurfaceNormalAt(int32_t id, float x, float y, float height, float *normal) override; // 0x80e180

    bool Write(ifaces::cIGZOStream *stream) override; // 0x810690
    bool Read(ifaces::cIGZIStream *stream) override;  // 0x80f3d0
    uint32_t GetGZCLSID() override { return kClassId; } // 0x80e640

    // 0x80d6e0: makes and stores the roof (id -1: the next one); the id, or -1 for an unknown type.
    int32_t StoreRoof(const tRoofCorner *a, const tRoofCorner *b, int32_t type, float pitch, uint32_t unidentifiedWord,
                      int32_t id);
    // 0x80e760: as RoofHeightAt (interpolated), except a roof one level up that reports -1 (no height) gives the
    // ground under it plus 0.001 when nearCorners and the point is near its corners, else 0.
    double RoofHeightAbove(int32_t id, float x, float y, int32_t level, bool nearCorners);
    // 0x80f170: the types with gable ends.
    static bool __cdecl HasGableEndsType(int32_t type);
    // 0x80f1f0: whether the point (x, y) lies on the diagonal edge `edge` (0 to 3) of the ordered corners lo, hi
    // (their whole tiles).
    static bool __cdecl OnDiagonalEdge(const float *lo, const float *hi, const float *point, int32_t edge);

    using LevelRoofs = std::unordered_map<int32_t, cRZAutoRefCount<cBaseRoofType>>;

    // The roof stored under id on its level, or null.
    cBaseRoofType *FindRoof(int32_t id) const;

    std::vector<LevelRoofs> mLevels;                // +0x10 per level, the roofs by id
    std::unordered_map<int32_t, int32_t> mRoofLevels; // +0x1c each id's level
    WorldRef<cIWorldDB> mWorld;                     // +0x3c set by Init
    uint32_t mLastId = 0;                           // +0x40 the highest id given out
    uint32_t mPattern = 0;                          // +0x44 the roof pattern's key
    uint8_t mVisible = 1;                           // +0x48 SetVisible stores it; IsVisible reads it
    float mPitch = 0.5f;                            // +0x4c the pitch AddRoofQuietly gives
};
static_assert(sizeof(cWorldRoof) == 0x50, "cWorldRoof");
static_assert(offsetof(cWorldRoof, mLevels) == 0x10 && offsetof(cWorldRoof, mRoofLevels) == 0x1c &&
                  offsetof(cWorldRoof, mWorld) == 0x3c && offsetof(cWorldRoof, mLastId) == 0x40 &&
                  offsetof(cWorldRoof, mPattern) == 0x44 && offsetof(cWorldRoof, mVisible) == 0x48 &&
                  offsetof(cWorldRoof, mPitch) == 0x4c,
              "cWorldRoof members");

// Entry point of the factory the class director registers.
struct cWorldRoofAdapters {
    static cIWorldRoof *__cdecl Create(); // 0x80e5e0: a new roof layer's interface, no reference taken
};

} // namespace nTSWorld
