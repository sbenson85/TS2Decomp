// cTSAudioAmbienceSceneCache (lane 261218za): standalone-shape implementation (/O1).
#include "audio/cTSAudioAmbienceSceneCache.h"

#include "game/owned.h"
#include "rz/cRZStd.h"

#include <algorithm>
#include <cmath>

#pragma comment(linker, "/alternatename:_TS_cTSAudioAmbienceSceneCache_Constructor=??0cTSAudioAmbienceSceneCache@@QAE@XZ")

// Owned static in standalone/owned_statics.cpp: audio log channel ("TSAudio").
TS2_OWNED_STATIC(const char *, ff5f10);

namespace {

constexpr const char *kSourceFile =
    "C:\\dev\\sims2remaster\\DL\\TS\\TSAudioD\\source\\TSAudioAmbienceSceneCache.cpp";
constexpr const char *kAddNodeFailFmt =
    "cTSAudioAmbienceSceneCache::AddNode\nFindPartitionContainingPosition failed.\n"
    "A node whose position was outside of the coverage area was\n"
    "used or perhaps the partitions are not set up, or corrupted.\n\n";
constexpr const char *kRemoveNodeFailFmt =
    "cTSAudioAmbienceSceneCache::RemoveNode\nFindPartitionContainingNode failed.\n"
    "The node does not exist in any of the partitions.\n\n";

inline const char *AudioLogChannel() { return ts2_rva_ff5f10; }

inline int32_t FastCeil(float x) { return static_cast<int32_t>(std::ceilf(x)); }

inline int32_t FastFloor(float x) { return static_cast<int32_t>(std::floorf(x)); }

// Matches 0x19d690 (nGZCompGeom::BoundBox from center and half-extent).
inline nGZCompGeom::BoundBox BoundBoxFromCenterRadius(const nGZCompGeom::Vec3 &center, float radius)
{
    return {
        {center.x - radius, center.y - radius, center.z - radius},
        {center.x + radius, center.y + radius, center.z + radius},
    };
}

// Matches 0x19d570 (nGZCompGeom::BoundBox::Intersects).
inline bool BoundBoxIntersects(const nGZCompGeom::BoundBox &a, const nGZCompGeom::BoundBox &b)
{
    if (b.min.x > a.max.x) return false;
    if (b.min.y > a.max.y) return false;
    if (b.min.z > a.max.z) return false;
    if (a.min.x > b.max.x) return false;
    if (a.min.y > b.max.y) return false;
    if (a.min.z > b.max.z) return false;
    return true;
}

} // namespace

// 0x23e694 (86 B): zero-initializes state and containers.
cTSAudioAmbienceSceneCache::cTSAudioAmbienceSceneCache() = default;

// 0x23e6ea (26 B) / deleting dtor 0x23e704 (31 B, slot 11): only tidies containers (matches original 0x23e6ea;
// callers call Shutdown/Clear to release partitions before destroying the cache).
cTSAudioAmbienceSceneCache::~cTSAudioAmbienceSceneCache() = default;

// Slot 0 (folded 0x237da7): accepts cIGZUnknown (1) only.
bool cTSAudioAmbienceSceneCache::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1) return false;
    *out = this;
    AddRef();
    return true;
}

// Slot 1 (folded 0x148fb0): increments refcount.
uint32_t cTSAudioAmbienceSceneCache::AddRef() { return ++mRefCount; }

// Slot 2 (folded 0x153f70): decrements refcount; deletes this on zero.
uint32_t cTSAudioAmbienceSceneCache::Release()
{
    const uint32_t refs = --mRefCount;
    if (refs == 0) {
        delete this;
        return 0;
    }
    return refs;
}

// Slot 3 (folded 0x144910): always succeeds.
bool cTSAudioAmbienceSceneCache::Init() { return true; }

// 0x23efb9 (8 B, slot 4): clears partitions and returns true.
bool cTSAudioAmbienceSceneCache::Shutdown()
{
    Clear();
    return true;
}

