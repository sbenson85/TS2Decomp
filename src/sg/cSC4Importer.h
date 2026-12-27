#pragma once
// nTSSG::cSC4Importer: SimCity 4 (.sc4) neighborhood terrain and flora importer used by cTSSGSystem::LoadDataFile
// (0x24ad90) and cTSSGSystem::CheckDataFile (0x24b2d0). Size 0xf4 bytes (RVAs 1.18.0.187).
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "gz/cIGZUnknown.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <vector>

class cIGZString;
class cITSNeighborhood;
class cITSNHoodOccupantManager;
class cITSNHoodTerrain;
namespace ifaces {
class cITSNHoodRoadOccupant;
}

namespace nTSSG {

#pragma pack(push, 1)
// 26-byte SC4 region/city header record ({0x8a91e7e3, 0xe98f9525, 3, 0}).
struct SC4Header {
    uint16_t version;    // +0x00
    uint32_t width;      // +0x02 (0x41 = 65 for a current small city tile)
    uint32_t height;     // +0x06 (0x41 = 65 for a current small city tile)
    uint8_t reserved[16]; // +0x0a
};
#pragma pack(pop)
static_assert(sizeof(SC4Header) == 0x1a);
static_assert(offsetof(SC4Header, width) == 2 && offsetof(SC4Header, height) == 6);

// 20-byte SC4 flora entry read by ReadFloraRecord (0x3a8950) and handed to 0x3a6bf0.
struct SC4FloraRecord {
    uint32_t typeId;  // +0x00
    float pos[3];     // +0x04 (converted to TS2 coordinates: x*1.25, z*1.25, y*1.25)
    int8_t flag;      // +0x10
    uint8_t pad[3];   // +0x11
};
static_assert(sizeof(SC4FloraRecord) == 0x14);

// One corner of an SC4 network tile (24 bytes): position, texture coordinates and an RGBA colour.
struct SC4NetworkVertex {
    float pos[3];      // +0x00 (converted to TS2 coordinates, raised 0.4)
    float uv[2];       // +0x0c
    uint8_t color[4];  // +0x14
};
static_assert(sizeof(SC4NetworkVertex) == 0x18);

// One triangle of an SC4 network tile's model (76 bytes).
struct SC4NetworkTriangle {
    uint32_t id;          // +0x00
    float pos[3][3];      // +0x04 (each converted to TS2 coordinates, raised 0.4)
    float uv[3][2];       // +0x28
    uint8_t color[3][4];  // +0x40
};
static_assert(sizeof(SC4NetworkTriangle) == 0x4c);

// A network (road) tile from the SC4 network subfiles (0xc4 bytes), read by ReadNetworkTile (0x3a8a70). The
// constructor (0x3a69a0) sets only the matrix (to identity) and the triangle list; the reader fills the rest.
struct SC4NetworkTile {
    // 0x3a69a0 (__thiscall)
    SC4NetworkTile() : matrix{1.0f, 0, 0, 0, 1.0f, 0, 0, 0, 1.0f} {}

