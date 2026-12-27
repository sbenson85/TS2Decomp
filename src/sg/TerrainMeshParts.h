#pragma once
// The pieces the two terrain mesh builders share (cLotImposterDisplay::BuildTerrainShape 0x2aff70 in
// sg/cLotImposterDisplayGeometry.cpp, cNHoodTerrain's BuildNHoodTerrainMesh 0x29de40 in
// ts/nTSSGNHoodOccupantManagerTerrain.cpp): slot calls, framework creates, and the ranges and selection held as the
// originals hold them.
#include "game/vtable.h"
#include "gz/cGZEventReflector.h" // ReleaseIteratorRange 0x146670
#include "gz/cIGZCOM.h"
#include "rz/StaticGetters.h"     // GZCOM
#include "sg/GeometrySelection.h"
#include "sg/cGeometryIterators.h"

#include <cstdint>
#include <vector>

namespace nTSSG {
namespace terrainmesh {

template <int kSlot, typename R = uint32_t, typename... A> __forceinline R Call(SlotObject object, A... args)
{
    return VirtualCall<R(__thiscall *)(void *, A...), kSlot>(object, args...);
}

// The framework's class object for classId by T's interface.
template <class T> void MakeObject(uint32_t classId, T **out)
{
    GZCOM()->GetClassObject(classId, T::kIid, reinterpret_cast<void **>(out));
}

// A range of counted iterators as the containers and LinkedVectors3 fill it; released end, begin, cursor (0x146670).
template <class T> struct HeldRange {
    nGZSceneGraph::cGeometryRange<T> r{};
    HeldRange() = default;
    HeldRange(const HeldRange &) = delete;
    HeldRange &operator=(const HeldRange &) = delete;
    ~HeldRange() { nGZEvent::ReleaseIteratorRange(reinterpret_cast<cIGZUnknown *const *>(&r)); }
};

// The selection as the originals hold it: the index list freed, then the container released.
struct HeldSelection {
    nGZSceneGraph::GeometrySelection s;
    HeldSelection(nGZSceneGraph::cIGeometryDataContainer *container, uint32_t linkIndex, const char *name,
                  uint32_t primType)
        : s(container, linkIndex, name, primType)
    {
    }
    HeldSelection(const HeldSelection &) = delete;
    HeldSelection &operator=(const HeldSelection &) = delete;
    ~HeldSelection()
    {
        std::vector<uint32_t>().swap(s.mIndices);
        if (s.mContainer) s.mContainer->Release();
    }
};

} // namespace terrainmesh
} // namespace nTSSG
