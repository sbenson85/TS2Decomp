// Differential tests for cTSNHoodTerrain's remaining 7 helpers and 4 owned sub-helpers (lane 261212q, WL-NTb):
//   RecomputeNormals (0x4ade70), SpreadDistance (0x4aefe0), ComputeLotDistance (0x4ae410), MarkLocked (0x4ae5c0),
//   AddPaintWeight (0x4ad370), ComputePaintWeights (0x4ae7f0), FlattenUnderLot (0x4aee30),
//   ParsePaintInfoCallback (0x4ad450), ParsePaintMapRowCallback (0x4ad970),
//   ParseTerrainTypeInfoCallback (0x4adb50), LoadTerrainTypes (0x4b0c00).
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "app/AppDebugger.h"
#include "app/AppInit.h"
#include "game/game.h"
#include "gz/cGZAny.h"
#include "rz/cRZFile.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZString.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNHoodOccupantManager.h"
#include "ts/cTSNHoodTerrain.h"
#include "ts/cTSNeighborhood.h"
#include "world/CurvePoints.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace nhood_helpers_test {

using namespace svcfx;
using nTSWorld::c2DArray;

// ---- deterministic logging helpers ----
std::vector<uint32_t> gLog;
void Log(uint32_t v) { gLog.push_back(v); }
void LogF(float f)
{
    uint32_t b = 0;
    std::memcpy(&b, &f, 4);
    gLog.push_back(b);
}
uint32_t HashStr(const char *s)
{
    uint32_t h = 2166136261u;
    if (!s) return h;
    for (; *s; ++s) h = (h ^ uint8_t(*s)) * 16777619u;
    return h;
}