// 0x23ea24 (682 B, slot 5): builds a 3D grid of partitions covering bounds with cell size partitionSize.
void cTSAudioAmbienceSceneCache::SetupPartitions(const nGZCompGeom::BoundBox *bounds, float partitionSize)
{
    Clear();
    mPartitionSize = partitionSize;
    mBounds = *bounds;

    mCountX = static_cast<uint32_t>(FastCeil((mBounds.max.x - mBounds.min.x) / mPartitionSize));
    mCountY = static_cast<uint32_t>(FastCeil((mBounds.max.y - mBounds.min.y) / mPartitionSize));
    mCountZ = static_cast<uint32_t>(FastCeil((mBounds.max.z - mBounds.min.z) / mPartitionSize));
    mTotalPartitions = mCountZ * mCountY * mCountX;

    if (mTotalPartitions < kMaxPartitions) {
        mPartitions.resize(mTotalPartitions, nullptr);
        const float halfSize = mPartitionSize * 0.5f;
        uint32_t index = 0;
        for (uint32_t z = 0; z < mCountZ; ++z) {
            const float zOffset = static_cast<float>(static_cast<int32_t>(z)) * mPartitionSize;
            for (uint32_t y = 0; y < mCountY; ++y) {
                const float yOffset = static_cast<float>(static_cast<int32_t>(y)) * mPartitionSize;
                for (uint32_t x = 0; x < mCountX; ++x) {
                    const float xOffset = static_cast<float>(static_cast<int32_t>(x)) * mPartitionSize;
                    const nGZCompGeom::Vec3 center = {
                        (xOffset + mBounds.min.x) + halfSize,
                        (yOffset + mBounds.min.y) + halfSize,
                        (zOffset + mBounds.min.z) + halfSize,
                    };
                    auto *const partition = new cTSAudioAmbienceScenePartition(&center, mPartitionSize);
                    partition->AddRef();
                    mPartitions[index++] = partition;
                }
            }
        }
    } else {
        mTotalPartitions = 0;
    }
}

// 0x23ef09 (100 B, slot 6): clears and releases all partitions, empties active list, and resets grid dimensions.
void cTSAudioAmbienceSceneCache::Clear()
{
    for (uint32_t i = 0; i < mPartitions.size(); ++i) {
        cITSAudioAmbienceScenePartition *const partition = mPartitions[i];
        partition->ClearNodes();
        partition->Release();
        mPartitions[i] = nullptr;
    }
    mPartitions.clear();
    mActivePartitions.clear();
    mCountX = 0;
    mCountY = 0;
    mCountZ = 0;
    mTotalPartitions = 0;
}

// 0x23e723 (93 B, slot 7): finds the partition containing node's position and adds node, or logs an error.
void cTSAudioAmbienceSceneCache::AddNode(cITSAudioAmbienceSceneNode *node, bool mergeIfDuplicate)
{
    const nGZCompGeom::Vec3 *const position = node->GetPosition();
    cITSAudioAmbienceScenePartition *const partition = FindPartitionContainingPosition(position);
    if (!partition) {
        cRZStd log(8, kSourceFile, 0xb4);
        cRZStd *const report = &log; // virtual dispatch through vtable, as original 0x23e769
        report->Report(AudioLogChannel(), 2, kAddNodeFailFmt);
    } else {
        partition->AddNode(node, mergeIfDuplicate);
    }
}

// 0x23ef6d (76 B, slot 8): finds the partition containing node and removes it, or logs an error.
void cTSAudioAmbienceSceneCache::RemoveNode(cITSAudioAmbienceSceneNode *node)
{
    cITSAudioAmbienceScenePartition *const partition = FindPartitionContainingNode(node);
    if (!partition) {
        cRZStd log(8, kSourceFile, 0xc8);
        cRZStd *const report = &log; // virtual dispatch through vtable, as original 0x23efa5
        report->Report(AudioLogChannel(), 2, kRemoveNodeFailFmt);
    } else {
        partition->RemoveNode(node);
    }
}

// Slot 9 (folded 0x23eec0): returns pointer to mActivePartitions.
std::list<cITSAudioAmbienceScenePartition *> *cTSAudioAmbienceSceneCache::GetActivePartitions()
{
    return &mActivePartitions;
}

// 0x23efc1 (654 B, slot 10): refreshes mActivePartitions if position/minZ/radius changed, and returns it.
std::list<cITSAudioAmbienceScenePartition *> *cTSAudioAmbienceSceneCache::QueryActivePartitions(
    const nGZCompGeom::Vec3 *position, float minZ, float radius)
{
    const bool unchanged = nGZCompGeom::NearlyEqual(mCachedPosition.x, position->x) &&
                           nGZCompGeom::NearlyEqual(mCachedPosition.y, position->y) &&
                           nGZCompGeom::NearlyEqual(mCachedPosition.z, position->z) &&
                           mCachedMinZ == minZ &&
                           mCachedRadius == radius;
    if (!unchanged) {
        mCachedPosition = *position;
        mCachedMinZ = minZ;
        mCachedRadius = radius;
        mActivePartitions.clear();

        int32_t minIdx[3] = {};
        int32_t maxIdx[3] = {};
        if (mTotalPartitions != 0 && GetPartitionRange(position, radius, minIdx, maxIdx)) {
            for (int32_t z = minIdx[2]; z <= maxIdx[2]; ++z) {
                for (int32_t y = minIdx[1]; y <= maxIdx[1]; ++y) {
                    for (int32_t x = minIdx[0]; x <= maxIdx[0]; ++x) {
                        const uint32_t idx =
                            (static_cast<uint32_t>(mCountY) * static_cast<uint32_t>(z) + static_cast<uint32_t>(y)) *
                                mCountX +
                            static_cast<uint32_t>(x);
                        cITSAudioAmbienceScenePartition *const partition = mPartitions[idx];
                        const nGZCompGeom::Vec3 center = *partition->GetPosition();
                        const float dx = center.x - position->x;
                        const float dy = center.y - position->y;
                        const float dz = center.z - position->z;
                        const float dist =
                            static_cast<float>(std::sqrt(static_cast<double>(dx * dx + dy * dy + dz * dz)));
                        if (dist < radius && IsPartitionAboveMinZ(partition)) {
                            mActivePartitions.push_back(partition);
                        }
                    }
                }
            }
        }
    }
    return &mActivePartitions;
}

