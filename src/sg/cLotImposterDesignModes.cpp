// Design modes (lane 261108j). Layouts and members: src/sg/cLotImposterDesignModes.h.
#include "sg/RoofFaces.h"
#include "sg/cLotImposterDesignModes.h"

#include "app/AppDebugger.h"  // appdebugger::FreeStringBuffer
#include "app/AppServices2.h" // as2::RawString
#include "cas/cTSModelMaterialEntry.h"
#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cTSObject.h"
#include "rz/ServiceGetters.h"  // CachedServiceGetter
#include "rz/StringKeyParser.h" // cRZStringHelpers::EndsWith, LowerCase
#include "rz/cRZIniFile.h"      // rzini::SplitOff
#include "rz/cRZString.h"
#include "rz/cRZStringSub.h"
#include "sg/DesignMode.h"        // FormatMaterialName, ListedSlaveSubsets, CollectSubsetNames
#include "sg/SGLightInterfaces.h" // cIReferentNode::GetReferrerCount
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cDataListExtension.h"
#include "sg/cMaterialNameParts.h" // the slave material's name parts (0x3ac300, 0x3ac840, 0x3ac3e0)
#include "sg/cObject.h"
#include "sg/cSeasonManager.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cSkinExtension.h" // NextSkinExtension
#include "sg/cTSSGSystem.h"

#include <cstdlib>
#include <cstring>
#include <vector>

using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIResourceNode;
using nGZSceneGraph::cIShape;
using nGZSceneGraph::cIShapeRefNode;
using nTSWorld::cMapString;

namespace {

constexpr uint32_t kResourceNodeIid = 0xe519c92c; // nGZSceneGraph::cIResourceNode
constexpr uint32_t kShapeRefNodeIid = 0xa516cd10; // nGZSceneGraph::cIShapeRefNode
constexpr uint32_t kShapeIid = 0x3c6eb1f0;        // what a shape's clone is asked for
constexpr uint32_t kNpos = 0xffffffffu;
const char kLodTag[] = "SWX";   // a level-of-detail tag: these and two more characters
constexpr uint32_t kLodTagLength = 5;
const char kLod90[] = "lod90";
const char kSeparator[] = "_";

// A cRZString built in place by a helper that constructs on raw memory (Mid, Left, Construct, BaseName); destroyed here.
struct BuiltString {
    alignas(cRZString) unsigned char mBytes[sizeof(cRZString)];
    BuiltString() = default;
    BuiltString(const BuiltString &) = delete;
    BuiltString &operator=(const BuiltString &) = delete;
    cRZString *Raw() { return reinterpret_cast<cRZString *>(mBytes); }
    cMapString *Map() { return reinterpret_cast<cMapString *>(mBytes); }
    ~BuiltString() { Raw()->Destruct(); }
};

nTSSG::cISeasonManager *SeasonManager()
{
    auto *const system = As<nTSSG::cITSSGSystem>(CachedServiceGetter<ts2_rva_10cc458, 0x9a353ce8, 0xfa353cdb>());
    return static_cast<nTSSG::cISeasonManager *>(system->GetSeasonManager());
}

// `*slot` = `node`, counted (the new one held first, the old one released), unless it is already there.
void Assign(cIResourceNode **slot, cIResourceNode *node)
{
    cIResourceNode *old = *slot;
    if (node == old) return;
    if (node) node->AddRef();
    *slot = node;
    if (old) old->Release();
}

// ---- lane 261111u ----

// cITSModelMaterialEntry::GetSubsetName (slot 6) as LoadFromObject calls it: the name is read through the returned
// pointer, not from the result's own storage.
class SubsetNameSlot : public padslots::PadAfter<cIGZUnknown, 3> {
public:
    virtual const as2::RawString *GetSubsetName(as2::RawString *out) = 0; // 6
};

constexpr int32_t kFallbackLod = 0x5a; // SetFromObject's level of detail
const char kDesignModesList[] = "DesignModes";

} // namespace

