// Neighbourhood road occupants (lane 261216f): cTSNHoodRoadOccupant and cTSNHoodRoadOccupantWithModel.
#include "ts/cTSNHoodRoadOccupant.h"

#include "compgeom/VecStream.h"
#include "gz/cIGZString.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cTSNHoodTerrain.h"

#include <cstring>

namespace {

constexpr float kRoadHeightOffset = 0.4f;     // vertical lift above terrain so road quads avoid z-fighting with ground
constexpr float kLegacyPositionScale = 1.25f; // pre-version-2 XY position rescale factor (old 8-unit tiles to 10-unit)

} // namespace

// ---- cTSNHoodRoadOccupant ------------------------------------------------------------------------------------------

cTSNHoodRoadOccupant::cTSNHoodRoadOccupant() = default;
cTSNHoodRoadOccupant::~cTSNHoodRoadOccupant() = default;

// 0x559e60 (thunk 0x559ea9)
bool cTSNHoodRoadOccupant::QueryInterface(uint32_t riid, void **out)
{
    if (riid == cITSNHoodRoadOccupant::kIid) {
        *out = static_cast<cITSNHoodRoadOccupant *>(this);
        AddRef();
        return true;
    }
    return cTSNHoodOccupant::QueryInterface(riid, out);
}

// 0x55a940 (thunk 0x55aa3a)
bool cTSNHoodRoadOccupant::Write(ifaces::cIGZOStream *stream)
{
    cTSNHoodOccupant::Write(stream);
    stream->SetUint8(kRoadVersion);
    for (const auto &corner : mCorners) {
        nGZCompGeom::WriteVec3(stream, &corner.mPosition);
        nGZCompGeom::WriteVec2(stream, &corner.mUV);
    }
    stream->SetUint32(mRoadType);
    stream->SetUint32(mUnidentified80);
    stream->SetUint8(mUnidentifiedFlags);
    stream->SetUint8(mConnectionMask);
    const uint32_t triCount = static_cast<uint32_t>(mTriangles.size());
    stream->SetUint32(triCount);
    for (const auto &tri : mTriangles) {
        stream->SetUint32(tri.mType);
        for (int i = 0; i < 3; ++i) {
            nGZCompGeom::WriteVec3(stream, &tri.mPositions[i]);
            nGZCompGeom::WriteVec2(stream, &tri.mUVs[i]);
        }
    }
    return true;
}

// 0x558e50
void cTSNHoodRoadOccupant::ComputeBounds(float *outMin, float *outMax)
{
    outMin[0] = mPosition[0];
    outMax[0] = mPosition[0];
    outMin[1] = mPosition[1];
    outMax[1] = mPosition[1];

    auto expand = [outMin, outMax](float x, float y) {
        if (x < outMin[0]) outMin[0] = x;
        if (y < outMin[1]) outMin[1] = y;
        if (x > outMax[0]) outMax[0] = x;
        if (y > outMax[1]) outMax[1] = y;
    };

    for (const auto &corner : mCorners) {
        expand(corner.mPosition.x, corner.mPosition.y);
    }
    for (const auto &tri : mTriangles) {
        for (const auto &v : tri.mPositions) {
            expand(v.x, v.y);
        }
    }
}

// 0x55a730
void cTSNHoodRoadOccupant::SetQuad(const cTSNHoodRoadCorner *corners)
{
    std::memcpy(mCorners, corners, sizeof(mCorners));
}

// 0x5598e0
void cTSNHoodRoadOccupant::GetQuad(cTSNHoodRoadCorner *outCorners)
{
    std::memcpy(outCorners, mCorners, sizeof(mCorners));
}

// 0x55a7a0
void cTSNHoodRoadOccupant::SetOrientation(uint8_t rotation, bool flipped)
{
    // Packed into one byte (bit 7 = flipped, low 7 bits = rotation); callers pass rotation < 128, and the original
    // combines them with `+` rather than `|` so overflow wraps modulo 256.
    mOrientation = static_cast<uint8_t>((static_cast<uint8_t>(flipped) << 7) + rotation);
}

// 0x559930
void cTSNHoodRoadOccupant::GetOrientation(uint8_t *outRotation, bool *outFlipped)
{
    *outRotation = mOrientation & 0x7fu;
    *outFlipped = (mOrientation >> 7) != 0;
}

