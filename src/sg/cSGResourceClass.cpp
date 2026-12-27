// nGZSceneGraph::cSGResource as a whole class (lane OE). Layout, slots and the constructor decision: src/sg/cSGResource.h.
// Not named cSGResource.cpp: src/gz/cSGResource.cpp (the hook-shaped bodies) has that name, and two sources with one
// name in a target get collision object names that matchcheck can't find.
#include "sg/cSGResource.h"

#include "gz/cIGZFrameWork.h"
#include "game/vtable.h"
#include "gz/cSGResource.h"
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistResourceManager.h"
#include "ifaces/cIGZPersistWriter.h"
#include "rz/RZAutoRef.h"
#include "rz/Singleton_20ddfb.h" // RZFramework: the framework
#include "sg/SGLocalString.h"
#include "sg/SGResourceHelpers.h"
#include "rz/StringKeyParser.h"
#include "sg/cObjectGraphNodeImpl.h" // NewTypeName

#include <cstdint>

// 0xa3c270's hook target: our constructor's code (OE_cSGResource_Constructor, declared in cSGResource.h). C++ cannot take
// a constructor's address, so a C name stands for it and the linker resolves that name to the constructor's decorated one
// (a wrong decoration fails the link: the C name is then unresolved).
#pragma comment(linker, "/alternatename:_OE_cSGResource_Constructor=??0cSGResource@nGZSceneGraph@@QAE@XZ")

namespace nGZSceneGraph {

namespace {

constexpr uint32_t kResourceManagerService = 0x056b906e; // the framework's system service id
constexpr uint32_t kIidResourceManager = 0x656b8efc;    // cIGZPersistResourceManager

using SubBodies = cSGResourceSubobject;          // the hook-shaped bodies of src/gz/cSGResource.cpp
using HelperBodies = SGResourceHelpers::cSGSecondary; // and of src/sg/SGResourceHelpers.cpp

// The resource manager, the framework's system service, into `manager` (left null without a framework).
void AcquireManager(RZAutoRef *manager)
{
    if (cIGZFrameWork *framework = RZFramework())
        framework->GetSystemService(kResourceManagerService, kIidResourceManager, &manager->mObject);
}

// Releases a type record's name when Read ends, or once WriteResource has written it, normally or by unwinding (the
// original's EH state 0, entered once the record is read or made).
struct ReadTypeNameGuard {
    cPersistTypeInfo *info;
    ~ReadTypeNameGuard()
    {
        if (info->mName) info->mName->Release();
    }
};

// Releases the resource manager when its user leaves the scope, normally or by unwinding (the originals' EH states
// entered once the framework has answered: never around the lookup itself).
struct ManagerRelease {
    RZAutoRef *manager;
    ~ManagerRelease() { manager->ReleaseObject(); }
};

// Closes a string-pool cell on the way out (the original's cleanup after the name's Assign; Close is noexcept).
struct CellClose {
    ServiceCell *cell;
    ~CellClose() { cell->Close(); }
};

ifaces::cIGZPersistResourceManager *Manager(const RZAutoRef &manager)
{
    // The originals call the manager without a null check (the service is there from boot); so does this.
    return As<ifaces::cIGZPersistResourceManager>(manager.mObject);
}

} // namespace

// 0xa3c270: the base (0x9b5fd0), the vtables (the virtual base's through the vbptr, and the vtordisp, both the
// compiler's), the name empty (0x18bf80), no segment, both flags 0. The most-derived flag (ret 4) only says whether the
// vbptr is set here: the game's derived constructors set it and pass 0.
cSGResource::cSGResource() = default;

// 0xa3c2f0: the vtables back to cSGResource's, the segment released (cleared first; the original's second release
// check after that is dead), the name closed, then the base (0x9b6030).
cSGResource::~cSGResource()
{
    if (cIGZUnknown *segment = mSegment) {
        mSegment = nullptr;
        segment->Release();
    }
    mName.Close();
}

// 0xa3c4d0 (ret 8): a null out answers false. cISGResource and the three faces it derives from give the virtual base,
// counted through its own AddRef (slot 1, virtual); everything else is the base's (0x437e30).
bool cSGResource::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    switch (iid) {
    case cISGResource::kIid:
    case kIidReferent:
    case kIidPersistResource2:
    case kIidReferent2: {
        cISGResource *const face = this; // through the vbptr
        *out = face;
        face->AddRef();
        return true;
    }
    }
    return cGZPersistResource::QueryInterface(iid, out);
}

uint32_t cSGResource::AddRef() { return cGZPersistResource::AddRef(); }
uint32_t cSGResource::Release() { return cGZPersistResource::Release(); }

