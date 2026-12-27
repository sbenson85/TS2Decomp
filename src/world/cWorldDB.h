#pragma once
// nTSWorld::cWorldDB (RVAs 1.18.0.187): the world database service (system service id 0x4a037ee3, priority -1,000,001; class id
// 0x49ff7d76, cIWorldDB iid 0x49ff7d6f). 0xd4 bytes, /O2. It holds the lot's bounds and level range, the tile grids of the
// floors (pattern ids and rotations of two layers, elevations, visibility, a byte grid, the objects on each tile, deck
// foundation markers, awnings), the world objects the framework makes (terrain, roofs, pools, partitions, ...) and the
// pattern name table, and posts a message for every change while mPostMessages is set.
//
// Faces (RTTI order): +0 cRZSystemService / cIGZSystemService (game vtable 0xebb4b0, 20 slots: 13-19 the class's own),
// +4 cRZUnknownMT (0xebb504), +0x1c nTSWorld::cIWorldDB / cIGZSerializable (0xebb520, 101 slots), +0x20 cIGZMessageTarget2
// (0xebb6b8). The original's +0x1c slot bodies take `this` as that face and reach the fields at face-relative offsets; ours
// are members. Calls the original makes through its own vtable (the bounds getters, the pattern getters, IsInside, ...) are
// virtual calls here too.
//
// Standalone shape (docs/standalone-shape.md): the constructor 0xd0b6c0 is called only by cTSAppFW::AddApplicationServicesHere
// (ours); its hook builds our class (placement new). The vtables are referenced only by the constructor and the destructor
// 0xd0b960, so every object carries ours. Slots still game code forward to their originals on the cIWorldDB face, every
// argument and result a whole dword; their RVAs are the constructor entry's original_calls.
//
// A tile is addressed by (x, y, level) and a mask of its four segments (WorldTile). Grid element (x, y, level), relative to
// the origin (mMinX, mMinY, mMinLevel; 0xd13780 subtracts it), is data[(sizeX * level + x) * sizeY + y].
#include "gz/cGZDBSegmentPackedFile.h" // GZServiceAllocator
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZSerializable.h"
#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"
#include "game/vtable.h"
#include "rz/RZSystemServiceBase.h"
#include "rz/cRZString.h"
#include "sg/FootprintRects.h" // slot 21 takes an object's footprint rectangles
#include "ts/cCheatCommand.h"
#include "world/c3DArray.h"
#include "world/cStringMap.h"
#include "world/cVertexLayer.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include "rz/MessageIdSet.h"
#include <vector>

class cIGZString;
class cIPatternProduct;
class cITSCatalog;
class cITSLotInfo;
class cITSNeighborhood;