namespace nTSSG {

// ======================================== cDesignModes ========================================

void __fastcall cDesignModes::Destruct(cDesignModes *self, void *) { self->~cDesignModes(); }

void cDesignModes::Clear()
{
    mTag.mString.clear();
    mName.mString.clear();
    mModes.clear();
}

bool cDesignModes::Load(cIResourceNode *node)
{
    Clear();
    if (!node) return false;
    SetName(node->GetTag(), false);
    nGZSceneGraph::cIDataListExtension *const list = nGZSceneGraph::FindDataList(node, "DesignModes", nullptr);
    if (list) {
        const uint32_t count = list->GetCount();
        for (uint32_t i = 0; i < count; ++i) {
            const char *key = list->GetItemName(static_cast<int32_t>(i));
            cMapString value;
            list->GetString(key, value.AsInterface());
            AddDesignMode(key, value.mString.c_str());
        }
    }
    return true;
}

void cDesignModes::AddDesignMode(const char *key, const char *value)
{
    if (!key || !value) return;
    cMapString k;
    k.mString.assign(key);
    mModes[k].mString.assign(value);
}

void cDesignModes::SetName(const char *text, bool stripLod)
{
    mName.FromChar(text);
    if (stripLod) StripLod(mName.AsInterface());
}

void cDesignModes::RewriteForLod()
{
    if (mModes.empty()) return;
    cMapString lod;
    FindLod(mName.AsInterface(), lod.AsInterface());
    cMapString first;
    cMapString firstKey(mModes.begin()->first);
    FindLod(firstKey.AsInterface(), first.AsInterface());
    if (lod.IsEqual(*first.AsInterface(), false)) return;

    const cDesignModeMap modes(mModes);
    mModes.clear();
    for (const auto &entry : modes) {
        cMapString key(entry.first);
        StripLod(key.AsInterface());
        if (lod.mString.size() != 0) {
            if (reinterpret_cast<cRZStringHelpers *>(&key)->EndsWith(kLod90, 5, 0))
                key.Insert(key.Strlen() - 5, *lod.AsInterface());
            else
                key.mString.append(lod.mString);
        }
        cMapString value(entry.second);
        StripLod(value.AsInterface());
        const int32_t at = value.Find(kSeparator, 0, true);
        if (at != -1) {
            value.Insert(static_cast<uint32_t>(at), *lod.AsInterface());
            const int32_t next =
                value.Find(kSeparator, static_cast<uint32_t>(at) + lod.Strlen() + 1, true);
            if (next != -1) {
                // ORIGINAL-BUG: with "lod90" in the value and its second '_' fewer than five characters in, the position
                // is before the start and the string's Insert throws out_of_range.
                const int32_t lod90 = value.Find(kLod90, 0, false);
                value.Insert(static_cast<uint32_t>(next - (lod90 != -1 ? 5 : 0)), *lod.AsInterface());
            }
        }
        mModes[key].mString = value.mString;
    }
}

bool cDesignModes::LoadFromObject(cIGZUnknown *object)
{
    Clear();
    if (!object) return false;
    ifaces::cTSObject *const owner = As<cIObject>(object)->GetOwner();
    if (!owner) return false;
    mTag.FromChar(nGZSceneGraph::GetNodeTag(reinterpret_cast<cICompositionTreeNode *>(object)));
    SetName(As<cIObject>(object)->GetName(), false);
    cMapString lod;
    FindLod(mName.AsInterface(), lod.AsInterface());
    reinterpret_cast<cRZStringHelpers *>(&lod)->LowerCase();
    StripLod(mName.AsInterface());
    const bool noLod = lod.mString.empty();

    const uint32_t count = owner->GetMaterialOverrideCount();
    for (uint32_t i = 0; i < count; ++i) {
        auto *const element = static_cast<cITSModelMaterialEntry *>(owner->GetMaterialOverrideAt(i));
        if (element) element->AddRef();
        if (element && element->GetMaterialBase()) {
            cMapString subset;
            {
                as2::RawString name;
                const auto *const got = As<SubsetNameSlot>(element)->GetSubsetName(&name);
                subset.mString.assign(got->mCapacity > 15 ? got->mPtr : got->mBuf);
                if (name.mCapacity > 15) appdebugger::FreeStringBuffer(&name, name.mPtr, name.mCapacity);
            }
            cMapString material;
            material.mString.assign(element->GetMaterialBase()->GetName());
            mModes[subset].mString.assign(material.mString.data(), material.mString.size());
            if (!noLod) subset.mString.append(lod.mString);

            auto *const graph = reinterpret_cast<nGZSceneGraph::cIObjectGraphNode *>(object);
            nGZSceneGraph::cISkinExtension *extension = nGZSceneGraph::NextSkinExtension(graph, nullptr);
            while (extension) {
                DesignMode::SubsetList slaves;
                DesignMode::ListedSlaveSubsets(reinterpret_cast<cIGZUnknown *>(extension), subset.mString.c_str(),
                                               &slaves);
                for (const cRZString &slave : slaves) {
                    cMapString copy;
                    copy.mString = slave.mString;
                    if (!noLod) StripLod(copy.AsInterface());
                    MaterialNameLocal parts(material.mString.c_str()); // 0x3ac300
                    parts->SetPart(1, copy.mString.c_str());
                    BuiltString joined;
                    parts->Join(joined.Raw());
                    mModes[copy].mString.assign(joined.Raw()->mString.data(), joined.Raw()->mString.size());
                }
                extension = nGZSceneGraph::NextSkinExtension(graph, extension);
            }
        }
        if (element) element->Release();
    }
    return true;
}

// ======================================== cResourceNodeRef / cDesignModeNode ========================================

cResourceNodeRef::~cResourceNodeRef()
{
    if (mNode) mNode->Release();
}

void cDesignModeNode::Reset()
{
    if (cIResourceNode *node = mNode.mNode) {
        mNode.mNode = nullptr;
        node->Release();
    }
    mModes.Clear();
}

bool cDesignModeNode::Set(cIGZUnknown *object)
{
    Reset();
    void *nodeRaw = nullptr;
    bool result = false;
    if (object && object->QueryInterface(kResourceNodeIid, &nodeRaw)) {
        auto *const node = static_cast<cIResourceNode *>(nodeRaw);
        Assign(&mNode.mNode, node);
        mModes.Load(mNode.mNode);
        result = true;
    }
    if (nodeRaw) static_cast<cIResourceNode *>(nodeRaw)->Release();
    return result;
}

cMapString *cDesignModeNode::BaseName(cMapString *out)
{
    const int32_t at = mModes.mName.RFind("_cres", kNpos, true);
    if (at == -1)
        out->Construct(mModes.mName, 0, kNpos);
    else
        Sub(mModes.mName).Left(out, static_cast<uint32_t>(at));
    return out;
}

void cDesignModeNode::ApplySeason(void *seasons)
{
    if (!mNode.mNode) return;
    if (!seasons) {
        seasons = SeasonManager();
        if (!seasons) return;
    }
    BuiltString base;
    BaseName(base.Map());
    cMapString variant;
    static_cast<nTSSG::cISeasonManager *>(seasons)->SelectSeasonVariant(base.Raw()->AsInterface(), variant.AsInterface(),
                                                                        nullptr, 1u);
    if (variant.IsEqual(*base.Raw()->AsInterface(), false)) return;

    // the scene graph system again (service 0x9a353ce8): slot 23 0x24a650, ret 24
    auto *const resources = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedSgSystem());
    void *foundRaw = nullptr;
    resources->FindModel(variant.mString.c_str(), nullptr, nullptr, kResourceNodeIid, &foundRaw, nullptr);
    auto *const found = static_cast<cIResourceNode *>(foundRaw);
    if (found) {
        if (cICompositionTreeNode *parent = mNode.mNode->GetParent()) {
            parent->RemoveChild(mNode.mNode);
            parent->AddChild(found);
        }
        Assign(&mNode.mNode, found);
        mModes.SetName(mNode.mNode->GetTag(), false);
        if (mModes.mModes.size() != 0) {
            mModes.RewriteForLod();
            ApplyDesignModesToTree();
        }
        found->Release();
    }
}