// 0xa3c540 (ret 4): the type-info record, the name's text into the name cell (interned, flag 1), the key flag set; then
// the resource manager (the framework's service) finds the segment holding this resource's key into mSegment, the old
// one released first. The record's name is released last.
void cSGResource::Read(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info;
    reader->ReadTypeInfo(&info);
    const ReadTypeNameGuard guard{&info}; // released last, also when a service below throws
    {
        nTSSG::SGLocalString text;
        reader->GetGZStr(&text.value);
        ServiceCell temp;
        mName.Assign(&temp.Open(text.Text(), 1)->mValue);
        temp.Close();
        mHasKey = 1;

        RZAutoRef manager{nullptr};
        AcquireManager(&manager);
        const ManagerRelease release{&manager}; // also when the old segment's release or the find throws
        if (cIGZUnknown *old = mSegment) {
            mSegment = nullptr;
            old->Release();
        }
        const cGZPersistResourceKey key = GetKey();
        Manager(manager)->FindSegmentWithKey(&key, reinterpret_cast<void **>(&mSegment));
    }
}

// 0xa3ce10 (hidden out): {"cSGResource" (a new counted cRZString), 0, version 2}.
cPersistTypeInfo cSGResource::GetTypeInfo()
{
    cPersistTypeInfo info;
    info.mName = NewTypeName("cSGResource");
    info.mTypeId = 0;
    info.mVersion = kVersion;
    return info;
}

uint32_t cSGResource::WriteResource(ifaces::cIGZPersistWriter *writer)
{
    // The record through 0xa3ce10 directly (not slot 4), then the name through slot 17 (virtual).
    {
        // Released also when the writer throws (the original's EH state 0 around the call).
        cPersistTypeInfo info = cSGResource::GetTypeInfo();
        const ReadTypeNameGuard guard{&info};
        writer->WriteTypeInfo(&info);
    }
    return writer->WriteRZCharStr(GetName());
}

void cSGResource::Write(ifaces::cIGZPersistWriter *writer) { WriteResource(writer); }

// The slots whose bodies are the hook-shaped ones (each on this + 0x30, as the game's thunks call them).
void *cSGResource::GetOwnerInfo() { return static_cast<HelperBodies *>(Secondary())->VirtualBaseIfObject(); }
cIGZPersistResource *cSGResource::GetPersistResourceConst()
{
    return static_cast<cGZPersistResource *>(static_cast<SubBodies *>(Secondary())->GetOwner());
}
cIGZPersistResource *cSGResource::GetPersistResource()
{
    return static_cast<cGZPersistResource *>(static_cast<SubBodies *>(Secondary())->GetOwner());
}
// 0xa3c720: this resource for index 0, else null.
cISGResource *cSGResource::GetSubResource(uint32_t index) { return index == 0 ? this : nullptr; }
int32_t cSGResource::CompareIdentity(cIGZUnknown *other) { return static_cast<SubBodies *>(Secondary())->CompareIdentity(other); }
bool cSGResource::SetSegment(cIGZUnknown *segment) { return static_cast<SubBodies *>(Secondary())->SetResource(segment); }
void cSGResource::SetFlag(uint8_t value) { static_cast<SubBodies *>(Secondary())->SetFlag(value); }
cGZPersistResourceKey *cSGResource::CopyKeyTo(cGZPersistResourceKey *out)
{
    return static_cast<cGZPersistResourceKey *>(static_cast<SubBodies *>(Secondary())->CopyKeyTo(out));
}
uint8_t cSGResource::GetFlag() { return static_cast<SubBodies *>(Secondary())->GetFlag(); }
uint32_t cSGResource::ForwardKey() { return static_cast<SubBodies *>(Secondary())->ForwardKey(); }

// ---- the submit slots: this resource's key with the resource manager ----

// The manager forgets this resource's key (slot 10), as the slots below do first when a key was set.
void cSGResource::ForgetKey()
{
    RZAutoRef manager{nullptr};
    AcquireManager(&manager);
    const ManagerRelease release{&manager}; // also when the key or the manager throws
    const cGZPersistResourceKey key = GetKey();
    Manager(manager)->ForgetResource(&key);
}

// The manager caches this resource under its key (slot 9); its byte answer is the slots' result.
uint8_t cSGResource::CacheWithKey()
{
    RZAutoRef manager{nullptr};
    AcquireManager(&manager);
    const ManagerRelease release{&manager};
    const cGZPersistResourceKey key = GetKey();
    return Manager(manager)->CacheResourceWithKey(&key, As<ifaces::cIGZPersistResource>(static_cast<cIGZPersistResource *>(this)));
}

// The name's text interned into the string pool (flag 1) and held by mName; the temporary cell closed after.
void cSGResource::AssignName(const char *name)
{
    ServiceCell temp;
    ServiceCell *const opened = temp.Open(name, 1);
    const CellClose close{&temp};
    mName.Assign(&opened->mValue);
}

// The key the name spells (StringKeyParser::ParseKey), with the type info's preset (slot 4's mTypeId) as its type. The
// type info's name is released once the key is parsed, also when the name or the parser throws.
cGZPersistResourceKey cSGResource::NameKey()
{
    StringKeyParser::Result res{};
    cPersistTypeInfo info = GetTypeInfo();
    {
        const ReadTypeNameGuard guard{&info};
        StringKeyParser::ParseKey(&res, GetName(), info.mTypeId, nullptr);
    }
    return {res.value, res.id, res.hash24, res.crc32};
}

