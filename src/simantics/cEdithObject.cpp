#include "simantics/cEdithObject.h"

#include "sg/cObject.h"
#include "simantics/ServiceRefVector.h"

#include <algorithm>
#include <new>

// The messages below run over the components by index, with the size read again after every call: a component may add or
// remove components, itself included, while it is told something.

cEdithObject::cEdithObject() = default;
cEdithObject::~cEdithObject() noexcept = default;

bool cEdithObject::QueryInterface(uint32_t iid, void **out)
{
    if (iid != kIidEdithObject) return cTSTreeSim::QueryInterface(iid, out);
    *out = static_cast<cIEdithObject *>(this);
    AddRef();
    return true;
}

void cEdithObject::Detach()
{
    mComponents.clear();
    cTSTreeSim::Detach();
}

uint8_t cEdithObject::RunEdithNode(cTSTreeStackElem *frame, ifaces::cTSBehaviorNode *node, int32_t *result)
{
    uint8_t handled = 0;
    for (size_t i = 0; i < mComponents.size(); ++i)
        handled |= mComponents[i].mObject->RunPrimitive(frame, node, result);
    return handled;
}

void cEdithObject::AfterEdithNode(cTSTreeStackElem *frame, ifaces::cTSBehaviorNode *node)
{
    for (size_t i = 0; i < mComponents.size(); ++i) mComponents[i].mObject->AfterPrimitive(frame, node);
}

void cEdithObject::UnidentifiedSlot40()
{
    for (size_t i = 0; i < mComponents.size(); ++i) mComponents[i].mObject->UnidentifiedAggregateSlot17();
}

void cEdithObject::OnTreeSimInitialized()
{
    for (size_t i = 0; i < mComponents.size(); ++i) mComponents[i].mObject->SetOwnerFlags();
}

void cEdithObject::DetachComponents()
{
    for (size_t i = 0; i < mComponents.size(); ++i) mComponents[i].mObject->Detach();
}

uint8_t cEdithObject::ShouldComponentsSkipReset(uint32_t flag)
{
    uint8_t skip = 0;
    for (size_t i = 0; i < mComponents.size(); ++i) skip |= mComponents[i].mObject->PlaceAndApply(flag);
    return skip;
}

void cEdithObject::LoadOrQueueComponentModels()
{
    for (size_t i = 0; i < mComponents.size(); ++i) mComponents[i].mObject->LoadOrQueueModel();
}

uint8_t cEdithObject::ObjectRemoved(uint32_t unused)
{
    uint8_t answered = 0;
    for (size_t i = 0; i < mComponents.size(); ++i) answered |= mComponents[i].mObject->ObjectRemoved(unused);
    return answered;
}

void cEdithObject::OnComponentsPhaseAdvance(uint32_t phase)
{
    for (size_t i = 0; i < mComponents.size(); ++i) mComponents[i].mObject->Activate(phase);
}

void cEdithObject::UnidentifiedSlot47()
{
    for (size_t i = 0; i < mComponents.size(); ++i) mComponents[i].mObject->UnidentifiedAggregateSlot13();
}

void cEdithObject::LoadFromFileRef(cITSObjectFileRef *fileRef)
{
    for (size_t i = 0; i < mComponents.size(); ++i) mComponents[i].mObject->LoadFromFileRef(fileRef);
}

void cEdithObject::SaveComponentsToFileRef(cITSObjectFileRef *fileRef)
{
    for (size_t i = 0; i < mComponents.size(); ++i) mComponents[i].mObject->SaveToFileRef(fileRef);
}

// --- the cIEdithObject face ---------------------------------------------------------------------------------------------

bool cEdithObject::AddComponent(uint32_t id, cIEdithObjectAggregate *object)
{
    for (const Component &component : mComponents)
        if (component.mId == id) return false;
    mComponents.push_back({id, cRZAutoRefCount<cIEdithObjectAggregate>(object)});
    return true;
}

