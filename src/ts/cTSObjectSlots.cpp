// Primary-vtable slots of cTSObject (field map and conventions: src/ts/cTSObject.h).
#include "ts/cTSObject.h"
#include "game/game.h"
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/ObjectTracker.h"
#include "ifaces/ObjectTrackerHost.h"
#include "ifaces/SimServiceC.h"
#include "ifaces/cEdithObject.h"
#include "ifaces/cIEdithObject.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cITSObjectGroup.h"
#include "ifaces/cITSObjectSlot.h"
#include "ifaces/cITSRouteManager.h"
#include "ifaces/cITSRoutingSlot.h"
#include "ifaces/cTSBehavior.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeSim.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cGZAllocatorService.h"
#include "rz/cRZString.h"
#include "sg/cObject.h"
#include "simantics/FindBestAction.h"
#include "simantics/TreeSim.h"
#include "ts/cITSEffectsExtension.h"
#include "ts/cTSObjectHeld.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSString.h"

#include <cstdint>
#include <cstring>
#include <new>
#include <vector>

using namespace tsobject_held;

namespace {

constexpr uint32_t kSpatialDataSourceIid = 0xaae90adb;
constexpr uint32_t kMultiTileTrackerIid = 0x5a6216f6;
constexpr uint32_t kSceneObjectClassId = 0xfa1c39f7;
constexpr uint32_t kObjectSlotClassId = 0xfba4da53;
constexpr uint32_t kObjectSlotIid = 0xfba4da4d;

// Two float values (compared by their bits) are near when their sortable-integer difference is within -32..31: negative floats
// are flipped to sort below the positive ones, and each sign bit corrects the difference by one.
bool NearBits(uint32_t a, uint32_t b)
{
    const uint32_t signA = a >> 31, signB = b >> 31;
    const uint32_t keyA = ((0u - signA) >> 1) ^ a, keyB = ((0u - signB) >> 1) ^ b;
    const int32_t difference = static_cast<int32_t>(keyA - keyB - signB + signA);
    // The original tests ((d >> 26) ^ d) & ~31 == 0, which holds exactly for d in -32..31 (any shift of 5 or more gives that range).
    return difference >= -32 && difference <= 31;
}

// A wall segment (two corners as floats, a level number each: x1 y1 level1 x2 y2 level2 as six dwords) matches another when the
// corners are near and the levels equal, in either direction.
bool SameSegment(const uint32_t *a, const uint32_t *b)
{
    if (a[2] == b[2] && NearBits(a[0], b[0]) && NearBits(a[1], b[1]) && a[5] == b[5] && NearBits(a[3], b[3]) && NearBits(a[4], b[4])) return true;
    return a[5] == b[2] && NearBits(a[3], b[0]) && NearBits(a[4], b[1]) && a[2] == b[5] && NearBits(a[0], b[3]) && NearBits(a[1], b[4]);
}

} // namespace

void cTSObject::SetUnidentified194(uint32_t a)
{
    mUnidentified194 = a;
}

void cTSObject::RestartMainTree()
{
    mData[0x3e] = 0;
    mData[0x1d] = static_cast<uint16_t>(-1);
    mData[0x08] &= 0xfedf;
    // Two dwords (0, -1 as 16-bit pairs), not an array: the original has no /GS cookie in this frame.
    struct {
        int32_t first, second;
    } pairs = {static_cast<int32_t>(0xffff0000), static_cast<int32_t>(0xffff0000)};
    auto *const iface = As<ifaces::cTSObject>(this);
    iface->SetFixedPosition(&pairs, 1, 0);
    // Sequenced explicitly to match original x86 right-to-left evaluation after SetFixedPosition:
    // read mObjectId first, then GetEntryTreeId(1), then GetTreeOwner().
    const uint16_t objectId = mObjectId;
    const uint16_t treeId = static_cast<uint16_t>(iface->GetEntryTreeId(1));
    auto *const owner = reinterpret_cast<ifaces::TreeOwner *>(iface->GetTreeOwner());
    cTSTreeSim::StartTree(owner, treeId, objectId);
}

void cTSObject::UpdateRoutingObstacles()
{
    auto *const iface = As<ifaces::cTSObject>(this);
    if (iface->HasPendingRouteWait()) return;
    if (mRefreshingPlacement != 0) return;
    mRefreshingPlacement = 1;
    mPlacementUpdated = 1;
    if (iface->GetLinkedObject() == nullptr) {
        iface->UnplaceFootprintRects();
        iface->PlaceFootprintRects();
    }
    auto *const context = As<ifaces::cITSGlobals>(mContext.Get());
    mPlacementDirty = 0;
    if (void *const target = context->GetRouteManager()) {
        const uint32_t id = iface->GetObjectId();
        As<ifaces::cITSRouteManager>(target)->NotifyObjectUpdated(id);
    }
    mRefreshingPlacement = 0;
}

