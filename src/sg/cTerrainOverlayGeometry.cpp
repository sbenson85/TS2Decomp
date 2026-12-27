// The overlay geometries (lane 261113a). Layout, the hook decisions and what each slot does: src/sg/cTerrainOverlayGeometry.h.
//
// All the float math is scalar SSE single in the original (conversions cvtdq2ps, products and sums one at a time), so plain
// float C++ gives the same bits. The rounding to an integer (BuildMask) and to a colour byte (SetDrawState) are the
// original's bit tricks: the value plus 1.5 * 2^23 (or 49152, for 0..1 to 0..255) read back as an integer.
#include "sg/cTerrainOverlayGeometry.h"

#include "compgeom/Frames.h"
#include "compgeom/Matrix4.h"
#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "gz/GraphicServices.h"
#include "gz/RenderStates.h"
#include "gz/cDeviceDX.h"
#include "gz/cDeviceStateDX.h"
#include "gz/cVertexArrayDX.h"
#include "gz/cVertexFormat.h"
#include "misc/UtilitiesC.h" // MessageIdSet
#include "rz/MiscHelpersB.h" // MessageIdSet
#include "sg/SGLightingReceivers.h"
#include "sg/SgSystemService.h"
#include "sg/cTerrainSnowManager.h"
#include "sg/cTextureImage.h"
#include "sg/cTextureManager.h"
#include "ts/cTSOverlayManager.h" // cTSOverlayRecord, cTSOverlayTable
#include "world/cWorldDB.h"
#include "rz/StaticGetters.h"
#include "gz/cGZAny.h"
#include "gz/cIGZPropertySet.h" // GZServiceString
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cIGZPropertySetString.h"
#include "rz/Singleton_20ddfb.h"
#include "simantics/ServiceRefVector.h"

#include <algorithm>
#include <cfloat>
#include <cstring>
#include <new>
#include "ifaces/cILightingManager.h"
#include "ifaces/cIPartitionManager.h"
#include "ifaces/cITSSGSystem.h"

extern "C" int __cdecl _purecall();

namespace nTSSG {

using namespace nGZGraphic4;
using nGZSceneGraph::cGeometryRenderContext;

namespace {

constexpr uint32_t kIidWhole = 0x89d39f12;
constexpr uint32_t kUsagePosition = 0x5b830781;
constexpr float kCellSize = 10.0f;      // 0xda8658: world units per height-grid cell
constexpr float kLayerRaise = 0.75f;    // 0xdac534: what layer bit 0 adds to the top of an entry's bound
constexpr float kRoundBias = 12582912.0f; // 0xd9ff00: 1.5 * 2^23
constexpr float kByteBias = 49152.0f;   // 0xd9c6a0
constexpr float kByteScale = 255.0f;    // 0xd9c79c
constexpr int32_t kPrimitiveTriangleList = 3;

template <class To, class From> To Bits(From from)
{
    static_assert(sizeof(To) == sizeof(From));
    To to;
    std::memcpy(&to, &from, sizeof to);
    return to;
}

// The value rounded to the nearest integer (ties to even) by the 1.5 * 2^23 bias.
int32_t Round(float value) { return Bits<int32_t>(value + kRoundBias) - 0x4b400000; }

// 0..1 to a byte by the bits at 49152, clamped both ways.
uint8_t ColorByte(float value)
{
    const int32_t scaled = Bits<int32_t>(value + kByteBias) - 0x47400000;
    return static_cast<uint8_t>((~(scaled >> 31) & scaled) | ((0xff - scaled) >> 31));
}

const cTSOverlayRecord *Record(const OverlayEntry *entry) { return reinterpret_cast<const cTSOverlayRecord *>(entry); }

cIVertexFormatsManager *Formats() { return static_cast<cIVertexFormatsManager *>(GetVertexFormatsManagerCached()); }

void Apply(cGeometryRenderContext *context, const void *state)
{
    context->mState->ApplyStateCommand(state);
}

template <class T> void Drop(cOverlayNode::Held<T> &held)
{
    if (T *const old = held.mObject) {
        held.mObject = nullptr;
        old->Release();
    }
}

// The abstract base made whole for the hooked constructor 0x3ae6d0: its callers (cFloor 0x291a60 / 0x29ed20,
// cTerrainOverlayGeometry 0x3ae5d0) store their own vtables right after, as they do over the image's base.
class Shell : public cTerrainOverlayGeometryBase {
public:
    uint32_t Render(uint32_t, cGeometryRenderContext *, uint8_t, uint32_t) override
    {
        return static_cast<uint32_t>(_purecall());
    }
};
static_assert(sizeof(Shell) == cTerrainOverlayGeometryBase::kSize);

} // namespace

// --- the base -----------------------------------------------------------------------------------------------------------

// The stream's state pointer is read before the format's stride is asked.
void cTerrainOverlayGeometryBase::DrawPatch(uint32_t index, const cTSOverlayRecord *entry, cGeometryRenderContext *context,
                                            const Patch &patch)
{
    SetDrawState(entry, context);
    cIDeviceState *const state = context->mState;
    state->SetStreamSource(0, patch.vertices, mFormat.mObject->GetStreamSize(0), 0);
    context->mState->SetIndices(patch.indices);
    context->mState->SetVertexDeclaration(mDeclaration.mObject);
    mFirstVertex = patch.firstVertex;
    mVertexCount = patch.vertexCount;
    mFirstIndex = patch.firstIndex;
    mDrawIndex = static_cast<int32_t>(index);
    mPrimitiveCount = patch.triangles;
    Begin(index, context, 0);
}

// 0x3ae6d0: everything zero but the subset count (1), the drawn index (-1) and the subset's flag (1); the subset names the
// (null) format and copies the (empty) bound.
cTerrainOverlayGeometryBase::cTerrainOverlayGeometryBase()
{
    std::memset(&mInfo, 0, sizeof mInfo);
    mInfo.mUnidentified10 = 0;
    std::memset(&mInfo.mBound, 0, sizeof mInfo.mBound);
    std::memset(&mSubset, 0, sizeof mSubset);
    mInfo.mSubsets = 1;
    mSubset.mFormat = mFormat.mObject;
    mSubset.mBounds = mInfo.mBound;
    mSubset.mFlag = 1;
    mSubset.mSubKeyFlag = 0;
}

// 0x3aea20: the message ids, the helper, the declaration and the format, in that order (the members' own).
cTerrainOverlayGeometryBase::~cTerrainOverlayGeometryBase() = default;

bool cTerrainOverlayGeometryBase::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != 1 && iid != kIidWhole) return false;
    *out = static_cast<cIOverlayGeometry *>(this);
    AddRef();
    return true;
}