bool cEdithObject::QueryComponent(uint32_t id, uint32_t iid, void **out)
{
    for (const Component &component : mComponents)
        if (component.mId == id) return component.mObject->QueryInterface(iid, out);
    return false;
}

bool cEdithObject::QueryComponents(uint32_t iid, void **out)
{
    for (const Component &component : mComponents)
        if (component.mObject->QueryInterface(iid, out)) return true;
    return false;
}

bool cEdithObject::RemoveComponent(cIEdithObjectAggregate *object)
{
    const auto found = std::find_if(mComponents.begin(), mComponents.end(), [object](const Component &component) {
        return component.mObject.Get() == object;
    });
    if (found == mComponents.end()) return false;
    mComponents.erase(found);
    return true;
}

bool cEdithObject::RemoveComponentById(uint32_t id)
{
    const auto found = std::find_if(mComponents.begin(), mComponents.end(),
                                    [id](const Component &component) { return component.mId == id; });
    if (found == mComponents.end()) return false;
    mComponents.erase(found);
    return true;
}

bool cEdithObject::VisitComponents(cIEdithComponentVisitor *visitor, uint32_t first, uint32_t second)
{
    for (size_t i = 0; i < mComponents.size(); ++i) visitor->Visit(mComponents[i].mObject.Get(), first, second);
    return true;
}

bool cEdithObject::CollectHelpers(ServiceRefVector *list)
{
    list->Reserve(static_cast<uint32_t>(mComponents.size()));
    for (size_t i = 0; i < mComponents.size(); ++i) list->PushBack(mComponents[i].mObject.Get());
    return true;
}

void cEdithObject::OnRunStarting(uint32_t actor)
{
    for (size_t i = 0; i < mComponents.size(); ++i) mComponents[i].mObject->UpdateRequests(actor);
}

void cEdithObject::OnResetMain()
{
    for (size_t i = 0; i < mComponents.size(); ++i) mComponents[i].mObject->EnsureLoaded();
}

void cEdithObject::OnResetComplete()
{
    for (size_t i = 0; i < mComponents.size(); ++i) mComponents[i].mObject->UnidentifiedAggregateSlot10();
}

// --- entry points of the hook table -------------------------------------------------------------------------------------

cEdithObject *__fastcall cEdithObjectAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cEdithObject::~cEdithObject();
    if (flags & 1) ::operator delete(self, sizeof(cEdithObject));
    return self;
}

bool __fastcall cEdithObjectAdapters::QueryInterface(Self *self, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return self->cEdithObject::QueryInterface(iid, out);
}

uint32_t __fastcall cEdithObjectAdapters::AddRef(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->cEdithObject::AddRef();
}

uint32_t __fastcall cEdithObjectAdapters::Release(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->cEdithObject::Release();
}

void __fastcall cEdithObjectAdapters::Detach(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->cEdithObject::Detach();
}

uint8_t __fastcall cEdithObjectAdapters::RunEdithNode(Self *self, void *, cTSTreeStackElem *frame,
                                                      ifaces::cTSBehaviorNode *node, int32_t *result)
{
    [[msvc::forceinline_calls]] return self->cEdithObject::RunEdithNode(frame, node, result);
}

void __fastcall cEdithObjectAdapters::AfterEdithNode(Self *self, void *, cTSTreeStackElem *frame,
                                                     ifaces::cTSBehaviorNode *node)
{
    [[msvc::forceinline_calls]] self->cEdithObject::AfterEdithNode(frame, node);
}

void __fastcall cEdithObjectAdapters::UnidentifiedSlot40(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->cEdithObject::UnidentifiedSlot40();
}

void __fastcall cEdithObjectAdapters::OnTreeSimInitialized(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->cEdithObject::OnTreeSimInitialized();
}

void __fastcall cEdithObjectAdapters::DetachComponents(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->cEdithObject::DetachComponents();
}

