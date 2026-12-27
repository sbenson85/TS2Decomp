// Neighbourhood decoration occupants (lane 261216a): cTSNHoodOccupant, cTSNHoodFloraOccupant, cTSNHoodPropOccupant,
// and the shared CRES model bounds/height helpers (0x559390, 0x558f80).
#include "ts/cTSNHoodOccupant.h"

#include "compgeom/Frames.h"
#include "compgeom/Matrix4.h"
#include "compgeom/VecStream.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZString.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZString.h"
#include "sg/SGUtilities.h"
#include "sg/cResourceNode.h"
#include "sg/cShapeRefNode.h"
#include "ts/cTSCatalog.h"

#include <cstring>

namespace {

constexpr uint32_t kIidUnknown = 1;
constexpr uint32_t kCresResourceType = 0xe519c933u;
constexpr float kDegreesToRadians = 0.017453292f;
constexpr float kTileScale = 0.1f;             // world units to neighbourhood tiles (10 units per tile)
constexpr float kTileSnapThreshold = 0.93f;    // snap tile boundary inward when fractional overhang exceeds 0.93 tiles
constexpr float kFastRoundMagic = 12582912.0f; // 1.5 * 2^23
constexpr uint32_t kFastRoundMagicBits = 0x4b400000u;
constexpr float kDefaultExtent = 10.0f;
constexpr float kDefaultHeight = 10.0f;
constexpr float kLegacyPositionScale = 1.25f;  // pre-version-3 XY position rescale factor (old 8-unit tiles to 10-unit)

uint32_t FloatBits(float f)
{
    uint32_t bits = 0;
    std::memcpy(&bits, &f, sizeof(bits));
    return bits;
}

uint32_t OrderedFloatBits(float f)
{
    const uint32_t bits = FloatBits(f);
    const uint32_t sign = bits >> 31;
    return (bits ^ ((0u - sign) >> 1)) + sign;
}

// True when two floats differ by more than 31 ULPs (sign-magnitude mapped onto a two's complement line so -0 == +0).
bool FloatDiffersBeyondTolerance(float a, float b)
{
    const int32_t diff = static_cast<int32_t>(OrderedFloatBits(a) - OrderedFloatBits(b));
    return (((diff >> 26) ^ diff) & ~31) != 0;
}

int32_t MinBoundToTile(float worldCoord)
{
    const float scaled = worldCoord * kTileScale;
    const float biased = (scaled - 0.5f) + kFastRoundMagic;
    int32_t tile = static_cast<int32_t>(FloatBits(biased) - kFastRoundMagicBits);
    if (static_cast<float>(tile + 1) == scaled) tile += 1;
    if (scaled - static_cast<float>(tile) > kTileSnapThreshold) tile += 1;
    return tile;
}

int32_t MaxBoundToTile(float worldCoord)
{
    const float scaled = worldCoord * kTileScale;
    const float biased = (scaled + 0.5f) + kFastRoundMagic;
    int32_t tile = static_cast<int32_t>(FloatBits(biased) - kFastRoundMagicBits);
    if (static_cast<float>(tile - 1) == scaled) tile -= 1;
    if (static_cast<float>(tile) - scaled > kTileSnapThreshold) tile -= 1;
    return tile;
}

// RAII holder for a product's loaded CRES resource and its resolved shape-reference node.
// Member declaration order matches the original's stack destruction order (shapeRef -> child -> rawNode -> resNode).
struct LoadedProductShapeRef {
    cRZAutoRefCount<nGZSceneGraph::cIResourceNode> mResNode;
    cRZAutoRefCount<cIGZUnknown> mRawNode;
    cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> mChild;
    cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> mShapeRef;

