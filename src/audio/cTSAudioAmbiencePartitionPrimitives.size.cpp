// The ambience's partition primitives (see the header).
#include "audio/cTSAudioAmbiencePartitionPrimitives.h"

#include "audio/cTSAudioAmbienceScenePartition.h"

using namespace audioambience;

namespace {

bool AddCentre(cITSAudioAmbienceScenePartition &partition, AudioAmbiencePointList &points)
{
    points.push_back(*partition.GetPosition());
    return true;
}

} // namespace

// ---- cTSAudioAmbiencePartitionPrimitiveBase -------------------------------------------------------------------------------

cTSAudioAmbiencePartitionPrimitiveBase::cTSAudioAmbiencePartitionPrimitiveBase(uint32_t id) : mId(id) {}

cTSAudioAmbiencePartitionPrimitiveBase::~cTSAudioAmbiencePartitionPrimitiveBase() = default;

bool cTSAudioAmbiencePartitionPrimitiveBase::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != cITSAudioAmbiencePartitionPrimitive::kIID && riid != cITSAudioAmbiencePrimitive::kIID) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSAudioAmbiencePartitionPrimitiveBase::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

bool cTSAudioAmbiencePartitionPrimitiveBase::AddMiddleOfNodes(cITSAudioAmbienceScenePartition *partition, uint32_t typeId,
                                                              AudioAmbiencePointList *points)
{
    if (!partition) return false;
    nGZCompGeom::Vec3 sum{0.0f, 0.0f, 0.0f};
    uint32_t count = 0;
    for (cITSAudioAmbienceSceneNode *const node : *partition->GetNodes()) {
        if (node->GetTypeId() != typeId) continue;
        const nGZCompGeom::Vec3 *const position = node->GetPosition();
        sum.x += position->x;
        sum.y += position->y;
        sum.z += position->z;
        ++count;
    }
    if (count == 0) return false;
    const float nodes = static_cast<float>(count);
    points->push_back({sum.x / nodes, sum.y / nodes, sum.z / nodes});
    return true;
}

// ---- the primitives -------------------------------------------------------------------------------------------------------

bool cTSAudioAmbiencePartitionPrimitiveIsFlora::Test(cITSAudioAmbienceScenePartition *partition, AudioAmbiencePointList *points)
{
    return AddMiddleOfNodes(partition, kFloraNode, points);
}

bool cTSAudioAmbiencePartitionPrimitiveIsEmpty::Test(cITSAudioAmbienceScenePartition *partition, AudioAmbiencePointList *points)
{
    return partition->GetNodes()->empty() && AddCentre(*partition, *points);
}

bool cTSAudioAmbiencePartitionPrimitiveIsWater::Test(cITSAudioAmbienceScenePartition *partition, AudioAmbiencePointList *points)
{
    return AddMiddleOfNodes(partition, kWaterNode, points);
}

bool cTSAudioAmbiencePartitionPrimitiveIsOutside::Test(cITSAudioAmbienceScenePartition *partition, AudioAmbiencePointList *points)
{
    return !partition->HasTypeMask(kIndoorsNode) && AddCentre(*partition, *points);
}

bool cTSAudioAmbiencePartitionPrimitiveIsInside::Test(cITSAudioAmbienceScenePartition *partition, AudioAmbiencePointList *points)
{
    return partition->HasTypeMask(kIndoorsNode) && AddCentre(*partition, *points);
}

bool cTSAudioAmbiencePartitionPrimitiveIsImposter::Test(cITSAudioAmbienceScenePartition *partition, AudioAmbiencePointList *points)
{
    return partition->HasTypeMask(kLotNode) && AddCentre(*partition, *points);
}

bool cTSAudioAmbiencePartitionPrimitiveIsTombstone::Test(cITSAudioAmbienceScenePartition *partition, AudioAmbiencePointList *points)
{
    return partition->HasTypeMask(kTombstoneNode) && partition->HasFlagsMask(kTombstoneFlag) &&
           AddCentre(*partition, *points);
}

bool cTSAudioAmbiencePartitionPrimitiveIsBeach::Test(cITSAudioAmbienceScenePartition *partition, AudioAmbiencePointList *points)
{
    return AddMiddleOfNodes(partition, kBeachNode, points);
}

// ---- the class factories --------------------------------------------------------------------------------------------------

cIGZUnknown *__cdecl cTSAudioAmbiencePartitionPrimitiveIsFlora::Create()
{
    return new cTSAudioAmbiencePartitionPrimitiveIsFlora;
}
cIGZUnknown *__cdecl cTSAudioAmbiencePartitionPrimitiveIsEmpty::Create()
{
    return new cTSAudioAmbiencePartitionPrimitiveIsEmpty;
}
cIGZUnknown *__cdecl cTSAudioAmbiencePartitionPrimitiveIsWater::Create()
{
    return new cTSAudioAmbiencePartitionPrimitiveIsWater;
}
cIGZUnknown *__cdecl cTSAudioAmbiencePartitionPrimitiveIsOutside::Create()
{
    return new cTSAudioAmbiencePartitionPrimitiveIsOutside;
}
cIGZUnknown *__cdecl cTSAudioAmbiencePartitionPrimitiveIsInside::Create()
{
    return new cTSAudioAmbiencePartitionPrimitiveIsInside;
}
cIGZUnknown *__cdecl cTSAudioAmbiencePartitionPrimitiveIsImposter::Create()
{
    return new cTSAudioAmbiencePartitionPrimitiveIsImposter;
}
cIGZUnknown *__cdecl cTSAudioAmbiencePartitionPrimitiveIsTombstone::Create()
{
    return new cTSAudioAmbiencePartitionPrimitiveIsTombstone;
}
cIGZUnknown *__cdecl cTSAudioAmbiencePartitionPrimitiveIsBeach::Create()
{
    return new cTSAudioAmbiencePartitionPrimitiveIsBeach;
}
