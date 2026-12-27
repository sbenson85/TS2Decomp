// A cTSObject's destructors, its data-table fields (slots 52 / 53), the footprint corner rectangles and edges (163-169),
// whether it stands inside the lot (188), the owner and routing-owner events (207 / 209), appending a routing slot (256),
// the tree stack dump (260) and applying a material override (290). Field map and conventions: src/ts/cTSObject.h. Calls
// on the object itself go through its vtable, as the original's do.
#include "ts/cTSObject.h"

#include "cas/cTSMaterialBase.h"
#include "cas/cTSMaterialCatalog.h"
#include "cas/cTSModelMaterialEntry.h"
#include "gz/cIGZOStream.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/ObjectModule.h"
#include "ifaces/TraceDebugService.h"
#include "ifaces/TreeOwner.h"
#include "ifaces/cIEdithObjectFunction.h"
#include "ifaces/cIEdithObjectFunctionTable.h"
#include "ifaces/cTSBehaviorTree.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeSim.h"
#include "ifaces/cTSTreeStack.h"
#include "ifaces/cTSTreeStackElem.h"
#include "rz/ServiceGetters.h"
#include "rz/cGZAllocatorService.h"
#include "sg/DetailObject.h"
#include "sg/cDisplayListCensorRenderStrategy.h"
#include "sg/cIDisplayList.h"
#include "sg/cObject.h"
#include "simantics/SimGeometry.h"
#include "simantics/TreeHeld.h"
#include "ts/DataTableValue.h"
#include "ts/cITSDataTables.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSObjectHeld.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSRelationshipTable.h"
#include "ts/cTSStringSet.h"
#include "world/WorldHeights.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/cWorldDB.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>

using tsobject_held::HeldRef;
using tsobject_held::HeldVirtualBase;