#define CHECK_EQ(a, b)                                                                                                 \
    do {                                                                                                               \
        ++ctx.cases;                                                                                                   \
        if (!((a) == (b))) ctx.Fail("line %d: mismatch (%s != %s)", __LINE__, #a, #b);                                 \
    } while (0)

// ---- synthetic terrain builder (both sides share identical geometry/state) ----
struct TestTerrain {
    cTSNHoodTerrain obj;
    c2DArray<float> heights;
    c2DArray<uint8_t> flags;

    void Init(uint32_t width, uint32_t height, float cellSize, float waterLevel, std::mt19937 &gen)
    {
        obj.mWidth = width;
        obj.mHeight = height;
        obj.mVertsX = width + 1;
        obj.mVertsY = height + 1;
        obj.mVertsX2 = obj.mVertsX;
        obj.mVertsY2 = obj.mVertsY;
        obj.mCellSize = cellSize;
        obj.mInvCellSize = 1.0f / cellSize;
        obj.mWorldSizeX = static_cast<float>(width) * cellSize;
        obj.mWorldSizeY = static_cast<float>(height) * cellSize;
        obj.mWaterLevel = waterLevel;
        obj.mNormalsValid = 0;
        const uint32_t verts = obj.mVertsX * obj.mVertsY;
        obj.mNormals.assign(verts, cTSNHoodTerrainVec3(0.0f, 0.0f, 1.0f));
        obj.mFaceRowA.assign(width * 2, cTSNHoodTerrainVec3(0.0f, 0.0f, 0.0f));
        obj.mFaceRowB.assign(width * 2, cTSNHoodTerrainVec3(0.0f, 0.0f, 0.0f));
        obj.mPaint.assign(verts, cTSNHoodTerrainVertexPaint{});
        for (auto &vp : obj.mPaint)
            for (int i = 0; i < 3; ++i) vp.mLayers[i] = cTSNHoodTerrainPaintLayer(0, 0, 0);
        obj.mShoreRows.assign(obj.mVertsY, std::vector<uint8_t>(obj.mVertsX, 0));
        obj.mLotRows.assign(obj.mVertsY, std::vector<uint8_t>(obj.mVertsX, 0));
        heights.mRefCount = 10;
        heights.Resize(obj.mVertsX, obj.mVertsY);
        for (float &h : heights.mData) {
            const int32_t r = static_cast<int32_t>(gen() % 401) - 100;
            h = static_cast<float>(r) * 0.5f;
        }
        flags.mRefCount = 10;
        flags.Resize(obj.mVertsX, obj.mVertsY);
        std::fill(flags.mData.begin(), flags.mData.end(), uint8_t(0));
        obj.mHeights = &heights;
        obj.mVertexFlags = &flags;
    }

    void CopyFrom(const TestTerrain &src)
    {
        obj.mWidth = src.obj.mWidth;
        obj.mHeight = src.obj.mHeight;
        obj.mVertsX = src.obj.mVertsX;
        obj.mVertsY = src.obj.mVertsY;
        obj.mVertsX2 = src.obj.mVertsX2;
        obj.mVertsY2 = src.obj.mVertsY2;
        obj.mCellSize = src.obj.mCellSize;
        obj.mInvCellSize = src.obj.mInvCellSize;
        obj.mWorldSizeX = src.obj.mWorldSizeX;
        obj.mWorldSizeY = src.obj.mWorldSizeY;
        obj.mWaterLevel = src.obj.mWaterLevel;
        obj.mNormalsValid = src.obj.mNormalsValid;
        obj.mNormals = src.obj.mNormals;
        obj.mFaceRowA = src.obj.mFaceRowA;
        obj.mFaceRowB = src.obj.mFaceRowB;
        obj.mPaint = src.obj.mPaint;
        obj.mShoreRows = src.obj.mShoreRows;
        obj.mLotRows = src.obj.mLotRows;
        obj.mTerrainType = src.obj.mTerrainType;
        heights.mRefCount = 10;
        heights.mWidth = src.heights.mWidth;
        heights.mHeight = src.heights.mHeight;
        heights.mData = src.heights.mData;
        flags.mRefCount = 10;
        flags.mWidth = src.flags.mWidth;
        flags.mHeight = src.flags.mHeight;
        flags.mData = src.flags.mData;
        obj.mHeights = &heights;
        obj.mVertexFlags = &flags;
    }

    ~TestTerrain()
    {
        obj.mHeights = nullptr;
        obj.mVertexFlags = nullptr;
    }
};

// ---- fake globals / occupant manager / neighborhood / lot ----
struct FakeGlobalsState {
    void *occupantMgr = nullptr;
    void *neighborhood = nullptr;
    uint32_t seed = 0;
    bool hasBaseFlag80 = false;
    bool lotExists = true;
    int32_t lotBounds[4] = {0, 0, 0, 0};
    float lotElevation = 45.0f;
    std::vector<void *> overlapRecords;
    uint32_t occHitMask = 0;
    uint32_t lotHitMask = 0;
    uint32_t occCalls = 0;
    uint32_t lotCalls = 0;
};
FakeGlobalsState gState;

void *__fastcall Globals_GetHood(void *, void *) { return gState.neighborhood; }
void *__fastcall Globals_GetOcc(void *, void *) { return gState.occupantMgr; }
const void *gGlobalsVt[20] = {};
struct FakeGlobalsObj {
    const void *vt = gGlobalsVt;
} gGlobalsObj;

bool __fastcall Occ_FindInRect(void *, void *, const int32_t *rect, uint8_t mask, void *out)
{
    const uint32_t call = gState.occCalls++;
    const bool hit = ((gState.occHitMask >> (call & 31)) & 1u) != 0;
    Log(0x1001), Log(uint32_t(rect[0])), Log(uint32_t(rect[1])), Log(uint32_t(rect[2])), Log(uint32_t(rect[3])),
        Log(mask), Log(out != nullptr), Log(hit);
    return hit;
}
const void *gOccVt[16] = {};
struct FakeOccObj {
    const void *vt = gOccVt;
} gOccObj;

bool __fastcall BaseLot_HasFlags(void *, void *, uint32_t bits)
{
    Log(0x2001), Log(bits);
    return (bits & 0x80u) != 0 && gState.hasBaseFlag80;
}
const void *gBaseLotVt[30] = {};
struct FakeBaseLotObj {
    const void *vt = gBaseLotVt;
} gBaseLotObj;

void *__fastcall Lot_GetBase(void *, void *) { return &gBaseLotObj; }
void __fastcall Lot_GetBounds(void *, void *, int32_t *out)
{
    std::memcpy(out, gState.lotBounds, sizeof(gState.lotBounds));
    Log(0x2002);
}
float __fastcall Lot_GetElevation(void *, void *)
{
    Log(0x2003);
    return gState.lotElevation;
}
const void *gLotVt[24] = {};
struct FakeLotObj {
    const void *vt = gLotVt;
} gLotObj;

void *__fastcall Hood_GetLot(void *, void *, int32_t lotId)
{
    Log(0x3001), Log(uint32_t(lotId));
    return gState.lotExists ? &gLotObj : nullptr;
}
void *__fastcall Hood_FindLotOverlapping(void *, void *, const int32_t *rect)
{
    const uint32_t call = gState.lotCalls++;
    const bool hit = ((gState.lotHitMask >> (call & 31)) & 1u) != 0;
    Log(0x3002), Log(uint32_t(rect[0])), Log(uint32_t(rect[1])), Log(uint32_t(rect[2])), Log(uint32_t(rect[3])), Log(hit);
    return hit ? &gLotObj : nullptr;
}
void __fastcall Hood_CollectLotsOverlapping(void *, void *, const int32_t *rect, LotRecordVector *out)
{
    Log(0x3003), Log(uint32_t(rect[0])), Log(uint32_t(rect[1])), Log(uint32_t(rect[2])), Log(uint32_t(rect[3]));
    out->clear();
    const uint32_t call = gState.lotCalls++;
    // Deterministic subset of overlapRecords per call: empty, real record pointers (which differ from lotId, matching
    // ORIGINAL-BUG 0x4aef68), and an explicit record whose pointer bits equal lotId.
    if ((gState.lotHitMask >> (call & 31)) & 1u) {
        for (void *rec : gState.overlapRecords) out->push_back(rec);
    }
}
const void *gHoodVt[68] = {};
struct FakeHoodObj {
    const void *vt = gHoodVt;
} gHoodObj;

void InitFakeVTables()
{
    static bool done = false;
    if (done) return;
    done = true;
    gGlobalsVt[6] = reinterpret_cast<const void *>(&Globals_GetHood);
    gGlobalsVt[12] = reinterpret_cast<const void *>(&Globals_GetOcc);
    gOccVt[10] = reinterpret_cast<const void *>(&Occ_FindInRect);
    gBaseLotVt[24] = reinterpret_cast<const void *>(&BaseLot_HasFlags);
    gLotVt[4] = reinterpret_cast<const void *>(&Lot_GetBase);
    gLotVt[12] = reinterpret_cast<const void *>(&Lot_GetBounds);
    gLotVt[16] = reinterpret_cast<const void *>(&Lot_GetElevation);
    gHoodVt[57] = reinterpret_cast<const void *>(&Hood_GetLot);
    gHoodVt[59] = reinterpret_cast<const void *>(&Hood_FindLotOverlapping);
    gHoodVt[60] = reinterpret_cast<const void *>(&Hood_CollectLotsOverlapping);
}

// ---- Stand-ins for LoadTerrainTypes / ParsePaintInfoCallback ----
using startupobj::CurvePoint;
struct CurveFakeState {
    std::vector<CurvePoint> points;
    bool parseRet = true;
};
CurveFakeState gCurveFake;

bool __fastcall StandCurveParse(startupobj::ZeroedVector20 *curve, void *, cRZString *text)
{
    Log(0x4001), Log(HashStr(text->ToChar())), Log(uint32_t(text->mString.size()));
    curve->count = static_cast<int32_t>(gCurveFake.points.size());
    return gCurveFake.parseRet;
}
void RecordCurvePoints(const startupobj::ZeroedVector20 &curve, std::vector<CurvePoint> &out)
{
    Log(0x4002), Log(uint32_t(curve.count));
    out = gCurveFake.points;
}
void __fastcall StandCurveGetPoints(const startupobj::ZeroedVector20 *curve, void *, std::vector<CurvePoint> *out)
{
    RecordCurvePoints(*curve, *out);
}

struct IniFakeFile {
    std::string path;
    bool exists = true;
    std::vector<std::pair<std::string, std::string>> paintInfos;
    std::vector<std::pair<std::string, std::string>> terrainTypes;
    std::vector<std::pair<std::string, std::vector<std::pair<std::string, std::string>>>> paintMaps;
    std::vector<std::pair<std::string, std::string>> tunables;
};
struct IniFakeWorld {
    std::vector<IniFakeFile> files;
    std::string activePath;
};
IniFakeWorld gIniWorld;

struct IniPathNode {
    IniPathNode *mNext;
    IniPathNode *mPrev;
    GZString mText;
};

bool __cdecl StandGetAppOptionList(uint32_t id, void *listPtr, uint32_t a, uint32_t b, int32_t mask)
{
    Log(0x5001), Log(id), Log(a), Log(b), Log(uint32_t(mask));
    auto *hdr = static_cast<appdebugger::ListHeader *>(listPtr);
    auto *sentinel = static_cast<IniPathNode *>(hdr->mHead);
    for (const IniFakeFile &f : gIniWorld.files) {
        auto *node = static_cast<IniPathNode *>(appdebugger::AllocateListNodes(1, 0));
        ::new (&node->mText) GZString(f.path.c_str());
        node->mNext = sentinel;
        node->mPrev = sentinel->mPrev;
        sentinel->mPrev->mNext = node;
        sentinel->mPrev = node;
        ++hdr->mSize;
    }
    return true;
}

bool __cdecl StandPathExists(const cIGZString &path)
{
    const char *p = path.ToChar();
    Log(0x5002), Log(HashStr(p));
    for (const IniFakeFile &f : gIniWorld.files) {
        if (f.path == p) return f.exists;
    }
    return false;
}

const IniFakeFile *ActiveIniFile(const cRZIniFile *ini)
{
    const char *p = ini->mPath.ToChar();
    for (const IniFakeFile &f : gIniWorld.files) {
        if (f.path == p) return &f;
    }
    return nullptr;
}

bool __fastcall StandIniForEachKey(cRZIniFile *ini, void *, const cIGZString *section, cRZIniFile::KeyCallback cb, void *ctx)
{
    const char *sec = section->ToChar();
    Log(0x5003), Log(HashStr(ini->mPath.ToChar())), Log(HashStr(sec));
    const IniFakeFile *f = ActiveIniFile(ini);
    if (!f) return false;
    auto runList = [&](const std::vector<std::pair<std::string, std::string>> &kv) {
        for (const auto &[k, v] : kv) {
            cRZString ks(k.c_str());
            cRZString vs(v.c_str());
            cb(ks.AsInterface(), vs.AsInterface(), ctx);
        }
    };
    if (std::strcmp(sec, "PaintInfos") == 0) {
        runList(f->paintInfos);
        return true;
    }
    if (std::strcmp(sec, "TerrainTypeInfos") == 0) {
        runList(f->terrainTypes);
        return true;
    }
    for (const auto &[name, rows] : f->paintMaps) {
        if (name == sec) {
            runList(rows);
            return true;
        }
    }
    return false;
}

bool __fastcall StandIniGetString(cRZIniFile *ini, void *, const cIGZString *section, const cIGZString *key, cIGZString *out)
{
    const char *sec = section->ToChar();
    const char *k = key->ToChar();
    Log(0x5004), Log(HashStr(ini->mPath.ToChar())), Log(HashStr(sec)), Log(HashStr(k));
    const IniFakeFile *f = ActiveIniFile(ini);
    if (!f || std::strcmp(sec, "NHoodTerrainTunables") != 0) return false;
    for (const auto &[tk, tv] : f->tunables) {
        if (tk == k) {
            static_cast<cRZString *>(out)->mString.assign(tv);
            return true;
        }
    }
    return false;
}

// Guard that saves & restores all cTSNHoodTerrain static globals around tests via clean container swaps.
struct TerrainStaticsGuard {
    float maxBeachAlt = ts2_rva_10131a8;
    uint8_t maxBeachW = ts2_rva_10131ac;
    uint8_t maxRoadProx = ts2_rva_10131ad;
    float heightRange = ts2_rva_10131b0;
    float waterDepth = ts2_rva_10131b4;
    uint8_t loaded = ts2_rva_10daad4;
    uint8_t maxType = ts2_rva_10daad5;
    float cliffMax = ts2_rva_10daad8;
    float cliffMin = ts2_rva_10daadc;
    float cliffInv = ts2_rva_10daae0;
    cTSNHoodTerrainPaintMap savedMap;
    cTSNHoodTerrainTypeVector savedVec;

    TerrainStaticsGuard()
    {
        // Note: in the uninitialized test image, ts2_rva_10dab00 is zeroed (no XC static init ran), so we swap a live
        // empty map into it and restore the original raw bytes only if its head was null; otherwise swap back cleanly.
        std::memcpy(rawMap, &ts2_rva_10dab00, sizeof(rawMap));
        std::memcpy(rawVec, &ts2_rva_10daae8, sizeof(rawVec));
        const void *head = nullptr;
        std::memcpy(&head, rawMap + 4, sizeof(head));
        liveImageContainers = (head != nullptr);
        if (liveImageContainers) {
            savedMap.swap(ts2_rva_10dab00);
            savedVec.swap(ts2_rva_10daae8);
        } else {
            ::new (&ts2_rva_10dab00) cTSNHoodTerrainPaintMap();
            ::new (&ts2_rva_10daae8) cTSNHoodTerrainTypeVector();
        }
    }
    ~TerrainStaticsGuard()
    {
        if (liveImageContainers) {
            ts2_rva_10dab00.swap(savedMap);
            ts2_rva_10daae8.swap(savedVec);
        } else {
            ts2_rva_10dab00.~cTSNHoodTerrainPaintMap();
            ts2_rva_10daae8.~cTSNHoodTerrainTypeVector();
            std::memcpy(&ts2_rva_10dab00, rawMap, sizeof(rawMap));
            std::memcpy(&ts2_rva_10daae8, rawVec, sizeof(rawVec));
        }
        ts2_rva_10131a8 = maxBeachAlt;
        ts2_rva_10131ac = maxBeachW;
        ts2_rva_10131ad = maxRoadProx;
        ts2_rva_10131b0 = heightRange;
        ts2_rva_10131b4 = waterDepth;
        ts2_rva_10daad4 = loaded;
        ts2_rva_10daad5 = maxType;
        ts2_rva_10daad8 = cliffMax;
        ts2_rva_10daadc = cliffMin;
        ts2_rva_10daae0 = cliffInv;
    }

private:
    bool liveImageContainers = false;
    alignas(4) uint8_t rawMap[sizeof(cTSNHoodTerrainPaintMap)]{};
    alignas(4) uint8_t rawVec[sizeof(cTSNHoodTerrainTypeVector)]{};
};

} // namespace nhood_helpers_test

