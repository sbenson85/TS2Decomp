// cEdithMTObject, the rest of the multi-tile subclass of cTSObject: its constructor, the object slots 201 and up that
// spread an operation over the group or hand it to the lead part, and the group slots past cITSObject's (359..362).
// The deleting destructor (0x546cc0) is the compiler's. Calls on another part go through its face or object
// interface; a part's own cTSObject body is called qualified where the original calls it directly.
#include "ts/cEdithMTObject.h"

#include "game/vtable.h"
#include "gz/cIGZIStream.h"
#include "gz/cIGZOStream.h"
#include "ifaces/cEdithObject.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cTSObject.h"
#include "sg/cObject.h"
#include "ts/cTSObjectHeld.h"
#include "ts/cTSObjectSelector.h"

#include <cmath>
#include <vector>

using tsobject_held::HeldVirtualBase;

namespace {

constexpr uint32_t kSceneObjectClassId = 0xfa1c39f7;
constexpr uint32_t kFlagNotRoutingContainer = 0x10000; // object flag bit that stops the lead answering for a part
constexpr uint32_t kMasterFieldDefaultRoomWeight = 0x2d;

} // namespace

// ---- construction ----

cEdithMTObject::cEdithMTObject(cITSObjectSelector *selector, ObjectRegistry *registry, cIEdithMTObject *lead)
    : cTSObject(selector, registry)
{
    mHost = nullptr;
    mNextHost = nullptr;
    cEdithMTObject::JoinGroup(lead, true);
    cEdithMTObject::SetTilePosition(0, 0, 0);
    cEdithMTObject::SetAltTilePosition(0, 0, 0);
}

// ---- life cycle ----

void cEdithMTObject::ResetObjectData(uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    if (static_cast<uint8_t>(b) != 0) {
        // The flag keeps the caller's upper bytes; only its low byte is made from `a`.
        const uint32_t flag = (b & ~0xffu) | (static_cast<uint16_t>(a) != 0 ? 1u : 0u);
        if (As<ifaces::cEdithObject>(static_cast<cEdithObject *>(this))->ShouldSkipReset(flag) != 0) return;
        if (ShouldSkipReset(flag)) return;
    }

    // Only the lead resets the group.
    cIEdithMTObject *const self = this;
    if (GetHost() != self) {
        GetHost()->GetMainObject()->ResetObjectData(a, 0, c, d);
        return;
    }
    for (cIEdithMTObject *host = self; host; host = host->GetNextHost())
        host->GetPart()->cTSObject::ResetObjectData(a, 0, c, d);
    UpdateAltTilePositions();

    // The master definition's words 0x6a / 0x6b, for the parts whose own definition has neither.
    uint16_t masterFirst = 0;
    uint16_t masterSecond = 0;
    if (GetObjectInfo() && GetObjectInfo()->GetMaster() && GetObjectInfo()->GetMaster()->GetDefinition()) {
        masterFirst = static_cast<uint16_t>(GetObjectInfo()->GetMaster()->GetDefinition()->GetWordField(0x6a));
        masterSecond = static_cast<uint16_t>(GetObjectInfo()->GetMaster()->GetDefinition()->GetWordField(0x6b));
    }

    for (cIEdithMTObject *host = self; host; host = host->GetNextHost()) {
        uint16_t args[8] = {static_cast<uint8_t>(d)};
        host->GetMainObject()->NotifyObjectEvent(0, 0, args, 0, false);
        host->GetMainObject()->GetEdithObject()->OnResetMain();

        const uint16_t partFirst = static_cast<uint16_t>(
            host->GetMainObject()->GetObjectInfo()->GetDefinition()->GetWordField(0x6a));
        const uint16_t partSecond = static_cast<uint16_t>(
            host->GetMainObject()->GetObjectInfo()->GetDefinition()->GetWordField(0x6b));
        // ORIGINAL-BUG (0x548f22 / 0x548f3c): data word 0x52 gets the 0x6a word, not the 0x6b one, both from the part
        // and from the master (cTSObject::ResetObjectData gives it field 0x6b).
        if (partFirst != 0 || partSecond != 0) {
            host->GetMainObject()->SetAttribute(0x2a, partFirst);
            host->GetMainObject()->SetAttribute(0x52, partFirst);
        } else if (masterFirst != 0 || masterSecond != 0) {
            host->GetMainObject()->SetAttribute(0x2a, masterFirst);
            host->GetMainObject()->SetAttribute(0x52, masterFirst);
        }

        if (static_cast<uint16_t>(a) != 0) host->GetMainObject()->RunObjectToCompletion(0, 1, 1);
        host->GetMainObject()->FinishReset();
        host->GetMainObject()->GetEdithObject()->OnResetComplete();
    }
}

