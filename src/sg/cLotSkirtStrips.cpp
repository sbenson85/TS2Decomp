// nTSSG::cLotSkirt's strips (lane 261112r, row LT1a3; see sg/cLotSkirt.h): the boundary clip 0x2f8800.
#include "sg/cLotSkirt.h"

#include "sg/cLotSkirtParts.h"

#include "sg/cLotSkirtFloat.h"

#include "gz/cIGZString.h"
#include "ifaces/cILotSkirt.h"
#include "sg/SGUtilities.h" // BindNamedBuilderItems
#include "simantics/ServiceRefVector.h" // ServiceBlockVector
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNHoodTerrain.h"

#include <cfloat>
#include <cstdint>
#include <vector>
#include <xmmintrin.h>

namespace nTSSG {

namespace {

using namespace skirtparts;

constexpr char kBoundaryClipText[] = "lotSkirtBoundaryClip"; // verified 0xdb7428
constexpr float kClipHeight = 200.0f;                        // 0xdb1df0
constexpr uint32_t kSkippedKind = 8;

// int32 arithmetic that wraps, as the original's.
inline int32_t Minus(int32_t a, int32_t b)
{
    return static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
}

// minss a, b: a when a < b, else b (a NaN in either, or equal zeros of either sign, give b). The intrinsic keeps the
// operand order: MSVC is free to swap the operands of a plain ternary.
inline float MinSS(float a, float b)
{
    return _mm_cvtss_f32(_mm_min_ss(_mm_set_ss(a), _mm_set_ss(b)));
}

} // namespace

// 0x2f8800.
bool cLotSkirt::BuildBoundaryClip()
{
    MeshParts parts;
    if (!parts.Make()) return false;
    cIIndexedMeshBuilder *const mesh = parts.mesh;
    mesh->SetGroupName(kFirstSubsetText);

    // ORIGINAL-BUG: without a lot terrain Sample writes nothing (0x2fb310), so the corners are uninitialised locals
    // (0x2f8952-0x2f8991).
    Position corners[4];
    Sample(mSkirtRect[0], mSkirtRect[1], &corners[0].x);
    Sample(mSkirtRect[2], mSkirtRect[1], &corners[1].x);
    Sample(mSkirtRect[2], mSkirtRect[3], &corners[2].x);
    Sample(mSkirtRect[0], mSkirtRect[3], &corners[3].x);
    float lowest = MinSS(corners[0].z, FLT_MAX);
    lowest = MinSS(corners[1].z, lowest);
    lowest = MinSS(corners[2].z, lowest);
    lowest = MinSS(corners[3].z, lowest);
    const float low = lowest - kClipHeight;

    // Each corner low, then high.
    for (const Position &corner : corners) {
        Position vertex{corner.x, corner.y, low};
        mesh->AddPosition(&vertex.x);
        vertex = {corner.x, corner.y, kClipHeight};
        mesh->AddPosition(&vertex.x);
    }
    // One quad per side, from corner k to corner k + 1: low k, low k + 1, high k + 1, high k.
    for (uint32_t k = 0; k < 4; ++k) {
        const uint32_t a = 2 * k, b = (2 * k + 2) % 8;
        mesh->MarkUnknown();
        mesh->AddPositionIndex(a);
        mesh->AddPositionIndex(b);
        mesh->AddPositionIndex(b + 1);
        mesh->AddPositionIndex(a + 1);
        mesh->CommitGroup();
    }

    mesh->Finish();
    cIShape *shape = nullptr;
    MakeObject(kShapeClass, &shape);
    // ORIGINAL-BUG: the shape is not checked (0x2f8c5c): a refused create faults here.
    shape->AddPart(reinterpret_cast<cIGZUnknown *>(parts.node), 0);
    nGZSceneGraph::BindNamedBuilderItems(kBoundaryClipText, reinterpret_cast<cIGZUnknown *>(parts.node),
                                         reinterpret_cast<cIGZUnknown *>(shape));
    cIGZUnknown *const node = AddShapeNode(mRenderGroup, shape); // unchecked node: ORIGINAL-BUG 0x2f8cb9
    if (node) node->Release();
    shape->Release();
    parts.Release();
    return true;
}

// 0x2f9cc0.
bool cLotSkirt::BuildLotsMesh(cIGZString *name, const LotEntryMap *lots, TileSet *tiles, void **out)
{
    MeshParts parts;
    if (!parts.Make()) return false;
    cIIndexedMeshBuilder *const mesh = parts.mesh;
    mesh->SetGroupName(kFirstSubsetText);
    {
        static_cast<cITSNHoodTerrain *>(mSkirtTerrain)->UpdateNormals(false);
        const float level = static_cast<cITSLotInfo *>(mLotTerrain)->GetElevation();
        std::vector<uint32_t> positionIndices, normalIndices;
        int32_t positionBase = 0, normalBase = 0;
        Position origin;
        Sample(mSkirtRect[0], mSkirtRect[1], &origin.x);
        // The tile rectangle's size, read once here (the grid loop re-reads only its minimum and the heights).
        const int32_t width = Minus(mMaxX, Minus(mMinX, 1)), depth = Minus(mMaxZ, Minus(mMinZ, 1));

        // These live across the lots and the grid (a callee that writes nothing leaves the previous lot's or point's).
        int32_t rect[4], point[2], wx, wz;
        // The grid's size starts at zero and is kept across the lots too (a slot 5 that writes nothing leaves them).
        int32_t aSigned = 0, bSigned = 0;
        for (const auto &[id, entry] : *lots) {
            auto *const lot = static_cast<cITSLotInfo *>(entry.refs[0].Get());
            if (static_cast<cITSBaseLotInfo *>(lot->GetBaseLotInfo())->GetLotType() == kSkippedKind) continue;
            if (!BuildMesh(&entry, mesh, &origin.x, &positionIndices, &normalIndices, &positionBase, &normalBase))
                continue;

            // The lot's tiles are no longer the skirt's flagged ones.
            lot->GetInnerBounds(rect);
            for (int32_t z = rect[1]; z < rect[3]; ++z)
                for (int32_t x = rect[0]; x < rect[2]; ++x) tiles->erase({x, z});

            // The lot's height grid into the skirt's heights.
            auto *const info = static_cast<cITSBaseLotInfo *>(lot->GetBaseLotInfo());
            const float lotHeight = lot->GetElevation();
            int32_t gridOrigin[2];
            LotGridOrigin(gridOrigin, lot);
            const uint8_t orientation = lot->GetRelativeRotation();
            // ServiceBlockVector matches LotHeightVector's 3-pointer layout; kept for the FreeBlock test stand-in.
            ServiceBlockVector grid{};
            if (info->GetHeights(reinterpret_cast<LotHeightVector *>(&grid))) {
                info->GetSize(&aSigned, &bSigned);
                const uint32_t a = static_cast<uint32_t>(aSigned), b = static_cast<uint32_t>(bSigned);
                const auto *const heights = static_cast<const float *>(grid.mFirst);
                const int32_t count = static_cast<int32_t>(static_cast<const float *>(grid.mLast) - heights);
                // ORIGINAL-BUG: the loops run to a and b inclusive, unsigned (0x2fa19b / 0x2fa1a5): a size of -1 with an
                // empty grid (0 x anything matches) walks far past the block.
                if (count == static_cast<int32_t>((a + 1) * (b + 1))) {
                    for (uint32_t z = 0; z <= b; ++z) {
                        for (uint32_t x = 0; x <= a; ++x) {
                            const float v = skirt_float::Add(lotHeight, heights[(a + 1) * z + x]);
                            // ORIGINAL-BUG: an orientation above 3 writes no point (0x2fc280), and the cILotSkirt's
                            // slot 14 (0x2fc310) writes nothing without a lot size (+0xdc): the previous values stay
                            // (uninitialised for the first).
                            RotateLotPoint(orientation, static_cast<int32_t>(x), static_cast<int32_t>(z), gridOrigin[0],
                                           gridOrigin[1], point);
                            As<ifaces::cILotSkirt>(static_cast<cILotSkirt *>(this))
                                ->LotToWorldTile(point[0], point[1], &wx, &wz);
                            const int32_t dz = Minus(wz, mMinZ), dx = Minus(wx, mMinX);
                            const int32_t index = static_cast<int32_t>(static_cast<uint32_t>(dz) *
                                                                           static_cast<uint32_t>(width) +
                                                                       static_cast<uint32_t>(dx));
                            if (dx >= 0 && dx < width && dz >= 0 && dz < depth && index >= 0 &&
                                static_cast<uint32_t>(index) < static_cast<uint32_t>(mHeightsEnd - mHeightsBegin))
                                mHeightsBegin[index] = v - level;
                        }
                    }
                }
            }
            grid.FreeBlock();
        }

        // A triangle per three indices: every attribute by the position index but the normal.
        // ORIGINAL-BUG: the count is rounded up (0x2fa251), so a count that is not a multiple of three reads past both
        // lists' ends; the normal list is read at the position list's indices whatever its own length.
        const uint32_t count = static_cast<uint32_t>(positionIndices.size());
        if (count) {
            const uint32_t *const positions = positionIndices.data();
            const uint32_t *const normals = normalIndices.data();
            const uint32_t triangles = (count - 1) / 3 + 1;
            for (uint32_t t = 0; t < triangles; ++t) {
                mesh->MarkUnknown();
                for (uint32_t k = 0; k < 3; ++k) {
                    const uint32_t p = positions[3 * t + k], n = normals[3 * t + k];
                    mesh->AddPositionIndex(p);
                    mesh->AddNormalIndex(n);
                    mesh->AddColourIndex(p, 0);
                    mesh->AddTexCoordIndex(p, 0);
                    mesh->AddTexCoordIndex(p, 1);
                    mesh->AddTexCoordIndex(p, 2);
                }
                mesh->CommitGroup();
            }
        }
        mesh->Finish();

        cIShape *shape = nullptr;
        MakeObject(kShapeClass, &shape);
        // ORIGINAL-BUG: the shape is not checked (0x2fa324): a refused create faults here.
        shape->AddPart(reinterpret_cast<cIGZUnknown *>(parts.node), 0);
        nGZSceneGraph::BindNamedBuilderItems(name->ToChar(), reinterpret_cast<cIGZUnknown *>(parts.node),
                                             reinterpret_cast<cIGZUnknown *>(shape));
        cIGZUnknown *const node = AddShapeNode(mRenderGroup, shape); // unchecked node: ORIGINAL-BUG 0x2fa385
        node->QueryInterface(kShapeRefIid, out);
        if (node) node->Release();
        shape->Release();
    } // the normal indices, then the position indices, freed before the parts are released
    parts.Release();
    return true;
}

} // namespace nTSSG