uint32_t cTerrainOverlayGeometryBase::Release()
{
    if (--mRefs == 0) {
        delete this;
        return 0;
    }
    return mRefs;
}

// 0x3af000: as cTSParticlesGeometry's (0xbb9460).
bool cTerrainOverlayGeometryBase::IsSupported(uint32_t)
{
    if (!mDeclaration.mObject || !mDeclaration.mObject->IsCreated()) {
        auto *const declarations = static_cast<cIVertexDeclarationsManagerDX *>(GetVertexDeclarationsManagerCached());
        Drop(mDeclaration);
        declarations->GetDeclaration(GetCurrentDeviceCached(), mFormat.mObject, &mDeclaration.mObject);
    }
    return mDeclaration.mObject && mDeclaration.mObject->IsCreated();
}

const uint32_t *cTerrainOverlayGeometryBase::GetFlags()
{
    mInfo.mSubsets = static_cast<uint32_t>(mNode->GetEntryCount());
    if (cITerrainData *const helper = mHelper.mObject) helper->GetBound(&mInfo.mBound);
    return &mInfo.mSubsets;
}

uint32_t *cTerrainOverlayGeometryBase::GetDrawInfo(uint32_t index)
{
    uint8_t built;
    const cTSOverlayRecord *const entry = Record(mNode->GetEntry(static_cast<int32_t>(index), &built));
    if (!entry->mActive) {
        mSubset.mFormat = nullptr;
        return mSubset.mWords;
    }
    int32_t cells[4];
    std::memcpy(cells, entry->mCells, sizeof cells);
    if (cITerrainData *const helper = mHelper.mObject) {
        helper->GetCellsBound(cells, &mSubset.mBounds);
        if (entry->mLayer & 1) mSubset.mBounds.max.z += kLayerRaise;
    }
    mSubset.mSubKeyFlag = built && (entry->mFlags & 2) ? 1 : 0;
    mSubset.mFormat = mFormat.mObject;
    return mSubset.mWords;
}

void cTerrainOverlayGeometryBase::Begin(uint32_t index, cGeometryRenderContext *context, uint32_t)
{
    if (static_cast<int32_t>(index) != mDrawIndex) return;
    context->mDevice->DrawIndexedPrimitive(kPrimitiveTriangleList, mPrimitiveCount, static_cast<int32_t>(mFirstVertex), 0,
                                           mVertexCount, mFirstIndex);
}

bool cTerrainOverlayGeometryBase::Attach(cIOverlayNode *node)
{
    CreateVertexFormat();
    mNode = node;
    mMessageIds.AddNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    return true;
}

bool cTerrainOverlayGeometryBase::Detach()
{
    mNode = nullptr;
    Drop(mHelper);
    mMessageIds.RemoveNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    return true;
}

void cTerrainOverlayGeometryBase::SetHelper(cITerrainData *helper)
{
    cITerrainData *const old = mHelper.mObject;
    if (helper == old) return;
    if (helper) helper->AddRef();
    mHelper.mObject = helper;
    if (old) old->Release();
}

void cTerrainOverlayGeometryBase::CreateVertexFormat()
{
    Formats()->BeginFormat();
    Formats()->AddElement(0, 2, kUsagePosition, 0);
    cIVertexFormatsManager *const manager = Formats();
    Drop(mFormat);
    manager->EndFormat(&mFormat.mObject);
}

