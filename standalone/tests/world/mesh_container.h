#pragma once
// An empty mesh container (GMDC) for the suites that build one, and gmdc_summary.h's line for what is in it.
#include "gmdc_summary.h"
#include "sg/cGeometryDataContainerClass.h"

namespace golden {

using MeshContainer = nGZSceneGraph::cGeometryDataContainer;

// Counted once: the caller's, given back with `ReleaseContainer`.
inline MeshContainer &NewContainer()
{
    auto *const container = new MeshContainer;
    static_cast<nGZSceneGraph::cISGResource *>(container)->AddRef();
    return *container;
}
inline void ReleaseContainer(MeshContainer &container)
{
    static_cast<nGZSceneGraph::cISGResource &>(container).Release();
}

} // namespace golden
