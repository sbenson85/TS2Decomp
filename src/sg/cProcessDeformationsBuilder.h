#pragma once
// nGZSceneGraph::cProcessDeformationsBuilder (lanes 261127u, 261127w, 261127z, scenegraph): the geometry builder that
// prepares a mesh for skinning and morphing. When the container has transforms, it packs the per-vertex bone weights
// (BoneWeights) and splits the geometry by bone set (SplitByBones, with cBonePartitioner, src/sg/cBonePartitioner.h,
// cutting each weighted group into pieces of at most 60 bones and WriteBonePartition writing each piece); then it turns the morph
// targets' per-vertex deltas into at most four delta streams per vertex (ProcessMorphDeltas), and removes the raw
// inputs. Class 0x5ce7e026 of the scene graph's COM director. Standalone shape (docs/standalone-shape.md), on our
// cGeometryBuilder (src/sg/cGeometryBuilder.h), as cAlphaSortBuilder:
//
//   class cProcessDeformationsBuilder : public cGeometryBuilder, public virtual cIProcessDeformationsBuilder
//
//   +0x00 the behaviour template's vtable (0xe74628: the deleting destructor 0xa8bea0)
//   +0x04 the vbptr (0xe74694), +0x08 the count, +0x0c cIGZPersistSerializable2 (vtable 0xe74630), +0x10 the extra
//         listener
//   +0x14 mHasBoneWeights  one bit per linkage (std::vector<bool>: words +0x14..+0x1c, bit count +0x20; not persisted)
//   +0x24 the vtordisp, +0x28 the virtual base cIGeometryBuilder (vtable 0xe7464c, 18 slots)
//   +0x2c cIProcessDeformationsBuilder: no slots of its own, so only its vbptr (vbtable 0xe746a0)
//
// The factory 0xa8f280 (new 0x30, the constructor 0xa8b600) is the only hook: every other body is reached through the
// vtables our objects carry, or from Build (db/status/cProcessDeformationsBuilder.jsonl).
#include "sg/cGeometryBuilder.h"

#include <cstdint>
#include <vector>

namespace nGZSceneGraph {

class cBonePartitioner;

// nGZSceneGraph::cIProcessDeformationsBuilder (interface id 0x7ce7e022): a marker interface with no slots of its own.
class cIProcessDeformationsBuilder : public virtual cIGeometryBuilder {
public:
    static constexpr uint32_t kIid = 0x7ce7e022;
};

// C4250: intended, as cAlphaSortBuilder's (cGeometryBuilder's bodies are the final overriders of the shared base).
#pragma warning(push)
#pragma warning(disable : 4250)
class cProcessDeformationsBuilder : public cGeometryBuilder, public virtual cIProcessDeformationsBuilder {
public:
    static constexpr uint32_t kClassId = 0x5ce7e026;
    static constexpr uint32_t kVersion = 1; // the type-info record's version (0xa90b00)

    // The element identities Build and its helpers read and write.
    static constexpr uint32_t kBoneWeights = 0x5c4afc5c;     // per transform t (repetition t), block 0: the inputs
    static constexpr uint32_t kMorphPositions = 0x1c4afc56;  // per morph target t, block 2: position deltas (input)
    static constexpr uint32_t kMorphNormals = 0x7c4dee82;    // per morph target t, block 2: normal deltas (input)
    static constexpr uint32_t kDeltaTargets = 0xdcf2cfdc;    // block 4: each vertex's slot -> target, a byte a slot
    static constexpr uint32_t kDeltaPositions = 0x5cf2cfe1;  // per slot (repetition), block 2: position deltas
    static constexpr uint32_t kDeltaNormals = 0xcb6f3a6a;    // per slot (repetition), block 2: normal deltas
    static constexpr uint32_t kPackedBones = 0xfbd70111;     // block 4: each vertex's bones, a byte each (0xff: none)
    static constexpr uint32_t kPackedWeights = 0x3bd70105;   // block 0-2: each vertex's first 1-3 weights