    bool Load(cITSProductNeighborhoodObject *product)
    {
        if (!product) return false;
        const cIGZString *modelName = product->GetModelName();
        // Call Strlen before Data to match the original's slot call order.
        const uint32_t nameLen = modelName->Strlen();
        const char *nameData = modelName->Data();
        cRZString cresName(nameData, nameLen);
        if (!rzstring::EndsWith(cresName, "_cres", 5, true)) cresName += "_cres";

        StringKeyParser::Result parsed{};
        StringKeyParser::ParseKey(&parsed, cresName.ToChar(), kCresResourceType, nullptr);
        cGZPersistResourceKey key{parsed.value, parsed.id, parsed.hash24, parsed.crc32};

        auto *resMgr = static_cast<cIGZPersistResourceManager *>(GetCachedPersistResourceManager());
        bool loaded =
            (resMgr->GetResource(key, nGZSceneGraph::cICompositionTreeNode::kIid, mRawNode.AsPPVoid(), 0, 0) & 0xffu) != 0;
        if (!loaded) {
            uint32_t group = 0;
            if (product->GetResource(&group)) {
                key.group = group;
                loaded =
                    (resMgr->GetResource(key, nGZSceneGraph::cICompositionTreeNode::kIid, mRawNode.AsPPVoid(), 0, 0) & 0xffu) != 0;
            }
        }

        if (!loaded) return false;
        if (!mRawNode->QueryInterface(nGZSceneGraph::cIResourceNode::kIid, mResNode.AsPPVoid()) || !mResNode ||
            !mResNode->HasChildren()) {
            return false;
        }

        mChild.Assign(static_cast<nGZSceneGraph::cICompositionTreeNode *>(nGZSceneGraph::TransformOfChild(mResNode.Get())));
        if (!mChild) return false;

        if (!mChild->QueryInterface(nGZSceneGraph::cIShapeRefNode::kIid, mShapeRef.AsPPVoid())) {
            mShapeRef.Assign(
                static_cast<nGZSceneGraph::cIShapeRefNode *>(nGZSceneGraph::ShapeRefOfNodeOrChild(mChild.Get())));
        }
        return mShapeRef.Get() != nullptr;
    }
};

cITSProductNeighborhoodObject *FindProductByGuid(uint32_t guid)
{
    cITSCatalog *catalog = GetCachedCatalog();
    if (!catalog) return nullptr;
    return static_cast<cITSProductNeighborhoodObject *>(catalog->FindExtra(guid));
}

} // namespace

// 0x559390
__declspec(noinline) bool __cdecl ComputeProductTransformedBounds(cITSProductNeighborhoodObject *product,
                                                                  nGZSceneGraph::cBoundBox *outBox,
                                                                  const float *position,
                                                                  float rotationDegrees)
{
    LoadedProductShapeRef loaded;
    if (!loaded.Load(product)) return false;

    nGZCompGeom::FrameMath frame{};
    frame.mFlags = 1;
    frame.mMatrix[0] = 1.0f;
    frame.mMatrix[4] = 1.0f;
    frame.mMatrix[8] = 1.0f;
    frame.mOffset[0] = position[0];
    frame.mOffset[1] = position[1];
    frame.mOffset[2] = position[2];

    const float angles[3] = {0.0f, 0.0f, rotationDegrees * kDegreesToRadians};
    float quat[4] = {};
    nGZCompGeom::EulerAnglesToQuaternion(quat, angles);
    frame.SetRotation(quat);

    // FrameMath and cTransform34 share the 0x34-byte affine layout (cTransform34::mValues[0] holds the flags word).
    static_assert(sizeof(nGZCompGeom::FrameMath) == sizeof(nGZSceneGraph::cTransform34),
                  "FrameMath and cTransform34 layout");
    nGZSceneGraph::cTransform34 transform{};
    std::memcpy(&transform, &frame, sizeof(transform));
    *outBox = loaded.mShapeRef->GetBoundBoxIn(&transform);
    return true;
}

// 0x558f80
__declspec(noinline) bool __cdecl ComputeProductHeight(cITSProductNeighborhoodObject *product, float *outHeight)
{
    LoadedProductShapeRef loaded;
    if (!loaded.Load(product)) return false;

    const nGZSceneGraph::cBoundBox box = loaded.mShapeRef->GetBoundBox();
    *outHeight = box.mMax[2] - box.mMin[2];
    return true;
}

// ---- cTSNHoodOccupant ----------------------------------------------------------------------------------------------

cTSNHoodOccupant::cTSNHoodOccupant() = default;
cTSNHoodOccupant::~cTSNHoodOccupant() = default;

// 0x559dd0
bool cTSNHoodOccupant::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kIidUnknown && riid != cITSNHoodOccupant::kIid) return false;
    *out = static_cast<cITSNHoodOccupant *>(this);
    AddRef();
    return true;
}

// folded 0x146a40
uint32_t cTSNHoodOccupant::AddRef()
{
    return ++mRefCount;
}

