// nTSSG::cLightingManager, the objects' lights (lane 261110w, scenegraph LG3h): slot 11 readies an object for lighting
// (PrepareObjectLighting), slot 13 lights the light-reference nodes below it (ApplyObjectLighting), with their helpers
// (the extension search up a node's tree, the light-set names' comparison). See sg/cLightingManager.h.
#include "sg/cLightingManager.h"
#include "sg/cLightingManagerDetail.h"
#include "ifaces/cTSObject.h"
#include "sg/cDataListExtension.h"

#include "compgeom/ConvexMath.h"
#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "misc/SmallVirtuals.h"
#include "misc/X87.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZRandom.h"
#include "rz/cRZString.h"
#include "rz/cRZStringSub.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/DesignMode.h"
#include "sg/SGUtilities.h"
#include "sg/cIDiffusionLightExtension.h"
#include "sg/cLightRefNode.h"
#include "sg/cShape.h"

#include <cstring>

namespace nTSSG {

namespace {

using nGZCompGeom::convex::AddS;
using nGZCompGeom::convex::MulS;
using nGZCompGeom::convex::SubS;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIExtension;
using nGZSceneGraph::cILightRefNode;
using nGZSceneGraph::cISceneNode;

constexpr const char kObjectLighting[] = "ObjectLighting";
constexpr const char kStrength[] = "Strength";
constexpr const char kDesignModeSuffix[] = "_designmodelight";
constexpr uint32_t kDesignModeSuffixLength = 16;
constexpr uint16_t kOwnerKindA = 8;             // the owners (slot 98) whose objects' lights slot 11 switches off
constexpr uint16_t kOwnerKindB = 9;

// An object's "ObjectLighting" extension (0xaeb5b0, nGZSceneGraph::FindDataList), or null.
nGZSceneGraph::cIDataListExtension *ObjectLighting(cICompositionTreeNode *node)
{
    return nGZSceneGraph::FindDataList(node, kObjectLighting, nullptr);
}

// mulsd a, b: a NaN first operand wins (quieted).
double MulD(double a, double b)
{
    if (a == a) return a * b;
    uint64_t bits;
    std::memcpy(&bits, &a, 8);
    bits |= 0x0008000000000000ull;
    std::memcpy(&a, &bits, 8);
    return a;
}

nRZSceneGraph::cBranchNodesMaskBitAndIIDFilter LightFilter()
{
    return nRZSceneGraph::cBranchNodesMaskBitAndIIDFilter(0xf, cILightRefNode::kIid);
}

// Whether slot 13 lights a light whose tag is `tag` (see ApplyObjectLighting).
bool Picks(cICompositionTreeNode *node, const char *tag, const char *name)
{
    if (name) return _stricmp(tag, name) == 0;
    if (!tag) return true;
    cRZString lowered;
    lowered.Construct(tag);
    reinterpret_cast<cRZStringHelpers *>(&lowered)->LowerCase();
    if (!reinterpret_cast<cRZStringHelpers *>(&lowered)
             ->EndsWith(kDesignModeSuffix, kDesignModeSuffixLength, 1)) {
        lowered.Destruct();
        return true;
    }
    cRZString stem;
    Sub(lowered).Left(&stem, static_cast<uint32_t>(std::strlen(tag)) - kDesignModeSuffixLength);
    cRZString first, second, third, fourth;
    first.Construct();
    second.Construct();
    third.Construct();
    fourth.Construct();
    // 0x3aab80 (ours, sg/DesignMode.h): the node's design-mode names (the first and third the two slot 13 reads).
    ::DesignMode::GetObjectDesignModeNames(node, &first, &third, &second, &fourth);
    bool picked = false;
    for (int i = 0; i < 2 && !picked; ++i) {
        cRZString copy(i ? second : first, 0, 0xffffffff);
        if (copy.Strlen() != 0) {
            // 0x3ab990 (ours): the shape whose geometry has the subset; its slot 53 maps the name to the mode's light stem
            nGZSceneGraph::cIShape *const mode = ::DesignMode::FindObjectDesignMode(node, copy.AsInterface());
            if (mode && _stricmp(mode->MaterialNameOf(copy.ToChar()), stem.ToChar()) == 0) picked = true;
        }
    }
    fourth.Destruct();
    third.Destruct();
    second.Destruct();
    first.Destruct();
    stem.Destruct();
    lowered.Destruct();
    return picked;
}

} // namespace

bool StringsEqual(const char *a, const char *b) { return std::strcmp(a, b) == 0; }

cExtensionSearch *cExtensionSearch::Construct(cICompositionTreeNode *node, uint32_t iid)
{
    mObject = nullptr;
    for (;;) {
        mNode = node;
        for (cIExtension *ext = mNode->GetFirstExtension(); ext; ext = ext->GetNext()) { // receiver: cIObjectGraphNode, cIExtension
            if (mObject) { // the interface held is dropped (always the diffusion light extension's: the one iid asked)
                void *const old = mObject;
                mObject = nullptr;
                static_cast<cIDiffusionLightExtension *>(old)->Release();
            }
            if (ext->QueryInterface(iid, &mObject)) break; // receiver: cIExtension
        }
        cICompositionTreeNode *const parent = mNode->GetParent(); // receiver: cICompositionTreeNode
        if (mObject || !parent) break;
        node = parent;
    }
    return this;
}

void cLightingManager::PrepareObjectLighting(void *object)
{
    cIObject *const portal = static_cast<cIObject *>(object);
    cICompositionTreeNode *const tree = portal;
    const uint16_t kind = static_cast<uint16_t>(portal->GetOwner()->ObjectKind());
    if (kind != kOwnerKindA && kind != kOwnerKindB) {
        // 0xaead10 (nGZSceneGraph::SubtreeHasFlag): whether the tree (its node flags, slots 48 / 41 / 37) asks for 2.
        // 0xaeb3f0 (nGZSceneGraph::GetOrAddDataList): the "ObjectLighting" extension, the one there when it is (uncounted).
        if (nGZSceneGraph::SubtreeHasFlag(tree, 2)) nGZSceneGraph::GetOrAddDataList(tree, kObjectLighting, true);
        return;
    }
    nRZSceneGraph::cBranchNodesMaskBitAndIIDFilter filter = LightFilter();
    {
        NodeRange range;
        tree->MakeIterator44(&range, 0, &filter);
        while (!range.AtEnd()) {
            auto *const node = reinterpret_cast<cILightRefNode *>(range.mCursor->Get()); // receiver: cISceneNodeIterator
            const nGZEvent::cFloatEvent off(0.0f);
            SetAttribute(node, kAttrOne, off);
            range.mCursor->Next(); // receiver: cISceneNodeIterator
        }
    }
}

void cLightingManager::ApplyObjectLighting(void *object, const char *name)
{
    cICompositionTreeNode *const tree = static_cast<cIObject *>(object);
    nGZSceneGraph::cIDataListExtension *const extension = ObjectLighting(tree);
    if (!extension) return;
    const cLightSet &set = CurrentSet();
    float strength = 1.0f;
    extension->GetFloat32(kStrength, &strength); // whether it has one is not read
    const float one = 1.0f;
    const float jitter = mObjectLightJitter;
    const double drawn =
        Random().RandomDoubleRangeUniform(static_cast<double>(SubS(one, jitter)), static_cast<double>(AddS(jitter, one)));
    strength = static_cast<float>(MulD(static_cast<double>(strength), drawn));
    if (!DiffusionLighting()) strength = 0.0f;
    const uint32_t key = SampleKey(0);

    nRZSceneGraph::cBranchNodesMaskBitAndIIDFilter filter = LightFilter();
    {
        NodeRange range;
        tree->MakeIterator44(&range, 0, &filter);
        while (!range.AtEnd()) {
            cISceneNode *const item = range.mCursor->Get(); // receiver: cISceneNodeIterator
            cILightRefNode *light = nullptr;
            item->QueryInterface(cILightRefNode::kIid, reinterpret_cast<void **>(&light)); // receiver: cISceneNode
            const char *const tag = light->GetTag(); // receiver: cILightRefNode
            if (Picks(tree, tag, name)) {
                uint32_t state[2];
                const cLightSet::Modifier m =
                    light->GetLayerState(state)[1] == key ? set.mModifiers[5] : set.mModifiers[4]; // receiver: cILightRefNode
                cExtensionSearch search;
                search.Construct(light, cIDiffusionLightExtension::kIid);
                auto *const held = static_cast<cIDiffusionLightExtension *>(search.mObject);
                // ORIGINAL-BUG: the search's reference is released before the holder takes its own (0x2e55c1, then
                // 0x2e55dc): the last reference could go in between.
                if (held) held->Release();
                if (held) held->AddRef();
                if (held) {
                    cIDiffusionLightExtension *const ext = held;
                    ext->ResetFlags();                                   // receiver: cIDiffusionLightExtension
                    const float intensity = ext->GetSourceIntensity();   // receiver: cIDiffusionLightExtension
                    ext->SetSourceIntensity(MulS(MulS(MulS(intensity, strength), m.c), mObjectLightScale));
                    const float falloff = ext->GetSourceFalloff();       // receiver: cIDiffusionLightExtension
                    ext->SetSourceFalloff(MulS(m.d, falloff));
                }
                light->DropLightCopy(); // receiver: cILightRefNode
                if (light->GetLight()) { // receiver: cILightRefNode
                    nGZEvent::cFloatEvent one(0.0f);
                    GetAttribute(light, kAttrOne, one);
                    one.mValue = MulS(MulS(MulS(m.a, strength), mObjectLightScale), one.mValue);
                    SetAttribute(light, kAttrOne, one);
                    nGZEvent::cFloatEvent value(0.0f);
                    GetAttribute(light, kAttrValue, value);
                    value.mValue = MulS(value.mValue, m.b);
                    SetAttribute(light, kAttrValue, value);
                }
                if (held) held->Release();
            } else if (light->GetLight()) { // receiver: cILightRefNode
                const nGZEvent::cFloatEvent off(0.0f);
                SetAttribute(light, kAttrOne, off);
                cExtensionSearch search;
                search.Construct(light, cIDiffusionLightExtension::kIid);
                auto *const held = static_cast<cIDiffusionLightExtension *>(search.mObject);
                // ORIGINAL-BUG: as above, released before the holder's AddRef.
                if (held) held->Release();
                if (held) held->AddRef();
                if (held) held->SetSourceIntensity(0.0f);
                if (held) held->Release();
            }
            if (light) light->Release(); // receiver: cILightRefNode
            range.mCursor->Next();       // receiver: cISceneNodeIterator
        }
    }
}

} // namespace nTSSG
