// cTSAudioAmbienceScenePartition (lane 261218za): standalone-shape implementation (/O1).
#include "audio/cTSAudioAmbienceScenePartition.h"

#include <cmath>

// 0x243d65 (218 B): initializes center, bounding radius sqrt(2)*size, and bounding box [center - size/2, center + size/2].
cTSAudioAmbienceScenePartition::cTSAudioAmbienceScenePartition(const nGZCompGeom::Vec3 *center, float size)
    : mCenter(*center)
{
    mBoundingRadius = static_cast<float>(std::sqrt(static_cast<double>((size + size) * size)));
    const float halfSize = size * 0.5f;
    mBoundBox.min = {center->x - halfSize, center->y - halfSize, center->z - halfSize};
    mBoundBox.max = {center->x + halfSize, center->y + halfSize, center->z + halfSize};
}

// 0x243e3f (14 B) / deleting dtor 0x243e4d (31 B, slot 12).
cTSAudioAmbienceScenePartition::~cTSAudioAmbienceScenePartition() = default;

// Slot 0 (folded 0x237da7): accepts cIGZUnknown (1) only.
bool cTSAudioAmbienceScenePartition::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1) return false;
    *out = this;
    AddRef();
    return true;
}

// Slot 1 (folded 0x148fb0): increments refcount.
uint32_t cTSAudioAmbienceScenePartition::AddRef() { return ++mRefCount; }

// Slot 2 (folded 0x244060): decrements refcount; deletes this on zero.
uint32_t cTSAudioAmbienceScenePartition::Release()
{
    const uint32_t refs = --mRefCount;
    if (refs == 0) {
        delete this;
        return 0;
    }
    return refs;
}

// 0x243fc0 (155 B, slot 3): quick sphere check against mBoundingRadius, then exact BoundBox::Contains.
bool cTSAudioAmbienceScenePartition::ContainsPosition(const nGZCompGeom::Vec3 *position)
{
    const float dy = mCenter.y - position->y;
    const float dx = mCenter.x - position->x;
    const float dz = mCenter.z - position->z;
    const float dist = static_cast<float>(std::sqrt(static_cast<double>(dy * dy + dx * dx + dz * dz)));
    if (dist <= mBoundingRadius) {
        return mBoundBox.Contains(*position);
    }
    return false;
}

// 0x243e6c (219 B, slot 4): adds node to partition, optionally averaging position into an existing node of the same type.
void cTSAudioAmbienceScenePartition::AddNode(cITSAudioAmbienceSceneNode *node, bool mergeIfDuplicate)
{
    if (mergeIfDuplicate) {
        if (cITSAudioAmbienceSceneNode *const existing = FindNodeByType(node->GetTypeId())) {
            const nGZCompGeom::Vec3 *const existingPos = existing->GetPosition();
            const nGZCompGeom::Vec3 *const newPos = node->GetPosition();
            const nGZCompGeom::Vec3 averaged = {
                (newPos->x + existingPos->x) * 0.5f,
                (newPos->y + existingPos->y) * 0.5f,
                (newPos->z + existingPos->z) * 0.5f,
            };
            existing->SetPosition(&averaged);
            return;
        }
    }
    mTypeMask |= node->GetTypeId();
    mFlagsMask |= node->GetFlags();
    node->AddRef();
    mNodes.push_back(node);
}

// 0x243faf (17 B, slot 5): true when all bits of mask are set in mTypeMask.
bool cTSAudioAmbienceScenePartition::HasTypeMask(uint32_t mask) { return (mTypeMask & mask) == mask; }

// 0x243f9e (17 B, slot 6): true when all bits of mask are set in mFlagsMask.
bool cTSAudioAmbienceScenePartition::HasFlagsMask(uint32_t mask) { return (mFlagsMask & mask) == mask; }

// 0x244075 (55 B, slot 7): removes the first matching node pointer from mNodes and releases it.
void cTSAudioAmbienceScenePartition::RemoveNode(cITSAudioAmbienceSceneNode *node)
{
    for (auto it = mNodes.begin(); it != mNodes.end(); ++it) {
        if (*it == node) {
            mNodes.erase(it);
            node->Release();
            return;
        }
    }
}

// 0x243f47 (46 B, slot 8): removes and releases every node from back to front.
void cTSAudioAmbienceScenePartition::ClearNodes()
{
    while (!mNodes.empty()) {
        cITSAudioAmbienceSceneNode *const node = mNodes.back();
        mNodes.pop_back();
        node->Release();
    }
}

// Slot 9 (folded 0x142840): returns pointer to mCenter.
const nGZCompGeom::Vec3 *cTSAudioAmbienceScenePartition::GetPosition() { return &mCenter; }

// Slot 10 (folded 0x158f90): returns pointer to mBoundBox.
const nGZCompGeom::BoundBox *cTSAudioAmbienceScenePartition::GetBoundBox() { return &mBoundBox; }

// Slot 11 (folded 0x1c6e40): returns pointer to mNodes.
std::list<cITSAudioAmbienceSceneNode *> *cTSAudioAmbienceScenePartition::GetNodes() { return &mNodes; }

// 0x243f75 (41 B): returns the first node in mNodes whose GetTypeId() equals typeId, or nullptr.
cITSAudioAmbienceSceneNode *cTSAudioAmbienceScenePartition::FindNodeByType(uint32_t typeId)
{
    for (cITSAudioAmbienceSceneNode *const node : mNodes) {
        if (node->GetTypeId() == typeId) return node;
    }
    return nullptr;
}
