// nTSCASCore::cTSCASBodyPartSystem: the part slots of the cITSCASBodyPartSystem face (lane JA). The face's `this` is the
// subobject at +0x1c; see cTSCASBodyPartSystem.h.
#include "cas/cTSBodyPartData.h"
#include "cas/cTSCASBodyPartSystem.h"
#include "cas/cTSCASBodyPartSystemMesh.h"
#include "cas/cTSSkinBase.h"

#include "gz/cRZAutoRefCount.h"
#include "sg/SGUtilities.h" // FindNodeByName
#include "sg/cGeometryNode.h"
#include "sg/cShape.h"
#include "sg/cSkinExtension.h"
#include "simantics/ServiceRefVector.h"

#include <cstddef>
#include <cstring>

namespace nTSCASCore {

namespace {

using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIExtension;
using nGZSceneGraph::cIGeometryNode;
using nGZSceneGraph::cIShape;
using nGZSceneGraph::cISkinExtension;
using nGZSceneGraph::ShapeLodVector;

} // namespace

void BodyPartSystemIface::ApplyNames(const NameVector *names)
{
    for (const cRZString &name : *names) Face()->ApplyGuidText(name.ToChar(), 1, 0);
}

void BodyPartSystemIface::ApplyNamesValue0B(const NameVector *names)
{
    if (mAge == 0) return;
    Face()->ClearPartWeight(0, -1);
    Face()->ClearPartWeight(0xb, -1);
    ApplyNames(names);
}

void BodyPartSystemIface::ApplyNamesValue5(const NameVector *names)
{
    if (mAge == 0) return;
    Face()->ClearPartWeight(5, -1);
    ApplyNames(names);
}

void *BodyPartSystemIface::GetPart(uint32_t a, uint32_t b, uint32_t id)
{
    return System()->GetPartShape(a, b, id)->mShape.Get();
}

uint8_t BodyPartSystemIface::ApplyToAllParts(void *target)
{
    if (target == nullptr) return 0;
    auto *const points = static_cast<cITSBodyPartData *>(target);
    points->Clear();
    cTSCASBodyPartSystem *const system = System();
    uint8_t result = 1;
    for (const uint32_t a : mListA) {
        for (const uint32_t b : mListB) {
            if (mAge == 0) {
                for (const uint32_t c : mListC) {
                    result &= system->ExportPartPoints(points, a, b, c, true, true);
                }
            } else {
                for (const uint32_t c : mListC) {
                    result &= system->ExportPartPoints(points, a, b, c, true, false);
                }
                system->AverageMeshSeams(a, b, false, false);
                for (const uint32_t c : mListC) {
                    result &= system->ExportPartPoints(points, a, b, c, false, true);
                }
            }
        }
    }
    return result;
}

uint8_t BodyPartSystemIface::ApplyToChildren(uint32_t a, uint32_t b, void *target)
{
    if (target == nullptr) return 0;
    uint8_t result = 1;
    for (const uint32_t id : mListC) {
        cIShape *const part = ShapeOf(a, b, id);
        if (part == nullptr) continue;
        // Once for each skin of the shape that belongs to a node.
        cIExtension *extension = part->GetFirstExtension();
        while (extension != nullptr) {
            cRZAutoRefCount<cISkinExtension> skin;
            if (extension->QueryInterface(cISkinExtension::kIid, skin.AsPPVoid()) && skin->GetOwner() != nullptr) {
                cRZAutoRefCount<cICompositionTreeNode> node; // the original asks the system itself for the interface
                if (System()->QueryInterface(cICompositionTreeNode::kIid, node.AsPPVoid())) {
                    result &= static_cast<uint8_t>(Face()->ApplyBoneAdjusts(a, b, id, node.Get()));
                }
            }
            extension = extension->GetNext();
        }
    }
    for (const uint32_t id : mListC) {
        result &= static_cast<uint8_t>(Face()->ApplyBoneAdjusts(a, b, id, target));
    }
    return result;
}

bool BodyPartSystemIface::GetNodeTransform(uint32_t a, uint32_t b, const char *name, void *position, void *rotation)
{
    // The part's resource, held for the duration.
    const cRZAutoRefCount<cICompositionTreeNode> root(static_cast<cICompositionTreeNode *>(System()->GetPartResource(a, b, 0)));
    if (!root) return false;
    nGZSceneGraph::cITransformNode *const node = nGZSceneGraph::FindNodeByName(name, root.Get(), 0xf);
    if (node == nullptr) return false;
    std::memcpy(position, node->GetLocalTransform().Translation(), 3 * sizeof(float));
    std::memcpy(rotation, node->GetLocalTransform().Rotation(), 4 * sizeof(float));
    return true;
}

void BodyPartSystemIface::RefreshPart(uint32_t a, uint32_t b, uint32_t id)
{
    const cRZAutoRefCount<cIShape> part(ShapeOf(a, b, id));
    if (part) {
        ShapeLodVector lods;
        part->GetPartLods(&lods);
        for (const int32_t lod : lods) {
            // The part's own geometry is not tested for null. Levels other than 0 only while the byte at +0x120 is set.
            if (lod == 0 || Face()->GetByte120() != 0) static_cast<cIGeometryNode *>(part->PartObjectAtLod2(lod))->Rebuild();
        }
    }
    ServiceRefVector linked{};
    Face()->CollectLinkedParts(a, b, id, &linked, nullptr, nullptr);
    for (void **object = linked.mFirst; object != linked.mLast; ++object) {
        auto *const shape = static_cast<cIShape *>(*object);
        ShapeLodVector lods;
        shape->GetPartLods(&lods);
        for (const int32_t lod : lods) {
            if (lod != 0 && Face()->GetByte120() == 0) continue;
            auto *const geometry = static_cast<cIGeometryNode *>(shape->PartObjectAtLod2(lod));
            if (geometry != nullptr) geometry->Rebuild();
        }
    }
    linked.ReleaseAndFree();
}

void BodyPartSystemIface::CollectLinkedParts(uint32_t a, uint32_t b, uint32_t id, ServiceRefVector *objects, IdVector *values,
                                             GuidVector *guids)
{
    cIShape *const part = ShapeOf(a, b, id);
    if (part == nullptr) return;
    ShapeLodVector lods;
    part->GetPartLods(&lods);
    if (lods.empty()) return;
    for (const auto &held : System()->GetOrLoadPartMesh(a, b, id, lods[0])->mLinks) {
        const cTSCASLockedObject *const link = held.Get();
        if (link == nullptr || !link->mEnabled || !link->mShape) continue;
        // An empty reference appended, then the shape assigned into it, as in the original.
        objects->PushBack(nullptr);
        link->mShape->AddRef();
        objects->mLast[-1] = link->mShape.Get();
        if (values != nullptr) values->push_back(link->Category());
        if (guids != nullptr) {
            CasGuid guid{};
            std::memcpy(&guid, link->Subtype() == 8 ? &link->Family() : GetZeroResourceKey(), sizeof(guid));
            guids->push_back(guid);
        }
    }
}

} // namespace nTSCASCore
