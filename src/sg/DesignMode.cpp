// The design-mode module (lane 261111o). Declarations and behaviour: sg/DesignMode.h.
#include "sg/DesignMode.h"

#include "app/AppDebugger.h"  // appdebugger::FreeStringBuffer
#include "app/AppServices2.h" // as2::RawString, as2::FreeViaAllocatorService
#include "cas/cTSMaterialCatalog.h"
#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "gz/cIGZString.h"
#include "rz/RZAutoRef.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZIniFile.h" // cRZIniStringHelpers::SplitOff
#include "rz/StringKeyParser.h" // cRZStringHelpers::EndsWith
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cDataListExtension.h"
#include "sg/cGeometryNode.h"
#include "sg/cGeometryNodeIterators.h"
#include "sg/cObject.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cSkinExtension.h"

#include <string.h>
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cTSObject.h"

namespace DesignMode {

namespace {

using nGZSceneGraph::cChildRange;
using nGZSceneGraph::cGeometrySubsetRange;
using nGZSceneGraph::cIDataListExtension;
using nGZSceneGraph::cIGeometryNameIterator;
using nGZSceneGraph::cIGeometryNode;
using nGZSceneGraph::cIShapeRefNode;
using nGZSceneGraph::cISkinExtension;
using nGZSceneGraph::cShapeRange;

constexpr uint32_t kPortalIid = 0xfa1c39ed, kPortalHolderIid = 0xfa1c39f7, kShapeRefIid = 0xa516cd10;
const char kEnabledList[] = "tsDesignModeEnabled";
const char kMeshNameList[] = "tsMaterialsMeshName";
const char kShadow[] = "shadow";
const char kCres[] = "_cres";

// The face's virtual base (vbptr at +4, the base's offset in its second entry): where the portal face and the data
// lists are AddRef'd and Released.
cIGZUnknown *VirtualBaseOf(void *face)
{
    char *p = static_cast<char *>(face) + 4;
    return reinterpret_cast<cIGZUnknown *>(p + (*reinterpret_cast<int32_t **>(p))[1]);
}

cIGeometryNode *GeometryOf(cIShape *shape) { return static_cast<cIGeometryNode *>(shape->FirstPartObject2()); }
uint32_t Strlen(const void *string) { return reinterpret_cast<const cIGZString *>(string)->Strlen(); }
const char *TextOf(const void *string) { return reinterpret_cast<const cIGZString *>(string)->ToChar(); }

// The geometry's subset names in order, each copied into a local string for `visit`; true (and the walk ended) when
// `visit` says so. The range's iterators are Released end, middle, current.
template <class Visit> bool AnySubsetName(cIGeometryNode *geometry, Visit visit)
{
    cGeometrySubsetRange range{};
    geometry->GetSubsetNames(&range);
    auto *const cursor = static_cast<cIGeometryNameIterator *>(range.mCursor);
    auto *const end = static_cast<cIGeometryNameIterator *>(range.mEnd);
    bool found = false;
    while (!cursor->IsEqual(end)) {
        cRZString name(cursor->Get());
        found = visit(name);
        if (!found) cursor->Next();
        if (found) break;
    }
    if (range.mEnd) range.mEnd->Release();
    if (range.mBegin) range.mBegin->Release();
    if (range.mCursor) range.mCursor->Release();
    return found;
}

// A subset name equal to `subset` (case-blind; the subset's text asked first, each time).
bool HasSubsetNamed(cIGeometryNode *geometry, cIGZString *subset)
{
    return AnySubsetName(geometry, [&](cRZString &name) {
        const char *wanted = TextOf(subset);
        return _stricmp(name.ToChar(), wanted) == 0;
    });
}

// One of the data lists on the geometry, AddRef'd (null when there is none).
cIDataListExtension *DataList(void *geometry, const char *name)
{
    cIDataListExtension *list =
        nGZSceneGraph::FindDataList(static_cast<cICompositionTreeNode *>(geometry), name, nullptr);
    if (list) VirtualBaseOf(list)->AddRef();
    return list;
}

void Empty(cRZString *string) { string->mString.clear(); }

} // namespace

// 0x3abe70
void *ObjectById(int16_t id)
{
    return TSGlobals()->GetObjectTable()->FindObject(static_cast<int32_t>(id));
}

// 0x3aa260
void CollectChildShapes(cICompositionTreeNode *node, ShapeList *shapes)
{
    const cChildRange children = node->GetChildren();
    for (cICompositionTreeNode *child = children.mCurrent; child != children.mEnd; child = child->GetNextSibling()) {
        void *portal = nullptr;
        if (!child->QueryInterface(kPortalIid, &portal)) {
            cIGZUnknown *shapeRef = nullptr;
            if (child->QueryInterface(kShapeRefIid, reinterpret_cast<void **>(&shapeRef))) {
                const cShapeRange range = static_cast<cIShapeRefNode *>(shapeRef)->GetShapes();
                for (cIShape **shape = range.mFirst; shape != range.mEnd; ++shape) {
                    const fx::CountedRef<cIShape> held(*shape);
                    shapes->push_back(held);
                }
            }
            CollectChildShapes(child, shapes);
            if (shapeRef) shapeRef->Release();
        }
        if (portal) VirtualBaseOf(portal)->Release();
    }
}

// 0x3abe90
bool IsDesignModeSubset(cIShape *shape, cIGZString *subset)
{
    void *const geometry = GeometryOf(shape);
    if (!geometry) return false;
    cIDataListExtension *const list = DataList(geometry, kEnabledList);
    if (!list) return false;
    bool found = false;
    const int32_t count = static_cast<int32_t>(list->GetCount());
    for (int32_t i = 0; i < count; ++i) {
        const char *item = list->GetItemName(i);
        if (_stricmp(TextOf(subset), item) == 0) {
            found = true;
            break;
        }
    }
    VirtualBaseOf(list)->Release();
    return found;
}

// 0x3ab850
bool MaterialsMeshName(cIShape *shape, cIGZString *subset, cRZString *out)
{
    void *const geometry = GeometryOf(shape);
    if (!geometry) return false;
    cIDataListExtension *const list = DataList(geometry, kMeshNameList);
    if (!list) return false;
    const bool found = list->GetString(TextOf(subset), out->AsInterface());
    if (found && !reinterpret_cast<cRZStringHelpers *>(out)->EndsWith(kCres, 5, 1)) {
        cRZString suffix(kCres);
        out->AsInterface()->Append(*suffix.AsInterface());
    }
    VirtualBaseOf(list)->Release();
    return found;
}

// 0x3aab80
void GetObjectDesignModeNames(cICompositionTreeNode *node, cRZString *primary, cRZString *primaryMesh,
                              cRZString *secondary, cRZString *secondaryMesh)
{
    Empty(primary);
    Empty(primaryMesh);
    Empty(secondary);
    Empty(secondaryMesh);
    if (!node) return;
    ShapeList shapes;
    CollectChildShapes(node, &shapes);
    for (const fx::CountedRef<cIShape> &entry : shapes) {
        cIShape *const shape = entry.Get();
        cIGeometryNode *const geometry = GeometryOf(shape);
        if (!geometry) continue;
        AnySubsetName(geometry, [&](cRZString &name) {
            if (!IsDesignModeSubset(shape, name.AsInterface()) || name.Find(kShadow, 0, true) != -1) return false;
            if (Strlen(primary) == 0) {
                primary->mString = name.mString;
                MaterialsMeshName(shape, name.AsInterface(), primaryMesh);
                return false;
            }
            if (Strlen(secondary) != 0 || reinterpret_cast<cIGZString *>(primary)->IsEqual(*name.AsInterface(), true))
                return false;
            secondary->mString = name.mString;
            MaterialsMeshName(shape, name.AsInterface(), secondaryMesh);
            return true;
        });
    }
}

// 0x3aaec0
void GetPortalDesignModeNames(cIGZUnknown *holder, cRZString *primary, cRZString *primaryMesh, cRZString *secondary,
                              cRZString *secondaryMesh)
{
    void *portal = nullptr;
    if (holder && As<ifaces::cTSObject>(holder)->FindModelInterface(kPortalHolderIid, kPortalIid, &portal)) {
        GetObjectDesignModeNames(static_cast<cICompositionTreeNode *>(portal), primary, primaryMesh, secondary,
                                 secondaryMesh);
    } else {
        Empty(primary);
        Empty(primaryMesh);
        Empty(secondary);
        Empty(secondaryMesh);
    }
    if (portal) VirtualBaseOf(portal)->Release();
}

// 0x3ab990
cIShape *FindObjectDesignMode(cICompositionTreeNode *node, cIGZString *subset)
{
    if (!node) return nullptr;
    cIGZUnknown *shapeRef = nullptr;
    if (node->QueryInterface(kShapeRefIid, reinterpret_cast<void **>(&shapeRef)) && Strlen(subset) != 0) {
        const cShapeRange range = static_cast<cIShapeRefNode *>(shapeRef)->GetShapes();
        for (cIShape **at = range.mFirst; at != range.mEnd; ++at) {
            cIShape *const shape = *at;
            if (!shape) continue;
            if (HasSubsetNamed(GeometryOf(shape), subset)) {
                if (shapeRef) shapeRef->Release();
                return shape;
            }
        }
    }
    const cChildRange children = node->GetChildren();
    for (cICompositionTreeNode *child = children.mCurrent; child != children.mEnd; child = child->GetNextSibling()) {
        cIShape *const found = FindObjectDesignMode(child, subset);
        if (found) {
            // Original returns via cRZAutoRefCount<cIShape>, bumping and dropping found's refcount before returning it.
            { const fx::CountedRef<cIShape> held(found); }
            if (shapeRef) shapeRef->Release();
            return found;
        }
    }
    if (shapeRef) shapeRef->Release();
    return nullptr;
}

// 0x3ab2b0
cICompositionTreeNode *FindGeometryWithSubset(cICompositionTreeNode *node, cIGZString *subset)
{
    if (!node || Strlen(subset) == 0) return nullptr;
    cIGZUnknown *shapeRef = nullptr;
    if (node->QueryInterface(kShapeRefIid, reinterpret_cast<void **>(&shapeRef))) {
        const cShapeRange range = static_cast<cIShapeRefNode *>(shapeRef)->GetShapes();
        for (cIShape **at = range.mFirst; at != range.mEnd; ++at) {
            cIGeometryNode *const geometry = GeometryOf(*at);
            if (HasSubsetNamed(geometry, subset)) {
                if (shapeRef) shapeRef->Release();
                return reinterpret_cast<cICompositionTreeNode *>(geometry);
            }
        }
    }
    const cChildRange children = node->GetChildren();
    for (cICompositionTreeNode *child = children.mCurrent; child != children.mEnd; child = child->GetNextSibling()) {
        cICompositionTreeNode *const found = FindGeometryWithSubset(child, subset);
        if (found) {
            if (shapeRef) shapeRef->Release();
            return found;
        }
    }
    if (shapeRef) shapeRef->Release();
    return nullptr;
}

namespace {

// 0x3ab570 / 0x3abc40: the first listed shape whose geometry has the subset; its geometry through `geometryOut`.
cIShape *FirstListedWithSubset(cIGZUnknown *shapes, cIGZString *subset, cIGeometryNode **geometryOut)
{
    if (!shapes || Strlen(subset) == 0) return nullptr;
    auto *const skin = reinterpret_cast<cISkinExtension *>(shapes);
    const int32_t count = static_cast<int32_t>(skin->GetPairCount());
    for (int32_t i = 0; i < count; ++i) {
        cIShape *const shape = static_cast<cIShape *>(skin->GetPairSecond(static_cast<uint32_t>(i)));
        if (!shape) continue;
        cIGeometryNode *const geometry = GeometryOf(shape);
        if (HasSubsetNamed(geometry, subset)) {
            *geometryOut = geometry;
            return shape;
        }
    }
    return nullptr;
}

} // namespace

// 0x3ab570
cICompositionTreeNode *FindListedGeometryWithSubset(cIGZUnknown *shapes, cIGZString *subset)
{
    cIGeometryNode *geometry = nullptr;
    return FirstListedWithSubset(shapes, subset, &geometry) ? reinterpret_cast<cICompositionTreeNode *>(geometry)
                                                            : nullptr;
}

// 0x3abc40
cIShape *FindListedShapeWithSubset(cIGZUnknown *shapes, cIGZString *subset)
{
    cIGeometryNode *geometry = nullptr;
    return FirstListedWithSubset(shapes, subset, &geometry);
}

// ---- lane 261111p ----

namespace {

const char kSlaveList[] = "tsDesignModeSlaveSubsets";
const char kListSeparator[] = ",";
const char kLodFormat[] = "%sLOD%d";
constexpr uint32_t kOverrideClsid = cTSMaterialCatalog::kServiceId;
constexpr uint32_t kOverrideIid = cTSMaterialCatalog::kIid;

// cTSModelMaterialEntry (0x4c697e55 face): slots 6 (0xd07ee0) and 7 (0xd05eb0).
class cITSModelMaterialEntry : public padslots::PurePadAfter<cIGZUnknown, 3> {
public:
    virtual const as2::RawString *GetSubsetName(as2::RawString *out) = 0; // 6
    virtual uint32_t IsUsable() = 0;                                      // 7
};

// Releases every non-null candidate (begin and end read now) and frees the block through the allocator service;
// nothing for a null block.
void ReleaseCandidates(const MaterialList &candidates)
{
    void **const begin = candidates.mFirst;
    if (!begin) return;
    void **const end = candidates.mLast;
    for (void **at = begin; at != end; ++at)
        if (*at) static_cast<cIGZUnknown *>(*at)->Release();
    as2::FreeViaAllocatorService(begin, 0);
}

// 0x3abf70's step for one subset and its mesh name.
void ApplySubsetMaterial(cIGZUnknown *container, cIGZUnknown *object, void *keyHolder, cRZString *subset,
                         cRZString *mesh)
{
    if (subset->Strlen() == 0 || As<ifaces::cTSObject>(object)->GetMaterialOverride(subset->AsInterface()) != nullptr)
        return;
    cRZString copy;
    copy.Construct(*subset, 0, UINT32_MAX);
    cIShape *const shape = FindListedShapeWithSubset(container, copy.AsInterface());
    copy.Destruct();
    if (!shape) return;
    cRZString name;
    name.Construct(reinterpret_cast<cISkinExtension *>(container)->GetName());
    cIGZUnknown *const material =
        FindMaterialOverride(As<ifaces::cITSObjectSelector>(keyHolder)->GetGUID(), mesh->AsInterface(), &name, subset);
    if (material) material->AddRef();
    name.Destruct();
    if (!material) return;
    As<ifaces::cTSObject>(object)->ApplyMaterialOverride(material);
    material->Release();
}

} // namespace

bool SubsetNameLess::operator()(const cRZString &left, const cRZString &right) const
{
    return left.AsInterface()->CompareTo(*right.AsInterface(), false) < 0;
}

// 0x3aafa0
void SlaveSubsets(void *geometry, const char *subset, SubsetList *out)
{
    if (!geometry || !subset || !*subset) return;
    cIDataListExtension *const list = DataList(geometry, kSlaveList);
    if (!list) return;
    cRZString text;
    text.Construct();
    if (list->GetString(subset, text.AsInterface())) {
        while (!text.mString.empty()) {
            cRZString piece;
            reinterpret_cast<cRZIniStringHelpers *>(&text)->SplitOff(&piece, kListSeparator);
            if (piece.mString.empty()) {
                // ORIGINAL-BUG: an empty piece (the text starts with ',', also after a doubled ',') takes the whole
                // remaining text, commas and all, as one name, instead of skipping the empty one.
                piece.mString.assign(text.mString.data(), text.mString.size());
                text.mString.clear();
            }
            out->push_back(piece);
        }
    }
    text.Destruct();
    VirtualBaseOf(list)->Release();
}

// 0x3ab1d0
void ListedSlaveSubsets(cIGZUnknown *shapes, const char *subset, SubsetList *out)
{
    if (!shapes || !subset) return;
    cRZString name;
    name.Construct(subset);
    cIGZUnknown *const geometry =
        reinterpret_cast<cIGZUnknown *>(FindListedGeometryWithSubset(shapes, name.AsInterface()));
    if (geometry) geometry->AddRef();
    name.Destruct();
    if (!geometry) return;
    SlaveSubsets(geometry, subset, out);
    geometry->Release();
}

// 0x3aa720
cIGZUnknown *FindMaterialOverride(uint32_t key, cIGZString *mesh, cRZString *containerName, cRZString *subset)
{
    RZAutoRef service{nullptr};
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kOverrideClsid, kOverrideIid, &service.mObject);
    if (!service.mObject) {
        service.ReleaseObject();
        return nullptr;
    }
    auto *const catalog = static_cast<cITSMaterialCatalog *>(service.mObject);
    MaterialList candidates{};
    if (Strlen(mesh) != 0) {
        const std::string subsetText(TextOf(subset));
        const std::string meshText(TextOf(mesh));
        catalog->GetByName(&candidates, meshText, &subsetText, nullptr);
    } else {
        const std::string container(containerName->mString);
        const std::string subsetText(subset->mString);
        const bool hasContainer = Strlen(containerName) != 0;
        const bool hasSubset = Strlen(subset) != 0;
        catalog->GetByGroup(&candidates, key, hasContainer ? &container : nullptr,
                            hasSubset ? &subsetText : nullptr, nullptr);
    }
    void **const end = candidates.mLast;
    for (void **at = candidates.mFirst; at != end; ++at) {
        auto *const candidate = static_cast<cITSModelMaterialEntry *>(*at);
        // Original holds *at in a cRZAutoRefCount (null-checked AddRef/Release) and assumes catalog entries are non-null.
        if (candidate) candidate->AddRef();
        as2::RawString name;
        const as2::RawString *const got = candidate->GetSubsetName(&name);
        const char *const text = got->mCapacity > 15 ? got->mPtr : got->mBuf;
        const bool match = _stricmp(text, TextOf(subset)) == 0 && candidate->IsUsable() != 0;
        if (name.mCapacity > 15) appdebugger::FreeStringBuffer(&name, name.mPtr, name.mCapacity);
        if (candidate) candidate->Release();
        if (match) {
            ReleaseCandidates(candidates);
            service.ReleaseObject();
            return candidate;
        }
    }
    ReleaseCandidates(candidates);
    service.ReleaseObject();
    return nullptr;
}