using namespace nhood_helpers_test;

DIFF_TEST(NHoodTerrain_RecomputeNormals, 0x4ade70)
{
    auto orig = ctx.Original<void(__thiscall *)(cTSNHoodTerrain *, const uint32_t *)>(0x4ade70);
    const uint32_t shapes[][2] = {{1, 1}, {2, 2}, {4, 4}, {5, 3}, {3, 5}};
    const float cellSizes[] = {10.0f, 1.0f, 2.5f};

    for (uint32_t seed = 0; seed < 40; ++seed) {
        std::mt19937 gen(seed * 997u + 0x4ade70u);
        const uint32_t w = shapes[seed % 5][0];
        const uint32_t h = shapes[seed % 5][1];
        const float cs = cellSizes[seed % 3];
        TestTerrain a, b;
        a.Init(w, h, cs, 20.0f, gen);
        if (seed % 7 == 0) std::fill(a.heights.mData.begin(), a.heights.mData.end(), 12.0f);
        // Pre-fill normals with distinct sentinels to verify exact written vs untouched vertices.
        for (size_t i = 0; i < a.obj.mNormals.size(); ++i)
            a.obj.mNormals[i] = cTSNHoodTerrainVec3(float(i) + 0.25f, -1.5f, 3.0f);
        b.CopyFrom(a);

        const uint32_t rects[][4] = {
            {0, 0, w, h},
            {0, 0, 0, 0},
            {1, 1, w > 1 ? w - 1 : 0, h > 1 ? h - 1 : 0},
            {0, h > 1 ? 2 : 1, w, h},
            {w > 1 ? 2 : 1, 0, w, h},
            {w, h, w, h},
            {w + 2, h + 2, w + 3, h + 3},
            {2, 2, 1, 1},
        };
        const uint32_t *rect = rects[seed % 8];
        orig(&a.obj, rect);
        b.obj.RecomputeNormals(rect);

        CHECK_EQ(a.obj.mNormalsValid, b.obj.mNormalsValid);
        CHECK_EQ(a.obj.mNormals.size(), b.obj.mNormals.size());
        for (size_t i = 0; i < a.obj.mNormals.size(); ++i) {
            CHECK_EQ(a.obj.mNormals[i].x, b.obj.mNormals[i].x);
            CHECK_EQ(a.obj.mNormals[i].y, b.obj.mNormals[i].y);
            CHECK_EQ(a.obj.mNormals[i].z, b.obj.mNormals[i].z);
        }
        for (size_t i = 0; i < a.obj.mFaceRowA.size(); ++i) {
            CHECK_EQ(a.obj.mFaceRowA[i].x, b.obj.mFaceRowA[i].x);
            CHECK_EQ(a.obj.mFaceRowA[i].y, b.obj.mFaceRowA[i].y);
            CHECK_EQ(a.obj.mFaceRowA[i].z, b.obj.mFaceRowA[i].z);
            CHECK_EQ(a.obj.mFaceRowB[i].x, b.obj.mFaceRowB[i].x);
            CHECK_EQ(a.obj.mFaceRowB[i].y, b.obj.mFaceRowB[i].y);
            CHECK_EQ(a.obj.mFaceRowB[i].z, b.obj.mFaceRowB[i].z);
        }
    }
}

