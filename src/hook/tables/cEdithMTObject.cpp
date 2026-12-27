#include "hook/hooks.h"
#include "ts/cEdithMTObject.h"

#include <new>

namespace {

// The slots are virtual in our class: the qualified calls keep the hooks off the game object's vtable.
struct cEdithMTObjectSlotAdapters {
    using Self = cEdithMTObject;
    static bool __fastcall Write(Self *self, void *, ifaces::cIGZOStream *stream)
    {
        [[msvc::forceinline_calls]] return self->Self::Write(stream);
    }
    static bool __fastcall Read(Self *self, void *, ifaces::cIGZIStream *stream)
    {
        [[msvc::forceinline_calls]] return self->Self::Read(stream);
    }
    static uint32_t __fastcall GetGZCLSID(Self *self, void *)
    {
        [[msvc::forceinline_calls]] return self->Self::GetGZCLSID();
    }
    static uint8_t __fastcall QueryModelInterface(Self *self, void *, uint32_t classId, uint32_t iid, void **out)
    {
        [[msvc::forceinline_calls]] return self->Self::QueryModelInterface(classId, iid, out);
    }
    static int32_t __fastcall GetDefinitionField12(Self *self, void *)
    {
        [[msvc::forceinline_calls]] return self->Self::GetDefinitionField12();
    }
    static float *__fastcall GetLeadTileOffset(Self *self, void *, float *out)
    {
        [[msvc::forceinline_calls]] return self->Self::GetLeadTileOffset(out);
    }
    static const cITSObject *__fastcall GetObjectKeyConst(Self *self, void *)
    {
        [[msvc::forceinline_calls]] return self->Self::GetObjectKeyConst();
    }
    static cITSObject *__fastcall GetObjectKey(Self *self, void *)
    {
        [[msvc::forceinline_calls]] return self->Self::GetObjectKey();
    }
    static uint32_t __fastcall UnidentifiedSlot105(Self *self, void *)
    {
        [[msvc::forceinline_calls]] return self->Self::UnidentifiedSlot105();
    }
    static int32_t __fastcall GetScaledAttribute29Or69(Self *self, void *)
    {
        [[msvc::forceinline_calls]] return self->Self::GetScaledAttribute29Or69();
    }
    static uint32_t __fastcall HasActiveAnimationState(Self *self, void *)
    {
        [[msvc::forceinline_calls]] return self->Self::HasActiveAnimationState();
    }
    static uint32_t __fastcall IsSlotBlocked1B(Self *self, void *)
    {
        [[msvc::forceinline_calls]] return self->Self::IsSlotBlocked1B();
    }
    static uint32_t __fastcall IsMultiSlotSeat(Self *self, void *)
    {
        [[msvc::forceinline_calls]] return self->Self::IsMultiSlotSeat();
    }
    static uint32_t __fastcall HasPlacementQuadFlags(Self *self, void *)
    {
        [[msvc::forceinline_calls]] return self->Self::HasPlacementQuadFlags();
    }
    static void __fastcall SetFacing(Self *self, void *, int32_t *facing, uint32_t flag)
    {
        [[msvc::forceinline_calls]] self->Self::SetFacing(facing, flag);
    }
    static void __fastcall SetPosition(Self *self, void *, nTSWorld::WorldPoint *position, float height, uint32_t flags)
    {
        [[msvc::forceinline_calls]] self->Self::SetPosition(position, height, flags);
    }
    static void __fastcall PutInContainerSlot(Self *self, void *, ifaces::cTSObject *container, int32_t slot, uint32_t flag)
    {
        [[msvc::forceinline_calls]] self->Self::PutInContainerSlot(container, slot, flag);
    }
    static void __fastcall RemoveFromContainerSlot(Self *self, void *, bool unplace, bool partOnly)
    {
        [[msvc::forceinline_calls]] self->Self::RemoveFromContainerSlot(unplace, partOnly);
    }
    static bool __fastcall SharesGroupWith(Self *self, void *, cITSObject *other)
    {
        [[msvc::forceinline_calls]] return self->Self::SharesGroupWith(other);
    }
    static void __fastcall SetFacingAndNotify(Self *self, void *, uint32_t facing)
    {
        [[msvc::forceinline_calls]] self->Self::SetFacingAndNotify(facing);
    }
    static void __fastcall NoteWorldPosition(Self *self, void *, uint32_t position, float value)
    {
        [[msvc::forceinline_calls]] self->Self::NoteWorldPosition(position, value);
    }
    static void __fastcall NotifyEvent12(Self *self, void *)
    {
        [[msvc::forceinline_calls]] self->Self::NotifyEvent12();
    }
    static void __fastcall NotifyEvent50(Self *self, void *)
    {
        [[msvc::forceinline_calls]] self->Self::NotifyEvent50();
    }
    static uint8_t __fastcall GetSpatialFootprint(Self *self, void *, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5, uint32_t a6)
    {
        [[msvc::forceinline_calls]] return self->Self::GetSpatialFootprint(a1, a2, a3, a4, a5, a6);
    }
    static uint32_t __fastcall GetTileFootprintRects(Self *self, void *, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5)
    {
        [[msvc::forceinline_calls]] return self->Self::GetTileFootprintRects(a1, a2, a3, a4, a5);
    }
    static void __fastcall InitializeObject(Self *self, void *, uint32_t argument)
    {
        [[msvc::forceinline_calls]] self->Self::InitializeObject(argument);
    }
    static void __fastcall ResetObjectData(Self *self, void *, uint32_t a, uint32_t b, uint32_t c, uint32_t d)
    {
        [[msvc::forceinline_calls]] self->Self::ResetObjectData(a, b, c, d);
    }
    static void __fastcall AdvancePhase(Self *self, void *, int32_t phase, const void *eventArgs)
    {
        [[msvc::forceinline_calls]] self->Self::AdvancePhase(phase, eventArgs);
    }
    static void __fastcall RestartMainTree(Self *self, void *)
    {
        [[msvc::forceinline_calls]] self->Self::RestartMainTree();
    }
    static void __fastcall NotifyEvent49AndRemoveCompanion(Self *self, void *)
    {
        [[msvc::forceinline_calls]] self->Self::NotifyEvent49AndRemoveCompanion();
    }
    static void __fastcall SetUnidentified2E8(Self *self, void *, uint32_t a)
    {
        [[msvc::forceinline_calls]] self->Self::SetUnidentified2E8(a);
    }
    static uint32_t __fastcall GetUnidentified2E8(Self *self, void *)
    {
        [[msvc::forceinline_calls]] return self->Self::GetUnidentified2E8();
    }
    static void __fastcall BeginPlacementChange(Self *self, void *)
    {
        [[msvc::forceinline_calls]] self->Self::BeginPlacementChange();
    }
    static void __fastcall EndPlacementChange(Self *self, void *)
    {
        [[msvc::forceinline_calls]] self->Self::EndPlacementChange();
    }
    static uint32_t __fastcall HasPendingRouteWait(Self *self, void *)
    {
        [[msvc::forceinline_calls]] return self->Self::HasPendingRouteWait();
    }
    static void __fastcall MarkPlacementDirty(Self *self, void *)
    {
        [[msvc::forceinline_calls]] self->Self::MarkPlacementDirty();
    }
    static void __fastcall SetBaseFootprintBuilt(Self *self, void *, uint32_t built)
    {
        [[msvc::forceinline_calls]] self->Self::SetBaseFootprintBuilt(built);
    }
    static void __fastcall UpdateRoutingObstacles(Self *self, void *)
    {
        [[msvc::forceinline_calls]] self->Self::UpdateRoutingObstacles();
    }
    static void __fastcall SetGraphicState(Self *self, void *, uint32_t state)
    {
        [[msvc::forceinline_calls]] self->Self::SetGraphicState(state);
    }
    static bool __fastcall IsRoutingContainer(Self *self, void *)
    {
        [[msvc::forceinline_calls]] return self->Self::IsRoutingContainer();
    }
    static bool __fastcall IsClosestTileForRoutingSlot(Self *self, void *, int32_t slotIndex)
    {
        [[msvc::forceinline_calls]] return self->Self::IsClosestTileForRoutingSlot(slotIndex);
    }
    static int32_t __fastcall GetPortalIndex(Self *self, void *, uint32_t objectId, uint32_t portal)
    {
        [[msvc::forceinline_calls]] return self->Self::GetPortalIndex(objectId, portal);
    }
    static bool __fastcall RefreshRoutingOwnerPair(Self *self, void *, uint16_t *first, uint16_t *second)
    {
        [[msvc::forceinline_calls]] return self->Self::RefreshRoutingOwnerPair(first, second);
    }
    static void __fastcall SendObjectEvent(Self *self, void *, uint32_t event, bool runOwnTree, bool propagate, uint32_t argument)
    {
        [[msvc::forceinline_calls]] self->Self::SendObjectEvent(event, runOwnTree, propagate, argument);
    }
    static uint8_t __fastcall CollectSubtreeObjectIds(Self *self, void *, std::vector<uint16_t> *ids, uint32_t skipOwnTree, const char *name, uint32_t d, uint32_t e, uint32_t skipChildren)
    {
        [[msvc::forceinline_calls]] return self->Self::CollectSubtreeObjectIds(ids, skipOwnTree, name, d, e, skipChildren);
    }
    static void __fastcall AddModelSkinTextureKeys(Self *self, void *, void *sink)
    {
        [[msvc::forceinline_calls]] self->Self::AddModelSkinTextureKeys(sink);
    }
    static bool __fastcall WriteWithModel(Self *self, void *, cIGZOStream *stream, bool includeModel)
    {
        [[msvc::forceinline_calls]] return self->Self::WriteWithModel(stream, includeModel);
    }
    static bool __fastcall ReadWithModel(Self *self, void *, cIGZIStream *stream, std::map<int16_t, int16_t> *idMap, bool includeModel, int32_t version)
    {
        [[msvc::forceinline_calls]] return self->Self::ReadWithModel(stream, idMap, includeModel, version);
    }
    static bool __fastcall RemapObjectIds(Self *self, void *, std::map<int16_t, int16_t> *idMap, int16_t offset, bool runTree)
    {
        [[msvc::forceinline_calls]] return self->Self::RemapObjectIds(idMap, offset, runTree);
    }
    static bool __fastcall QueryEdithInterface(Self *self, void *, uint32_t iid, void **out)
    {
        [[msvc::forceinline_calls]] return self->Self::QueryEdithInterface(iid, out);
    }
    static uint32_t __fastcall QueryNodePositionInto(Self *self, void *, uint32_t out, uint32_t a2, float a3)
    {
        [[msvc::forceinline_calls]] return self->Self::QueryNodePositionInto(out, a2, a3);
    }
    static uint32_t __fastcall QueryNodeFacingNotch(Self *self, void *, uint32_t a)
    {
        [[msvc::forceinline_calls]] return self->Self::QueryNodeFacingNotch(a);
    }
    static uint32_t __fastcall HasPlacementWallFlags(Self *self, void *)
    {
        [[msvc::forceinline_calls]] return self->Self::HasPlacementWallFlags();
    }
    static void __fastcall PlaceFootprintRects(Self *self, void *)
    {
        [[msvc::forceinline_calls]] self->Self::PlaceFootprintRects();
    }
    static uint32_t __fastcall HasCleanupTree(Self *self, void *)
    {
        [[msvc::forceinline_calls]] return self->Self::HasCleanupTree();
    }
    static void __fastcall CollectNamedLinks(Self *self, void *, cTSObject *target)
    {
        [[msvc::forceinline_calls]] self->Self::CollectNamedLinks(target);
    }
    static uint32_t __fastcall GetDefaultRoomWeight(Self *self, void *)
    {
        [[msvc::forceinline_calls]] return self->Self::GetDefaultRoomWeight();
    }
    static void __fastcall AddRouteObstacles(Self *self, void *)
    {
        [[msvc::forceinline_calls]] self->Self::AddRouteObstacles();
    }
    static bool __fastcall UnidentifiedSlot357(Self *self, void *)
    {
        [[msvc::forceinline_calls]] return self->Self::UnidentifiedSlot357();
    }
    static void *__fastcall FindGroupSibling(Self *self, void *)
    {
        [[msvc::forceinline_calls]] return self->Self::FindGroupSibling();
    }
    static void __fastcall SetLeadHost(Self *self, void *, cIEdithMTObject *lead)
    {
        [[msvc::forceinline_calls]] self->Self::SetLeadHost(lead);
    }
    static void __fastcall SetNextHost(Self *self, void *, cIEdithMTObject *next)
    {
        [[msvc::forceinline_calls]] self->Self::SetNextHost(next);
    }
    static void __fastcall SetLowStateFlagsOnParts(Self *self, void *, uint32_t flags)
    {
        [[msvc::forceinline_calls]] self->Self::SetLowStateFlagsOnParts(flags);
    }
    static int32_t *__fastcall GetCentreFixedPosition(Self *self, void *, int32_t *out)
    {
        [[msvc::forceinline_calls]] return self->Self::GetCentreFixedPosition(out);
    }
    static cEdithMTObject *__fastcall Construct(Self *self, void *, cITSObjectSelector *selector, ObjectRegistry *registry,
                                               cIEdithMTObject *lead)
    {
        return ::new (self) Self(selector, registry, lead);
    }
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags)
    {
        [[msvc::forceinline_calls]] self->Self::~cEdithMTObject();
        if (flags & 1) ::operator delete(self, sizeof(Self));
        return self;
    }
};

