// cTSCommonPoolWater and cHeightField (lane 261127t). See the header and docs/subsystems/scenegraph/pool-water.md.
#include "sg/cTSCommonPoolWater.h"

#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "misc/UtilitiesC.h"          // MessageIdSet
#include "rz/MiscHelpersB.h"          // MessageIdSet
#include "rz/RZCOMDllDirectorShape.h" // rz::cRZStringMember
#include "rz/StaticGetters.h"         // GZCOM
#include "sg/SGNodeInterfaces.h"      // cRigidTransform
#include "sg/SGUtilities.h"           // MakePoolWaterRectMesh
#include "sg/cGeometryNode.h"
#include "sg/cPoolWaterGeometryNode.h" // the surface and layers makers
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"

#include <algorithm>
#include <cstring>
#include <initializer_list>
#include <new>

using nGZSceneGraph::cIGeometryNode;
using nGZSceneGraph::cIShape;
using nGZSceneGraph::cIShapeRefNode;

namespace {

constexpr uint32_t kShapeRefNodeClass = 0x65245517;
constexpr uint32_t kShapeClass = 0xfc6eb1f7;
constexpr uint32_t kMessageStandardIid = 0x65297976;
constexpr uint32_t kUnknownIid = 1;
constexpr float kStep = 1.0f / 30.0f; // 0x3d088889

// The x87-free rounding the original uses: add 1.5 * 2^23 and take the low mantissa bits (round to nearest even).
int32_t RoundByMagic(float value)
{
    const float biased = value + 12582912.0f;
    uint32_t bits;
    std::memcpy(&bits, &biased, sizeof bits);
    return static_cast<int32_t>(bits - 0x4b400000u);
}

cIGZUnknown **UnknownSlot(cRZAutoRefCount<cIGZUnknown> &slot) { return reinterpret_cast<cIGZUnknown **>(slot.AsPPVoid()); }

void FillZero(std::vector<float> &heights) { std::fill(heights.begin(), heights.end(), 0.0f); }

} // namespace

// ---- cHeightField ----

void cHeightField::Resize(int32_t width, int32_t height)
{
    mWidth = width;
    mHeight = height;
    mHeights.resize(static_cast<size_t>(width * height), 0.0f);
}

// ---- cTSCommonPoolWater: lifetime ----

cTSCommonPoolWater::cTSCommonPoolWater() { mMessageIds.insert(kSplashMessage); }

cTSCommonPoolWater::~cTSCommonPoolWater() noexcept = default; // mPrev, mCur, mNode released, then the set

cTSCommonPoolWater *__cdecl cTSCommonPoolWater::Create() { return new cTSCommonPoolWater; }

cTSCommonPoolWater *__fastcall cTSCommonPoolWaterAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSCommonPoolWater;
}

// ---- cIGZUnknown ----

bool cTSCommonPoolWater::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid == kUnknownIid || riid == cITSCommonPoolWater::kIid) {
        *out = static_cast<cITSCommonPoolWater *>(this);
    } else if (riid == kMessageTargetIid) {
        *out = static_cast<cIGZMessageTarget2 *>(this);
    } else {
        return false;
    }
    AddRef();
    return true;
}

uint32_t cTSCommonPoolWater::AddRef() { return ++mRefCount; }

uint32_t cTSCommonPoolWater::Release()
{
    if (--mRefCount == 0) {
        delete this;
        return 0;
    }
    return mRefCount;
}

// ---- cITSCommonPoolWater ----

// 0xcbd7d0: once: the two height fields made, and the message ids subscribed for the +4 face.
bool cTSCommonPoolWater::Init()
{
    if (mInitialised) return false;
    mInitialised = true;
    mCur.Assign(new cHeightField);
    mPrev.Assign(new cHeightField);
    cIGZMessageTarget2 *const target = this;
    mMessageIds.AddNotifications(target, nullptr);
    return true;
}

// 0xcbdcd0: once: with a node, the node and both fields released (each slot nulled first); the ids unsubscribed.
bool cTSCommonPoolWater::Shutdown()
{
    if (!mInitialised) return false;
    mInitialised = false;
    if (mNode) {
        mNode.Assign(nullptr);
        mCur.Assign(nullptr);
        mPrev.Assign(nullptr);
    }
    cIGZMessageTarget2 *const target = this;
    mMessageIds.RemoveNotifications(target, nullptr);
    return true;
}

void cTSCommonPoolWater::SetSize(int32_t cols, int32_t rows)
{
    if (mCols != cols || mRows != rows) {
        mCols = cols;
        mRows = rows;
    }
}

void cTSCommonPoolWater::SetParams(const float *params) { std::memcpy(mParams, params, sizeof mParams); }

