#include "cas/OutfitHelpers.h"

#include "rz/StringKeyParser.h"
#include "rz/cRZString.h"
#include "sg/CompositedTextureFactories.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cCompositionTreeIterators.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"

#include <cstring>

namespace nTSCASCore {

using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIExtension;
using nGZSceneGraph::cIGeometryNode;
using nGZSceneGraph::cIMaterialDefinition;
using nGZSceneGraph::cIObjectGraphNode;
using nGZSceneGraph::cIShape;
using nGZSceneGraph::cIShapeRefNode;

namespace {

constexpr uint32_t kPreloadTimeMs = 60000;
constexpr uint32_t kFullMask = 0xff;
constexpr uint32_t kGlobalGroup = 0x1c0532fa; // the scene graph's resources of the game's own packages

} // namespace

void __cdecl FindShapeWithSubset(cIShapeRefNode *shapes, const char *name, cIShape **outShape, cIGeometryNode **outMesh)
{
    *outShape = nullptr;
    *outMesh = nullptr;
    const nGZSceneGraph::cShapeRange range = shapes->GetShapesConst();
    for (cIShape **at = range.mFirst; at != range.mEnd; ++at) {
        cIShape *const shape = *at;
        auto *const mesh = static_cast<cIGeometryNode *>(shape->FirstPartObject());
        if (!mesh) continue;
        for (SubsetNames names(mesh); !names.AtEnd(); names.Next()) {
            if (_stricmp(names.Get(), name) == 0) {
                *outShape = shape;
                *outMesh = mesh;
                return;
            }
        }
    }
}

void __cdecl RemoveExtensionsOfKind(uint32_t iid, cIObjectGraphNode *node)
{
    for (cIExtension *extension = node->GetFirstExtension(); extension;) {
        cIExtension *const next = extension->GetNext();
        if (extension->IsKindOf(iid)) node->RemoveExtension(extension);
        extension = next;
    }
}

void __cdecl RemoveExtensionsOfKindInTree(uint32_t iid, cICompositionTreeNode *node)
{
    nGZSceneGraph::cCompositionTreeNodeRange range;
    node->MakeIterator44(&range, 0, nullptr);
    for (; !range.mCurrent->IsEqual(range.mEnd); range.mCurrent->Next()) RemoveExtensionsOfKind(iid, range.mCurrent->Get());
    if (range.mEnd) range.mEnd->Release();
    if (range.mBegin) range.mBegin->Release();
    if (range.mCurrent) range.mCurrent->Release();
}

bool __cdecl PreloadMaterialTextures(const cGZPersistResourceKey *material)
{
    ifaces::cITSPersistSystem *const persist = PersistSystem();
    cRZAutoRefCount<cIMaterialDefinition> definition;
    if (!GetResource(persist, material, cIMaterialDefinition::kIid, definition)) return false;

    const int32_t count = static_cast<int32_t>(definition->CountProperties());
    for (int32_t i = 0; i < count; ++i) {
        nGZSceneGraph::MaterialPropertyText property;
        definition->GetProperty(&property, i);
        if (!property.mValue) continue;
        const cRZString name(property.mName);
        if (static_cast<uint32_t>(name.Find("texturename", 0, false)) >= name.Strlen()) continue;

        cRZString texture(property.mValue);
        texture += "_txtr";
        StringKeyParser::Result parsed{};
        StringKeyParser::ParseKey(&parsed, texture.ToChar(), 0, nullptr);
        cGZPersistResourceKey key{parsed.value, parsed.id, parsed.hash24, parsed.crc32};
        persist->QueueResourceLoad(AsKey16(&key), 0, kPreloadTimeMs, 0, 0);
        if (key.group != kGlobalGroup) {
            key.group = kGlobalGroup;
            persist->QueueResourceLoad(AsKey16(&key), 0, kPreloadTimeMs, 0, 0);
        }
    }
    return true;
}

uint32_t __cdecl BuildLayeredMaterial(const std::vector<cIGZString *> *names, const std::vector<cIGZString *> *masks,
                                      cIGZString *out, uint8_t reloadExisting, uint8_t forceComposite, uint8_t hair,
                                      uint8_t rgba, const char *templateMaterial)
{
    const std::vector<uint32_t> amounts(names->size(), kFullMask);
    return nTSSG::BuildCompositeMaterialTextures(names, masks, &amounts, out, reloadExisting, forceComposite, hair, rgba,
                                                 templateMaterial);
}

} // namespace nTSCASCore