void cTerrainOverlayGeometryBase::SetDrawState(const cTSOverlayRecord *entry, cGeometryRenderContext *context)
{
    const uint32_t mode = mNode->GetMode();
    if (mode >= 2) return;
    if (mode == 0) {
        // ORIGINAL-BUG: a texture id the manager has no texture for (null) is dereferenced below.
        auto *const texture = static_cast<nGZSceneGraph::cITexture *>(nGZSceneGraph::TextureManager()->GetTexture(entry->mTexture));
        auto filter = nGZGraphic4::cStateHeader::Make<cTextureFilterState>(0x1e);
        filter.mSampler = 0;
        filter.mMinFilter = 0;
        filter.mMagFilter = 0;
        filter.mMaxAnisotropy = 1;
        auto mip = nGZGraphic4::cStateHeader::Make<cTextureMipFilterState>(0x1f);
        mip.mSampler = 0;
        mip.mMipFilter = 0;
        mip.mLodBias = 0.0f;
        nGZSceneGraph::TextureManager()->SamplerStates(&filter, &mip, texture);
        Apply(context, &filter);
        Apply(context, &mip);
        context->mState->SetTexture(0, reinterpret_cast<cIGZUnknown *>(texture->GetDeviceTexture(0)));
    }
    for (uint32_t stage = 0; stage != 2; ++stage) {
        auto source = nGZGraphic4::cStateHeader::Make<cFFTextureCoordsSourceState>(0xe);
        source.mStage = stage;
        source.mSource = 0x101;
        Apply(context, &source);
    }

    // The two texture matrices: the view's 4x4 times the entry's matrix, then times its texture matrix.
    float view[16], entryMatrix[16], first[16], second[16];
    std::memcpy(entryMatrix, entry->mMatrix, sizeof entryMatrix);
    nGZCompGeom::Matrix4Multiply(first, nGZCompGeom::AsFrame(context->mView).ToMatrix4(view), entryMatrix);
    std::memcpy(entryMatrix, entry->mTextureMatrix, sizeof entryMatrix);
    nGZCompGeom::Matrix4Multiply(second, nGZCompGeom::AsFrame(context->mView).ToMatrix4(view), entryMatrix);
    const float *const matrices[2] = {first, second};
    for (uint32_t stage = 0; stage != 2; ++stage) {
        auto matrix = nGZGraphic4::cStateHeader::Make<cFFTextureMatrixState>(0xf);
        matrix.mStage = stage;
        std::memcpy(matrix.mRows, matrices[stage], sizeof matrix.mRows);
        Apply(context, &matrix);
    }
    for (uint32_t stage = 0; stage != 2; ++stage) {
        auto transform = nGZGraphic4::cStateHeader::Make<cFFTextureTransformTypeState>(0x10);
        transform.mStage = stage;
        transform.mCount = 3;
        transform.mProjected = 0;
        Apply(context, &transform);
    }

    // The colour: in a neighbourhood lighting, the entry's red, green and blue scaled by the lighting's colour.
    auto color = nGZGraphic4::cStateHeader::Make<cColorScalarState>(0x1a);
    const char *name = nullptr;
    if (As<ifaces::cITSSGSystem>(GetCachedStateService())->GetLightingManager())
        name = As<ifaces::cILightingManager>(As<ifaces::cITSSGSystem>(GetCachedStateService())->GetLightingManager())->Name();
    if (name && _strnicmp(name, "neigh", 5) == 0) {
        float light[3];
        As<cILightingManagerColor>(As<ifaces::cITSSGSystem>(GetCachedStateService())->GetLightingManager())->GetColor(light);
        const uint32_t c = entry->mColor;
        const uint8_t alpha = ColorByte(static_cast<float>(static_cast<int32_t>(c >> 24)) / kByteScale);
        const uint8_t red = ColorByte(static_cast<float>(static_cast<int32_t>((c >> 16) & 0xff)) / kByteScale * light[0]);
        const uint8_t green = ColorByte(static_cast<float>(static_cast<int32_t>((c >> 8) & 0xff)) / kByteScale * light[1]);
        const uint8_t blue = ColorByte(static_cast<float>(static_cast<int32_t>(c & 0xff)) / kByteScale * light[2]);
        color.mColor = static_cast<uint32_t>(blue) | static_cast<uint32_t>(green) << 8 | static_cast<uint32_t>(red) << 16 |
                       static_cast<uint32_t>(alpha) << 24;
    } else {
        color.mColor = entry->mColor;
    }
    Apply(context, &color);
}

// --- the lot skirt's ----------------------------------------------------------------------------------------------------

uint32_t *cLotSkirtOverlayGeometry::GetDrawInfo(uint32_t index)
{
    uint8_t built;
    const cTSOverlayRecord *const entry = Record(mNode->GetEntry(static_cast<int32_t>(index), &built));
    if (!entry->mActive) {
        mSubset.mFormat = nullptr;
        return mSubset.mWords;
    }
    float lowest = FLT_MAX, highest = -FLT_MAX;
    if (!mSkirt.mObject->GetRectHeightRange(entry->mRect, &lowest, &highest)) {
        mSubset.mFormat = nullptr;
        return mSubset.mWords;
    }
    mSubset.mBounds.min = {entry->mRect[0], entry->mRect[2], lowest};
    mSubset.mBounds.max = {entry->mRect[1], entry->mRect[3], highest};
    mSubset.mSubKeyFlag = built && (entry->mFlags & 2) ? 1 : 0;
    mSubset.mFormat = mFormat.mObject;
    return mSubset.mWords;
}

uint32_t cLotSkirtOverlayGeometry::Render(uint32_t index, cGeometryRenderContext *context, uint8_t flag, uint32_t)
{
    if (!mHeights || !mNode) return 0;
    const cTSOverlayRecord *const entry = Record(mNode->GetEntry(static_cast<int32_t>(index), nullptr));
    if (!entry->mActive) return 0;
    BuildMask();

    cIDynamicVertexArray *const vertices = flag ? context->mVertices : context->mVerticesB;
    cIDynamicVertexArray *const indices = flag ? context->mIndices : context->mIndicesB;
    const uint32_t stride = mFormat.mObject->GetStreamSize(0);
    const uint32_t position = mFormat.mObject->GetOffsetAny(kUsagePosition, 0);
    const int32_t *const cells = entry->mCells;
    const int32_t width = cells[2] - cells[0];
    const int32_t depth = cells[3] - cells[1];
    if (width * depth <= 0) return 0;

    // ORIGINAL-BUG: twice the vertices the patch writes are reserved (and drawn as the vertex count).
    const uint32_t vertexCount = static_cast<uint32_t>((width + 1) * (depth + 1) * 2);
    const uint32_t firstVertex = vertices->Reserve(stride, vertexCount);
    const uint32_t firstIndex = indices->Reserve(2, static_cast<uint32_t>(width * depth * 6));

    uint8_t *out = static_cast<uint8_t *>(vertices->Lock(1, 0, 0)) + position;
    for (int32_t row = cells[1]; row <= cells[3]; ++row) {
        const float z = static_cast<float>(row) * kCellSize + mOriginZ;
        const float *height = mHeights + (mWidth * row + cells[0]);
        for (int32_t column = cells[0]; column <= cells[2]; ++column) {
            const float point[3] = {static_cast<float>(column) * kCellSize + mOriginX, z, *height++};
            std::memcpy(out, point, sizeof point);
            out += stride;
        }
    }
    vertices->Unlock();

    uint16_t *index16 = static_cast<uint16_t *>(indices->Lock(1, 0, 0));
    uint32_t triangles = 0;
    int32_t rowBase = 0;
    for (int32_t r = 0; r < depth; ++r) {
        int32_t below = rowBase + width + 1;
        for (int32_t c = 0; c < width; ++c, ++below) {
            const int32_t bit = (cells[0] + c) * mStrideX + (cells[1] + r) * mStrideZ;
            if (!(mMask[bit >> 5] & (1u << (bit & 31)))) continue;
            const int32_t a = rowBase + c;
            index16[0] = static_cast<uint16_t>(a);
            index16[1] = static_cast<uint16_t>(below + 1);
            index16[2] = static_cast<uint16_t>(below);
            index16[3] = static_cast<uint16_t>(a);
            index16[4] = static_cast<uint16_t>(a + 1);
            index16[5] = static_cast<uint16_t>(below + 1);
            index16 += 6;
            triangles += 2;
        }
        rowBase += width + 1;
    }
    indices->Unlock();
    if (!triangles) return 0;
    DrawPatch(index, entry, context, {vertices, indices, firstVertex, vertexCount, firstIndex, triangles});
    return 0;
}