// Face slots take the face (+0x2f0).
struct cEdithMTObjectFaceAdapters {
    using Self = cEdithMTObject;
    static void __fastcall GetTilePosition(cIEdithMTObject *face, void *, int32_t *y, int32_t *x, int32_t *level)
    {
        [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::GetTilePosition(y, x, level);
    }
    static void __fastcall GetAltTilePosition(cIEdithMTObject *face, void *, int32_t *y, int32_t *x, int32_t *level)
    {
        [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::GetAltTilePosition(y, x, level);
    }
    static void __fastcall SetAttributeOnParts(cIEdithMTObject *face, void *, uint32_t index, uint32_t value)
    {
        [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::SetAttributeOnParts(index, value);
    }
    static void __fastcall UpdateAltTilePositions(cIEdithMTObject *face, void *)
    {
        [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::UpdateAltTilePositions();
    }
    static bool __fastcall HasAdjacencyTree(cIEdithMTObject *face, void *)
    {
        [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::HasAdjacencyTree();
    }
    static void __fastcall AttachToNeighbours(cIEdithMTObject *face, void *)
    {
        [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::AttachToNeighbours();
    }
    static void __fastcall LeaveGroupAndRefreshAdjacency(cIEdithMTObject *face, void *)
    {
        [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::LeaveGroupAndRefreshAdjacency();
    }
    static void __fastcall JoinGroup(cIEdithMTObject *face, void *, cIEdithMTObject *lead, bool append)
    {
        [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::JoinGroup(lead, append);
    }
    static void __fastcall SetTilePosition(cIEdithMTObject *face, void *, int32_t y, int32_t x, int32_t level)
    {
        [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::SetTilePosition(y, x, level);
    }
    static void __fastcall SetAltTilePosition(cIEdithMTObject *face, void *, int32_t y, int32_t x, int32_t level)
    {
        [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::SetAltTilePosition(y, x, level);
    }
};

// The face's thunks (sub ecx, 0x2f0; jmp) into the cIGZSerializable slots.
struct cEdithMTObjectFaceThunkAdapters {
    using Self = cEdithMTObject;
    static bool __fastcall Write(cIEdithMTObject *face, void *, ifaces::cIGZOStream *stream)
    {
        [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::Write(stream);
    }
    static bool __fastcall Read(cIEdithMTObject *face, void *, ifaces::cIGZIStream *stream)
    {
        [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::Read(stream);
    }
    static uint32_t __fastcall GetGZCLSID(cIEdithMTObject *face, void *)
    {
        [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetGZCLSID();
    }
};

const HookSpec kHooks[] = {
    {"cEdithMTObject_Write", 0x5498d0, 32, 0xa13acef8, reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::Write)},
    {"cEdithMTObject_Read", 0x5488b0, 32, 0xbb24a418, reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::Read)},
    {"cEdithMTObject_GetGZCLSID", 0x547490, 6, 0xd1da3d13,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::GetGZCLSID)},
    {"cEdithMTObject_vf12", 0x546f10, 32, 0xaf62582d,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::QueryModelInterface)},
    {"cEdithMTObject_vf51", 0x547650, 32, 0x2a8333de,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::GetDefinitionField12)},
    {"cEdithMTObject_vf85", 0x547540, 32, 0x5aa497fd,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::GetLeadTileOffset)},
    {"cEdithMTObject_vf95", 0x5474b0, 32, 0x119f5845,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::GetObjectKeyConst)},
    {"cEdithMTObject_vf96", 0x549490, 32, 0xda9f728b,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::GetObjectKey)},
    {"cEdithMTObject_vf105", 0x547d10, 32, 0x8daea472,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::UnidentifiedSlot105)},
    {"cEdithMTObject_vf110", 0x547400, 32, 0xb57f1164,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::GetScaledAttribute29Or69)},
    {"cEdithMTObject_vf121", 0x5478a0, 32, 0x59ba294a,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::HasActiveAnimationState)},
    {"cEdithMTObject_vf124", 0x547860, 32, 0x59ba294a,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::IsSlotBlocked1B)},
    {"cEdithMTObject_vf125", 0x5476c0, 32, 0x59ba294a,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::IsMultiSlotSeat)},
    {"cEdithMTObject_vf127", 0x549410, 32, 0x3477460b,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::HasPlacementQuadFlags)},
    {"cEdithMTObject_vf170", 0x547ed0, 32, 0xdda09db6,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::SetFacing)},
    {"cEdithMTObject_vf171", 0x549250, 32, 0xec26e943,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::SetPosition)},
    {"cEdithMTObject_vf174", 0x5484b0, 32, 0x4e445927,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::PutInContainerSlot)},
    {"cEdithMTObject_vf175", 0x548c40, 32, 0xc561a124,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::RemoveFromContainerSlot)},
    {"cEdithMTObject_vf176", 0x5478e0, 32, 0xcc4732e3,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::SharesGroupWith)},
    {"cEdithMTObject_vf177", 0x549810, 32, 0x48eff68a,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::SetFacingAndNotify)},
    {"cEdithMTObject_vf178", 0x549860, 32, 0xe3175c74,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::NoteWorldPosition)},
    {"cEdithMTObject_vf180", 0x547e70, 32, 0x1e4c41fe,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::NotifyEvent12)},
    {"cEdithMTObject_vf181", 0x547e30, 32, 0xea919a2f,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::NotifyEvent50)},
    {"cEdithMTObject_vf182", 0x546f80, 32, 0x4ce3037f,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::GetSpatialFootprint)},
    {"cEdithMTObject_vf183", 0x546ff0, 32, 0x4ce3037f,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::GetTileFootprintRects)},
    {"cEdithMTObject_vf198", 0x547d40, 32, 0xf4b739d5,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::InitializeObject)},
    {"cEdithMTObject_vf752_8", 0x547610, 30, 0xa091164a,
     reinterpret_cast<void *>(&cEdithMTObjectFaceAdapters::GetTilePosition)}, // eax-ignored: out parameters
    {"cEdithMTObject_vf752_9", 0x547630, 30, 0x6ce21b77,
     reinterpret_cast<void *>(&cEdithMTObjectFaceAdapters::GetAltTilePosition)}, // eax-ignored: out parameters
    {"cEdithMTObject_vf752_13", 0x5491c0, 32, 0x30006cef,
     reinterpret_cast<void *>(&cEdithMTObjectFaceAdapters::SetAttributeOnParts)},
    {"cEdithMTObject_vf752_14", 0x547050, 32, 0xed50785c,
     reinterpret_cast<void *>(&cEdithMTObjectFaceAdapters::UpdateAltTilePositions)},
    {"cEdithMTObject_vf752_15", 0x547840, 27, 0x0c9f3557,
     reinterpret_cast<void *>(&cEdithMTObjectFaceAdapters::HasAdjacencyTree)},
    {"cEdithMTObject_vf752_16", 0x547a70, 32, 0x3e4d9157,
     reinterpret_cast<void *>(&cEdithMTObjectFaceAdapters::AttachToNeighbours)},
    {"cEdithMTObject_vf752_17", 0x548a10, 32, 0xd258e78f,
     reinterpret_cast<void *>(&cEdithMTObjectFaceAdapters::LeaveGroupAndRefreshAdjacency)},
    {"cEdithMTObject_vf752_18", 0x546d60, 32, 0xe44f0905,
     reinterpret_cast<void *>(&cEdithMTObjectFaceAdapters::JoinGroup)},
    {"cEdithMTObject_vf752_19", 0x549210, 24, 0xceccc06c,
     reinterpret_cast<void *>(&cEdithMTObjectFaceAdapters::SetTilePosition)},
    {"cEdithMTObject_vf752_20", 0x549230, 24, 0x9e94b643,
     reinterpret_cast<void *>(&cEdithMTObjectFaceAdapters::SetAltTilePosition)},
    {"cEdithMTObject_LeaveGroup", 0x548ad0, 32, 0x67ad041c, MemberAddress<&cEdithMTObject::LeaveGroup>()},
    {"cEdithMTObject_UpdateGroupAdjacency", 0x549580, 32, 0xf0851ddd,
     MemberAddress<&cEdithMTObject::UpdateGroupAdjacency>()},
    {"cEdithMTObject_UpdateAdjacency", 0x549620, 32, 0x1ab7312a, MemberAddress<&cEdithMTObject::UpdateAdjacency>()},
    {"cEdithMTObject_face752_vf3", 0x5499a3, 11, 0xed8d5de6,
     reinterpret_cast<void *>(&cEdithMTObjectFaceThunkAdapters::Write)},
    {"cEdithMTObject_face752_vf4", 0x5489f8, 11, 0x597591bc,
     reinterpret_cast<void *>(&cEdithMTObjectFaceThunkAdapters::Read)},
    {"cEdithMTObject_face752_vf5", 0x547496, 11, 0x69aa6b3d,
     reinterpret_cast<void *>(&cEdithMTObjectFaceThunkAdapters::GetGZCLSID)},
    {"cEdithMTObject_vf201", 0x548ce0, 32, 0x7dc57a2b,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::ResetObjectData)},
    {"cEdithMTObject_vf202", 0x5487c0, 32, 0xc28374d4,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::AdvancePhase)},
    {"cEdithMTObject_vf205", 0x548fb0, 32, 0x5efb685d,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::RestartMainTree)},
    {"cEdithMTObject_vf206", 0x547df0, 32, 0xea919a2f,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::NotifyEvent49AndRemoveCompanion)},
    {"cEdithMTObject_vf213", 0x549020, 32, 0x762be11b,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::SetUnidentified2E8)},
    {"cEdithMTObject_vf214", 0x547220, 32, 0x762c92e2,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::GetUnidentified2E8)},
    {"cEdithMTObject_vf215", 0x547190, 32, 0x361fb959,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::BeginPlacementChange)},
    {"cEdithMTObject_vf216", 0x5472c0, 32, 0x3d95876e,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::EndPlacementChange)},
    {"cEdithMTObject_vf219", 0x547700, 32, 0x99ee0daa,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::HasPendingRouteWait)},
    {"cEdithMTObject_vf221", 0x547a30, 32, 0xe9635ac8,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::MarkPlacementDirty)},
    {"cEdithMTObject_vf222", 0x549170, 32, 0xad4f8572,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::SetBaseFootprintBuilt)},
    {"cEdithMTObject_vf223", 0x5497c0, 32, 0x000017f7,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::UpdateRoutingObstacles)},
    {"cEdithMTObject_vf224", 0x549070, 32, 0x9fb92b68,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::SetGraphicState)},
    {"cEdithMTObject_vf225", 0x5479b0, 32, 0x30ba8e28,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::IsRoutingContainer)},
    {"cEdithMTObject_vf226", 0x547740, 32, 0x97f10fb0,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::IsClosestTileForRoutingSlot)},
    {"cEdithMTObject_vf228", 0x5486b0, 32, 0x30ba8e28,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::GetPortalIndex)},
    {"cEdithMTObject_vf229", 0x548720, 32, 0x30ba8e28,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::RefreshRoutingOwnerPair)},
    {"cEdithMTObject_vf244", 0x547270, 32, 0xf72b668e,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::SendObjectEvent)},
    {"cEdithMTObject_vf284", 0x548070, 32, 0x5efb685d,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::CollectSubtreeObjectIds)},
    {"cEdithMTObject_vf285", 0x547f90, 32, 0xeee67992,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::AddModelSkinTextureKeys)},
    {"cEdithMTObject_vf286", 0x548360, 32, 0x1a77d16e,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::WriteWithModel)},
    {"cEdithMTObject_vf287", 0x548120, 32, 0xba242c29,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::ReadWithModel)},
    {"cEdithMTObject_vf288", 0x548280, 32, 0x24eeafc1,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::RemapObjectIds)},
    {"cEdithMTObject_vf311", 0x546eb0, 32, 0x0eb0c435,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::QueryEdithInterface)},
    {"cEdithMTObject_vf315", 0x549500, 32, 0x9e5bce93,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::QueryNodePositionInto)},
    {"cEdithMTObject_vf316", 0x549460, 32, 0x7ee63d75,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::QueryNodeFacingNotch)},
    {"cEdithMTObject_vf328", 0x548550, 29, 0x723091b4,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::HasPlacementWallFlags)},
    {"cEdithMTObject_vf330", 0x546d10, 32, 0x6328308b,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::PlaceFootprintRects)},
    {"cEdithMTObject_vf346", 0x547680, 32, 0x59ba294a,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::HasCleanupTree)},
    {"cEdithMTObject_vf347", 0x548570, 32, 0xad4f8572,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::CollectNamedLinks)},
    {"cEdithMTObject_vf352", 0x547470, 32, 0x27b2b4a1,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::GetDefaultRoomWeight)},
    {"cEdithMTObject_vf356", 0x548500, 32, 0xba1ca6ed,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::AddRouteObstacles)},
    {"cEdithMTObject_vf357", 0x548790, 32, 0xe5dc2571,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::UnidentifiedSlot357)},
    {"cEdithMTObject_vf358", 0x5485c0, 32, 0x28db05a1,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::FindGroupSibling)},
    {"cEdithMTObject_vf359", 0x549110, 32, 0xc0e56c30,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::SetLeadHost)},
    {"cEdithMTObject_vf360", 0x549200, 13, 0xfd656d59,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::SetNextHost)},
    {"cEdithMTObject_vf361", 0x5490a0, 32, 0xffda625f,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::SetLowStateFlagsOnParts)},
    {"cEdithMTObject_vf362", 0x547370, 32, 0xae12da65,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::GetCentreFixedPosition)},
    {"cEdithMTObject_Construct", 0x546be0, 32, 0x1eb07dda,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::Construct)},
    {"cEdithMTObject_DeletingDestructor", 0x546cc0, 32, 0x0204259f,
     reinterpret_cast<void *>(&cEdithMTObjectSlotAdapters::DeletingDestructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