namespace {

constexpr uint32_t kObjectSize = 0x2f0;

// Slots 52 / 53: data word 0x6a bit 0 says the object's data tables hold its own values; table 1 has them.
constexpr size_t kDataOwnTableFlags = 0x6a;
constexpr int32_t kOwnValuesTable = 1;
constexpr int32_t kOwnValueEntryA = 1; // slot 52
constexpr int32_t kOwnValueEntryB = 2; // slot 53

// The corner bits in the order the footprint slots count them (0xdd3658): the six tile corners and halves of the
// placement flags and attribute 67, then the placement corners 0x100-0x800 and the two flags 0x20 / 0x80 that slots
// 165 / 168 count while they are clear.
constexpr uint32_t kCornerBits[] = {0x1, 0x2, 0x4, 0x8, 0x10, 0x40, 0x100, 0x200, 0x400, 0x800, 0x20, 0x80};
constexpr int32_t kTileCornerCount = 6;      // slots 163 / 164: kCornerBits[0..5]
constexpr int32_t kPlacementCornerFirst = 6; // slots 165 / 168: kCornerBits[6..11]
constexpr int32_t kPlacementCornerCount = 6;
constexpr int32_t kPlacementCornersSet = 4;  // ... the first four counted when set, the last two when clear
constexpr int32_t kAttributeCornerCount = 4; // slot 167: kCornerBits[0..3]

// Slot 169: data word 0x45's low byte, one bit per footprint tile.
constexpr size_t kDataFootprintTiles = 0x45;
constexpr int32_t kFootprintTileBits = 8;

constexpr float kHalf = 0.5f;
constexpr float kNoCorner = -1.0f;

// A rectangle (x0, y0, x1, y1) of a half tile around the tile centre.
struct HalfTileRect {
    float x0, y0, x1, y1;
};
constexpr HalfTileRect kNoRect = {kNoCorner, kNoCorner, kNoCorner, kNoCorner};

// Slot 169's rectangles, by footprint tile bit.
constexpr HalfTileRect kFootprintTileRects[kFootprintTileBits] = {
    {-kHalf, -kHalf, -kHalf, kHalf}, {-kHalf, kHalf, kHalf, kHalf}, {kHalf, kHalf, kHalf, -kHalf},
    {-kHalf, kHalf, -kHalf, -kHalf}, {-kHalf, kHalf, kHalf, -kHalf}, {kHalf, -kHalf, -kHalf, kHalf},
    {-kHalf, -kHalf, kHalf, kHalf},  {kHalf, kHalf, -kHalf, -kHalf}};

float *WriteRect(float *out, const HalfTileRect &rect)
{
    out[0] = rect.x0;
    out[1] = rect.y0;
    out[2] = 0.0f;
    out[3] = rect.x1;
    out[4] = rect.y1;
    out[5] = 0.0f;
    return out;
}

// Slots 207 / 209 and NotifyRoutingOwnerEvent: the object event the owner change is told as, through entry tree 7.
constexpr uint32_t kOwnerEvent = 7;
constexpr uint32_t kOwnerEntryTree = 7;
constexpr uint32_t kChangedEvent = 9;     // slot 207
constexpr size_t kDataOwnerId = 0x1d;
constexpr int32_t kWallObjectKind = 8;    // slot 209 re-applies the owner of a kind-8 object with wall placement flags
constexpr uint16_t kNoSecondOwner = 0xffff;

// Slot 290: the model's scene object, the material catalog service and the function-table entry run afterwards.
constexpr uint32_t kSceneObjectClassId = 0xfa1c39f7;
constexpr uint32_t kMaterialOverrideFunction = 0x36;
constexpr uint32_t kCallTreeMode = 4; // the call mode (frame word 0x1c) direct tree calls pass
constexpr size_t kFamilyBytes = 16;

cITSMaterialCatalog *MaterialCatalog()
{
    return CachedService<cITSMaterialCatalog, ts2_rva_10faf7c, 0xac6965bc, 0x6c69658c>();
}

// Slot 260's text; the literals are the game's.
constexpr const char *kDumpHeader = "Object id: %d\nname: %s\nStack size: %d\n";
constexpr const char *kDumpError = "Error: %s\n";
constexpr const char *kDumpIterations = "Iterations: %d\n";
constexpr const char *kDumpFrame = "  Frame %d:\n";
constexpr const char *kDumpStackObjectId = "    Stack Object id: %d\n";
constexpr const char *kDumpStackObjectName = "    Stack Object name: %s\n";
constexpr const char *kDumpNodeText = "    Node text: %s\n";
constexpr const char *kDumpNode = "    Node: %d\n";
constexpr const char *kDumpTree = "    Tree: id %d name '%s' version %d\n";
constexpr const char *kDumpSource = "    from %s\n";
constexpr const char *kDumpPrimState = "    Prim state: %d\n";
constexpr const char *kDumpParams = "    Params:";
constexpr const char *kDumpLocals = "    Locals:";
constexpr const char *kDumpWord = " %d";
constexpr const char *kDumpNewline = "\n";

void WriteText(cIGZOStream *sink, const cRZString &text)
{
    if (sink) *sink << text;
}

} // namespace

// ---- destructors ----

cTSObject::~cTSObject() noexcept
{
    // The object definition table's load reference goes back first (the selector is not checked).
    cITSGlobals *const context = mContext.Get();
    if (context && context->GetObjectDefTable()) mSelector->ReleaseLoadRef();
    if (cITSObjectSelector *const selector = mSelector) {
        mSelector = nullptr;
        selector->Release();
    }
    if (mOwnerTable1) {
        free(mOwnerTable1);
        mOwnerTable1 = nullptr;
    }
    if (mOwnerTable2) {
        free(mOwnerTable2);
        mOwnerTable2 = nullptr;
    }
    if (cIGZUnknown *const held = mUnidentified23C) {
        mUnidentified23C = nullptr;
        held->Release();
    }
    if (ifaces::cITSObjectDefinition *const definition = mDefinition) {
        mDefinition = nullptr;
        definition->Release();
    }

    // What the members hold, in the order the original's member destructors let go of it (members last to first).
    // The other standard containers free their storage as this body ends, and count nothing.
    if (mDataTables) mDataTables->Release();
    mMaterialOverrides.clear(); // releases each override entry
    mModelSlots.ReleaseAndFree();
    mRoutingSlots.ReleaseAndFree();
    mSlots.ReleaseAndFree();
    if (mInteractionTable) mInteractionTable->Release();
    for (FootprintCache *cache : {&mFootprint, &mBaseFootprint}) {
        if (!cache->mBegin) continue;
        FreeThroughAllocatorService(cache->mBegin, static_cast<uint32_t>(cache->mCapacity - cache->mBegin) / 4);
        cache->mBegin = cache->mEnd = cache->mCapacity = nullptr;
    }
    if (mAttachment) mAttachment->Release();
    if (mInventoryCursor) mInventoryCursor->Release();
    // The object arrays go before the string set: their words go back through the allocator service.
    std::vector<int16_t>().swap(mObjectArrayCursors);
    std::vector<TSObjectWordArray>().swap(mObjectArrays);
    if (mStringSet) mStringSet->Release();
}