DIFF_TEST(NHoodTerrain_SpreadDistance, 0x4aefe0)
{
    auto orig = ctx.Original<uint8_t(__cdecl *)(std::vector<std::vector<uint8_t>> *, uint8_t, uint8_t)>(0x4aefe0);
    // Empty cases: 0 rows, and rows with 0 cols.
    {
        std::vector<std::vector<uint8_t>> g1, g2;
        CHECK_EQ(orig(&g1, 0, 5), cTSNHoodTerrain::SpreadDistance(&g2, 0, 5));
        g1.resize(2);
        g2.resize(2);
        CHECK_EQ(orig(&g1, 3, 5), cTSNHoodTerrain::SpreadDistance(&g2, 3, 5));
    }
    const uint32_t dims[][2] = {{1, 1}, {3, 3}, {5, 4}, {6, 6}};
    for (uint32_t seed = 0; seed < 80; ++seed) {
        std::mt19937 gen(seed * 1301u + 0x4aefe0u);
        const uint32_t rows = dims[seed % 4][0];
        const uint32_t cols = dims[seed % 4][1];
        const uint8_t startVal = static_cast<uint8_t>(seed % 5 == 0 ? 252 : (seed % 4));
        const uint8_t steps = static_cast<uint8_t>(seed % 7 == 0 ? 0 : (seed % 10));
        std::vector<std::vector<uint8_t>> g1(rows, std::vector<uint8_t>(cols, 0xff));
        for (uint32_t r = 0; r < rows; ++r) {
            for (uint32_t c = 0; c < cols; ++c) {
                const uint32_t pick = gen() % 6;
                if (pick == 0)
                    g1[r][c] = startVal;
                else if (pick == 1)
                    g1[r][c] = static_cast<uint8_t>(startVal + (gen() % 4));
                else
                    g1[r][c] = 50;
            }
        }
        if (seed % 9 == 0) {
            // No cell matches startVal -> early stop!
            for (auto &row : g1) std::fill(row.begin(), row.end(), uint8_t(50));
        }
        auto g2 = g1;
        const uint8_t r1 = orig(&g1, startVal, steps);
        const uint8_t r2 = cTSNHoodTerrain::SpreadDistance(&g2, startVal, steps);
        CHECK_EQ(r1, r2);
        CHECK_EQ(g1, g2);
    }
}

DIFF_TEST(NHoodTerrain_ComputeLotDistance, 0x4ae410)
{
    InitFakeVTables();
    Globals globals;
    globals.SetWord(0x10cc288, reinterpret_cast<uintptr_t>(&gGlobalsObj));
    TerrainStaticsGuard guard;
    auto orig = ctx.Original<void(__thiscall *)(cTSNHoodTerrain *)>(0x4ae410);

    const uint8_t maxProxes[] = {1, 5, 16, 50, 200};
    for (uint32_t seed = 0; seed < 40; ++seed) {
        std::mt19937 gen(seed * 733u + 0x4ae410u);
        const uint32_t dim = (seed % 4) + 1; // square grids 1..4
        TestTerrain a, b;
        a.Init(dim, dim, 10.0f, 20.0f, gen);
        // Add an extra sentinel element past mVertsY on each row (never read by SpreadDistance when mVertsY < row size)
        // on one seed to catch y <= mVertsY off-by-one writes.
        if (seed == 1) a.obj.mVertsY = dim;
        for (auto &row : a.obj.mLotRows) std::fill(row.begin(), row.end(), uint8_t(0x77));
        b.CopyFrom(a);

        ts2_rva_10131ad = maxProxes[seed % 5];
        gState = FakeGlobalsState{};
        gState.occupantMgr = (seed % 8 == 0) ? nullptr : &gOccObj;
        gState.occHitMask = (seed % 5 == 0 || seed == 1) ? 0u : gen();

        gLog.clear();
        gState.occCalls = 0;
        orig(&a.obj);
        const auto logA = gLog;

        gLog.clear();
        gState.occCalls = 0;
        b.obj.ComputeLotDistance();
        const auto logB = gLog;

        CHECK_EQ(logA, logB);
        CHECK_EQ(a.obj.mLotRows, b.obj.mLotRows);
    }
}

