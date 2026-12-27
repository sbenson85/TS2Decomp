#include "hook/hooks.h"
#include "simantics/cEdithObjectModule.h"
#include "ts/cEdithObjectRoomConnectivityGraph.h"

namespace {

// The slots are virtual in our class: the qualified calls keep the hooks off the game object's vtable.
struct cEdithObjectRoomConnectivityGraphAdapters {
    using Self = cEdithObjectRoomConnectivityGraph;
    static bool __fastcall CollectReachableRooms(Self *self, void *, ifaces::cITSPerson *person, int32_t startRoom,
                                                 ReachableRoomSet *outRooms)
    {
        [[msvc::forceinline_calls]] return self->Self::CollectReachableRooms(person, startRoom, outRooms);
    }
    static void __fastcall Clear(Self *self, void *) { [[msvc::forceinline_calls]] self->Self::Clear(); }
    static void __fastcall Rebuild(Self *self, void *) { [[msvc::forceinline_calls]] self->Self::Rebuild(); }
    // The counted face's slot 3 (0x422851) steps back from the face and jumps here.
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags)
    {
        [[msvc::forceinline_calls]] self->Self::~Self();
        if (flags & 1) ::operator delete(self, sizeof(Self));
        return self;
    }
};

// The entry point of the virtual `Method`, with its own signature, whose body is the qualified call (so never the slot the
// object holds).
template <class Method> struct SlotAdapters;
template <class R, class C, class... A> struct SlotAdapters<R (C::*)(A...)> {
    template <class Self, class Body> static R __fastcall Entry(Self *self, void *, A... args) { return Body{}(self, args...); }
    template <class Self, class Body> static void *Address(Body) { return reinterpret_cast<void *>(&Entry<Self, Body>); }
};
template <class R, class C, class... A> struct SlotAdapters<R (C::*)(A...) const> : SlotAdapters<R (C::*)(A...)> {};
#define MODULE_SLOT(Method)                                                                                            \
    SlotAdapters<decltype(&cEdithObjectModule::Method)>::Address<cEdithObjectModule>(                               \
        [](cEdithObjectModule *self, auto... args) {                                                                   \
            [[msvc::forceinline_calls]] return self->cEdithObjectModule::Method(args...);                              \
        })
// The message target face at +4 gets these: three thunks (sub ecx, 4; jmp) and DoMessage itself.
#define MODULE_FACE_SLOT(Method)                                                                                       \
    SlotAdapters<decltype(&cIGZMessageTarget2::Method)>::Address<cIGZMessageTarget2>(                               \
        [](cIGZMessageTarget2 *face, auto... args) {                                                                   \
            [[msvc::forceinline_calls]] return static_cast<cEdithObjectModule *>(face)->cEdithObjectModule::Method(    \
                args...);                                                                                              \
        })

struct cEdithObjectModuleAdapters {
    using Self = cEdithObjectModule;
    static Self *__fastcall Construct(void *storage, void *) { return ::new (storage) Self; }
    static void __fastcall Destruct(Self *self, void *) { [[msvc::forceinline_calls]] self->Self::~Self(); }
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags)
    {
        [[msvc::forceinline_calls]] self->Self::~Self();
        if (flags & 1) ::operator delete(self, sizeof(Self));
        return self;
    }
    // The body std::sort's comparison object has: called on it (unused) with the two persons on the stack.
    static bool __fastcall ComesBefore(void *, void *, cITSPerson *a, cITSPerson *b) { return Self::ComesBefore(a, b); }
};

