// nTSCASCore::cTSCASBodyPartSystem: slot 3, which empties the system's containers group by group. The face's `this` is the
// subobject at +0x1c; see cTSCASBodyPartSystem.h.
#include "cas/cTSCASBodyPartSystem.h"

namespace nTSCASCore {

namespace {

// A container the system owns emptied by a new one in its place.
template <typename Container> void Replace(Container *&container)
{
    delete container;
    container = new Container;
}

} // namespace

void BodyPartSystemIface::ClearData(uint32_t flags)
{
    if (flags & 1) {
        for (ArchetypeTable &archetypes : mArchetypes) archetypes.clear();
    }
    if (flags & 2) mModifiers.clear();
    if (flags & 8) {
        Replace(mMeshes);
        mGeometry.Clear();
        mLockedObjects.Clear();
        Replace(mShapes);
        Replace(mMaterials);
    }
    if (flags & 4) {
        Replace(mRegionMasks);
        Replace(mActiveRegions);
    }
    if (flags & 0x10) {
        Face()->ClearStacks();
        Replace(mRedoStack);
        Replace(mStack);
        Replace(mSnapshots);
    }
}

} // namespace nTSCASCore