DIFF_TEST(NHoodTerrain_MarkLocked, 0x4ae5c0)
{
    InitFakeVTables();
    Globals globals;
    globals.SetWord(0x10cc288, reinterpret_cast<uintptr_t>(&gGlobalsObj));
    auto orig = ctx.Original<void(__thiscall *)(cTSNHoodTerrain *, const int32_t *, std::vector<bool> *, uint32_t)>(0x4ae5c0);

    for (uint32_t seed = 0; seed < 48; ++seed) {
        std::mt19937 gen(seed * 541u + 0x4ae5c0u);
        const uint32_t w = (seed % 4) + 2;
        const uint32_t h = ((seed / 4) % 3) + 2;
        TestTerrain a, b;
        a.Init(w, h, 10.0f, 20.0f, gen);
        b.CopyFrom(a);

        const int32_t rects[][4] = {
            {0, 0, int32_t(w), int32_t(h)},
            {0, 0, 1, 1},
            {-1, -1, 1, 1},
            {int32_t(w) - 1, int32_t(h) - 1, int32_t(w) + 1, int32_t(h) + 1},
        };
        const int32_t *rect = rects[seed % 4];
        const bool lockLots = (seed % 6 != 0);
        const uint32_t lockArg = lockLots ? (0xaa00u | 1u) : 0xaa00u; // non-zero upper bytes!

        gState = FakeGlobalsState{};
        gState.occupantMgr = (seed % 11 == 0) ? nullptr : &gOccObj;
        gState.neighborhood = (seed % 13 == 0) ? nullptr : &gHoodObj;
        gState.occHitMask = gen();
        gState.lotHitMask = gen();

        std::vector<bool> outA(5, true), outB(5, true);
        gLog.clear();
        gState.occCalls = 0;
        gState.lotCalls = 0;
        orig(&a.obj, rect, &outA, lockArg);
        const auto logA = gLog;

        gLog.clear();
        gState.occCalls = 0;
        gState.lotCalls = 0;
        b.obj.MarkLocked(rect, &outB, lockLots);
        const auto logB = gLog;

        CHECK_EQ(logA, logB);
        CHECK_EQ(outA, outB);
    }
}

DIFF_TEST(NHoodTerrain_AddPaintWeight, 0x4ad370)
{
    auto orig = ctx.Original<void(__thiscall *)(cTSNHoodTerrain *, int32_t, int32_t, uint32_t, float)>(0x4ad370);
    std::mt19937 gen(0x4ad370u);
    TestTerrain a, b;
    a.Init(3, 3, 10.0f, 20.0f, gen);
    b.CopyFrom(a);

    struct Op {
        int32_t x, y;
        uint32_t type;
        float weight;
    };
    const Op ops[] = {
        {1, 1, 2, 0.5f},  // slot 0
        {1, 1, 2, 0.3f},  // existing smaller -> ignored
        {1, 1, 2, 0.8f},  // existing larger -> updated
        {1, 1, 5, 0.4f},  // slot 1
        {1, 1, 7, 0.6f},  // slot 2
        {1, 1, 9, 0.2f},  // full, smaller than min -> ignored
        {1, 1, 9, 0.4f},  // full, equal to min -> ignored
        {1, 1, 9, 0.7f},  // full, larger than min (slot 1) -> evicts slot 1
        {1, 1, 11, 0.9f}, // full, larger than min (slot 2) -> evicts slot 2
        {1, 1, 13, 1.0f}, // full, larger than min (slot 1) -> evicts slot 1
        {1, 2, 1, 0.8f},  // min in slot 2, 4th weight smaller than slot 2 -> must NOT evict (kills layers[3] OOB read)
        {1, 2, 2, 0.7f},
        {1, 2, 3, 0.5f},
        {1, 2, 4, 0.4f},
        {0, 0, 1, 0.2f},  // min in slot 0
        {0, 0, 2, 0.5f},
        {0, 0, 3, 0.8f},
        {0, 0, 4, 0.6f},  // evicts slot 0
        {2, 2, 1, 0.5f},  // equal weights tie-break -> evicts slot 0
        {2, 2, 2, 0.5f},
        {2, 2, 3, 0.5f},
        {2, 2, 4, 0.9f},
    };
    for (const Op &op : ops) {
        orig(&a.obj, op.x, op.y, op.type, op.weight);
        b.obj.AddPaintWeight(op.x, op.y, static_cast<uint8_t>(op.type), op.weight);
        for (size_t i = 0; i < a.obj.mPaint.size(); ++i) {
            for (int k = 0; k < 3; ++k) {
                CHECK_EQ(a.obj.mPaint[i].mLayers[k].mType, b.obj.mPaint[i].mLayers[k].mType);
                CHECK_EQ(a.obj.mPaint[i].mLayers[k].mWeight, b.obj.mPaint[i].mLayers[k].mWeight);
            }
        }
    }
}