namespace nTSWorld {

// A tile: x, y, level and the mask of its four segments (bit i = segment i; read as a signed byte). 0x10 bytes as passed.
struct WorldTile {
    int32_t x, y, level;
    int8_t segments;
    uint8_t pad[3];
};
static_assert(sizeof(WorldTile) == 0x10, "WorldTile");

// A tile without the mask, relative to the origin: the elements of the object-cell sets (+0xb8) and of slot 24's vector.
// Ordered by x, then y, then level.
struct WorldCell {
    int32_t x, y, level;
};
static_assert(sizeof(WorldCell) == 0xc, "WorldCell");
struct WorldCellLess {
    bool operator()(const WorldCell &a, const WorldCell &b) const
    {
        if (a.x != b.x) return a.x < b.x;
        if (a.y != b.y) return a.y < b.y;
        return a.level < b.level;
    }
};
using ObjectCellSet = std::set<WorldCell, WorldCellLess>;
// The cells slot 24 copies out (its buffer from the allocator service: the game frees it there, 0x197100).
using WorldCellList = std::vector<WorldCell, GZServiceAllocator<WorldCell>>;
static_assert(sizeof(ObjectCellSet) == 8, "MSVC 14.40 set");

// A position in world units (x, y as floats, the level an integer): slots 25, 69 and Slot22.
struct WorldPoint {
    float x, y;
    int32_t level;
};


// A pattern name: the pattern table's interned text (null for none). Returned by value (through the hidden pointer).
struct WorldName {
    const char *text;
};
static_assert(sizeof(WorldName) == 4, "WorldName");

// Two words returned by value (slot 60: the awning tile; -1, -1 off the lot).
struct WorldPair {
    uint32_t first, second;
};

// The grids (nTSWorld::c3DArray<T>, world/c3DArray.h): Init builds ours; the game's slots 9 and 11 still build some with
// the game's vtables. The database indexes them directly.

// The pattern table (+0xc0): nTSWorld::cStringMap<unsigned short> (world/cStringMap.h). Its slot 7 maps a name to an id,
// slot 8 an id to a name, slot 9 hands out a new id. The world database keeps the use counts in its maps itself (0xd138d0).
using PatternTable = cStringMap;

// The set slot 47 fills (nodes from the allocator service, 0x14 bytes).
using PatternNameSet = std::set<const char *, PatternNameLess, GZServiceAllocator<const char *>>;

// A cRZString as a value (the hook-shaped string's own constructor and destructor bodies).
struct WorldString {
    union {
        cRZString s;
    };
    WorldString() { s.Construct(); }
    explicit WorldString(const char *text) { s.Construct(text); }
    WorldString(const WorldString &) = delete;
    WorldString &operator=(const WorldString &) = delete;
    ~WorldString() { s.Destruct(); }
};
static_assert(sizeof(WorldString) == 0x20, "cRZString");

// A counted pointer to a framework object, a grid or a table (AddRef / Release through cIGZUnknown).
template <class T> class WorldRef {
public:
    WorldRef() = default;
    WorldRef(const WorldRef &) = delete;
    WorldRef &operator=(const WorldRef &) = delete;
    ~WorldRef() noexcept(false)
    {
        if (T *const obj = Get()) obj->Release();
    }
    // The new one counted and stored, then the old one released; nothing for the same pointer.
    void Assign(T *ptr)
    {
        T *const old = Get();
        if (ptr == old) return;
        if (ptr) ptr->AddRef();
        mObject = ptr;
        if (old) old->Release();
    }
    // The held one released, the member nulled first.
    void Clear()
    {
        if (T *const old = Get()) {
            mObject = nullptr;
            old->Release();
        }
    }
    // For an out-parameter (CreateInstance / GetClassObject): what is held is released (nulled first),
    // and the underlying void* slot is handed out directly without pointer-punning.
    void **Out()
    {
        Clear();
        return &mObject;
    }
    T *Get() const { return static_cast<T *>(mObject); }
    T *operator->() const { return static_cast<T *>(mObject); }
    explicit operator bool() const { return mObject != nullptr; }

private:
    void *mObject = nullptr;
};
static_assert(sizeof(WorldRef<cIGZUnknown>) == 4, "WorldRef");

class cIWorldDB;

// The framework's world objects (terrain, roofs, pools, partitions, outside support, the proxy manager) share slots 3 and 4:
// Init and Shutdown run by the database's own (results unused).
class cIWorldObject : public cIGZUnknown {
public:
    virtual bool Init() = 0;     // 3
    virtual bool Shutdown() = 0; // 4
};

// The records cWorldTerrain's slots take.
struct TerrainPoint {
    int32_t x, y;
};
struct TerrainRect {
    int32_t x0, y0, x1, y1; // paint vertices, inclusive
};
struct TerrainTileQuarter {
    int32_t x, y;  // the tile
    uint32_t side; // 0-3: which of its four triangles
};
struct TerrainPlane {
    float a, b, c, d;
};
// The vectors the terrain hands out or grows come from the allocator service.
template <class T> using TerrainList = std::vector<T, GZServiceAllocator<T>>;
struct TerrainHeightChange {
    int32_t x, y;
    float previous, current;
};

// nTSWorld::cWorldTerrain (framework class 0x4b58975b, iid 0xeb589762; the face at +8): the lot's corner heights, its water
// and its terrain paint (world/cWorldTerrain.h).
class cIWorldTerrain : public cIWorldObject {
public:
    virtual bool Write(void *segment) = 0;                                    // 5
    virtual bool Load(void *segment, cITSLotInfo *lot) = 0;                   // 6 (the lot may be null)
    virtual bool CreateForLot(int32_t lotId, void *segment) = 0;              // 7
    virtual bool CreateFromSegment(int32_t lotId, void *segment) = 0;         // 8 (lots flagged 0x80)
    virtual void SetSize(int32_t width, int32_t height) = 0;                  // 9
    virtual void SetHeight(int32_t x, int32_t y, float height) = 0;           // 10
    virtual float GetHeightAt(float x, float y) = 0;                          // 11: interpolated
    virtual float GetHeight(int32_t x, int32_t y) = 0;                        // 12: the corner height
    virtual bool IsAboveGround(int32_t x, int32_t y) = 0;                     // 13
    virtual bool IsWater(int32_t x, int32_t y) = 0;                           // 14
    virtual float GetWaterSurfaceOffset() = 0;                                // 15
    virtual float GetWaterDepthThreshold() = 0;                               // 16
    virtual void UpdateWater(const TerrainList<TerrainPoint> &points, bool flatten,
                             TerrainList<TerrainHeightChange> &changes) = 0;  // 17
    virtual uint8_t GetPaintLayer(const cIGZString &name) = 0;                // 18: added when new
    virtual void GetPaintLayerName(uint8_t layer, cIGZString *out) = 0;       // 19
    virtual uint32_t GetPaintLayerCount() = 0;                                // 20
    virtual bool UsesPaint(const cIGZString &name) = 0;                       // 21
    virtual int32_t GetVerticesPerTile() = 0;                                 // 22
    virtual void AddPaint(uint8_t layer, int32_t x, int32_t y, uint8_t add, uint8_t reduceOthers) = 0; // 23
    virtual void SetPaint(uint8_t layer, int32_t x, int32_t y, uint8_t value) = 0;      // 24
    virtual void ReducePaint(int32_t x, int32_t y, uint8_t amount) = 0;                 // 25
    virtual void ClearPaint(int32_t x, int32_t y) = 0;                                  // 26
    virtual void RemovePaint(uint8_t layer, int32_t x, int32_t y, uint8_t amount) = 0;  // 27
    virtual void RemovePaintLayer(uint8_t layer) = 0;                                   // 28
    virtual void NormalizePaint(const TerrainRect &rect) = 0;                           // 29
    virtual uint8_t GetPaintWeight(uint8_t layer, int32_t x, int32_t y) = 0;            // 30
    virtual uint8_t GetPaintTotal(int32_t x, int32_t y) = 0;                            // 31
    virtual void GetVertexLayers(int32_t x, int32_t y, TerrainList<uint8_t> &layers) = 0;   // 32
    virtual void GetTileLayers(const TerrainPoint &tile, TerrainList<uint8_t> &layers) = 0; // 33
    virtual uint8_t *GetPaintWeights(uint8_t layer) = 0;                                // 34
    virtual bool VertexHasPaint(uint8_t layer, int32_t x, int32_t y) = 0;               // 35
    virtual void FadePaintByPlane(const TerrainTileQuarter &quarter, const TerrainPlane &plane) = 0; // 36
    virtual void ClearTileQuarterPaint(const TerrainTileQuarter &quarter) = 0;          // 37
    virtual void GetVertexPosition(int32_t x, int32_t y, float *outX, float *outY) = 0; // 38; eax-ignored: eax holds outY (the last argument); no result
    virtual void PaintLotTerrain(cITSLotInfo *lot) = 0;                                 // 39
    virtual void GetBasePaintName(cIGZString &out) = 0;                                 // 40
};

// nTSWorld::cWorldRoof, cWorldPool and cWorldCurvedPool (classes 0xab9406aa, 0x0c900fdb, 0x916da14d): saved, loaded and
// emptied with the database.
class cIWorldLayer : public cIWorldObject {
public:
    virtual void Write(void *writer) = 0;  // 5
    virtual void Load(void *segment) = 0;  // 6
    virtual void Reset() = 0;              // 7: emptied (Create)
};

// nTSWorld::cWorldOutsideSupport (class 0xb21f9b20; world/cWorldOutsideSupport.h): slot 5 rebuilds, slot 6 clears.
class cIWorldOutsideSupport;

// nTSWorld::cProxyManager (class 0x8ce45d10, iid 0x8ce45d17): made for one save or load, then released.
class cIWorldProxies : public cIWorldObject {
public:
    virtual bool Write(void *writer) = 0;           // 5: 0x81cfc0
    virtual bool Read(void *segment) = 0;           // 6: 0x81af70
    virtual void CollectFrom(cIWorldDB *world) = 0; // 7: 0x81b7e0 (Save, before slot 5)
    virtual bool ApplyTo(cIWorldDB *world) = 0;     // 8: 0x81c2e0 (Load, after slot 6)
};

// nTSWorld::cPartitionManager (framework class 0x6ca2a642, iid 0x6ca2a64e): the wall and room partitions
// (world/cPartitionManager.h).
class cIPartitionManager;

// nTSWorld::cIWorldDB (iid 0x49ff7d6f): slots 6-100 after cIGZSerializable.
class cIWorldDB : public cIGZSerializable {
public:
    virtual void SetBounds(int32_t minX, int32_t minY, int32_t maxX, int32_t maxY) = 0;         // 6
    virtual void SetLevels(int32_t minLevel, int32_t maxLevel) = 0;                             // 7
    virtual bool Save(void *writer, bool skipObjects) = 0;                                      // 8
    virtual bool Load(void *segment, cITSLotInfo *lot) = 0;                                     // 9
    virtual bool Reset() = 0;                                                                   // 10
    virtual bool Create(int32_t lotId, void *segment, uint32_t rotation) = 0;                   // 11
    virtual void PlaceLotEdgeObjects(uint32_t lotId) = 0;                                       // 12
    virtual void SetFloorPattern(const WorldName *name, const WorldTile *tile) = 0;             // 13
    virtual void SetFloorRotation(const uint16_t *rotation, const WorldTile *tile) = 0;         // 14
    virtual void SetFloorPatternB(const WorldName *name, const WorldTile *tile) = 0;            // 15
    virtual void SetFloorRotationB(const uint16_t *rotation, const WorldTile *tile) = 0;        // 16
    virtual void SetFloorPatternQuiet(const WorldName *name, const WorldTile *tile) = 0;        // 17
    virtual void SetFloorElevation(float elevation, const WorldTile *tile) = 0;                 // 18
    virtual void SetFloorElevationQuiet(float elevation, const WorldTile *tile) = 0;            // 19
    virtual void SetFloorVisibility(uint8_t visible, const WorldTile *tile) = 0;                // 20
    virtual void AddObjectRects(int32_t id, const FootprintRects *rects, int32_t level) = 0; // 21
    virtual void AddObjectAt(int32_t id, const WorldPoint *point) = 0;                          // 22
    virtual void RemoveObject(int32_t id) = 0;                                                  // 23
    virtual bool GetObjectCells(int32_t id, WorldCellList *cells) = 0;                          // 24
    virtual void RemoveObjectAt(int32_t id, const WorldPoint *point) = 0;                       // 25
    virtual void SetObjectVertex(int32_t id, const LayerVertex *vertex) = 0;                    // 26
    virtual void RemoveObjectVertex(int32_t id, const LayerVertex *vertex) = 0;                 // 27
    virtual void SetByteTile(uint8_t value, const WorldTile *tile) = 0;                         // 28
    virtual void SetDeckFoundation(const uint32_t *value, const WorldTile *tile) = 0;           // 29
    virtual void SetAwning(const uint32_t *value, const WorldTile *tile) = 0;                   // 30
    virtual void SetAwningPair(const AwningTile *value, const WorldTile *tile) = 0;             // 31
    virtual void SetMinGrade(int32_t value) = 0;                                                // 32
    virtual void SetName(cIGZString *name) = 0;                                                 // 33
    virtual bool PostsMessages() = 0;                                                           // 34
    virtual cIWorldTerrain *GetTerrain() = 0;                                                   // 35
    virtual cIWorldLayer *GetRoofs() = 0;                                                       // 36
    virtual cIWorldLayer *GetPools() = 0;                                                       // 37
    virtual cIWorldLayer *GetCurvedPools() = 0;                                                 // 38
    virtual cIPartitionManager *GetPartitions() = 0;                                            // 39
    virtual WorldName GetEmptyPatternName() = 0;                                                // 40
    virtual WorldName GetDefaultPatternName() = 0;                                              // 41
    virtual WorldName GetUnderlayPatternName() = 0;                                             // 42
    virtual WorldName GetFloorPatternName(const WorldTile *tile) = 0;                           // 43
    virtual uint32_t GetFloorRotation(const WorldTile *tile) = 0;                               // 44
    virtual WorldName GetFloorPatternNameB(const WorldTile *tile) = 0;                          // 45
    virtual uint32_t GetFloorRotationB(const WorldTile *tile) = 0;                              // 46
    virtual void GetPatternNames(PatternNameSet *names) = 0;                                    // 47
    virtual bool HasPattern(const WorldName *name) = 0;                                         // 48
    virtual bool GetFloorVisibility(const WorldTile *tile, uint8_t *visible) = 0;               // 49
    virtual bool HasFloor(const WorldTile *tile, int8_t mask, bool checkVisible) = 0;           // 50
    virtual bool HasAnyFloor(const WorldTile *tile, int8_t mask, bool checkVisible) = 0;        // 51
    virtual bool HasFloorOrGround(const WorldTile *tile, int8_t mask, bool checkVisible) = 0;   // 52
    virtual bool HasAnyFloorOrGround(const WorldTile *tile, int8_t mask, bool checkVisible) = 0; // 53
    virtual bool HasFloorAbove(const WorldTile *tile, int8_t mask, bool checkVisible) = 0;      // 54
    virtual bool HasAnyFloorAbove(const WorldTile *tile, int8_t mask, bool checkVisible) = 0;   // 55
    virtual bool IsAboveGround(const WorldTile *tile) = 0;                                      // 56
    virtual bool GetByteTile(const WorldTile *tile) = 0;                                        // 57
    virtual uint32_t GetDeckFoundation(const WorldTile *tile) = 0;                              // 58
    virtual uint32_t GetAwning(const WorldTile *tile) = 0;                                      // 59
    virtual WorldPair GetAwningPair(const WorldTile *tile) = 0;                                 // 60
    virtual bool IsFloorEmpty(const WorldTile *tile, int8_t mask) = 0;                          // 61
    virtual float GetElevation(const WorldTile *tile) = 0;                                      // 62
    virtual float GetTerrainHeight(int32_t x, int32_t y) = 0;                                   // 63
    virtual float GetGroundElevation(int32_t x, int32_t y) = 0;                                 // 64
    virtual int32_t CountObjects(const WorldTile *tile) = 0;                                    // 65
    virtual int32_t FindObject(int32_t id, const WorldTile *tile, bool footprints) = 0;         // 66
    virtual int32_t GetObjectAt(int32_t index, const WorldTile *tile, bool footprints) = 0;     // 67
    virtual int32_t ObjectAtVertex(const LayerVertex *vertex) = 0;                              // 68
    virtual bool IsInWorldPoint(const WorldPoint *point) = 0;                                   // 69
    virtual bool IsInsideCorners(const WorldTile *tile) = 0;                                    // 70
    virtual bool IsInside(const WorldTile *tile) = 0;                                           // 71
    virtual bool IsInWorld(float x, float y) = 0;                                               // 72
    virtual bool IsInterior(const WorldTile *tile) = 0;                                         // 73
    virtual bool IsInteriorPoint(float x, float y) = 0;                                         // 74
    virtual float GetMinXF() = 0;                                                               // 75
    virtual float GetMinYF() = 0;                                                               // 76
    virtual float GetMaxXF() = 0;                                                               // 77
    virtual float GetMaxYF() = 0;                                                               // 78
    virtual float GetWidthF() = 0;                                                              // 79
    virtual float GetHeightF() = 0;                                                             // 80
    virtual int32_t GetMinX() = 0;                                                              // 81
    virtual int32_t GetMinY() = 0;                                                              // 82
    virtual int32_t GetMaxX() = 0;                                                              // 83
    virtual int32_t GetMaxY() = 0;                                                              // 84
    virtual int32_t GetWidth() = 0;                                                             // 85
    virtual int32_t GetHeight() = 0;                                                            // 86
    virtual float GetTileSize() = 0;                                                            // 87
    virtual int32_t GetMinLevel() = 0;                                                          // 88
    virtual int32_t GetMaxLevel() = 0;                                                          // 89
    virtual int32_t GetLevelCount() = 0;                                                        // 90
    virtual float GetLevelTop() = 0;                                                            // 91
    virtual float GetLevelBottom() = 0;                                                         // 92
    virtual float GetMaxGradeHeight() = 0;                                                      // 93
    virtual float GetLevelHeight() = 0;                                                         // 94
    virtual float GetWallHeight() = 0;                                                          // 95
    virtual float GetFoundationHeight() = 0;                                                    // 96
    virtual uint8_t UnevenTilesFloorable() = 0; // 97: the byte as stored (DoMessage copies the setting's byte)
    virtual int32_t GetMinGrade() = 0;                                                          // 98
    virtual bool GetName(cIGZString *out) = 0;                                                  // 99
    virtual cIWorldOutsideSupport *GetOutsideSupport() = 0;                                     // 100
};

class cWorldDB : public rz::cRZSystemService, public cIWorldDB, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kVTable = 0xebb4b0;
    static constexpr uint32_t kVTable4 = 0xebb504;
    static constexpr uint32_t kWorldVTable = 0xebb520;
    static constexpr uint32_t kMessageVTable = 0xebb6b8;
    static constexpr uint32_t kSize = 0xd4;
    static constexpr uint32_t kServiceId = 0x4a037ee3;
    static constexpr int32_t kPriority = int32_t(0xfff0bdbf);
    static constexpr uint32_t kClassId = 0x49ff7d76;
    static constexpr uint32_t kIid = 0x49ff7d6f; // cIWorldDB