// 0xcbbc60: the vertex grid sized, the node made (or emptied), two shapes made and the mode's geometry put on them.
void cTSCommonPoolWater::Build()
{
    const int32_t width = mCols * mCellsPerUnit;
    const int32_t height = mRows * mCellsPerUnit;
    mVertexCols = width + 1;
    mVertexRows = height + 1;
    mCell = static_cast<float>(1.0 / static_cast<double>(mCellsPerUnit));

    if (!mNode) {
        GZCOM()
            ->GetClassObject(kShapeRefNodeClass, cIShapeRefNode::kIid, mNode.AsPPVoid());
    } else {
        while (static_cast<int32_t>(mNode->ShapeCount()) > 0) {
            cIShapeRefNode *const node = mNode.Get();
            node->RemoveShape(*node->GetShapes().mFirst);
        }
    }

    cRZAutoRefCount<cIShape> surfaceShape;
    GZCOM()
        ->GetClassObject(kShapeClass, cIShape::kIid, surfaceShape.AsPPVoid());
    cRZAutoRefCount<cIShape> layerShape;
    GZCOM()
        ->GetClassObject(kShapeClass, cIShape::kIid, layerShape.AsPPVoid());

    cRZAutoRefCount<cIGZUnknown> surface;
    cRZAutoRefCount<cIGZUnknown> layers;
    uint32_t morphs = 0;
    switch (static_cast<uint32_t>(mMode)) {
    case 0: {
        { // the mesh's own reference goes before the quad is made
            cRZAutoRefCount<cIGeometryNode> mesh;
            nGZSceneGraph::MakePoolWaterRectMesh(reinterpret_cast<cIGeometryNode **>(mesh.AsPPVoid()), width, height, 0, 1,
                                                 0, 1, 1);
            surface.Assign(mesh.Get());
        }
        morphs = 1;
        nTSSG::MakePoolWaterLayers(width, height, mCell, static_cast<int32_t>(morphs), UnknownSlot(layers));
        break;
    }
    case 1:
        nTSSG::cPoolWaterGeometryNode::MakeGrid(width, height, mCell, mCur.Get(), UnknownSlot(surface));
        morphs = 4;
        nTSSG::MakePoolWaterLayers(width, height, mCell, static_cast<int32_t>(morphs), UnknownSlot(layers));
        break;
    case 2:
    case 4:
    case 5:
    case 6:
    case 7: // the jump table's entries 4-7 are case 2's
        nTSSG::cPoolWaterGeometryNode::MakeGrid(width, height, mCell, mCur.Get(), UnknownSlot(surface));
        break;
    case 3:
        nTSSG::cPoolWaterGeometryNode::MakeLattice(width, height, mCell, mCur.Get(), UnknownSlot(surface));
        break;
    default: // above 7 (unsigned): no geometry
        break;
    }
    if (surface) surfaceShape->AddPart(surface.Get(), 0);
    if (layers) layerShape->AddPart(layers.Get(), 0);

    rz::cRZStringMember material;
    material.value.Sprintf("poolWater-%d", mMode);
    surfaceShape->BindMaterial(material.value.ToChar(), "subset0");
    rz::cRZStringMember subset;
    if (morphs != 0) {
        for (int32_t i = 0; i < static_cast<int32_t>(morphs); ++i) {
            material.value.Sprintf("poolWaterLayer-%d", i);
            subset.value.Sprintf("layer_%d", i);
            layerShape->BindMaterial(material.value.ToChar(), subset.value.ToChar());
        }
        mNode->AddShape(surfaceShape.Get());
        mNode->AddShape(layerShape.Get());
    } else {
        mNode->AddShape(surfaceShape.Get());
    }
    if (mMode != 0) ResetFields();
}

void cTSCommonPoolWater::Update(float dt)
{
    if (mEnabled && mMoving) Advance(dt);
}

// 0xcbba80: strength spread over `radius` growing boxes around (x, y), each clamped to the interior; the walk stops when
// the box leaves the interior. Moving is set even when nothing was added (radius 0 or a box outside).
void cTSCommonPoolWater::Disturb(int32_t x, int32_t y, float strength, int32_t radius)
{
    if (mCur->mHeights.empty()) return;
    const float amount = strength * mParams[kSplashScale] / static_cast<float>(radius);
    const int32_t maxX = mCur->mWidth - 2;
    const int32_t maxY = mCur->mHeight - 2;
    int32_t left = x, right = x, top = y, bottom = y;
    for (int32_t ring = 0; ring < radius; ++ring) {
        if (right < 1 || left > maxX || bottom < 1 || top > maxY) break;
        left = left <= 1 ? 1 : left;
        top = top <= 1 ? 1 : top;
        right = right < maxX ? right : maxX;
        bottom = bottom < maxY ? bottom : maxY;
        for (int32_t row = top; row <= bottom; ++row) {
            for (int32_t col = left; col <= right; ++col) {
                float &cell = mCur->mHeights[static_cast<size_t>(mCur->mWidth * row + col)];
                cell = amount + cell;
            }
        }
        --left;
        ++right;
        --top;
        ++bottom;
    }
    mMoving = true;
}

