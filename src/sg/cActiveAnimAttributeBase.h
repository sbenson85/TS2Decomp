#pragma once
#include "sg/cActiveAnim.h"

#include <cstddef>
#include <cstdint>

// What the twin classes cActiveAnimAttribute and cActiveAnimCamera share (lane 261121e, row AN-6b; real C++ inheritance
// since lane 261122i). The two are cActiveAnim subclasses that are the same code but for their vtables, one string
// constant, one interface id and the bodies of their slots 9 and 10 and face slot 10 (Update): each is its own class
// (src/sg/cActiveAnimAttribute.{h,cpp}, cActiveAnimCamera.{h,cpp}), declared alike, and this file holds their interfaces
// and the bodies they share. RVAs are 1.18.0.187.
//
// `class X : public cActiveAnim, public virtual cIActiveAnimX` (the RTTI's order), laid out by MSVC 14.40 as the image's
// 0x68 bytes (static_asserts in the classes' headers; tests/anim_active_attr_life.h compares every word the constructor
// and the destructor write, face for face):
//   +0x00 the primary vtable (cActiveAnim's slots 0-8, then 9 FindOutlet and 10 MakeChannel), +0x04 vbptr, +0x08..+0x33
//   the cActiveAnim members, then
//   +0x34 std::vector<counted traversal> (a cFindAttributeNodesTraversal each, class 0x9d054f52), 0xc bytes
//   +0x40 +0x44 +0x48 +0x4c the data faces (cChannelData's cIChannelData face, counted through its virtual base), one
//         per component count 1, 2, 3 and 4 (typed as cChannelTypeF1..F4)
//   +0x50 vtordisp, +0x54 the cIGZUnknown, +0x58 vtordisp, +0x5c the cIActiveAnim face (its own vbptr at +0x60), +0x64
//   the cIActiveAnimX (only a vbptr: the factory finds the object's cIGZUnknown through it).
// The vbptr at +4 has rows 0x50 (the unknown), 0x58 (the face) and 0x60 (the cIActiveAnimX), relative to +4.
namespace nGZSceneDBAnim {

// The classes' interfaces (RTTI nGZSceneDBAnim::cIActiveAnimAttribute, iid 0x49f5f8a3; cIActiveAnimCamera, 0xad332890):
// no slots of their own, only a vbptr to cIActiveAnim (and through it cIGZUnknown).
class cIActiveAnimAttribute : public virtual cIActiveAnim {};
class cIActiveAnimCamera : public virtual cIActiveAnim {};

// The four data faces (+0x40..+0x4c) as both constructors make them and both destructors release them.
struct cActiveAnimDataFaces {
    // The constructor's part: face i a cChannelData from the class's pool (count i + 1), counted into data[i] and given
    // its channel type. A throw releases the faces made, the last first, and is passed on.
    static void Make(void *(&data)[4]);
    // The destructor's part: each face released and cleared, then each member released again from the last (the
    // members' own destructors: what a release stored back is released too).
    static void Release(void *(&data)[4]);
};

// The owner as that slot calls it: the request's cIChoreoRequest face, whose slot 2 is Update. Declared here because
// the answer is passed on, where cIChoreoRequest::Update returns nothing.
class cIActiveAnimOwner {
public:
    virtual void UnidentifiedSlot0() = 0; // cIChoreoRequest's slot 0 (Read); not called through this face
    virtual void UnidentifiedSlot1() = 0; // its slot 1 (Write); likewise
    virtual uint32_t Update(int32_t now) = 0;
};

// The cIActiveAnim face's slot 0 both classes' vtables point at (0x9f6f40, 21 bytes, through the vtordisp thunk
// shared_vf_9f6f2c): the animation's owner (face slot 12) is a choreography request; its slot 2 (its own update) with
// `now`, the answer passed on (the original tail-jumps).
uint32_t UpdateOwnerRequest(void *owner, int32_t now);

// The bodies of slots 9, 10, the face's slot 10 and the unknown's slot 0 that the two classes share but for a few
// differences (the Camera names a new outlet by the matched entry's own category, takes only children of kind 0xa,
// builds the entry's name always from slot 19, has no flag and no 0x4485a8db target; src/sg/cActiveAnimAttribute.cpp).
// C is the class.
template <class C> struct cActiveAnimOutletBodies {
    static constexpr bool kCamera = C::kCamera;
    static void FindOutlet(void *owner, void *nodes, const char *category, const char *name, uint32_t key, void *base,
                           void **out);
    static void MakeChannel(C *self, void *owner, void *node, void *target, void *outlet, uint8_t flag);
    static void Update(C *self);
    static bool QueryInterface(C *self, uint32_t iid, void **ppv);
};

} // namespace nGZSceneDBAnim