    cWorldDB();                    // 0xd0b6c0
    ~cWorldDB() noexcept override; // 0xd0b960; deleting 0xd0c030 (+4 thunk 0xd0bd57)
    cWorldDB(const cWorldDB &) = delete;
    cWorldDB &operator=(const cWorldDB &) = delete;

    // ---- cIGZUnknown (every face) ----
    bool QueryInterface(uint32_t riid, void **out) override; // 0xd11360; thunks 0xd113b9 (+4), 0xd113c1 (+0x1c), 0xd113c9 (+0x20)
    uint32_t AddRef() override;                              // folded 0x1cc320
    uint32_t Release() override;                             // folded 0x1cd7a0

    // ---- cIGZSystemService ----
    bool Init() override;     // 0xd0e6b0
    bool Shutdown() override; // 0xd133c0

    // ---- the primary face's own slots 13-19 ----
    virtual void SetPatternId(uint16_t id, const WorldTile *tile);              // 13 (0xd12f50)
    virtual void SetPatternByName(const WorldName *name, const WorldTile *tile); // 14 (0xd12e70: jmp 0xd12df0)
    virtual void SetElevationRaw(float elevation, const WorldTile *tile);       // 15 (0xd12c50)
    virtual void SetByteTileRaw(uint8_t value, const WorldTile *tile);          // 16 (0xd13300: jmp 0xd13290)
    virtual void SetPatternIdB(uint16_t id, const WorldTile *tile);             // 17 (0xd12910)
    virtual uint16_t GetPatternId(const WorldTile *tile);                       // 18 (0xd0e130)
    virtual uint16_t GetPatternIdB(const WorldTile *tile);                      // 19 (0xd0d9c0)

