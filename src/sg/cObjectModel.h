#pragma once
// nTSSG::cObject's model and look bodies, lane 261126q (layout and member names: sg/cObject.h, cObjectMembers): the
// model loaded into the object's tree (LoadModel, slot 78) and how that tree is drawn (SetColor, slot 93;
// SetDrawMode, slot 94), with the tree walks they share. As in sg/cObjectPlacement.h the class itself is not declared
// yet, so the slot bodies are the hooks' entry points, each taking `this` = the object + 0x144 as the game hands it
// (the derived classes' vtordisp thunks bring it there). Hooked at their RVAs (src/hook/tables/cObjectModel.cpp).
//
// How an object looks: its draw mode (+0xe8) picks the render groups ("layers") every renderable node in its tree is
// drawn in, and for most modes a colour every such node is tinted with (its behaviour attribute 0x8c798726, a
// cVector4fEvent). The colour is either fixed, the object's own (+0xe4, SetColor), or one of the state service's
// (its slot 78 by index). "WeatherLight" replaces the plain groups while the object is weather lit (+0x134, which
// LoadModel clears and the per-frame update keeps). The groups are found by name in the render-group registry.
#include "sg/cObject.h"

#include <cstdint>

namespace nGZSceneGraph {
class cITSEffectsExtension;
}

namespace nTSSG {

// 0x267560: the node's effects extension (FindExtension 0x0bb263d5), uncounted (released before it is returned).
nGZSceneGraph::cITSEffectsExtension *__cdecl FindEffectsExtension(nGZSceneGraph::cIObjectGraphNode *node);
// 0x267400: `remove` then `add` as layer bits on every renderable node (TestFlag 4) of the tree under `node`,
// skipping the subtrees of children with flag 0xf.
void __cdecl ReplaceLayerBitsInTree(nGZSceneGraph::cICompositionTreeNode *node, uint32_t add, uint32_t remove);
// 0x267490: the colour (four floats) as the behaviour attribute 0x8c798726 (with `index`) of every renderable node of
// the tree under `node`, skipping the same subtrees.
void __cdecl SetColourInTree(nGZSceneGraph::cICompositionTreeNode *node, uint32_t index, const float *colour);

struct cObjectModelBodies {
    // cIObject slot 78 (0x258e10): the model loaded into the object. `reload` first takes the old one apart (name,
    // skins, children, draw mode, attribute 0x47); without it a loaded object is left as it is. The model is `name`,
    // or (null) the owner's (ModelName); its resource from the state service (slot 23) is attached under the object
    // by the scene manager and skinned. False when the service had no resource for a name it was given.
    static uint8_t __fastcall LoadModel(void *face, void *, const char *name, uint8_t reload);
    // cIObject slot 93 (0x265a30): the object's colour (a, r, g, b bytes high to low) stored at +0xe4; when it differs
    // from the stored one, option 4 follows alpha, and in the tinted modes 3 and 4 the tree and the effects take it.
    static void __fastcall SetColor(void *face, void *, uint32_t argb);
    // cIObject slot 94 (0x265ff0): the draw mode (0-12) stored at +0xe8 and applied to the tree's layers and colour.
    static void __fastcall SetDrawMode(void *face, void *, int32_t mode);

    // ---- lane 261126t (sg/cObjectModelTree.cpp) ----
    // cIObject slot 79 (0x258cc0): the model resource `name` (the state service's slot 23, under the owner's info key)
    // attached under the object's model node (slot 125) by the scene manager. False without an owner, a node or a
    // resource.
    static uint8_t __fastcall AttachModelResource(void *face, void *, const char *name);
    // cIObject slot 80 (0x25b3f0): the resource node named `name` (with "_cres" added when it lacks it) taken off the
    // object's model node again.
    static void __fastcall DetachModelResource(void *face, void *, const char *name);
    // cIObject slot 81 (0x260d70): the object taken out of the world: the state service's object manager (slot 42) told
    // the owner's id, its lighting reset, every child removed and the object removed from its parent.
    static void __fastcall Unload(void *face, void *);
    // cIObject slot 82 (0x25f740): the per-frame refresh of what the object's place decides: its layer tags and room,
    // its lighting, its shadow, the objects it holds (its own, or for a multi-tile object every host's main object's),
    // and for a person with an animated component the world transform of its root bone kept at +0x118.
    static void __fastcall Refresh(void *face, void *);
    // cIObject slot 83 (0x265d20): the layer tag of every renderable node under the object (mask 0xf skipped): the
    // object's own (primary slot 12) when it has one, else the sky sample of the wall level at the node's ground
    // level; viewer nodes draw through a filter that leaves out the "InvisInReflections" group. Then the same for
    // every object the owner holds (but itself).
    static void __fastcall UpdateLayerTags(void *face, void *);
};

// 0x25cff0 (__thiscall on the object, which it does not read; ret 4): Refresh on the scene object of each of `owner`'s
// slotted children (cTSObject slots 66 / 69) that has one.
void __stdcall RefreshHeldObjects(ifaces::cTSObject *owner);

} // namespace nTSSG
