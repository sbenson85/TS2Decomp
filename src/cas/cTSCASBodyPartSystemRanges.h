#pragma once
// Reading a geometry data container (nGZSceneGraph::cIGeometryDataContainer), shared by the body part system's sources
// (cTSCASBodyPartSystemMesh, ...Normals and ...Geometry.cpp) and the locked objects': the vertex elements looked up, the ranges
// held, and an element's points read and written back.
#include "cas/cTSCASBodyPartSystemTypes.h" // PartPoint
#include "sg/SGUtilities.h"
#include "sg/cGeometryDataContainerClass.h"

#include <cstdint>
#include <cstring>
#include <vector>

namespace nTSCASCore {

// The vertex elements looked up in a group's linkage: their identities ...
constexpr uint32_t kElementPosition = 0x5b830781;
constexpr uint32_t kElementNormal = 0x3b83078b;
constexpr uint32_t kElementUv = 0xbb8307ab;
constexpr uint32_t kElementMask = 0xdb830795;
constexpr uint32_t kElementVertexId = 0x114113c3;
constexpr uint32_t kElementSeamVertexId = 0x114113cd; // the game's name for it is "seamvertexid" (src/gz/cVertexFormat.cpp)
// ... and block formats: two floats, three floats, a dword.
constexpr uint32_t kBlockFormatUv = 1;
constexpr uint32_t kBlockFormatPoint = 2;
constexpr uint32_t kBlockFormatWord = 4;

// The first element of a linkage with this identity and block format (FoundElement: whether there is one).
inline nGZSceneGraph::cGeometryElementHeader FindElement(nGZSceneGraph::cIGeometryDataContainer *container, uint32_t linkage,
                                                         uint32_t identity, uint32_t blockFormat)
{
    nGZSceneGraph::cGeometryElementHeader found;
    return *nGZSceneGraph::FindLinkedElement(&found, container, linkage, identity, 0, blockFormat);
}
inline bool FoundElement(const nGZSceneGraph::cGeometryElementHeader &header)
{
    return static_cast<int32_t>(header.mIndex) != -1;
}

// A range a container's slot filled (`container->GetElementWords(&range.mRange, i)`): released as the original does, the
// ends first, then the cursor. One never filled is empty.
template <typename T> struct ScopedRange {
    nGZSceneGraph::cGeometryRange<T> mRange = {nullptr, nullptr, nullptr};
    ScopedRange() = default;
    ScopedRange(const ScopedRange &) = delete;
    ScopedRange &operator=(const ScopedRange &) = delete;
    ~ScopedRange()
    {
        if (mRange.mEnd != nullptr) mRange.mEnd->Release();
        if (mRange.mBegin != nullptr) mRange.mBegin->Release();
        if (mRange.mCurrent != nullptr) mRange.mCurrent->Release();
    }
    // The game's assignment (0xcdffa0): the cursor cloned through the source's slot 3, the two ends shared.
    void Assign(const ScopedRange &source)
    {
        Replace(mRange.mCurrent, source.mRange.mCurrent->Clone());
        Replace(mRange.mBegin, source.mRange.mBegin);
        Replace(mRange.mEnd, source.mRange.mEnd);
    }
    bool AtEnd() const { return mRange.mCurrent->IsEqual(mRange.mEnd); }
    void Next() { mRange.mCurrent->Next(); }
    T Get() const { return mRange.mCurrent->Get(); }
    T At(int32_t index) const { return mRange.mCurrent->At(index); }

private:
    static void Replace(nGZSceneGraph::cIGeometryIterator<T> *&slot, nGZSceneGraph::cIGeometryIterator<T> *value)
    {
        nGZSceneGraph::cIGeometryIterator<T> *const old = slot;
        if (value == old) return;
        if (value != nullptr) value->AddRef();
        slot = value;
        if (old != nullptr) old->Release();
    }
};

using IndexList = std::vector<uint16_t, CasAlloc<uint16_t>>;

inline void ReadIndices(ScopedRange<uint16_t> &it, IndexList &out)
{
    for (; !it.AtEnd(); it.Next()) out.push_back(it.Get());
}

inline void ReadPoints(ScopedRange<nGZSceneGraph::cGeometryVector<3>> &it, PartPointVector &out)
{
    for (; !it.AtEnd(); it.Next()) {
        const nGZSceneGraph::cGeometryVector<3> vec = it.Get();
        PartPoint p;
        std::memcpy(p.mXyz, vec.v, sizeof(p.mXyz));
        out.push_back(p);
    }
}

// Mesh slot 12: the element's points (count, data, bytes) and its indices (none when empty).
inline void Upload(nGZSceneGraph::cIGeometryDataContainer *mesh, uint32_t element, const PartPointVector &points,
                   const IndexList &indices)
{
    const uint32_t count = static_cast<uint32_t>(points.size());
    const uint32_t indexCount = static_cast<uint32_t>(indices.size());
    mesh->SetElementData(element, count, points.data(), count * sizeof(PartPoint),
                         indexCount != 0 ? indices.data() : nullptr, indexCount);
}

} // namespace nTSCASCore