bool cLotSkirtOverlayGeometry::Detach()
{
    Drop(mSkirt);
    return cTerrainOverlayGeometryBase::Detach();
}

void cLotSkirtOverlayGeometry::Build(OverlayEntries *entries)
{
    if (!mSkirt.mObject) return;
    auto *const table = reinterpret_cast<cTSOverlayTable *>(entries);
    const int32_t count = static_cast<int32_t>(table->mRecords.size());
    for (int32_t i = 0; i < count; ++i) {
        cILotSkirt *const skirt = mSkirt.mObject;
        const cTSOverlayRecord &record = table->mRecords[static_cast<size_t>(i)];
        if (!skirt->LeavesLot(record.mRect)) table->SetRecordActive(i, false);
    }
}

void cLotSkirtOverlayGeometry::SetSkirt(cILotSkirt *skirt)
{
    cILotSkirt *const old = mSkirt.mObject;
    if (skirt != old) {
        if (skirt) skirt->AddRef();
        mSkirt.mObject = skirt;
        if (old) old->Release();
    }
    mHeights = nullptr;
    if (!skirt) return;
    skirt->GetHeights(&mHeights, &mWidth, &mDepth);
    float lowest, highest;
    skirt->GetHeightRange(&lowest, &highest);
    int32_t x, z;
    skirt->GetWorldOrigin(&x, &z);
    mOriginX = static_cast<float>(x);
    mOriginZ = static_cast<float>(z);
    // The far corner and the highest height go into the bound's minimum; its maximum is left as it was.
    mInfo.mBound.min = {static_cast<float>(mWidth) * kCellSize + mOriginX, static_cast<float>(mDepth) * kCellSize + mOriginZ,
                  highest};
}

void cLotSkirtOverlayGeometry::BuildMask()
{
    mMask.resize(static_cast<size_t>((mWidth * mDepth + 31) >> 5));
    std::fill(mMask.begin(), mMask.end(), 0xffffffffu);
    mStrideX = 1;
    mStrideZ = mWidth;
    auto *const world = static_cast<nTSWorld::cIWorldDB *>(GetWorldDB());
    const int32_t x0 = Round((static_cast<float>(world->GetMinX()) - mOriginX) / kCellSize);
    const int32_t z0 = Round((static_cast<float>(world->GetMinY()) - mOriginZ) / kCellSize);
    const int32_t x1 = Round(static_cast<float>(world->GetWidth()) / kCellSize) + x0;
    const int32_t z1 = Round(static_cast<float>(world->GetHeight()) / kCellSize) + z0;
    for (int32_t z = z0; z < z1; ++z) {
        for (int32_t x = x0; x < x1; ++x) {
            const int32_t bit = x * mStrideX + z * mStrideZ;
            mMask[bit >> 5] &= ~(1u << (bit & 31));
        }
    }
}

// --- the terrain's ------------------------------------------------------------------------------------------------------

namespace {

constexpr uint32_t kSettingsId = 0x0ac1887e, kSettingsIid = 0x4bb0d269; // the property manager's string-keyed set

// The tile lists the wall partitions' slot 76 fills (storage from the allocator service, freed by 0x195720).
struct TileList : ServiceBlockVector {
    TileList() { mFirst = mLast = mEnd = nullptr; }
    ~TileList() { FreeBlock(); }
    TileList(const TileList &) = delete;
    TileList &operator=(const TileList &) = delete;
};

// A grid point copied to the vertex: x and y as they are, z raised.
void WritePoint(uint8_t *out, const float *point, float raise)
{
    std::memcpy(out, point, 2 * sizeof(float));
    const float z = raise + point[2];
    std::memcpy(out + 2 * sizeof(float), &z, sizeof z);
}

// The layer's raise and deck mask (the original's two-entry tables, by layer bit 0).
float LayerRaise(const cTSOverlayRecord *entry) { return (entry->mLayer & 1) ? kLayerRaise : 0.0f; }
uint32_t LayerMask(const cTSOverlayRecord *entry) { return (entry->mLayer & 1) ? 0xffffu : 0u; }

} // namespace

cTerrainOverlayGeometry::cTerrainOverlayGeometry()
{
    mMessageIds.insert(0x2b4d18fb);
    mMessageIds.insert(0x2b4cf334);
    mMessageIds.insert(0x2b4d1900);
    mMessageIds.insert(0xec2a657e);
    mMessageIds.insert(0xb3);
}

