// nTSSG::cLotImposterDisplay (lane 261112i, scenegraph row LT2c3c): the lot imposter's terrain shape, an indexed mesh of
// the lot's terrain group (positions and normals re-indexed through two maps, one group per subset) built into a new
// geometry node and handed to the lot's shadow node as a new shape; and the two shared helpers that find a subtree's
// first shape and its container. See sg/cLotImposterDisplay.h.
#include "sg/cLotImposterDisplay.h"

#include "gz/cGZEventReflector.h"     // ReleaseIteratorRange 0x146670
#include "gz/cIGZCOM.h"
#include "rz/StaticGetters.h"         // GZCOM
#include "sg/GeometrySelection.h"
#include "sg/SGUtilities.h"           // ShapeRefOfNodeOrSubtree, FillGeometryContainer, BindNamedBuilderItems
#include "sg/TerrainMeshParts.h"
#include "sg/cBoundingVolumeBuilder.h"
#include "sg/cGeometryNode.h"
#include "sg/cIndexedIterator.h"      // LinkedVectors3
#include "sg/cIndexedMeshBuilder.h"   // cIIndexedMeshBuilder, HeldString
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "ts/cTSLotInfo.h"

#include <unordered_map>
#include <vector>

namespace nTSSG {
namespace {

using nGZSceneGraph::cGeometryGroupInfo;
using nGZSceneGraph::cGeometryRange;
using nGZSceneGraph::cGeometryVector;
using nGZSceneGraph::cIBoundingVolumeBuilder;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIGeometryDataContainer;
using nGZSceneGraph::cIGeometryIterator;
using nGZSceneGraph::cIGeometryNode;
using nGZSceneGraph::cIIndexedMeshBuilder;
using nGZSceneGraph::cIShape;
using nGZSceneGraph::cIShapeRefNode;
using nGZSceneGraph::cShapeRange;
using nGZSceneGraph::GeometrySelection;

using namespace terrainmesh; // MakeObject, HeldRange, HeldSelection (shared with 0x29de40)

// BuildTerrainShape 0x2aff70.
constexpr uint32_t kGeometryNodeClass = 0x7ba3838c;
constexpr uint32_t kIndexedMeshBuilderClass = 0x9bffc10d;
constexpr uint32_t kBoundingVolumeBuilderClass = 0x1cfeceb8;
constexpr uint32_t kShapeClass = 0xfc6eb1f7;
constexpr char kTerrainText[] = "terrain";                                     // verified 0xdb30f4
constexpr char kSubsetFormat[] = "subset%d";                                   // verified 0xdb3968
// Static cRZString at 0x10d90c8: xrefs.py 0x10d90c8 shows only 3 refs in the image — XC slot 164 static init
// 0x138db0 (0x138df9, copies 36 bytes from .rdata 0xdb3854), read-only lookup here in BuildTerrainShape 0x2aff70
// (0x2b073e), and atexit destructor 0xd91420 (0xd91428); never written elsewhere.
constexpr char kTerrainMaterialName[] = "nhoodTerrainLightingMaterialImposter";
constexpr uint32_t kTrianglePrim = 2;
constexpr uint32_t kPositionIdentity = 0x5b830781;
constexpr uint32_t kNormalIdentity = 0x3b83078b;
constexpr uint32_t kBlockFormat = 2;
constexpr uint32_t kQuadCorners = 4;             // a position count this small or the lot's corner count: nothing built

// The positions of a vector range counted on a copy of it (the cursor cloned, the ends counted), as the original's
// range copy 0x167180 pattern does inline: cloned cursor, begin and end each AddRef'd, released end, begin, cursor.
uint32_t CountVectors(const cGeometryRange<cGeometryVector<3>> &range)
{
    cGeometryRange<cGeometryVector<3>> copy;
    copy.mCurrent = range.mCurrent->Clone();
    if (copy.mCurrent) copy.mCurrent->AddRef();
    copy.mBegin = range.mBegin;
    if (copy.mBegin) copy.mBegin->AddRef();
    copy.mEnd = range.mEnd;
    if (copy.mEnd) copy.mEnd->AddRef();
    uint32_t count = 0;
    while (!copy.mCurrent->IsEqual(copy.mEnd)) {
        copy.mCurrent->Next();
        ++count;
    }
    if (copy.mEnd) copy.mEnd->Release();
    if (copy.mBegin) copy.mBegin->Release();
    if (copy.mCurrent) copy.mCurrent->Release();
    return count;
}

} // namespace

bool __cdecl FirstShapeOfSubtree(cIGZUnknown *node, cIGZUnknown **out)
{
    auto *current = static_cast<cIShapeRefNode *>(
        nGZSceneGraph::ShapeRefOfNodeOrSubtree(reinterpret_cast<cICompositionTreeNode *>(node)));
    if (current) current->AddRef();
    if (!current) return false;
    if (current->HasChildren()) {
        do {
            if (current->ShapeCount() != 0) break;
            void *foundRaw = nullptr;
            // ORIGINAL-BUG: the first child is not checked; a shape-ref node with children but no first child faults.
            cICompositionTreeNode *child = current->GetFirstChild();
            const bool matched = child->QueryInterface(cIShapeRefNode::kIid, &foundRaw);
            auto *found = static_cast<cIShapeRefNode *>(foundRaw);
            if (matched && found != current) {
                // ORIGINAL-BUG: an answer of true with no face written leaves the walk without a node (the next call
                // faults).
                if (found) found->AddRef();
                cIShapeRefNode *old = current;
                current = found;
                if (old) old->Release();
            }
            if (found) found->Release();
            // ORIGINAL-BUG: when the first child is not a shape-ref node (or is this one), the walk stays put and asks
            // again; it only ends if the node's shape count or children change.
        } while (current->HasChildren());
    }
    if (static_cast<int32_t>(current->ShapeCount()) <= 0) {
        if (current) current->Release();
        return false;
    }
    const cShapeRange shapes = current->GetShapes();
    cIShape *shape = *shapes.mFirst;
    if (shape) shape->AddRef();
    if (shape) {
        void *outRaw = *out;
        const bool ok = shape->QueryInterface(cIShape::kIid, &outRaw);
        *out = static_cast<cIGZUnknown *>(outRaw);
        if (ok) {
            shape->Release();
            if (current) current->Release();
            return true;
        }
    }
    if (shape) shape->Release();
    if (current) current->Release();
    return false;
}

bool __cdecl FirstShapeOfNode(cIGZUnknown *node, cIGZUnknown **out)
{
    auto *current = static_cast<cIShapeRefNode *>(node);
    if (!current) return false;
    while (current->HasChildren()) {
        if (current->ShapeCount() != 0) break;
        void *foundRaw = nullptr;
        // ORIGINAL-BUG: as in FirstShapeOfSubtree, the first child is not checked.
        cICompositionTreeNode *child = current->GetFirstChild();
        // ORIGINAL-BUG: true with no face written moves the walk to null (the next call faults).
        const bool matched = child->QueryInterface(cIShapeRefNode::kIid, &foundRaw);
        auto *found = static_cast<cIShapeRefNode *>(foundRaw);
        if (matched) current = found;
        // The walk keeps the face it moved to after releasing it: the tree holds the node.
        if (found) found->Release();
    }
    if (static_cast<int32_t>(current->ShapeCount()) <= 0) return false;
    const cShapeRange shapes = current->GetShapes();
    cIShape *shape = *shapes.mFirst;
    if (shape) shape->AddRef();
    if (shape) {
        void *outRaw = *out;
        const bool ok = shape->QueryInterface(cIShape::kIid, &outRaw);
        *out = static_cast<cIGZUnknown *>(outRaw);
        if (ok) {
            shape->Release();
            return true;
        }
    }
    if (shape) shape->Release();
    return false;
}

bool __cdecl ContainerOfSubtree(cIGZUnknown *node, cIGZUnknown **out)
{
    cIGZUnknown *shape = nullptr;
    const bool found = FirstShapeOfSubtree(node, &shape) &&
                       nGZSceneGraph::FillGeometryContainer(reinterpret_cast<cICompositionTreeNode *>(shape), out);
    if (shape) shape->Release();
    return found;
}

bool __stdcall cLotImposterDisplay::BuildTerrainShape(LotEntry *entry, uint32_t lastSubset)
{
    if (!entry->refs[3].Get()) return false;
    cIGeometryNode *node = nullptr;
    MakeObject(kGeometryNodeClass, &node);
    if (!node) return false;
    cIIndexedMeshBuilder *mesh = nullptr;
    MakeObject(kIndexedMeshBuilderClass, &mesh);
    if (!mesh) {
        node->Release();
        return false;
    }
    node->AddPart(mesh); // by its cIGeometryBuilder face
    cIBoundingVolumeBuilder *bounds = nullptr;
    MakeObject(kBoundingVolumeBuilderClass, &bounds);
    node->AddPart(bounds); // its cIGeometryBuilder face, null when it failed
    mesh->Reset(false);

    bool built = true; // false only when the terrain's positions already match the lot's corners
    cIGeometryDataContainer *container = nullptr;
    if (ContainerOfSubtree(entry->refs[3].Get(), reinterpret_cast<cIGZUnknown **>(&container))) {
        HeldSelection selection(container, GeometrySelection::kAny, kTerrainText, kTrianglePrim);
        cGeometryGroupInfo group;
        selection.s.GroupInfo(&group, 0);
        HeldRange<uint16_t> indices, positionAliases, normalAliases;
        container->GetGroupVertexIndices(&indices.r, group.mIndex);
        container->GetLinkageAliases(&positionAliases.r, group.mLinkIndex, 0);
        container->GetLinkageAliases(&normalAliases.r, group.mLinkIndex, 1);
        const uint32_t positionAt = nGZSceneGraph::FindLinkedElementPosition(container, group.mLinkIndex,
                                                                             kPositionIdentity, 0, kBlockFormat);
        const uint32_t normalAt = nGZSceneGraph::FindLinkedElementPosition(container, group.mLinkIndex, kNormalIdentity,
                                                                           0, kBlockFormat);
        HeldRange<cGeometryVector<3>> positions;
        nGZSceneGraph::LinkedVectors3(&positions.r, container, group.mLinkIndex, positionAt);
        const uint32_t positionCount = CountVectors(positions.r);
        LotTileRect rect;
        static_cast<cITSLotInfo *>(entry->refs[0].Get())->GetInnerBounds(&rect.x0);
        // The lot's corner count, wrapping as the original's imul does.
        const uint32_t corners = (static_cast<uint32_t>(rect.y1) - static_cast<uint32_t>(rect.y0) + 1u) *
                                 (static_cast<uint32_t>(rect.x1) - static_cast<uint32_t>(rect.x0) + 1u);
        if (positionCount == kQuadCorners || positionCount == corners) {
            built = false;
        } else {
            HeldRange<cGeometryVector<3>> normals;
            nGZSceneGraph::LinkedVectors3(&normals.r, container, group.mLinkIndex, normalAt);
            std::unordered_map<int32_t, int32_t> positionOf, normalOf; // alias -> the vertex's place in the builder
            reinterpret_cast<SourcedRef *>(&positions.r)->Sync();
            for (int32_t i = 0; !positions.r.mCurrent->IsEqual(positions.r.mEnd); ++i) {
                const cGeometryVector<3> value = positions.r.mCurrent->Get();
                mesh->AddPosition(value.v);
                positionOf[positionAliases.r.mCurrent->At(i)] = i;
                positions.r.mCurrent->Next();
            }
            reinterpret_cast<SourcedRef *>(&normals.r)->Sync();
            for (int32_t i = 0; !normals.r.mCurrent->IsEqual(normals.r.mEnd); ++i) {
                const cGeometryVector<3> value = normals.r.mCurrent->Get();
                mesh->AddNormal(value.v);
                normalOf[normalAliases.r.mCurrent->At(i)] = i;
                normals.r.mCurrent->Next();
            }
            uint32_t subset = 0;
            do {
                nGZSceneGraph::indexedmesh::HeldString name;
                name.value.Sprintf(kSubsetFormat, subset);
                mesh->SetGroupName(name.value.ToChar());
                uint32_t j = 0;
                if (group.mIndexCount != 0) {
                    do {
                        mesh->MarkUnknown();
                        for (int corner = 0; corner < 3; ++corner) {
                            const uint16_t vertex = indices.r.mCurrent->At(j);
                            const int32_t position = positionOf[positionAliases.r.mCurrent->At(vertex)];
                            const uint16_t again = indices.r.mCurrent->At(j);
                            const int32_t normal = normalOf[normalAliases.r.mCurrent->At(again)];
                            mesh->AddPositionIndex(static_cast<uint32_t>(position));
                            mesh->AddNormalIndex(static_cast<uint32_t>(normal));
                            ++j;
                        }
                        mesh->CommitGroup();
                    } while (j < group.mIndexCount);
                }
            } while (++subset <= lastSubset);
        }
    }
    bool result = false;
    if (built) {
        mesh->Finish();
        cIShape *shape = nullptr;
        MakeObject(kShapeClass, &shape);
        // ORIGINAL-BUG: the shape is not checked; a failed create faults here.
        shape->AddPart(reinterpret_cast<cIGZUnknown *>(node), 0);
        nGZSceneGraph::BindNamedBuilderItems(kTerrainMaterialName,
                                             reinterpret_cast<cIGZUnknown *>(node), reinterpret_cast<cIGZUnknown *>(shape));
        static_cast<cIShapeRefNode *>(entry->refs[2].Get())->AddShape(shape);
        result = true;
        if (shape) shape->Release();
    }
    if (container) container->Release();
    if (bounds) bounds->Release();
    if (mesh) mesh->Release();
    if (node) node->Release();
    return result;
}

} // namespace nTSSG