void cDesignModeNode::ApplyDesignModesToTree()
{
    if (!mNode.mNode || mModes.mModes.size() == 0) return;
    MakeShapesUnique(mNode.mNode);
    for (const auto &entry : mModes.mModes) BindDesignModeInTree(mNode.mNode, &entry.first, &entry.second);
}

bool cDesignModeNode::LoadByName(const char *name, const void *group)
{
    Reset();
    cMapString model;
    model.FromChar(name);
    StripLod(model.AsInterface());
    auto *const resources = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedSgSystem());
    if (resources && !model.mString.empty()) {
        if (cIResourceNode *old = mNode.mNode) {
            mNode.mNode = nullptr;
            old->Release();
        }
        void *nodeRaw = nullptr;
        resources->FindModel(model.mString.c_str(), static_cast<const uint32_t *>(group), nullptr, kResourceNodeIid,
                             &nodeRaw, nullptr);
        mNode.mNode = static_cast<cIResourceNode *>(nodeRaw);
    }
    if (mNode.mNode) mModes.SetName(model.mString.c_str(), false);
    return mNode.mNode != nullptr;
}

bool cDesignModeNode::LoadForObject(cIGZUnknown *object, int32_t lod, const void *group)
{
    BuiltString name;
    DesignMode::FormatMaterialName(name.Raw(), object, lod, true);
    if (!LoadByName(name.Raw()->mString.c_str(), group))
        LoadByName(As<cIObject>(object)->GetName(), group);
    return mNode.mNode != nullptr;
}