    SC4NetworkVertex corners[4];              // +0x00
    uint32_t roadType;                        // +0x60 (0x300, 0xf00, 0x4b00, 0x5700 or 0x20700 for plain roads)
    uint32_t unidentified64;                  // +0x64 (handed to cITSNHoodRoadOccupant::SetUnidentified80)
    uint8_t orientation;                      // +0x68 (low 7 bits: quarter turns; bit 7: flipped)
    uint32_t connections;                     // +0x6c (one byte per edge, 2 = road; see DecodeConnections)
    float matrix[9];                          // +0x70 (model orientation, column-major as read)
    float position[3];                        // +0x94 (converted to TS2 coordinates, raised 0.4)
    uint32_t unidentifiedA0;                  // +0xa0 (never written or read)
    std::vector<SC4NetworkTriangle> triangles; // +0xa4
    uint32_t unidentifiedB0;                  // +0xb0 (never written or read)
    uint32_t unidentifiedB4;                  // +0xb4 (never written or read)
    uint32_t unidentifiedB8;                  // +0xb8 (read, never used)
    uint32_t unidentifiedBC;                  // +0xbc (read, never used)
    uint32_t unidentifiedC0;                  // +0xc0 (read, never used)
};
static_assert(sizeof(SC4NetworkTile) == 0xc4);
static_assert(offsetof(SC4NetworkTile, roadType) == 0x60 && offsetof(SC4NetworkTile, orientation) == 0x68);
static_assert(offsetof(SC4NetworkTile, connections) == 0x6c);
static_assert(offsetof(SC4NetworkTile, matrix) == 0x70 && offsetof(SC4NetworkTile, triangles) == 0xa4);

// A network tile with a model (0xe4 bytes), read by ReadModelNetworkTile (0x3a8f90).
struct SC4ModelNetworkTile : SC4NetworkTile {
    float modelPos[3];    // +0xc4 (converted to TS2 coordinates)
    uint32_t hasExtra;    // +0xd0
    float extraValue;     // +0xd4 (read when hasExtra, never used)
    float extraPos[3];    // +0xd8 (read when hasExtra, never used)
};
static_assert(sizeof(SC4ModelNetworkTile) == 0xe4);
static_assert(offsetof(SC4ModelNetworkTile, modelPos) == 0xc4 && offsetof(SC4ModelNetworkTile, hasExtra) == 0xd0);

// One road piece a plain network tile becomes (16 bytes): a TS2 road tile at (dx, dy) from the tile's corner.
struct SC4RoadPiece {
    int32_t dx;        // +0x00
    int32_t dy;        // +0x04
    uint32_t kind;     // +0x08 (road type)
    uint8_t rotation;  // +0x0c (quarter turns)
    uint8_t mask;      // +0x0d (connection mask)
    uint8_t pad[2];    // +0x0e (left uninitialised by the original)
};
static_assert(sizeof(SC4RoadPiece) == 0x10);

using SC4NetworkTileList = std::list<SC4NetworkTile>;
using SC4ModelNetworkTileList = std::list<SC4ModelNetworkTile>;

class cSC4Importer {
public:
    static constexpr size_t kSize = 0xf4;
    static constexpr uint32_t kRequiredTileExtent = 0x41;

    // 0x3a6a30 (__thiscall): zeroes refs/counters, constructs the 16 piece tables, runs InitRoadPieces.
    cSC4Importer();
    // 0x3a6b10 (__thiscall): releases neighborhood/terrain/occupant refs, closes segment, destroys tables.
    ~cSC4Importer();
    cSC4Importer(const cSC4Importer &) = delete;
    cSC4Importer &operator=(const cSC4Importer &) = delete;

    // 0x3a7500 (__thiscall): closes, shuts down and releases mSegment when open; true if it was open.
    __declspec(noinline) bool Close();
    // 0x3a8690 (__thiscall, ret 8): opens a DBPF segment at `path` (read = !writeMode, write = writeMode).
    __declspec(noinline) bool Open(const cIGZString *path, bool writeMode);
    // 0x3a8660 (__thiscall): reads mHeader from mSegment and checks width == 0x41 && height == 0x41.
    __declspec(noinline) bool IsCurrent();
    // 0x3a8720 (__thiscall): acquires counted refs to neighborhood, terrain and occupant manager from TSGlobals.
    __declspec(noinline) void AcquireNeighborhoodRefs();
    // 0x3a8610 (__thiscall, ret 8): shuts down terrain, sets neighborhood size, reinitialises terrain and occupants.
    __declspec(noinline) void ResetTerrainSize(uint32_t width, uint32_t height);
    // 0x3a92c0 (__thiscall): reads mHeader, resets terrain to (2*w-2, 2*h-2) and loads the heights.
    __declspec(noinline) bool LoadTerrain();
    // 0x3a7ac0 (__thiscall, ret 4): reads the count for `targetType` from the SC4 directory subfile (0x499b23fe).
    __declspec(noinline) uint32_t ReadSubfileCount(uint32_t targetType);
    // 0x3a9530 (__thiscall, ret 4): validates and skips an SC4 subfile record header (SkipRecordEntry per sub-entry).
    __declspec(noinline) bool SkipRecordHeader(cIGZPersistDBSerialRecord *record);
    // 0x3a96a0 (__thiscall, ret 4): converts an SC4 3D vector to TS2 coordinates (x*1.25, z*1.25, y*1.25).
    __declspec(noinline) void ConvertPosition(float *pos);
    // 0x3a8950 (__thiscall, ret 8): reads one flora record from `record` into `out`.
    __declspec(noinline) bool ReadFloraRecord(SC4FloraRecord *out, cIGZPersistDBSerialRecord *record);
    // 0x3a87f0 (__thiscall): reads all flora subfile records (0xa9c05c85) and places each with PlaceFlora.
    __declspec(noinline) bool LoadFlora();