// 0x55a530
uint32_t cTSNHoodOccupant::Release()
{
    if (mRefCount < 2) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

// 0x55a5f0
void cTSNHoodOccupant::SetPosition(const float *pos)
{
    if (!FloatDiffersBeyondTolerance(pos[0], mPosition[0]) && !FloatDiffersBeyondTolerance(pos[1], mPosition[1]) &&
        !FloatDiffersBeyondTolerance(pos[2], mPosition[2])) {
        return;
    }
    mPosition[0] = pos[0];
    mPosition[1] = pos[1];
    mPosition[2] = pos[2];
    InvalidateBounds();
}

// 0x5598c0
void cTSNHoodOccupant::GetPosition(float *outPos)
{
    outPos[0] = mPosition[0];
    outPos[1] = mPosition[1];
    outPos[2] = mPosition[2];
}

// 0x5597a0
void cTSNHoodOccupant::GetBounds(float *outMin, float *outMax)
{
    if (mBoundsMax[0] < mBoundsMin[0]) ComputeBounds(mBoundsMin, mBoundsMax);
    outMin[0] = mBoundsMin[0];
    outMin[1] = mBoundsMin[1];
    outMax[0] = mBoundsMax[0];
    outMax[1] = mBoundsMax[1];
}

// 0x559ac0
void cTSNHoodOccupant::GetTileBounds(int32_t *outBounds)
{
    if (mBoundsMax[0] < mBoundsMin[0]) ComputeBounds(mBoundsMin, mBoundsMax);
    outBounds[0] = MinBoundToTile(mBoundsMin[0]);
    outBounds[1] = MinBoundToTile(mBoundsMin[1]);
    outBounds[2] = MaxBoundToTile(mBoundsMax[0]);
    outBounds[3] = MaxBoundToTile(mBoundsMax[1]);
}

// 0x559c90
bool cTSNHoodOccupant::IntersectsBounds(const float *minPt, const float *maxPt)
{
    return minPt[0] <= mBoundsMax[0] && mBoundsMin[0] <= maxPt[0] && minPt[1] <= mBoundsMax[1] &&
           mBoundsMin[1] <= maxPt[1];
}

// folded 0x20daf0
void cTSNHoodOccupant::SetSceneNode(nGZSceneGraph::cICompositionTreeNode *node)
{
    mSceneNode = node;
}

// folded 0x149d00
nGZSceneGraph::cICompositionTreeNode *cTSNHoodOccupant::GetSceneNode()
{
    return mSceneNode;
}

// folded 0x6c6b0
cITSProductNeighborhoodObject *cTSNHoodOccupant::GetCatalogResource()
{
    return nullptr;
}

// folded 0x144910
bool cTSNHoodOccupant::GetProductFlag()
{
    return true;
}

// 0x55a840
bool cTSNHoodOccupant::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint8(kVersion);
    stream->SetFloat32(mPosition[0]);
    stream->SetFloat32(mPosition[1]);
    stream->SetFloat32(mPosition[2]);
    stream->SetFloat32(mBoundsMin[0]);
    stream->SetFloat32(mBoundsMin[1]);
    stream->SetFloat32(mBoundsMax[0]);
    stream->SetFloat32(mBoundsMax[1]);
    return true;
}

// 0x55a0a0
bool cTSNHoodOccupant::Read(ifaces::cIGZIStream *stream)
{
    uint8_t version = 0;
    stream->GetUint8(&version);
    stream->GetFloat32(&mPosition[0]);
    stream->GetFloat32(&mPosition[1]);
    stream->GetFloat32(&mPosition[2]);
    stream->GetFloat32(&mBoundsMin[0]);
    stream->GetFloat32(&mBoundsMin[1]);
    stream->GetFloat32(&mBoundsMax[0]);
    stream->GetFloat32(&mBoundsMax[1]);
    if (version < kVersion) InvalidateBounds();
    return true;
}

// ---- cTSNHoodModelOccupantBase -------------------------------------------------------------------------------------

// 0x558da0
template <class Face>
void cTSNHoodModelOccupantBase<Face>::ComputeBounds(float *outMin, float *outMax)
{
    nGZSceneGraph::cBoundBox box{};
    if (mProduct && ComputeProductTransformedBounds(mProduct, &box, mPosition, mRotation)) {
        outMin[0] = box.mMin[0];
        outMin[1] = box.mMin[1];
        outMax[0] = box.mMax[0];
        outMax[1] = box.mMax[1];
        return;
    }
    outMin[0] = mPosition[0];
    outMin[1] = mPosition[1];
    outMax[0] = mPosition[0] + kDefaultExtent;
    outMax[1] = mPosition[1] + kDefaultExtent;
}

