#include "gz/cConnectionManager.h" // nGZEvent::cConnectionChangedEvent
#include "hook/hooks.h"
#include "misc/ClassesRound3.h"

namespace {

// Virtual members are hooked through qualified calls: a member pointer would name the vcall thunk.
using State = nTSSG::cDisplayListDynamicRenderStrategyState;

template <class T>
[[msvc::forceinline_calls]] bool __fastcall Query(T *self, void *, uint32_t iid, void **out)
{
    return self->T::QueryInterface(iid, out);
}

#define ADAPT(name, ret, T, method, params, args)                                                                      \
    [[msvc::forceinline_calls]] ret __fastcall name params { return self->T::method args; }

ADAPT(CompletionRelease, uint32_t, cCompletionObj, Release, (cCompletionObj * self, void *), ())
ADAPT(HitSemRelease, uint32_t, cHitSem, Release, (cHitSem * self, void *), ())
ADAPT(HitSemGetName, bool, cHitSem, GetName, (cHitSem * self, void *, cIGZString &out), (out))
ADAPT(HitSemDestruct, void, cHitSem, ~cHitSem, (cHitSem * self, void *), ())
ADAPT(LowLevelRelease, uint32_t, cRZFTPClientLowLevel, Release, (cRZFTPClientLowLevel * self, void *), ())
ADAPT(LowLevelDestroy, void, cRZFTPClientLowLevel, Destroy, (cRZFTPClientLowLevel * self, void *), ())
ADAPT(MotiveWrite, bool, cTSPersonMotiveInc, Write,
      (const cTSPersonMotiveInc *self, void *, ifaces::cIGZOStream *stream), (stream))
ADAPT(MotiveRead, bool, cTSPersonMotiveInc, Read, (cTSPersonMotiveInc * self, void *, ifaces::cIGZIStream *stream),
      (stream))
ADAPT(RecordWrite, bool, cTSPersonObjectRecord, Write,
      (const cTSPersonObjectRecord *self, void *, ifaces::cIGZOStream *stream), (stream))
ADAPT(RecordRead, bool, cTSPersonObjectRecord, Read,
      (cTSPersonObjectRecord * self, void *, ifaces::cIGZIStream *stream), (stream))
ADAPT(StateAddRef, uint32_t, State, AddRef, (State * self, void *), ())
ADAPT(StateRelease, uint32_t, State, Release, (State * self, void *), ())
ADAPT(ClientRelease, uint32_t, cRZFTPClient, Release, (cRZFTPClient * self, void *), ())
ADAPT(ClientDestroy, void, cRZFTPClient, Destroy, (cRZFTPClient * self, void *), ())
ADAPT(ImgAccept, bool, cTSImgFileFilter, Accept, (cTSImgFileFilter * self, void *, void *file), (file))
ADAPT(RoofXVertexCount, int32_t, nTSWorld::tRoofObject, XVertexCount, (const nTSWorld::tRoofObject *self, void *), ())
ADAPT(RoofYVertexCount, int32_t, nTSWorld::tRoofObject, YVertexCount, (const nTSWorld::tRoofObject *self, void *), ())
#undef ADAPT

const HookSpec kHooks[] = {
    {"AV_cTSTriple_F_vf0", 0x4311c0, 32, 0x21822346, reinterpret_cast<void *>(&cTSTripleAdapters::DeletingDestructor)},
    {"FUN_a03efff0", 0x3efff0, 32, 0x0ff598dc, MemberAddress<&nTSWorld::tRoofObject::GetMaxX>()},
    {"FUN_a03f0060", 0x3f0060, 32, 0x2ad84b64, MemberAddress<&nTSWorld::tRoofObject::GetMaxY>()},
    {"FUN_a03f00d0", 0x3f00d0, 32, 0xf12f4f0e, MemberAddress<&nTSWorld::tRoofObject::GetMinX>()},
    {"FUN_a03f0140", 0x3f0140, 32, 0xbf46efae, MemberAddress<&nTSWorld::tRoofObject::GetMinY>()},
    {"nTSWorld_tRoofObject_vf0", 0x3f3e00, 32, 0x00288549, reinterpret_cast<void *>(&RoofXVertexCount)},
    {"nTSWorld_tRoofObject_vf1", 0x3f3e40, 32, 0xe42ea654, reinterpret_cast<void *>(&RoofYVertexCount)},
    {"cCompletionObj_QueryInterface", 0xb2523a, 32, 0x77fb88b1, reinterpret_cast<void *>(&Query<cCompletionObj>)},
    {"cCompletionObj_Release", 0xb25272, 30, 0x64d3458c, reinterpret_cast<void *>(&CompletionRelease)},
    {"nGZEvent_cConnectionChangedEvent_vf0", 0x1aa749, 32, 0xd51dc729, reinterpret_cast<void *>(&nGZEvent::cConnectionChangedEventAdapters::DeletingDestructor)},
    {"FUN_a01aa6c4", 0x1aa6c4, 32, 0xe24d321f, reinterpret_cast<void *>(&nGZEvent::cConnectionChangedEventAdapters::Assign)},
    {"nGZEvent_cConnectionChangedEvent_vf3", 0x1aafc5, 6, 0x65b2d0dc, reinterpret_cast<void *>(&nGZEvent::cConnectionChangedEventAdapters::GetEventType)},
    {"nGZEvent_cConnectionChangedEvent_vf6", 0x1aaab0, 13, 0x7276aaf2, reinterpret_cast<void *>(&nGZEvent::cConnectionChangedEventAdapters::CloneInto)},
    {"FUN_a01aa5d2", 0x1aa5d2, 32, 0x2d752939, reinterpret_cast<void *>(&nGZEvent::cConnectionChangedEventAdapters::CopyConstruct)},
    {"cHitSem_QueryInterface", 0xb2e266, 32, 0xcb9d905f, reinterpret_cast<void *>(&Query<cHitSem>)},
    {"cHitSem_Release", 0xb2e3d0, 23, 0x902c77d8, reinterpret_cast<void *>(&HitSemRelease)},
    {"cHitSem_vf4", 0xb2d992, 22, 0x5daa5db3, reinterpret_cast<void *>(&HitSemGetName)},
    {"cHitSem_vf7", 0xb2d2ba, 31, 0x9ad7e0f2, reinterpret_cast<void *>(&ClassesRound3Adapters::HitSem)},
    {"FUN_a0b2d191", 0xb2d191, 21, 0x9321f515, reinterpret_cast<void *>(&HitSemDestruct)},
    {"cRZFTPClientLowLevel_Release", 0x997ea6, 21, 0xa8d13509, reinterpret_cast<void *>(&LowLevelRelease)},
    {"cRZFTPClientLowLevel_vf3", 0x994c3e, 32, 0xe325d112, reinterpret_cast<void *>(&ClassesRound3Adapters::LowLevel)},
    {"cRZFTPClientLowLevel_vf4", 0x99766b, 23, 0x69a0531e, reinterpret_cast<void *>(&LowLevelDestroy)},
    {"cTSPerson_cMotiveInc_vf0", 0x5243a0, 32, 0x5b0599ba, reinterpret_cast<void *>(&MotiveWrite)},
    {"cTSPerson_cMotiveInc_vf1", 0x51e8e0, 32, 0x34b2a4e0, reinterpret_cast<void *>(&MotiveRead)},
    {"cTSPerson_cObjectRecord_vf0", 0x5243f0, 32, 0x7ee76329, reinterpret_cast<void *>(&RecordWrite)},
    {"cTSPerson_cObjectRecord_vf1", 0x51e930, 32, 0xc8849a99, reinterpret_cast<void *>(&RecordRead)},
    {"nTSSG_cDisplayListDynamicRenderStrategyState_QueryInterface", 0x373d20, 32, 0x929707f2, reinterpret_cast<void *>(&Query<State>)},
    {"nTSSG_cDisplayListDynamicRenderStrategyState_AddRef", 0x370cc0, 8, 0x5f9189d0, reinterpret_cast<void *>(&StateAddRef)},
    {"nTSSG_cDisplayListDynamicRenderStrategyState_Release", 0x373d50, 23, 0x07a664d7, reinterpret_cast<void *>(&StateRelease)},
    {"nTSSG_cDisplayListDynamicRenderStrategyState_vf3", 0x36fbb0, 32, 0x6cfe2a92, reinterpret_cast<void *>(&ClassesRound3Adapters::State)},
    {"cRZFTPClient_QueryInterface", 0x997c9e, 32, 0x9224d5ef, reinterpret_cast<void *>(&Query<cRZFTPClient>)},
    {"cRZFTPClient_Release", 0x997e91, 21, 0x27b3a25e, reinterpret_cast<void *>(&ClientRelease)},
    {"cRZFTPClient_vf4", 0x994c1f, 31, 0x1d7ce103, reinterpret_cast<void *>(&ClassesRound3Adapters::Client)},
    {"cRZFTPClient_vf5", 0x997654, 23, 0xd4864f07, reinterpret_cast<void *>(&ClientDestroy)},
    // shared_vf bodies of cTSImgFileFilter only (its two anonymous-namespace copies; no other reference in the image)
    {"shared_vf_6f8f52", 0x6f8f52, 32, 0x955322e3, reinterpret_cast<void *>(&Query<cTSImgFileFilter>)},
    {"shared_vf_6f877e", 0x6f877e, 29, 0x1c738d89, reinterpret_cast<void *>(&ImgAccept)},
};
REGISTER_HOOKS(kHooks);

} // namespace