// 0xa3c790: nothing without a key (0); with the flag clear, nothing more (1). Otherwise the flag is cleared and the
// manager saves this resource under its key into the segment (slot 14), its answer the result.
uint8_t cSGResource::SubmitKeyToService()
{
    if (!mHasKey) return 0;
    if (!GetFlag()) return 1;
    mFlag = 0;

    RZAutoRef manager{nullptr};
    AcquireManager(&manager);
    const ManagerRelease release{&manager};
    const cGZPersistResourceKey key = GetKey();
    return Manager(manager)->SaveResourceTo(As<ifaces::cIGZPersistResource>(static_cast<cIGZPersistResource *>(this)),
                                            &key, As<ifaces::cIGZPersistDBSegment>(mSegment));
}

// 0xa3c890: a fresh key in a new group and instance. The old key forgotten (when set), the name emptied, the type
// info's preset as the type, then the group and instance; the key is set, and the manager caches it.
uint8_t cSGResource::ResetAndSubmit(uint32_t group, uint32_t instance)
{
    if (mHasKey) ForgetKey();
    mName.Reset();
    {
        cPersistTypeInfo info = GetTypeInfo();
        const ReadTypeNameGuard guard{&info}; // the original's state 1: released also when SetType throws
        SetType(info.mTypeId);
    }
    SetGroup(group);
    SetInstance(instance);
    mHasKey = 1;
    return CacheWithKey();
}

// 0xa3ca00: the old key forgotten (when set), the name assigned and the segment set. The key is valid once the name
// is; without a valid name or a segment the result is 0. Otherwise the key is the name's, in `group`, and cached.
uint8_t cSGResource::OpenAssignAndSubmit(const char *name, uint32_t group, cIGZUnknown *segment)
{
    if (mHasKey) ForgetKey();
    AssignName(name);
    SetSegment(segment);
    mHasKey = mName.mValue != kNoName;
    if (!mHasKey || !segment) return 0;
    SetKey(NameKey());
    SetGroup(group);
    return CacheWithKey();
}

// 0xa3cbf0: as OpenAssignAndSubmit keeping the parsed key's group, except that the name and segment are set before
// the old key is forgotten.
uint8_t cSGResource::AssignAndSubmit(const char *name, cIGZUnknown *segment)
{
    AssignName(name);
    SetSegment(segment);
    if (mHasKey) ForgetKey();
    mHasKey = mName.mValue != kNoName;
    if (!mHasKey || !segment) return 0;
    SetKey(NameKey());
    return CacheWithKey();
}

// Slot 17 (0xa3c4b0: the name cell's text from the string pool); 20 / 21 are folded with other classes' (0x9e8850 the
// dword at this - 12, 0x9d9570 the byte at this - 8).
const char *cSGResource::GetName() { return mName.GetText(); }
cIGZUnknown *cSGResource::GetSegment() { return mSegment; }
uint8_t cSGResource::HasKey() { return mHasKey; }

// ---- the RVA hooks' entry points ----

void __fastcall cSGResourceAdapters::Destruct(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->cSGResource::~cSGResource();
}

bool __fastcall cSGResourceAdapters::QueryInterface(Self *self, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return self->cSGResource::QueryInterface(iid, out);
}

void __fastcall cSGResourceAdapters::Read(void *face, void *, ifaces::cIGZPersistReader *reader)
{
    [[msvc::forceinline_calls]] Owner(face)->cSGResource::Read(reader);
}

uint32_t __fastcall cSGResourceAdapters::Write(void *face, void *, ifaces::cIGZPersistWriter *writer)
{
    [[msvc::forceinline_calls]] return Owner(face)->cSGResource::WriteResource(writer);
}

uint8_t cSGResourceFace::SubmitKeyToService()
{
    [[msvc::forceinline_calls]] return cSGResourceAdapters::Owner(this)->cSGResource::SubmitKeyToService();
}

uint8_t cSGResourceFace::ResetAndSubmit(uint32_t group, uint32_t instance)
{
    [[msvc::forceinline_calls]] return cSGResourceAdapters::Owner(this)->cSGResource::ResetAndSubmit(group, instance);
}

uint8_t cSGResourceFace::OpenAssignAndSubmit(const char *name, uint32_t group, cIGZUnknown *segment)
{
    [[msvc::forceinline_calls]] return cSGResourceAdapters::Owner(this)->cSGResource::OpenAssignAndSubmit(name, group,
                                                                                                         segment);
}

uint8_t cSGResourceFace::AssignAndSubmit(const char *name, cIGZUnknown *segment)
{
    [[msvc::forceinline_calls]] return cSGResourceAdapters::Owner(this)->cSGResource::AssignAndSubmit(name, segment);
}

} // namespace nGZSceneGraph
