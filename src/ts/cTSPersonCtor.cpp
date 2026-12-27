// cTSPerson: its constructor 0x510c50 and destructor 0x511990, the deleting destructor 0x512090 of the +8 face, and the slots
// that only pass a call on: the cITSPerson face's 0..9 and the ones whose bodies are in src/simantics.
//
// Field map and layout: src/ts/cTSPerson.h; the starting values of the fields are their initialisers there. The object keeps
// itself alive while it has them: the motives and the learned behaviours each count a reference to the person. OnDetach and
// ShouldSkipReset (cTSPersonSlice4.cpp) let go of what the search state holds before that.
#include "ts/cTSPerson.h"

#include "app/AppInit.h"
#include "gz/cIGZCOM.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cITSMotives.h"
#include "ifaces/cITSPerson.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "simantics/PrimDispatch.h"
#include "simantics/cTSInteraction.h"
#include "ts/cTSLearnedBehavior.h"
#include "ts/cTSMotives.h"
#include "ts/cTSRoutingObjectAggregate.h"

#include <cstdint>
#include <iterator>
#include <memory>
#include <new>

// The option mask the person code tests (cTSPersonSlice5.cpp: bit 2 the linked Sim row and the autonomy bias, bit 0x80 the
// rank scale), and whether a person has fetched it yet.
TS2_OWNED_STATIC(uint32_t, 1014408);
TS2_OWNED_STATIC(uint8_t, 10dac28);

namespace {

// The first person made fetches the option mask for all of them.
void FetchOptionMaskOnce()
{
    if (ts2_rva_10dac28) return;
    ts2_rva_1014408 = appinit::GetOptionMask();
    ts2_rva_10dac28 = 1;
}

void CreateInteraction(cRZAutoRefCount<cITSInteraction> &interaction)
{
    GZCOM()->GetClassObject(cTSInteraction::kClassId, cTSInteraction::kInterfaceId, interaction.AsPPVoid());
}

} // namespace

// ---- Construction and destruction ----

cTSPersonITS::cTSPersonITS() = default;
cTSPersonITS::~cTSPersonITS() = default;

PersonMotiveIncs::~PersonMotiveIncs()
{
    if (mFirst) std::allocator<MotiveInc>().deallocate(mFirst, static_cast<size_t>(mEnd - mFirst));
}

cTSPerson::cTSPerson(cITSObjectSelector *selector, ObjectRegistry *registry) : cTSObject(selector, registry)
{
    CreateInteraction(mITS.mCurrentInteraction);
    CreateInteraction(mITS.mPreviousInteraction);

    ifaces::cITSPerson *const face = As<ifaces::cITSPerson>(&mITS);
    mITS.mMotives = As<ifaces::cITSMotives>(static_cast<cITSMotives *>(new cTSMotives));
    mITS.mMotives->SetPerson(face);

    for (uint16_t &word : mITS.mPersonData) word = 0;

    FetchOptionMaskOnce();

    cRZAutoRefCount<cITSRoutingObjectAggregate> routing;
    GZCOM()->GetClassObject(cTSRoutingObjectAggregate::kClassId, cITSRoutingObjectAggregate::kIid, routing.AsPPVoid());
    cTSObject::AddComponent(cTSRoutingObjectAggregate::kClassId, routing.Get());
    routing->SetEdithObject(static_cast<cIEdithObject *>(this));

    mITS.mLearnedBehaviors = new cTSLearnedBehaviors;
    mITS.mLearnedBehaviors->SetTarget(&mITS);
}

// 0x511990. The members release what they hold, in reverse declaration order: the interactions, the motives and the
// learned behaviours drop their references, the containers free their nodes. Nothing else runs.
cTSPerson::~cTSPerson() noexcept {}

// ---- cIGZUnknown and the tree sim face's calls into src/simantics ----

uint32_t cTSPerson::AddRef() { return cTSObject::AddRef(); }
uint32_t cTSPerson::Release() { return cTSObject::Release(); }

void cTSPerson::InitializeObject(uint32_t argument)
{
    reinterpret_cast<PrimPersonObject *>(this)->InitializePerson(argument);
}

uint8_t cTSPerson::RunPrimitive(void *frame, void *node, int32_t *result)
{
    return reinterpret_cast<PrimDispatchPerson *>(this)->Dispatch(frame, node, result);
}

uint16_t cTSPerson::ReadOperand(uint32_t kind, uint32_t id, void *dest, void *floatDest, void *zeroed, uint32_t clearFlag,
                                uint32_t unused)
{
    return static_cast<uint16_t>(reinterpret_cast<PersonOperandSource *>(static_cast<cEdithObject *>(this))
                                     ->Read(static_cast<int32_t>(kind), id, static_cast<SimDataRef *>(dest),
                                            static_cast<uint32_t *>(floatDest), static_cast<uint32_t *>(zeroed), clearFlag,
                                            unused));
}

uint32_t cTSPerson::SetMotiveDelta(void *frame, const PrimParamView *param)
{
    return reinterpret_cast<PrimPersonObject *>(this)->Prim1D(frame, param);
}

uint32_t cTSPerson::TestInteractingWith(void *frame, const PrimParamView *param)
{
    return reinterpret_cast<PrimPersonObject *>(this)->Prim25(frame, param);
}

// ---- What a person does not do ----

void cTSPerson::SetWalkPending(uint8_t /*pending*/) {}
void cTSPerson::PlaceFootprintRects() {}
uint8_t cTSPerson::UnplaceFootprintRects() { return 0; }

// ---- The cITSPerson face: the person's own slots ----

bool cTSPersonITS::QueryInterface(uint32_t iid, void **out) { return Person()->QueryInterface(iid, out); }
uint32_t cTSPersonITS::AddRef() { return Person()->AddRef(); }
uint32_t cTSPersonITS::Release() { return Person()->Release(); }
bool cTSPersonITS::Write(ifaces::cIGZOStream *stream) { return Person()->Write(stream); }
bool cTSPersonITS::Read(ifaces::cIGZIStream *stream) { return Person()->Read(stream); }
uint32_t cTSPersonITS::GetGZCLSID() { return Person()->GetGZCLSID(); }
cTSPerson *cTSPersonITS::UnidentifiedSlot6() { return Person(); }
cTSPerson *cTSPersonITS::GetPersonObject() { return Person(); }
cTSPerson *cTSPersonITS::GetSimObject() { return Person(); }
cITSTreeSim *cTSPersonITS::GetTreeSim() { return Person()->GetTreeSim(); }

// ---- Hook entry points ----

cTSPerson *__fastcall cTSPersonHookAdapters::Construct(void *memory, void *, cITSObjectSelector *selector,
                                                       ObjectRegistry *registry)
{
    return ::new (memory) cTSPerson(selector, registry);
}

void __fastcall cTSPersonHookAdapters::Destruct(cTSPerson *self, void *)
{
    self->cTSPerson::~cTSPerson();
}

cTSPerson *__fastcall cTSPersonHookAdapters::DeletingDestructor(cTSPerson *self, void *, uint32_t flags)
{
    self->cTSPerson::~cTSPerson();
    if (flags & 1) ::operator delete(self, sizeof(cTSPerson));
    return self;
}