uint8_t cTSObject::GetSpatialFootprint(uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5, uint32_t a6)
{
    HeldRef helper;
    HeldRefList list;
    As<ifaces::cIEdithObject>(static_cast<cIEdithObject *>(this))->CollectHelpers(&list);
    const int32_t count = static_cast<int32_t>(list.mLast - list.mFirst);
    if (count != 0) {
        uint32_t i = 0;
        do {
            auto *const entry = static_cast<cIGZUnknown *>(list.mFirst[i]);
            void **const out = helper.Renew();
            if (entry->QueryInterface(kSpatialDataSourceIid, out)) {
                auto *const spatial = static_cast<nTSSG::cISpatialDataSource *>(helper.Get());
                return spatial->GetFootprint(static_cast<int32_t>(a1), static_cast<int32_t>(a2), static_cast<int32_t>(a3),
                                             reinterpret_cast<FootprintCache *>(a4), a5 != 0, a6 != 0)
                           ? 1
                           : 0;
            }
            ++i;
        } while (i < static_cast<uint32_t>(count));
    }
    return 0;
}

void cTSObject::DecayNeedStep()
{
    auto *const iface = As<ifaces::cTSObject>(this);
    iface->PrepareNeedStep();
    HeldRef limits; // the definition whose limits apply, held until the end
    if (iface->ForwardsPrimitives() != 0) {
        HeldRef asked;
        iface->QueryInterface(kMultiTileTrackerIid, asked.Renew());
        auto *const tracker = static_cast<ifaces::ObjectTracker *>(asked.Get());
        if (!tracker) return;
        // The tracker answers with itself (GetHost) when it is the one wanted.
        if (static_cast<void *>(tracker->GetHost()) != static_cast<void *>(tracker)) return;
        auto *const context = As<ifaces::cITSGlobals>(mContext.Get());
        ifaces::GscObjectDefTable *const defTable = context->GetObjectDefTable();
        auto *const master = static_cast<cITSObjectSelector *>(
            defTable->FindMaster(reinterpret_cast<ifaces::cITSObjectSelector *>(mSelector)));
        if (!master) return;
        ifaces::cITSObjectDefinition *const wanted = master->GetDefinition();
        if (wanted) {
            wanted->AddRef();
            limits.Adopt(wanted);
        }
    } else if (ifaces::cITSObjectDefinition *const definition = mDefinition) {
        definition->AddRef();
        limits.Adopt(definition);
    }

    cITSGlobals *const service = TSGlobals();
    auto *const timer = As<ifaces::cITSGameStateController>(service->GetGameStateController());
    if (auto *const object = static_cast<ifaces::cITSObjectDefinition *>(limits.Get())) {
        if (static_cast<uint32_t>(object->GetField(0x25)) == 0 && timer && timer->IsNeedDecayPaused() == 0) {
            const uint16_t current = mData[0x29];
            const uint32_t which = static_cast<uint32_t>(object->GetField(0x23)) != 0 ? 0x23 : 0x24;
            const uint16_t step = static_cast<uint16_t>(object->GetWordField(which));
            uint16_t result = static_cast<uint16_t>(current - step);
            const int32_t floor = static_cast<int32_t>(static_cast<uint32_t>(object->GetField(0x26)));
            if (static_cast<int32_t>(static_cast<int16_t>(result)) < floor)
                result = static_cast<uint16_t>(object->GetWordField(0x26));
            mData[0x29] = result;
        }
    }
    mData[0x53] = static_cast<uint16_t>(mData[0x53] - 1);
}

