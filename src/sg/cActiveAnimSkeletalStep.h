#pragma once
// The phases of cActiveAnimSkeletal::Step (0x9f8610; lane 261121h), shared by src/sg/cActiveAnimSkeletalStep*.cpp.
// Internal to those files. Every object below is the image's (or another class's) and is reached through raw slots;
// the receivers are named at each call.
#include "rz/cRZString.h"
#include "sg/cActiveAnimSkeletal.h"

#include <cstdint>

namespace nGZSceneDBAnim {
class cChannelUber;
class cIChannelUberOutlet;
} // namespace nGZSceneDBAnim

namespace nGZSceneDBAnim::skeletal_step {

// The step's arguments (the bytes already narrowed).
struct Args {
    void *node;      // the animation's node (cICompositionTreeNode)
    void *queue;     // the queue (its primary vtable)
    void *rig;       // cIChoreoRequest
    void *resource;  // the resource
    void *target;    // the resource's target
    void *channel;   // the channel stepped
    void *second;    // the pair's second channel
    void *channelOf; // the item's or chain's channel
    void *ikChannel; // the IK target's channel
    uint8_t alt;     // the rig's flag
    uint8_t ik;      // whether IK drives the channel
    void *word1;     // the rig's value, or the IK node, or the queue's answer
    void *word2;     // the IK bone, or the queue's out word
    uint8_t root;    // the IK id is the root
    uint8_t event;   // an event channel
};

// A reference released through its own slot 2 (null-checked) when the step leaves, normally or by a throw.
struct PlainRef {
    void *p = nullptr;
    PlainRef() = default;
    explicit PlainRef(void *object) : p(object) {}
    PlainRef(const PlainRef &) = delete;
    PlainRef &operator=(const PlainRef &) = delete;
    ~PlainRef();
    static void Release(void *object); // slot 2
};
// The same through the object's virtual base (the vbptr at +4, word 1).
struct BaseRef {
    void *p = nullptr;
    BaseRef() = default;
    BaseRef(const BaseRef &) = delete;
    BaseRef &operator=(const BaseRef &) = delete;
    ~BaseRef();
    static void Release(void *object); // the virtual base's slot 2
    static void *Face(void *object);   // the object's word-2 face (vbptr at +4)
};

// cChannelUber's shared instance set (0xa26750, the image's: in this file's status entry's original_calls).
void SetUberInstance(void *uber, void *instance);
// A counted pointer field `slot` set to `value` (cActiveAnimSkeletalStepOutlet.cpp).
void SetRefField(void *&slot, cIGZUnknown *value, bool checked);

// The locals that outlive one node.
struct Frame {
    cActiveAnimSkeletal *self;
    const Args *a;
    cRZString *name;   // the channel's name (stripped of "_fk")
    uint32_t id;       // its id
    float sum;         // the rig's angle plus the resource's (slot 50 of the rig's face, slot 37 of the resource)
    uint32_t outWord;  // the queue's out word (slot 50)
    void *outPtr;      // the queue's out pointer (slot 50), or word2 once word1 is set
    uint32_t mode;     // the uber's mode (+0x10)
    float restValue;   // -1, or the resource's slot 47 for the IK base bone
    void *local7c;     // the target's IK-target channel for the base bone (slot 16), or null
    void *sharedInst;  // the shared function's instance, or null
    bool isQ;          // a rotation (cChannelTypeQ) channel
    bool stripped;     // "_fk" was stripped
    bool orient;       // the name ends in "_orient"
    bool b27;          // the channel's slot 27
    bool blocked;      // the base bone was blocked (the target's slot 28 is 5), or the base node is done
};

// One node's outlets and ubers, released in reverse (uberXYZ, uberQ, outletXYZ, outletQ) at the node's end.
struct Node {
    BaseRef outletQ, outletXYZ;
    PlainRef uberQ, uberXYZ;
    cIChannelUberOutlet *face = nullptr; // the outlet's face
    cChannelUber *uber = nullptr;        // uberQ or uberXYZ
    uint32_t idx = 0;     // the out pointer's slot 6
    uint32_t kind = 1;    // its slot 7
    float weight = 1.0f;  // its slot 8
};

// cActiveAnimSkeletalStepOutlet.cpp: the outlet for `cur` (found, or created and attached), then the uber.
void FindOutlet(Frame &f, Node &n, void *cur);
void MakeUber(Frame &f, Node &n);
// cActiveAnimSkeletalStepTail.cpp: the rest rotation, axis and rotation; then the add and the uber's fields, the
// node handed on (`held` back into `cur`) or ended.
void SetRotation(Frame &f, Node &n);
void Finish(Frame &f, Node &n, PlainRef &cur, PlainRef &held);

} // namespace nGZSceneDBAnim::skeletal_step