    // ---- cIGZSerializable (+0x1c) ----
    bool Write(ifaces::cIGZOStream *stream) override; // 0xd143e0
    bool Read(ifaces::cIGZIStream *stream) override;  // 0xd11ce0
    uint32_t GetGZCLSID() override;                   // 0xd0e2c0

    // ---- cIWorldDB (+0x1c) ----
    void SetBounds(int32_t minX, int32_t minY, int32_t maxX, int32_t maxY) override;
    void SetLevels(int32_t minLevel, int32_t maxLevel) override;
    bool Save(void *writer, bool skipObjects) override;
    bool Load(void *segment, cITSLotInfo *lot) override;
    bool Reset() override;
    bool Create(int32_t lotId, void *segment, uint32_t rotation) override;
    void PlaceLotEdgeObjects(uint32_t lotId) override;
    void SetFloorPattern(const WorldName *name, const WorldTile *tile) override;
    void SetFloorRotation(const uint16_t *rotation, const WorldTile *tile) override;
    void SetFloorPatternB(const WorldName *name, const WorldTile *tile) override;
    void SetFloorRotationB(const uint16_t *rotation, const WorldTile *tile) override;
    void SetFloorPatternQuiet(const WorldName *name, const WorldTile *tile) override;
    void SetFloorElevation(float elevation, const WorldTile *tile) override;
    void SetFloorElevationQuiet(float elevation, const WorldTile *tile) override;
    void SetFloorVisibility(uint8_t visible, const WorldTile *tile) override;
    void AddObjectRects(int32_t id, const FootprintRects *rects, int32_t level) override;
    void AddObjectAt(int32_t id, const WorldPoint *point) override;
    void RemoveObject(int32_t id) override;
    bool GetObjectCells(int32_t id, WorldCellList *cells) override;
    void RemoveObjectAt(int32_t id, const WorldPoint *point) override;
    // 0xd0d3d0 / 0xd120a0: the object index's Add / Remove, the arguments swapped. The original leaves the callee's eax
    // (a tree node or head pointer, no value) as its result; ours returns nothing.
    void SetObjectVertex(int32_t id, const LayerVertex *vertex) override;
    void RemoveObjectVertex(int32_t id, const LayerVertex *vertex) override;
    void SetByteTile(uint8_t value, const WorldTile *tile) override;
    void SetDeckFoundation(const uint32_t *value, const WorldTile *tile) override;
    void SetAwning(const uint32_t *value, const WorldTile *tile) override;
    void SetAwningPair(const AwningTile *value, const WorldTile *tile) override;
    void SetMinGrade(int32_t value) override;
    void SetName(cIGZString *name) override;
    bool PostsMessages() override;
    cIWorldTerrain *GetTerrain() override;
    cIWorldLayer *GetRoofs() override;
    cIWorldLayer *GetPools() override;
    cIWorldLayer *GetCurvedPools() override;
    cIPartitionManager *GetPartitions() override;
    WorldName GetEmptyPatternName() override;
    WorldName GetDefaultPatternName() override;
    WorldName GetUnderlayPatternName() override;
    WorldName GetFloorPatternName(const WorldTile *tile) override;
    uint32_t GetFloorRotation(const WorldTile *tile) override;
    WorldName GetFloorPatternNameB(const WorldTile *tile) override;
    uint32_t GetFloorRotationB(const WorldTile *tile) override;
    void GetPatternNames(PatternNameSet *names) override;
    bool HasPattern(const WorldName *name) override;
    bool GetFloorVisibility(const WorldTile *tile, uint8_t *visible) override;
    bool HasFloor(const WorldTile *tile, int8_t mask, bool checkVisible) override;
    bool HasAnyFloor(const WorldTile *tile, int8_t mask, bool checkVisible) override;
    bool HasFloorOrGround(const WorldTile *tile, int8_t mask, bool checkVisible) override;
    bool HasAnyFloorOrGround(const WorldTile *tile, int8_t mask, bool checkVisible) override;
    bool HasFloorAbove(const WorldTile *tile, int8_t mask, bool checkVisible) override;
    bool HasAnyFloorAbove(const WorldTile *tile, int8_t mask, bool checkVisible) override;
    bool IsAboveGround(const WorldTile *tile) override;
    bool GetByteTile(const WorldTile *tile) override;
    uint32_t GetDeckFoundation(const WorldTile *tile) override;
    uint32_t GetAwning(const WorldTile *tile) override;
    WorldPair GetAwningPair(const WorldTile *tile) override;
    bool IsFloorEmpty(const WorldTile *tile, int8_t mask) override;
    float GetElevation(const WorldTile *tile) override;
    float GetTerrainHeight(int32_t x, int32_t y) override;
    float GetGroundElevation(int32_t x, int32_t y) override;
    int32_t CountObjects(const WorldTile *tile) override;
    int32_t FindObject(int32_t id, const WorldTile *tile, bool footprints) override;
    int32_t GetObjectAt(int32_t index, const WorldTile *tile, bool footprints) override;
    int32_t ObjectAtVertex(const LayerVertex *vertex) override; // 0xd11120: the id at the vertex, -1 for none
    bool IsInWorldPoint(const WorldPoint *point) override;
    bool IsInsideCorners(const WorldTile *tile) override;
    bool IsInside(const WorldTile *tile) override;
    bool IsInWorld(float x, float y) override;
    bool IsInterior(const WorldTile *tile) override;
    bool IsInteriorPoint(float x, float y) override;
    float GetMinXF() override;
    float GetMinYF() override;
    float GetMaxXF() override;
    float GetMaxYF() override;
    float GetWidthF() override;
    float GetHeightF() override;
    int32_t GetMinX() override;
    int32_t GetMinY() override;
    int32_t GetMaxX() override;
    int32_t GetMaxY() override;
    int32_t GetWidth() override;
    int32_t GetHeight() override;
    float GetTileSize() override;
    int32_t GetMinLevel() override;
    int32_t GetMaxLevel() override;
    int32_t GetLevelCount() override;
    float GetLevelTop() override;
    float GetLevelBottom() override;
    float GetMaxGradeHeight() override;
    float GetLevelHeight() override;
    float GetWallHeight() override;
    float GetFoundationHeight() override;
    uint8_t UnevenTilesFloorable() override;
    int32_t GetMinGrade() override;
    bool GetName(cIGZString *out) override;
    cIWorldOutsideSupport *GetOutsideSupport() override;

