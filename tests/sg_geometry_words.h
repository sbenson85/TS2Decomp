// The geometry node's element head and render info as the words they are in memory, for fills and comparisons.
#pragma once

#include <cstdint>

#include "sg/cGeometryNode.h"

inline uint32_t (&ElementWords(const nGZSceneGraph::cGeometryNodeElement &e))[13]
{
    return *reinterpret_cast<uint32_t (*)[13]>(const_cast<uint32_t *>(&e.mVertexCount));
}

inline uint32_t (&InfoWords(const nGZSceneGraph::cGeometryRenderInfo &info))[11]
{
    return *reinterpret_cast<uint32_t (*)[11]>(const_cast<uint32_t *>(&info.mElementCount));
}