cTSObject *cTSObject::DeletingDestructor(uint32_t flags)
{
    this->cTSObject::~cTSObject();
    if (flags & 1) operator delete(this, kObjectSize);
    return this;
}

// ---- slots 52 / 53 ----

int32_t cTSObject::OwnValueOrField12(int32_t entry)
{
    if ((mData[kDataOwnTableFlags] & 1) && mDataTables) {
        const DataTableValue key(entry);
        DataTableValue value;
        if (mDataTables->GetValue(kOwnValuesTable, key, &value)) return value.AsInt();
    }
    return As<ifaces::cTSObject>(this)->GetDefinitionField12();
}

int32_t cTSObject::GetTableEntry1OrField12() { return OwnValueOrField12(kOwnValueEntryA); }

int32_t cTSObject::GetTableEntry2OrField12() { return OwnValueOrField12(kOwnValueEntryB); }

// ---- footprint corners (slots 163-169) ----

float *cTSObject::QuadrantCornerRect(float *out, uint32_t bit)
{
    switch (static_cast<int16_t>(bit)) {
    case 0x1:
    case 0x100: return WriteRect(out, {-kHalf, -kHalf, -kHalf, kHalf});
    case 0x2:
    case 0x200: return WriteRect(out, {-kHalf, kHalf, kHalf, kHalf});
    case 0x4:
    case 0x400: return WriteRect(out, {kHalf, kHalf, kHalf, -kHalf});
    case 0x8:
    case 0x800: return WriteRect(out, {kHalf, -kHalf, -kHalf, -kHalf});
    case 0x10:
    case 0x20: return WriteRect(out, {kHalf, kHalf, -kHalf, -kHalf});
    case 0x40:
    case 0x80: return WriteRect(out, {-kHalf, kHalf, kHalf, -kHalf});
    default: return WriteRect(out, kNoRect);
    }
}

namespace {

// The object's tile and facing, for the edge slots (163, 165, 166).
struct TileAndFacing {
    int32_t tile[3];
    int32_t facing;

    explicit TileAndFacing(ifaces::cTSObject *self)
    {
        float position[3];
        worldmath::PositionToTile(tile, static_cast<const float *>(self->GetDefinitionKey(position)));
        facing = self->GetFacingNotch();
    }
};

// The position in kCornerBits of the `index`th bit in [first, first + count) that `counts` accepts; -1 when none.
template <typename Counts> int32_t NthCorner(int32_t first, int32_t count, int32_t index, Counts counts)
{
    int32_t found = 0;
    for (int32_t i = 0; i < count; ++i) {
        if (!counts(i, kCornerBits[first + i])) continue;
        if (found == index) return first + i;
        ++found;
    }
    return -1;
}

} // namespace

float *cTSObject::GetPlacementSegmentA(float *out, int32_t index)
{
    auto *const self = As<ifaces::cTSObject>(this);
    const int32_t flags = static_cast<int16_t>(self->GetPlacementFlags());
    const TileAndFacing at(self);
    const int32_t corner =
        NthCorner(0, kTileCornerCount, index, [flags](int32_t, uint32_t bit) { return (bit & flags) != 0; });
    if (corner < 0) return WriteRect(out, kNoRect);
    worldheights::QuadrantEdgeCorners(out, kCornerBits[corner], at.tile, &at.facing);
    return out;
}

float *cTSObject::GetPlacementCornerRect(float *out, int32_t index)
{
    const int32_t flags = static_cast<int16_t>(As<ifaces::cTSObject>(this)->GetPlacementFlags());
    const int32_t corner =
        NthCorner(0, kTileCornerCount, index, [flags](int32_t, uint32_t bit) { return (bit & flags) != 0; });
    if (corner < 0) return WriteRect(out, kNoRect);
    return QuadrantCornerRect(out, kCornerBits[corner]);
}