    // 0xa8f280 (__cdecl): the COM director's factory for kClassId: a new builder (count 0), as its cIGeometryBuilder.
    static cIGZUnknown *__cdecl Create();

    cProcessDeformationsBuilder();                      // 0xa8b600
    cProcessDeformationsBuilder(const cProcessDeformationsBuilder &) = delete;
    cProcessDeformationsBuilder &operator=(const cProcessDeformationsBuilder &) = delete;
    ~cProcessDeformationsBuilder() override;            // 0xa8bce0 (deleting 0xa8bea0)

    // ---- the persist face (+0xc) ----
    bool QueryInterface(uint32_t iid, void **out) override; // 0xa8fbd0: kIid, else cGeometryBuilder's
    void Read(ifaces::cIGZPersistReader *reader) override;  // the folded 0x3b7bd0: its record, then the base's
    cPersistTypeInfo GetTypeInfo() override;                // 0xa90b00: {"cProcessDeformationsBuilder", kClassId, 1}
    void Write(ifaces::cIGZPersistWriter *writer) override; // 0xa90c00: its record, then the base's

    // ---- cIGeometryBuilder ----
    void Build(cIGeometryDataContainer *container) override; // 16: 0xa8f480
    const char *GetName() override;                          // 17: the thunk 0xa8f23b, the body 0xa8f250

    // 0xa8dd90 (__stdcall, ret 4): the morph targets' deltas (the container's name pairs are the targets) packed per
    // linkage into at most "geomMaxMorphTargetDeltasPerVertex" (at most 4) slots per vertex, the strongest first, those
    // weaker than "geomMorphTargetDeltaThreshold" dropped: one kDeltaPositions stream per slot, one kDeltaNormals stream
    // per slot when the linkage has normal deltas, and one kDeltaTargets element of the slots' target numbers.
    static void __stdcall ProcessMorphDeltas(cIGeometryDataContainer *container);

    // 0xa8cbc0 (ret 4): one bone flag per linkage of `clone` (set for a linkage holding input bone weights), and each such
    // linkage's influences ranked, at most "geomMaxBoneInfluencesPerVertex" (at most 4) kept per vertex, those weaker than
    // "geomBoneInfluenceThreshold" dropped, normalized and packed into a kPackedBones and a kPackedWeights element.
    void BoneWeights(cIGeometryDataContainer *clone);

    // 0xa8fdb0 (ret 0xc): `clone`'s groups written into `out`. A group on a linkage without bone weights is copied, its
    // linkage copied once (the first such group's copy is shared by the rest); a weighted group's vertices are given
    // their packed influences (those weaker than "geomBoneInfluenceThreshold" dropped, the last one taking what the
    // others leave), its triangles cut into pieces of at most 60 bones (cBonePartitioner), and each piece written as a
    // new linkage and group (WriteBonePartition). `lists` holds each linkage's element list as Build saved it.
    void SplitByBones(cIGeometryDataContainer *clone, std::vector<std::vector<uint16_t>> *lists,
                      cIGeometryDataContainer *out);
    // 0xa8bed0 (ret 0x18; `this` unused): piece `partition` of group `group` of `clone` written into `out`: a linkage of
    // the piece's vertices holding `elementList`'s elements, the vertices' aliases, a new packed bones element (local
    // bone numbers) and packed weights element (the linkage's width), and a group of primitive type 2 of the piece's
    // triangles and bones.
    void WriteBonePartition(cBonePartitioner *partitioner, const std::vector<uint16_t> *elementList, uint32_t partition,
                            uint32_t group, cIGeometryDataContainer *clone, cIGeometryDataContainer *out);

    std::vector<bool> mHasBoneWeights; // +0x14: filled by 0xa8cbc0, read by 0xa8fdb0
};
#pragma warning(pop)

} // namespace nGZSceneGraph