// 0x3abf70
void ApplyDesignModeMaterials(cIGZUnknown *container, cIGZUnknown *object)
{
    if (!container || !object) return;
    cRZString primary, secondary, primaryMesh, secondaryMesh;
    primary.Construct();
    secondary.Construct();
    primaryMesh.Construct();
    secondaryMesh.Construct();
    GetPortalDesignModeNames(object, &primary, &primaryMesh, &secondary, &secondaryMesh);
    if (void *const link = reinterpret_cast<void *>(As<ifaces::cTSObject>(object)->GetObjectInfo())) {
        if (void *const keyHolder = As<ifaces::cITSObjectSelector>(link)->GetMaster()) {
            ApplySubsetMaterial(container, object, keyHolder, &primary, &primaryMesh);
            ApplySubsetMaterial(container, object, keyHolder, &secondary, &secondaryMesh);
        }
    }
    secondaryMesh.Destruct();
    primaryMesh.Destruct();
    secondary.Destruct();
    primary.Destruct();
}

// 0x3ab7a0
cRZString *FormatMaterialName(cRZString *out, cIGZUnknown *object, int32_t lod, bool cres)
{
    out->Construct();
    if (object) {
        out->Sprintf(kLodFormat, reinterpret_cast<nTSSG::cIObject *>(object)->GetName(), lod);
        if (cres) out->mString.append(kCres, 5);
    }
    return out;
}

// 0x3aa420
void CollectSubsetNames(cICompositionTreeNode *node, SubsetNameSet *names)
{
    ShapeList shapes;
    CollectChildShapes(node, &shapes);
    for (const fx::CountedRef<cIShape> &entry : shapes) {
        cIGeometryNode *const geometry = GeometryOf(entry.Get());
        if (!geometry) continue;
        geometry->AddRef();
        cGeometrySubsetRange range{};
        geometry->GetSubsetNames(&range);
        auto *const cursor = static_cast<cIGeometryNameIterator *>(range.mCursor);
        auto *const end = static_cast<cIGeometryNameIterator *>(range.mEnd);
        while (!cursor->IsEqual(end)) {
            cRZString name;
            name.Construct(cursor->Get());
            names->insert(name);
            name.Destruct();
            cursor->Next();
        }
        if (range.mEnd) range.mEnd->Release();
        if (range.mBegin) range.mBegin->Release();
        if (range.mCursor) range.mCursor->Release();
        geometry->Release();
    }
}

} // namespace DesignMode