namespace {

// Slots 165 / 168: a placement corner counts when its bit is set, the flags 0x20 / 0x80 when theirs is clear.
auto PlacementCornerCounts(int32_t flags)
{
    return [flags](int32_t i, uint32_t bit) { return ((bit & flags) != 0) == (i < kPlacementCornersSet); };
}

} // namespace

float *cTSObject::GetPlacementSegmentB(float *out, int32_t index)
{
    auto *const self = As<ifaces::cTSObject>(this);
    const int32_t flags = static_cast<int16_t>(self->GetPlacementFlags());
    const TileAndFacing at(self);
    const int32_t corner = NthCorner(kPlacementCornerFirst, kPlacementCornerCount, index, PlacementCornerCounts(flags));
    if (corner < 0) return WriteRect(out, kNoRect);
    worldheights::QuadrantEdgeCorners(out, kCornerBits[corner], at.tile, &at.facing);
    return out;
}

float *cTSObject::GetAttribute67SegmentA(float *out, int32_t index)
{
    auto *const self = As<ifaces::cTSObject>(this);
    const int32_t count = self->CountAttribute67LowBits();
    const int32_t attribute = static_cast<int16_t>(self->GetAttribute67());
    const TileAndFacing at(self);
    const int32_t corner = NthCorner(0, count, index, [attribute](int32_t, uint32_t bit) { return (bit & attribute) != 0; });
    if (corner < 0) return WriteRect(out, kNoRect);
    worldheights::QuadrantEdgeCorners(out, kCornerBits[corner], at.tile, &at.facing);
    return out;
}

float *cTSObject::GetAttribute67CornerRect(float *out, int32_t index)
{
    auto *const self = As<ifaces::cTSObject>(this);
    self->CountAttribute67LowBits(); // asked, and not used
    const int32_t attribute = static_cast<int16_t>(self->GetAttribute67());
    const int32_t corner =
        NthCorner(0, kAttributeCornerCount, index, [attribute](int32_t, uint32_t bit) { return (bit & attribute) != 0; });
    if (corner < 0) return WriteRect(out, kNoRect);
    return QuadrantCornerRect(out, kCornerBits[corner]);
}

float *cTSObject::GetPlacementCornerRectB(float *out, int32_t index)
{
    const int32_t flags = static_cast<int16_t>(As<ifaces::cTSObject>(this)->GetPlacementFlags());
    const int32_t corner = NthCorner(kPlacementCornerFirst, kPlacementCornerCount, index, PlacementCornerCounts(flags));
    if (corner < 0) return WriteRect(out, kNoRect);
    return QuadrantCornerRect(out, kCornerBits[corner]);
}

float *cTSObject::GetFootprintTileRect(float *out, int32_t index)
{
    const int32_t tiles = static_cast<int16_t>(mData[kDataFootprintTiles]);
    int32_t found = 0;
    for (int32_t bit = 0; bit < kFootprintTileBits; ++bit) {
        if (!(tiles & (1 << bit))) continue;
        if (found == index) return WriteRect(out, kFootprintTileRects[bit]);
        ++found;
    }
    return WriteRect(out, kNoRect);
}

// ---- slot 188 ----

uint8_t cTSObject::IsAvailable()
{
    uint8_t bytes[4];
    int32_t tile[3];
    simgeom::TileFromBytes(tile, As<ifaces::cTSObject>(this)->GetTileBytes(bytes));
    if (!mInitialized) return 0;
    const nTSWorld::WorldTile where = {tile[0], tile[1], tile[2], 0, {}};
    return worldsvc::CachedWorldDB()->IsInside(&where);
}

// ---- owner events (slots 207 / 209) ----

void cTSObject::NotifyRoutingOwnerEvent()
{
    auto *const self = As<ifaces::cTSObject>(this);
    if (!static_cast<uint16_t>(self->GetEntryTreeId(kOwnerEntryTree))) return;
    uint16_t first;
    uint16_t second;
    if (!self->RefreshRoutingOwnerPair(&first, &second)) return;
    uint16_t args[4] = {first, second, 0, 0};
    self->NotifyObjectEvent(kOwnerEvent, self->GetObjectId(), args, 0, 0);
}

