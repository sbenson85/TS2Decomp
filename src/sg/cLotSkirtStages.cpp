// nTSSG::cLotSkirt's build stages (lane 261112q, row LT1a2b; see sg/cLotSkirt.h): the triangle normal 0x2a5900, the
// material setup 0x2fbb40, and the tile and road meshes 0x2f9730 / 0x2fa4c0.
#include "sg/cLotSkirt.h"

#include "sg/cLotSkirtFloat.h"
#include "sg/cLotSkirtParts.h"

#include "gz/cIGZCOM.h"
#include "gz/cIGZString.h"
#include "misc/UtilitiesE.h"  // GetCachedQueriedObject
#include "rz/GameAllocator.h"
#include "rz/StaticGetters.h" // GZCOM
#include "sg/SGUtilities.h"   // BindNamedBuilderItems
#include "sg/cBoundingVolumeBuilder.h"
#include "sg/cGeometryNode.h"
#include "sg/cIndexedMeshBuilder.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cShape.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNHoodTerrain.h"
#include "world/WorldService.h"

#include <cmath>
#include <cstring>
#include <string>
#include <vector>

namespace nTSSG {

using skirt_float::Add;
using skirt_float::Mul;

namespace {

using namespace skirtparts;

constexpr float kVertexColour[4] = {1.0f, 1.0f, 1.0f, 1.0f}; // verified 0xdb09d0; red is replaced by the edge weight

// The material's pieces (0x2fbb40).
constexpr uint32_t kMaterialClass = 0x49596978;
constexpr uint32_t kMaterialIid = 0x49596972;
// Verified read-only after startup (0xffef00, StaticInitRZStrings entry 187): only read by 0x2fbb40, never written.
constexpr char kMaterialPrefix[] = "lotSkirt_Plain";
constexpr char kMaterialDefinition[] = "LotSkirtMaterialDefinition"; // verified 0xdae8a8
constexpr char kSurfaceTexture[] = "surfaceTexture";                 // verified 0xdb74f0

// The road mesh's pieces (0x2fa4c0).
constexpr uint32_t kRoadTriangles[2][3] = {{0u, 3u, 1u}, {3u, 2u, 1u}}; // verified 0xdb7470
constexpr int32_t kRoadCornerDx[4] = {0, 0, 1, 1};                      // verified 0xdb7488
constexpr int32_t kRoadCornerDz[4] = {0, 1, 1, 0};                      // verified 0xdb7498
constexpr char kRoadGroupFormat[] = "lotSkirtRoad_%s_%08x";             // verified 0xdb74a8

} // namespace

// 0x2a5900.
void __cdecl TriangleNormal(float *out, const float *a, const float *b, const float *c)
{
    // The edges from a, the subtractions in this order (a NaN minuend's payload wins).
    const float ux = b[0] - a[0], uy = b[1] - a[1], uz = b[2] - a[2];
    const float vx = c[0] - a[0], vy = c[1] - a[1], vz = c[2] - a[2];
    // The cross product, each product with the original's first operand (Mul keeps a NaN first operand's payload).
    const float nx = Mul(uy, vz) - Mul(vy, uz);
    const float ny = Mul(uz, vx) - Mul(ux, vz);
    const float nz = Mul(ux, vy) - Mul(uy, vx);
    const float squared = Add(Add(Mul(ny, ny), Mul(nx, nx)), Mul(nz, nz));
    const float length = static_cast<float>(std::sqrt(static_cast<double>(squared)));
    const float scale = 1.0f / length;
    out[0] = Mul(scale, nx);
    out[1] = Mul(scale, ny);
    out[2] = Mul(scale, nz);
}

// 0x2f9730.
bool cLotSkirt::BuildTileMesh(const SkirtVectorSpan *tiles, cIGZString *name, void **out)
{
    MeshParts parts;
    if (!parts.Make()) return false;
    cIIndexedMeshBuilder *const mesh = parts.mesh;
    mesh->SetGroupName(kFirstSubsetText);
    static_cast<cITSNHoodTerrain *>(mSkirtTerrain)->UpdateNormals(false);

    // A tile's two triangles by its lower corner's vertex: the rectangle's rows are `width` vertices apart.
    const uint32_t width = static_cast<uint32_t>(mSkirtRect[2] - mSkirtRect[0]) + 1u;
    const uint32_t triangles[2][3] = {{0u, 1u, width}, {1u, width + 1u, width}};
    float colour[4];
    std::memcpy(colour, kVertexColour, sizeof(colour));

    // The vertices, one per rectangle corner. The outs live across the loop (each callee writes its own every time).
    Position position;
    cTSNHoodTerrainVec3 normal;
    float plane[2], shallow[2], deep[2];
    for (int32_t z = mSkirtRect[1]; z <= mSkirtRect[3]; ++z) {
        for (int32_t x = mSkirtRect[0]; x <= mSkirtRect[2]; ++x) {
            // ORIGINAL-BUG: without a lot terrain Sample writes nothing (0x2fb310), so the first vertex's position is
            // the uninitialised local (0x2f98f0 / 0x2f9906) and later ones the previous vertex's.
            Sample(x, z, &position.x);
            mesh->AddPosition(&position.x);
            colour[0] = EdgeWeight(x, z);
            mesh->AddColour(colour, 0);
            static_cast<cITSNHoodTerrain *>(mSkirtTerrain)
                ->GetVertexNormal(static_cast<uint32_t>(x), static_cast<uint32_t>(z), &normal);
            mesh->AddNormal(&normal.x);
            plane[0] = static_cast<float>(x - mSkirtRect[0]);
            plane[1] = static_cast<float>(z - mSkirtRect[1]);
            mesh->AddTexCoord(plane, 0);
            ShallowWeights(position, shallow, x, z);
            mesh->AddTexCoord(shallow, 1);
            DeepWeights(position, deep, x, z);
            mesh->AddTexCoord(deep, 2);
        }
    }

    // Each tile's two triangles, every attribute indexed by the same vertex.
    const Tile *const end = static_cast<const Tile *>(tiles->mEnd);
    for (const Tile *tile = static_cast<const Tile *>(tiles->mBegin); tile != end; ++tile) {
        const uint32_t base = (static_cast<uint32_t>(tile->z) - static_cast<uint32_t>(mSkirtRect[1])) * width -
                              static_cast<uint32_t>(mSkirtRect[0]) + static_cast<uint32_t>(tile->x);
        for (const uint32_t(&triangle)[3] : triangles) {
            const uint32_t a = triangle[0] + base, b = triangle[1] + base, c = triangle[2] + base;
            mesh->MarkUnknown();
            mesh->AddPositionIndex(a);
            mesh->AddPositionIndex(b);
            mesh->AddPositionIndex(c);
            mesh->AddColourIndex(a, 0);
            mesh->AddColourIndex(b, 0);
            mesh->AddColourIndex(c, 0);
            mesh->AddNormalIndex(a);
            mesh->AddNormalIndex(b);
            mesh->AddNormalIndex(c);
            for (uint32_t set = 0; set < 3; ++set) {
                mesh->AddTexCoordIndex(a, set);
                mesh->AddTexCoordIndex(b, set);
                mesh->AddTexCoordIndex(c, set);
            }
            mesh->CommitGroup();
        }
    }

    mesh->Finish();
    cIShape *shape = nullptr;
    MakeObject(kShapeClass, &shape);
    // ORIGINAL-BUG: the shape is not checked (0x2f9bab): a refused create faults here.
    shape->AddPart(reinterpret_cast<cIGZUnknown *>(parts.node), 0);
    nGZSceneGraph::BindNamedBuilderItems(name->ToChar(), reinterpret_cast<cIGZUnknown *>(parts.node),
                                         reinterpret_cast<cIGZUnknown *>(shape));
    cIGZUnknown *node = AddShapeNode(mRenderGroup, shape);
    node->QueryInterface(kShapeRefIid, out);
    node->Release();
    shape->Release();
    parts.Release();
    return true;
}

// 0x2fbb40.
void cLotSkirt::SetUpMaterial()
{
    auto *const manager = static_cast<nGZSceneGraph::cIMaterialManager *>(GetCachedQueriedObject());
    void *materialRaw = nullptr;
    GZCOM()->GetClassObject(kMaterialClass, kMaterialIid, &materialRaw);
    auto *const material = static_cast<nGZSceneGraph::cIMaterialDefinition *>(materialRaw);
    {
        // The texture name, a copy of the lot terrain's (its length asked first, then its characters).
        auto *const lotTexture =
            reinterpret_cast<cIGZString *>(static_cast<cITSLotInfo *>(mLotTerrain)->GetDescription());
        const uint32_t length = lotTexture->Strlen();
        const char *const characters = lotTexture->Data();
        nGZSceneGraph::indexedmesh::HeldString texture;
        std::string &text = texture.value.mString;
        text.assign(characters, length);
        if (text.empty()) {
            // The skirt terrain's kinds for the block at +0x24 (a vector through the allocator service, freed after).
            TerrainTypeIdVector kinds;
            static_cast<cITSNHoodTerrain *>(mSkirtTerrain)
                ->GetRectTypeWeights(reinterpret_cast<const uint32_t *>(&mLotBlock[0]), &kinds, 1u);
            if (!kinds.empty()) {
                // The kind goes as a byte: the original pushes a dword whose upper three bytes are stale stack
                // (0x2fbc43 / 0x2fbc49); the callee reads the byte.
                static_cast<cITSNHoodTerrain *>(mSkirtTerrain)
                    ->GetTypeAltName(kinds[0], reinterpret_cast<cIGZString *>(&texture.value));
                static_cast<cITSLotInfo *>(mLotTerrain)->SetDescription(&texture.value);
            }
        }
        if (text.empty()) {
            nTSWorld::cIWorldTerrain *const textures = worldsvc::CachedWorldDB()->GetTerrain();
            textures->GetBasePaintName(*reinterpret_cast<cIGZString *>(&texture.value));
        }
        {
            const std::string joined = std::string(kMaterialPrefix) + text;
            mPlainMaterial.mString = joined;
        }
        // ORIGINAL-BUG: the material is not checked (0x2fbe46): a refused create faults here.
        material->SetMaterialName(mPlainMaterial.mString.c_str());
        material->SetMaterialType(kMaterialDefinition);
        material->SetProperty(kSurfaceTexture, text.c_str());
        if (manager) manager->AddMaterial(static_cast<cIGZUnknown *>(material), 0u);
        mFlaggedMaterial.mString = mPlainMaterial.mString;
    } // the texture name destroyed before the material is released
    if (material) static_cast<cIGZUnknown *>(material)->Release();
}

// 0x2fa4c0.
bool cLotSkirt::BuildRoadMesh()
{
    float colour[4];
    std::memcpy(colour, kVertexColour, sizeof(colour));
    MeshParts parts;
    if (!parts.Make()) return false;
    cIIndexedMeshBuilder *const mesh = parts.mesh;
    bool built = false;
    {
        // Each road tile's four corners: the sample (also kept for the normals), the edge weight as red, the tile's
        // texture coordinates for the corner.
        const RoadTile *const begin = static_cast<const RoadTile *>(mRoadTiles.mBegin);
        const RoadTile *const end = static_cast<const RoadTile *>(mRoadTiles.mEnd);
        Position corners[4];
        std::vector<Position> positions;
        for (const RoadTile *tile = begin; tile != end; ++tile) {
            for (uint32_t k = 0; k < 4; ++k) {
                const int32_t x = tile->x + kRoadCornerDx[k], z = tile->z + kRoadCornerDz[k];
                // ORIGINAL-BUG: without a lot terrain Sample writes nothing (0x2fb310), so the first tile's corners
                // are uninitialised locals (0x2fa67d / 0x2fa68a) and later ones the previous tile's.
                Sample(x, z, &corners[k].x);
                mesh->AddPosition(&corners[k].x);
                positions.push_back(corners[k]);
                colour[0] = EdgeWeight(x, z);
                mesh->AddColour(colour, 0);
                mesh->AddTexCoord(&tile->uv[2 * k], 0);
            }
        }

        // Each tile's two triangles (the corner table), a group named for the material and the key whenever the key
        // changes from the previous tile's (the first tile's too unless its key is 0); one face normal per triangle.
        std::vector<nGZSceneGraph::indexedmesh::HeldString> names;
        uint32_t lastKey = 0, base = 0, normalIndex = 0;
        float normal[3];
        for (const RoadTile *tile = begin; tile != end; ++tile, base += 4) {
            if (tile->key != lastKey) {
                nGZSceneGraph::indexedmesh::HeldString name;
                name.value.Sprintf(kRoadGroupFormat, reinterpret_cast<cIGZString *>(&mRoadMaterial)->ToChar(),
                                   tile->key);
                mesh->SetGroupName(name.value.mString.c_str());
                names.push_back(name);
                lastKey = tile->key;
            }
            for (uint32_t t = 0; t < 2; ++t) {
                const uint32_t a = kRoadTriangles[t][0] + base, b = kRoadTriangles[t][1] + base,
                               c = kRoadTriangles[t][2] + base;
                TriangleNormal(normal, &positions.data()[a].x, &positions.data()[b].x, &positions.data()[c].x);
                mesh->AddNormal(normal);
                mesh->MarkUnknown();
                mesh->AddPositionIndex(a);
                mesh->AddPositionIndex(b);
                mesh->AddPositionIndex(c);
                mesh->AddColourIndex(a, 0);
                mesh->AddColourIndex(b, 0);
                mesh->AddColourIndex(c, 0);
                mesh->AddNormalIndex(normalIndex);
                mesh->AddNormalIndex(normalIndex);
                mesh->AddNormalIndex(normalIndex);
                mesh->AddTexCoordIndex(a, 0);
                mesh->AddTexCoordIndex(b, 0);
                mesh->AddTexCoordIndex(c, 0);
                mesh->CommitGroup();
                ++normalIndex;
            }
        }

        mesh->Finish();
        cIShape *shape = nullptr;
        MakeObject(kShapeClass, &shape);
        if (shape) {
            shape->AddPart(reinterpret_cast<cIGZUnknown *>(parts.node), 0);
            // Each group's material is the group's own name (each text asked through the string's vtable).
            for (nGZSceneGraph::indexedmesh::HeldString &name : names) {
                const char *const subset = reinterpret_cast<cIGZString *>(&name.value)->ToChar();
                const char *const materialName = reinterpret_cast<cIGZString *>(&name.value)->ToChar();
                shape->BindMaterial(materialName, subset);
            }
            cIGZUnknown *const node = AddShapeNode(mRenderGroup, shape); // unchecked node: ORIGINAL-BUG 0x2faa76
            built = true;
            if (node) node->Release();
            shape->Release();
        }
    } // the names, then the positions, freed before the parts are released
    parts.Release();
    return built;
}

} // namespace nTSSG