    // ---- cIGZMessageTarget2 (+0x20) ----
    bool DoMessage(void *message) override; // 0xd0db70

    // ---- non-virtual members (`this` the primary face) ----
    void SetPatternByNameImpl(const WorldName *name, const WorldTile *tile);  // 0xd12df0
    void SetPatternByNameImplB(const WorldName *name, const WorldTile *tile); // 0xd127b0
    void SetElevationImpl(float elevation, const WorldTile *tile);           // 0xd12bd0
    void SetByteTileImpl(uint8_t value, const WorldTile *tile);              // 0xd13290
    void AddObjectRectsImpl(int32_t id, const FootprintRects *rects, int32_t level); // 0xd0d400
    void AddObjectAtImpl(int32_t id, const WorldPoint *point);                // 0xd0d330
    bool IsInsideCell(const WorldCell &cell);                                 // IsInside (slot 71) for a cell
    WorldName PatternName(uint16_t id);                                       // 0xd0df10: the pattern table's slot 8
    uint16_t PatternId(const WorldName *name);                                // 0xd0e1d0: its slot 7, 0 for 0xffff
    void UsePatternName(const WorldName *oldName, const WorldName *newName, uint8_t segments); // 0xd138d0
    bool FloorSegments(const WorldTile *tile, int8_t mask, bool want, bool checkVisible);   // 0xd0e4f0
    void SetLevelsImpl(int32_t minLevel, int32_t maxLevel);                   // 0xd13230
    void VisibilityFromBytes(ByteGrid *bytes);                                // 0xd137b0: an older save's visibility
    void ResizeGrids();                                                       // 0xd11e80
    void ShiftLevels(int32_t delta, bool top);                                // 0xd0d040
    static void SetUpStatics();                                               // 0xd15080 (__cdecl): Init's cheats
    static void RebuildDerived(cWorldDB *db);                                 // 0xd17090 (__cdecl)
    void PostTerrainElevation(float elevation, const WorldTile *tile);        // 0xd11150

