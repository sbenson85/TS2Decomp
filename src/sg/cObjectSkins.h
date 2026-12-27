#pragma once
// nTSSG::cObject's skin, cutout and camera bodies behind its cIObject face, lane 261126r (layout and member names:
// sg/cObject.h, cObjectMembers). As in sg/cObjectPlacement.h the class itself is not declared yet, so the bodies are the
// hooks' entry points, each taking `this` as the game hands it: the object + 0x144 for the cIObject slots (the derived
// classes' vtordisp thunks bring it there), the object + 0x7c for the bounded-node template's Clone (the cIObject face
// as the template instance places it), the object for the helper. Hooked at their RVAs (src/hook/tables/cObjectSkins.cpp).
//
// The skins: an object's model carries skin extensions (NextSkinExtension), each binding subsets of the model's shapes
// to materials. ApplySkinMaterial (slot 103) rebinds one extension's subset to a material: when the subset has a cutout
// (ApplySubsetCutout, slot 106, keeps them by subset in mCutouts at +0x100) the material is first swapped for its cutout
// variant (MakeCutoutMaterial), the design-mode light of the old and the new material ("<material>_designmodelight",
// when the object has a light ref node of that name) is dimmed and lit, and the subset's slave subsets (the extension's
// shapes' lists) get the material with their own subset name in part 1 (unless their material is a "NULL" one and the
// caller did not force it).
#include "sg/cObject.h"

#include <cstdint>

namespace ifaces {
class cTSObject;
}
namespace nGZSceneGraph {
class cISkinExtension;
class cINodeCloneContext;
} // namespace nGZSceneGraph

namespace nTSSG {

// 0x25b150: the material manager's cutout variant of `material`: a clone of its definition named
// "<material without any -cutout- part>-cutout-<cutout>" with the property stdMatCutoutTextureName = `cutout`, added
// to the manager (AddMaterial flags 2); the new material's index.
__declspec(noinline) uint32_t __cdecl MakeCutoutMaterial(const char *material, const char *cutout);

struct cObjectSkinBodies {
    // ---- helper (`this` = the object) ----
    // 0x25d260 (ret 4): whether one of the object's light ref nodes (iterator 43 over branch mask 0xf, interface
    // 0x53d200a) has the tag `name` (case-insensitive).
    __declspec(noinline) static bool __fastcall HasLightRefNamed(void *object, void *, const char *name);

    // ---- cIObject slots (`this` = the object + 0x144) ----
    // 102 (0x2629b0, ret 4): for each skin extension's mapped names that start with '#', the keys of
    // "<name>_txmt" (type 0x49596978) and "<name>_txtr" (type 0x1c4a276c) handed to `sink` (its slot 0).
    static void __fastcall AddSkinTextureKeys(void *face, void *, void *sink);
    // 103 (0x261c30, ret 16): see the header comment.
    __declspec(noinline) static void __fastcall ApplySkinMaterial(void *face, void *, nGZSceneGraph::cISkinExtension *extension,
                                                                  const char *material, const char *subset, uint8_t force);
    // 105 (0x25c920, ret 4): the material name of `subset` in the first skin extension with a shape listing it, or null.
    static const char *__fastcall SubsetMaterialName(void *face, void *, const char *subset);
    // 106 (0x2588f0, ret 12): every skin extension's `subset` rebound to the cutout variant of `material`, and the cutout
    // kept for the subset (lowercased) in mCutouts.
    __declspec(noinline) static void __fastcall ApplySubsetCutout(void *face, void *, const char *subset, const char *material,
                                                                  const char *cutout);
    // 118 (0x259c70): the active camera, when it is the Sims 1 style controller, set to follow the object's named node
    // (or its "root_trans"), named by the object's name.
    static void __fastcall FollowWithCamera(void *face, void *);
    // 119 (0x25d7d0, ret 8): flag 0xe of each node under the object (iterator 44, mask 0xf, interface 0xa516cd10) set to
    // `hidden`; mTreeHidden = hidden, the word at +0xf4 = 0, mTreePinned = pinned.
    static void __fastcall SetTreeHidden(void *face, void *, uint32_t hidden, uint32_t pinned);
    // 122 (0x25a2a0, ret 4): the owner, or (for a multi-tile owner that forwards primitives) the part of its tracker
    // nearest to `point` (the parts' positions on the ground).
    static ifaces::cTSObject *__fastcall NearestPart(void *face, void *, const float *point);
    // 125 (0x25c730, ret 4): the object's resource node (FindNodeOfKindByName "<name>_cres", kind 0xe519c92c) in *out,
    // when the object has a name.
    static uint8_t __fastcall FindResourceNode(void *face, void *, void **out);

    // ---- cObject's own overrides of the bounded node's slots ----
    // 15 (0x25a180, ret 16; `this` = the object + 0x7c): a copy of the object's node part as a plain cTransformNode
    // (made, or the context's clone), the Impl copied in unless `mode` is 2, viewed as `iid` in *out.
    static void __fastcall Clone(void *node, void *, uint32_t mode, uint32_t iid, void **out,
                                 nGZSceneGraph::cINodeCloneContext *context);
    // 25 (0x2673d0, ret 4): cObject's class (0xfa1c39ed) or the bounded node Impl's (cBoundedNodeImpl::IsKindOf).
    static bool __fastcall IsKindOf(void *face, void *, uint32_t iid);
    // 30 (0x267800) / 50 (0x2678d0), ret 4: the traversal's object visitor (interface 0x9a2e59ac / read-only 0x5a355ad5,
    // its slot 16) visits the object; a traversal without one visits it as a generic node (its slot 6).
    static void __fastcall Accept(void *face, void *, nGZSceneGraph::cICompositionTreeTraversal *traversal);
    static void __fastcall AcceptReadOnly(void *face, void *, nGZSceneGraph::cICompositionTreeTraversal *traversal);
};

} // namespace nTSSG