DIFF_TEST(NHoodTerrain_ComputePaintWeights, 0x4ae7f0)
{
    TerrainStaticsGuard guard;
    auto orig = ctx.Original<void(__thiscall *)(cTSNHoodTerrain *)>(0x4ae7f0);

    // Populate paint infos (id 1 = grass, id 2 = beach, id 3 = cliff, id 4 = mountain, id 5 = zero-weight).
    auto addInfo = [](uint8_t id, float mult, int32_t radius, float maxDist, float val0, float val1) {
        auto &info = ts2_rva_10dab00[id];
        info.mWeightMultiplier = mult;
        info.mRadiusCells = radius;
        info.mMaxDistance = maxDist;
        info.mFalloffCurve.items.clear();
        info.mFalloffCurve.items.push_back({0.0f, val0, 0.0f, val0, 0.0f});
        const float slope = maxDist > 0.0f ? (val1 - val0) / maxDist : 0.0f;
        info.mFalloffCurve.items.push_back({maxDist, val1, 0.0f, val0, slope});
        info.mFalloffCurve.count = 2;
    };
    addInfo(1, 1.0f, 1, 10.0f, 1.0f, 0.5f); // maxDist == 1 * cellSize with val1 > 0 tests dist < maxDist boundary!
    addInfo(2, 0.8f, 1, 12.0f, 1.0f, 0.2f);
    addInfo(3, 1.2f, 0, 0.0f, 1.0f, 1.0f);
    addInfo(4, 0.9f, 2, 25.0f, 0.8f, 0.1f);
    addInfo(5, 0.0f, 1, 15.0f, 1.0f, 0.0f); // zero multiplier -> w <= 0 skip!

    cTSNHoodTerrainTypeEntry typeEntry;
    typeEntry.mName.mString = "Temperate";
    typeEntry.mCliffPaintId = 3;
    typeEntry.mBeachPaintId = 2;
    for (int r = 0; r < 32; ++r)
        for (int c = 0; c < 16; ++c)
            typeEntry.mPaintMap[r][c] = (r == 0 && c == 0) ? 99u : ((r + c) % 3 == 0 ? 4u : ((r + c) % 3 == 1 ? 1u : 5u));

    ts2_rva_10131a8 = 4.0f;   // MaxBeachAltitude
    ts2_rva_10131ac = 2;      // MaxBeachWidthInCells
    ts2_rva_10131b0 = 100.0f; // HeightRangeForTemperatureDistribution
    ts2_rva_10131b4 = 15.0f;  // WaterDepthThresholdForPaint
    ts2_rva_10daadc = 0.8f;   // CliffCosMin
    ts2_rva_10daad8 = 0.5f;   // CliffCosMax
    ts2_rva_10daae0 = 1.0f / (0.8f - 0.5f);

    for (uint32_t seed = 0; seed < 24; ++seed) {
        std::mt19937 gen(seed * 1013u + 0x4ae7f0u);
        const uint32_t dim = (seed % 3) + 3; // 3..5
        TestTerrain a, b;
        a.Init(dim, dim, 10.0f, 20.0f, gen);
        a.obj.mTerrainType = &typeEntry;
        for (uint32_t y = 0; y < a.obj.mVertsY; ++y) {
            for (uint32_t x = 0; x < a.obj.mVertsX; ++x) {
                const uint32_t idx = a.obj.mVertsX * y + x;
                const uint32_t kind = (seed + idx) % 6;
                if (kind == 0) {
                    // Deep water (depth > 15 -> height < 5)
                    a.heights.mData[idx] = 0.0f;
                    a.obj.mNormals[idx] = {0.0f, 0.0f, 1.0f};
                    a.obj.mShoreRows[x][y] = 0;
                } else if (kind == 1) {
                    // Steep cliff (|nz| <= 0.5)
                    a.heights.mData[idx] = 40.0f;
                    a.obj.mNormals[idx] = {0.0f, 0.0f, -0.3f};
                    a.obj.mShoreRows[x][y] = 4;
                } else if (kind == 2) {
                    // Ramped cliff (0.5 < |nz| < 0.8) and exact cliff boundary (|nz| == 0.8)
                    a.heights.mData[idx] = 50.0f;
                    a.obj.mNormals[idx] = {0.0f, 0.0f, (seed % 2 == 0) ? 0.65f : 0.8f};
                    a.obj.mShoreRows[x][y] = 4;
                } else if (kind == 3) {
                    // Beach (shore <= 2, height <= 24, depth <= 15)
                    a.heights.mData[idx] = 21.0f;
                    a.obj.mNormals[idx] = {0.0f, 0.0f, 0.95f};
                    a.obj.mShoreRows[x][y] = 1;
                } else if (kind == 4) {
                    // High altitude (clamps altRow to 0)
                    a.heights.mData[idx] = 250.0f;
                    a.obj.mNormals[idx] = {0.0f, 0.0f, 0.9f};
                    a.obj.mShoreRows[x][y] = 4;
                } else {
                    // Mid-low altitude (clamps altRow to 31 when below water)
                    a.heights.mData[idx] = (idx % 2 == 0) ? 10.0f : 60.0f;
                    a.obj.mNormals[idx] = {0.0f, 0.0f, 0.92f};
                    a.obj.mShoreRows[x][y] = 3;
                }
                a.obj.mLotRows[x][y] = static_cast<uint8_t>(gen() % 16);
            }
        }
        if (seed == 1) typeEntry.mCliffPaintId = 5; // zero multiplier on cliff
        else typeEntry.mCliffPaintId = 3;
        b.CopyFrom(a);

        orig(&a.obj);
        b.obj.ComputePaintWeights();

        for (size_t i = 0; i < a.obj.mPaint.size(); ++i) {
            for (int k = 0; k < 3; ++k) {
                CHECK_EQ(a.obj.mPaint[i].mLayers[k].mType, b.obj.mPaint[i].mLayers[k].mType);
                CHECK_EQ(a.obj.mPaint[i].mLayers[k].mWeight, b.obj.mPaint[i].mLayers[k].mWeight);
            }
        }
    }
}

