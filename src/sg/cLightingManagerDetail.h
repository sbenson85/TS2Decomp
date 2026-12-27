// The small helpers and game statics the cLightingManager*.cpp files share (one copy each before lane 261109s).
// Internal: included only by src/sg/cLightingManager*.cpp and cDiffusionManagerPortals.cpp; everything is in an unnamed namespace, so each file keeps its own copy,
// compiled as before. Helpers one file alone uses stay in that file, and so do the wrappers of the game's functions
// (Dot2, SetNodeName): guard checks each OriginalFunction against its own file's status entries.
#pragma once

#include "game/owned.h"
#include "gz/LightingCommands.h"
#include "gz/cFloatEvents.h"
#include "gz/cGZEventReflector.h"
#include "gz/cIGZCOM.h"
#include "ifaces/cIPartitionManager.h"
#include "rz/StaticGetters.h"
#include "rz/cRZRandom.h"
#include "sg/SGLightingReceivers.h"
#include "sg/cLerpLightSet.h"
#include "sg/cLightRefNode.h"
#include "sg/cLightingManager.h"
#include "sg/cObject.h"
#include "sg/cSceneGraphSystem.h"
#include "sg/cSceneManager.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <type_traits>
#include <vector>

TS2_OWNED_STATIC(cRZRandom, 10d93f0); // the object and portal lights' jitter source

// The game's statics the lighting reads (owned: the image's objects in game, ours in an image-free program).
TS2_OWNED_STATIC(float, 10d9424)[3]; // the game's zero vector (.bss)
TS2_OWNED_STATIC(float, ffd918)[3];  // the game's up normal {0, 0, 1}
TS2_OWNED_STATIC(float, ffd994)[3];  // the game's grey {1, 1, 1} ("LM_OutdoorShade"'s colour; a light's colour before
                                     // its attribute is read)

