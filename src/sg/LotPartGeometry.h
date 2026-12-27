#pragma once
// The bodies the terrain cutout, rug and curved pool geometry nodes share (one copy in the image): each keeps parts by name
// (mParts), the names each source filed (mNames) and one vertex format (mFormat) over a cBaseGeometryNode, so each is a
// template over the node class. nTSSG::cCurvedPoolGeometryNode shares Rebuild 0x316870 (with the helpers it calls) and
// the ListSubsetNames shape; its sources are pool ids rather than pointers.
#include "gz/GraphicServices.h" // GetCurrentDeviceCached
#include "gz/cDeviceDX.h"
#include "gz/cEventFaces.h" // nGZEvent::NullEventVTable
#include "gz/cIGZCOM.h"
#include "gz/cVertexArrayDX.h"
#include "gz/cVertexFormat.h"
#include "ifaces/cITSSGSystem.h"
#include "misc/SmallVirtuals.h" // cNullEvent
#include "rz/StaticGetters.h"   // GZCOM
#include "rz/cRZString.h"
#include "sg/SgSystemService.h"
#include "sg/cBaseGeometryNode.h"
#include "sg/cShape.h"

#include <cstdint>
#include <cstring>
#include <string>

namespace nTSSG::lotparts {

inline constexpr const char *kSubsetSeparator = "_sub["; // where a part name's material ends

// 0x3298b0 (cdecl): the scene graph system's shape called `name`, counted; null for a null name or none. The curved
// pool and terrain cutout nodes find their shapes with it.
__declspec(noinline) inline void __cdecl FindSceneNode(const char *name, nGZSceneGraph::cIShape **out)
{
    *out = nullptr;
    if (!name) return;
    const cRZString text(name);
    void *shape = nullptr;
    static_cast<ifaces::cITSSGSystem *>(GetCachedStateService())->FindShape(const_cast<char *>(text.ToChar()), &shape);
    *out = static_cast<nGZSceneGraph::cIShape *>(shape);
}

// 0x317970: every name `source` filed has its part erased, then the names.
template <class Node> void RemoveSource(Node &node, const void *source)
{
    const auto range = node.mNames.equal_range(source);
    for (auto it = range.first; it != range.second; ++it) node.mParts.erase(it->second);
    node.mNames.erase(source);
}

// Per name `source` filed, in order, an entry appended to `out`: its mName the name's text, its mMaterial the name up to
// the separator (none found, the whole name). True when `out` is not empty (also for entries it held before).
template <class Node, class Source> bool ListSubsetNames(const Node &node, Source source, GeometrySubsetNames *out)
{
    const auto range = node.mNames.equal_range(source);
    for (auto it = range.first; it != range.second; ++it) {
        const std::string &name = it->second;
        {
            const GeometrySubsetName blank;
            out->push_back(blank);
        }
        {
            const SubsetString full(name.c_str());
            out->back().mName = full;
        }
        const std::string material = name.substr(0, name.find(kSubsetSeparator));
        const SubsetString text(material.c_str());
        out->back().mMaterial = text;
    }
    return !out->empty();
}

// 0x316700: slot 53 per part (its name, vertex and index counts, the format, its box), slot 52's bounds into the render
// info and the first 24-byte record (made when missing).
template <class Node> void PassParts(Node &node, uint32_t *vertexTotal, uint32_t *indexTotal)
{
    uint32_t count = 0;
    for (auto &entry : node.mParts) {
        auto &part = entry.second;
        node.AddGroup(entry.first.c_str(), &count, vertexTotal, indexTotal, part.VertexCount(),
                      uint32_t(part.mIndices.size()), part.mFormat.mPtr, &part.mBox);
    }
    node.mRenderInfo.mElementCount = count;
    nGZCompGeom::BoundBox bounds;
    const nGZCompGeom::BoundBox *const result = node.ComputeBounds(&bounds);
    std::memcpy(&node.mRenderInfo.mBox, result, sizeof(nGZCompGeom::BoundBox)); // +0x60 .. +0x77
    if (node.mBoundingBoxes.empty()) {
        node.mBoundingBoxes.resize(1);
        node.mBoundsRecords = node.mBoundingBoxes.data();
        node.mBoundsInfo = 1;
    }
    std::memcpy(node.mBoundingBoxes.data(), &node.mRenderInfo.mBox, sizeof(nGZSceneGraph::cGeometryNodeRecord24));
}

// 0x317720: part `i`'s vertices copied, element by element (slot 54), into `lock` at its element's start.
template <class Node, class Part>
void FillVertices(Node &node, Part &part, uint8_t *lock, nGZGraphic4::cIVertexFormat *format, uint32_t i)
{
    const uint32_t stride = static_cast<int32_t>(format->GetStreamCount()) > 0 ? format->GetStreamSize(0) : 0;
    uint8_t *const dest = lock + node.mElements[i].mBaseVertex * stride;
    const uint32_t count = format->GetTotalElementCount();
    for (uint32_t j = 0; j < count; ++j) {
        nGZGraphic4::cVertexElement e;
        format->GetElement(&e, 0, j);
        node.CopyElement(dest, format, e.usage, e.index, part.mBuffers.Raw());
    }
}

// 0x3176c0: part `i`'s indices copied as they are into `indices` at its element's first index.
template <class Node, class Part> void FillIndices(const Node &node, const Part &part, uint16_t *indices, uint32_t i)
{
    const size_t count = part.mIndices.size();
    if (count) std::memcpy(indices + node.mElements[i].mFirstIndex, part.mIndices.data(), count * sizeof(uint16_t));
}

// 0x316a00: the vertex and index buffers made, locked and filled; a failure (a char * thrown and caught inside) resets
// the node.
template <class Node> void MakeDeviceBuffers(Node &node, uint32_t vertexTotal, uint32_t indexTotal)
{
    using nGZGraphic4::cIStaticVertexArray;
    constexpr uint32_t kComponentArrayClass = 0x3bffec52; // the director's static vertex component array
    constexpr uint32_t kIndexArrayClass = 0x9bfff0ea;     // and static vertex index array
    constexpr uint32_t kComponentArrayIid = 0xfbffec42;
    constexpr uint32_t kIndexArrayIid = 0xdbfff0de;
    constexpr uint32_t kArrayKind = 3;
    try {
        nGZGraphic4::cIDeviceDX *const device = nGZGraphic4::GetCurrentDeviceCached();
        if (!device || !device->IsDeviceReady()) return;
        if (!node.ResetDeviceState(false, false))
            throw static_cast<const char *>("Failed initialization of sw vertex declaration!");
        const uint32_t indexBytes = indexTotal * 2;

        cIGZCOM *com = GZCOM();
        node.mVertexArray.Reset();
        void *raw = nullptr;
        com->GetClassObject(kComponentArrayClass, kComponentArrayIid, &raw);
        node.mVertexArray.mPtr = static_cast<decltype(node.mVertexArray.mPtr)>(raw);
        auto *const vertices = static_cast<cIStaticVertexArray *>(node.mVertexArray.mPtr);
        if (!vertices->Create(device, vertexTotal, kArrayKind))
            throw static_cast<const char *>("Failed initialization of vertex component array!");
        uint8_t *const vertexLock = static_cast<uint8_t *>(vertices->Lock(1, 0, 0));
        uint32_t i = 0;
        for (auto &entry : node.mParts) {
            node.FillVertices(&entry.second, vertexLock, entry.second.mFormat.mPtr, i);
            ++i;
        }

        com = GZCOM();
        node.mIndexArray.Reset();
        raw = nullptr;
        com->GetClassObject(kIndexArrayClass, kIndexArrayIid, &raw);
        node.mIndexArray.mPtr = static_cast<decltype(node.mIndexArray.mPtr)>(raw);
        auto *const indices = static_cast<cIStaticVertexArray *>(node.mIndexArray.mPtr);
        if (!indices->Create(device, indexBytes, kArrayKind))
            throw static_cast<const char *>("Failed initialization of vertex index array!");
        uint16_t *const indexLock = static_cast<uint16_t *>(indices->Lock(1, 0, 0));
        i = 0;
        for (const auto &entry : node.mParts) {
            node.FillIndices(&entry.second, indexLock, i);
            ++i;
        }
        // ORIGINAL-BUG: with no indices (parts without triangles) neither array is unlocked: 0x316a00 tests the index
        // total before both Unlocks.
        if (indexTotal != 0) {
            static_cast<cIStaticVertexArray *>(node.mIndexArray.mPtr)->Unlock();
            static_cast<cIStaticVertexArray *>(node.mVertexArray.mPtr)->Unlock();
        }
    } catch (const char *) { // the original catches char * (.PAD) only: anything else a callee throws goes on up
        node.nGZSceneGraph::cGeometryNode::Reset();
    }
}

// 0x316870: the built state emptied, the elements made (slot 53 per part) and the bounds (slot 52), the device buffers
// filled when there are parts; the listeners told and asked.
template <class Node> void Rebuild(Node &node)
{
    node.mSubsets.clear();
    node.mElements.clear();
    node.mRecords.clear();
    node.mIndexArray.Reset();
    node.mVertexArray.Reset();
    node.mSecondStreamArray.Reset();
    node.ReleaseElementResources();
    uint32_t vertexTotal = 0;
    uint32_t indexTotal = 0;
    node.PassParts(&vertexTotal, &indexTotal);
    if (!node.mParts.empty()) node.MakeDeviceBuffers(vertexTotal, indexTotal);
    nGZEvent::cNullEvent event;
    node.NotifyListeners(Node::kBuiltEvent, 0, &event);
    node.AskListeners(Node::kBuiltQuery, 0, &event);
}

} // namespace nTSSG::lotparts