uint8_t cTSObject::CollectSubtreeObjectIds(std::vector<uint16_t> *ids, uint32_t skipOwnTree, const char *name, uint32_t d, uint32_t e, uint32_t skipChildren)
{
    auto *const iface = As<ifaces::cTSObject>(this);
    if (iface->ObjectKind() == 2) return 0;
    if (static_cast<uint8_t>(skipOwnTree) == 0) {
        if (name) {
            auto *const owner = As<ifaces::cTSBehavior>(iface->GetTreeOwner());
            uint32_t tree;
            {
                // The original builds the string, asks, then destroys it (also when the call throws).
                HeldString text(name);
                tree = static_cast<uint16_t>(owner->FindTree(text.Get(), 0, 0));
            }
            if (tree != 0) {
                const uint32_t id = mObjectId;
                auto *const treeOwner = reinterpret_cast<ifaces::TreeOwner *>(iface->GetTreeOwner());
                if (!As<ifaces::cTSTreeSim>(static_cast<cEdithObject *>(this))->CallTree(treeOwner, id, tree, id, 3, reinterpret_cast<uint16_t *>(d), 0, 0))
                    return 0;
            }
        }
        ids->push_back(mObjectId);
    }
    if (static_cast<uint8_t>(skipChildren) == 0) {
        const int32_t count = static_cast<int32_t>(iface->GetSlotCount());
        for (int32_t i = 0; i < count; ++i) {
            auto *const contained = As<ifaces::cITSRoutingSlot>(iface->GetSlot(i));
            if (!contained || static_cast<uint16_t>(contained->GetOccupantId()) == 0) continue;
            auto *const context = As<ifaces::cITSGlobals>(mContext.Get());
            ifaces::GscObjectTable *const objects = context->GetObjectTable();
            const int16_t objectId = static_cast<int16_t>(contained->GetOccupantId());
            auto *const target = As<ifaces::cTSObject>(objects->FindObject(objectId));
            if (!target) continue;
            const uint8_t ok = target->CollectSubtreeObjectIds(ids, 0, const_cast<char *>(name), d, e, 0);
            if (!ok && static_cast<uint8_t>(e) != 0) return 0;
        }
    }
    return 1;
}

void *cTSObject::FindGroupSibling()
{
    constexpr uint32_t kKindA = 0xb, kKindB = 0xc;
    auto *const iface = As<ifaces::cTSObject>(this);
    if (static_cast<uint32_t>(iface->ObjectKind()) != kKindB) return nullptr;
    const int32_t index = iface->GetGroupIndex();
    if (index < 0) return nullptr;
    auto *const context = As<ifaces::cITSGlobals>(mContext.Get());
    ifaces::GscObjectTable *const manager = context->GetObjectTable();
    ifaces::cITSObjectGroup *const group = manager->GetObjectGroup(static_cast<uint32_t>(index));
    if (!group || group->GetMemberCount() == 0) return nullptr;

    HeldRef found; // the last member of kind A or B; the reference is dropped again before it is returned
    if (group->GetMemberCount() > 0) {
        int32_t i = 0;
        do {
            const uint16_t memberId = static_cast<uint16_t>(group->GetMemberId(static_cast<uint32_t>(i)));
            const uint16_t ownId = iface->GetObjectId();
            if (memberId != ownId) {
                auto *const member = As<ifaces::cTSObject>(manager->FindObject(static_cast<int16_t>(memberId)));
                if (member) member->AddRef();
                HeldRef held;
                held.Adopt(member);
                if (member) {
                    const uint32_t kind = static_cast<uint32_t>(member->ObjectKind());
                    if ((kind == kKindA || kind == kKindB) && static_cast<void *>(member) != found.Get()) {
                        member->AddRef();
                        void *const old = found.Get();
                        found.Adopt(member);
                        if (old) As<cIGZUnknown>(old)->Release();
                    }
                }
            }
            ++i;
        } while (i < group->GetMemberCount());
    }
    return found.Get();
}

