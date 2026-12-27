#include "sg/cObjectFaces.h"

#include "compgeom/Matrix4.h" // QuaternionToEulerAngles
#include "game/original.h"
#include "game/vtable.h"
#include "ifaces/cILightingManager.h"
#include "sg/FootprintRects.h"
#include "sg/SGLocalString.h"
#include "sg/cDataListItem.h"
#include "sg/cDataListExtension.h"
#include "sg/SGLightingReceivers.h" // cITSSGSystemManagers::GetLightingManager
#include "sg/SGUtilities.h"         // FindNodeByNameConst, RelativeTransform
#include "sg/SgSystemService.h"     // GetCachedStateService
#include "simantics/SimGeometry.h"  // FacingToNotchOffset, RotateByQuaternion
#include "world/WorldTileMath.h"    // AngleToNotch, AngleToFacing, FacingToNotch

#include <cfloat>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace nTSSG::object_faces {

namespace {

using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cITransformNode;
using cPosition = cISpatialDataSource::cPosition;

// The scene graph system's lighting manager (the cached state service; the cell is filled on first use).
ifaces::cILightingManager *LightingManager()
{
    return As<ifaces::cILightingManager>(static_cast<cITSSGSystemManagers *>(GetCachedStateService())->GetLightingManager());
}

// 0x1a77c0 (__cdecl, returns `out`): a rotation quaternion's three Euler angles, through its matrix (ours).
const float *QuaternionAngles(float *out, const float *quaternion)
{
    return nGZCompGeom::QuaternionToEulerAngles(out, quaternion);
}

// The origin GetNodePosition answers without the node: three floats of .data (0x10cc8c4) that nothing in the image
// writes, so always zero.
constexpr cPosition kNoPosition = {0.0f, 0.0f, 0.0f};

// The object's footprint cells (GetFootprint): the data list on the object's tree named "footprint" (skipping
// subtrees with flag 0xf), and its cells, 32-byte arrays named "(cx,cy)" in a list item.
constexpr char kFootprintList[] = "footprint";
constexpr char kCellName[] = "(%d,%d)";

// The cache emptied (its storage kept) and its extent reset to the empty box.
void ClearFootprint(FootprintCache *cache)
{
    if (cache->mBegin != cache->mEnd) cache->mEnd = cache->mBegin;
    cache->mMinX = FLT_MAX;
    cache->mMinY = FLT_MAX;
    cache->mMaxX = -FLT_MAX;
    cache->mMaxY = -FLT_MAX;
}

// A cell's size in bytes (16 rows of 16 bits) and the grid of the shrunk bitmap.
constexpr uint32_t kCellBytes = 32;
constexpr int32_t kCellGrid = 8;
constexpr float kCellStep = 0.125f;  // 0xda74f4: one column or row of the 8 x 8 grid
constexpr float kCellHalf = 0.5f;    // 0xd9c694: the grid's corner, half a tile from its centre
constexpr float kCellInset = 0.01f;  // 0xda74e8: each rectangle kept inside its grid lines

// A byte's four bit pairs, each folded to one bit (bit k set when bit 2k or 2k + 1 is). The original fills this table
// (0x10cc8f0, flag 0x10cc9f0, touched by nothing else) on its first call.
struct PairFolds {
    uint8_t fold[256];
    constexpr PairFolds() : fold()
    {
        for (int v = 0; v != 256; ++v)
            fold[v] = static_cast<uint8_t>(((v & 0x03) ? 1 : 0) | ((v & 0x0c) ? 2 : 0) | ((v & 0x30) ? 4 : 0) |
                                           ((v & 0xc0) ? 8 : 0));
    }
};
constexpr PairFolds kPairFolds;

// The grid line `index` of the 8 x 8 grid as a tile coordinate around `centre`, moved by `inset`.
float CellEdge(int32_t index, float inset, int32_t centre)
{
    return ((static_cast<float>(index) * kCellStep - kCellHalf) + inset) + static_cast<float>(centre);
}

} // namespace

void __cdecl DownsampleCellBitmap(const uint8_t *cell, uint8_t *rows)
{
    const uint8_t *const fold = kPairFolds.fold;
    for (int row = 0; row != kCellGrid; ++row) {
        const uint8_t *const pair = cell + row * 4; // bitmap rows 2 * row and 2 * row + 1, two bytes each
        rows[row] = static_cast<uint8_t>(((fold[pair[3]] | fold[pair[1]]) << 4) | fold[pair[2]] | fold[pair[0]]);
    }
}