uint8_t __fastcall cEdithObjectAdapters::ShouldSkipReset(Self *self, void *, uint32_t flag)
{
    [[msvc::forceinline_calls]] return self->cEdithObject::ShouldComponentsSkipReset(flag);
}

void __fastcall cEdithObjectAdapters::LoadOrQueueModel(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->cEdithObject::LoadOrQueueComponentModels();
}

uint8_t __fastcall cEdithObjectAdapters::ObjectRemoved(Self *self, void *, uint32_t unused)
{
    [[msvc::forceinline_calls]] return self->cEdithObject::ObjectRemoved(unused);
}

void __fastcall cEdithObjectAdapters::OnPhaseAdvance(Self *self, void *, uint32_t phase)
{
    [[msvc::forceinline_calls]] self->cEdithObject::OnComponentsPhaseAdvance(phase);
}

void __fastcall cEdithObjectAdapters::UnidentifiedSlot47(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->cEdithObject::UnidentifiedSlot47();
}

void __fastcall cEdithObjectAdapters::LoadFromFileRef(Self *self, void *, cITSObjectFileRef *fileRef)
{
    [[msvc::forceinline_calls]] self->cEdithObject::LoadFromFileRef(fileRef);
}

void __fastcall cEdithObjectAdapters::SaveToFileRef(Self *self, void *, cITSObjectFileRef *fileRef)
{
    [[msvc::forceinline_calls]] self->cEdithObject::SaveComponentsToFileRef(fileRef);
}

bool __fastcall cEdithObjectAdapters::AddComponent(Face *face, void *, uint32_t id, cIEdithObjectAggregate *object)
{
    [[msvc::forceinline_calls]] return static_cast<cEdithObject *>(face)->cEdithObject::AddComponent(id, object);
}

bool __fastcall cEdithObjectAdapters::QueryComponent(Face *face, void *, uint32_t id, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return static_cast<cEdithObject *>(face)->cEdithObject::QueryComponent(id, iid, out);
}

bool __fastcall cEdithObjectAdapters::QueryComponents(Face *face, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return static_cast<cEdithObject *>(face)->cEdithObject::QueryComponents(iid, out);
}

bool __fastcall cEdithObjectAdapters::RemoveComponent(Face *face, void *, cIEdithObjectAggregate *object)
{
    [[msvc::forceinline_calls]] return static_cast<cEdithObject *>(face)->cEdithObject::RemoveComponent(object);
}

bool __fastcall cEdithObjectAdapters::RemoveComponentById(Face *face, void *, uint32_t id)
{
    [[msvc::forceinline_calls]] return static_cast<cEdithObject *>(face)->cEdithObject::RemoveComponentById(id);
}

bool __fastcall cEdithObjectAdapters::VisitComponents(Face *face, void *, cIEdithComponentVisitor *visitor,
                                                      uint32_t first, uint32_t second)
{
    [[msvc::forceinline_calls]] return static_cast<cEdithObject *>(face)->cEdithObject::VisitComponents(visitor,
                                                                                                        first, second);
}

bool __fastcall cEdithObjectAdapters::CollectHelpers(Face *face, void *, ServiceRefVector *list)
{
    [[msvc::forceinline_calls]] return static_cast<cEdithObject *>(face)->cEdithObject::CollectHelpers(list);
}

void __fastcall cEdithObjectAdapters::OnRunStarting(Face *face, void *, uint32_t actor)
{
    [[msvc::forceinline_calls]] static_cast<cEdithObject *>(face)->cEdithObject::OnRunStarting(actor);
}

void __fastcall cEdithObjectAdapters::OnResetMain(Face *face, void *)
{
    [[msvc::forceinline_calls]] static_cast<cEdithObject *>(face)->cEdithObject::OnResetMain();
}

void __fastcall cEdithObjectAdapters::OnResetComplete(Face *face, void *)
{
    [[msvc::forceinline_calls]] static_cast<cEdithObject *>(face)->cEdithObject::OnResetComplete();
}