// 0x55a560
void cTSNHoodRoadOccupant::SetUnidentifiedFlag(bool set)
{
    if (set) {
        mUnidentifiedFlags |= 1u;
    } else {
        mUnidentifiedFlags &= static_cast<uint8_t>(~1u);
    }
}

// 0x558d10
void cTSNHoodRoadOccupant::AddTriangle(const cTSNHoodRoadTriangle *tri)
{
    mTriangles.push_back(*tri);
}

// 0x559340
bool cTSNHoodRoadOccupant::GetTriangle(uint32_t index, cTSNHoodRoadTriangle *outTri)
{
    if (index >= mTriangles.size()) return false;
    *outTri = mTriangles[index];
    return true;
}

// 0x559d40
bool cTSNHoodRoadOccupant::HasRoadConnection(uint32_t side)
{
    const uint8_t bit = static_cast<uint8_t>(1u << (side & 0x1fu));
    return (mConnectionMask & bit) != 0;
}

// 0x559cf0
bool cTSNHoodRoadOccupant::IsIntersection()
{
    bool conn[4] = {};
    for (uint32_t side = 0; side < 4; ++side) {
        conn[side] = HasRoadConnection(side);
    }
    return (conn[0] || conn[2]) && (conn[1] || conn[3]);
}

// 0x5592c0
void cTSNHoodRoadOccupant::SnapToTerrain()
{
    if (cITSNHoodTerrain *terrain = TSGlobals()->GetNeighborhoodTerrain()) {
        for (auto &corner : mCorners) {
            corner.mPosition.z =
                terrain->GetInterpolatedHeight(corner.mPosition.x, corner.mPosition.y) + kRoadHeightOffset;
        }
        mPosition[2] = terrain->GetInterpolatedHeight(mPosition[0], mPosition[1]) + kRoadHeightOffset;
    }
}

// 0x55a250
bool cTSNHoodRoadOccupant::Read(ifaces::cIGZIStream *stream, uint32_t subVersion)
{
    uint8_t version = static_cast<uint8_t>(subVersion);
    if (version > 2) {
        cTSNHoodOccupant::Read(stream);
        stream->GetUint8(&version);
    }
    for (auto &corner : mCorners) {
        nGZCompGeom::ReadVec3(stream, &corner.mPosition);
        nGZCompGeom::ReadVec2(stream, &corner.mUV);
    }
    stream->GetUint32(&mRoadType);
    stream->GetUint32(&mUnidentified80);
    if (version < 3) {
        nGZCompGeom::Vec3 pos{};
        nGZCompGeom::ReadVec3(stream, &pos);
        mPosition[0] = pos.x;
        mPosition[1] = pos.y;
        mPosition[2] = pos.z;
    }
    stream->GetUint8(&mUnidentifiedFlags);
    stream->GetUint8(&mConnectionMask);
    uint32_t triCount = 0;
    stream->GetUint32(&triCount);
    mTriangles.resize(triCount);
    for (uint32_t i = 0; i < triCount; ++i) {
        stream->GetUint32(&mTriangles[i].mType);
        for (int j = 0; j < 3; ++j) {
            nGZCompGeom::ReadVec3(stream, &mTriangles[i].mPositions[j]);
            nGZCompGeom::ReadVec2(stream, &mTriangles[i].mUVs[j]);
        }
    }
    if (version < 2) {
        for (auto &corner : mCorners) {
            corner.mPosition.x *= kLegacyPositionScale;
            corner.mPosition.y *= kLegacyPositionScale;
        }
        mPosition[0] *= kLegacyPositionScale;
        mPosition[1] *= kLegacyPositionScale;
    }
    return true;
}

