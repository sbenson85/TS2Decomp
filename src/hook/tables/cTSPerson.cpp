#include "hook/hooks.h"
#include "ts/cTSLearnedBehavior.h"
#include "ts/cTSPerson.h"

#include <new>

namespace {

// Qualified non-virtual adapters for cTSPerson hooks whose names are virtual on cTSObject so RVA hooks never jump
// through an MSVC vcall thunk.
struct cTSPersonAdapters {
    using Self = cTSPerson;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t iid, void **out) { [[msvc::forceinline_calls]] return self->cTSPerson::QueryInterface(iid, out); }
    static bool __fastcall Write(Self *self, void *, ifaces::cIGZOStream *stream) { [[msvc::forceinline_calls]] return self->cTSPerson::Write(stream); }
    static bool __fastcall Read(Self *self, void *, ifaces::cIGZIStream *stream) { [[msvc::forceinline_calls]] return self->cTSPerson::Read(stream); }
    static uint32_t __fastcall GetGZCLSID(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSPerson::GetGZCLSID(); }
    static uint32_t __fastcall SetLevel(Self *self, void *, uint32_t level) { [[msvc::forceinline_calls]] return self->cTSPerson::SetLevel(level); }
    static void *__fastcall GetFootprintRects(Self *self, void *, const float *position, const uint32_t *facingNotch) { [[msvc::forceinline_calls]] return self->cTSPerson::GetFootprintRects(position, facingNotch); }
    static uint32_t __fastcall HasStateFlags14(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSPerson::HasStateFlags14(); }
    static uint32_t __fastcall NotifyObjectEventA(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSPerson::NotifyObjectEventA(); }
    static uint32_t __fastcall NotifyObjectEventB(Self *self, void *) { [[msvc::forceinline_calls]] return self->cTSPerson::NotifyObjectEventB(); }
    static void __fastcall GetNameInto(Self *self, void *, cIGZString *text, bool skipOwner) { [[msvc::forceinline_calls]] self->cTSPerson::GetNameInto(text, skipOwner); }
    static void __fastcall UnidentifiedSlot335(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSPerson::UnidentifiedSlot335(); }
    static void __fastcall OnDetach(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSPerson::OnDetach(); }
    static bool __fastcall HandleObjectReset(Self *self, void *, ifaces::cTSObject *removedObject) { [[msvc::forceinline_calls]] return self->cTSPerson::HandleObjectReset(removedObject); }
    static bool __fastcall ShouldSkipReset(Self *self, void *, uint32_t flag) { [[msvc::forceinline_calls]] return self->cTSPerson::ShouldSkipReset(flag); }
    static void __fastcall OnPhaseAdvance(Self *self, void *, uint32_t phase) { [[msvc::forceinline_calls]] self->cTSPerson::OnPhaseAdvance(phase); }
    static void __fastcall UnidentifiedSlot341(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSPerson::UnidentifiedSlot341(); }
    static void __fastcall OnRunFinished(Self *self, void *, uint32_t tick, uint32_t succeeded) { [[msvc::forceinline_calls]] self->cTSPerson::OnRunFinished(tick, succeeded); }
    static void __fastcall UnidentifiedSlot345(Self *self, void *, cTSObject *object, uint32_t setsGroupObject) { [[msvc::forceinline_calls]] self->cTSPerson::UnidentifiedSlot345(object, setsGroupObject); }
    static void __fastcall SetFacing(Self *self, void *, int32_t *facing, uint32_t flag) { [[msvc::forceinline_calls]] self->cTSPerson::SetFacing(facing, flag); }
    static void __fastcall SetPosition(Self *self, void *, nTSWorld::WorldPoint *position, float height, uint32_t flags) { [[msvc::forceinline_calls]] self->cTSPerson::SetPosition(position, height, flags); }
    static void __fastcall DecayNeedStep(Self *self, void *) { [[msvc::forceinline_calls]] self->cTSPerson::DecayNeedStep(); }
    // The tree sim face (+4) is what these two get.
    static void __fastcall OnFramePopped(cEdithObject *face, void *) { [[msvc::forceinline_calls]] static_cast<Self *>(face)->cTSPerson::OnFramePopped(); }
    static uint8_t __fastcall RunToCompletion(cEdithObject *face, void *, uint32_t actor, uint32_t reportSuccess, uint32_t announceStart) { [[msvc::forceinline_calls]] return static_cast<Self *>(face)->cTSPerson::RunToCompletion(actor, reportSuccess, announceStart); }
};

// The same for a whole face: the entry point of the virtual `Method`, with its own signature, whose body is the qualified
// call (so never the slot the object holds).
template <class Method> struct QualifiedSlot;
template <class R, class C, class... A> struct QualifiedSlot<R (C::*)(A...)> {
    template <class Body> static R __fastcall Entry(C *self, void *, A... args) { return Body{}(self, args...); }
    template <class Body> static void *Address(Body) { return reinterpret_cast<void *>(&Entry<Body>); }
};
#define QUALIFIED_SLOT(Class, Method)                                                                                  \
    QualifiedSlot<decltype(&Class::Method)>::Address(                                                                  \
        [](Class *self, auto... args) { [[msvc::forceinline_calls]] return self->Class::Method(args...); })