namespace nTSSG {

namespace {

bool DiffusionLighting() { return LightingSwitchOn(LightingOption::kLightingEnabled); } // the lit object runs
bool RefreshSwitch() { return LightingSwitchOn(LightingOption::kLerpLights); }         // lights go to the lerp sets instead
const float *ZeroVector() { return ts2_rva_10d9424; }
const float *UpNormal() { return ts2_rva_ffd918; }
const float *Grey() { return ts2_rva_ffd994; }
cRZRandom &Random() { return ts2_rva_10d93f0; }

// The light sets are lighting states (gz/LightingCommands.h): the same 0x214 bytes, the name a cRZString.
// The one aliasing view left (Create and the room settings message use it). TODO(261209j): one type for both (mLightSets as std::vector<LightingState>), so this view goes.
std::vector<LightingState> &AsStates(std::vector<cLightSet> &sets)
{
    static_assert(sizeof(LightingState) == sizeof(cLightSet));
    return reinterpret_cast<std::vector<LightingState> &>(sets);
}

// A counted member nulled, then released, when it is set.
template <class T> void Drop(T *&member)
{
    T *const old = member;
    if (!old) return;
    member = nullptr;
    old->Release();
}

// A counted member set to `value`: the new one counted when not null, stored, the old one released when not null;
// nothing when they are the same.
template <class T> void Assign(T *&member, std::type_identity_t<T> *value)
{
    T *const old = member;
    if (value == old) return;
    if (value) value->AddRef();
    member = value;
    if (old) old->Release();
}

// A new lerp set: operator new, then its constructor 0x3c0ec0 (out of line in the original; the lighting tests stand it
// in to hand out their fakes). TODO(261209j): `new cLerpLightSet` once the tests no longer stand the constructor in.
cLerpLightSet *NewLerpSet()
{
    void *const memory = ::operator new(sizeof(cLerpLightSet));
    return memory ? static_cast<cLerpLightSet *>(memory)->Construct() : nullptr;
}

// One of our nTSSG light constructors (sg/nTSSGLights.h) at its C name, as the game calls them: thiscall, the
// most-derived flag 1 last, returning the object (null when there was no memory). Not inlined, so tests can stand in for it.
template <class Light, class... A> Light *NewLight(const uint8_t &constructor, A... args)
{
    void *const memory = ::operator new(Light::kSize);
    if (!memory) return nullptr;
    using Fn = Light *(__thiscall *)(void *, A..., uint32_t);
    return reinterpret_cast<Fn>(const_cast<uint8_t *>(&constructor))(memory, args..., 1u);
}

void AddToScene(cLightingManager *manager, nGZSceneGraph::cICompositionTreeNode *node)
{
    manager->mSceneManager->AddNode(node);
}

// The director's classes and the interfaces asked of them.
constexpr uint32_t kLightRefNodeClass = 0x253d2018;
constexpr uint32_t kAmbientLightClass = 0xc9c81b9b;

// The attributes a portal's node answers (as the lerp sets' kExisting lights; sg/cLerpLightSet.cpp).
constexpr uint32_t kAttrOne = 0xe9d24d51;
constexpr uint32_t kAttrColor = 0x29de3049;
constexpr uint32_t kAttrValue = 0x49e37821;

void Copy3(float *out, const float *in)
{
    out[0] = in[0];
    out[1] = in[1];
    out[2] = in[2];
}

// The game's zero vector into out (the three floats read from it, as the original reads them).
void CopyZero(float *out) { Copy3(out, ZeroVector()); }

// A vector's size: std::max(|x|, std::max(|y|, |z|)).
float SizeOf(const float *v)
{
    return std::max(std::fabs(v[0]), std::max(std::fabs(v[1]), std::fabs(v[2])));
}

// The lerp sets' key for a sky sample (0x3a97d0, ours: SkySampleKey).
uint32_t SampleKey(int32_t sample)
{
    return static_cast<uint32_t>(SkySampleKey(sample));
}

// A light node's attribute read into / written from one of the typed float events (gz/cFloatEvents.h).
template <class Event> void GetAttribute(nGZSceneGraph::cILightRefNode *node, uint32_t id, Event &event)
{
    node->GetAttribute(nGZEvent::AsAttributeValue(&event), id, 0);
}
template <class Event> void SetAttribute(nGZSceneGraph::cILightRefNode *node, uint32_t id, const Event &event)
{
    node->SetAttribute(id, 0, nGZEvent::AsAttributeValue(&event));
}

// A portal object (nTSSG::cObject's face, interface 0xfa1c39ed) is counted through its cIEdithObjectAggregate, the
// virtual base whose slots 1 and 2 are AddRef and Release.
void AddRefObject(cIObject *held) { static_cast<cIEdithObjectAggregate *>(held)->AddRef(); }
void ReleaseObject(cIObject *held) { static_cast<cIEdithObjectAggregate *>(held)->Release(); }
void DropObject(cIObject *&held)
{
    if (held) {
        cIObject *const old = held;
        held = nullptr;
        ReleaseObject(old);
    }
}

// mWorld as the older partition-manager view (ifaces::cIPartitionManager's out-pointer forms).
ifaces::cIPartitionManager *World(void *world) { return As<ifaces::cIPartitionManager>(world); }

// The three counted iterators a node's range is made of (the cursor, the begin, the end), released end first.
struct NodeRange {
    nGZSceneGraph::cISceneNodeIterator *mCursor = nullptr;
    nGZSceneGraph::cISceneNodeIterator *mBegin = nullptr;
    nGZSceneGraph::cISceneNodeIterator *mEnd = nullptr;
    NodeRange() = default;
    NodeRange(const NodeRange &) = delete;
    NodeRange &operator=(const NodeRange &) = delete;
    ~NodeRange()
    {
        if (mEnd) mEnd->Release();
        if (mBegin) mBegin->Release();
        if (mCursor) mCursor->Release();
    }
    bool AtEnd() { return mCursor->IsEqual(mEnd); }
};
static_assert(sizeof(NodeRange) == sizeof(nGZSceneGraph::cSceneNodeRange), "NodeRange: a cSceneNodeRange");

nGZSceneGraph::cILightRefNode *AsNode(const cBuiltRef &ref)
{
    return static_cast<nGZSceneGraph::cILightRefNode *>(ref.mObject);
}

// A new object of one of the director's classes into an empty reference.
void Make(cBuiltRef &ref, uint32_t classId, uint32_t iid)
{
    cIGZCOM *const com = GZCOM();
    com->GetClassObject(classId, iid, &ref.mObject);
}
void MakeNode(cBuiltRef &node) { Make(node, kLightRefNodeClass, nGZSceneGraph::cILightRefNode::kIid); }

} // namespace

} // namespace nTSSG
