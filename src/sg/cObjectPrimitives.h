#pragma once
// nTSSG::cObject's primitive bodies: the work the aggregate's slot 15 (the simulator's primitive dispatcher, 0x2616c0)
// hands to the object, lane 261126f. As in sg/cObjectPlacement.h the class itself is not declared yet, so the bodies are
// the hooks' entry points, each taking `this` as the game hands it (layout and member names: sg/cObject.h,
// cObjectMembers). Hooked at their RVAs (src/hook/tables/cObjectPrimitives.cpp).
//
// MakeNewCharacter (opcode 0x13) makes sims for the running tree: the stack object's id list (its slot 265) collects the
// ids Create-a-Sim's system service hands back. Its operand (8 bytes from +4 on; the bytes are local indices unless
// said otherwise):
//   +4 local: the new sim's fourth CreateSim argument     +5 local: the age mask (none or <= 0: a random single bit)
//   +6 local: the gender (1 gives 1, any other positive value 2, <= 0 one of them at random)
//   +7 / +8 (word), +0xa / +0xb (word): parents B and A, as the owner's slot 6 object resolves them (slot 7)
//   +0xd flags: bit 0 a child of two neighbours (CreateChild) rather than a new sim (CreateSim); bits 1 / 2 parent A / B
//       is a neighbour id rather than an object id; bit 3 the definition id is the owner's arguments 0 and 1, bit 4 the
//       owner's slot 289 object's (+0xa); bit 6 an outfit source, bit 7 it is the owner's arguments 2 and 3 rather than
//       the dword at +0xe (1: Downtown's "EP2 Downtownie Bin", else an object definition whose outfits are listed)
//   +0x12 local: the age index (0..3)                     +0x13 bit 0: no "characters made" message
// The child path runs twice: the first pass (the element's resume state 0) asks for the children and sets the state to
// 1; the next (state non-zero) answers 1 once every id the list holds is done (CAS slot 12), else 2 (run again).
#include "sg/cObject.h"

#include <cstdint>

namespace nTSSG {

struct cObjectPrimitivesBodies {
    // ---- aggregate slot 15 (`this` = the object + 0x13c) ----
    // 0x2616c0 RunPrimitive: `node` is the behaviour node (ifaces::cTSBehaviorNode: its parameter bytes, then its
    // opcode). Answers (true, `*result` set) MakeNewCharacter (0x13) and the primary's ChangeLight (0x6f), RayTrace
    // (0x78) and ChangeOutfit (0x79). Returns false for the rest; of those it also acts on:
    //   Expression (2): when the operand's data owner (+0xa) is 3 / 4 (an attribute of the owner / the stack object) and
    //     its field (+4, a word) is 0, attribute 0 is copied into +0x94; for 0x12 / 0x13 (person data) and field 0x51,
    //     the person's data 0x51 into +0x98 (when the object has a person face). `*result` is left alone.
    //   Snap (0x2e): `*result` = the object's OnEvent(1, "OnTryElement").
    //   SnapInto (0x71): the target (operand +4 kind byte, +5 id word, through the owner's resolver) gives its scene
    //     object into +0x90 (the old one released); if it does, `*result` = that object's OnEvent(1, "OnTryElement").
    //     Then the aggregate's component face (0x1a34f3f4), when there is one, gets its slot 10.
    // Throws the simulator's short error 0x17 when an object it needs is missing.
    static uint8_t __fastcall RunPrimitive(void *aggregate, void *, void *elem, void *node, int32_t *result);

    // ---- helpers (`this` = the object) ----
    // 0x267ee0: opcode 0x13 (`elem`: the running tree's stack element, ifaces::cTSTreeStackElem; `param`: the operand).
    // Returns 0 (no id list, or Create-a-Sim made no sim), 1 (done) or 2 (run again); throws the simulator's short error
    // codes: 0x15 no stack object, 0x6c its count is not positive, 0x7a no definition record, 0x94 the definition is not
    // allowed, 0x37 a parent is not a neighbour, 0x76 child count outside 1..10, 0x9e the parents do not fit (or an age
    // index outside 0..3), 8 a local index past the element's locals. Not inlined: RunPrimitive's test stands in for it.
    __declspec(noinline) static int32_t __fastcall MakeNewCharacter(void *object, void *, void *elem,
                                                                    const uint8_t *param);