uint32_t cTerrainOverlayGeometry::Quadrants(int32_t bit, uint32_t layerMask) const
{
    const int32_t word = bit >> 5;
    const uint32_t shift = static_cast<uint32_t>(bit) & 31;
    const uint32_t deck = (mDeckMask.data()[word] >> shift) & 0xf;
    const uint32_t agree = ~(layerMask | deck) | (layerMask & deck);
    return agree & (mFloorMask.data()[word] >> shift) & 0xf;
}

bool cTerrainOverlayGeometry::DoMessage(void *)
{
    BuildMasks();
    return true;
}

void cTerrainOverlayGeometry::BuildMasks()
{
    auto *const world = static_cast<nTSWorld::cIWorldDB *>(GetWorldDB());
    const int32_t width = world->GetWidth();
    const int32_t height = world->GetHeight();
    const int32_t minX = world->GetMinX();
    const int32_t minY = world->GetMinY();
    const int32_t words = (height * width * 4 + 31) >> 5;
    mFloorMask.resize(static_cast<size_t>(words));
    mDeckMask.resize(static_cast<size_t>(words));
    std::fill(mFloorMask.begin(), mFloorMask.end(), 0u);
    std::fill(mDeckMask.begin(), mDeckMask.end(), 0u);
    mStrideZ = 4;
    mStrideX = height * 4;

    TileList tiles;
    // every tile into the list (0x3b1b50)
    As<ifaces::cIPartitionManager>(GetWallPartitions())->GetTiles(0u, &tiles, 0u);
    for (auto *tile = static_cast<const nTSWorld::WorldTile *>(tiles.mFirst); tile != tiles.mLast; ++tile) {
        if (tile->level != mLevel) continue;
        uint8_t visible = 0;
        const int32_t bit = (tile->y - minY) * mStrideZ + (tile->x - minX) * mStrideX;
        const uint32_t shift = static_cast<uint32_t>(bit) & 31;
        const int32_t word = bit >> 5;
        if (word < 0) continue;
        if (static_cast<uint32_t>(word) < mFloorMask.size() && world->HasFloorOrGround(tile, tile->segments, true) &&
            world->GetFloorVisibility(tile, &visible))
            mFloorMask[static_cast<size_t>(word)] |= uint32_t{visible} << shift;
        if (static_cast<uint32_t>(word) < mDeckMask.size() && world->GetDeckFoundation(tile) == 4)
            mDeckMask[static_cast<size_t>(word)] |= static_cast<uint32_t>(int32_t{tile->segments}) << shift;
    }
}

uint32_t cTerrainOverlayGeometry::Render(uint32_t index, cGeometryRenderContext *context, uint8_t flag, uint32_t unused)
{
    ScopedRef settings{nullptr};
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kSettingsId, kSettingsIid, &settings.mObject);
    gz::AnyBoolean useSnow(0);
    {
        GZServiceString key("useSnowForShadows");
        // ORIGINAL-BUG: a missing settings service is not checked for (null dereferenced).
        As<ifaces::cIGZPropertySetString>(settings.mObject)->GetPropertyValue(&key, static_cast<cIGZAny *>(&useSnow));
    }
    if (useSnow.mValue) {
        const uint32_t result = RenderSnow(index, context, flag, unused);
        settings.ReleaseObject();
        return result;
    }

    if (!mHelper.mObject || !mNode || mFloorMask.empty()) {
        settings.ReleaseObject();
        return 0;
    }
    const cTSOverlayRecord *const entry = Record(mNode->GetEntry(static_cast<int32_t>(index), nullptr));
    if (!entry->mActive) {
        settings.ReleaseObject();
        return 0;
    }
    cIDynamicVertexArray *const vertices = flag ? context->mVertices : context->mVerticesB;
    cIDynamicVertexArray *const indices = flag ? context->mIndices : context->mIndicesB;
    const uint32_t stride = mFormat.mObject->GetStreamSize(0);
    const uint32_t position = mFormat.mObject->GetOffsetAny(kUsagePosition, 0);
    const int32_t *const cells = entry->mCells;
    const int32_t width = cells[2] - cells[0];
    const int32_t depth = cells[3] - cells[1];
    if (width * depth <= 0) {
        settings.ReleaseObject();
        return 0;
    }

    // A grid column is depth + 1 points of two vertices each.
    const int32_t perColumn = depth * 2 + 2;
    const uint32_t vertexCount = static_cast<uint32_t>((width + 1) * perColumn);
    const float *grid;
    const float *texcoords; // asked for, not used
    int32_t columnStride, rowStride;
    mHelper.mObject->GetGrid(&grid, nullptr, &texcoords, &columnStride, &rowStride);
    const uint32_t firstVertex = vertices->Reserve(stride, vertexCount);
    const uint32_t firstIndex = indices->Reserve(2, static_cast<uint32_t>(width * depth * 12));

    uint8_t *out = static_cast<uint8_t *>(vertices->Lock(1, 0, 0)) + position;
    const float raise = LayerRaise(entry);
    for (int32_t x = cells[0]; x <= cells[2]; ++x) {
        const float *point = grid + (x * columnStride + cells[1] * rowStride) * 3;
        for (int32_t z = cells[1]; z <= cells[3]; ++z) {
            WritePoint(out, point, raise);
            out += stride;
            WritePoint(out, point + 3, raise);
            out += stride;
            point += 6;
        }
    }
    vertices->Unlock();

    uint16_t *index16 = static_cast<uint16_t *>(indices->Lock(1, 0, 0));
    uint32_t triangles = 0;
    const uint32_t layerMask = LayerMask(entry);
    int32_t columnBit = mStrideX * cells[0] + mStrideZ * cells[1];
    int32_t columnStart = 0;
    for (int32_t c = 0; c < width; ++c) {
        int32_t a = columnStart;
        int32_t b = columnStart + perColumn;
        int32_t bit = columnBit;
        for (int32_t r = 0; r < depth; ++r) {
            const uint32_t quadrants = Quadrants(bit, layerMask);
            const int32_t corners[4][3] = {{a, a + 1, a + 2}, {a + 2, a + 1, b + 2}, {b + 2, a + 1, b}, {b, a + 1, a}};
            for (uint32_t q = 0; q != 4; ++q) {
                if (!(quadrants & (1u << q))) continue;
                for (int32_t corner : corners[q]) *index16++ = static_cast<uint16_t>(corner);
                ++triangles;
            }
            a += rowStride;
            b += rowStride;
            bit += mStrideZ;
        }
        columnBit += mStrideX;
        columnStart += perColumn;
    }
    indices->Unlock();
    if (triangles) DrawPatch(index, entry, context, {vertices, indices, firstVertex, vertexCount, firstIndex, triangles});
    settings.ReleaseObject();
    return 0;
}

