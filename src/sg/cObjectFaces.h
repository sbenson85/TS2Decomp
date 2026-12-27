#pragma once
// nTSSG::cObject's side faces (lane 261125k, cObject G2; the interfaces and layout: sg/cObject.h): the bodies of
// cIPlaceable (+0x70), cISpatialDataSource (+0x74), cIIlluminationDataSource (+0x78) and the aggregate (+0x13c) that
// only cObject's family reaches. cObject is not yet our class (its constructor is G5's), so the bodies take `this` as
// the game hands it, a face of a game object, and reach the object's cIObject face through its vbptr
// (object_faces::ObjectFaceOf). The hooks (src/hook/tables/cObjectFaces.cpp) send each RVA to the adapter below.
#include "sg/cObject.h"
#include "ts/cTSObjectFootprint.h" // FootprintCache

#include <cstdint>

namespace nGZSceneGraph {
class cIDataListItem; // sg/cDataListItem.h
}

namespace nTSSG::object_faces {

// The hooks' entry points (thiscall bodies as __fastcall: `face` in ecx, edx unused).
struct cObjectFaceAdapters {
    // ---- cIIlluminationDataSource (+0x78) ----
    static float __fastcall GetLuminance(void *face, void *, uint32_t key);         // 0x25d600
    static float __fastcall GetSampleLuminance(void *face, void *, int16_t index);  // 0x259a70

    // ---- cISpatialDataSource (+0x74) ----
    static bool __fastcall GetFacing(void *face, void *, int32_t *out); // 0x25b700
    static cISpatialDataSource::cPosition *__fastcall GetNodePosition(void *face, void *, cISpatialDataSource::cPosition *out,
                                                                      const char *name, float offset); // 0x267200
    static int32_t __fastcall GetNodeFacing(void *face, void *, const char *name); // 0x267130
    static bool __fastcall HasPostTransform(void *face, void *);                 // 0x259350
    static bool __fastcall GetFootprint(void *face, void *, int32_t listId, int32_t x, int32_t y, FootprintCache *out,
                                        bool noFallback, bool allCells); // 0x25b950
};

// GetFootprint's cells. A cell is a 32-byte byte array: a 16 x 16 bitmap of 2-byte rows (bit c of row r: the 1/16
// square at column c, row r of the tile).

// 0x25cdf0 (__cdecl): the cell's bitmap shrunk to 8 x 8 (`rows`, one byte per row, bit c for column c), each bit
// set when any bit of its 2 x 2 block is.
void __cdecl DownsampleCellBitmap(const uint8_t *cell, uint8_t *rows);

// 0x257fb0 (__cdecl): the rectangles of `cells`' item `index` (a cell, kept only when it is a byte array of exactly 32
// bytes) appended to `out` with the extent widened: the 8 x 8 bitmap's runs of set columns, merged down the rows that
// repeat the same mask, as rectangles on the 1/8 grid inset by 0.01, the tile centred on (dx, dy). False when there is
// no such cell (`out` untouched).
bool __cdecl AddCellRects(nGZSceneGraph::cIDataListItem *cells, int32_t index, int32_t dx, int32_t dy,
                          FootprintCache *out);

} // namespace nTSSG::object_faces