bool __cdecl AddCellRects(nGZSceneGraph::cIDataListItem *cells, int32_t index, int32_t dx, int32_t dy,
                          FootprintCache *out)
{
    if (!cells || index < 0 || static_cast<uint32_t>(index) >= cells->GetCount()) return false;
    if (cells->GetItem(index)->GetType() != nGZSceneGraph::cIDataListItem::kByteArray) return false;
    uint32_t size = 0;
    const void *const data = cells->GetItem(index)->GetByteArray(&size);
    if (!data || size != kCellBytes) return false;

    uint8_t rows[kCellGrid];
    DownsampleCellBitmap(static_cast<const uint8_t *>(data), rows);

    // Rows with the same mask make one band; each band's runs of set columns are one rectangle each. Row 8 closes
    // the last band.
    uint8_t mask = 0;
    int32_t bandStart = -1;
    for (int32_t row = 0; row <= kCellGrid; ++row) {
        if (row < kCellGrid) {
            const uint8_t next = rows[row];
            if (next != 0 && bandStart < 0) {
                mask = next;
                bandStart = row;
                continue;
            }
            if (next == mask) continue;
        }
        if (mask != 0) {
            int32_t runStart = -1;
            for (int32_t column = 0; column <= kCellGrid; ++column) {
                if (column < kCellGrid && ((mask >> column) & 1)) {
                    if (runStart < 0) runStart = column;
                } else if (runStart >= 0) {
                    const float x1 = CellEdge(runStart, kCellInset, dx);
                    const float y1 = CellEdge(bandStart, kCellInset, dy);
                    const float x2 = CellEdge(column, -kCellInset, dx);
                    const float y2 = CellEdge(row, -kCellInset, dy);
                    if (out->mMinX > x1) out->mMinX = x1;
                    if (out->mMinY > y1) out->mMinY = y1;
                    if (x2 > out->mMaxX) out->mMaxX = x2;
                    if (y2 > out->mMaxY) out->mMaxY = y2;
                    AppendFootprintRect(out, x1, y1, x2, y2);
                    runStart = -1;
                }
            }
        }
        if (row == kCellGrid) break;
        mask = rows[row];
        bandStart = mask ? row : -1;
    }
    return true;
}

namespace {

// One rectangle (x1, y1, x2, y2) appended.
void PushRect(FootprintCache *cache, const float (&rect)[4])
{
    AppendFootprintRect(cache, rect[0], rect[1], rect[2], rect[3]);
}

} // namespace

// ---- cIIlluminationDataSource ----

float __fastcall cObjectFaceAdapters::GetLuminance(void *, void *, uint32_t key)
{
    return LightingManager()->Luminance(key);
}

float __fastcall cObjectFaceAdapters::GetSampleLuminance(void *, void *, int16_t index)
{
    return LightingManager()->SampleLuminance(index);
}

// ---- cISpatialDataSource ----

bool __fastcall cObjectFaceAdapters::GetFacing(void *face, void *, int32_t *out)
{
    const nGZSceneGraph::cRigidTransform world =
        static_cast<cObjectMembers *>(ObjectOf(face, kSpatialFace))->Face()->GetWorldTransform();
    float rotation[4];
    for (int i = 0; i != 4; ++i) rotation[i] = world.Rotation()[i];
    float angles[3];
    const float *const z = QuaternionAngles(angles, rotation) + 2;
    *out = simgeom::FacingToNotchOffset(static_cast<uint16_t>(worldmath::AngleToNotch(*z)));
    return true;
}

cPosition *__fastcall cObjectFaceAdapters::GetNodePosition(void *face, void *, cPosition *out, const char *name,
                                                           float offset)
{
    cIObject *const object = static_cast<cObjectMembers *>(ObjectOf(face, kSpatialFace))->Face();
    cITransformNode *const node = object->FindNamedNode(name);
    if (node) node->AddRef();
    if (!node) {
        *out = kNoPosition;
        return out;
    }
    float relative[7];
    nGZSceneGraph::RelativeTransform(relative, node, object);
    cPosition position = {relative[0], relative[1], relative[2]};
    if (offset != 0.0f) {
        float back[3] = {0.0f, -offset, 0.0f};
        simgeom::RotateByQuaternion(back, relative + 3);
        position.x += back[0];
        position.y += back[1];
        position.z += back[2];
    }
    *out = position;
    node->Release();
    return out;
}

