// nTSSG::cNHoodTerrainGeometryBuilder (lane 261212l): see the header.
#include "sg/cNHoodTerrainGeometryBuilder.h"

#include "game/vtable.h"
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"
#include "rz/cRZString.h"
#include "sg/cGeometryDataContainerClass.h"

#include <algorithm>
#include <cstddef>
#include <new>

namespace nTSSG {

static_assert(sizeof(cNHoodTerrainGeometryBuilder) == 0x24, "cNHoodTerrainGeometryBuilder size (cNHoodTerrain allocates 0x24)");
static_assert(offsetof(cNHoodTerrainGeometryBuilder, mLevel) == 0x14, "level");
static_assert(offsetof(cNHoodTerrainGeometryBuilder, mTerrain) == 0x18, "terrain");

static_assert(sizeof(cNHoodTerrainSubset) == 0x60, "cNHoodTerrain::cSubset size");
static_assert(offsetof(cNHoodTerrainSubset, mName) == 0x08, "subset name");
static_assert(offsetof(cNHoodTerrainSubset, mMaterialName) == 0x28, "subset second name");
static_assert(offsetof(cNHoodTerrainSubset, mTriangles) == 0x48, "subset triangles");
static_assert(offsetof(cNHoodTerrainSubset, mIndices) == 0x54, "subset indices");

static_assert(offsetof(cNHoodTerrainGeometry, mLevelSubsetCount) == 0x40, "terrain level subset count");
static_assert(offsetof(cNHoodTerrainGeometry, mPositions) == 0x78, "terrain positions");
static_assert(offsetof(cNHoodTerrainGeometry, mNormals) == 0x84, "terrain normals");
static_assert(offsetof(cNHoodTerrainGeometry, mTexCoords) == 0x90, "terrain texture coordinates");
static_assert(offsetof(cNHoodTerrainGeometry, mSubsets) == 0x9c, "terrain subsets");
static_assert(offsetof(cNHoodTerrainGeometry, mLevelSubsets) == 0xc8, "terrain per-level subset lists");
static_assert(offsetof(cNHoodTerrainGeometry, mSubsetMap) == 0xec, "terrain subset map");
static_assert(sizeof(std::unordered_map<int32_t, uint16_t>) == 0x20, "the subset map (MSVC's _Hash: list head at +4)");

namespace {

constexpr uint32_t kPositionIdentity = 0x5b830781; // the vertex positions element
constexpr uint32_t kNormalIdentity = 0x3b83078b;   // the vertex normals element
constexpr uint32_t kTexCoordIdentity = 0xbb8307ab; // the texture coordinates element
constexpr uint32_t kTriangleList = 2;               // the groups' primitive type

// The element data call the original makes for each vertex list: its count, its data (null when empty), its bytes.
template <typename T> void SetVertexElement(nGZSceneGraph::cIGeometryDataContainer *container, uint32_t index,
                                            const std::vector<T> &values)
{
    const uint32_t count = static_cast<uint32_t>(values.size());
    container->SetElementData(index, count, values.empty() ? nullptr : values.data(),
                              count * static_cast<uint32_t>(sizeof(T)), nullptr, 0);
}

} // namespace

// 0x3baf20 (ret 0xc, mostDerived): cGeometryBuilder's constructor, the level and the terrain stored, the terrain counted.
cNHoodTerrainGeometryBuilder::cNHoodTerrainGeometryBuilder(uint32_t level, cIGZUnknown *terrain)
    : mLevel(level), mTerrain(terrain)
{
    if (mTerrain) mTerrain->AddRef();
}

// 0x3bafb0: the terrain released, then cGeometryBuilder's destructor.
cNHoodTerrainGeometryBuilder::~cNHoodTerrainGeometryBuilder()
{
    if (mTerrain) mTerrain->Release();
}

// shared_vf_3b7bd0 (ret 4): one body folded across unrelated classes, the builders' and extensions' identical Reads
// (cWaterGeometryBuilder, cCompactorBuilder, cProcessDeformationsBuilder, cAnimManager, the channel types). Its record
// (any version), the base's Read; the record's name released last.
void cNHoodTerrainGeometryBuilder::Read(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info;
    reader->ReadTypeInfo(&info);
    cGeometryBuilder::Read(reader);
    if (info.mName) info.mName->Release();
}

// 0x3bb460 (hidden out): {"cNHoodTerrainGeometryBuilder_<level>" (a new cRZString, formatted, counted once), the class
// id, version 1}. (Its operator new throws on failure, so the original's null branch is dead.)
cPersistTypeInfo cNHoodTerrainGeometryBuilder::GetTypeInfo()
{
    cRZString *const name = ::new cRZString;
    name->Sprintf("cNHoodTerrainGeometryBuilder_%d", mLevel);
    name->AddRef();
    cPersistTypeInfo info;
    info.mName = name;
    info.mTypeId = kClassId;
    info.mVersion = kVersion;
    return info;
}

// 0x3bb4e0 (ret 4): its record (0x3bb460 directly), its name released, then cGeometryBuilder's Write.
void cNHoodTerrainGeometryBuilder::Write(ifaces::cIGZPersistWriter *writer)
{
    cPersistTypeInfo info = cNHoodTerrainGeometryBuilder::GetTypeInfo();
    writer->WriteTypeInfo(&info);
    if (info.mName) info.mName->Release();
    cGeometryBuilder::Write(writer);
}

// 0x3bb070 (through the thunk 0x3bb061).
const char *cNHoodTerrainGeometryBuilder::GetName() { return "NHoodTerrainGeometryBuilder"; }

const cNHoodTerrainGeometry &cNHoodTerrainGeometryBuilder::Terrain() const
{
    return *As<cNHoodTerrainGeometry>(mTerrain);
}

// Build's subset list: levels 0..2 walk their own list (mLevelSubsetCount entries, repeats kept), level 3 the map in its
// iteration order, each subset once; a subset with no triangles is skipped. Any other level draws nothing.
void cNHoodTerrainGeometryBuilder::CollectSubsets(std::vector<uint16_t> &ids) const
{
    const cNHoodTerrainGeometry &terrain = Terrain();
    switch (mLevel) {
    case 0:
    case 1:
    case 2:
        for (uint32_t i = 0; i < terrain.mLevelSubsetCount; ++i) {
            const uint16_t id = terrain.mLevelSubsets[mLevel][i];
            if (!terrain.mSubsets[id]->mTriangles.empty()) ids.push_back(id);
        }
        break;
    case 3:
        for (const auto &entry : terrain.mSubsetMap) {
            const uint16_t id = entry.second;
            if (terrain.mSubsets[id]->mTriangles.empty()) continue;
            if (std::find(ids.begin(), ids.end(), id) == ids.end()) ids.push_back(id);
        }
        break;
    default:
        break;
    }
}

// 0x3bb0d0 (ret 4): the three vertex elements and one linkage over them, then a triangle-list group per subset the level
// draws, named after the subset, with its vertex indices.
void cNHoodTerrainGeometryBuilder::Build(nGZSceneGraph::cIGeometryDataContainer *container)
{
    container->AddElement(kPositionIdentity, 0, 2, 0);
    SetVertexElement(container, 0, Terrain().mPositions);
    container->AddElement(kNormalIdentity, 0, 2, 1);
    SetVertexElement(container, 1, Terrain().mNormals);
    container->AddElement(kTexCoordIdentity, 0, 1, 2);
    SetVertexElement(container, 2, Terrain().mTexCoords);

    container->AddLinkage();
    container->SetLinkageReferencedSize(0, static_cast<uint32_t>(Terrain().mPositions.size()));
    container->AddLinkageElement(0, 0);
    container->AddLinkageElement(0, 1);
    container->AddLinkageElement(0, 2);

    std::vector<uint16_t> ids;
    CollectSubsets(ids);

    container->ReserveGroups(container->CountGroups() + static_cast<uint32_t>(ids.size()));
    for (const uint16_t id : ids) {
        const cNHoodTerrainSubset *subset = Terrain().mSubsets[id];
        container->AddGroup(kTriangleList, subset->mName.Text(), 0, -1);
        container->SetGroupVertexIndices(container->CountGroups() - 1, subset->mIndices.data(),
                                         static_cast<uint32_t>(subset->mIndices.size()));
    }
}

} // namespace nTSSG