bool cDesignModeNode::Take(cDesignModes *mapped)
{
    if (!LoadByName(mapped->mName.ToChar(), nullptr)) return false;
    if (&mModes.mTag != &mapped->mTag) mModes.mTag.mString.assign(mapped->mTag.mString.data(), mapped->mTag.mString.size());
    if (&mModes.mName != &mapped->mName)
        mModes.mName.mString.assign(mapped->mName.mString.data(), mapped->mName.mString.size());
    if (&mModes.mModes != &mapped->mModes) mModes.mModes = mapped->mModes;
    if (mapped->mModes.size() != 0) {
        nGZSceneGraph::cIDataListExtension *const list =
            nGZSceneGraph::GetOrAddDataList(mNode.mNode, kDesignModesList, true);
        if (list) list->AddRef();
        // ORIGINAL-BUG: the list is emptied and filled without a null check (only the hold and release have one).
        list->RemoveAll();
        for (const auto &entry : mapped->mModes) {
            const char *const value = entry.second.ToChar();
            const char *const key = entry.first.ToChar();
            list->SetString(key, value);
        }
        ApplyDesignModesToTree();
        if (list) list->Release();
    }
    return true;
}

bool cDesignModeNode::SetFromObject(cIGZUnknown *object)
{
    Reset();
    if (!object || !ObjectHasLod(reinterpret_cast<cICompositionTreeNode *>(object), kFallbackLod))
        return false;
    cDesignModes local;
    if (!local.LoadFromObject(object)) return false;
    uint32_t groupWord;
    const void *group = nullptr;
    if (ifaces::cTSObject *const owner = As<cIObject>(object)->GetOwner()) {
        groupWord = As<ifaces::cITSObjectSelector>(owner->GetObjectInfo())->GetModelGroup();
        group = &groupWord;
    }
    if (!LoadForObject(object, kFallbackLod, group)) return false;
    if (local.mModes.size() == 0) return true;

    nGZSceneGraph::cIDataListExtension *const list =
        nGZSceneGraph::GetOrAddDataList(mNode.mNode, kDesignModesList, true);
    if (list) list->AddRef();
    // ORIGINAL-BUG: as in Take, a null list is still emptied and filled.
    list->RemoveAll();
    {
        DesignMode::SubsetNameSet names;
        DesignMode::CollectSubsetNames(mNode.mNode, &names);
        for (const auto &entry : local.mModes) {
            const cMapString key(entry.first);
            const cMapString value(entry.second);
            if (names.find(reinterpret_cast<const cRZString &>(key)) == names.end()) continue;
            mModes.AddDesignMode(key.mString.c_str(), value.mString.c_str());
            list->SetString(key.mString.c_str(), value.mString.c_str());
        }
        ApplyDesignModesToTree();
    }
    if (list) list->Release();
    return true;
}

// ======================================== free functions ========================================

void __cdecl MakeShapesUnique(cICompositionTreeNode *node)
{
    if (!node) return;
    void *refRaw = nullptr;
    if (node->QueryInterface(kShapeRefNodeIid, &refRaw)) MakeMaterialsUnique(static_cast<cIShapeRefNode *>(refRaw));
    const nGZSceneGraph::cChildRange children = node->GetChildren();
    for (cICompositionTreeNode *child = children.mCurrent; child != children.mEnd; child = child->GetNextSibling())
        MakeShapesUnique(child);
    if (refRaw) static_cast<cIShapeRefNode *>(refRaw)->Release();
}

void __cdecl BindDesignModeInTree(cICompositionTreeNode *node, const cMapString *key, const cMapString *value)
{
    if (!node) return;
    void *refRaw = nullptr;
    if (node->QueryInterface(kShapeRefNodeIid, &refRaw)) {
        const nGZSceneGraph::cShapeRange shapes = static_cast<cIShapeRefNode *>(refRaw)->GetShapes();
        for (cIShape **shape = shapes.mFirst; shape != shapes.mEnd; ++shape) {
            const char *subset = key->ToChar();
            const char *material = value->ToChar();
            (*shape)->BindMaterial(material, subset);
        }
    }
    const nGZSceneGraph::cChildRange children = node->GetChildren();
    for (cICompositionTreeNode *child = children.mCurrent; child != children.mEnd; child = child->GetNextSibling())
        BindDesignModeInTree(child, key, value);
    if (refRaw) static_cast<cIShapeRefNode *>(refRaw)->Release();
}