int32_t __fastcall cObjectFaceAdapters::GetNodeFacing(void *face, void *, const char *name)
{
    cIObject *const object = static_cast<cObjectMembers *>(ObjectOf(face, kSpatialFace))->Face();
    cITransformNode *const node = object->FindNamedNode(name);
    if (node) node->AddRef();
    int32_t facing;
    if (node) {
        float relative[7];
        nGZSceneGraph::RelativeTransform(relative, node, object);
        float angles[3];
        const float *const z = QuaternionAngles(angles, relative + 3) + 2;
        facing = worldmath::FacingToNotch(static_cast<uint16_t>(worldmath::AngleToFacing(*z)));
    } else {
        facing = simgeom::FacingToNotchOffset(0);
    }
    if (node) node->Release();
    return facing;
}

bool __fastcall cObjectFaceAdapters::HasPostTransform(void *face, void *)
{
    return nGZSceneGraph::FindNodeByNameConst(
               "post_trans", static_cast<cObjectMembers *>(ObjectOf(face, kSpatialFace))->Face(), -1) != nullptr;
}

bool __fastcall cObjectFaceAdapters::GetFootprint(void *face, void *, int32_t listId, int32_t x, int32_t y,
                                                  FootprintCache *out, bool noFallback, bool allCells)
{
    using nGZSceneGraph::cIDataListItem;
    void *const objectBase = ObjectOf(face, kSpatialFace);
    cIObject *const object = static_cast<cObjectMembers *>(objectBase)->Face();
    nGZSceneGraph::cIDataListExtension *const list = nGZSceneGraph::FindDataListInTree(object, kFootprintList, 0xf);
    if (list) list->AddRef();
    ClearFootprint(out);

    if (list) {
        cIDataListItem *cells = nullptr;
        if (listId != 0) {
            bool found;
            {
                SGLocalString name;
                name.value.Sprintf("%d", listId);
                found = list->GetList(name.Text(), &cells);
            }
            if (!found) {
                if (cells) cells->Release();
                list->Release();
                return false;
            }
        }
        if (!cells) {
            // No list asked for, or it came back empty: the list item with the smallest name (the first such).
            const int32_t count = static_cast<int32_t>(list->GetCount());
            for (int32_t i = 0; i < count; ++i) {
                if (list->GetItemType(i) != cIDataListItem::kList) continue;
                if (cells) {
                    const char *const held = cells->GetName();
                    const char *const other = list->GetItemName(i);
                    if (!held || !other || std::strcmp(held, other) <= 0) continue;
                    cIDataListItem *const old = cells;
                    cells = nullptr;
                    old->Release();
                }
                list->GetItem(static_cast<uint32_t>(i), &cells);
            }
        }
        if (cells) {
            ClearFootprint(out);
            if (allCells) {
                for (uint32_t i = 0; i < cells->GetCount(); ++i) {
                    cIDataListItem *const cell = cells->GetItem(static_cast<int32_t>(i));
                    if (!cell || cell->GetType() != cIDataListItem::kByteArray) continue;
                    const char *const name = cell->GetName();
                    int cx = 0;
                    int cy = 0;
                    if (name && std::sscanf(name, kCellName, &cx, &cy) == 2)
                        AddCellRects(cells, static_cast<int32_t>(i), cx - x, cy - y, out);
                }
            } else {
                SGLocalString name;
                name.value.Sprintf(kCellName, x, y);
                AddCellRects(cells, cells->FindByName(name.Text()), 0, 0, out);
            }
            cells->Release();
            list->Release();
            return true;
        }
    }

    if (noFallback) {
        if (list) list->Release();
        return false;
    }
    // No footprint cells: one rectangle, the object's shape bounds relative to the tile.
    float box[6] = {FLT_MAX, FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX, -FLT_MAX};
    nGZSceneGraph::GrowByShapeBounds(box, -1, object, object);
    if (box[0] > box[3] || box[1] > box[4] || box[2] > box[5]) {
        ClearFootprint(out);
    } else {
        const float fx = static_cast<float>(x);
        const float fy = static_cast<float>(y);
        float rect[4] = {box[0] - fx, box[1] - fy, box[3] - fx, box[4] - fy};
        ClearFootprint(out);
        if (!allCells) {
            rect[0] = rect[0] > -0.5f ? rect[0] : -0.5f;
            rect[1] = rect[1] > -0.5f ? rect[1] : -0.5f;
            rect[2] = rect[2] < 0.5f ? rect[2] : 0.5f;
            rect[3] = rect[3] < 0.5f ? rect[3] : 0.5f;
        }
        if (FLT_MAX > rect[0]) out->mMinX = rect[0];
        if (FLT_MAX > rect[1]) out->mMinY = rect[1];
        if (rect[2] > -FLT_MAX) out->mMaxX = rect[2];
        if (rect[3] > -FLT_MAX) out->mMaxY = rect[3];
        PushRect(out, rect);
    }
    if (list) list->Release();
    return true;
}

} // namespace nTSSG::object_faces