#define FACE_SLOT(Method) QUALIFIED_SLOT(cTSPersonITS, Method)
#define PERSON_SLOT(Method) QUALIFIED_SLOT(cTSPerson, Method)

const HookSpec kHooks[] = {
    {"cTSPerson_vf752_32", 0x51c160, 12, 0x2fb0a66f, FACE_SLOT(GetUnidentified492Bit1)},
    {"cTSPerson_vf752_33", 0x51c0a0, 9, 0x8f95dcbb, FACE_SLOT(GetUnidentified3EABit0)},
    {"cTSPerson_vf752_34", 0x51c080, 11, 0x388cbf38, FACE_SLOT(GetUnidentified3EABit1)},
    {"cTSPerson_vf752_30", 0x51c210, 12, 0x7d76eeb4, FACE_SLOT(PicksBestOnly)},
    {"cTSPerson_vf752_50", 0x5196e0, 8, 0x8bd009af, FACE_SLOT(RequiresMinimumScore)},
    {"cTSPerson_vf752_126", 0x512e40, 8, 0x6178fa75, FACE_SLOT(GetPendingCount)},
    {"cTSPerson_vf752_139", 0x519790, 7, 0x21a6dce0, FACE_SLOT(GetUnidentified2EC)},
    {"cTSPerson_vf752_148", 0x519c30, 7, 0x29460694, FACE_SLOT(GetUnidentified5F4)},
    {"cTSPerson_vf752_10", 0x51aa40, 15, 0x8b1d6cec, FACE_SLOT(GetPersonData)},
    {"cTSPerson_vf752_57", 0x519d80, 10, 0xab1e008a, FACE_SLOT(GetSimRow)},
    {"cTSPerson_vf752_58", 0x520a50, 16, 0x455f289a, FACE_SLOT(SetNeighborId)},
    {"cTSPerson_vf752_169", 0x512d50, 23, 0xfb267abf, FACE_SLOT(ClearExtraWords)},
    {"cTSPerson_vf752_121", 0x520a60, 15, 0xc13705a5, FACE_SLOT(SetUnidentified5B6)},
    {"cTSPerson_vf752_124", 0x512c00, 32, 0x2a4cd400, FACE_SLOT(TryCancelInteraction)},
    {"cTSPerson_vf752_159", 0x51e840, 32, 0xa834bbf6, FACE_SLOT(DecrementCooldownCounter)},
    {"cTSPerson_QueryInterface", 0x51e870, 32, 0x2f00687c, reinterpret_cast<void *>(&cTSPersonAdapters::QueryInterface)},
    {"cTSPerson_vf752_11", 0x520a70, 20, 0x4e2f4427, FACE_SLOT(SetPersonData)},
    {"cTSPerson_vf752_12", 0x51aa50, 7, 0x06ca95be, FACE_SLOT(GetPersonDataTable)},
    {"cTSPerson_vf752_13", 0x519d30, 32, 0x96380168, FACE_SLOT(GetMotive)},
    {"cTSPerson_vf752_14", 0x520a30, 30, 0xd5d270ce, FACE_SLOT(SetMotive)},
    {"cTSPerson_vf752_15", 0x519d60, 11, 0x382a391c, FACE_SLOT(GetAutonomyScoreTable)},
    {"cTSPerson_vf752_16", 0x51a960, 11, 0x6199040b, FACE_SLOT(GetOldMotivePtr)},
    {"cTSPerson_vf752_17", 0x519d70, 7, 0xc3634cf7, FACE_SLOT(GetMotives)},
    {"cTSPerson_vf752_18", 0x517b40, 26, 0xd0ef23fa, FACE_SLOT(GetMappedAgeStage)},
    {"cTSPerson_vf752_19", 0x51b480, 32, 0x37c73a2a, FACE_SLOT(GetAgeCategory)},
    {"cTSPerson_vf752_20", 0x51aa60, 14, 0x78610a1c, FACE_SLOT(GetLifeStage)},
    {"cTSPerson_vf752_21", 0x51b0f0, 32, 0x920ac277, FACE_SLOT(BodyKind)},
    {"cTSPerson_vf752_22", 0x51b080, 32, 0x508b4aa8, FACE_SLOT(GetAgeFlag)},
    {"cTSPerson_vf752_23", 0x51b0e0, 14, 0x74fd3df5, FACE_SLOT(GetGenderFlag)},
    {"cTSPerson_vf752_29", 0x51c040, 32, 0x840566ef, FACE_SLOT(HasLinkedObjectInfo)},
    {"cTSPerson_vf752_31", 0x51c0d0, 32, 0x01be1e53, FACE_SLOT(IsAutonomyEnabled)},
    {"cTSPerson_vf752_35", 0x51b7d0, 8, 0x5ee7ecba, FACE_SLOT(GetPersonFlags4A)},
    {"cTSPerson_vf752_36", 0x51c0b0, 12, 0x6ae45c16, FACE_SLOT(IsMale)},
    {"cTSPerson_vf752_37", 0x51c070, 12, 0x578475a6, FACE_SLOT(IsFemale)},
    {"cTSPerson_vf752_38", 0x51c090, 12, 0xe2173ff8, FACE_SLOT(IsHuman)},
    {"cTSPerson_vf752_39", 0x51bf60, 26, 0x92f9d27a, FACE_SLOT(IsBaby)},
    {"cTSPerson_vf752_40", 0x51c1c0, 29, 0x0e5eb0a9, FACE_SLOT(IsToddler)},
    {"cTSPerson_vf752_41", 0x51bf80, 32, 0x2e2e5860, FACE_SLOT(IsChild)},
    {"cTSPerson_vf752_42", 0x51c190, 32, 0x4022755e, FACE_SLOT(IsTeen)},
    {"cTSPerson_vf752_43", 0x51c220, 32, 0x8870db9f, FACE_SLOT(IsYoungAdult)},
    {"cTSPerson_vf752_44", 0x51bef0, 32, 0xd0028354, FACE_SLOT(IsAdult)},
    {"cTSPerson_vf752_45", 0x51c010, 26, 0x9a0a3546, FACE_SLOT(IsElder)},
    {"cTSPerson_vf752_46", 0x51bf20, 12, 0xe3d555cf, FACE_SLOT(IsPet)},
    {"cTSPerson_vf752_47", 0x51bf30, 32, 0xf19e8a4f, FACE_SLOT(IsYoungPet)},
    {"cTSPerson_vf752_48", 0x51bec0, 32, 0xa44994f4, FACE_SLOT(IsPetCode19To50)},
    {"cTSPerson_vf752_49", 0x51bfe0, 32, 0xae9fe3ad, FACE_SLOT(IsPetCodeAbove50)},
    {"cTSPerson_vf752_51", 0x51c170, 25, 0x87f2cd93, FACE_SLOT(IsMotive11Negative)},
    {"cTSPerson_vf752_52", 0x517f70, 32, 0xca52c049, FACE_SLOT(GetAgeMask)},
    {"cTSPerson_vf752_54", 0x51c140, 25, 0xd8c54a7f, FACE_SLOT(IsSimObjectFlag2Set)},
    {"cTSPerson_vf752_55", 0x51c130, 13, 0xf4341433, FACE_SLOT(GetPersonFlags9EBit3)},
    {"cTSPerson_vf752_56", 0x51c0c0, 13, 0x9e3ab5eb, FACE_SLOT(IsAutonomyForced)},
    {"cTSPerson_vf752_60", 0x51b760, 7, 0x7e03379b, FACE_SLOT(GetActionStringInteractions)},
    {"cTSPerson_vf752_61", 0x51b770, 7, 0x1ad2621c, FACE_SLOT(GetActionStringEntries)},
    {"cTSPerson_vf752_66", 0x518d90, 10, 0xe59fda2e, FACE_SLOT(GetPersonLinkFlag)},
    {"cTSPerson_vf752_71", 0x518040, 25, 0x16e12527, FACE_SLOT(GetLinkedObjectName)},
    {"cTSPerson_GetLinkedConstant", 0x5197d0, 32, 0x6f548015, MemberAddress<&cTSPerson::GetLinkedConstant>()},
    {"cTSPerson_GetSchoolConstant", 0x51b170, 32, 0x6f548015, MemberAddress<&cTSPerson::GetSchoolConstant>()},
    {"cTSPerson_GetMajorConstant", 0x518420, 32, 0x43240c94, MemberAddress<&cTSPerson::GetMajorConstant>()},
    {"cTSPerson_vf752_65", 0x519c50, 17, 0x036ebfe4, FACE_SLOT(GetLinkedConstant100D)},
    {"cTSPerson_vf752_72", 0x5196c0, 17, 0xb031074d, FACE_SLOT(GetLinkedConstant1002)},
    {"cTSPerson_vf752_73", 0x51b570, 17, 0x489c5b3d, FACE_SLOT(GetLinkedConstant1001)},
    {"cTSPerson_vf752_74", 0x51aa30, 10, 0x6adf2f8e, FACE_SLOT(GetPersonData3F)},
    {"cTSPerson_vf752_75", 0x51b120, 32, 0xfe33df5e, FACE_SLOT(GetScaledLinkedConstant)},
    {"cTSPerson_vf752_76", 0x51b780, 10, 0xd9bdd7e0, FACE_SLOT(GetPersonData45)},
    {"cTSPerson_vf752_77", 0x518db0, 17, 0x92e4b61f, FACE_SLOT(GetLinkedConstant101A)},
    {"cTSPerson_vf752_80", 0x51ae30, 32, 0x9ab887bd, FACE_SLOT(GetObjectInfoA8)},
    {"cTSPerson_vf752_82", 0x51b290, 17, 0x5f4916ab, FACE_SLOT(GetSchoolConstant101A)},
    {"cTSPerson_vf752_83", 0x51b340, 10, 0xd8fff39e, FACE_SLOT(GetPersonData38)},
    {"cTSPerson_vf752_84", 0x51b350, 17, 0x23685fa1, FACE_SLOT(GetSchoolConstant1002)},
    {"cTSPerson_vf752_85", 0x51b590, 17, 0xd46bf3ba, FACE_SLOT(GetSchoolConstant1001)},
    {"cTSPerson_vf752_86", 0x51b390, 32, 0xffa90084, FACE_SLOT(GetSchoolObjectInfo)},
    {"cTSPerson_vf752_89", 0x51b370, 29, 0x7486c28b, FACE_SLOT(CopySchoolName)},
    {"cTSPerson_vf752_92", 0x518400, 19, 0x23bfb172, FACE_SLOT(GetMajorConstant1002)},
    {"cTSPerson_vf752_93", 0x518330, 32, 0x0e22a202, FACE_SLOT(GetMajorConstant1003Total)},
    {"cTSPerson_vf752_94", 0x518d20, 16, 0x225c2c4b, FACE_SLOT(GetSemesterYear)},
    {"cTSPerson_vf752_95", 0x518cc0, 32, 0xccfce256, FACE_SLOT(GetSemester)},
    {"cTSPerson_vf752_96", 0x518c40, 29, 0x3a964faf, FACE_SLOT(CopyMajorName)},
    {"cTSPerson_vf752_97", 0x518c20, 29, 0x94608b64, FACE_SLOT(CopyMajorText)},
    {"cTSPerson_vf752_98", 0x518c60, 32, 0x3a36ea24, FACE_SLOT(GetMajorObjectInfo)},
    {"cTSPerson_vf752_100", 0x518ab0, 32, 0xbc170e68, FACE_SLOT(RankPersonData04)},
    {"cTSPerson_vf752_101", 0x5187c0, 10, 0xbc2ea619, FACE_SLOT(GetPersonData04)},
    {"cTSPerson_vf752_102", 0x518840, 32, 0x71f4da31, FACE_SLOT(FindMajorConstantAbove999)},
    {"cTSPerson_vf752_103", 0x5187d0, 32, 0xaf016fc7, FACE_SLOT(GetReversedADNibble)},
    {"cTSPerson_vf752_104", 0x518810, 32, 0x6d6e019b, FACE_SLOT(GetMajorConstantForAD)},
    {"cTSPerson_vf752_105", 0x518960, 32, 0xb8d48d7a, FACE_SLOT(GetMajorConstantForKey)},
    {"cTSPerson_vf752_106", 0x518510, 13, 0xb5b1f1db, FACE_SLOT(GetPersonDataAD)},
    {"cTSPerson_vf752_107", 0x518d10, 13, 0x791bf145, FACE_SLOT(GetPersonDataAC)},
    {"cTSPerson_vf752_108", 0x518cf0, 19, 0x2889b601, FACE_SLOT(GetMajorConstant2002_0)},
    {"cTSPerson_vf752_109", 0x5187a0, 19, 0x0df206c9, FACE_SLOT(GetMajorConstant2002_4)},
    {"cTSPerson_vf752_110", 0x518a40, 32, 0x57a67427, FACE_SLOT(RankPersonData53)},
    {"cTSPerson_vf752_111", 0x5180f0, 32, 0x41fb803d, FACE_SLOT(RankMajorConstant2002)},
    {"cTSPerson_vf752_112", 0x518270, 19, 0xf88c3096, FACE_SLOT(GetMajorConstant2002_1)},
    {"cTSPerson_vf752_113", 0x51b790, 13, 0x2dba5f04, FACE_SLOT(GetPersonDataC8)},
    {"cTSPerson_vf752_116", 0x51aa70, 8, 0x73ef376c, FACE_SLOT(GetTargetObjectId)},
    {"cTSPerson_vf752_117", 0x51ac50, 8, 0xfcafc2cc, FACE_SLOT(GetTargetContainerId)},
    {"cTSPerson_vf752_118", 0x51a970, 8, 0x866f91ac, FACE_SLOT(GetUnidentified5B6)},
    {"cTSPerson_vf752_119", 0x520bb0, 15, 0x357821b6, FACE_SLOT(SetTargetObjectId)},
    {"cTSPerson_vf752_120", 0x520bc0, 15, 0x56a8148c, FACE_SLOT(SetTargetContainerId)},
    {"cTSPerson_vf752_125", 0x512a30, 32, 0x8a545f91, FACE_SLOT(CanCancelInteraction)},
    {"cTSPerson_vf752_127", 0x512e70, 8, 0x5d5af7bb, FACE_SLOT(GetActionQueueCount)},
    {"cTSPerson_vf752_128", 0x5127d0, 32, 0x3cdf3d4a, FACE_SLOT(HasPendingBelowPriority)},
    {"cTSPerson_vf752_129", 0x5196f0, 32, 0x462676e1, FACE_SLOT(GetPendingAt)},
    {"cTSPerson_vf752_130", 0x519740, 32, 0x60b2f484, FACE_SLOT(GetActionAt)},
    {"cTSPerson_vf752_131", 0x519bf0, 7, 0xe30082d3, FACE_SLOT(GetPreviousInteraction)},
    {"cTSPerson_vf752_132", 0x518d80, 7, 0x4610f850, FACE_SLOT(GetCurrentInteraction)},
    {"cTSPerson_vf752_133", 0x518da0, 7, 0x16802413, FACE_SLOT(GetSelectedInteraction)},
    {"cTSPerson_vf752_134", 0x512e50, 29, 0x50ef393f, FACE_SLOT(GetStackObjectCount)},
    {"cTSPerson_vf752_135", 0x51a8d0, 32, 0x53a0ae85, FACE_SLOT(GetStackObjectAt)},
    {"cTSPerson_vf752_136", 0x51a910, 32, 0xc8d34451, FACE_SLOT(GetStackObjectWordAt)}, // eax-width: the in-range path loads only ax
    {"cTSPerson_vf752_137", 0x51b7f0, 32, 0xfc4b0d57, FACE_SLOT(IsInteractingWith)},
    {"cTSPerson_vf752_138", 0x5212f0, 32, 0x45e61c53, FACE_SLOT(HasPendingInterrupt)},
    {"cTSPerson_vf752_140", 0x520a00, 13, 0xa4191842, FACE_SLOT(SetUnidentified2EC)},
    {"cTSPerson_vf752_141", 0x51bd70, 32, 0x77395789, FACE_SLOT(UpdateUnidentified2EC)},
    {"cTSPerson_vf752_142", 0x518d40, 32, 0xfedf927c, FACE_SLOT(GetAnimDefSource)},
    {"cTSPerson_vf752_145", 0x5197a0, 32, 0x842cd85d, FACE_SLOT(GetInventory)},
    {"cTSPerson_vf752_147", 0x519c00, 32, 0x48bd479e, FACE_SLOT(GetActionParameters)}, // eax-ignored: eax only carries an out-pointer
    {"cTSPerson_vf752_149", 0x5126f0, 32, 0xcdc7b26a, FACE_SLOT(SetTemporaryObject)},
    {"cTSPerson_vf752_151", 0x520880, 22, 0x1addd0cc, FACE_SLOT(SetMirroredDataB2)},
    {"cTSPerson_vf752_152", 0x520860, 22, 0x16e6ef38, FACE_SLOT(SetMirroredDataB0)},
    {"cTSPerson_vf752_153", 0x512b50, 32, 0x1c9a49ca, FACE_SLOT(CanPutInPersonalInventory)},
    {"cTSPerson_vf752_154", 0x512df0, 32, 0x08ca631e, FACE_SLOT(StoreObjectRecords)},
    {"cTSPerson_vf752_155", 0x512e80, 32, 0x76c1a458, FACE_SLOT(LoadFromSimInventory)},
    {"cTSPerson_vf752_156", 0x512fd0, 32, 0xc266378c, FACE_SLOT(LoadFromLotInventory)},
    {"cTSPerson_vf752_157", 0x519430, 32, 0x08ca631e, FACE_SLOT(ReadObjectRecordIds)},
    {"cTSPerson_vf752_158", 0x520080, 32, 0x08ca631e, FACE_SLOT(DeleteObjectRecords)},
    {"cTSPerson_vf752_160", 0x51e7f0, 32, 0x5730e67f, FACE_SLOT(DecayPersonDataAC)},
    {"cTSPerson_vf752_162", 0x519c40, 11, 0xa0a5fea6, FACE_SLOT(CollectLearnedBehaviors)},
    {"cTSPerson_vf752_165", 0x51b620, 32, 0x84238b5c, FACE_SLOT(RankPersonData14)},
    {"cTSPerson_vf752_166", 0x523f40, 32, 0x313b9c41, FACE_SLOT(ApplyPetScale)},
    {"cTSPerson_vf752_167", 0x522430, 32, 0xc80c5c2c, FACE_SLOT(SetExtraBit)},
    {"cTSPerson_vf752_168", 0x51c1e0, 32, 0xf10868d0, FACE_SLOT(TestExtraBit)},
    {"cTSPerson_vf752_170", 0x51b7a0, 32, 0xe75bafa0, FACE_SLOT(GetExtraWord)},
    {"cTSPerson_vf752_171", 0x5212c0, 32, 0xc851a0af, FACE_SLOT(SetExtraWord)},
    // Slice 4: the primary (+0) and cTSTreeSim (+4) simulation overrides (src/ts/cTSPersonSlice4.cpp).
    {"cTSPerson_GetGZCLSID", 0x519480, 6, 0x976bc3fc, reinterpret_cast<void *>(&cTSPersonAdapters::GetGZCLSID)},
    {"cTSPerson_vf37", 0x520a10, 32, 0xf9bde1ab, reinterpret_cast<void *>(&cTSPersonAdapters::SetLevel)}, // returns category on equal path or cTSObject::SetLevel result
    {"cTSPerson_vf65", 0x518e00, 32, 0xa485c02a, reinterpret_cast<void *>(&cTSPersonAdapters::GetFootprintRects)},
    {"cTSPerson_vf119", 0x512b30, 17, 0x39981e23, reinterpret_cast<void *>(&cTSPersonAdapters::HasStateFlags14)},  // eax-width: the flag path sets only al
    {"cTSPerson_vf211", 0x51db40, 32, 0x1b8de1bf, reinterpret_cast<void *>(&cTSPersonAdapters::NotifyObjectEventA)}, // eax-ignored: void; the holder's release clobbers eax
    {"cTSPerson_vf212", 0x51d860, 32, 0x1b8de1bf, reinterpret_cast<void *>(&cTSPersonAdapters::NotifyObjectEventB)}, // eax-ignored: void; the holder's release clobbers eax
    {"cTSPerson_vf299", 0x518060, 32, 0xd43d4c09, reinterpret_cast<void *>(&cTSPersonAdapters::GetNameInto)},
    {"cTSPerson_vf335", 0x522340, 32, 0x7d9eaaf4, reinterpret_cast<void *>(&cTSPersonAdapters::UnidentifiedSlot335)},
    {"cTSPerson_vf336", 0x51df90, 32, 0xa973789f, reinterpret_cast<void *>(&cTSPersonAdapters::OnDetach)},
    {"cTSPerson_vf337", 0x51dd40, 32, 0x367534d2, reinterpret_cast<void *>(&cTSPersonAdapters::ShouldSkipReset)}, // eax-width: always returns 0 in al
    {"cTSPerson_vf340", 0x51dbd0, 32, 0x8450ad48, reinterpret_cast<void *>(&cTSPersonAdapters::OnPhaseAdvance)},
    {"cTSPerson_vf341", 0x51dd10, 32, 0x819e21c5, reinterpret_cast<void *>(&cTSPersonAdapters::UnidentifiedSlot341)}, // eax-ignored: void
    {"cTSPerson_vf345", 0x51d8f0, 32, 0xc6b29f8e, reinterpret_cast<void *>(&cTSPersonAdapters::UnidentifiedSlot345)},
    {"cTSPerson_LoadMotiveCurves", 0x51c250, 32, 0x595ac222, MemberAddress<&cTSPerson::LoadMotiveCurves>()},
    {"cTSPerson_CancelFrontPending", 0x514d80, 32, 0x137a9914, MemberAddress<&cTSPerson::CancelFrontPending>()},
    {"cTSPerson_CancelFrontAction", 0x514e90, 32, 0x137a9914, MemberAddress<&cTSPerson::CancelFrontAction>()},
    {"cTSPerson_vf4_9", 0x5213b0, 32, 0x429bf9ed, reinterpret_cast<void *>(&cTSPersonAdapters::OnFramePopped)},
    {"cTSPerson_vf4_36", 0x51b840, 32, 0x8c9e6783, reinterpret_cast<void *>(&cTSPersonAdapters::RunToCompletion)},
    {"cTSPerson_vf363", 0x51d6f0, 32, 0x61411bef, PERSON_SLOT(OnClosePeopleChanged)},
    {"cTSPerson_vf364", 0x51e670, 32, 0x61411bef, PERSON_SLOT(OnVisiblePeopleChanged)},
    {"cTSPerson_vf365", 0x51da20, 32, 0x0a6f31ec, PERSON_SLOT(NotifyWantFearService)},
    {"cTSPerson_vf366", 0x51b5b0, 32, 0x8c73c42a, PERSON_SLOT(GetRankScale)},
    {"cTSPerson_vf752_25", 0x519d90, 32, 0x432b0fa1, FACE_SLOT(GetNextClosePerson)},
    {"cTSPerson_vf752_26", 0x51a020, 32, 0x7c2613c6, FACE_SLOT(GetNextVisibleObject)},
    {"cTSPerson_vf752_27", 0x5194a0, 32, 0x583b3c63, FACE_SLOT(FindLinkedSimRow)},
    {"cTSPerson_vf752_28", 0x519cd0, 32, 0xee4c7f20, FACE_SLOT(GetScaledMotive3)},
    {"cTSPerson_vf752_64", 0x5191d0, 32, 0x3fb70a08, FACE_SLOT(GetAvailableInfluence)},
    {"cTSPerson_vf752_81", 0x51ae90, 32, 0x6db174ae, FACE_SLOT(GetInfoA8Text)},
    {"cTSPerson_vf752_87", 0x51b3f0, 32, 0x4ba71395, FACE_SLOT(GetSchoolText1)},
    {"cTSPerson_vf752_88", 0x51b2b0, 32, 0x4ba71395, FACE_SLOT(GetSchoolText2)},
    {"cTSPerson_vf752_90", 0x518360, 32, 0x975d6441, FACE_SLOT(GetMajorSemesterText1)},
    {"cTSPerson_vf752_91", 0x518290, 32, 0x975d6441, FACE_SLOT(GetMajorSemesterText2)},
    {"cTSPerson_vf752_99", 0x518520, 32, 0x384dd895, FACE_SLOT(InterpolatePersonData53)},
    {"cTSPerson_vf752_114", 0x51aa80, 32, 0x098d66a9, FACE_SLOT(GetRunningTargetObjectGuid)},
    {"cTSPerson_vf752_115", 0x51ac60, 32, 0x098d66a9, FACE_SLOT(GetRunningTargetContainerGuid)},
    // Slice 6 (lane 261221l): OnRunFinished (slot 343) leaf prerequisites.
    {"MakeMoodEntryHeap", 0x50e8f0, 32, 0x2de52480, reinterpret_cast<void *>(&MakeMoodEntryHeap)}, // eax-ignored: void
    {"PopMoodEntryHeapHole", 0x50f340, 32, 0xa5163e1f, reinterpret_cast<void *>(&PopMoodEntryHeapHole)}, // eax-ignored: void
    {"PartialSortCopyMoodEntries", 0x510530, 32, 0xf136a155, reinterpret_cast<void *>(&PartialSortCopyMoodEntries)},
    {"cTSPerson_UpdateMoodFromEntries", 0x5200d0, 32, 0x467c3fce, MemberAddress<&cTSPerson::UpdateMoodFromEntries>()}, // eax-ignored: void
    {"ConstructActionStatsRecord", 0x526240, 32, 0x9253b1e0, reinterpret_cast<void *>(&cTSPersonHookAdapters::ConstructActionStatsRecord)},
    {"cTSPerson_vf359", 0x522e40, 32, 0x5de1b534, PERSON_SLOT(UpdateClosePeople)}, // eax-ignored: void
    {"cTSPerson_vf360", 0x523fe0, 32, 0x95663c47, PERSON_SLOT(UpdateVisiblePeople)}, // eax-ignored: void
    {"cTSLearnedBehaviors_TickTargetCooldown", 0x55d360, 32, 0xd61362fb,
     reinterpret_cast<void *>(&cTSLearnedBehaviorsAdapters::TickTargetCooldown)}, // eax-ignored: void
    // Slice 7 (lane 261221k): OnRunFinished (slot 343), UpdateMoodFromInventory, ActionStatsTracker & helpers.
    {"cTSPerson_vf343", 0x51e320, 32, 0xcd7f563f, reinterpret_cast<void *>(&cTSPersonAdapters::OnRunFinished)}, // eax-ignored: void
    {"cTSPerson_UpdateMoodFromInventory", 0x523970, 32, 0x67c36f9e, MemberAddress<&cTSPerson::UpdateMoodFromInventory>()}, // eax-ignored: void
    {"ConstructActionMotiveSnapshot", 0x5266e0, 32, 0xa7122c20, reinterpret_cast<void *>(&cTSPersonHookAdapters::ConstructActionMotiveSnapshot)},
    {"DestructActionStatsRecord", 0x526930, 32, 0xe7d616da, reinterpret_cast<void *>(&cTSPersonHookAdapters::DestructActionStatsRecord)}, // eax-ignored: void
    {"ActionStatsTracker_FindOrCreatePersonState", 0x526c90, 32, 0xb68a5d81,
     MemberAddress(&ActionStatsTracker::FindOrCreatePersonState)},
    {"ActionStatsTracker_RecordPersonAction", 0x5275c0, 32, 0x1ed9b0ff,
     MemberAddress(&ActionStatsTracker::RecordPersonAction)}, // eax-ignored: void
    // Slice 8 (lane 261221q): primary overrides (vf170/171/259), pure-leaf cITSPerson slots, HasMarker0xCB.
    {"cTSPerson_vf170", 0x51e7e0, 5, 0x2ccc4065, reinterpret_cast<void *>(&cTSPersonAdapters::SetFacing)}, // eax-ignored: void
    {"cTSPerson_vf171", 0x520a90, 28, 0x6e693a72, reinterpret_cast<void *>(&cTSPersonAdapters::SetPosition)}, // eax-ignored: void
    {"cTSPerson_vf259", 0x513170, 32, 0xdb9d3677, reinterpret_cast<void *>(&cTSPersonAdapters::DecayNeedStep)}, // eax-ignored: void
    {"cTSPerson_vf752_53", 0x51bfb0, 32, 0x24dd6823, FACE_SLOT(PassesMarker0xCBCheck)},
    {"cTSPerson_HasMarker0xCB", 0x54b020, 32, 0x5deb8819, reinterpret_cast<void *>(&cTSPerson::HasMarker0xCB)},
    {"cTSPerson_vf752_62", 0x51a7d0, 32, 0xa88afd28, FACE_SLOT(GetNextLinkedConstant)}, // eax-width: ax only on found path
    {"cTSPerson_vf752_63", 0x518e60, 32, 0x4f5d99de, FACE_SLOT(GetAdjustedNextLinkedConstant1003)}, // eax-width: ax only on found path
    {"cTSPerson_vf752_67", 0x5195a0, 32, 0x566dd833, FACE_SLOT(GetLinkedFemaleTextOffset)}, // eax-width: ax only on found path
    {"cTSPerson_vf752_68", 0x519a40, 32, 0x09c18793, FACE_SLOT(GetLinkedObjectInfo)},
    {"cTSPerson_vf752_69", 0x519aa0, 32, 0x3776822b, FACE_SLOT(GetLinkedText1)},
    {"cTSPerson_vf752_70", 0x5198e0, 32, 0x3776822b, FACE_SLOT(GetLinkedText2)},
    {"cTSPerson_vf752_79", 0x51a980, 32, 0x17d19615, FACE_SLOT(GetObjectBonus)},
    {"cTSPerson_vf752_143", 0x519c70, 32, 0x935fa43f, FACE_SLOT(CopyMoodEntries)}, // eax-ignored: void
    // Slice 11a (lane 261221t): primary slot 367 CollectReachableRooms, cITSPerson slot 78 GetInteractionFactor & slot 144 IsPrimaryOwnerOf.
    {"cTSPerson_vf367", 0x517030, 32, 0x4ba45b97, PERSON_SLOT(CollectReachableRooms)},
    {"cTSPerson_vf752_78", 0x517b90, 32, 0x39e84810, FACE_SLOT(GetInteractionFactor)},
    {"cTSPerson_vf752_144", 0x51c530, 32, 0xcea2d2f7, FACE_SLOT(IsPrimaryOwnerOf)},
    // Slice 9 (lane 261221x): the primary overrides of cIGZSerializable's Write / Read (slots 3 / 4) and Read's helper.
    {"cTSPerson_Write", 0x524440, 32, 0x3309dd7f, reinterpret_cast<void *>(&cTSPersonAdapters::Write)},
    {"cTSPerson_Read", 0x51e9d0, 32, 0x59cd6e01, reinterpret_cast<void *>(&cTSPersonAdapters::Read)},
    {"cTSPerson_SkipLegacyBlock", 0x51f7a0, 32, 0xd7c6d1ef, MemberAddress<&cTSPerson::SkipLegacyBlock>()}, // eax-ignored: void
    // Slice 10a (lane 261221ad): the autonomy bias regions of the inventory's tokens.
    {"cTSPerson_RebuildAutonomyBiasRegions", 0x5224d0, 32, 0x2e83d6a4,
     MemberAddress<&cTSPerson::RebuildAutonomyBiasRegions>()}, // eax-ignored: void
    // Slice 10b (lane 261221ag): taking and cancelling interactions, the reset and the autonomy bias inputs.
    {"cTSPerson_vf334", 0x51c800, 32, 0xeda38a64, reinterpret_cast<void *>(&cTSPersonAdapters::HandleObjectReset)}, // eax-width: always returns 1 in al
    {"cTSPerson_vf752_122", 0x512120, 32, 0x8175c408, FACE_SLOT(PushInteraction)},
    {"cTSPerson_vf752_123", 0x51fa30, 32, 0x3094acee, FACE_SLOT(CancelInteraction)},
    {"cTSPerson_vf752_150", 0x516fd0, 32, 0xf9d6e7a2, FACE_SLOT(CollectReachableRooms)},
    {"cTSPerson_vf752_59", 0x522470, 32, 0x842cd85d, FACE_SLOT(SetSearching)}, // eax-ignored: void
    {"cTSPerson_RebuildFuriousSimRows", 0x522ab0, 32, 0x6035037c,
     MemberAddress<&cTSPerson::RebuildFuriousSimRows>()}, // eax-ignored: void
    {"cTSPerson_RebuildGroup", 0x522c80, 32, 0x9d8751ac, MemberAddress<&cTSPerson::RebuildGroup>()}, // eax-ignored: void
    // Slice 11b (lane 261221ah): the debug dump of the last autonomy search.
    {"cTSPerson_vf752_24", 0x5144a0, 32, 0xa42e72b0, FACE_SLOT(DumpScoredInteractions)}, // eax-ignored: void
    {"cTSPerson_DumpScoredInteraction", 0x5131e0, 32, 0xc2db7a47,
     MemberAddress<&cTSPerson::DumpScoredInteraction>()}, // eax-ignored: void
    {"cTSPerson_GetMotiveDebugName", 0x54a890, 32, 0xf01d524b, reinterpret_cast<void *>(&cTSPerson::GetMotiveDebugName)},
    // Slice 12 (lane 261221ai): the constructor, the destructors and the learned behaviours' last three slots.
    {"cTSPerson_Construct", 0x510c50, 32, 0xa0817c97, reinterpret_cast<void *>(&cTSPersonHookAdapters::Construct)},
    {"cTSPerson_Destruct", 0x511990, 32, 0xc181a2ba, reinterpret_cast<void *>(&cTSPersonHookAdapters::Destruct)}, // eax-ignored: void
    {"cTSPerson_DeletingDestructor", 0x512090, 32, 0x18ce725c, reinterpret_cast<void *>(&cTSPersonHookAdapters::DeletingDestructor)},
    {"cTSPerson_vf752_161", 0x51b7e0, 11, 0xa68159c0, FACE_SLOT(HasLearnedBehaviorOfKind)},
    {"cTSPerson_vf752_163", 0x518d30, 11, 0x3626234d, FACE_SLOT(CollectRequiredCommands)}, // eax-ignored: void
    {"cTSPerson_vf752_164", 0x51c030, 11, 0x992ad271, FACE_SLOT(IsTargetCoolingDown)},
};
REGISTER_HOOKS(kHooks);

} // namespace

ActionStatsRecord *__fastcall cTSPersonHookAdapters::ConstructActionStatsRecord(void *memory, void *,
                                                                                const ActionStatsSource *source)
{
    return ::new (memory) ActionStatsRecord(source);
}

ActionMotiveSnapshot *__fastcall cTSPersonHookAdapters::ConstructActionMotiveSnapshot(void *memory, void *,
                                                                                      ifaces::cITSPerson *person)
{
    return ::new (memory) ActionMotiveSnapshot(person);
}

void __fastcall cTSPersonHookAdapters::DestructActionStatsRecord(ActionStatsRecord *self, void *)
{
    self->~ActionStatsRecord();
}