// 0x55a590
template <class Face>
void cTSNHoodModelOccupantBase<Face>::SetProduct(cITSProductNeighborhoodObject *product)
{
    cITSProductNeighborhoodObject *const old = mProduct;
    if (product != old) {
        if (product) product->AddRef();
        mProduct = product;
        if (old) old->Release();
    }
}

// 0x5597e0
template <class Face>
bool cTSNHoodModelOccupantBase<Face>::GetModelName(cIGZString *outName)
{
    if (!mProduct) return false;
    outName->Copy(*mProduct->GetModelName());
    return true;
}

// 0x55a770
template <class Face>
void cTSNHoodModelOccupantBase<Face>::SetRotation(float degrees)
{
    if (degrees != mRotation) {
        mRotation = degrees;
        InvalidateBounds();
    }
}

// 0x559840
template <class Face>
float cTSNHoodModelOccupantBase<Face>::GetHeight()
{
    if (mProduct) {
        float height = mProduct->GetHeight();
        if (height >= 0.0f) return height;
        if (ComputeProductHeight(mProduct, &height)) mProduct->SetHeight(height);
        if (height >= 0.0f) return height;
    }
    return kDefaultHeight;
}

template class cTSNHoodModelOccupantBase<cITSNHoodFloraOccupant>;
template class cTSNHoodModelOccupantBase<cITSNHoodPropOccupant>;

// ---- cTSNHoodFloraOccupant -----------------------------------------------------------------------------------------

cTSNHoodFloraOccupant::cTSNHoodFloraOccupant() = default;
cTSNHoodFloraOccupant::~cTSNHoodFloraOccupant() = default;

// 0x559d70 (thunk 0x559db9)
bool cTSNHoodFloraOccupant::QueryInterface(uint32_t riid, void **out)
{
    if (riid == cITSNHoodFloraOccupant::kIid) {
        *out = static_cast<cITSNHoodFloraOccupant *>(this);
        AddRef();
        return true;
    }
    return cTSNHoodOccupant::QueryInterface(riid, out);
}

// 0x55a7d0 (thunk 0x55a82d)
bool cTSNHoodFloraOccupant::Write(ifaces::cIGZOStream *stream)
{
    cTSNHoodOccupant::Write(stream);
    stream->SetUint8(kVersion);
    stream->SetFloat32(mRotation);
    stream->SetUint32(mProduct ? mProduct->GetKey() : 0u);
    return true;
}

// 0x559f50
bool cTSNHoodFloraOccupant::Read(ifaces::cIGZIStream *stream, uint32_t subVersion)
{
    uint8_t version = static_cast<uint8_t>(subVersion);
    if (version < 6) {
        stream->GetFloat32(&mPosition[0]);
        stream->GetFloat32(&mPosition[1]);
        stream->GetFloat32(&mPosition[2]);
    } else {
        cTSNHoodOccupant::Read(stream);
        stream->GetUint8(&version);
    }

    if (version < 7) {
        mRotation = 0.0f;
    } else {
        stream->GetFloat32(&mRotation);
    }

    if (version > 7) {
        uint32_t guid = 0;
        stream->GetUint32(&guid);
        SetProduct(FindProductByGuid(guid));
    }

    if (version < 3) {
        mPosition[0] *= kLegacyPositionScale;
        mPosition[1] *= kLegacyPositionScale;
    }
    if (version < 6) {
        if (version > 3) {
            // Legacy v4-v5 records carried four trailing int32 fields (old tile bounds); read and discarded.
            int32_t discarded[4] = {};
            stream->GetSint32(&discarded[0]);
            stream->GetSint32(&discarded[1]);
            stream->GetSint32(&discarded[2]);
            stream->GetSint32(&discarded[3]);
        }
        InvalidateBounds();
    }
    return true;
}

// ---- cTSNHoodPropOccupant ------------------------------------------------------------------------------------------

cTSNHoodPropOccupant::cTSNHoodPropOccupant() = default;
cTSNHoodPropOccupant::~cTSNHoodPropOccupant() = default;

