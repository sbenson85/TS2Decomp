#pragma once
// nGZSceneGraph::cBonePartitioner (lane 261127z, scenegraph): splits one group's triangles into partitions of at most
// `mostBones` bones each, for hardware skinning (cProcessDeformationsBuilder::SplitByBones makes one per group, most
// 60). A plain class with no vtable, built on the stack (0x28 bytes); its destructor is inline in SplitByBones.
//
//   +0x00 mMostBones     the bone limit a partition is opened at
//   +0x04 mTriangles     the group's triangles, as added (AddTriangle)
//   +0x10 mPartitions    the partitions Partition built
//   +0x1c mInfluences    per vertex number: bone -> weight (AddInfluence; grown to the highest vertex added)
//
// Partition first sums each triangle's bone weights over its vertices (GatherTriangleBones), then places the first
// triangle into the first partition, and repeats: every triangle that needs no new bone placed, in order
// (PlaceFreeTriangles); then the unplaced triangle needing the fewest new bones (the first one, stopping the search at
// one), into a new partition when the current one would reach the limit (PlaceCheapestTriangle); until none is left.
// A partition numbers its bones and vertices in the order they arrive (its local indices).
//
// Library code the original instantiates (the toolchain's, no entries): the influence vector's resize 0xa8a190 and
// value-construct 0xa8ae80, the weight map's insert 0xa8b050, the triangle vector's push_back 0xa88ea0, the triangle
// copy 0xa8b350 and its map copy 0xa8b1f0, the triangle destructor 0xa8bc80, the partition vector's resize 0xa91000,
// its range destroy 0xa88e10 and tidy 0xa8bc00, the triangle vector's tidy 0xa90e90, the influence vector's tidy
// 0xa8bb80.
#include <cstdint>
#include <map>
#include <set>
#include <vector>

namespace nGZSceneGraph {

class cBonePartitioner {
public:
    // A triangle (0x18 bytes): its vertex numbers (three from SplitByBones; local indices in a partition's copy), its
    // bones' summed weights (filled by Partition), and whether it is placed.
    struct Triangle {
        std::vector<uint16_t> mVertices;    // +0x00
        std::map<uint16_t, float> mBones;   // +0x0c
        bool mPlaced = false;               // +0x14
    };

    // A partition (0x30 bytes): its triangles (local vertex indices, no bones), its bones and vertices numbered locally.
    struct BonePartition {
        std::vector<Triangle> mTriangles;              // +0x00
        std::map<uint16_t, uint16_t> mLocalBones;      // +0x0c bone -> local index (its size: the bone count)
        std::set<uint16_t> mBones;                     // +0x14 the same bones (what CountNewBones looks in)
        std::map<uint16_t, uint16_t> mLocalVertices;   // +0x1c vertex -> local index (its size: the vertex count)
        std::vector<uint16_t> mVertices;               // +0x24 local index -> vertex

        uint16_t Vertex(uint16_t local) const { return mVertices[local]; } // 0xa90bf0
    };

    explicit cBonePartitioner(uint32_t mostBones); // 0xa8b690

    void AddInfluence(uint16_t vertex, uint16_t bone, float weight); // 0xa8fc60: a bone already there keeps its weight
    void AddTriangle(const Triangle &triangle);                       // 0xa8fc30
    void Partition();                                                 // 0xa8f440

    uint32_t BoneCount(uint32_t partition) const;                          // 0xa8f300
    const BonePartition *GetPartition(uint32_t partition) const;           // 0xa8f320
    uint32_t VertexCount(uint32_t partition) const;                        // 0xa8f330
    uint16_t LocalBone(uint32_t partition, uint16_t bone) const;           // 0xa8f350
    uint16_t PartitionVertex(uint32_t partition, uint16_t local) const;    // 0xa8f3a0
    const std::map<uint16_t, float> *VertexInfluences(uint32_t partition, uint16_t local) const; // 0xa8f3c0
    uint32_t PartitionCount() const { return static_cast<uint32_t>(mPartitions.size()); }        // inline in callers

    uint32_t mMostBones;                                 // +0x00
    std::vector<Triangle> mTriangles;                    // +0x04
    std::vector<BonePartition> mPartitions;              // +0x10
    std::vector<std::map<uint16_t, float>> mInfluences;  // +0x1c

private:
    void GatherTriangleBones(Triangle &triangle);          // 0xa8c9d0
    void BuildPartitions();                                // 0xa8cb70
    void OpenPartition();                                  // 0xa8f410
    void PlaceFreeTriangles();                             // 0xa8fb90
    bool PlaceCheapestTriangle();                          // 0xa8f710
    void PlaceTriangle(Triangle &triangle);                // 0xa8f7a0
    int32_t CountNewBones(const Triangle &triangle) const; // 0xa8fd20
};

} // namespace nGZSceneGraph
