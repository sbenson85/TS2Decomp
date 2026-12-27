#include "sg/cAnimEventCB.h"

#include "ifaces/GscObjectTable.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h"

#pragma comment(linker, "/alternatename:_AN_cAnimEventCB_Constructor=??0cAnimEventCB@nTSSG@@QAE@XZ")

namespace nTSSG {

cAnimEventCB::cAnimEventCB() = default;

cAnimEventCB::~cAnimEventCB() = default;

cAnimEventCB *__cdecl cAnimEventCB::Create()
{
    return new cAnimEventCB;
}

bool cAnimEventCB::QueryInterface(uint32_t iid, void **out)
{
    if (iid != 1u && iid != cIAnimEventCB::kIid && iid != kClassId) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cAnimEventCB::AddRef()
{
    return ++mRefCount;
}

uint32_t cAnimEventCB::Release()
{
    if (mRefCount < 2) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

void cAnimEventCB::SetEventId(int16_t id)
{
    mObjectId = id;
}

void cAnimEventCB::SetFlags(uint32_t flags)
{
    mFlags = flags;
}

bool cAnimEventCB::Fire()
{
    if ((mFlags & 1u) != 0) {
        ifaces::GscObjectTable *const table = TSGlobals()->GetObjectTable();
        if (auto *const object = static_cast<ifaces::cTSObject *>(table->FindObject(mObjectId))) {
            object->MarkPlacementDirty();
        }
    }
    return true;
}

bool cAnimEventCB::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint32(kClassId);
    stream->SetUint32(1);
    stream->SetSint32(mObjectId);
    stream->SetUint32(mFlags);
    return true;
}

bool cAnimEventCB::Read(ifaces::cIGZIStream *stream)
{
    uint32_t classId = 0;
    uint32_t version = 0;
    int32_t objectId = 0;
    stream->GetUint32(&classId);
    stream->GetUint32(&version);
    stream->GetSint32(&objectId);
    mObjectId = static_cast<int16_t>(objectId);
    stream->GetUint32(&mFlags);
    return true;
}

cAnimEventCB *__fastcall cAnimEventCBAdapters::DeletingDestructor(cAnimEventCB *self, void *, uint32_t flags)
{
    self->cAnimEventCB::~cAnimEventCB();
    if ((flags & 1u) != 0) ::operator delete(self, sizeof(cAnimEventCB));
    return self;
}

bool __fastcall cAnimEventCBAdapters::QueryInterface(cAnimEventCB *self, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return self->cAnimEventCB::QueryInterface(iid, out);
}

bool __fastcall cAnimEventCBAdapters::Fire(cAnimEventCB *self, void *)
{
    [[msvc::forceinline_calls]] return self->cAnimEventCB::Fire();
}

bool __fastcall cAnimEventCBAdapters::Write(cAnimEventCB *self, void *, ifaces::cIGZOStream *stream)
{
    [[msvc::forceinline_calls]] return self->cAnimEventCB::Write(stream);
}

bool __fastcall cAnimEventCBAdapters::Read(cAnimEventCB *self, void *, ifaces::cIGZIStream *stream)
{
    [[msvc::forceinline_calls]] return self->cAnimEventCB::Read(stream);
}

} // namespace nTSSG
