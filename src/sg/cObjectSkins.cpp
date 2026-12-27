#include "sg/cObjectSkins.h"

#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "ifaces/ObjectTracker.h"
#include "ifaces/ObjectTrackerHost.h"
#include "ifaces/cILightingManager.h"
#include "ifaces/cTSObject.h"
#include "misc/SmallVirtuals.h" // cBranchNodesMaskBitAndIIDFilter
#include "misc/UtilitiesE.h"    // GetCachedQueriedObject (the material manager)
#include "rz/StringKeyParser.h" // cRZStringHelpers, ParseKey
#include "rz/cRZString.h"
#include "sg/DesignMode.h"         // FindListedShapeWithSubset, ListedSlaveSubsets
#include "sg/SGLightingReceivers.h" // cITSSGSystemManagers::GetLightingManager
#include "sg/SGLocalString.h"
#include "sg/SGUtilities.h" // GetNodeTag, FindNodeOfKindByName, RebindSkin
#include "sg/SgSystemService.h"
#include "sg/cBoundedNodeImpl.h"
#include "sg/cITSCameraControllerManager.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cMaterialNameParts.h" // MaterialNameLocal, StringLocal
#include "sg/cSceneGraphSystem.h"  // cISceneNodeIterator
#include "sg/cShape.h"
#include "sg/cSkinExtension.h"
#include "sg/cITSSGSystem.h"
#include "sg/cTSCameraSmoothSims1Controller.h"
#include "sg/cTransformNode.h"
#include "sg/cTransformNodeImpl.h"
#include "world/WorldTileMath.h" // WithGroundHeight
#include "world/cSerializableMap.h"

#include <cstdint>
#include <cstring>
#include <string>