    cIWorldDB *World() { return this; }
    cIGZMessageTarget2 *MessageTarget() { return this; }

    // +0x00 .. +0x1b: cRZSystemService; +0x1c, +0x20: the faces' vtables
    int32_t mMinX = 0, mMinY = 0, mMinLevel = 0;   // 0x24 the origin (0xd13780 subtracts it)
    int32_t mMaxX = -1, mMaxY = -1, mMaxLevel = 0; // 0x30
    int32_t mMinGrade = 4;                         // 0x3c (slot 32 keeps it at least 4)
    uint32_t mMaxTerrainGrade = 5;                 // 0x40 the setting "maxTerrainGrade" (DoMessage 0x2c02eff6)
    float mLevelHeight = 0.1875f;                  // 0x44
    uint8_t mUnevenTilesFloorable = 1;             // 0x48 the setting "unevenTilesFloorable" (DoMessage 0x0c02efce)
    MessageIdSet mMessageIds;                // 0x4c the messages it takes ({0xad})
    bool mInitialized = false;                     // 0x54 (Init sets it, Shutdown clears it)
    bool mPostMessages = false;                    // 0x55 (slot 34; Reset clears it)
    WorldString mName;                             // 0x58 (slots 33 / 99; written when mHasName)
    bool mHasName = false;                         // 0x78
    WorldRef<cIWorldTerrain> mTerrain; // 0x7c framework class 0x4b58975b (cWorldTerrain)
    WorldRef<cIWorldLayer> mRoofs; // 0x80 class 0xab9406aa (cWorldRoof)
    WorldRef<cIWorldLayer> mPools; // 0x84 class 0x0c900fdb (cWorldPool)
    WorldRef<cIWorldLayer> mCurvedPools; // 0x88 class 0x916da14d (cWorldCurvedPool)
    WorldRef<cIPartitionManager> mPartitions; // 0x8c class 0x6ca2a642 (cPartitionManager)
    WorldRef<cIWorldOutsideSupport> mOutsideSupport; // 0x90 class 0xb21f9b20 (cWorldOutsideSupport)
    WorldRef<PatternGrid> mPatterns;               // 0x94
    WorldRef<RotationGrid> mRotations;             // 0x98
    WorldRef<PatternGrid> mPatternsB;              // 0x9c
    WorldRef<RotationGrid> mRotationsB;            // 0xa0
    WorldRef<FloatGrid> mElevations;               // 0xa4
    WorldRef<VisibilityGrid> mVisibility;          // 0xa8
    WorldRef<ByteGrid> mBytes;                     // 0xac
    WorldRef<ObjectGrid> mObjects;                 // 0xb0
    bool mReposted = false;                        // 0xb4 (DoMessage 0xad re-posts the message once)
    std::map<int32_t, ObjectCellSet> mObjectCells; // 0xb8 object id -> its cells
    WorldRef<PatternTable> mPatternTable;          // 0xc0
    WorldRef<cVertexLayer> mObjectIndex;           // 0xc4 object id <-> vertex (world/cVertexLayer.h)
    WorldRef<DeckGrid> mDeckFoundations;           // 0xc8
    WorldRef<AwningGrid> mAwnings;                 // 0xcc
    WorldRef<cIWorldProxies> mProxies; // 0xd0 framework class 0x8ce45d10 (cProxyManager), only during Save
};
static_assert(sizeof(cWorldDB) == cWorldDB::kSize, "cWorldDB size");
static_assert(offsetof(cWorldDB, mMinX) == 0x24 && offsetof(cWorldDB, mMaxLevel) == 0x38, "bounds");
static_assert(offsetof(cWorldDB, mMinGrade) == 0x3c && offsetof(cWorldDB, mUnevenTilesFloorable) == 0x48, "settings");
static_assert(offsetof(cWorldDB, mMessageIds) == 0x4c && offsetof(cWorldDB, mPostMessages) == 0x55, "flags");
static_assert(offsetof(cWorldDB, mName) == 0x58 && offsetof(cWorldDB, mHasName) == 0x78, "name");
static_assert(offsetof(cWorldDB, mTerrain) == 0x7c && offsetof(cWorldDB, mOutsideSupport) == 0x90, "world objects");
static_assert(offsetof(cWorldDB, mPatterns) == 0x94 && offsetof(cWorldDB, mObjects) == 0xb0, "grids");
static_assert(offsetof(cWorldDB, mReposted) == 0xb4 && offsetof(cWorldDB, mObjectCells) == 0xb8, "object cells");
static_assert(offsetof(cWorldDB, mPatternTable) == 0xc0 && offsetof(cWorldDB, mProxies) == 0xd0, "tail");