DIFF_TEST(NHoodTerrain_FlattenUnderLot, 0x4aee30)
{
    InitFakeVTables();
    AllocatorScope allocator;
    Globals globals;
    globals.SetWord(0x10cc288, reinterpret_cast<uintptr_t>(&gGlobalsObj));
    // Stand in message server so SetHeightAt(..., true) -> SendTerrainMessage doesn't dereference null!
    static uint32_t msgCalls = 0;
    struct FakeMsgSrv {
        static bool __fastcall Send(void *, void *, void *) { Log(0x6001); ++msgCalls; return true; }
        static bool __fastcall Post(void *, void *, void *, uint32_t) { Log(0x6002); ++msgCalls; return true; }
    };
    const void *msgVt[12] = {};
    msgVt[3] = reinterpret_cast<const void *>(&FakeMsgSrv::Send);
    msgVt[4] = reinterpret_cast<const void *>(&FakeMsgSrv::Post);
    const void *msgObj = msgVt;
    globals.SetWord(0x10f519c, reinterpret_cast<uintptr_t>(&msgObj));

    auto orig = ctx.Original<void(__thiscall *)(cTSNHoodTerrain *, int32_t)>(0x4aee30);

    for (uint32_t seed = 0; seed < 36; ++seed) {
        std::mt19937 gen(seed * 619u + 0x4aee30u);
        TestTerrain a, b;
        a.Init(4, 4, 10.0f, 20.0f, gen);
        b.CopyFrom(a);

        gState = FakeGlobalsState{};
        gState.neighborhood = &gHoodObj;
        gState.occupantMgr = (seed == 2) ? nullptr : &gOccObj;
        gState.lotExists = (seed != 0);
        gState.hasBaseFlag80 = (seed == 1);
        gState.lotElevation = 33.5f + float(seed);
        gState.occHitMask = gen();
        gState.lotHitMask = gen();
        static int32_t fakeRecA = 100, fakeRecB = 200;
        void *matchingBits = nullptr;
        const int32_t matchingId = 42;
        std::memcpy(&matchingBits, &matchingId, sizeof(matchingId));
        if (seed % 3 == 0)
            gState.overlapRecords = {matchingBits}; // explicit case where record pointer bits equal lotId (ORIGINAL-BUG 0x4aef68)
        else if (seed % 3 == 1)
            gState.overlapRecords = {&fakeRecA};
        else
            gState.overlapRecords = {matchingBits, &fakeRecB};

        if (seed == 3) { gState.lotBounds[0] = 5; gState.lotBounds[1] = 1; gState.lotBounds[2] = 2; gState.lotBounds[3] = 2; }
        else if (seed == 4) { gState.lotBounds[0] = 1; gState.lotBounds[1] = 5; gState.lotBounds[2] = 2; gState.lotBounds[3] = 2; }
        else if (seed == 5) { gState.lotBounds[0] = 1; gState.lotBounds[1] = 1; gState.lotBounds[2] = 5; gState.lotBounds[3] = 2; }
        else if (seed == 6) { gState.lotBounds[0] = 1; gState.lotBounds[1] = 1; gState.lotBounds[2] = 2; gState.lotBounds[3] = 5; }
        else { gState.lotBounds[0] = 1; gState.lotBounds[1] = 1; gState.lotBounds[2] = 3; gState.lotBounds[3] = 3; }

        gLog.clear();
        gState.occCalls = 0;
        gState.lotCalls = 0;
        orig(&a.obj, 42);
        const auto logA = gLog;

        gLog.clear();
        gState.occCalls = 0;
        gState.lotCalls = 0;
        b.obj.FlattenUnderLot(42);
        const auto logB = gLog;

        CHECK_EQ(logA, logB);
        CHECK_EQ(a.heights.mData, b.heights.mData);
    }
}

DIFF_TEST(NHoodTerrain_ParsePaintMapRowCallback, 0x4ad970)
{
    auto orig = ctx.Original<void(__cdecl *)(const cIGZString *, const cIGZString *, void *)>(0x4ad970);
    const char *keys[] = {"0", "15", "31"};
    const char *vals[] = {
        "1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16",
        "0x10, 0x20, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 0",
        "7,8,9", // short row
    };
    for (int i = 0; i < 3; ++i) {
        uint32_t mapA[32][16]{}, mapB[32][16]{};
        std::memset(mapA, 0x55, sizeof(mapA));
        std::memset(mapB, 0x55, sizeof(mapB));
        cRZString k(keys[i]), v(vals[i]);
        orig(k.AsInterface(), v.AsInterface(), mapA);
        cTSNHoodTerrain::ParsePaintMapRowCallback(k.AsInterface(), v.AsInterface(), mapB);
        CHECK_EQ(std::memcmp(mapA, mapB, sizeof(mapA)), 0);
    }
}

DIFF_TEST(NHoodTerrain_ParseTerrainTypeInfoCallback, 0x4adb50)
{
    TerrainStaticsGuard guard;
    auto orig = ctx.Original<void(__cdecl *)(const cIGZString *, const cIGZString *, void *)>(0x4adb50);
    const std::pair<const char *, const char *> cases[] = {
        {"Temperate", "3, 5"},
        {"Desert", "0x10, 0x20"},
        {"Concrete", "7, 9"},
        {"Dirt", "1, 2"},
    };
    auto runSide = [&](bool useOrig) {
        ts2_rva_10daae8.clear();
        for (const auto &[k, v] : cases) {
            cRZString ks(k), vs(v);
            if (useOrig)
                orig(ks.AsInterface(), vs.AsInterface(), nullptr);
            else
                cTSNHoodTerrain::ParseTerrainTypeInfoCallback(ks.AsInterface(), vs.AsInterface(), nullptr);
        }
        std::vector<uint32_t> snap;
        snap.push_back(uint32_t(ts2_rva_10daae8.size()));
        for (const auto &e : ts2_rva_10daae8) {
            snap.push_back(HashStr(e.mName.ToChar()));
            snap.push_back(e.mCliffPaintId);
            snap.push_back(e.mBeachPaintId);
            // mPaintMap is uninitialized stack bytes in 0x4adb50 (filled later by ParsePaintMapRowCallback).
        }
        return snap;
    };
    CHECK_EQ(runSide(true), runSide(false));
}