uint32_t cTerrainOverlayGeometry::RenderSnow(uint32_t index, cGeometryRenderContext *context, uint8_t flag, uint32_t)
{
    if (!mHelper.mObject || !mNode || mFloorMask.empty()) return 0;
    const cTSOverlayRecord *const entry = Record(mNode->GetEntry(static_cast<int32_t>(index), nullptr));
    if (!entry->mActive) return 0;
    cIDynamicVertexArray *const vertices = flag ? context->mVertices : context->mVerticesB;
    cIDynamicVertexArray *const indices = flag ? context->mIndices : context->mIndicesB;
    const uint32_t stride = mFormat.mObject->GetStreamSize(0);
    const uint32_t position = mFormat.mObject->GetOffsetAny(kUsagePosition, 0);
    const int32_t *const cells = entry->mCells;
    const int32_t width = cells[2] - cells[0];
    const int32_t depth = cells[3] - cells[1];
    if (width * depth <= 0) return 0;

    // Half-cell points: a row is width * 2 + 1 of them, one vertex each.
    const int32_t perRow = width * 2 + 1;
    const uint32_t vertexCount = static_cast<uint32_t>((depth * 2 + 1) * perRow);
    cITerrainSnowManager *const snow = As<cITSSGSystemSnow>(GetCachedStateService())->GetTerrainSnowManager();
    const TerrainSnowVertex *grid;
    int32_t columnStride, rowStride;
    snow->GetGrid(&grid, &columnStride, &rowStride);
    const uint32_t firstVertex = vertices->Reserve(stride, vertexCount);
    const uint32_t firstIndex = indices->Reserve(2, static_cast<uint32_t>(width * depth * 24));

    uint8_t *out = static_cast<uint8_t *>(vertices->Lock(1, 0, 0)) + position;
    const float raise = LayerRaise(entry);
    for (int32_t z = cells[1] * 2; z <= cells[3] * 2; ++z) {
        const TerrainSnowVertex *point = grid + (cells[0] * columnStride + z * rowStride);
        for (int32_t x = cells[0] * 2; x <= cells[2] * 2; ++x) {
            WritePoint(out, point->pos, raise);
            out += stride;
            ++point;
        }
    }
    vertices->Unlock();

    uint16_t *index16 = static_cast<uint16_t *>(indices->Lock(1, 0, 0));
    uint32_t triangles = 0;
    const uint32_t layerMask = LayerMask(entry);
    int32_t columnBit = cells[0] * mStrideX + cells[1] * mStrideZ;
    for (int32_t c = 0; c < width; ++c) {
        int32_t a = c * 2;
        int32_t bit = columnBit;
        for (int32_t r = 0; r < depth; ++r) {
            const uint32_t quadrants = Quadrants(bit, layerMask);
            const int32_t n = perRow;
            const int32_t corners[4][6] = {
                {a, a + n + 1, a + n, a + n, a + n + 1, a + 2 * n},
                {a + 2 * n, a + n + 1, a + 2 * n + 1, a + 2 * n + 1, a + n + 1, a + 2 * n + 2},
                {a + 2 * n + 2, a + n + 1, a + n + 2, a + n + 2, a + n + 1, a + 2},
                {a, a + 1, a + n + 1, a + 1, a + 2, a + n + 1},
            };
            for (uint32_t q = 0; q != 4; ++q) {
                if (!(quadrants & (1u << q))) continue;
                for (int32_t corner : corners[q]) *index16++ = static_cast<uint16_t>(corner);
                triangles += 2;
            }
            a += perRow * 2;
            bit += mStrideZ;
        }
        columnBit += mStrideX;
    }
    indices->Unlock();
    if (triangles) DrawPatch(index, entry, context, {vertices, indices, firstVertex, vertexCount, firstIndex, triangles});
    return 0;
}

// --- the floor's and the neighbourhood terrain's ------------------------------------------------------------------------

namespace {
constexpr uint32_t kUsageTexture = 0xbb8307ab;
} // namespace

void cFloorOverlayGeometry::CreateVertexFormat()
{
    Formats()->BeginFormat();
    Formats()->AddElement(0, 2, kUsagePosition, 0);
    Formats()->AddElement(0, 1, kUsageTexture, 0);
    cIVertexFormatsManager *const manager = Formats();
    Drop(mFormat);
    manager->EndFormat(&mFormat.mObject);
}