void cEdithMTObject::AdvancePhase(int32_t phase, const void *eventArgs)
{
    cIEdithMTObject *const self = this;
    if (GetHost() != self) return;
    BeginPlacementChange();
    for (cIEdithMTObject *host = self; host; host = host->GetNextHost()) {
        host->GetPart()->cTSObject::AdvancePhase(phase, eventArgs);
        if (phase < 0x3a) host->UpdateAltTilePositions();
    }
    EndPlacementChange();
}

void cEdithMTObject::RestartMainTree()
{
    if (GetHost() != static_cast<cIEdithMTObject *>(this)) {
        GetHost()->GetMainObject()->RestartMainTree();
        return;
    }
    for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost())
        host->GetPart()->cTSObject::RestartMainTree();
}

void cEdithMTObject::NotifyEvent49AndRemoveCompanion()
{
    // Each part gets event 0x31; unlike cTSObject's, no companion object is removed.
    for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost())
        host->GetMainObject()->NotifyObjectEvent(0x31, 0, nullptr, 0, false);
}

void cEdithMTObject::SetUnidentified2E8(uint32_t a)
{
    cIEdithMTObject *const lead = GetHost();
    if (!lead) return;
    if (lead != static_cast<cIEdithMTObject *>(this)) lead->GetMainObject()->SetUnidentified2E8(a);
    else cTSObject::SetUnidentified2E8(a);
}

uint32_t cEdithMTObject::GetUnidentified2E8()
{
    cIEdithMTObject *const lead = GetHost();
    if (!lead) return 0;
    if (lead != static_cast<cIEdithMTObject *>(this)) return lead->GetMainObject()->GetUnidentified2E8();
    return cTSObject::GetUnidentified2E8();
}

// ---- placement ----

void cEdithMTObject::BeginPlacementChange()
{
    // The lead keeps the group's nesting count and takes every part's footprint out on the outermost begin.
    cIEdithMTObject *const self = this;
    if (GetHost() != self) {
        GetHost()->GetMainObject()->BeginPlacementChange();
        return;
    }
    if (!static_cast<uint8_t>(HasPendingRouteWait())) {
        for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost())
            host->GetMainObject()->UnplaceFootprintIfPlaced();
    }
    ++mPlacementNesting;
}

void cEdithMTObject::EndPlacementChange()
{
    cIEdithMTObject *const self = this;
    cIEdithMTObject *const lead = GetHost();
    if (lead != self) {
        // A part's own count (never raised by BeginPlacementChange above) is used up before the lead is told.
        if (mPlacementNesting > 0) {
            --mPlacementNesting;
            return;
        }
        GetHost()->GetMainObject()->EndPlacementChange();
        return;
    }
    --mPlacementNesting;
    if (!static_cast<uint8_t>(HasPendingRouteWait())) {
        for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost())
            host->GetMainObject()->ApplyPlacementChange();
    }
}

uint32_t cEdithMTObject::HasPendingRouteWait()
{
    if (static_cast<uint8_t>(cTSObject::HasPendingRouteWait())) return 1;
    return static_cast<uint8_t>(GetHost()->GetPart()->cTSObject::HasPendingRouteWait()) != 0;
}

void cEdithMTObject::MarkPlacementDirty()
{
    for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost())
        host->GetPart()->cTSObject::MarkPlacementDirty();
}

void cEdithMTObject::SetBaseFootprintBuilt(uint32_t built)
{
    for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost())
        host->GetPart()->cTSObject::SetBaseFootprintBuilt(built);
}

void cEdithMTObject::UpdateRoutingObstacles()
{
    if (static_cast<uint8_t>(HasPendingRouteWait())) return;
    for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost())
        host->GetPart()->cTSObject::UpdateRoutingObstacles();
}

void cEdithMTObject::SetGraphicState(uint32_t state) { GetHost()->GetPart()->cTSObject::SetGraphicState(state); }

void cEdithMTObject::PlaceFootprintRects()
{
    const int32_t kind = ObjectKind();
    if ((kind == 0x12 || kind == 0xd) && GetHost()->GetMainObject()->GetAttribute(0x46) != 0) return;
    cTSObject::PlaceFootprintRects();
}

void cEdithMTObject::AddRouteObstacles()
{
    if (!static_cast<uint8_t>(IsAvailable())) return;
    if (static_cast<uint8_t>(HasPendingRouteWait())) return;
    if (GetHost() == static_cast<cIEdithMTObject *>(this)) AddRouteObstaclesImpl();
}

// ---- routing ----

bool cEdithMTObject::IsRoutingContainer()
{
    cIEdithMTObject *const self = this;
    if (GetHost() != self) {
        cITSObject *const main = GetHost()->GetMainObject();
        if (main && !main->TestFlags(kFlagNotRoutingContainer) && main->GetObjectInfo())
            return main->IsRoutingContainer();
        return false;
    }
    return cTSObject::IsRoutingContainer();
}