// The hook's entry point: the constructor (placement new of ours).
struct cWorldDBAdapters {
    static cWorldDB *__fastcall Construct(void *memory, void *edx); // 0xd0b6c0
};

struct RoadStripTile {
    int32_t kind;
    int32_t rot;
};

// 0xd15240 / 0xd15860 / 0xd15660 / 0xd16a90 + helpers: marks out the lot's sides that face a road.
class LotEdges {
public:
    explicit LotEdges(int32_t lotId);
    ~LotEdges();
    LotEdges(const LotEdges &) = delete;
    LotEdges &operator=(const LotEdges &) = delete;

    void MarkRoadSides();                                                                                       // 0xd15860
    void MarkRoadSide(int32_t side);                                                                            // 0xd16a90
    void GetNeighborhoodSideStart(int32_t rotatedSide, int32_t *outX, int32_t *outY, int32_t *outLength) const; // 0xd15ea0
    void GetWorldSideStart(int32_t side, int32_t *outX, int32_t *outY) const;                                   // 0xd16570
    void ReadRoadConnections(cIGZUnknown *occupant, int32_t rotatedSide, bool *outConnections,
                             bool *outIsIntersection);                                                          // 0xd15790
    void FillInnerStrip(RoadStripTile *strip, int32_t row, const bool *conn) const;                             // 0xd158c0
    void FillMiddleStrip(RoadStripTile *strip, int32_t row, const bool *conn) const;                            // 0xd15b10
    void FillOuterStrip(RoadStripTile *strip, int32_t row, const bool *conn) const;                             // 0xd15c60
    void ApplyRoadStrip(const RoadStripTile *strip, int32_t count, const WorldCell *start, int32_t stepX,
                        int32_t stepY, int32_t side);                                                           // 0xd169a0
    const char *RoadPatternName(int32_t kind, uint32_t rotation);                                               // 0xd15f60

