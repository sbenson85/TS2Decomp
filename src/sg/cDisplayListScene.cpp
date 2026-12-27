// cDisplayList's scene slots: AddLight (slot 30) records the lights a pass shows, with the growth of its light list.
#include "sg/cDisplayList.h"

#include "compgeom/SeparatingAxes.h" // FramePlacement::Invert
#include "sg/SGLightInterfaces.h"    // cILight
#include "sg/cLightRefNode.h"        // cILightRefNode

#include <cstring>

namespace nGZSceneGraph {

namespace {

constexpr uint32_t kAmbientLight = 0; // cILight::GetLightType of an ambient light
constexpr uint32_t kNewFrameFlags = 0x1f;
constexpr uintptr_t kLightRecordMask = ~static_cast<uintptr_t>(sizeof(LightRecord) - 1);

} // namespace

void cDisplayList::GrowLights(uint32_t count)
{
    // The block the current list points into (none while no light is in use).
    const uintptr_t oldData = mLightCount ? reinterpret_cast<uintptr_t>(mLightRecords.data()) : 0;
    const size_t oldSize = mLightRecords.size();
    mLightRecords.resize(count);
    // A new record's frames start with every flag (the original's record constructor sets only these two words).
    for (size_t i = oldSize; i < mLightRecords.size(); ++i)
        mLightRecords[i].mFrame.mFlags = mLightRecords[i].mInverse.mFlags = kNewFrameFlags;
    const uintptr_t newData = reinterpret_cast<uintptr_t>(mLightRecords.data());
    if (newData == oldData) return;
    // Each pointer keeps its record's offset, rounded down to a whole record.
    for (int32_t i = 0; i < static_cast<int32_t>(mCurrentLightCount); ++i) {
        const uintptr_t pointer = reinterpret_cast<uintptr_t>(mCurrentLights[i]);
        mCurrentLights[i] = reinterpret_cast<LightRecord *>(((pointer - oldData) & kLightRecordMask) + newData);
    }
}

void cDisplayList::AddLight(cILight *light, const AffineTransform3 *frame)
{
    Pass *const pass = mPassStack.back();
    cILightRefNode *const node = static_cast<cILightRefNode *>(pass->mEntriesB[mLightEntryIndex].mObject);
    uint32_t layerState[2];
    node->GetLayerState(layerState);
    if (!pass->Shows(layerState)) return;

    const bool current = node->GetDetailLimit() == mFrame;
    const uint8_t flag = node->GetLightFlag();
    const uint32_t type = light->GetLightType();

    if (type == kAmbientLight) {
        // The list only grows: records past the count are kept for reuse.
        if (mAmbientCount == mAmbientRecords.size()) mAmbientRecords.resize(mAmbientCount + 1);
        AmbientRecord &record = mAmbientRecords[mAmbientCount];
        record.mLight = light;
        record.mLayerState[0] = layerState[0];
        record.mLayerState[1] = layerState[1];
        record.mFlag = flag;
        record.mCurrent = current;
        ++mAmbientCount;
        if (current) ++mCurrentAmbientCount;
        return;
    }

    if (mLightRecords.size() < mLightCount + 1) GrowLights(mLightCount + 1);
    node->SetListIndex(static_cast<int32_t>(mLightCount));
    LightRecord &record = mLightRecords[mLightCount];
    record.mLight = light;
    record.mNode = node;
    record.mType = type;
    record.mLayerState[0] = layerState[0];
    record.mLayerState[1] = layerState[1];
    record.mFlag = flag;
    record.mCurrent = current;
    record.mFrame = *frame;
    nGZCompGeom::FramePlacement inverse;
    std::memcpy(&inverse, frame, sizeof inverse);
    record.mInverse = *inverse.Invert();
    ++mLightCount;
    if (!record.mCurrent) return;
    if (mCurrentLights.size() < mCurrentLightCount + 1) mCurrentLights.resize(mCurrentLightCount + 1);
    mCurrentLights[mCurrentLightCount++] = &record;
}

} // namespace nGZSceneGraph