bool __cdecl FindLod(cIGZString *text, cIGZString *out)
{
    const int32_t at = text->Find(kLodTag, 0, false);
    if (at < 0) return false;
    const uint32_t length = text->Strlen();
    const char *data = text->Data();
    cMapString copy;
    copy.mString.assign(data, length);
    BuiltString tag;
    Sub(copy).Mid(tag.Raw(), static_cast<uint32_t>(at), kLodTagLength);
    *out = *tag.Raw()->AsInterface();
    return true;
}

int32_t __cdecl StripLod(cIGZString *text)
{
    int32_t count = 0;
    for (int32_t at = text->Find(kLodTag, 0, false); at != -1 && at >= 0; at = text->Find(kLodTag, 0, false)) {
        ++count;
        text->Erase(static_cast<uint32_t>(at), kLodTagLength);
    }
    return count;
}

void __cdecl MakeMaterialsUnique(cIShapeRefNode *node)
{
    // The original keeps these in a function-static vector (emptied on the way out); a local one holds the same.
    std::vector<cIShape *> shared;
    const nGZSceneGraph::cShapeRange shapes = node->GetShapes();
    for (cIShape **shape = shapes.mFirst; shape != shapes.mEnd; ++shape) {
        if (static_cast<int32_t>((*shape)->GetReferrerCount()) > 1) {
            cIShape *held = *shape;
            if (held) held->AddRef();
            shared.push_back(held);
            if (held) held->AddRef();
            if (held) held->Release();
        }
    }
    for (cIShape *shape : shared) node->RemoveShape(shape);
    for (cIShape *shape : shared) {
        void *copyRaw = nullptr;
        shape->Clone(1, kShapeIid, &copyRaw, nullptr);
        auto *const copy = static_cast<cIShape *>(copyRaw);
        node->AddShape(copy);
        if (copy) copy->Release();
    }
    for (cIShape *shape : shared)
        if (shape) shape->Release();
}

void __cdecl GetResourceNodeLods(cIResourceNode *node, std::vector<int32_t, GZServiceAllocator<int32_t>> *out)
{
    if (!node) return;
    nGZSceneGraph::cIDataListExtension *const list = nGZSceneGraph::FindDataList(node, "GameData", nullptr);
    if (!list) return;
    const uint32_t count = list->GetCount();
    const char *lodKey = nullptr;
    for (uint32_t i = 0; i < count; ++i) {
        const char *const key = list->GetItemName(static_cast<int32_t>(i));
        if (key && _stricmp(key, "LODs") == 0) {
            lodKey = key;
            break;
        }
    }
    if (!lodKey) return;

    cRZString rest;
    list->GetString(lodKey, rest.AsInterface());
    cRZString token;
    rzini::SplitOff(rest, ",", token);
    while (!token.mString.empty()) {
        out->push_back(std::atoi(token.ToChar()));
        cRZString next;
        rzini::SplitOff(rest, ",", next);
        token.mString.assign(next.mString);
    }
    if (!rest.mString.empty()) {
        out->push_back(std::atoi(rest.ToChar()));
    }
}

bool __cdecl ResourceNodeHasLod(cIResourceNode *node, int32_t lod)
{
    std::vector<int32_t, GZServiceAllocator<int32_t>> lods;
    GetResourceNodeLods(node, &lods);
    for (int32_t value : lods) {
        if (value == lod) return true;
    }
    return false;
}

bool __cdecl ObjectHasLod(cICompositionTreeNode *node, int32_t lod)
{
    if (!node) return false;
    const nGZSceneGraph::cChildRange children = node->GetChildren();
    for (cICompositionTreeNode *child = children.mCurrent; child != children.mEnd; child = child->GetNextSibling()) {
        void *rawNode = nullptr;
        if (child->QueryInterface(cIResourceNode::kIid, &rawNode) &&
            ResourceNodeHasLod(static_cast<cIResourceNode *>(rawNode), lod)) {
            if (rawNode) static_cast<cIResourceNode *>(rawNode)->Release();
            return true;
        }
        if (rawNode) static_cast<cIResourceNode *>(rawNode)->Release();
    }
    return false;
}

} // namespace nTSSG
