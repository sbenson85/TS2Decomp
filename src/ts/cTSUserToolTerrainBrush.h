#pragma once
// The brush of the terrain tools: a square mask, turned and scaled, stamped on the terrain's vertices. RVAs are 1.18.0.187.
#include "gz/cIGZBuffer.h"
#include "gz/cRZAutoRefCount.h"
#include "world/cWorldDB.h"

#include <cstddef>
#include <cstdint>

// Declared so that a pointer to one of its functions is one word, as the brush's record holds it.
class __single_inheritance cTSUserToolTerrainBrush;

// cTSUserToolTerrainBrush (vtable 0xdfe7b0, 8 slots; 0x64 bytes). A tool derives from it and overrides what it does to a
// vertex; the brush finds the vertices and their samples of the mask.
class cTSUserToolTerrainBrush {
public:
    static constexpr uint32_t kVTable = 0xdfe7b0;

    // On the terrain, in tiles.
    struct Point {
        float x, y;
    };
    struct Brush;
    // What is done to a vertex under the brush; true when it changed.
    using VertexAction = bool (cTSUserToolTerrainBrush::*)(int32_t x, int32_t y, Brush *brush);
    struct Brush {
        VertexAction mAction;              // +0x00
        cRZAutoRefCount<cIGZBuffer> mMask; // +0x04: a byte a pixel
        uint8_t mThreshold;                // +0x08: samples up to it do nothing (the paint tool)
        float mStrength;                   // +0x0c
        float mSize;                       // +0x10: the side, in tiles
        float mAngle;                      // +0x14
        Point mPosition;                   // +0x18
        Point mLastPosition;               // +0x20
        uint8_t mSample;                   // +0x28: the mask at the vertex that is being changed
        nTSWorld::TerrainRect mTouched;    // +0x2c: the vertices changed by the last stamp, the ends included
    };

    cTSUserToolTerrainBrush();          // 0x79bc7c
    virtual ~cTSUserToolTerrainBrush(); // slot 0: 0x79bcb0 (deleting 0x79bcea)
    // The vertex actions. Slots 1-6 are folded 0x1474a0 here (false; ret 0xc).
    virtual bool RaiseVertex(int32_t x, int32_t y, Brush *brush);  // slot 1
    virtual bool LowerVertex(int32_t x, int32_t y, Brush *brush);  // slot 2
    virtual bool SmoothVertex(int32_t x, int32_t y, Brush *brush); // slot 3
    virtual bool DigVertex(int32_t x, int32_t y, Brush *brush);    // slot 4
    virtual bool AddPaint(int32_t x, int32_t y, Brush *brush);     // slot 5
    virtual bool RemovePaint(int32_t x, int32_t y, Brush *brush);  // slot 6
    virtual void SetPosition(const Point *point);                  // slot 7: 0x79c51d (ret 4): both positions

    // 0x79c45b (ret 0x14): vertices per tile, and the tiles the brush may touch. Always true.
    bool InitBrush(uint32_t verticesPerTile, int32_t minX, int32_t minY, int32_t maxX, int32_t maxY);
    // 0x79c53b (folded with cRZHTTPPing's slot 4). Always true.
    bool ShutdownBrush();
    // 0x79bd09 (ret 4): moves the brush there and does its action to every vertex under it.
    void ApplyAt(const Point *position);

    // True when the last stamp changed something.
    bool HasTouched() const
    {
        return mBrush.mTouched.x0 <= mBrush.mTouched.x1 && mBrush.mTouched.y0 <= mBrush.mTouched.y1;
    }

    static constexpr int32_t kMaxRows = 200; // that a stamp may cover

    bool mBrushInitialized;     // +0x04
    uint32_t mVerticesPerTile;  // +0x08
    uint32_t mUnidentified0C;   // +0x0c UNKNOWN: 0x79bc7c, 0x79c45b and 0x79bd99 pass it over
    int32_t mMinVertexX;        // +0x10
    int32_t mMinVertexY;        // +0x14
    int32_t mMaxVertexX;        // +0x18
    int32_t mMaxVertexY;        // +0x1c
    Brush mBrush;               // +0x20
    float mTilesPerVertex;      // +0x5c
    float mVerticesPerTileReal; // +0x60: 1 / mTilesPerVertex

private:
    // 0x79bd99 (ret 0xc): does the action to the vertices under the brush with its centre at the vertex.
    void Stamp(int32_t centreX, int32_t centreY, Brush *brush);
    // 0x79c1a8 (ret 0x18): the corners of a turned rectangle, around it.
    void TurnedCorners(Point (&corners)[4], float centreX, float centreY, float width, float height, float angle);
    // 0x79c2ad (ret 0x14): the vertices of each row that are inside the corners.
    void FindSpans(const Point (&corners)[4], int32_t *left, int32_t *right, int32_t *top, int32_t *bottom);
};
static_assert(sizeof(cTSUserToolTerrainBrush::VertexAction) == 4, "VertexAction size");
static_assert(offsetof(cTSUserToolTerrainBrush::Brush, mMask) == 0x04, "mMask offset");
static_assert(offsetof(cTSUserToolTerrainBrush::Brush, mStrength) == 0x0c, "mStrength offset");
static_assert(offsetof(cTSUserToolTerrainBrush::Brush, mPosition) == 0x18, "mPosition offset");
static_assert(offsetof(cTSUserToolTerrainBrush::Brush, mSample) == 0x28, "mSample offset");
static_assert(offsetof(cTSUserToolTerrainBrush::Brush, mTouched) == 0x2c, "mTouched offset");
static_assert(sizeof(cTSUserToolTerrainBrush::Brush) == 0x3c, "Brush size");
static_assert(offsetof(cTSUserToolTerrainBrush, mBrush) == 0x20, "mBrush offset");
static_assert(offsetof(cTSUserToolTerrainBrush, mTilesPerVertex) == 0x5c, "mTilesPerVertex offset");
static_assert(sizeof(cTSUserToolTerrainBrush) == 0x64, "cTSUserToolTerrainBrush size");

// 0x79c548 (__cdecl): loads the 8-bit image resource (group 0x4b72da28) into *image, whose old one is let go.
bool __cdecl LoadBrushImage(uint32_t instance, cIGZBuffer **image, uint32_t flags);

// Hook entry points.
struct cTSUserToolTerrainBrushAdapters {
    static cTSUserToolTerrainBrush *__fastcall Construct(cTSUserToolTerrainBrush *self, void *);
    static void __fastcall Destruct(cTSUserToolTerrainBrush *self, void *);
    static cTSUserToolTerrainBrush *__fastcall DeletingDestructor(cTSUserToolTerrainBrush *self, void *, uint32_t flags);
    static void __fastcall SetPosition(cTSUserToolTerrainBrush *self, void *, const cTSUserToolTerrainBrush::Point *point);
};