    // 0x3a7c00 (__thiscall): fills mRoadPieces: the TS2 road pieces for each connection mask.
    __declspec(noinline) void InitRoadPieces();
    // 0x3a9310 (__thiscall, ret 4): reads the SC4 height map from `segment` into mTerrain.
    __declspec(noinline) bool LoadTerrainHeights(cIGZPersistDBSegment *segment);
    // 0x3a95e0 (__thiscall, ret 4): skips one sub-entry of an SC4 record header.
    __declspec(noinline) bool SkipRecordEntry(cIGZPersistDBSerialRecord *record);
    // 0x3a75a0 (__thiscall, ret 4): an SC4 height in TS2 units (x1.25).
    __declspec(noinline) float ScaleHeight(float height);
    // 0x3a75b0 (__thiscall, ret 0x10): an SC4 height-map cell as a TS2 terrain vertex (x2).
    __declspec(noinline) void ToTerrainVertex(int32_t x, int32_t y, int32_t *outX, int32_t *outY);

    // 0x3a8a70 (__thiscall, ret 8): reads one network tile.
    __declspec(noinline) bool ReadNetworkTile(SC4NetworkTile *out, cIGZPersistDBSerialRecord *record);
    // 0x3a8f90 (__thiscall, ret 8): reads one network tile with a model.
    __declspec(noinline) bool ReadModelNetworkTile(SC4ModelNetworkTile *out, cIGZPersistDBSerialRecord *record);
    // 0x3a94c0 (__thiscall, ret 8): reads one prebuilt network tile (a model tile plus skipped 12-byte entries).
    __declspec(noinline) bool ReadPrebuiltNetworkTile(SC4ModelNetworkTile *out, cIGZPersistDBSerialRecord *record);
    // 0x3a90b0 (__thiscall, ret 4): reads the plain network tiles (0xc9c05c6e) into `out`.
    __declspec(noinline) bool LoadNetworkTiles(SC4NetworkTileList *out);
    // 0x3a7040 (__thiscall, ret 8): reads the model network tiles of subfile `type` into `out`.
    __declspec(noinline) bool ReadModelNetworkTiles(uint32_t type, SC4ModelNetworkTileList *out);
    // 0x3a7360 (__thiscall, ret 4): reads the prebuilt network tiles (0x8a4bd52b) into `out`.
    __declspec(noinline) bool ReadPrebuiltNetworkTiles(SC4ModelNetworkTileList *out);
    // 0x3a87c0 (__thiscall, ret 4): reads the model network tiles (0x49cc1bcd) and the prebuilt ones into `out`.
    __declspec(noinline) bool LoadModelNetworkTiles(SC4ModelNetworkTileList *out);