const HookSpec kHooks[] = {
    {"cEdithObjectModule_vf42", 0x4281a0, 32, 0xe47f5ce1, MODULE_SLOT(FindObjectWithGuid)},
    {"cEdithObjectModule_vf50", 0x4252f0, 32, 0x9c4776c1, MODULE_SLOT(TryQueuedActionsWith)}, // eax-ignored: void
    {"cEdithObjectModule_vf53", 0x428330, 7, 0xe6c55d19, MODULE_SLOT(GetRoomConnectivityGraph)},
    {"cEdithObjectRoomConnectivityGraph_vf0", 0x427970, 32, 0xd35132d6,
     reinterpret_cast<void *>(&cEdithObjectRoomConnectivityGraphAdapters::CollectReachableRooms)},
    {"cEdithObjectModule_vf32", 0x427e50, 16, 0xb18f6f99, MODULE_SLOT(GetObjectGroup)},
    {"cEdithObjectRoomConnectivityGraph_vf1", 0x425340, 32, 0x3b3c23f0,
     reinterpret_cast<void *>(&cEdithObjectRoomConnectivityGraphAdapters::Clear)},
    {"cEdithObjectRoomConnectivityGraph_vf2", 0x424850, 32, 0x28d71a5b,
     reinterpret_cast<void *>(&cEdithObjectRoomConnectivityGraphAdapters::Rebuild)},
    {"cEdithObjectRoomConnectivityGraph_DeletingDestructor", 0x422890, 32, 0xbd4999b6,
     reinterpret_cast<void *>(&cEdithObjectRoomConnectivityGraphAdapters::DeletingDestructor)},
    {"cEdithObjectModule_vf0", 0x42a6e0, 32, 0x59ccbc72, MODULE_SLOT(QueryInterface)},
    {"cEdithObjectModule_vf1", 0x423130, 14, 0x252a09e0, MODULE_SLOT(AddRef)},
    {"cEdithObjectModule_vf6", 0x4292d0, 32, 0xfd116ed5, MODULE_SLOT(LoadObjects)},
    {"cEdithObjectModule_vf9", 0x428730, 22, 0xa953f171, MODULE_SLOT(Reset)},
    {"cEdithObjectModule_vf26", 0x429840, 32, 0x31ecbb65, MODULE_SLOT(NewMinute)},
    {"cEdithObjectModule_vf27", 0x428600, 32, 0x98f03499, MODULE_SLOT(NewHour)},
    {"cEdithObjectModule_vf28", 0x4267a0, 32, 0x89c184d9, MODULE_SLOT(NewDay)},
    {"cEdithObjectModule_vf30", 0x4283f0, 32, 0xf203fc93, MODULE_SLOT(FindUsableObject)},
    {"cEdithObjectModule_vf31", 0x428220, 7, 0xf859e247, MODULE_SLOT(GetObjectList)},
    {"cEdithObjectModule_vf33", 0x428230, 7, 0xa8c93e04, MODULE_SLOT(GetAllObjectsVector)},
    {"cEdithObjectModule_vf36", 0x4287a0, 32, 0x105f1cef, MODULE_SLOT(AnyoneAwake)},
    {"cEdithObjectModule_vf37", 0x42bad0, 32, 0xb91cf943, MODULE_SLOT(UnidentifiedSlot37)},
    {"cEdithObjectModule_vf39", 0x428350, 32, 0x97be07ba, MODULE_SLOT(GetSelectedPerson)},
    {"cEdithObjectModule_vf41", 0x423560, 32, 0x39cfcdb1, MODULE_SLOT(SelectNextPerson)},
    {"cEdithObjectModule_vf43", 0x4282e0, 32, 0xc89867b2, MODULE_SLOT(FindPersonByGuid)},
    {"cEdithObjectModule_vf44", 0x4281e0, 16, 0x50f819d9, MODULE_SLOT(GetObjectCount)},
    {"cEdithObjectModule_vf46", 0x428340, 7, 0xa0aaba0e, MODULE_SLOT(GetSelectablePersons)},
    {"cEdithObjectModule_vf47", 0x4284b0, 7, 0x1d1e4c93, MODULE_SLOT(GetUnidentified1A88)},
    {"cEdithObjectModule_vf49", 0x427550, 32, 0xe0af22c5, MODULE_SLOT(GetInteractionGroupCounts)},
    {"cEdithObjectModule_vf51", 0x4292a0, 32, 0x3837d8f6, MODULE_SLOT(NotifyObjectsOfEvent13)},
    {"cEdithObjectModule_vf52", 0x4280d0, 7, 0xb80e3610, MODULE_SLOT(GetRoutingSlots)},
    {"cEdithObjectModule_vf60", 0x42b500, 32, 0xdfcca62a, MODULE_SLOT(RunObjectEventTree)},
    {"cEdithObjectModule_vf61", 0x42a740, 32, 0xc2617cd4, MODULE_SLOT(ReadObjectRef)},
    {"cEdithObjectModule_vf62", 0x42d500, 32, 0xe8631657, MODULE_SLOT(WriteObjectRef)},
    {"cEdithObjectModule_vf63", 0x42a970, 32, 0x1e1aa255, MODULE_SLOT(ReadPersonRef)},
    {"cEdithObjectModule_vf64", 0x42d5b0, 32, 0x8325f535, MODULE_SLOT(WritePersonRef)},
    {"cEdithObjectModule_vf69", 0x428750, 16, 0x796b474b, MODULE_SLOT(HasUnidentified1A44Entries)},
    {"cEdithObjectModule_vf79", 0x428760, 32, 0x051a45cd, MODULE_SLOT(HasPendingUnidentifiedEntry)},
    {"cEdithObjectModule_vf95", 0x4237d0, 32, 0xa808de4d, MODULE_SLOT(CreateObjectInModules)},
    {"cEdithObjectModule_vf96", 0x423820, 32, 0xdfd2f270, MODULE_SLOT(AddTSObjectToModules)},
    {"cEdithObjectModule_vf97", 0x423850, 32, 0x2a5254b0, MODULE_SLOT(FlushModules)},
    {"cEdithObjectModule_vf98", 0x4237a0, 32, 0xefa2b9b1, MODULE_SLOT(UnidentifiedModuleSlot6)},
    {"cEdithObjectModule_vf99", 0x4239b0, 32, 0x1a221f71, MODULE_SLOT(RemoveTSObjectFromModules)},
    {"cEdithObjectModule_vf100", 0x423900, 32, 0x7c2b9613, MODULE_SLOT(UnidentifiedModuleSlot8)},
    {"cEdithObjectModule_vf101", 0x423930, 32, 0x2644f7dc, MODULE_SLOT(UnidentifiedModuleSlot9)},
    {"cEdithObjectModule_vf102", 0x423880, 32, 0x8af1b8d0, MODULE_SLOT(UnidentifiedModuleSlot10)},
    {"cEdithObjectModule_vf103", 0x423970, 32, 0xee9d7dd4, MODULE_SLOT(UnidentifiedModuleSlot11)},
    {"cEdithObjectModule_vf104", 0x4238c0, 32, 0x08ea2089, MODULE_SLOT(UnidentifiedModuleSlot12)},
    {"cEdithObjectModule_vf109", 0x427960, 6, 0x8d7c64aa, MODULE_SLOT(GetSaveChunkTag)},
    {"cEdithObjectModule_vf111", 0x42ee60, 32, 0x23f731d1, MODULE_SLOT(WriteObjectIndex)},
    {"cEdithObjectModule_vf112", 0x42ebf0, 32, 0x2acf72ed, MODULE_SLOT(SaveObjectsToFileRef)},
    {"cEdithObjectModule_vf3", 0x428650, 32, 0xdb6bd80f, MODULE_SLOT(Init)},
    {"cEdithObjectModule_vf5", 0x42b370, 32, 0x6b09784a, MODULE_SLOT(SaveLot)},
    {"cEdithObjectModule_vf8", 0x42d270, 32, 0x4bc80949, MODULE_SLOT(RefreshSingletonObjects)},
    {"cEdithObjectModule_vf12", 0x423700, 32, 0xbcdd6eca, MODULE_SLOT(QueryModule)},
    {"cEdithObjectModule_vf13", 0x4239e0, 32, 0x68ce43f2, MODULE_SLOT(RemoveModule)},
    {"cEdithObjectModule_vf19", 0x4234d0, 32, 0x53a08c6e, MODULE_SLOT(RequestObjectDelete)},
    {"cEdithObjectModule_vf21", 0x427630, 32, 0x8c292ce5, MODULE_SLOT(FlushPendingDeletes)},
    {"cEdithObjectModule_vf22", 0x4285b0, 32, 0xd1dc7861, MODULE_SLOT(HasUnidentified1A68Entries)},
    {"cEdithObjectModule_vf23", 0x422d90, 32, 0xf6b9d1fa, MODULE_SLOT(DeleteObjectsOfGuid)},
    {"cEdithObjectModule_vf25", 0x42a4d0, 32, 0xa800e57c, MODULE_SLOT(TickEnded)},
    {"cEdithObjectModule_vf38", 0x428630, 21, 0x399d724c, MODULE_SLOT(IsBuildModeOnly)},
    {"cEdithObjectModule_vf40", 0x42b700, 32, 0xed7dcbb6, MODULE_SLOT(SetSelectedPerson)},
    {"cEdithObjectModule_vf54", 0x424180, 32, 0x18293b61, MODULE_SLOT(BroadcastTreeEvent)},
    {"cEdithObjectModule_vf55", 0x424240, 32, 0x6076c8a0, MODULE_SLOT(BroadcastLotEvent)},
    {"cEdithObjectModule_vf56", 0x4243b0, 32, 0x3f65104d, MODULE_SLOT(BroadcastTokenEvent)},
    {"cEdithObjectModule_vf57", 0x4246e0, 32, 0x6076c8a0, MODULE_SLOT(BroadcastLotTokenEvent)},
    {"cEdithObjectModule_vf66", 0x427580, 32, 0xdfe4abf1, MODULE_SLOT(AccumulateUnidentifiedCounts)},
    {"cEdithObjectModule_vf67", 0x426a90, 32, 0x86dc701d, MODULE_SLOT(AddUnidentified1A44Entry)},
    {"cEdithObjectModule_vf71", 0x42b6c0, 32, 0x230e501c, MODULE_SLOT(SetObjectStateValue)},
    {"cEdithObjectModule_vf72", 0x4253b0, 32, 0x16818535, MODULE_SLOT(RestoreObjectStateValue)},
    {"cEdithObjectModule_vf73", 0x4280e0, 18, 0x7cd33380, MODULE_SLOT(GetObjectStateValue)},
    {"cEdithObjectModule_vf74", 0x42b9b0, 32, 0x33f12641, MODULE_SLOT(SetObjectStateFlags)},
    {"cEdithObjectModule_vf75", 0x4283c0, 27, 0xe1f25e79, MODULE_SLOT(TestObjectStateFlags)},
    {"cEdithObjectModule_vf76", 0x427dd0, 32, 0x823af2e6, MODULE_SLOT(FindObjectDialog)},
    {"cEdithObjectModule_vf77", 0x427480, 32, 0x723c267b, MODULE_SLOT(CreateObjectDialog)},
    {"cEdithObjectModule_vf78", 0x4273a0, 32, 0x723c267b, MODULE_SLOT(OpenObjectDialog)},
    {"cEdithObjectModule_vf80", 0x42b9a0, 13, 0x1a041104, MODULE_SLOT(SetDialogChecksEnabled)},
    {"cEdithObjectModule_vf81", 0x4283b0, 7, 0x543feb3f, MODULE_SLOT(GetDialogChecksEnabled)},
    {"cEdithObjectModule_vf83", 0x429870, 32, 0xc4a8cb6d, MODULE_SLOT(FindObjectGroupById)},
    {"cEdithObjectModule_vf86", 0x4250c0, 32, 0xaec380b2, MODULE_SLOT(CollectSubtreeObjectIds)},
    {"cEdithObjectModule_vf93", 0x42b9f0, 32, 0x67614b1b, MODULE_SLOT(ReloadRoutingSlots)},
    {"cEdithObjectModule_vf11", 0x423600, 32, 0xd418c8c9, MODULE_SLOT(AddModule)},
    {"cEdithObjectModule_vf20", 0x428c10, 32, 0x93716754, MODULE_SLOT(DeleteObjectsOutsideLot)},
    {"cEdithObjectModule_vf65", 0x425590, 32, 0xdc6880ab, MODULE_SLOT(ComputeLotObjectMetrics)},
    {"cEdithObjectModule_vf68", 0x4272b0, 32, 0x935c5e95, MODULE_SLOT(RemoveUnidentified1A44Entry)},
    {"cEdithObjectModule_vf89", 0x427e60, 32, 0xe59aefaa, MODULE_SLOT(ReadObjectRecordIds)},
    {"cEdithObjectModule_vf90", 0x42a9e0, 32, 0x10a2c96b, MODULE_SLOT(DeleteObjectRecords)},
    {"cEdithObjectModule_vf94", 0x4236f0, 11, 0x7a31b930, MODULE_SLOT(RemoveAllModules)},
    {"cEdithObjectModule_vf105", 0x427750, 32, 0x7911d218, MODULE_SLOT(FlushFlaggedDeletes)},
    {"cEdithObjectModule_vf106", 0x4284e0, 32, 0x001a6791, MODULE_SLOT(NotifyIfNoSelectablePersons)},
    {"cEdithObjectModule_vf107", 0x4298c0, 32, 0x3908ba3d, MODULE_SLOT(UpdateObjectDialogs)},
    {"cEdithObjectModule_vf113", 0x42e610, 32, 0x8b228f25, MODULE_SLOT(ReadModuleData)},
    {"cEdithObjectModule_vf114", 0x42ec30, 32, 0x38bdd5f1, MODULE_SLOT(WriteModuleData)},
    {"cEdithObjectModule_vf115", 0x42a770, 32, 0xef11798c, MODULE_SLOT(LoadObjectGroups)},
    {"cEdithObjectModule_vf116", 0x42d530, 32, 0x1de1f183, MODULE_SLOT(SaveObjectGroups)},
    {"cEdithObjectModule_vf117", 0x425560, 32, 0xbd933c01, MODULE_SLOT(ClearObjectGroups)},
    {"cEdithObjectModule_vf118", 0x425190, 32, 0x4b318212, MODULE_SLOT(NotifySlottedObjects)},
    {"cEdithObjectModule_vf4", 0x42bb40, 32, 0x93d5fe1f, MODULE_SLOT(Shutdown)},
    {"cEdithObjectModule_vf24", 0x4267d0, 32, 0x50a3c58b, MODULE_SLOT(RemoveAllObjects)},
    {"cEdithObjectModule_vf34", 0x428100, 32, 0x948d99d4, MODULE_SLOT(GetObjectsOfDefinition)},
    {"cEdithObjectModule_vf48", 0x428240, 25, 0xb051eddc, MODULE_SLOT(GetInteractionGroups)},
    {"cEdithObjectModule_vf58", 0x42c310, 32, 0x8506d124, MODULE_SLOT(RegisterMessageHandler)},
    {"cEdithObjectModule_vf59", 0x42c3e0, 32, 0x81ddc746, MODULE_SLOT(UnregisterMessageHandler)},
    {"cEdithObjectModule_vf70", 0x427e20, 32, 0xba76e897, MODULE_SLOT(CopyUnidentified1A44Entries)},
    {"cEdithObjectModule_vf82", 0x4284c0, 19, 0xd63d96fb, MODULE_SLOT(GetTileWallMask)},
    {"cEdithObjectModule_vf84", 0x4266a0, 32, 0x36ad8bc8, MODULE_SLOT(CreateObjectGroup)},
    {"cEdithObjectModule_vf85", 0x426a40, 32, 0x0fbe87af, MODULE_SLOT(RemoveObjectGroup)},
    {"cEdithObjectModule_RemoveFromInteractionGroups", 0x42b090, 32, 0x013289e3, MemberAddress<&cEdithObjectModule::RemoveFromInteractionGroups>()},
    {"cEdithObjectModule_RemoveObjectMessageHandlers", 0x42c5a0, 32, 0x9c3fb3a3, MemberAddress<&cEdithObjectModule::RemoveObjectMessageHandlers>()},
    {"cEdithObjectModule_RemoveObject", 0x42ab40, 32, 0x79dcc5a2, MemberAddress<&cEdithObjectModule::RemoveObject>()},
    {"cEdithObjectModule_vf2", 0x42a9b0, 30, 0xa2350530, MODULE_SLOT(Release)},
    {"cEdithObjectModule_face4_vf2", 0x42a9ce, 8, 0xd9ac26c3, MODULE_FACE_SLOT(Release)},
    {"cEdithObjectModule_vf108", 0x422860, 32, 0x45b11d12, reinterpret_cast<void *>(&cEdithObjectModuleAdapters::DeletingDestructor)},
    {"cEdithObjectModule_Destroy", 0x4221b0, 32, 0xf6604f74, reinterpret_cast<void *>(&cEdithObjectModuleAdapters::Destruct)},
    {"cEdithObjectModule_vf87", 0x423b30, 32, 0xbb7d4be9, MODULE_SLOT(StoreObjectRecords)},
    {"cEdithObjectModule_vf88", 0x425af0, 32, 0x3a1422f7, MODULE_SLOT(LoadObjectFromRecords)},
    {"cEdithObjectModule_face4_vf0", 0x42a729, 8, 0x854d766d, MODULE_FACE_SLOT(QueryInterface)},
    {"cEdithObjectModule_face4_vf1", 0x42313e, 8, 0x2987de62, MODULE_FACE_SLOT(AddRef)},
    {"cEdithObjectModule_vf7", 0x42bd00, 32, 0x269ebd3a, MODULE_SLOT(StepLoadObjects)},
    {"cEdithObjectModule_vf10", 0x429a70, 32, 0xf432e516, MODULE_SLOT(RunPostLoadPass)},
    {"cEdithObjectModule_vf14", 0x422d70, 18, 0xad5aa9c5, MODULE_SLOT(AddObject)},
    {"cEdithObjectModule_vf15", 0x4258e0, 32, 0x73614e1f, MODULE_SLOT(CreateObjectInterface)},
    {"cEdithObjectModule_vf16", 0x429310, 32, 0x8c0dd6f7, MODULE_SLOT(CreateObject)},
    {"cEdithObjectModule_vf17", 0x428810, 32, 0x9e5f0776, MODULE_SLOT(DeleteObject)},
    {"cEdithObjectModule_vf18", 0x423150, 32, 0x752fade2, MODULE_SLOT(DeleteObjectDeferred)},
    {"cEdithObjectModule_vf110", 0x42ea30, 32, 0x431183f3, MODULE_SLOT(LoadObjectIndex)},
    {"cEdithObjectModule_InsertObject", 0x422910, 32, 0xaf43d69d, MemberAddress<&cEdithObjectModule::InsertObject>()},
    {"cEdithObjectModule_AddToInteractionGroups", 0x422f40, 32, 0x60c09e95,
     MemberAddress<&cEdithObjectModule::AddToInteractionGroups>()},
    {"cEdithObjectModule_DestroyObject", 0x428dc0, 32, 0xb6817488, MemberAddress<&cEdithObjectModule::DestroyObject>()},
    {"cEdithObjectModule_FlagForDeletion", 0x42a570, 32, 0x886f1ae2, MemberAddress<&cEdithObjectModule::FlagForDeletion>()},
    {"cEdithObjectModule_AnnounceCutoutRemoval", 0x42b5a0, 32, 0x04151de8,
     reinterpret_cast<void *>(&cEdithObjectModule::AnnounceCutoutRemoval)},
    {"cEdithObjectModule_vf29", 0x4281f0, 32, 0x3d66f41d, MODULE_SLOT(FindObject)},
    {"cEdithObjectModule_vf45", 0x4283e0, 7, 0x655a570f, MODULE_SLOT(GetPersons)},
    {"cEdithObjectModule_vf35", 0x42cf90, 32, 0x1e43c2da, MODULE_SLOT(UpdateSelectablePersons)},
    {"cEdithObjectModule_face4_vf3", 0x426bb0, 32, 0x6b699c78, MODULE_FACE_SLOT(DoMessage)},
    {"cEdithObjectModule_Construct", 0x421310, 32, 0x01eea206, reinterpret_cast<void *>(&cEdithObjectModuleAdapters::Construct)},
    {"cEdithObjectModule_Create", 0x427900, 32, 0xfef49f0e, reinterpret_cast<void *>(&cEdithObjectModule::Create)},
    {"cEdithObjectModule_ComesBefore", 0x422610, 32, 0x4f9d028b, reinterpret_cast<void *>(&cEdithObjectModuleAdapters::ComesBefore)},
    {"cEdithObjectModule_UpdateObjectGroups", 0x42c850, 32, 0x73bae795, MemberAddress<&cEdithObjectModule::UpdateObjectGroups>()},
    {"cEdithObjectModule_OnWallChanged", 0x42c9d0, 32, 0x907f37b5, MemberAddress<&cEdithObjectModule::OnWallChanged>()},
    {"cEdithObjectModule_OnRoomChanged", 0x42cdb0, 32, 0x50d557c6, MemberAddress<&cEdithObjectModule::OnRoomChanged>()},
};
REGISTER_HOOKS(kHooks);

} // namespace
