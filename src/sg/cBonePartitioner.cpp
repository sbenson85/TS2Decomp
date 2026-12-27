// nGZSceneGraph::cBonePartitioner (lane 261127z): see the header for the layout and the algorithm.
#include "sg/cBonePartitioner.h"

#include <climits>
#include <cstddef>

namespace nGZSceneGraph {

static_assert(sizeof(cBonePartitioner::Triangle) == 0x18, "cBonePartitioner::Triangle is 0x18 bytes");
static_assert(offsetof(cBonePartitioner::Triangle, mBones) == 0x0c, "Triangle::mBones at +0xc");
static_assert(offsetof(cBonePartitioner::Triangle, mPlaced) == 0x14, "Triangle::mPlaced at +0x14");
static_assert(sizeof(cBonePartitioner::BonePartition) == 0x30, "cBonePartitioner::BonePartition is 0x30 bytes");
static_assert(offsetof(cBonePartitioner::BonePartition, mLocalBones) == 0x0c, "BonePartition::mLocalBones at +0xc");
static_assert(offsetof(cBonePartitioner::BonePartition, mBones) == 0x14, "BonePartition::mBones at +0x14");
static_assert(offsetof(cBonePartitioner::BonePartition, mLocalVertices) == 0x1c, "BonePartition::mLocalVertices at +0x1c");
static_assert(offsetof(cBonePartitioner::BonePartition, mVertices) == 0x24, "BonePartition::mVertices at +0x24");
static_assert(sizeof(cBonePartitioner) == 0x28, "cBonePartitioner is 0x28 bytes");
static_assert(offsetof(cBonePartitioner, mTriangles) == 0x04, "cBonePartitioner::mTriangles at +0x4");
static_assert(offsetof(cBonePartitioner, mPartitions) == 0x10, "cBonePartitioner::mPartitions at +0x10");
static_assert(offsetof(cBonePartitioner, mInfluences) == 0x1c, "cBonePartitioner::mInfluences at +0x1c");

cBonePartitioner::cBonePartitioner(uint32_t mostBones) : mMostBones(mostBones) {}

void cBonePartitioner::AddInfluence(uint16_t vertex, uint16_t bone, float weight) {
    if (mInfluences.size() <= vertex)
        mInfluences.resize(static_cast<size_t>(vertex) + 1);
    mInfluences[vertex].insert({bone, weight});
}

void cBonePartitioner::AddTriangle(const Triangle &triangle) {
    mTriangles.push_back(triangle);
}

void cBonePartitioner::Partition() {
    for (Triangle &triangle : mTriangles)
        GatherTriangleBones(triangle);
    BuildPartitions();
}

// Sums, per bone, the weights of the triangle's vertices.
void cBonePartitioner::GatherTriangleBones(Triangle &triangle) {
    for (uint16_t vertex : triangle.mVertices) {
        // ORIGINAL-BUG: no check that the vertex had an influence added; a vertex past the influence vector reads
        // beyond it (SplitByBones adds one for every vertex its alias lists name, and indexes only those).
        for (const auto &influence : mInfluences[vertex]) {
            auto found = triangle.mBones.find(influence.first);
            if (found != triangle.mBones.end())
                found->second = influence.second + found->second;
            else
                triangle.mBones.emplace(influence.first, influence.second);
        }
    }
}

void cBonePartitioner::BuildPartitions() {
    mPartitions.clear();
    mPartitions.resize(1);
    // ORIGINAL-BUG: no check for an empty triangle list; with none, the original reads through a null triangle.
    PlaceTriangle(mTriangles.front());
    do
        PlaceFreeTriangles();
    while (PlaceCheapestTriangle());
}

void cBonePartitioner::OpenPartition() {
    mPartitions.resize(mPartitions.size() + 1);
}

// Places, in order, every unplaced triangle whose bones the current partition already has.
void cBonePartitioner::PlaceFreeTriangles() {
    for (Triangle &triangle : mTriangles)
        if (!triangle.mPlaced && CountNewBones(triangle) == 0)
            PlaceTriangle(triangle);
}

// Places the first unplaced triangle needing the fewest new bones (one is taken at once), opening a partition first
// when the current one would reach the limit. False when every triangle is placed.
bool cBonePartitioner::PlaceCheapestTriangle() {
    int32_t least = INT_MAX;
    Triangle *best = nullptr;
    for (Triangle &triangle : mTriangles) {
        if (triangle.mPlaced)
            continue;
        int32_t count = CountNewBones(triangle);
        if (count < least) {
            least = count;
            best = &triangle;
        }
        if (least == 1)
            break;
    }
    if (best == nullptr)
        return false;
    if (mMostBones <= mPartitions.back().mLocalBones.size() + static_cast<uint32_t>(least))
        OpenPartition();
    PlaceTriangle(*best);
    return true;
}

// Adds the triangle to the current (last) partition: its bones, then its vertices, numbered in arrival order; the
// partition keeps a copy holding local vertex indices.
void cBonePartitioner::PlaceTriangle(Triangle &triangle) {
    BonePartition &partition = mPartitions.back();
    Triangle local;
    for (const auto &bone : triangle.mBones) {
        partition.mBones.insert(bone.first);
        partition.mLocalBones.try_emplace(bone.first, static_cast<uint16_t>(partition.mLocalBones.size()));
    }
    for (uint16_t vertex : triangle.mVertices) {
        if (partition.mLocalVertices.find(vertex) == partition.mLocalVertices.end()) {
            partition.mLocalVertices.try_emplace(vertex, static_cast<uint16_t>(partition.mLocalVertices.size()));
            partition.mVertices.push_back(vertex);
        }
        local.mVertices.push_back(partition.mLocalVertices.find(vertex)->second);
    }
    triangle.mPlaced = true;
    partition.mTriangles.push_back(local);
}

int32_t cBonePartitioner::CountNewBones(const Triangle &triangle) const {
    const std::set<uint16_t> &bones = mPartitions.back().mBones;
    int32_t count = 0;
    for (const auto &bone : triangle.mBones)
        if (bones.find(bone.first) == bones.end())
            ++count;
    return count;
}

uint32_t cBonePartitioner::BoneCount(uint32_t partition) const {
    return static_cast<uint32_t>(mPartitions[partition].mLocalBones.size());
}

const cBonePartitioner::BonePartition *cBonePartitioner::GetPartition(uint32_t partition) const {
    return &mPartitions[partition];
}

uint32_t cBonePartitioner::VertexCount(uint32_t partition) const {
    return static_cast<uint32_t>(mPartitions[partition].mLocalVertices.size());
}

// A bone the partition lacks reads the map head's unset value in the original; callers ask only for bones it has.
uint16_t cBonePartitioner::LocalBone(uint32_t partition, uint16_t bone) const {
    const auto &bones = mPartitions[partition].mLocalBones;
    auto found = bones.find(bone);
    return found != bones.end() ? found->second : 0;
}

uint16_t cBonePartitioner::PartitionVertex(uint32_t partition, uint16_t local) const {
    return mPartitions[partition].Vertex(local);
}

const std::map<uint16_t, float> *cBonePartitioner::VertexInfluences(uint32_t partition, uint16_t local) const {
    return &mInfluences[mPartitions[partition].Vertex(local)];
}

} // namespace nGZSceneGraph