uint32_t cFloorOverlayGeometry::Render(uint32_t index, cGeometryRenderContext *context, uint8_t flag, uint32_t)
{
    if (!mHelper.mObject || !mNode || mFloorMask.empty()) return 0;
    const cTSOverlayRecord *const entry = Record(mNode->GetEntry(static_cast<int32_t>(index), nullptr));
    if (!entry->mActive) return 0;
    cIDynamicVertexArray *const vertices = flag ? context->mVertices : context->mVerticesB;
    cIDynamicVertexArray *const indices = flag ? context->mIndices : context->mIndicesB;
    const uint32_t stride = mFormat.mObject->GetStreamSize(0);
    const uint32_t position = mFormat.mObject->GetOffsetAny(kUsagePosition, 0);
    const uint32_t texture = mFormat.mObject->GetOffsetAny(kUsageTexture, 0);
    const int32_t *const cells = entry->mCells;
    const int32_t width = cells[2] - cells[0];
    const int32_t depth = cells[3] - cells[1];
    if (width * depth <= 0) return 0;

    // As the terrain's: a grid column is depth + 1 points of two vertices each.
    const int32_t perColumn = depth * 2 + 2;
    const uint32_t vertexCount = static_cast<uint32_t>((width + 1) * perColumn);
    const float *grid;
    const float *texcoords;
    int32_t columnStride, rowStride;
    mHelper.mObject->GetGrid(&grid, nullptr, &texcoords, &columnStride, &rowStride);
    if (!texcoords || !grid) return 0;
    const uint32_t firstVertex = vertices->Reserve(stride, vertexCount);
    const uint32_t firstIndex = indices->Reserve(2, static_cast<uint32_t>(width * depth * 12));

    uint8_t *const locked = static_cast<uint8_t *>(vertices->Lock(1, 0, 0));
    uint8_t *out = locked + position;
    uint8_t *uv = locked + texture;
    const float raise = LayerRaise(entry);
    for (int32_t x = cells[0]; x <= cells[2]; ++x) {
        int32_t point = x * columnStride + cells[1] * rowStride;
        for (int32_t z = cells[1]; z <= cells[3]; ++z) {
            WritePoint(out, grid + point * 3, raise);
            out += stride;
            std::memcpy(uv, texcoords + point * 2, 2 * sizeof(float));
            uv += stride;
            WritePoint(out, grid + point * 3 + 3, raise);
            out += stride;
            std::memcpy(uv, texcoords + point * 2 + 2, 2 * sizeof(float));
            uv += stride;
            point += 2;
        }
    }
    vertices->Unlock();

    uint16_t *index16 = static_cast<uint16_t *>(indices->Lock(1, 0, 0));
    uint32_t triangles = 0;
    const uint32_t layerMask = LayerMask(entry);
    int32_t columnBit = mStrideX * cells[0] + mStrideZ * cells[1];
    int32_t columnStart = 0;
    for (int32_t c = 0; c < width; ++c) {
        int32_t a = columnStart;
        int32_t b = columnStart + perColumn;
        int32_t bit = columnBit;
        for (int32_t r = 0; r < depth; ++r) {
            const uint32_t quadrants = Quadrants(bit, layerMask);
            const int32_t corners[4][3] = {{a, a + 1, a + 2}, {a + 2, a + 1, b + 2}, {b + 2, a + 1, b}, {b, a + 1, a}};
            for (uint32_t q = 0; q != 4; ++q) {
                if (!(quadrants & (1u << q))) continue;
                for (int32_t corner : corners[q]) *index16++ = static_cast<uint16_t>(corner);
                ++triangles;
            }
            a += rowStride;
            b += rowStride;
            bit += mStrideZ;
        }
        columnBit += mStrideX;
        columnStart += perColumn;
    }
    indices->Unlock();
    if (triangles) DrawPatch(index, entry, context, {vertices, indices, firstVertex, vertexCount, firstIndex, triangles});
    return 0;
}

uint32_t cNHoodTerrainOverlayGeometry::Render(uint32_t index, cGeometryRenderContext *context, uint8_t flag, uint32_t)
{
    if (!mHelper.mObject || !mNode) return 0;
    const cTSOverlayRecord *const entry = Record(mNode->GetEntry(static_cast<int32_t>(index), nullptr));
    if (!entry->mActive) return 0;
    cIDynamicVertexArray *const vertices = flag ? context->mVertices : context->mVerticesB;
    cIDynamicVertexArray *const indices = flag ? context->mIndices : context->mIndicesB;
    const uint32_t stride = mFormat.mObject->GetStreamSize(0);
    const uint32_t position = mFormat.mObject->GetOffsetAny(kUsagePosition, 0);
    const int32_t *const cells = entry->mCells;
    const int32_t width = cells[2] - cells[0];
    const int32_t depth = cells[3] - cells[1];
    if (width * depth <= 0) return 0;

    // ORIGINAL-BUG: twice the vertices it writes are reserved (one a grid point is written).
    const uint32_t vertexCount = 2u * static_cast<uint32_t>(width + 1) * static_cast<uint32_t>(depth + 1);
    const float *grid;
    int32_t columnStride, rowStride;
    mHelper.mObject->GetGrid(&grid, nullptr, nullptr, &columnStride, &rowStride);
    const uint32_t firstVertex = vertices->Reserve(stride, vertexCount);
    const uint32_t firstIndex = indices->Reserve(2, static_cast<uint32_t>(width) * static_cast<uint32_t>(depth) * 6u);

    uint8_t *out = static_cast<uint8_t *>(vertices->Lock(1, 0, 0)) + position;
    for (int32_t z = cells[1]; z <= cells[3]; ++z) {
        int32_t point = cells[0] * columnStride + z * rowStride;
        for (int32_t x = cells[0]; x <= cells[2]; ++x) {
            std::memcpy(out, grid + point * 3, 3 * sizeof(float));
            point += columnStride;
            out += stride;
        }
    }
    vertices->Unlock();

    // Rows of width + 1 vertices; the corners step by the grid's column stride.
    uint16_t *index16 = static_cast<uint16_t *>(indices->Lock(1, 0, 0));
    int32_t rowStart = 0;
    for (int32_t r = 0; r < depth; ++r) {
        int32_t a = rowStart;
        int32_t c = rowStart + width + 1;
        for (int32_t column = 0; column < width; ++column) {
            const int32_t corners[6] = {a, c + 1, c, a, a + 1, c + 1};
            for (int32_t corner : corners) *index16++ = static_cast<uint16_t>(corner);
            a += columnStride;
            c += columnStride;
        }
        rowStart += width + 1;
    }
    indices->Unlock();
    // Drawn with no check of what was written (both spans negative draw their product's triangles).
    const uint32_t triangles = static_cast<uint32_t>(width) * static_cast<uint32_t>(depth) * 2u;
    DrawPatch(index, entry, context, {vertices, indices, firstVertex, vertexCount, firstIndex, triangles});
    return 0;
}

} // namespace nTSSG