namespace nTSSG {

namespace {

using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIMaterialDefinition;
using nGZSceneGraph::cIMaterialManager;
using nGZSceneGraph::cISceneNodeIterator;
using nGZSceneGraph::cISkinExtension;
using nGZSceneGraph::ShapeMaterialHandle;
using nTSWorld::cMapString;

constexpr uint32_t kObjectNodeFace = 0x7c;        // `this` of the bounded-node template's bodies (Clone)
constexpr uint32_t kObjectNodeImpl = 0x10;        // the object's cBoundedNodeImpl
constexpr uint32_t kOwnBranchMask = 0xf;          // the mask bit of the object's own branches (filters below)
constexpr uint32_t kLightRefIid = 0x53d200a;      // the light ref nodes HasLightRefNamed looks at
constexpr uint32_t kHideableIid = 0xa516cd10;     // the nodes SetTreeHidden flags
constexpr uint32_t kNodeFlagHidden = 0xe;         // their flag (slot 29)
constexpr uint32_t kTrackerIid = 0x5a6216f6;      // ifaces::ObjectTracker
constexpr uint32_t kResourceNodeIid = 0xe519c92c; // FindResourceNode's kind
constexpr uint32_t kObjectClassIid = 0xfa1c39ed;  // IsKindOf: cObject's own class
constexpr uint32_t kObjectVisitorIid = 0x9a2e59ac, kReadOnlyObjectVisitorIid = 0x5a355ad5;
constexpr uint32_t kMaterialType = 0x49596978, kTextureType = 0x1c4a276c; // ParseKey presets of _txmt / _txtr
constexpr uint32_t kCutoutMaterialFlags = 2;      // AddMaterial's flags for a cutout variant
constexpr uint32_t kSlaveSubsetPart = 1;          // the material name part a slave subset's name goes into
constexpr const char *kCutoutTag = "-cutout-";
constexpr const char *kLightSuffix = "_designmodelight";

cObjectMembers *Members(void *face) { return cObjectMembers::FromFace(face); }
// The cIObject face as the cIObject bodies reach it: null for a null object (`this` = 0x144), as a cast compiles.
cIObject *FaceOrNull(void *face)
{
    return face == reinterpret_cast<void *>(cObjectMembers::kObjectFace) ? nullptr : Members(face)->Face();
}
cIMaterialManager *MaterialManager() { return static_cast<cIMaterialManager *>(GetCachedQueriedObject()); }
// The manager's name of a material index (its info's first word: the interned name).
const char *MaterialName(int32_t index)
{
    return MaterialManager()->GetInfo(index).name;
}

// The filter of the object's own branches (mask 0xf) for nodes of `iid`, destroyed at the end of its scope.
struct OwnBranchFilter {
    nRZSceneGraph::cBranchNodesMaskBitAndIIDFilter filter;
    explicit OwnBranchFilter(uint32_t iid)
        : filter(kOwnBranchMask, iid)
    {
    }
    OwnBranchFilter(const OwnBranchFilter &) = delete;
    OwnBranchFilter &operator=(const OwnBranchFilter &) = delete;
};

// The three counted iterators slots 43 / 44 fill (the cursor, the begin, the end), released end first.
struct NodeRange {
    cISceneNodeIterator *mCursor = nullptr;
    cISceneNodeIterator *mBegin = nullptr;
    cISceneNodeIterator *mEnd = nullptr;
    NodeRange() = default;
    NodeRange(const NodeRange &) = delete;
    NodeRange &operator=(const NodeRange &) = delete;
    ~NodeRange()
    {
        if (mEnd) mEnd->Release();
        if (mBegin) mBegin->Release();
        if (mCursor) mCursor->Release();
    }
    bool AtEnd() { return mCursor->IsEqual(mEnd); } // receiver: cISceneNodeIterator (slot 4)
    cICompositionTreeNode *Get() { return reinterpret_cast<cICompositionTreeNode *>(mCursor->Get()); } // slot 5
    void Next() { mCursor->Next(); } // slot 6
};

// The tracker the owner answers (counted), released at the end of its scope.
struct HeldTracker {
    ifaces::ObjectTracker *tracker = nullptr;
    HeldTracker() = default;
    HeldTracker(const HeldTracker &) = delete;
    HeldTracker &operator=(const HeldTracker &) = delete;
    ~HeldTracker()
    {
        if (tracker) As<ifaces::ObjectTracker>(tracker)->Release(); // receiver: cIEdithMTObject (Release)
    }
};

// A shape the extension lists for `subset` (FindListedShapeWithSubset of a local cRZString of it), counted.
nGZSceneGraph::cIShape *ListedShape(cISkinExtension *extension, const char *subset)
{
    SGLocalString text(subset);
    nGZSceneGraph::cIShape *const shape =
        DesignMode::FindListedShapeWithSubset(reinterpret_cast<cIGZUnknown *>(extension), text.value.AsInterface());
    if (shape) shape->AddRef();
    return shape;
}

// The lighting manager's UpdateObjectStrength of the light named `light` on the object, when the object has that
// light ref node.
void LightDesignModeLight(void *face, void *system, cRZString *light, float strength)
{
    if (!cObjectSkinBodies::HasLightRefNamed(Members(face), nullptr, light->ToChar())) return;
    cIObject *const object = FaceOrNull(face);
    As<ifaces::cILightingManager>(static_cast<cITSSGSystemManagers *>(system)->GetLightingManager())
        ->UpdateObjectStrength(object, light, strength, 0);
}

// "<material>_designmodelight" as a local cRZString.
struct DesignModeLight {
    StringLocal name;
    explicit DesignModeLight(const char *material) { name->mString = std::string(material) + kLightSuffix; }
};

// The caller's key sink (cTSObject's resource key collector): slot 0 receives each parsed resource key.
class cIResourceKeySink {
public:
    virtual void AddKey(const StringKeyParser::Result *key) = 0; // 0
};

// The key ParseKey makes of "<name><suffix>" with the type `preset`, handed to the sink (its slot 0, ret 4).
void AddKey(void *sink, const std::string &name, const char *suffix, uint32_t preset)
{
    cMapString key;
    key.mString = name + suffix;
    StringKeyParser::Result result{};
    StringKeyParser::ParseKey(&result, key.ToChar(), preset, nullptr);
    static_cast<cIResourceKeySink *>(sink)->AddKey(&result);
}

} // namespace

uint32_t __cdecl MakeCutoutMaterial(const char *material, const char *cutout)
{
    cIMaterialManager *const manager = MaterialManager();
    ShapeMaterialHandle handle(material);
    cIMaterialDefinition *const definition =
        static_cast<cIMaterialDefinition *>(manager->GetInfo(handle.mIndex).material)->Clone();
    if (definition) definition->AddRef();
    uint32_t index;
    {
        StringLocal base(material);
        const int32_t tag = base->Find(kCutoutTag, 0, true);
        if (tag != -1) base->Erase(tag, base->Strlen() - tag);
        StringLocal name;
        name->Sprintf("%s%s%s", base->ToChar(), kCutoutTag, cutout);
        definition->SetMaterialName(name->ToChar());
        definition->SetProperty("stdMatCutoutTextureName", cutout);
        index = manager->AddMaterial(reinterpret_cast<cIGZUnknown *>(definition), kCutoutMaterialFlags);
    }
    if (definition) definition->Release();
    return index;
}

bool __fastcall cObjectSkinBodies::HasLightRefNamed(void *object, void *, const char *name)
{
    OwnBranchFilter lightRefs(kLightRefIid);
    NodeRange range;
    static_cast<cObjectMembers *>(object)->Face()->MakeIterator43(&range, 0, &lightRefs.filter);
    while (!range.AtEnd()) {
        cICompositionTreeNode *ref = nullptr;
        range.Get()->QueryInterface(kLightRefIid, reinterpret_cast<void **>(&ref)); // unchecked, as the original
        const bool named = _stricmp(nGZSceneGraph::GetNodeTag(ref), name) == 0;
        if (ref) ref->Release();
        if (named) return true;
        range.Next();
    }
    return false;
}

void __fastcall cObjectSkinBodies::AddSkinTextureKeys(void *face, void *, void *sink)
{
    for (cISkinExtension *extension = nGZSceneGraph::NextSkinExtension(FaceOrNull(face), nullptr); extension;
         extension = nGZSceneGraph::NextSkinExtension(FaceOrNull(face), extension)) {
        const int32_t count = static_cast<int32_t>(extension->GetNameMapCount());
        for (int32_t i = 0; i < count; ++i) {
            cMapString name;
            name.mString = extension->GetMappedName(static_cast<uint32_t>(i));
            if (name.mString.empty() || name.mString[0] != '#') continue;
            AddKey(sink, name.mString, "_txmt", kMaterialType);
            AddKey(sink, name.mString, "_txtr", kTextureType);
        }
    }
}

void __fastcall cObjectSkinBodies::ApplySkinMaterial(void *face, void *, cISkinExtension *extension,
                                                     const char *material, const char *subset, uint8_t force)
{
    cObjectMembers *const self = Members(face);
    ShapeMaterialHandle cutoutMaterial;
    const char *bound = material;
    const char *const ownSubset = subset && *subset ? subset : nullptr;
    if (ownSubset) {
        cMapString key;
        key.mString = subset;
        const auto found = self->mCutouts.find(key);
        if (found != self->mCutouts.end()) {
            const char *const cutout = found->second.ToChar();
            if (cutout && *cutout) {
                cutoutMaterial.Assign(ShapeMaterialHandle(static_cast<int32_t>(MakeCutoutMaterial(material, cutout))));
                bound = MaterialName(cutoutMaterial.mIndex);
            }
        }
    }
    void *const system = GetCachedStateService();
    if (ownSubset) {
        nGZSceneGraph::cIShape *const shape = ListedShape(extension, ownSubset);
        if (shape) {
            if (const char *const old = shape->MaterialNameOf(ownSubset)) {
                DesignModeLight light(old);
                LightDesignModeLight(face, system, &light.name.s, 0.0f);
            }
            shape->Release();
        }
    }
    nGZSceneGraph::RebindSkin(extension, bound, ownSubset);
    {
        DesignModeLight light(bound);
        LightDesignModeLight(face, system, &light.name.s, 1.0f);
    }
    DesignMode::SubsetList slaves;
    DesignMode::ListedSlaveSubsets(reinterpret_cast<cIGZUnknown *>(extension), subset, &slaves);
    for (cRZString &slave : slaves) {
        MaterialNameLocal parts(material);
        parts->SetPart(kSlaveSubsetPart, slave.ToChar());
        nGZSceneGraph::cIShape *const shape = DesignMode::FindListedShapeWithSubset(
            reinterpret_cast<cIGZUnknown *>(extension), slave.AsInterface());
        if (shape) shape->AddRef();
        if (shape) {
            if (const char *const current = shape->MaterialNameOf(slave.ToChar())) {
                StringLocal currentName(current);
                bool rebind = force != 0;
                if (!rebind) {
                    StringLocal null("NULL");
                    rebind = currentName->Find(*null.I(), 0, false) == -1;
                }
                if (rebind) {
                    StringLocal joined([&](cRZString *out) { parts->Join(out); }, 0);
                    nGZSceneGraph::RebindSkin(extension, joined->ToChar(), slave.ToChar());
                }
            }
            shape->Release();
        }
    }
}

const char *__fastcall cObjectSkinBodies::SubsetMaterialName(void *face, void *, const char *subset)
{
    for (cISkinExtension *extension = nGZSceneGraph::NextSkinExtension(FaceOrNull(face), nullptr); extension;
         extension = nGZSceneGraph::NextSkinExtension(FaceOrNull(face), extension)) {
        if (nGZSceneGraph::cIShape *const shape = ListedShape(extension, subset)) {
            const char *const name = shape->MaterialNameOf(subset);
            shape->Release();
            return name;
        }
    }
    return nullptr;
}

void __fastcall cObjectSkinBodies::ApplySubsetCutout(void *face, void *, const char *subset, const char *material,
                                                     const char *cutout)
{
    ShapeMaterialHandle handle(static_cast<int32_t>(MakeCutoutMaterial(material, cutout)));
    const char *const bound = MaterialName(handle.mIndex);
    for (cISkinExtension *extension = nGZSceneGraph::NextSkinExtension(FaceOrNull(face), nullptr); extension;
         extension = nGZSceneGraph::NextSkinExtension(FaceOrNull(face), extension))
        nGZSceneGraph::RebindSkin(extension, bound, subset);
    cMapString value;
    value.mString = cutout;
    cMapString key;
    key.mString = subset;
    reinterpret_cast<cRZStringHelpers *>(&key)->LowerCase();
    Members(face)->mCutouts[key].mString = value.mString;
}

void __fastcall cObjectSkinBodies::FollowWithCamera(void *face, void *)
{
    auto *const cameras =
        static_cast<cITSCameraControllerManager *>(static_cast<cITSSGSystem *>(GetCachedStateService())->GetViewService());
    cITSCameraGenericController *const active = cameras->GetActiveController();
    cITSCameraSmoothSims1Controller *controller = nullptr;
    if (active->QueryInterface(cITSCameraSmoothSims1Controller::kIid, reinterpret_cast<void **>(&controller))) {
        cIObject *const object = Members(face)->Face();
        if (const char *const name = object->GetName()) {
            nGZSceneGraph::cITransformNode *node = object->FindNamedNode(name);
            if (!node) node = object->FindNamedNode("root_trans");
            if (node) {
                controller->SetFollowTarget(reinterpret_cast<cIGZUnknown *>(node), name, 0);
                controller->SetFollowEnabled(true);
            }
        }
    }
    if (controller) controller->Release();
}

void __fastcall cObjectSkinBodies::SetTreeHidden(void *face, void *, uint32_t hidden, uint32_t pinned)
{
    cObjectMembers *const self = Members(face);
    OwnBranchFilter hideable(kHideableIid);
    NodeRange range;
    self->Face()->MakeIterator44(&range, 0, &hideable.filter);
    while (!range.AtEnd()) {
        range.Get()->SetFlag(kNodeFlagHidden, hidden != 0);
        range.Next();
    }
    self->mTreeHidden = static_cast<uint8_t>(hidden);
    self->mShownFlags = 0;
    self->mTreePinned = static_cast<uint8_t>(pinned);
}

ifaces::cTSObject *__fastcall cObjectSkinBodies::NearestPart(void *face, void *, const float *point)
{
    ifaces::cTSObject *const owner = Members(face)->Face()->GetOwner();
    ifaces::cTSObject *nearest = owner;
    if (owner && owner->ForwardsPrimitives()) {
        float best = 3.4028235e+38f;
        HeldTracker held;
        owner->QueryInterface(kTrackerIid, reinterpret_cast<void **>(&held.tracker)); // unchecked, as the original
        for (ifaces::ObjectTrackerHost *host = held.tracker->GetHost(); host; host = host->GetNextHost()) {
            ifaces::cTSObject *const part = host->GetMainObject();
            uint32_t position[3];
            float ground[3];
            worldmath::WithGroundHeight(ground, static_cast<const float *>(part->GetDefinitionKey(position)));
            const float dx = point[0] - ground[0], dy = point[1] - ground[1], dz = point[2] - ground[2];
            const float distance = dx * dx + dy * dy + dz * dz;
            if (distance < best) {
                nearest = part;
                best = distance;
            }
        }
    }
    return nearest;
}

uint8_t __fastcall cObjectSkinBodies::FindResourceNode(void *face, void *, void **out)
{
    cObjectMembers *const self = Members(face);
    if (!self->mHasName || self->mName.mString.empty()) return 0;
    StringLocal name(self->mName, 0, ~0u);
    {
        StringLocal suffix("_cres");
        if (!reinterpret_cast<cRZStringHelpers *>(&name.s)->EndsWithObject(&suffix.s, 1)) name->Append(*suffix.I());
    }
    return nGZSceneGraph::FindNodeOfKindByName(name->ToChar(), FaceOrNull(face), -1, kResourceNodeIid, out);
}

void __fastcall cObjectSkinBodies::Clone(void *node, void *, uint32_t mode, uint32_t iid, void **out,
                                         nGZSceneGraph::cINodeCloneContext *context)
{
    uint8_t *const object = static_cast<uint8_t *>(node) - kObjectNodeFace;
    cIObject *const self =
        node == reinterpret_cast<void *>(kObjectNodeFace) ? nullptr : reinterpret_cast<cObjectMembers *>(object)->Face();
    nGZSceneGraph::cTransformNode *clone = nullptr;
    if (!context) {
        clone = new nGZSceneGraph::cTransformNode();
        clone->AddRef();
    } else {
        context->FindClone(self, nGZSceneGraph::cTransformNodeImpl::kIid, &clone);
    }
    if (mode != 2)
        reinterpret_cast<nGZSceneGraph::cTransformNodeImpl *>(object + kObjectNodeImpl)
            ->CloneInto(self, clone, &clone->mImpl, mode, context);
    clone->QueryInterface(iid, out);
    if (clone) clone->Release();
}

bool __fastcall cObjectSkinBodies::IsKindOf(void *face, void *, uint32_t iid)
{
    return iid == kObjectClassIid ||
           reinterpret_cast<nGZSceneGraph::cBoundedNodeImpl *>(reinterpret_cast<uint8_t *>(Members(face)) + kObjectNodeImpl)
               ->IsKindOf(iid);
}

namespace {
// cICompositionTreeTraversal extended with the object-visitor slot (0x9a2e59ac / 0x5a355ad5, slot 16).
class cIObjectTraversal : public nGZSceneGraph::cICompositionTreeTraversal {
public:
    virtual uint32_t VisitObject(cIObject *object) = 0; // 16
};

template <uint32_t kVisitorIid>
void AcceptAs(void *face, nGZSceneGraph::cICompositionTreeTraversal *traversal)
{
    void *rawVisitor = nullptr;
    if (traversal->QueryInterface(kVisitorIid, &rawVisitor))
        static_cast<cIObjectTraversal *>(rawVisitor)->VisitObject(FaceOrNull(face));
    else
        traversal->VisitBounded(FaceOrNull(face));
    if (rawVisitor) static_cast<cIObjectTraversal *>(rawVisitor)->Release();
}
} // namespace

void __fastcall cObjectSkinBodies::Accept(void *face, void *, nGZSceneGraph::cICompositionTreeTraversal *traversal)
{
    AcceptAs<kObjectVisitorIid>(face, traversal);
}

void __fastcall cObjectSkinBodies::AcceptReadOnly(void *face, void *,
                                                  nGZSceneGraph::cICompositionTreeTraversal *traversal)
{
    AcceptAs<kReadOnlyObjectVisitorIid>(face, traversal);
}

} // namespace nTSSG