    // ---- the primary's own slots (`this` = the object; `elem` the stack element, `param` the operand) ----
    // 0x267990 slot 7, ChangeLight (opcode 0x6f, lane 261126j): a target object's scene node gets a light strength
    // through the lighting manager (the state service's slot 49, its slot 14 SetObjectStrength). Operand:
    //   +5 flags: bit 0 the value at +9 is the owner's argument 1, bit 1 the percentage at +0xb its argument 0
    //   +6 kind byte, +7 id word: the target, as the owner's resolver (slot 6, its slot 7) names it
    //   +9 word: a value 0..300 (else 10) handed on as the call's last argument
    //   +0xb byte: the strength in percent, 0..100 (else 50)
    //   +0xc byte: 0xff, or the light's name: entry (signed) + 1 of string table 0x8e in the stack object's group
    // Returns 1; throws the simulator's short errors 0x17 no target, 0xa no stack object, 0x4d an empty name, 0x4c the
    // target has no scene node.
    __declspec(noinline) static int32_t __fastcall ChangeLight(void *object, void *, void *elem, const uint8_t *param);
    // 0x267c50 slot 6, ChangeOutfit (opcode 0x79, lane 261126j): a target person's outfit component (iid 0x1a34f3f4)
    // gets an outfit. Operand:
    //   +4 flags: bit 0 the outfit value is the stack object's data id (its info's slot 28; none when there is no
    //       stack object), else bit 1 the dword at +8, else bit 6 the owner's arguments 0 (low word) and 1 (high);
    //       bit 2 the outfit index is the object +5 / +6 names (the resolver) rather than the byte at +0xc; bit 3 the
    //       component's slot 4 afterwards; bit 4 handed on as the last argument; bit 5 person data 0x77 and 0x78 cleared
    //   +0xd kind byte, +0xe id word: the target, through the owner's resolver
    // Returns 1; throws 0x32 no target, 0x1c the target is not a person.
    __declspec(noinline) static int32_t __fastcall ChangeOutfit(void *object, void *, void *elem, const uint8_t *param);
    // 0x268b70 slot 8, RayTrace (opcode 0x78, lane 261126l): a ray from the source object through the scene, to the
    // target object or straight ahead; the owner's argument 0 gets what stopped it. Each end is an object (kind byte, id
    // word, through the owner's resolver; one that forwards its primitives stands for its tracker's main object) and a
    // place on it: a slot of one of its three slot lists (kind 1..3, index), or else (another kind, a slot with no key
    // or a key whose bone the scene node lacks) the centre of its scene node's bounds raised by half its height.
    // Operand:
    //   +4 mode: 0 to the target, 1 128 units along the source's +y (its bone's or scene node's rotation), else nothing
    //   +5 kind byte, +6 id word: the source           +8 slot list kind, +9 index: the place on it
    //   +0xc kind byte, +0xd id word: the target       +0xf slot list kind, +0x10 index: the place on it
    //   +0x13 bit 0: the ray goes on past kind-9 objects (each new one buys two passes of node flag 0x13)
    // The hits are walked nearest first: the object node above each (iid 0xfa1c39ed) and its simulator object. The
    // source's own nodes and objects linked with an end (slot 71) are passed over; the target answers 1 with its id in
    // argument 0; any other object stops the ray with 0 and its id. A node flagged 0x12 over floor, ground or a
    // structure stops it with -1 (when the point's tile value is non-zero, only on a flat tile); one flagged 0x13
    // uses a pass and makes the clear end -1 as well. A clear ray answers 1 with argument 0 = 0 (-1 and 0 after a 0x13).
    // Returns 0 without a scene; throws the simulator's short errors 0x17 an end object or its scene node missing, 0x1b
    // a slot index past its list.
    __declspec(noinline) static int32_t __fastcall RayTrace(void *object, void *, void *elem, const uint8_t *param);
};

} // namespace nTSSG
