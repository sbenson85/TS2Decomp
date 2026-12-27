#pragma once
// nTSSG::cNHoodTerrainGeometryBuilder (lane 261212l, world-lot WL-NTa): the geometry builder of one level of detail of a
// neighbourhood's terrain mesh. nTSSG::cNHoodTerrain makes four (0x29ed20: new 0x24, levels 0..3, mostDerived 1) and
// keeps a counted reference to itself in each. Build hands the container the terrain's shared vertices (positions,
// normals, texture coordinates) and one triangle-list group per non-empty subset the level draws: levels 0..2 take the
// terrain's per-level subset lists, level 3 every subset in the terrain's map (once each).
//
// Standalone shape (docs/standalone-shape.md), on our cGeometryBuilder (src/sg/cGeometryBuilder.h), as
// cWaterGeometryBuilder:
//
//   class cNHoodTerrainGeometryBuilder : public cGeometryBuilder
//
//   +0x00 the behaviour template's vtable (0xdbe954: the deleting destructor 0x3bb020), +0x04 vbptr (0xdbe9c8), +0x08
//   count, +0x0c cIGZPersistSerializable2 (0xdbe964), +0x10 the listener; +0x14 the level, +0x18 the terrain; +0x1c the
//   vtordisp, +0x20 the virtual base cIGeometryBuilder (0xdbe980, 18 slots, this-adjusting thunks).
//
// Hooks: the constructor (cNHoodTerrain's only call); the rest is reached through our vtables
// (db/status/cNHoodTerrainGeometryBuilder.jsonl).
#include "gz/cIGZUnknown.h"
#include "rz/RZRefCountBase.h"
#include "sg/SGLocalString.h"
#include "sg/cGeometryBuilder.h"
#include "sg/cGeometryIterators.h" // cGeometryVector

#include <cstdint>
#include <unordered_map>
#include <vector>

namespace nTSSG {

// nTSSG::cNHoodTerrain::cSubset: a draw group of the neighbourhood terrain (the deleting destructor 0x29bbe0, the
// destructor 0x29b7f0). Counted (rz::cRZRefCount). Row WL-NTb nests it in cNHoodTerrain when it writes that class.
class cNHoodTerrainSubset : public rz::cRZRefCount {
public:
    cNHoodTerrainSubset() = default;
    ~cNHoodTerrainSubset() override = default;

    SGLocalString mName;              // +0x08: the group's name
    SGLocalString mMaterialName;    // +0x28: material name bound to this subset by RebuildLevel (0x2a3340)
    std::vector<uint32_t> mTriangles; // +0x48: a level draws the subset only when this is non-empty
    std::vector<uint16_t> mIndices;   // +0x54: the group's vertex indices
};
static_assert(sizeof(cNHoodTerrainSubset) == 0x60, "cNHoodTerrainSubset size (0x60)");
static_assert(offsetof(cNHoodTerrainSubset, mName) == 0x08 &&
                  offsetof(cNHoodTerrainSubset, mMaterialName) == 0x28 &&
                  offsetof(cNHoodTerrainSubset, mTriangles) == 0x48 &&
                  offsetof(cNHoodTerrainSubset, mIndices) == 0x54,
              "cNHoodTerrainSubset layout");

// The part of nTSSG::cNHoodTerrain the builders read (Build 0x3bb0d0). cNHoodTerrain itself is row WL-NTb's: until it
// is written, the builder views its terrain through this layout. Fields no builder reads are padding.
struct cNHoodTerrainGeometry {
    using Vec3 = nGZSceneGraph::cGeometryVector<3>;
    using Vec2 = nGZSceneGraph::cGeometryVector<2>;

    uint8_t mBeforeLevelSubsetCount[0x40];        // +0x00 the interfaces, sizes and flags (cNHoodTerrain.h); not read here
    uint32_t mLevelSubsetCount;                   // +0x40: the length of each per-level subset list
    uint8_t mBeforePositions[0x34];               // +0x44 triangle offsets, paint texture sizes, flags; not read here
    std::vector<Vec3> mPositions;                 // +0x78
    std::vector<Vec3> mNormals;                   // +0x84
    std::vector<Vec2> mTexCoords;                 // +0x90
    std::vector<cNHoodTerrainSubset *> mSubsets;  // +0x9c
    uint8_t mSubsetNameMap[0x20];                 // +0xa8 cNHoodTerrain::mSubsetNames; not read here
    std::vector<uint16_t> mLevelSubsets[3];       // +0xc8: levels 0..2, subset numbers
    std::unordered_map<int32_t, uint16_t> mSubsetMap; // +0xec level 3 subset numbers by ((chunk * 0x400) + paint type) * 0x40 + variant
};

// C4250 ("inherits ... via dominance"): intended, as cWaterGeometryBuilder's.
#pragma warning(push)
#pragma warning(disable : 4250)
class cNHoodTerrainGeometryBuilder : public nGZSceneGraph::cGeometryBuilder {
public:
    static constexpr uint32_t kClassId = 0xabbf5f10;
    static constexpr uint32_t kVersion = 1;
    static constexpr uint32_t kLevels = 4; // 0..2: the per-level lists; 3: the whole map

    cNHoodTerrainGeometryBuilder(uint32_t level, cIGZUnknown *terrain); // 0x3baf20
    cNHoodTerrainGeometryBuilder(const cNHoodTerrainGeometryBuilder &) = delete;
    cNHoodTerrainGeometryBuilder &operator=(const cNHoodTerrainGeometryBuilder &) = delete;
    ~cNHoodTerrainGeometryBuilder() override; // 0x3bafb0 (deleting 0x3bb020)

    // ---- the persist face (+0xc) ----
    void Read(ifaces::cIGZPersistReader *reader) override;  // shared_vf_3b7bd0 (0x3b7bd0): the record, then cGeometryBuilder's
    cPersistTypeInfo GetTypeInfo() override;                // 0x3bb460: {"cNHoodTerrainGeometryBuilder_<level>", kClassId, 1}
    void Write(ifaces::cIGZPersistWriter *writer) override; // 0x3bb4e0

    // ---- cIGeometryBuilder ----
    void Build(nGZSceneGraph::cIGeometryDataContainer *container) override; // 16: 0x3bb0c3 (vtordisp adjustment, body 0x3bb0d0)
    const char *GetName() override;                          // 17: 0x3bb061 (body 0x3bb070), "NHoodTerrainGeometryBuilder"

    uint32_t mLevel;       // +0x14
    cIGZUnknown *mTerrain; // +0x18: the nTSSG::cNHoodTerrain (its cIGZUnknown face), counted

private:
    const cNHoodTerrainGeometry &Terrain() const;
    void CollectSubsets(std::vector<uint16_t> &ids) const;
};
#pragma warning(pop)

} // namespace nTSSG
