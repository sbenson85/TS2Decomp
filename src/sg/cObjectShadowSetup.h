#pragma once
// nTSSG::cObject's shadow and render-layer setup (primary slot 5) and its two room-level questions (slots 11 and 12),
// with their helpers. Lane 261126s; layout and member names: sg/cObject.h (cObjectMembers). As in sg/cObjectBones.h
// the class itself is not declared yet, so the bodies are the hooks' entry points, each taking the object as the game
// hands it (`this` = the object base). Hooked at their RVAs (src/hook/tables/cObjectFootprint.cpp).
#include "sg/cObject.h"

#include <cstdint>

class cIGZUnknown;

namespace ifaces {
class cTSObject;
}

namespace nTSSG {

// 0x25dcf0 (cdecl): the two object data ids (TokenObjectInfo::GetDataId) that never have a ceiling above them for
// HasCeilingAbove: 0xf37e5ae0 and 0xecbbdc6f.
uint8_t __cdecl IsNoCeilingDataId(uint32_t dataId);
// 0x1d4ab0 (cdecl, 28 callers): `object`'s interface `iid` into the reference `out` (cleared first, then the
// QueryInterface answer, counted); `out` returned. `unused` is never read.
void **__cdecl QueryInterfaceRef(void **out, cIGZUnknown *object, uint32_t iid, uint32_t unused);
// 0x259b00 (cdecl): a shape reference node (flag 4) with at least one shape at `node` or under it, skipping the
// children with flag 0xf (and what is under them).
uint8_t __cdecl SubtreeHasShapes(nGZSceneGraph::cICompositionTreeNode *node);
// 0x25b560 (cdecl): the first room level other than `base` the wall partitions report (GetLevelAt, mode 0, 1) at
// `position` moved by each host's tile position less the first one's, walking the linked object's multi-tile hosts
// (interface 0x5a6216f6, GetHost then GetNextHost); `base` when it forwards no primitives or none differs.
int16_t __cdecl FindHostLevel(ifaces::cTSObject *linked, int16_t base, const float *position);

struct cObjectShadowSetupBodies {
    // 0x263100 (ret 4): see cObject.h (SetupShadowAndLayers). Casting a shadow needs shapes under the object's node
    // and a model not named "nullModel"; then (only when it casts) the render layers by the owner's kind and data id,
    // its room (unless the owner overrides its lighting), the lighting manager's preparation, the light strength of
    // every shape reference tagged "..._designmodelight", in design mode the skins' design-mode materials, and the
    // shapes' vertical extent handed to the owner.
    static __declspec(noinline) void __fastcall SetupShadowAndLayers(void *object, void *, uint8_t wasUnloaded);
    // 0x266cd0 (ret 8): see cObject.h (HasCeilingAbove). Never for kinds 2 and 8-12, attribute 0x3b of 8, the two
    // IsNoCeilingDataId ids or attribute 0x62's bits 0 and 1; otherwise the owner must stand in a room (its level by
    // GetLevelAt, mode 1, 1, neither 0 nor 0xffff) on a level below `levelLimit`, and the level above must have a
    // floor or be a room.
    static __declspec(noinline) uint8_t __fastcall HasCeilingAbove(void *object, void *, uint8_t enable,
                                                                  int32_t levelLimit);
    // 0x264690 (ret 4): see cObject.h (GetSkySampleKey). Only for a kind-2 owner whose linked object HasFlag4bKind93
    // and has a model interface (0xfa1c39f7, 0xfa1c39ed): the room level at the owner's position (mode 0, 0), or when
    // that is 0 the linked object's FindHostLevel (unless it answers -1), as SkySampleKey into `out`.
    static __declspec(noinline) uint8_t __fastcall GetSkySampleKey(void *object, void *, int32_t *out);
};

} // namespace nTSSG