// 0x559950
void cTSNHoodRoadOccupant::GetConnectedTileCorners(const cTSNHoodRoadTileCoord *tile, cTSNHoodRoadTileCoordVector *out)
{
    out->clear();
    int32_t bounds[4] = {};
    GetTileBounds(bounds);
    const cTSNHoodRoadTileCoord corners[4] = {
        {bounds[0], bounds[1]},
        {bounds[0], bounds[3]},
        {bounds[2], bounds[3]},
        {bounds[2], bounds[1]},
    };

    int match = -1;
    for (int i = 0; i < 4; ++i) {
        if (corners[i].mX == tile->mX && corners[i].mY == tile->mY) {
            match = i;
            break;
        }
    }
    if (match < 0) return;

    const bool hasNS = HasRoadConnection(0) || HasRoadConnection(2);
    const bool hasEW = HasRoadConnection(1) || HasRoadConnection(3);

    if (hasNS && hasEW) {
        for (int i = 0; i < 4; ++i) {
            if (i != match) out->push_back(corners[i]);
        }
        return;
    }
    if (hasNS) {
        // Corner order is 0=(minX,minY), 1=(minX,maxY), 2=(maxX,maxY), 3=(maxX,minY): N/S toggles Y (0<->1, 2<->3).
        static constexpr int kOppositeNS[4] = {1, 0, 3, 2};
        out->push_back(corners[kOppositeNS[match]]);
    } else if (hasEW) {
        // E/W toggles X (0<->3, 1<->2).
        static constexpr int kOppositeEW[4] = {3, 2, 1, 0};
        out->push_back(corners[kOppositeEW[match]]);
    }
}

// ---- cTSNHoodRoadOccupantWithModel ---------------------------------------------------------------------------------

cTSNHoodRoadOccupantWithModel::cTSNHoodRoadOccupantWithModel() = default;
cTSNHoodRoadOccupantWithModel::~cTSNHoodRoadOccupantWithModel() = default;

// 0x559ec0 (thunks 0x559f33, 0x559f3b)
bool cTSNHoodRoadOccupantWithModel::QueryInterface(uint32_t riid, void **out)
{
    if (riid == cITSNHoodRoadOccupantWithModel::kIid) {
        *out = static_cast<cITSNHoodRoadOccupantWithModel *>(this);
        AddRef();
        return true;
    }
    return cTSNHoodRoadOccupant::QueryInterface(riid, out);
}

// 0x55aa50 (thunks 0x55aa98, 0x55aaa0)
bool cTSNHoodRoadOccupantWithModel::Write(ifaces::cIGZOStream *stream)
{
    cTSNHoodRoadOccupant::Write(stream);
    stream->SetUint8(kModelRoadVersion);
    nGZCompGeom::WriteVec3(stream, &mModelPosition);
    nGZCompGeom::WriteRotation(stream, &mModelRotation);
    nGZCompGeom::WriteVec3(stream, &mUnidentifiedB8);
    return true;
}

// 0x55a480 (thunk 0x55a522)
bool cTSNHoodRoadOccupantWithModel::Read(ifaces::cIGZIStream *stream, uint32_t subVersion)
{
    cTSNHoodRoadOccupant::Read(stream, subVersion);
    uint8_t version = static_cast<uint8_t>(subVersion);
    if (version > 2) {
        stream->GetUint8(&version);
    }
    nGZCompGeom::ReadVec3(stream, &mModelPosition);
    nGZCompGeom::ReadRotation(stream, &mModelRotation);
    nGZCompGeom::ReadVec3(stream, &mUnidentifiedB8);
    if (version < 2) {
        mModelPosition.x *= kLegacyPositionScale;
        mModelPosition.y *= kLegacyPositionScale;
        mUnidentifiedB8.x *= kLegacyPositionScale;
        mUnidentifiedB8.y *= kLegacyPositionScale;
    }
    return true;
}

// 0x55a710
void cTSNHoodRoadOccupantWithModel::SetModelPosition(const float *pos)
{
    mModelPosition.x = pos[0];
    mModelPosition.y = pos[1];
    mModelPosition.z = pos[2];
}

// folded 0x5598c0
void cTSNHoodRoadOccupantWithModel::GetModelPosition(float *outPos)
{
    outPos[0] = mModelPosition.x;
    outPos[1] = mModelPosition.y;
    outPos[2] = mModelPosition.z;
}

// 0x559810
void cTSNHoodRoadOccupantWithModel::GetModelName(cIGZString *outName)
{
    outName->Sprintf("%04x-bridge", GetRoadType() >> 16);
}

// folded 0x1f0e70
void cTSNHoodRoadOccupantWithModel::SetModelRotation(const float *quat)
{
    mModelRotation.x = quat[0];
    mModelRotation.y = quat[1];
    mModelRotation.z = quat[2];
    mModelRotation.w = quat[3];
}

// folded 0x147790
void cTSNHoodRoadOccupantWithModel::GetModelRotation(float *outQuat)
{
    outQuat[0] = mModelRotation.x;
    outQuat[1] = mModelRotation.y;
    outQuat[2] = mModelRotation.z;
    outQuat[3] = mModelRotation.w;
}