    // The members in the original's order: the destructor releases them last to first (0xd15660).
    WorldRef<cITSCatalog> mCatalog;             // +0
    WorldRef<cITSNeighborhood> mNeighborhood;   // +4
    WorldRef<cIGZUnknown> mObjectQuery;         // +8 cITSNHoodOccupantManager (globals slot 12)
    WorldRef<cITSLotInfo> mLot;                 // +0xc
    WorldRef<cIWorldDB> mWorld;                 // +0x10
    bool mEuropean = false;                     // +0x14 the neighbourhood named "european" (any case)
    int32_t mBounds[4] = {};                    // +0x18 the lot's x0, y0, x1, y1
    int32_t mWorldMaxX = 0, mWorldMaxY = 0;     // +0x28
    uint32_t mNeighborhoodWidth = 0;            // +0x30
    uint32_t mNeighborhoodHeight = 0;           // +0x34
    std::vector<bool> mVisited;                 // +0x38 one per tile of the lot's bounds
    uint32_t mRotation = 0;                     // +0x48 the lot's relative rotation
    cIPatternProduct *mRoadProducts[9][4] = {}; // +0x4c cached pattern products [kind][rotation]
};
static_assert(sizeof(std::vector<bool>) == 0x10, "MSVC 14.40 vector<bool>");
static_assert(offsetof(LotEdges, mEuropean) == 0x14 && offsetof(LotEdges, mBounds) == 0x18, "LotEdges head");
static_assert(offsetof(LotEdges, mNeighborhoodWidth) == 0x30 && offsetof(LotEdges, mVisited) == 0x38, "LotEdges vector");
static_assert(offsetof(LotEdges, mRotation) == 0x48 && sizeof(LotEdges) == 0xdc, "LotEdges tail");

} // namespace nTSWorld

// The two cheats cWorldDB::SetUpStatics registers with cITSCheatSystem (RVAs 1.18.0.187).
// RTTI: `.?AVcHighestAllowedLevelCheat@@` (vtable 0xebb874), `.?AVcRoofSlopeFactorCheat@@` (vtable 0xebb8e8).
class cHighestAllowedLevelCheat : public cCheatCommand {
public:
    static constexpr uint32_t kOriginalVTable = 0xebb874;

    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0xd14ed0
    const char *GetName() override;                             // slot 5: 0xd15060
    const char *GetDescription() override;                      // slot 10: 0xd14ec0
};
static_assert(sizeof(cHighestAllowedLevelCheat) == sizeof(cCheatCommand), "cHighestAllowedLevelCheat layout");

class cRoofSlopeFactorCheat : public cCheatCommand {
public:
    static constexpr uint32_t kOriginalVTable = 0xebb8e8;

    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0xd14f50
    const char *GetName() override;                             // slot 5: 0xd15070
    const char *GetDescription() override;                      // slot 10: shared_vf_774210
};
static_assert(sizeof(cRoofSlopeFactorCheat) == sizeof(cCheatCommand), "cRoofSlopeFactorCheat layout");