// 0x3afe70: shared by the overlay renderer's table and the overlay node's entries (cTSOverlayManager.h).
// The byte is compared and stored as it comes (a record's active byte other than 0 / 1 is set again by a call with 1).
void cTSOverlayTable::SetRecordActive(int32_t index, uint8_t active)
{
    if (index < 0 || index >= static_cast<int32_t>(mRecords.size())) return;
    cTSOverlayRecord &record = mRecords[static_cast<size_t>(index)];
    if (record.mActive == active) return;
    record.mActive = active;
    if (active)
        mFree.remove(static_cast<uint32_t>(index));
    else
        mFree.push_back(static_cast<uint32_t>(index));
}

namespace nTSSG {

// --- the hooks' entry points --------------------------------------------------------------------------------------------

using A = cTerrainOverlayGeometryAdapters;

A::Base *__fastcall A::ConstructBase(Base *memory, void *) { return ::new (memory) Shell; }
void __fastcall A::DestructBase(Base *self, void *) { self->Base::~Base(); }
A::Base *__fastcall A::DeletingDestructorBase(Base *self, void *, uint32_t flags)
{
    self->Base::~Base();
    if (flags & 1) ::operator delete(self, Base::kSize);
    return self;
}
bool __fastcall A::IsSupported(Base *self, void *, uint32_t what)
{
    [[msvc::forceinline_calls]] return self->Base::IsSupported(what);
}
const uint32_t *__fastcall A::GetFlags(Base *self, void *) { [[msvc::forceinline_calls]] return self->Base::GetFlags(); }
uint32_t *__fastcall A::GetDrawInfo(Base *self, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] return self->Base::GetDrawInfo(index);
}
void __fastcall A::Begin(Base *self, void *, uint32_t index, cGeometryRenderContext *context, uint32_t first)
{
    [[msvc::forceinline_calls]] self->Base::Begin(index, context, first);
}
bool __fastcall A::Attach(Base *self, void *, cIOverlayNode *node) { [[msvc::forceinline_calls]] return self->Base::Attach(node); }
bool __fastcall A::Detach(Base *self, void *) { [[msvc::forceinline_calls]] return self->Base::Detach(); }
void __fastcall A::CreateVertexFormat(Base *self, void *) { [[msvc::forceinline_calls]] self->Base::CreateVertexFormat(); }
void __fastcall A::SetDrawState(Base *self, void *, const cTSOverlayRecord *entry, cGeometryRenderContext *context)
{
    [[msvc::forceinline_calls]] self->Base::SetDrawState(entry, context);
}

A::Lot *__fastcall A::ConstructLot(Lot *memory, void *) { return ::new (memory) Lot; }
A::Lot *__fastcall A::DeletingDestructorLot(Lot *self, void *, uint32_t flags)
{
    self->Lot::~Lot();
    if (flags & 1) ::operator delete(self, Lot::kSize);
    return self;
}
uint32_t *__fastcall A::LotGetDrawInfo(Lot *self, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] return self->Lot::GetDrawInfo(index);
}
uint32_t __fastcall A::LotRender(Lot *self, void *, uint32_t index, cGeometryRenderContext *context, uint8_t flag,
                                 uint32_t unused)
{
    [[msvc::forceinline_calls]] return self->Lot::Render(index, context, flag, unused);
}
bool __fastcall A::LotDetach(Lot *self, void *) { [[msvc::forceinline_calls]] return self->Lot::Detach(); }
void __fastcall A::LotBuild(Lot *self, void *, OverlayEntries *entries)
{
    [[msvc::forceinline_calls]] self->Lot::Build(entries);
}

A::Terrain *__fastcall A::ConstructTerrain(Terrain *memory, void *) { return ::new (memory) Terrain; }
A::Terrain *__fastcall A::DeletingDestructorTerrain(Terrain *self, void *, uint32_t flags)
{
    self->Terrain::~Terrain();
    if (flags & 1) ::operator delete(self, Terrain::kSize);
    return self;
}
uint32_t __fastcall A::TerrainRender(Terrain *self, void *, uint32_t index, cGeometryRenderContext *context, uint8_t flag,
                                     uint32_t unused)
{
    [[msvc::forceinline_calls]] return self->Terrain::Render(index, context, flag, unused);
}
bool __fastcall A::TerrainDoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    [[msvc::forceinline_calls]] return static_cast<Terrain *>(face)->Terrain::DoMessage(message);
}

void __fastcall A::DestructFloor(Floor *self, void *) { self->Floor::~Floor(); }
A::Floor *__fastcall A::DeletingDestructorFloor(Floor *self, void *, uint32_t flags)
{
    self->Floor::~Floor();
    if (flags & 1) ::operator delete(self, Floor::kSize);
    return self;
}
void __fastcall A::FloorCreateVertexFormat(Floor *self, void *)
{
    [[msvc::forceinline_calls]] self->Floor::CreateVertexFormat();
}
uint32_t __fastcall A::FloorRender(Floor *self, void *, uint32_t index, cGeometryRenderContext *context, uint8_t flag,
                                   uint32_t unused)
{
    [[msvc::forceinline_calls]] return self->Floor::Render(index, context, flag, unused);
}

uint32_t __fastcall A::NHoodRender(NHood *self, void *, uint32_t index, cGeometryRenderContext *context, uint8_t flag,
                                   uint32_t unused)
{
    [[msvc::forceinline_calls]] return self->NHood::Render(index, context, flag, unused);
}

} // namespace nTSSG