// ---- cIGZMessageTarget2 ----

// 0xcbd560: a splash (message 0x4c8edbe5: x, y in hundredths unsigned; strength, radius in hundredths signed) inside the
// water's extent becomes Disturb at the nearest cell, the radius rounded up. Always false.
bool cTSCommonPoolWater::DoMessage(void *message)
{
    if (!message) return false;
    cIGZMessage2 *const msg = static_cast<cIGZMessage2 *>(message);
    cRZAutoRefCount<cIGZMessage2Standard> data;
    msg->QueryInterface(kMessageStandardIid, data.AsPPVoid()); // the result is not checked
    if (msg->GetType() == kSplashMessage) {
        // Narrowing (tests): a message of this type without the standard face crashes the original (a null call).
        const float x = static_cast<float>(static_cast<double>(data->GetData1()) / 100.0);
        const float y = static_cast<float>(static_cast<double>(data->GetData2()) / 100.0);
        const float strength = static_cast<float>(static_cast<double>(static_cast<int32_t>(data->GetData3())) / 100.0);
        const float radius = static_cast<float>(static_cast<double>(static_cast<int32_t>(data->GetData4())) / 100.0);
        if (mNode) {
            const nGZSceneGraph::cRigidTransform local = mNode->GetLocalTransform();
            const float dx = x - local.mValues[0];
            const float dy = y - local.mValues[1];
            if (static_cast<float>(mCols) > dx && static_cast<float>(mRows) > dy) {
                // ceil(radius) as round(radius + 0.5), one less when that one less is radius itself
                int32_t rings = RoundByMagic(radius + 0.5f);
                if (static_cast<float>(rings - 1) == radius) rings = rings - 1;
                const float cells = static_cast<float>(mCellsPerUnit);
                Disturb(RoundByMagic(cells * dx), RoundByMagic(cells * dy), strength, rings);
            }
        }
    }
    return false;
}

// ---- helpers ----

// 0xcbdd60
void cTSCommonPoolWater::Advance(float dt)
{
    mAccumulator = dt + mAccumulator;
    while (mAccumulator >= kStep) {
        mAccumulator = mAccumulator - kStep;
        Step(kStep);
    }
}

// 0xcbddb0: the vectors swapped (the previous heights become the base, the current the one before), then each interior
// cell's new height from its four neighbours, damped by how far it moved; settled water is zeroed and stops.
void cTSCommonPoolWater::Step(float dt)
{
    float c = dt * mParams[kSpeed];
    c = c * c;
    const float k = mCell * mCell * c;
    const float centre = 2.0f - k * 4.0f;
    mCur->mHeights.swap(mPrev->mHeights);

    float energy = 0.0f;
    for (int32_t i = 1; i < mCur->mWidth - 1; ++i) {
        for (int32_t j = 1; j < mCur->mHeight - 1; ++j) {
            const float *const prev = mPrev->mHeights.data();
            const int32_t pw = mPrev->mWidth;
            float *const cur = mCur->mHeights.data();
            const int32_t at = mCur->mWidth * j + i;
            const float neighbours =
                prev[pw * j + i - 1] + prev[pw * j + i + 1] + prev[(j - 1) * pw + i] + prev[(j + 1) * pw + i];
            const float next = neighbours * k + centre * prev[pw * j + i] - cur[at];
            float moved = next - cur[at];
            moved = moved * moved;
            energy += moved;
            cur[at] = (1.0f - mParams[kDamping] / (moved * mParams[kDampingScale] + 1.0f)) * next;
        }
    }
    if (mParams[kRestThreshold] > energy) {
        FillZero(mCur->mHeights);
        FillZero(mPrev->mHeights);
        mMoving = false;
    }
}

// 0xcbdbb0
void cTSCommonPoolWater::ResetFields()
{
    for (cHeightField *field : {mCur.Get(), mPrev.Get()}) {
        field->Resize(mVertexCols, mVertexRows);
        field->mCell = mCell;
        field->mInverseCell = 1.0f / mCell;
        FillZero(field->mHeights);
    }
    mUnused38 = 0;
    mAccumulator = 0.0f;
}
