#pragma once
// nTSWorld::cWorldTerrain (lane 261207d): a lot's terrain (framework class 0x4b58975b, interface 0xeb589762). 0x110
// bytes. It keeps a height for every tile corner, the water those heights make (corners far enough below the world's
// ground elevation) and the ground paint: four paint vertices to the tile, each naming at most three layers, with a
// weight array per layer.
//
// Faces: +0 cRZUnknown (game vtable 0xe0466c), +8 cIWorldTerrain (0xe04688, 41 slots), +0xc cIGZSerializable
// (0xe04730).
#include "rz/cRZRandom.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZString.h"
#include "ts/c2DArray.h"
#include "world/cWorldDB.h" // cIWorldTerrain, cIWorldDB, WorldRef

#include <cstddef>
#include <unordered_map>

namespace nTSWorld {

class cWorldTerrain : public rz::cRZUnknown, public cIWorldTerrain, public cIGZSerializable {
public:
    static constexpr uint32_t kClassId = 0x4b58975b;
    static constexpr uint32_t kSize = 0x110;

    struct PaintLayer {
        cRZString mName;
        c2DArray<uint8_t> mWeights; // one byte per paint vertex
    };
    // A corner UpdateWater is working on.
    struct WaterVertex {
        static constexpr uint32_t kSettled = 1; // its body of water has been levelled
        static constexpr uint32_t kWater = 2;
        int32_t x, y;
        float ground;   // the world's ground elevation
        float previous; // the height before the update
        float current;
        uint32_t flags;
    };
    struct PaintNameHash {
        size_t operator()(const cRZString &name) const;
    };
    struct PaintNameEqual {
        bool operator()(const cRZString &a, const cRZString &b) const;
    };

    cWorldTerrain();                         // 0x8010f0
    ~cWorldTerrain() noexcept override;      // 0x8015c0; deleting 0x801750
    static cIWorldTerrain *__cdecl Create(); // 0x801f90: the framework's factory

    // ---- cIGZUnknown (every face) ----
    bool QueryInterface(uint32_t riid, void **out) override; // 0x8032e0
    // The hook's entry point: `self` is a terrain with the game's vtables or ours.
    static bool __fastcall QueryInterfaceEntry(void *self, void *, uint32_t riid, void **out);
    uint32_t AddRef() override { return rz::cRZUnknown::AddRef(); }
    uint32_t Release() override { return rz::cRZUnknown::Release(); }

    // ---- cIGZSerializable ----
    bool Write(ifaces::cIGZOStream *stream) override; // 0x804ea0
    bool Read(ifaces::cIGZIStream *stream) override;  // 0x8034d0
    uint32_t GetGZCLSID() override;

    // ---- cIWorldTerrain ----
    bool Init() override;                                          // 0x802760
    bool Shutdown() override;                                      // 0x804640
    bool Write(void *segment) override;                            // 0x804130
    bool Load(void *segment, cITSLotInfo *lot) override;           // 0x802d10
    bool CreateForLot(int32_t lotId, void *segment) override;      // 0x802ac0
    bool CreateFromSegment(int32_t lotId, void *segment) override; // 0x802980
    void SetSize(int32_t width, int32_t height) override;          // 0x8045d0
    void SetHeight(int32_t x, int32_t y, float height) override;   // 0x8045f0
    float GetHeightAt(float x, float y) override;                  // 0x804b60
    float GetHeight(int32_t x, int32_t y) override;                // 0x804b20
    bool IsAboveGround(int32_t x, int32_t y) override;             // 0x802cc0
    bool IsWater(int32_t x, int32_t y) override;                   // 0x802c70
    float GetWaterSurfaceOffset() override;                        // 0x804d30
    float GetWaterDepthThreshold() override;                       // 0x804d20
    void UpdateWater(const TerrainList<TerrainPoint> &points, bool flatten,
                     TerrainList<TerrainHeightChange> &changes) override; // 0x8046e0
    uint8_t GetPaintLayer(const cIGZString &name) override;               // 0x802520
    void GetPaintLayerName(uint8_t layer, cIGZString *out) override;
    uint32_t GetPaintLayerCount() override;
    bool UsesPaint(const cIGZString &name) override;    // 0x802c00
    int32_t GetVerticesPerTile() override { return 4; } // the shared body 0x155a00
    void AddPaint(uint8_t layer, int32_t x, int32_t y, uint8_t add, uint8_t reduceOthers) override; // 0x801780
    void SetPaint(uint8_t layer, int32_t x, int32_t y, uint8_t value) override;     // 0x804470
    void ReducePaint(int32_t x, int32_t y, uint8_t amount) override;                // 0x801dc0
    void ClearPaint(int32_t x, int32_t y) override;                                 // 0x803e00
    void RemovePaint(uint8_t layer, int32_t x, int32_t y, uint8_t amount) override; // 0x803f30
    void RemovePaintLayer(uint8_t layer) override;                                  // 0x803fc0
    void NormalizePaint(const TerrainRect &rect) override;                          // 0x802f90
    uint8_t GetPaintWeight(uint8_t layer, int32_t x, int32_t y) override;           // 0x802040
    uint8_t GetPaintTotal(int32_t x, int32_t y) override;                           // 0x8022a0
    void GetVertexLayers(int32_t x, int32_t y, TerrainList<uint8_t> &layers) override;   // 0x8020d0
    void GetTileLayers(const TerrainPoint &tile, TerrainList<uint8_t> &layers) override; // 0x802130
    uint8_t *GetPaintWeights(uint8_t layer) override;                                    // 0x802000
    bool VertexHasPaint(uint8_t layer, int32_t x, int32_t y) override;                   // 0x8024e0
    void FadePaintByPlane(const TerrainTileQuarter &quarter, const TerrainPlane &plane) override; // 0x8042f0
    void ClearTileQuarterPaint(const TerrainTileQuarter &quarter) override;                       // 0x803e60
    void GetVertexPosition(int32_t x, int32_t y, float *outX, float *outY) override;              // 0x802090
    void PaintLotTerrain(cITSLotInfo *lot) override;                                              // 0x802e40
    void GetBasePaintName(cIGZString &out) override;                                              // 0x802070