// 0x559e00 (thunk 0x559e49)
bool cTSNHoodPropOccupant::QueryInterface(uint32_t riid, void **out)
{
    if (riid == cITSNHoodPropOccupant::kIid) {
        *out = static_cast<cITSNHoodPropOccupant *>(this);
        AddRef();
        return true;
    }
    return cTSNHoodOccupant::QueryInterface(riid, out);
}

// 0x55a8e0 (thunk 0x55a938)
bool cTSNHoodPropOccupant::Write(ifaces::cIGZOStream *stream)
{
    cTSNHoodOccupant::Write(stream);
    stream->SetUint8(kVersion);
    stream->SetUint32(mProduct ? mProduct->GetKey() : 0u);
    stream->SetFloat32(mRotation);
    return true;
}

// 0x55a120
bool cTSNHoodPropOccupant::Read(ifaces::cIGZIStream *stream, uint32_t subVersion)
{
    uint8_t version = static_cast<uint8_t>(subVersion);
    if (version < 7) {
        nGZCompGeom::Vec3 pos{};
        nGZCompGeom::ReadVec3(stream, &pos);
        mPosition[0] = pos.x;
        mPosition[1] = pos.y;
        mPosition[2] = pos.z;
    } else {
        cTSNHoodOccupant::Read(stream);
        stream->GetUint8(&version);
    }

    if (version > 7) {
        uint32_t guid = 0;
        stream->GetUint32(&guid);
        SetProduct(FindProductByGuid(guid));
    }

    stream->GetFloat32(&mRotation);

    if (version < 3) {
        mPosition[0] *= kLegacyPositionScale;
        mPosition[1] *= kLegacyPositionScale;
    }
    if (version < 7) {
        if (version > 3) {
            // Legacy v4-v6 records carried four trailing int32 fields (old tile bounds); read and discarded.
            int32_t discarded[4] = {};
            stream->GetSint32(&discarded[0]);
            stream->GetSint32(&discarded[1]);
            stream->GetSint32(&discarded[2]);
            stream->GetSint32(&discarded[3]);
        }
        InvalidateBounds();
    }
    return true;
}

// ---- Hook adapters -------------------------------------------------------------------------------------------------

void __fastcall cTSNHoodOccupantAdapters::Destruct(Self *self, void *)
{
    self->cTSNHoodOccupant::~cTSNHoodOccupant();
}

cTSNHoodOccupant *__fastcall cTSNHoodOccupantAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSNHoodOccupant::~cTSNHoodOccupant();
    if (flags & 1u) ::operator delete(self, sizeof(Self));
    return self;
}

bool __fastcall cTSNHoodOccupantAdapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    return self->cTSNHoodOccupant::QueryInterface(riid, out);
}

uint32_t __fastcall cTSNHoodOccupantAdapters::Release(Self *self, void *)
{
    return self->cTSNHoodOccupant::Release();
}

void __fastcall cTSNHoodOccupantAdapters::SetPosition(Self *self, void *, const float *pos)
{
    self->cTSNHoodOccupant::SetPosition(pos);
}

void __fastcall cTSNHoodOccupantAdapters::GetPosition(Self *self, void *, float *outPos)
{
    self->cTSNHoodOccupant::GetPosition(outPos);
}

void __fastcall cTSNHoodOccupantAdapters::GetBounds(Self *self, void *, float *outMin, float *outMax)
{
    self->cTSNHoodOccupant::GetBounds(outMin, outMax);
}

void __fastcall cTSNHoodOccupantAdapters::GetTileBounds(Self *self, void *, int32_t *outBounds)
{
    self->cTSNHoodOccupant::GetTileBounds(outBounds);
}

bool __fastcall cTSNHoodOccupantAdapters::IntersectsBounds(Self *self, void *, const float *minPt, const float *maxPt)
{
    return self->cTSNHoodOccupant::IntersectsBounds(minPt, maxPt);
}

bool __fastcall cTSNHoodOccupantAdapters::Write(Self *self, void *, ifaces::cIGZOStream *stream)
{
    return self->cTSNHoodOccupant::Write(stream);
}

bool __fastcall cTSNHoodOccupantAdapters::Read(Self *self, void *, ifaces::cIGZIStream *stream)
{
    return self->cTSNHoodOccupant::Read(stream);
}