void cTSObject::NotifyEvent9AndRoutingOwner()
{
    auto *const self = As<ifaces::cTSObject>(this);
    self->NotifyObjectEvent(kChangedEvent, 0, nullptr, 0, 0);
    if (self->IsRoutingContainer()) NotifyRoutingOwnerEvent();
}

void cTSObject::ApplyOwnerIdChange()
{
    auto *const self = As<ifaces::cTSObject>(this);
    if (mAppliedOwnerId == static_cast<int16_t>(mData[kDataOwnerId]) &&
        !(self->ObjectKind() == kWallObjectKind && self->HasPlacementWallFlags())) {
        return;
    }
    mAppliedOwnerId = static_cast<int16_t>(mData[kDataOwnerId]);
    if (self->IsRoutingContainer()) {
        NotifyRoutingOwnerEvent();
    } else if (static_cast<uint16_t>(self->GetEntryTreeId(kOwnerEntryTree))) {
        uint16_t args[4] = {mData[kDataOwnerId], kNoSecondOwner, 0, 0};
        self->NotifyObjectEvent(kOwnerEvent, mObjectId, args, 0, 0);
    }
    self->NotifyPlaceablesOwnerChanged();
}

// ---- slot 256 ----

void cTSObject::AppendRoutingSlot(cIGZUnknown *slot)
{
    const cRZAutoRefCount<cIGZUnknown> held(slot);
    mRoutingSlots.PushBack(slot);
}

// ---- slot 260 ----

void cTSObject::DumpTreeStack(cIGZOStream *sink)
{
    auto *const self = As<ifaces::cTSObject>(this);
    auto *const treeSim = As<ifaces::cTSTreeSim>(static_cast<cEdithObject *>(this));
    cRZString text;
    const int32_t count = treeSim->GetStack()->Count();
    text.Sprintf(kDumpHeader, static_cast<int16_t>(self->GetObjectId()), self->GetName(), count);
    WriteText(sink, text);
    if (static_cast<int16_t>(treeSim->GetErrorCode())) {
        cRZString error;
        self->GetTreeErrorText(&error);
        text.Sprintf(kDumpError, error.ToChar());
        WriteText(sink, text);
    }
    text.Sprintf(kDumpIterations, treeSim->GetStepCount());
    WriteText(sink, text);

    for (int32_t i = count - 1; i >= 0; --i) {
        ifaces::cTSTreeStackElem *const frame = treeSim->GetStack()->GetAt(i);
        text.Sprintf(kDumpFrame, i);
        WriteText(sink, text);
        text.Sprintf(kDumpStackObjectId, static_cast<int16_t>(frame->GetStackObjectId()));
        WriteText(sink, text);
        if (ifaces::cTSObject *const stackObject =
                self->GetObjectModule()->FindObject(static_cast<int16_t>(frame->GetStackObjectId()))) {
            text.Sprintf(kDumpStackObjectName, stackObject->GetName());
            WriteText(sink, text);
        }

        cRZString treeName;
        frame->GetTreeName(&treeName);
        cRZString source;
        cITSObjectFileRef *fileRef = nullptr;
        uint32_t version = 0;
        if (frame->GetOwner()) {
            const TreeHeld<ifaces::TreeOwner> owner(frame->GetOwner());
            fileRef = static_cast<cITSObjectFileRef *>(owner->GetSourceForId(static_cast<uint16_t>(frame->GetTreeId())));
            const TreeHeld<ifaces::cTSBehaviorTree> tree(owner->GetTree(static_cast<uint16_t>(frame->GetTreeId())));
            if (tree) {
                version = tree->GetTreeVersion();
                if (cIGZUnknown *const debug = mDebugService.Get()) {
                    const char *const nodeText = As<ifaces::TraceDebugService>(debug)->GetNodeText(
                        owner.get(), static_cast<int16_t>(frame->GetTreeId()),
                        static_cast<uint16_t>(frame->GetNodeIndex()));
                    text.Sprintf(kDumpNodeText, nodeText);
                    WriteText(sink, text);
                }
            }
        }
        if (fileRef) fileRef->GetDisplayName(&source);

        text.Sprintf(kDumpNode, static_cast<uint16_t>(frame->GetNodeIndex()));
        WriteText(sink, text);
        text.Sprintf(kDumpTree, static_cast<int16_t>(frame->GetTreeId()), treeName.ToChar(), version);
        WriteText(sink, text);
        text.Sprintf(kDumpSource, source.ToChar());
        WriteText(sink, text);
        text.Sprintf(kDumpPrimState, frame->GetResumeState());
        WriteText(sink, text);
        text.Sprintf(kDumpParams);
        WriteText(sink, text);
        for (int32_t j = 0; j < frame->GetArgCount(); ++j) {
            text.Sprintf(kDumpWord, static_cast<int16_t>(frame->GetArg(j)));
            WriteText(sink, text);
        }
        text.Sprintf(kDumpLocals);
        WriteText(sink, text);
        for (int32_t j = 0; j < frame->GetLocalCount(); ++j) {
            text.Sprintf(kDumpWord, static_cast<int16_t>(frame->GetLocal(j)));
            WriteText(sink, text);
        }
        if (sink) *sink << kDumpNewline;
    }
}