    // ---- the class's own ----
    void Clear();                                                // 0x804000
    void SetBounds();                                            // 0x804410
    void ResetHeights();                                         // 0x802b80: corners go the water offset under ground
    void MakeWaterFlags();                                       // 0x802870
    bool HasWaterFlag(int32_t x, int32_t y, uint8_t mask) const; // 0x8024b0
    void WritePaint(void *segment);                              // 0x804f30
    void ReadPaint(void *segment);                               // 0x8036b0
    void DropOldLotTexturePaint();                               // 0x803eb0
    void ResolveBasePaint();                                     // 0x804870
    void DropMissingPaint();                                     // 0x804980
    int32_t FindWaterVertex(int32_t x, int32_t y, bool create);  // 0x802340
    void RefreshWaterFlag(int32_t x, int32_t y);                 // 0x804670
    void DigFlattened();                                         // 0x802f00
    void GrowWater();                                            // 0x801e80
    void GrowWaterRing(const TerrainList<TerrainPoint> &from, TerrainList<TerrainPoint> &added); // 0x801960
    void LevelWaterBody(WaterVertex &seed); // 0x801b50: levels the body of water `seed` belongs to
    void SettleDryVertices();                                                                    // 0x801a50
    void PostHeightChange(int32_t x, int32_t y, float height);                                   // 0x8041e0
    static void ReadWaterParameters();                                                           // 0x8037a0

    // The water settings, shared by every terrain and read once from WaterRepresentationParameters; these values hold
    // until the content directory's file is read.
    static inline float sWaterDepthThreshold = 0.25f;
    static inline float sWaterSurfaceOffset = 1.0f;
    static inline bool sWaterParametersRead = false;

    bool InBounds(int32_t x, int32_t y) const;
    float &HeightOf(int32_t x, int32_t y) { return mHeights->mData[mHeights->mWidth * y + x]; }
    tVertPaintInfo &PaintOf(int32_t x, int32_t y) { return mPaint.mData[mPaint.mWidth * y + x]; }
    uint8_t &WeightOf(uint8_t layer, int32_t x, int32_t y)
    {
        c2DArray<uint8_t> &weights = mLayers[layer].mWeights;
        return weights.mData[weights.mWidth * y + x];
    }
    // A full vertex's weakest layer, its weight zeroed: the slot to take over.
    int32_t FreeWeakestSlot(const tVertPaintInfo &vertex, int32_t x, int32_t y);

    bool mLoaded = false;               // 0x10
    WorldRef<cIWorldDB> mWorld;         // 0x14
    bool mDropLotTexturePaint = false;  // 0x18: set by Read for records older than version 5
    cRZString mBasePaintName;           // 0x1c
    WorldRef<c2DArray<float>> mHeights; // 0x3c
    // The original leaves 0x40-0x58 as allocated until SetBounds.
    int32_t mWidth = 0, mHeight = 0; // 0x40: tiles
    int32_t mMinX = 0, mMinY = 0;    // 0x48: corner bounds
    int32_t mMaxX = 0, mMaxY = 0;    // 0x50
    int32_t mCornerCount = 0;        // 0x58
    std::vector<PaintLayer> mLayers; // 0x5c
    c2DArray<tVertPaintInfo> mPaint; // 0x68
    std::unordered_map<cRZString, int32_t, PaintNameHash, PaintNameEqual> mLayerByName; // 0x84
    // 0xa4-0xb4 and 0xbc are likewise left as allocated by the original constructor.
    int32_t mPaintMaxX = 0, mPaintMaxY = 0;    // 0xa4
    int32_t mPaintWidth = 0, mPaintHeight = 0; // 0xac
    int32_t mPaintCount = 0;                   // 0xb4
    float mPaintSpacing = 0.25f;               // 0xb8
    uint8_t mBaseLayer = 0;                    // 0xbc
    cRZRandom mRandom;                         // 0xc0: seeded by the constructor, not drawn from by this class
    // 0xcc-0xd7, unused: no function of the class touches these words. See cPathPlanner's +0x84.
    uint32_t mUnusedCC[3] = {};
    std::vector<WaterVertex> mWaterVertices;   // 0xd8
    std::unordered_map<int32_t, int32_t> mWaterIndex; // 0xe4: y * 0x10000 + x -> index in mWaterVertices
    uint32_t mVersion = 0;                     // 0x104: of the record last read
    WorldRef<c2DArray<uint8_t>> mWaterFlags;   // 0x108
    // 0x10c, unused: no function of the class touches it.
    uint32_t mUnused10C = 0;
};
static_assert(sizeof(cWorldTerrain::PaintLayer) == 0x3c && sizeof(cWorldTerrain::WaterVertex) == 0x18);
static_assert(sizeof(cWorldTerrain) == cWorldTerrain::kSize, "cWorldTerrain size");
static_assert(offsetof(cWorldTerrain, mHeights) == 0x3c && offsetof(cWorldTerrain, mPaint) == 0x68);
static_assert(offsetof(cWorldTerrain, mLayerByName) == 0x84 && offsetof(cWorldTerrain, mWaterVertices) == 0xd8);
static_assert(offsetof(cWorldTerrain, mWaterIndex) == 0xe4 && offsetof(cWorldTerrain, mWaterFlags) == 0x108);

} // namespace nTSWorld