void cTSObject::ResetObjectData(uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    auto *const iface = As<ifaces::cTSObject>(this);
    if (static_cast<uint8_t>(b) != 0) {
        // The argument keeps the caller's upper bytes of the flag dword; only its low byte is made from `a`.
        const uint32_t flag = (b & ~0xffu) | (static_cast<uint16_t>(a) != 0 ? 1u : 0u);
        if (As<ifaces::cEdithObject>(static_cast<cEdithObject *>(this))->ShouldSkipReset(flag) != 0) return;
        if (iface->ShouldSkipReset(flag)) return;
    }
    // GetCellPosition fills these in (the pairs, the tick, an object whose id goes to word 2, a word for word 3, a flag byte nobody reads).
    int16_t pairs[4] = {};
    int32_t tick = 0;
    void *idObject = nullptr;
    uint16_t word = 0;
    uint8_t flagByte = 0;
    iface->GetCellPosition(pairs, &tick, &idObject, &word, &flagByte);

    // The object data words are cleared, then these come back from the old values.
    constexpr size_t kDataWords = 0x72;
    uint16_t old[kDataWords];
    std::memcpy(old, mData, sizeof(old));
    std::memset(mData, 0, sizeof(old));
    for (const int index : {0x1d, 0x01, 0x29, 0x2d, 0x2e, 0x2f, 0x18, 0x15, 0x43, 0x37, 0x13, 0x50, 0x51, 0x4f, 0x6a, 0x69, 0x6b})
        mData[index] = old[index];
    mData[0x0b] = mObjectId;
    mData[0x4b] = 0xff;
    mData[0x39] = 0xff;
    mData[0x47] = 0;
    mData[0x48] = 0xff;
    mData[0x49] = 0xff;
    mData[0x4a] = 0xff;
    // The definition (+0x238) is not checked for null anywhere in this function.
    mData[0x3a] = static_cast<uint16_t>(mDefinition->GetWordField(0x31));

    if (static_cast<uint8_t>(c) != 0) {
        // Both tables are lists of words whose length (a signed word) is read again after every store.
        if (0 < mOwnerTable1Count) {
            int32_t i = 0;
            do {
                mOwnerTable1[i] = 0;
                ++i;
            } while (i < mOwnerTable1Count);
        }
        if (0 < mOwnerTable2Count) {
            int32_t i = 0;
            do {
                mOwnerTable2[i] = 0;
                ++i;
            } while (i < mOwnerTable2Count);
        }
    }
    std::memset(mTemps, 0, sizeof(mTemps));
    std::memset(mInventoryEntry, 0, sizeof(mInventoryEntry));

    HeldVirtualBase service;
    iface->FindModelInterface(kSceneObjectClassId, nTSSG::cIObject::kIid, service.Out());
    if (service.Get()) {
        void *stream;
        {
            HeldVirtualBase created;
            static_cast<nTSSG::cIObject *>(service.Get())
                ->FindExtension(nGZSceneGraph::cITSEffectsExtension::kIid, created.Out(), nullptr);
            stream = created.Get();
            created.Release(); // its base is released here, outside the frame's cleanup range
        }
        if (stream) static_cast<nGZSceneGraph::cITSEffectsExtension *>(stream)->RemoveByKind(0);
        iface->ClearEffectQueue();
    }

    // StartTree's third argument is the id word, read before GetEntryTreeId (which takes the 1) runs.
    const uint32_t id = mObjectId;
    const uint32_t tree = iface->GetEntryTreeId(1) & 0xffff;
    auto *const owner = reinterpret_cast<ifaces::TreeOwner *>(iface->GetTreeOwner());
    cTSTreeSim::StartTree(owner, tree, id);
    iface->SetFixedPosition(pairs, static_cast<uint32_t>(tick), 0);
    mData[2] = idObject ? As<ifaces::cTSObject>(idObject)->GetObjectId() : 0;
    mData[3] = word;
    mData[0x17] = 2;
    // The definition pointer is read again before every call.
    if (static_cast<uint32_t>(mDefinition->GetField(0xc)) != 0) {
        mData[4] = static_cast<uint16_t>(mDefinition->GetField(6));
        mData[5] = static_cast<uint16_t>(mDefinition->GetField(3));
        mData[0xd] = static_cast<uint16_t>(mDefinition->GetField(5));
        mData[0x2a] = static_cast<uint16_t>(mDefinition->GetField(4));
    }
    mData[0x4e] = static_cast<uint16_t>(static_cast<uint32_t>(mDefinition->GetField(0xd)));
    mData[7] = static_cast<uint16_t>(iface->GetDefaultRoomWeight());
    iface->PrepareNeedStep();
    auto *const context = As<ifaces::cITSGlobals>(mContext.Get());
    ifaces::GscObjectTable *const manager = context->GetObjectTable();
    manager->NotifyObjectReset(static_cast<int16_t>(mObjectId), -1);
    auto *const edith = As<ifaces::cIEdithObject>(static_cast<cIEdithObject *>(this));
    if (iface->ForwardsPrimitives() == 0) {
        uint16_t args[8] = {static_cast<uint8_t>(d)};
        iface->NotifyObjectEvent(0, 0, args, 0, 0);
        bool either = static_cast<uint32_t>(mDefinition->GetField(0x6a)) != 0;
        if (!either) either = static_cast<uint32_t>(mDefinition->GetField(0x6b)) != 0;
        if (either) {
            mData[0x2a] = static_cast<uint16_t>(mDefinition->GetField(0x6a));
            mData[0x52] = static_cast<uint16_t>(mDefinition->GetField(0x6b));
        }
        edith->OnResetMain();
        if (static_cast<uint16_t>(a) != 0) iface->RunToCompletion(0, 1, 1);
        iface->FinishReset();
    }
    edith->OnResetComplete();
}