    // 0x3a7220 (__thiscall, ret 4): places each plain network tile as TS2 road pieces.
    __declspec(noinline) bool PlaceRoads(const SC4NetworkTileList *tiles);
    // 0x3a71e0 (__thiscall, ret 4): places each model network tile as a TS2 road with a model.
    __declspec(noinline) bool PlaceModelRoads(const SC4ModelNetworkTileList *tiles);
    // 0x3a7950 (__thiscall, ret 4): places the road pieces for one plain network tile.
    __declspec(noinline) void PlaceRoadPieces(const SC4NetworkTile *tile);
    // 0x3a8430 (__thiscall, ret 0x14): sets up `road` as `piece` at terrain tile (x, y) and adds its prop.
    __declspec(noinline) void PlaceRoadPiece(ifaces::cITSNHoodRoadOccupant *road, int32_t x, int32_t y,
                                             const SC4RoadPiece *piece, const SC4NetworkTile *tile);
    // 0x3a7260 (__thiscall, ret 8): adds the prop some road kinds carry (a catalog extra) at `pos`.
    __declspec(noinline) void PlaceRoadProp(const SC4RoadPiece *piece, const float *pos);
    // 0x3a75d0 (__thiscall, ret 4): places one model network tile as a straight TS2 road with a model.
    __declspec(noinline) void PlaceModelRoad(const SC4ModelNetworkTile *tile);
    // 0x3a6bf0 (__thiscall, ret 4): scatters 1 to 9 random trees around one SC4 flora record.
    __declspec(noinline) void PlaceFlora(const SC4FloraRecord *flora);

    // 0x3a7540 (__stdcall, ret 8): the connection mask (bit per side) of a tile's connection bytes; false if any side
    // has a connection other than a road (2).
    __declspec(noinline) static bool __stdcall DecodeConnections(uint32_t connections, uint8_t *mask);

    // 0x3a8a00 (__stdcall, ret 8): reads the 26-byte SC4 header record from `segment` into `out`.
    __declspec(noinline) static bool __stdcall ReadHeader(cIGZPersistDBSegment *segment, SC4Header *out);

    cIGZPersistDBSegment *mSegment = nullptr;      // +0x00
    cITSNeighborhood *mNeighborhood = nullptr;     // +0x04
    cITSNHoodTerrain *mTerrain = nullptr;          // +0x08
    cITSNHoodOccupantManager *mOccupantManager = nullptr; // +0x0c
    SC4Header mHeader{};                           // +0x10
    uint8_t mPad[2]{};                             // +0x2a
    // UNKNOWN: zeroed in ctor 0x3a6a30; no cSC4Importer function reads or writes them afterwards.
    uint32_t mUnidentified2C = 0;                  // +0x2c
    uint32_t mUnidentified30 = 0;                  // +0x30
    std::vector<SC4RoadPiece> mRoadPieces[16];     // +0x34 (0xc0 bytes; indexed by connection mask)
};
static_assert(sizeof(cSC4Importer) == cSC4Importer::kSize);
static_assert(offsetof(cSC4Importer, mHeader) == 0x10);
static_assert(offsetof(cSC4Importer, mUnidentified2C) == 0x2c);
static_assert(offsetof(cSC4Importer, mRoadPieces) == 0x34);

struct cSC4ImporterAdapters {
    static __declspec(noinline) cSC4Importer *__fastcall Construct(void *memory, void *);
    static __declspec(noinline) void __fastcall Destruct(cSC4Importer *self, void *);
    // The network tile's constructor (0x3a69a0), copy constructor (0x3a67f0) and destructor (0x3a6b00).
    static __declspec(noinline) SC4NetworkTile *__fastcall ConstructTile(void *memory, void *);
    static __declspec(noinline) SC4NetworkTile *__fastcall CopyTile(void *memory, void *, const SC4NetworkTile *from);
    static __declspec(noinline) void __fastcall DestructTile(SC4NetworkTile *self, void *);
};

} // namespace nTSSG

extern "C" const uint8_t cSC4Importer_Constructor, cSC4Importer_Destructor;