bool cEdithMTObject::IsClosestTileForRoutingSlot(int32_t slotIndex)
{
    // Whether this part's offset for routing slot `slotIndex` is the shortest among the parts that have the slot and a
    // cleanup tree (the first of equals).
    const int32_t slot = static_cast<int16_t>(slotIndex);
    cIEdithMTObject *best = nullptr;
    float bestDistance = 0.0f;
    for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost()) {
        if (slot >= static_cast<int32_t>(host->GetMainObject()->GetRoutingSlotCount())) continue;
        if (!static_cast<uint8_t>(host->GetPart()->cTSObject::HasCleanupTree())) continue;
        float offset[3];
        host->GetPart()->GetRoutingSlotOffset(offset, static_cast<uint32_t>(slot), 0.0f);
        const float squared = offset[1] * offset[1] + offset[0] * offset[0];
        const float distance = static_cast<float>(std::sqrt(static_cast<double>(squared)));
        if (!best || bestDistance > distance) {
            best = host;
            bestDistance = distance;
        }
    }
    return best == static_cast<cIEdithMTObject *>(this);
}

int32_t cEdithMTObject::GetPortalIndex(uint32_t objectId, uint32_t portal)
{
    if (GetHost() != static_cast<cIEdithMTObject *>(this))
        return GetHost()->GetPart()->cTSObject::GetPortalIndex(objectId, portal);
    return cTSObject::GetPortalIndex(objectId, portal);
}

bool cEdithMTObject::RefreshRoutingOwnerPair(uint16_t *first, uint16_t *second)
{
    if (GetHost() != static_cast<cIEdithMTObject *>(this))
        return GetHost()->GetPart()->cTSObject::RefreshRoutingOwnerPair(first, second);
    return cTSObject::RefreshRoutingOwnerPair(first, second);
}

uint32_t cEdithMTObject::HasCleanupTree()
{
    for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost()) {
        if (static_cast<uint8_t>(host->GetPart()->cTSObject::HasCleanupTree())) return 1;
    }
    return 0;
}

void cEdithMTObject::CollectNamedLinks(cTSObject *target)
{
    for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost())
        host->GetPart()->cTSObject::CollectNamedLinks(target);
}

// ---- events and model ----

void cEdithMTObject::SendObjectEvent(uint32_t event, bool runOwnTree, bool propagate, uint32_t argument)
{
    for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost())
        host->GetPart()->cTSObject::SendObjectEvent(event, runOwnTree, propagate, argument);
}

uint8_t cEdithMTObject::CollectSubtreeObjectIds(std::vector<uint16_t> *ids, uint32_t skipOwnTree, const char *name,
                                                uint32_t d, uint32_t e, uint32_t skipChildren)
{
    if (GetHost() != static_cast<cIEdithMTObject *>(this))
        return GetHost()->GetMainObject()->CollectSubtreeObjectIds(ids, skipOwnTree, name, d, e, skipChildren);
    uint32_t skip = skipOwnTree;
    for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost()) {
        const uint8_t collected =
            host->GetPart()->cTSObject::CollectSubtreeObjectIds(ids, skip, name, d, e, skipChildren);
        if (!collected && static_cast<uint8_t>(e) != 0) return 0;
        skip = 1; // the named tree is run for the first part only
    }
    return 1;
}

void cEdithMTObject::AddModelSkinTextureKeys(void *sink)
{
    if (GetHost() != static_cast<cIEdithMTObject *>(this)) {
        GetHost()->GetMainObject()->AddModelSkinTextureKeys(sink);
        return;
    }
    HeldVirtualBase model;
    if (As<ifaces::cTSObject>(this)->FindModelInterface(kSceneObjectClassId, nTSSG::cIObject::kIid, model.Out()) != 0)
        static_cast<nTSSG::cIObject *>(model.Get())->AddSkinTextureKeys(sink);
}

bool cEdithMTObject::WriteWithModel(cIGZOStream *stream, bool includeModel)
{
    if (GetHost() != static_cast<cIEdithMTObject *>(this))
        return GetHost()->GetMainObject()->WriteWithModel(stream, includeModel);
    for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost()) {
        if (!host->GetPart()->cTSObject::WriteWithModel(stream, false)) return false;
    }
    if (includeModel) {
        HeldVirtualBase model;
        if (As<ifaces::cTSObject>(this)->FindModelInterface(kSceneObjectClassId, nTSSG::cIObject::kIid, model.Out())) {
            if (!static_cast<nTSSG::cIObject *>(model.Get())->WriteState(As<ifaces::cIGZOStream>(stream)))
                return false;
        }
    }
    return true;
}