void cTSObject::AdvancePhase(int32_t phase, const void *eventArgs)
{
    constexpr uint32_t kTextTable = 0x85;

    auto *const iface = As<ifaces::cTSObject>(this);
    iface->BeginPlacementChange();
    As<ifaces::cEdithObject>(static_cast<cEdithObject *>(this))->OnPhaseAdvance(static_cast<uint32_t>(phase));
    iface->OnPhaseAdvance(static_cast<uint32_t>(phase));
    {
        const uint32_t level = mLevel;
        void *const pairs = iface->GetFixedPosition();
        iface->SetFixedPosition(pairs, level, 1);
    }

    // The phase picks what is done: below 0x20 the flags change first and both the limits and the service steps run, 0x20 the
    // same without the flags, 0x21 and 0x22 only the service step, above that neither.
    bool limitsStep = false, serviceStep = false;
    if (phase < 0x20) {
        uint16_t flags = mData[0x2a];
        if (flags & 1) flags &= 0xfffd;
        else if (flags & 2) flags &= 0xfffe;
        else flags |= 3;
        mData[0x2a] = flags;
        if (static_cast<int8_t>(flags) < 0) mData[0x2a] = flags & 0xff7e;
        mData[0x2b] |= 0xa;
        limitsStep = serviceStep = true;
    } else if (phase < 0x21) {
        limitsStep = serviceStep = true;
    } else if (phase < 0x23) {
        serviceStep = true;
    }

    if (limitsStep) {
        // With forwarded primitives the limits only apply when the interface this object leads to is this object itself.
        bool applies = true;
        if (iface->ForwardsPrimitives() != 0) {
            HeldRef asked;
            iface->QueryInterface(kMultiTileTrackerIid, asked.Renew());
            // No null checks on the interface or on what it leads to.
            auto *const tracker = static_cast<ifaces::ObjectTracker *>(asked.Get());
            ifaces::ObjectTrackerHost *const host = tracker->GetHost();
            applies = static_cast<void *>(host->GetMainObject()) == static_cast<void *>(this);
        }
        if (applies) {
            auto *const info = reinterpret_cast<cITSObjectSelector *>(iface->GetObjectInfo());
            cITSObjectSelector *const master = info->GetMaster();
            ifaces::cITSObjectDefinition *const limits = master->GetDefinition();
            const uint16_t low = static_cast<uint16_t>(limits->GetWordField(0x12));
            const uint16_t high = static_cast<uint16_t>(limits->GetWordField(0x26));
            if (static_cast<int16_t>(mData[0x29]) < static_cast<int16_t>(high)) mData[0x29] = low;
        }
    }
    if (serviceStep) {
        cIGZCOM *const framework = GZCOM();
        HeldRef out;
        framework->GetClassObject(kObjectSlotClassId, kObjectSlotIid, out.Renew());
        // No null check on the service.
        auto *const service = static_cast<ifaces::cITSObjectSlot *>(out.Get());
        mData[0x04] = static_cast<uint16_t>(service->GetMaskForKind(1));
    }

    // The object remembered by number (+0x2a4) is forgotten unless it is still a valid target.
    if (const uint16_t number = mCompanionObjectId) {
        ifaces::cTSObject *target = nullptr;
        if (void *const entry = mObjectRegistry->Find(static_cast<int16_t>(number))) {
            target = As<ifaces::cTSObject>(entry)->GetResolvedObject();
            if (target) target->AddRef();
        }
        HeldRef held;
        held.Adopt(target);
        bool keep = false;
        if (target && target->TestFlags(0x10000) == 0 && target->TestFlags(0x20000) == 0 &&
            target->GetObjectInfo() != nullptr) {
            auto *const second = reinterpret_cast<cITSObjectSelector *>(target->GetObjectInfo());
            keep = static_cast<uint32_t>(second->GetGUID()) == 0xec987278;
        }
        if (!keep) mCompanionObjectId = 0;
    }

    const uint32_t noArguments[2] = {0, 0};
    iface->NotifyObjectEvent(2, 0, const_cast<void *>(eventArgs ? eventArgs : static_cast<const void *>(noArguments)), 0, 0);
    bool run = false;
    if (mSelector->IsSaveMismatch()) {
        run = As<ifaces::SimServiceC>(mServiceC.Get())->ShouldResetOnMismatch() != 0;
    }
    const uint8_t bit = static_cast<uint8_t>((mInitFlags >> 2) & 1);
    if (run || bit != 0) {
        iface->TryStartQueuedAction(0, 0);
        // The original passes the dword of its first parameter's stack slot with the low byte replaced by the bit; the callee
        // (ResetObjectData) looks at the low byte only.
        iface->ResetObjectData(0, 1, bit, 0);
        iface->NotifyObjectEvent(0x2b, 0, 0, 0, 0);
        ReloadReferences(true);
        if (iface->IsAvailable() != 0) iface->SetAvailablePlacement(1);
    }

    if (mInitFlags & 4) {
        // A text of the object's group is offered to the scene object (LoadModel) that may answer with an owner.
        auto *const owner = As<ifaces::cTSBehavior>(iface->GetTreeOwner());
        auto *const info = reinterpret_cast<cITSObjectSelector *>(iface->GetObjectInfo());
        const uint32_t group = owner->GetPrivateGroup();
        const uint16_t entry = static_cast<uint16_t>(info->GetDefinitionFieldCC() + 1);
        HeldTSString text(kTextTable, entry, group);
        if (text.Get()->mString.Strlen() != 0) {
            HeldVirtualBase found;
            if (iface->FindModelInterface(kSceneObjectClassId, nTSSG::cIObject::kIid, found.Out()) != 0) {
                auto *const sceneObj = static_cast<nTSSG::cIObject *>(found.Get());
                const char *const chars = text.Get()->mString.ToChar();
                if (sceneObj->LoadModel(chars, 1) != 0) {
                    ifaces::cTSObject *const owner = sceneObj->GetOwner();
                    if (owner->GetLinkedObject() == nullptr) iface->MarkPlacementDirty();
                }
            }
        }
    }

    if (iface->GetMaterialOverrideCount() != 0) {
        uint32_t i = 0;
        do {
            void *const entry = iface->GetMaterialOverrideAt(i);
            iface->ApplyMaterialOverride(entry);
            ++i;
        } while (i < iface->GetMaterialOverrideCount());
    }
    iface->FinishReset();
    iface->EndPlacementChange();
    iface->SetPhaseState(0);
}