// 0x23e780 (676 B): computes inclusive [min, max] grid index bounds overlapping the cube [position - radius, position + radius].
bool cTSAudioAmbienceSceneCache::GetPartitionRange(const nGZCompGeom::Vec3 *position, float radius,
                                                   int32_t outMin[3], int32_t outMax[3])
{
    const nGZCompGeom::BoundBox queryBox = BoundBoxFromCenterRadius(*position, radius);
    if (!BoundBoxIntersects(mBounds, queryBox)) return false;

    const float minX = std::max(queryBox.min.x, mBounds.min.x);
    const float minY = std::max(queryBox.min.y, mBounds.min.y);
    const float minZ = std::max(queryBox.min.z, mBounds.min.z);

    const float maxX = std::min(queryBox.max.x, mBounds.max.x - 0.0001f);
    const float maxY = std::min(queryBox.max.y, mBounds.max.y - 0.0001f);
    const float maxZ = std::min(queryBox.max.z, mBounds.max.z - 0.0001f);

    outMin[0] = FastFloor((minX - mBounds.min.x) / mPartitionSize);
    outMin[1] = FastFloor((minY - mBounds.min.y) / mPartitionSize);
    outMin[2] = FastFloor((minZ - mBounds.min.z) / mPartitionSize);

    outMax[0] = FastFloor((maxX - mBounds.min.x) / mPartitionSize);
    outMax[1] = FastFloor((maxY - mBounds.min.y) / mPartitionSize);
    outMax[2] = FastFloor((maxZ - mBounds.min.z) / mPartitionSize);
    return true;
}

// 0x23ecce (247 B): looks up the partition containing node->GetPosition().
cITSAudioAmbienceScenePartition *cTSAudioAmbienceSceneCache::FindPartitionContainingNode(
    cITSAudioAmbienceSceneNode *node)
{
    return FindPartitionContainingPosition(node->GetPosition());
}

// 0x23edc5 (242 B): looks up the partition at the grid cell containing position, or nullptr if out of range.
cITSAudioAmbienceScenePartition *cTSAudioAmbienceSceneCache::FindPartitionContainingPosition(
    const nGZCompGeom::Vec3 *position)
{
    // Guard against division by zero / float-to-int UB when partitions are not set up (mTotalPartitions == 0 or
    // mPartitionSize == 0) or coordinates exceed the finite grid range. Original 0x23edc5 always returns nullptr
    // when mTotalPartitions == 0.
    if (mTotalPartitions == 0 || mPartitionSize == 0.0f) return nullptr;

    const float fx = (position->x - mBounds.min.x) / mPartitionSize;
    const float fy = (position->y - mBounds.min.y) / mPartitionSize;
    const float fz = (position->z - mBounds.min.z) / mPartitionSize;
    constexpr float kMaxGridCoord = 8388608.0f;
    if (!std::isfinite(fx) || !std::isfinite(fy) || !std::isfinite(fz) ||
        std::fabs(fx) >= kMaxGridCoord || std::fabs(fy) >= kMaxGridCoord || std::fabs(fz) >= kMaxGridCoord) {
        return nullptr;
    }

    const int32_t ix = FastFloor(fx);
    const int32_t iy = FastFloor(fy);
    const int32_t iz = FastFloor(fz);
    // ORIGINAL-BUG: 0x23edc5 does not range-check cell indices; an index past a row wraps into the neighbouring row.
    // Computed in int64_t (narrowing: avoids signed 32-bit overflow UB on far out-of-coverage coordinates).
    const int64_t idx =
        (static_cast<int64_t>(mCountY) * static_cast<int64_t>(iz) + static_cast<int64_t>(iy)) *
            static_cast<int64_t>(mCountX) +
        static_cast<int64_t>(ix);
    if (idx >= 0 && idx < static_cast<int64_t>(mTotalPartitions)) {
        return mPartitions[static_cast<size_t>(idx)];
    }
    return nullptr;
}

// 0x23eec4 (69 B): true if any corner of partition's bounding box has z >= mCachedMinZ.
bool cTSAudioAmbienceSceneCache::IsPartitionAboveMinZ(cITSAudioAmbienceScenePartition *partition)
{
    if (!partition) return false;
    const nGZCompGeom::BoundBox *const box = partition->GetBoundBox();
    for (uint32_t i = 0; i < 8; ++i) {
        nGZCompGeom::Vec3 corner{};
        box->Corner(&corner, i);
        if (corner.z >= mCachedMinZ) return true;
    }
    return false;
}
