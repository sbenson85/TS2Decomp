// nTSSG::cPoolWaterGeometryNode (lane 261127x): the pool water's surface node, its height writers and the makers of the
// pool's three meshes. Layout and faces: src/sg/cPoolWaterGeometryNode.h; the pool water: src/sg/cTSCommonPoolWater.cpp
// and docs/subsystems/scenegraph/pool-water.md. The arithmetic keeps the original's SSE order and its double steps
// (each "float(double(...) * ...)" is a widen, multiply and round back in the original).
#include "sg/cPoolWaterGeometryNode.h"

#include "game/game.h"
#include "gz/cDeviceDX.h"
#include "gz/cDeviceStateDX.h"
#include "gz/cIGZCOM.h"
#include "gz/cVertexArrayDX.h"
#include "gz/cVertexFormat.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/cRZString.h"
#include "sg/cBoundingVolumeBuilder.h"
#include "sg/cGeometryBuilder.h"
#include "sg/cIGeometryRender.h"
#include "sg/cIndexedMeshBuilder.h"

#include <cmath>
#include <cstring>
#include <new>

namespace nTSSG {

using nGZGraphic4::cIDynamicVertexArray;
using nGZGraphic4::cIVertexArray;
using nGZGraphic4::cIVertexDeclarationDX;
using nGZGraphic4::cIVertexFormat;
using nGZSceneGraph::cGeometryNode;
using nGZSceneGraph::cGeometryRenderContext;
using nGZSceneGraph::cIBoundingVolumeBuilder;
using nGZSceneGraph::cIGeometryBuilder;
using nGZSceneGraph::cIGeometryNode;
using nGZSceneGraph::cIIndexedMeshBuilder;

static_assert(sizeof(cPoolWaterGeometryNode) == cPoolWaterGeometryNode::kSize, "cPoolWaterGeometryNode size");
static_assert(offsetof(cPoolWaterGeometryNode, mField) == 0x12c, "field");
static_assert(offsetof(cPoolWaterGeometryNode, mKind) == 0x130, "kind");

namespace {

constexpr uint32_t kGeometryNodeClass = 0x7ba3838c;
constexpr uint32_t kIndexedMeshBuilderClass = 0x9bffc10d;
constexpr uint32_t kPositionUsage = 0x5b830781; // the vertex format's position (three floats)
constexpr uint32_t kNormalUsage = 0x3b83078b;   // and its normal (three floats)
constexpr uint8_t kAllIndices = 7;              // AddIndex/AddIndices: the position, normal and texture indices
constexpr uint8_t kStripIndices = 5;            // the position and texture indices

// The up normal every surface vertex starts with (the original's .data 0x1087598, read only by these makers).
const float kUp[3] = {0.0f, 0.0f, 1.0f};

template <class T> void Create(uint32_t classId, T **out)
{
    GZCOM()->GetClassObject(classId, T::kIid, reinterpret_cast<void **>(out));
}

// The writers' edge clamp: below 0 is 0, above `high` is `high` (compared in the original's order).
float Clamp(float value, float high) { return 0.0f > value ? 0.0f : (high < value ? high : value); }

// The field's sample at (x, y), each clamped into the field (its size read again for every sample).
float Sample(const cHeightField *field, int32_t x, int32_t y)
{
    const int32_t width = field->mWidth;
    const int32_t ix = static_cast<int32_t>(Clamp(static_cast<float>(x), static_cast<float>(width - 1)));
    const int32_t iy = static_cast<int32_t>(Clamp(static_cast<float>(y), static_cast<float>(field->mHeight - 1)));
    return field->mHeights.data()[iy * width + ix];
}

float *At(uint8_t *p) { return reinterpret_cast<float *>(p); }
const float *At(const uint8_t *p) { return reinterpret_cast<const float *>(p); }

// A vertex's position copied from `src` with its height raised by `height`.
void RaisePosition(const uint8_t *src, uint8_t *dst, float height)
{
    std::memcpy(dst, src, 2 * sizeof(float));
    At(dst)[2] = At(src)[2] + height;
}

void SetNormal(uint8_t *dst, float x, float y)
{
    At(dst)[0] = x;
    At(dst)[1] = y;
    At(dst)[2] = 1.0f;
}

// The construction both surface makers share: a node of `kind` over `field` with an indexed mesh builder as its part.
cIIndexedMeshBuilder *NewSurface(cHeightField *field, int32_t kind, cPoolWaterGeometryNode **node)
{
    *node = new cPoolWaterGeometryNode(field, kind);
    cIIndexedMeshBuilder *mesh = nullptr;
    Create(kIndexedMeshBuilderClass, &mesh);
    // ORIGINAL-BUG: neither the node (the original's new can answer null) nor the mesh is checked.
    (*node)->AddPart(mesh); // the mesh by its cIGeometryBuilder face (null stays null)
    mesh->Reset(false);
    return mesh;
}

// The end both share: the mesh finished, the node out (counted), the maker's mesh reference dropped.
void FinishSurface(cIIndexedMeshBuilder *mesh, cPoolWaterGeometryNode *node, cIGZUnknown **out)
{
    mesh->Finish();
    cIGeometryNode *const face = node;
    *out = face;
    face->AddRef();
    if (mesh) mesh->Release();
}

} // namespace

// ---- construction ----
// User-provided (not defaulted): MSVC gives the virtual base its vtordisp only then.
cPoolWaterGeometryNode::cPoolWaterGeometryNode(cHeightField *field, int32_t kind) : mField(field), mKind(kind)
{
    if (mField) mField->AddRef();
}

cPoolWaterGeometryNode::~cPoolWaterGeometryNode()
{
    if (mField) mField->Release();
}

// ---- the makers ----
void __cdecl cPoolWaterGeometryNode::MakeGrid(int32_t width, int32_t height, float cell, cHeightField *field,
                                              cIGZUnknown **out)
{
    cPoolWaterGeometryNode *node;
    cIIndexedMeshBuilder *const mesh = NewSurface(field, kGrid, &node);
    for (int32_t row = 0; row <= height; ++row) {
        const float y = static_cast<float>(row) * cell;
        if (width < 0) continue;
        const float v = 1.0f - static_cast<float>(row) / static_cast<float>(height);
        for (int32_t column = 0; column <= width; ++column) {
            const float position[3] = {static_cast<float>(column) * cell, y, 0.0f};
            const float coord[2] = {static_cast<float>(column) / static_cast<float>(width), v};
            mesh->AddPosition(position);
            mesh->AddNormal(kUp);
            mesh->AddTexCoord(coord, 0);
        }
    }
    mesh->SetGroupName("subset0");
    // Two triangles per cell; `row` the vertex after the cell's first (rows are width + 1 vertices long).
    int32_t rowBase = 1;
    for (int32_t r = 0; r < height; ++r) {
        for (int32_t k = rowBase; k < rowBase + width; ++k) {
            mesh->MarkUnknown();
            mesh->AddIndex(kAllIndices, uint32_t(k - 1));
            mesh->AddIndex(kAllIndices, uint32_t(k));
            mesh->AddIndex(kAllIndices, uint32_t(width + k));
            mesh->CommitGroup();
            mesh->MarkUnknown();
            mesh->AddIndex(kAllIndices, uint32_t(width + k));
            mesh->AddIndex(kAllIndices, uint32_t(k));
            mesh->AddIndex(kAllIndices, uint32_t(width + 1 + k));
            mesh->CommitGroup();
        }
        rowBase += width + 1;
    }
    FinishSurface(mesh, node, out);
}

void __cdecl cPoolWaterGeometryNode::MakeLattice(int32_t width, int32_t height, float cell, cHeightField *field,
                                                 cIGZUnknown **out)
{
    cPoolWaterGeometryNode *node;
    cIIndexedMeshBuilder *const mesh = NewSurface(field, kLattice, &node);
    const float half = static_cast<float>(static_cast<double>(cell) * 0.5);
    const float columns = static_cast<float>(width);
    const float du = static_cast<float>(0.5 / static_cast<double>(columns));
    const float rows = static_cast<float>(height);
    const float dv = static_cast<float>(0.5 / static_cast<double>(rows));
    for (int32_t row = 0; row <= height; ++row) {
        const float y = static_cast<float>(row) * cell;
        if (width < 0) continue;
        const float v = 1.0f - static_cast<float>(row) / rows;
        for (int32_t column = 0; column <= width; ++column) {
            float position[3] = {static_cast<float>(column) * cell, y, 0.0f};
            float coord[2] = {static_cast<float>(column) / columns, v};
            mesh->AddPosition(position);
            mesh->AddNormal(kUp);
            mesh->AddTexCoord(coord, 0);
            if (row == height || column == width) continue;
            // the cell's centre, half a cell on in x and y
            position[0] += half;
            position[1] += half;
            coord[0] += du;
            coord[1] -= dv;
            mesh->AddPosition(position);
            mesh->AddNormal(kUp);
            mesh->AddTexCoord(coord, 0);
        }
    }
    mesh->SetGroupName("subset0");
    // Rows of 2 * width + 1 vertices (corner, centre, ..., corner): four triangles around each centre, as offsets from
    // the cell's corner. The last row has no centres below it, so its cells index the next row directly.
    const int32_t span = 2 * width + 1;
    const uint32_t fans[4][3] = {
        {uint32_t(span), 0, 1},
        {1, 0, 2},
        {2, uint32_t(span + 2), 1},
        {1, uint32_t(span + 2), uint32_t(span)},
    };
    const int32_t inner = height - 1;
    int32_t base = 0;
    for (int32_t r = 0; r < inner; ++r) {
        int32_t corner = base;
        for (int32_t c = 0; c < width; ++c) {
            for (const uint32_t *fan : fans) {
                mesh->MarkUnknown();
                mesh->AddIndices(kAllIndices, 3, fan, corner);
                mesh->CommitGroup();
            }
            corner += 2;
        }
        base += span;
    }
    const int32_t last = inner * span;
    int32_t next = last + span;
    int32_t k = last + 1;
    for (int32_t c = 0; c < width; ++c) {
        const uint32_t triangles[4][3] = {
            {uint32_t(next), uint32_t(k - 1), uint32_t(k)},
            {uint32_t(k), uint32_t(k - 1), uint32_t(k + 1)},
            {uint32_t(k + 1), uint32_t(next + 1), uint32_t(k)},
            {uint32_t(k), uint32_t(next + 1), uint32_t(next)},
        };
        for (const uint32_t *triangle : triangles) {
            mesh->MarkUnknown();
            for (int32_t i = 0; i < 3; ++i) mesh->AddIndex(kAllIndices, triangle[i]);
            mesh->CommitGroup();
        }
        k += 2;
        ++next;
    }
    FinishSurface(mesh, node, out);
}

void __cdecl MakePoolWaterLayers(int32_t width, int32_t height, float cell, int32_t morphs, cIGZUnknown **out)
{
    cIGeometryNode *node = nullptr;
    Create(kGeometryNodeClass, &node);
    cIIndexedMeshBuilder *mesh = nullptr;
    Create(kIndexedMeshBuilderClass, &mesh);
    cIBoundingVolumeBuilder *bounds = nullptr;
    Create(nGZSceneGraph::cBoundingVolumeBuilder::kClassId, &bounds);
    // ORIGINAL-BUG: none of the three is checked before it is used.
    bounds->SetNamedOnly(true);
    bounds->AddName("layer_0");
    node->AddPart(mesh);
    node->AddPart(bounds);

    const float step = 3.0f / static_cast<float>(morphs + 1);
    const float x = static_cast<float>(width) * cell;
    const float y = static_cast<float>(height) * cell;
    float positions[4][3] = {{0.0f, 0.0f, 0.0f}, {x, 0.0f, 0.0f}, {0.0f, y, 0.0f}, {x, y, 0.0f}};
    static const float kCoords[8] = {0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f};
    static const uint32_t kStrip[4] = {0, 1, 3, 2};
    mesh->Reset(false);
    // one copy of the quad per layer, each `step` below the last
    for (int32_t i = 0; i < morphs; ++i) {
        mesh->AddPositions(4, &positions[0][0]);
        mesh->AddTexCoords(4, kCoords, 0);
        for (float *corner : positions) corner[2] -= step;
    }
    for (int32_t i = 0; i < morphs; ++i) {
        {
            cRZString name;
            name.Sprintf("layer_%d", i);
            mesh->SetGroupName(name.ToChar());
        }
        mesh->MarkUnknown();
        mesh->AddIndices(kStripIndices, 4, kStrip, i * 4);
        mesh->CommitGroup();
    }
    mesh->Finish();
    *out = node;
    node->AddRef();
    if (bounds) bounds->Release();
    if (mesh) mesh->Release();
    if (node) node->Release();
}

// ---- cIGeometryRender ----
uint32_t cPoolWaterGeometryNode::Render(uint32_t index, cGeometryRenderContext *context, uint8_t hardware, uint32_t)
{
    const nGZSceneGraph::cGeometryNodeElement &element = mElements.data()[index];
    uint32_t base;
    cIDynamicVertexArray *vertices;
    if (hardware) {
        context->mState->ApplyStateBlock(element.mRefs[5].mPtr);
        base = element.mStateBlockBaseVertex;
        vertices = context->mVertices;
    } else {
        context->mState->SetVertexDeclaration(element.mRefs[1].mPtr);
        context->mState->SetIndices(mIndexArray.mPtr);
        base = element.mBaseVertex;
        vertices = context->mVerticesB;
    }
    auto *const declaration = static_cast<cIVertexDeclarationDX *>(hardware ? element.mRefs[3].mPtr : element.mRefs[1].mPtr);
    cIVertexFormat *const format = declaration->GetFormat();
    const uint32_t stride = format->GetStreamSize(0);
    auto *const array = static_cast<cIVertexArray *>(mVertexArray.mPtr);
    const uint32_t count = array->GetSize() / stride;
    if (vertices->GetCapacity() < count * stride) return 0;
    const uint32_t first = vertices->Reserve(stride, count);
    const uint8_t *const src = static_cast<const uint8_t *>(array->Lock(0, 0, 0));
    uint8_t *const dst = static_cast<uint8_t *>(vertices->Lock(1, 0, 0));
    std::memcpy(dst, src, array->GetSize());
    if (mKind == kGrid) {
        WriteGridHeights(src, dst, stride, count, format);
    } else if (mKind == kLattice) {
        WriteLatticeHeights(src, dst, stride, count, format);
    }
    array->Unlock();
    vertices->Unlock();
    context->mState->SetStreamSource(0, vertices, stride, 0);
    context->mDevice->DrawIndexedPrimitive(element.mPrimitiveType, element.mPrimitiveCount, static_cast<int32_t>(first), 0,
                                           element.mVertexCount, element.mFirstIndex);
    return base;
}

// ---- the height writers ----
void cPoolWaterGeometryNode::WriteGridHeights(const uint8_t *src, uint8_t *dst, uint32_t stride, uint32_t count,
                                              cIVertexFormat *format)
{
    const uint32_t positionOffset = format->GetOffsetAny(kPositionUsage, 0);
    const uint8_t *sp = src + positionOffset;
    uint8_t *dp = dst + positionOffset;
    uint8_t *np = dst + format->GetOffsetAny(kNormalUsage, 0);
    const int32_t width = mField->mWidth;
    const int32_t height = mField->mHeight;
    if (count != static_cast<uint32_t>(width * height)) return;
    const float scale = static_cast<float>(static_cast<double>(mField->mInverseCell) * 0.5);
    int32_t index = 0;
    for (int32_t y = 0; y < height; ++y) {
        for (int32_t x = 0; x < width; ++x) {
            RaisePosition(sp, dp, mField->mHeights.data()[index]);
            sp += stride;
            dp += stride;
            const cHeightField *const field = mField;
            const float nx = (Sample(field, x - 1, y) - Sample(field, x + 1, y)) * scale;
            const float ny = (Sample(field, x, y - 1) - Sample(field, x, y + 1)) * scale;
            SetNormal(np, nx, ny);
            np += stride;
            ++index;
        }
    }
}

void cPoolWaterGeometryNode::WriteLatticeHeights(const uint8_t *src, uint8_t *dst, uint32_t stride, uint32_t count,
                                                 cIVertexFormat *format)
{
    const uint32_t positionOffset = format->GetOffsetAny(kPositionUsage, 0);
    const uint8_t *sp = src + positionOffset;
    uint8_t *dp = dst + positionOffset;
    uint8_t *np = dst + format->GetOffsetAny(kNormalUsage, 0);
    const int32_t width = mField->mWidth;
    const int32_t height = mField->mHeight;
    if (count != static_cast<uint32_t>((2 * height - 1) * width - height + 1)) return;
    const float root2 = static_cast<float>(std::sqrt(2.0));
    const float scale = static_cast<float>(static_cast<double>(mField->mInverseCell) * 0.5) * root2;
    int32_t index = 0;
    for (int32_t y = 0; y < height; ++y) {
        for (int32_t x = 0; x < width; ++x) {
            const cHeightField *const field = mField;
            const float a = Sample(field, x - 1, y - 1);
            const float b = Sample(field, x, y - 1);
            const float c = Sample(field, x + 1, y - 1);
            const float d = Sample(field, x - 1, y);
            const float centre = field->mHeights.data()[index];
            const float e = Sample(field, x + 1, y);
            const float f = Sample(field, x - 1, y + 1);
            const float g = Sample(field, x, y + 1);
            const float h = Sample(field, x + 1, y + 1);
            // the corner: the sample's height, the normal from the eight around it (rotated back by 45 degrees)
            RaisePosition(sp, dp, centre);
            const float u = static_cast<float>(static_cast<double>((((((b + a) + d) - h) - g) - e) * scale) * 0.25);
            const float v = static_cast<float>(static_cast<double>((((((c + b) + e) - f) - g) - d) * scale) * 0.25);
            SetNormal(np, (u - v) * root2, (v + u) * root2);
            sp += stride;
            dp += stride;
            np += stride;
            if (y != height - 1 && x != width - 1) {
                // the cell's centre: the mean of its four corners, the normal from its diagonals
                std::memcpy(dp, sp, 2 * sizeof(float));
                At(dp)[2] = static_cast<float>(static_cast<double>(((e + centre) + g) + h) * 0.25 +
                                               static_cast<double>(At(sp)[2]));
                const float p = (centre - h) * scale;
                const float q = (e - g) * scale;
                SetNormal(np, (p - q) * root2, (q + p) * root2);
                sp += stride;
                dp += stride;
                np += stride;
            }
            ++index;
        }
    }
}

// ---- the hook adapters ----
cPoolWaterGeometryNode *__fastcall cPoolWaterGeometryNodeAdapters::DeletingDestruct(Self *self, void *, uint32_t flags)
{
    self->cPoolWaterGeometryNode::~cPoolWaterGeometryNode();
    if (flags & 1) ::operator delete(self, cPoolWaterGeometryNode::kSize);
    return self;
}
uint32_t __fastcall cPoolWaterGeometryNodeAdapters::Render(void *face, void *, uint32_t index,
                                                           cGeometryRenderContext *context, uint32_t hardware,
                                                           uint32_t flag)
{
    return FromFace(face, kRenderOffset)->cPoolWaterGeometryNode::Render(index, context, uint8_t(hardware), flag);
}
void __fastcall cPoolWaterGeometryNodeAdapters::WriteGridHeights(Self *self, void *, const uint8_t *src, uint8_t *dst,
                                                                 uint32_t stride, uint32_t count, cIVertexFormat *format)
{
    self->WriteGridHeights(src, dst, stride, count, format);
}
void __fastcall cPoolWaterGeometryNodeAdapters::WriteLatticeHeights(Self *self, void *, const uint8_t *src, uint8_t *dst,
                                                                    uint32_t stride, uint32_t count,
                                                                    cIVertexFormat *format)
{
    self->WriteLatticeHeights(src, dst, stride, count, format);
}

} // namespace nTSSG