uint8_t cTSObject::AnySegmentMatches(const uint32_t *wanted, bool useSecondary)
{
    auto *const iface = As<ifaces::cTSObject>(this);
    iface->GetPlacementFlags();
    const int32_t count = useSecondary ? iface->CountPlacementSegmentsB() : iface->CountPlacementCorners();
    for (int32_t i = 0; i < count; ++i) {
        uint32_t record[6];
        if (useSecondary)
            iface->GetPlacementSegmentB(record, i);
        else
            iface->GetPlacementSegmentA(record, i);
        if (SameSegment(record, wanted)) return 1;
    }
    return 0;
}

uint8_t cTSObject::MatchesPlacementSegmentA(const uint32_t *segment)
{
    return AnySegmentMatches(segment, false);
}

uint8_t cTSObject::MatchesPlacementSegmentB(const uint32_t *segment)
{
    return AnySegmentMatches(segment, true);
}

nTSSG::cISpatialDataSource::cPosition cTSObject::QueryNodePosition(uint32_t a2, float a3)
{
    HeldRef helper;
    HeldRefList list;
    As<ifaces::cIEdithObject>(static_cast<cIEdithObject *>(this))->CollectHelpers(&list);
    const int32_t count = static_cast<int32_t>(list.mLast - list.mFirst);
    if (count != 0) {
        uint32_t i = 0;
        do {
            auto *const entry = static_cast<cIGZUnknown *>(list.mFirst[i]);
            void **const slot = helper.Renew();
            if (entry->QueryInterface(kSpatialDataSourceIid, slot)) {
                auto *const spatial = static_cast<nTSSG::cISpatialDataSource *>(helper.Get());
                return spatial->GetNodePosition(reinterpret_cast<const char *>(a2), a3);
            }
            ++i;
        } while (i < static_cast<uint32_t>(count));
    }
    // No helper: the default 12 bytes of the game's globals.
    nTSSG::cISpatialDataSource::cPosition out;
    std::memcpy(&out, DefaultNodePositionLow(), 8);
    std::memcpy(reinterpret_cast<uint8_t *>(&out) + 8, DefaultNodePositionHigh(), 4);
    return out;
}
