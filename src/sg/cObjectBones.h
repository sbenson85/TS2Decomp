#pragma once
// nTSSG::cObject's per-frame bones step and its helpers, lane 261126b (layout and member names: sg/cObject.h,
// cObjectMembers). As in sg/cObjectPlacement.h the class itself is not declared yet, so the bodies are the hooks'
// entry points, each taking the object as the game hands it (`this` = the object base). Hooked at their RVAs
// (src/hook/tables/cObjectBones.cpp).
//
// Every body here is a step of UpdateShownBones (0x26a700, lane 261126g), the first thing cObject::Update (cIObject
// slot 89) does each frame; no other code calls them (but HasFlag4bKind93, below). Its steps are kept out of line, as\n// in the original (each is its own hook, and the tests stand in for them under UpdateShownBones).
#include "sg/cObject.h"
#include "sg/cTSSGSystem.h"

#include <cstdint>

namespace nTSSG {

// 0x269ce0: the world-changed message (0xeb425393, data word 4) sent to the message server, when there is one.
// cObject::Unplace sends it too.
void __cdecl SendWorldChangedMessage();

struct cObjectBonesBodies {
    // 0x266700: an owner of kind 0x13 (one that never shows its shadow, cObjectPlacement's kNoShadowKind) that is
    // available shows in the scene tree while mSeasonShown is set, or while `inUse` is set and its attribute 47 is 0xb;
    // the tree's hidden flag (mTreeHidden, cIObject slot 119) is flipped when it disagrees. Not while mTreePinned is set.
    static __declspec(noinline) void __fastcall SyncKind13Hidden(void *object, void *, uint8_t inUse);
    // 0x265680: for an owner of kind 8 or 9, the footprint put at the owner's position and facing (`place`, when
    // mFootprintLifted is set) or taken off the last placed one (when mFootprintLifted is clear).
    static __declspec(noinline) void __fastcall SyncKind8Footprint(void *object, void *, uint8_t place);
    // 0x262880: the scale of the object the owner's slot 71 answers (its scene cObject brought up to date first),
    // 1 when there is none or it has no scene cObject.
    static __declspec(noinline) float __fastcall OtherObjectScale(void *object, void *);
    // 0x265780: for an owner that is part of a multi-tile object (its slot 138), the floor under each part (the
    // whole tile under the part's position) is hidden while `shown` and shown again otherwise; then the shadow
    // follows `shown` and the world-changed message is sent.
    static __declspec(noinline) void __fastcall ApplyShownToFloor(void *object, void *, uint8_t shown);
    // 0x266620 (also reached through the jump 0x266b20): for an owner of kind 0x13, the route message, start
    // (0xaf6129c0) or done (0xaf6129b0), with the owner, sent to the message server.
    static __declspec(noinline) void __fastcall SendRouteMessage(void *object, void *, uint8_t done);

    // 0x25dad0: whether the object stands outdoors while snow falls (the weather's slot 31 is 1 and its slot 29
    // nonzero) and its owner is not exempt (IsSnowExempt). Kinds 8 and 9 ask AnySegmentOutside; others ask the
    // world's outside support at the owner's position, and, when that says no but sets its second answer, count as
    // outdoors unless the wall partitions give a level at the position for either of two queries or the kind is 0xc.
    static __declspec(noinline) uint8_t __fastcall IsOutdoorsInSnow(void *object, void *);
    // 0x25d920: whether any of the object's wall segments (mSegments, turned by the owner's facing and
    // moved to its position) that the wall partitions know touches an outside quadrant on either side, as the
    // outside support (`support`, cWorldOutsideSupport's face at +8) answers. Only the first known segment is asked.
    static uint8_t __fastcall AnySegmentOutside(void *object, void *, void *support);

    // 0x26a700: the object's shown state brought up to date, once per detail frame (mLastDetailFrame follows the detail
    // object's slot 43): the fade scale (mFade: the cinematic camera's ObjectFade, else the lot fade by the
    // distance in front of the viewer, capped by OtherObjectScale), option 7 (drawn), attribute 47 (the draw mode,
    // cIObject slot 94; 4 while faded, the snow modes 0xa-0xc), the shown word +0xf4 (owner attribute 0x22) and its
    // followers (ApplyShownToFloor, SendRouteMessage, SyncKind8Footprint, option 0), SyncKind13Hidden, the colour
    // dword +0xec (owner attributes 0x39/0x48 for alpha, 0x49-0x4b; cIObject slot 93), option 2 (the level shown),
    // flag +0x82 (every option set; pushed to each shape-ref node's flags 0xa and 0x15) and flag +0x83 (the effects
    // extension's vf10 gets its negation).
    static void __fastcall UpdateShownBones(void *object, void *);
    // 0x25a4b0 (ret 8): the cinematic camera's fade of the object, 0..1 (1: not faded): an object near the line from
    // the camera (system slots 80 / 81, within the fade's camera distance) whose shape bounds lie between the camera
    // and the actors (slot 82) fades with how far in front of them it stands.
    static __declspec(noinline) float __fastcall ObjectFade(void *object, void *, void *system, const cTSSGSystem::ObjectFade *fade);
};

// 0x25d8d0: the object's attribute table flag 0x4b is 0x93 (false for no object). Also asked by 0x262580 and
// cObject vf12 0x264690 about the owner's slot-71 object.
bool __cdecl HasFlag4bKind93(ifaces::cTSObject *owner);
// 0x266bd0: an owner that never counts as snowed on: none, its slot 155 set, its slot-71 object HasFlag4bKind93,
// attribute 0x3b one of 2, 3, 0x52, 0x53, 0x67, 0x68, 0x76, or its object info's linked info's data id 0xc92cdb1.
bool __cdecl IsSnowExempt(ifaces::cTSObject *owner);

} // namespace nTSSG