// ---- slot 290 ----

bool cTSObject::ApplyMaterialOverride(cITSModelMaterialEntry *entry)
{
    if (!entry) return false;
    auto *const self = As<ifaces::cTSObject>(this);
    HeldVirtualBase held;
    if (!self->FindModelInterface(kSceneObjectClassId, nTSSG::cIObject::kIid, held.Out())) return false;
    auto *const model = static_cast<nTSSG::cIObject *>(held.Get());

    // The subset's name (asked twice: its length, then its text) and the material's.
    const cRZString subset(entry->GetSubsetName().c_str(), entry->GetSubsetName().size());
    const cRZString material(entry->GetMaterialBase()->GetName());
    model->ForEachSkinExtension(material.ToChar(), subset.ToChar(), 0);

    mMaterialOverrides[subset] = entry;

    // Every catalog entry of the object's group in the same family has its material's anim index recorded in the string
    // set (as entry index + 1).
    if (cITSMaterialCatalog *const catalog = MaterialCatalog()) {
        MaterialList list{};
        catalog->GetByGroup(&list, entry->GetObjectGuid(), nullptr, nullptr, nullptr);
        for (void **it = list.mFirst; it != list.mLast; ++it) {
            auto *const other = static_cast<cITSModelMaterialEntry *>(*it);
            const cRZAutoRefCount<cITSModelMaterialEntry> heldOther(other);
            // The family is a 16-byte key.
            const void *const family = entry->GetFamily();
            if (std::memcmp(family, other->GetFamily(), kFamilyBytes) != 0) continue;
            const char *const materialName = other->GetMaterialBase()->GetName();
            int32_t index;
            {
                cRZString otherMaterial(materialName);
                const GZString subsetName = other->GetSubsetName();
                cRZString otherSubset(subsetName.c_str());
                const GZString modelName = other->GetModelName();
                cRZString otherModel(modelName.c_str());
                index = self->FindMaterialAnimIndex(&otherModel, &otherSubset, &otherMaterial);
            }
            if (index >= 0) {
                cITSStringSet *const strings = mStringSet;
                const cRZString name(materialName);
                strings->SetString(&name, index + 1, 0);
            }
        }
        list.ReleaseAndFree();
    }

    // Function-table entry 0x36 runs (when it has a tree) with the model's flag 0x117 raised.
    model->SetUnidentified117(1);
    if (ifaces::cTSTreeSim *const treeSim = self->GetTreeSim()) {
        const uint16_t id = mObjectId;
        uint16_t args[4] = {};
        ifaces::cIEdithObjectFunction *const function = self->GetFunctionTable()->GetFunction(kMaterialOverrideFunction);
        if (function && function->GetTreeId()) {
            treeSim->CallTree(self->GetTreeOwner(), id, static_cast<uint16_t>(function->GetTreeId()), id,
                              kCallTreeMode, args, 0, 0);
        }
    }
    model->SetUnidentified117(0);

    // The display list's render strategy is told to redraw (as cTSSGSystem::RefreshMaterials).
    if (void *const detail = nGZSceneGraph::GetDetailObject()) {
        if (auto *const strategy = As<nGZSceneGraph::cIDisplayList>(detail)->GetRenderStrategy()) {
            HeldRef refresher;
            if (strategy->QueryInterface(nTSSG::cITSDisplayListRenderStrategy::kIid, refresher.Out()))
                As<nTSSG::cITSDisplayListRenderStrategy>(refresher.Get())->Invalidate();
        }
    }
    return true;
}