bool cEdithMTObject::ReadWithModel(cIGZIStream *stream, std::map<int16_t, int16_t> *idMap, bool includeModel,
                                   int32_t version)
{
    if (GetHost() != static_cast<cIEdithMTObject *>(this))
        return GetHost()->GetMainObject()->ReadWithModel(stream, idMap, includeModel, version);
    for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost()) {
        if (!host->GetPart()->cTSObject::ReadWithModel(stream, idMap, false, version)) return false;
    }
    if (includeModel) {
        HeldVirtualBase model;
        if (As<ifaces::cTSObject>(this)->FindModelInterface(kSceneObjectClassId, nTSSG::cIObject::kIid, model.Out())) {
            if (!static_cast<nTSSG::cIObject *>(model.Get())
                     ->ReadState(As<ifaces::cIGZIStream>(stream), static_cast<uint32_t>(version)))
                return false;
        }
    }
    return true;
}

bool cEdithMTObject::RemapObjectIds(std::map<int16_t, int16_t> *idMap, int16_t offset, bool runTree)
{
    if (GetHost() != static_cast<cIEdithMTObject *>(this))
        return GetHost()->GetMainObject()->RemapObjectIds(idMap, offset, runTree);
    const uint16_t leadId = GetHost()->GetMainObject()->GetObjectId();
    bool run = runTree;
    for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost()) {
        host->GetPart()->cTSObject::RemapObjectIds(idMap, offset, run);
        host->GetPart()->SetAttribute(0x13, leadId);
        run = false; // only the first part runs the tree
    }
    UpdateAltTilePositions();
    return true;
}

// ---- queries ----

bool cEdithMTObject::QueryEdithInterface(uint32_t iid, void **out)
{
    for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost()) {
        if (host->GetMainObject()->GetEdithObject()->QueryComponents(iid, out)) return true;
    }
    return false;
}

uint32_t cEdithMTObject::QueryNodePositionInto(uint32_t out, uint32_t a2, float a3)
{
    // The lead's node, seen from this part's tile.
    GetHost()->GetPart()->cTSObject::QueryNodePositionInto(out, a2, a3);
    float offset[3];
    GetLeadTileOffset(offset);
    float *const position = reinterpret_cast<float *>(out);
    position[0] -= offset[0];
    position[1] -= offset[1];
    position[2] -= offset[2];
    return out;
}

uint32_t cEdithMTObject::QueryNodeFacingNotch(uint32_t a)
{
    return GetHost()->GetPart()->cTSObject::QueryNodeFacingNotch(a);
}

uint32_t cEdithMTObject::HasPlacementWallFlags() { return GetHost()->GetPart()->cTSObject::HasPlacementWallFlags(); }

uint32_t cEdithMTObject::GetDefaultRoomWeight()
{
    return GetObjectInfo()->GetMaster()->GetDefinition()->GetWordField(kMasterFieldDefaultRoomWeight);
}

bool cEdithMTObject::UnidentifiedSlot357() { return GetHost() == static_cast<cIEdithMTObject *>(this); }

void *cEdithMTObject::FindGroupSibling()
{
    if (ObjectKind() != 10) return cTSObject::FindGroupSibling();
    cIEdithMTObject *const self = this;
    // The last part that is neither this one nor the end of the chain.
    cIEdithMTObject *found = nullptr;
    for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost()) {
        if (host != self && host->GetNextHost()) found = host;
    }
    return found ? found->GetMainObject() : nullptr;
}

// ---- the slots past cITSObject's ----

void cEdithMTObject::SetLeadHost(cIEdithMTObject *lead)
{
    mHost = lead;
    const uint16_t leadId = lead ? lead->GetMainObject()->GetObjectId() : GetMainObject()->GetObjectId();
    GetMainObject()->SetAttribute(0x13, leadId);
}

void cEdithMTObject::SetNextHost(cIEdithMTObject *next) { mNextHost = next; }

void cEdithMTObject::SetLowStateFlagsOnParts(uint32_t flags)
{
    if (HasAdjacencyTree()) {
        cTSObject::SetLowStateFlags(static_cast<uint32_t>(static_cast<int16_t>(flags)));
        return;
    }
    // From this part to the end of the chain, not the whole group.
    for (cIEdithMTObject *host = this; host; host = host->GetNextHost())
        host->GetPart()->cTSObject::SetLowStateFlags(flags & 0x1f);
}

int32_t *cEdithMTObject::GetCentreFixedPosition(int32_t *out)
{
    int32_t count = 0;
    out[1] = 0;
    out[0] = 0;
    for (cIEdithMTObject *host = GetHost(); host; host = host->GetNextHost()) {
        const int32_t *const position = host->GetMainObject()->GetFixedPosition();
        ++count;
        out[0] += position[0];
        out[1] += position[1];
    }
    out[1] = static_cast<int32_t>(static_cast<float>(out[1]) / static_cast<float>(count));
    out[0] = static_cast<int32_t>(static_cast<float>(out[0]) / static_cast<float>(count));
    return out;
}
