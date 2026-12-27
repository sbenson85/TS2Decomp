// The element, linkage, group, transform and name slots of nGZSceneGraph::cGeometryDataContainer's
// cIGeometryDataContainer face, and the virtual base's thunks. Indices are not range checked, as in the game.
#include "sg/cGeometryDataContainer.h"

#include "gz/cSGResource.h"

#include <cstring>

namespace nGZSceneGraph {

// ---- elements ----

uint32_t cGeometryDataContainer::CountElements() { return static_cast<uint32_t>(mElements.size()); } // 0xa70e10

// 0xa708d0: the element's six leading words.
cGeometryElementHeader *cGeometryDataContainer::GetElementHeader(cGeometryElementHeader *out, uint32_t index)
{
    const cGeometryElement &element = mElements[index];
    *out = {element.mIndex,      element.mNumber,      element.mIdentity,
            element.mRepetition, element.mBlockFormat, element.mSetFormat};
    return out;
}

void cGeometryDataContainer::SetElementSetFormat(uint32_t index, uint32_t value) // 0xa72d20
{
    mElements[index].mSetFormat = value;
}

// ---- linkages ----

uint32_t cGeometryDataContainer::CountLinkages() { return static_cast<uint32_t>(mLinkages.size()); } // 0xa70e30

// 0xa70d50
cGeometryLinkageHeader *cGeometryDataContainer::GetLinkageHeader(cGeometryLinkageHeader *out, uint32_t index)
{
    const cGeometryLinkage &linkage = mLinkages[index];
    *out = {linkage.mIndex, linkage.mActiveCount, linkage.mReferencedSize};
    return out;
}

// 0xa70b30: `which` 0 to 2 asks whether that alias list has entries, 3 whether the referenced size is above zero.
bool cGeometryDataContainer::LinkageHas(uint32_t index, uint32_t which)
{
    const cGeometryLinkage &linkage = mLinkages[index];
    if (which > 3) return false;
    if (which == 3) return linkage.mReferencedSize > 0;
    return linkage.mAliases[which].size() != 0;
}

// 0xa72fb0 eax-ignored: eax is the position argument loaded as the store's index, not a result
void cGeometryDataContainer::SetLinkageElement(uint32_t index, uint32_t position, uint16_t element)
{
    mLinkages[index].mElementIndices[position] = element;
}

// 0xa72dd0: a new referenced size empties the three alias lists.
void cGeometryDataContainer::SetLinkageReferencedSize(uint32_t index, uint32_t value)
{
    cGeometryLinkage &linkage = mLinkages[index];
    linkage.mReferencedSize = value;
    for (std::vector<uint16_t> &aliases : linkage.mAliases) aliases.clear();
}

// 0xa700b0: any other `which` does nothing.
void cGeometryDataContainer::ClearLinkageAliases(uint32_t index, uint32_t which)
{
    switch (which) {
    case 0: mLinkages[index].mAliases[0].clear(); break;
    case 1: mLinkages[index].mAliases[1].clear(); break;
    case 2: mLinkages[index].mAliases[2].clear(); break;
    default: break;
    }
}

// ---- groups ----

uint32_t cGeometryDataContainer::CountGroups() { return static_cast<uint32_t>(mGroups.size()); } // 0xa70e90

// 0xa71000
cGeometryGroupInfo *cGeometryDataContainer::GetGroupInfo(cGeometryGroupInfo *out, uint32_t index)
{
    const cGeometryGroup &group = mGroups[index];
    *out = {group.mIndex,     group.mPrimType,     group.mIndexCount, group.mLinkIndex,
            group.mDrawOrder, group.mName.c_str(), group.mBoneCount};
    return out;
}

// 0xa72e70: slot 21, then the draw order.
void cGeometryDataContainer::SetGroupVertexIndicesAndDrawOrder(uint32_t index, const uint16_t *data, uint32_t count,
                                                          int32_t drawOrder)
{
    SetGroupVertexIndices(index, data, count);
    mGroups[index].mDrawOrder = drawOrder;
}

// ---- transforms and names ----

uint32_t cGeometryDataContainer::CountTransforms() { return static_cast<uint32_t>(mTransforms.size()); } // 0xa70e70

cGeometryTransform *cGeometryDataContainer::GetTransform(cGeometryTransform *out, uint32_t index) // 0xa70eb0
{
    *out = mTransforms[index];
    return out;
}

uint32_t cGeometryDataContainer::CountNamePairs() { return static_cast<uint32_t>(mNamePairs.size()); } // 0xa70e50
const char *cGeometryDataContainer::GetNameFirst(uint32_t index) { return mNamePairs[index].first.c_str(); } // 0xa70da0
const char *cGeometryDataContainer::GetNameSecond(uint32_t index) { return mNamePairs[index].second.c_str(); } // 0xa70d80

// ---- the virtual base's thunks ----

namespace {

cSGResourceSubobject *ThunkTarget(uint8_t *thunkThis)
{
    int32_t displacement;
    std::memcpy(&displacement, thunkThis - sizeof(displacement), sizeof(displacement));
    return reinterpret_cast<cSGResourceSubobject *>(thunkThis - displacement - 0x50);
}

} // namespace

int32_t __fastcall cGeometryDataContainerAdapters::CompareIdentity(uint8_t *thunkThis, void *, void *other)
{
    return ThunkTarget(thunkThis)->CompareIdentity(other);
}

void *__fastcall cGeometryDataContainerAdapters::GetVirtualBase(uint8_t *thunkThis, void *, void *arg)
{
    return ThunkTarget(thunkThis)->GetVirtualBase(arg);
}

void *__fastcall cGeometryDataContainerAdapters::CopyKeyTo(uint8_t *thunkThis, void *, void *out)
{
    return ThunkTarget(thunkThis)->CopyKeyTo(out);
}

void __fastcall cGeometryDataContainerAdapters::SetFlag(uint8_t *thunkThis, void *, uint8_t value)
{
    ThunkTarget(thunkThis)->SetFlag(value);
}

uint8_t __fastcall cGeometryDataContainerAdapters::SetResource(uint8_t *thunkThis, void *, void *resource)
{
    return ThunkTarget(thunkThis)->SetResource(resource) ? 1 : 0;
}

} // namespace nGZSceneGraph