DIFF_TEST(NHoodTerrain_ParsePaintInfoCallback, 0x4ad450)
{
    TerrainStaticsGuard guard;
    shape::StandIn curveParse(0xc0a86a, &startupobj::ZeroedVector20::ParseFromString, &StandCurveParse);
    shape::CodePatch curveGet(0xc0a727, shape::CodeOf(&StandCurveGetPoints));
    shape::CodePatch curveGetOurs(shape::CodeOf(&::GetCurvePoints), shape::CodeOf(&RecordCurvePoints));
    auto orig = ctx.Original<void(__cdecl *)(const cIGZString *, const cIGZString *, void *)>(0x4ad450);

    struct Case {
        const char *key;
        const char *val;
        std::vector<CurvePoint> pts;
    };
    const Case cases[] = {
        {"5", "1.5,  GrassName , 3,  AltGrass , (0,1),(25,0)", {{0.0f, 1.0f}, {25.0f, 0.0f}}},
        {"2", "0.75, Beach, 0, AltBeach, (0,1),(10.0,0)", {{0.0f, 1.0f}, {10.0f, 0.0f}}},
        {"5", "2.25, GrassUpdated, 7, AltUpdated, ()", {}}, // existing id + empty curve!
        {"12", "0.5, Rock, 1, AltRock, (0,1),(31.2,0)", {{0.0f, 1.0f}, {31.2f, 0.0f}}},
    };

    auto runSide = [&](bool useOrig) {
        ts2_rva_10dab00.clear();
        ts2_rva_10daad5 = 0;
        gLog.clear();
        for (const Case &c : cases) {
            gCurveFake.points = c.pts;
            cRZString ks(c.key), vs(c.val);
            if (useOrig)
                orig(ks.AsInterface(), vs.AsInterface(), nullptr);
            else
                cTSNHoodTerrain::ParsePaintInfoCallback(ks.AsInterface(), vs.AsInterface(), nullptr);
        }
        Log(0x9999), Log(ts2_rva_10daad5), Log(uint32_t(ts2_rva_10dab00.size()));
        for (uint8_t id : {uint8_t(2), uint8_t(5), uint8_t(12)}) {
            const auto it = ts2_rva_10dab00.find(id);
            Log(it != ts2_rva_10dab00.end());
            if (it != ts2_rva_10dab00.end()) {
                LogF(it->second.mWeightMultiplier);
                Log(HashStr(it->second.mName.ToChar()));
                Log(it->second.mFlag);
                Log(HashStr(it->second.mAltName.ToChar()));
                Log(uint32_t(it->second.mRadiusCells));
                LogF(it->second.mMaxDistance);
            }
        }
        return gLog;
    };
    CHECK_EQ(runSide(true), runSide(false));
}

DIFF_TEST(NHoodTerrain_LoadTerrainTypes, 0x4b0c00)
{
    AllocatorScope allocator;
    TerrainStaticsGuard guard;
    shape::StandIn optList(0x1d0c60, &appinit::GetAppOptionList, &StandGetAppOptionList);
    shape::StandIn pathExists(0x1c1242, &cRZFile::PathExists, &StandPathExists);
    shape::StandIn forEach(0x9c5ef2, shape::OurVirtualBody<cRZIniFile>(&cRZIniFile::ForEachKey), &StandIniForEachKey);
    shape::StandIn getStr(0x9c679f, shape::OurVirtualBody<cRZIniFile>(&cRZIniFile::GetString), &StandIniGetString);
    shape::StandIn curveParse(0xc0a86a, &startupobj::ZeroedVector20::ParseFromString, &StandCurveParse);
    shape::CodePatch curveGet(0xc0a727, shape::CodeOf(&StandCurveGetPoints));
    shape::CodePatch curveGetOurs(shape::CodeOf(&::GetCurvePoints), shape::CodeOf(&RecordCurvePoints));
    auto orig = ctx.Original<void(__cdecl *)()>(0x4b0c00);

    auto runCase = [&](const std::vector<IniFakeFile> &files) {
        gIniWorld.files = files;
        gCurveFake.points = {{0.0f, 1.0f}, {20.0f, 0.0f}};
        auto runSide = [&](bool useOrig) {
            ts2_rva_10dab00.clear();
            ts2_rva_10dab00[99].mFlag = 1; // verify LoadTerrainTypes clears stale entries
            ts2_rva_10daae8.clear();
            ts2_rva_10daad4 = 0;
            ts2_rva_10daad5 = 0;
            ts2_rva_10131a8 = 4.0f;
            ts2_rva_10131ac = 2;
            ts2_rva_10131ad = 50;
            ts2_rva_10131b0 = 320.0f;
            ts2_rva_10131b4 = 15.0f;
            ts2_rva_10daad8 = -1.0f;
            ts2_rva_10daadc = -1.0f;
            ts2_rva_10daae0 = -1.0f;
            gLog.clear();
            if (useOrig)
                orig();
            else
                cTSNHoodTerrain::LoadTerrainTypes();
            Log(0x8888);
            Log(ts2_rva_10daad4), Log(ts2_rva_10daad5);
            LogF(ts2_rva_10131a8), Log(ts2_rva_10131ac), Log(ts2_rva_10131ad);
            LogF(ts2_rva_10131b0), LogF(ts2_rva_10131b4);
            LogF(ts2_rva_10daad8), LogF(ts2_rva_10daadc), LogF(ts2_rva_10daae0);
            Log(uint32_t(ts2_rva_10dab00.size()));
            Log(uint32_t(ts2_rva_10daae8.size()));
            for (const auto &e : ts2_rva_10daae8) {
                Log(HashStr(e.mName.ToChar()));
                Log(e.mCliffPaintId), Log(e.mBeachPaintId);
                for (int c = 0; c < 16; ++c) Log(e.mPaintMap[0][c]);
            }
            return gLog;
        };
        CHECK_EQ(runSide(true), runSide(false));
    };

    // 1. Empty option list.
    runCase({});

    // 2. Non-existent file only -> loaded flag stays 0.
    runCase({IniFakeFile{"missing.ini", false, {}, {}, {}, {}}});

    // 3. Single file with all tunables absent (defaults CliffAngleMin=35, CliffAngleMax=55).
    runCase({IniFakeFile{
        "base.ini",
        true,
        {{"1", "1.0, Grass, 0, AltGrass, (0,1),(20,0)"}},
        {{"Temperate", "1, 1"}},
        {{"PaintMapTable_Temperate", {{"0", "1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1"}}}},
        {},
    }});

    // 4. Two files (reverse walk: second applied first, first overrides) + inverted cliff angles (cosMin <= cosMax -> 0).
    runCase({
        IniFakeFile{
            "override.ini",
            true,
            {{"2", "0.8, Sand, 1, AltSand, (0,1),(15,0)"}},
            {{"Desert", "2, 2"}},
            {{"PaintMapTable_Desert", {{"0", "2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2"}}}},
            {{"MaxBeachAltitude", "6.5"},
             {"MaxBeachWidthInCells", "4"},
             {"HeightRangeForTemperatureDistribution", "200.0"},
             {"CliffAngleMin", "60.0"},
             {"CliffAngleMax", "30.0"},
             {"WaterDepthThresholdForPaint", "22.5"},
             {"MaxRoadProximityValue", "40"}},
        },
        IniFakeFile{
            "base2.ini",
            true,
            {{"1", "1.0, Grass, 0, AltGrass, (0,1),(20,0)"}},
            {{"Temperate", "1, 1"}},
            {{"PaintMapTable_Temperate", {{"0", "1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1"}}}},
            {{"CliffAngleMin", "25.0"}, {"CliffAngleMax", "65.0"}},
        },
    });
}
