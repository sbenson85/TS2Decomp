#include "gz/cGZBufferResourceFactory.h"

#include "game/import_slots.h"
#include "game/vtable.h"
#include "gz/cGZBufferResource.h"
#include "gz/cGZDBRecordBitmapRes.h"
#include "gz/cGZDBSDFRecord.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "gz/cIGZPersistResource.h"

#include <new>

#pragma comment(linker, "/alternatename:_ts2_cGZBufferResourceFactory_vftable=??_7cGZBufferResourceFactory@@6BcGZPersistResourceFactory@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZBufferResourceFactory_factory_vftable=??_7cGZBufferResourceFactory@@6BcIGZBufferResourceFactory@@@")

namespace {

using Self = cGZBufferResourceFactory;
using Face = cIGZBufferResourceFactory;
using GetModuleHandleFn = HMODULE(WINAPI *)(LPCSTR);

constexpr uint32_t kFileModeRead = 1;
constexpr uint32_t kFileModeCreate = 3;

} // namespace

Self::cGZBufferResourceFactory()
{
    mWriteFormatStack.push_back(kDefaultWriteFormat);
}

Self::~cGZBufferResourceFactory() = default;

cGZPersistResourceFactory *__cdecl cGZBufferResourceFactory::Create() { return new cGZBufferResourceFactory; }

bool Self::QueryInterface(uint32_t riid, void **out)
{
    if (riid == cIGZBufferResourceFactory::kIid) {
        *out = static_cast<cIGZBufferResourceFactory *>(this);
        AddRef();
        return true;
    }
    return cGZPersistResourceFactory::QueryInterface(riid, out);
}

bool Self::CreateResource(uint32_t type, uint32_t riid, void **out)
{
    if (type != kResourceType) return false;
    auto *const resource = new (std::nothrow) cGZBufferResource();
    if (resource == nullptr) return false;
    resource->cGZPersistResource::AddRef();
    const bool ok = resource->cGZBufferResource::QueryInterface(riid, out);
    resource->cGZPersistResource::Release();
    return ok;
}

bool Self::ReadRecord(cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record)
{
    bool ok = false;
    // PersistResourceFactory callers pass a cIGZPersistResource* through the base cIGZUnknown* slot signature.
    auto *const persist = static_cast<cIGZPersistResource *>(resource);
    if (persist->GetType() == kResourceType) {
        void *iface = nullptr;
        if (persist->QueryInterface(cIGZBufferResource::kIid, &iface)) {
            auto *const bufRes = static_cast<cIGZBufferResource *>(iface);
            ok = bufRes->Read(As<cIGZPersistDBSerialRecord>(record), &mColorType);
            bufRes->Release();
        }
    }
    return ok;
}

bool Self::WriteRecord(cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record)
{
    bool ok = false;
    // PersistResourceFactory callers pass a cIGZPersistResource* through the base cIGZUnknown* slot signature.
    auto *const persist = static_cast<cIGZPersistResource *>(resource);
    if (persist->GetType() == kResourceType) {
        void *iface = nullptr;
        if (persist->QueryInterface(cIGZBufferResource::kIid, &iface)) {
            auto *const bufRes = static_cast<cIGZBufferResource *>(iface);
            const uint32_t format = GetWriteFormat();
            ok = bufRes->Write(As<cIGZPersistDBSerialRecord>(record), format);
            bufRes->Release();
        }
    }
    return ok;
}

bool Self::ReadBufferFromFile(const cIGZString *path, cIGZBuffer **out, uint32_t, const cGZColorType *colorType, uint32_t)
{
    const cGZPersistResourceKey emptyKey{};
    cGZDBSDFRecord record(nullptr);
    record.cGZDBSDFRecord::AddRef();
    if (!record.cGZDBSDFRecord::OpenFile(&emptyKey, path, kFileModeRead)) return false;

    cGZBufferResource resource;
    resource.cGZPersistResource::AddRef();
    bool ok = resource.cGZBufferResource::Read(&record, colorType);
    if (ok) ok = resource.cGZBufferResource::GetBuffer(out);
    record.cGZPersistDBRecord::Close();
    return ok;
}

bool Self::WriteBufferToFile(const cIGZString *path, cIGZBuffer *buffer)
{
    if (buffer == nullptr) return false;
    const cGZPersistResourceKey emptyKey{};
    cGZDBSDFRecord record(nullptr);
    record.cGZDBSDFRecord::AddRef();
    if (!record.cGZDBSDFRecord::OpenFile(&emptyKey, path, kFileModeCreate)) return false;

    cGZBufferResource resource;
    resource.cGZPersistResource::AddRef();
    resource.cGZBufferResource::SetBuffer(buffer);
    const uint32_t format = GetWriteFormat();
    const bool ok = resource.cGZBufferResource::Write(&record, format);
    record.cGZPersistDBRecord::Close();
    return ok;
}

bool Self::ReadBufferFromBitmapResource(HMODULE module, uint32_t resourceId, cIGZBuffer **out)
{
    cGZDBRecordBitmapRes record;
    if (!record.cGZDBRecordBitmapRes::OpenBitmapResource(module, resourceId)) return false;

    cGZBufferResource resource;
    resource.cGZPersistResource::AddRef();
    const bool ok = resource.cGZBufferResource::Read(&record, &mColorType);
    // Original discards GetBuffer's return value here and returns Read's result.
    if (ok) resource.cGZBufferResource::GetBuffer(out);
    return ok;
}

bool Self::ReadBufferFromModuleBitmapResource(uint32_t resourceId, cIGZBuffer **out, uint32_t,
                                              const cGZColorType *colorType, uint32_t)
{
    cGZDBRecordBitmapRes record;
    HMODULE const module = ImportSlot<GetModuleHandleFn, &ts2_rva_d9a114>()(nullptr);
    if (!record.cGZDBRecordBitmapRes::OpenBitmapResource(module, resourceId)) return false;

    cGZBufferResource resource;
    resource.cGZPersistResource::AddRef();
    const bool ok = resource.cGZBufferResource::Read(&record, colorType);
    // Original discards GetBuffer's return value here and returns Read's result.
    if (ok) resource.cGZBufferResource::GetBuffer(out);
    return ok;
}

bool Self::ReadBufferFromRecord(cIGZBuffer **out, cIGZPersistDBSerialRecord *record, uint32_t)
{
    cGZBufferResource resource;
    resource.cGZPersistResource::AddRef();
    const bool ok = resource.cGZBufferResource::Read(record, &mColorType);
    // Original discards GetBuffer's return value here and returns Read's result.
    if (ok) resource.cGZBufferResource::GetBuffer(out);
    return ok;
}

bool Self::WriteBufferToRecord(cIGZBuffer *buffer, cIGZPersistDBSerialRecord *record)
{
    if (buffer == nullptr || record == nullptr) return false;
    cGZBufferResource resource;
    resource.cGZPersistResource::AddRef();
    resource.cGZBufferResource::SetBuffer(buffer);
    const uint32_t format = GetWriteFormat();
    return resource.cGZBufferResource::Write(record, format);
}

void Self::SetColorType(const cGZColorType &colorType)
{
    mColorType = colorType;
}

bool Self::PushWriteFormat(uint32_t format)
{
    mWriteFormatStack.push_back(format);
    return true;
}

bool Self::PopWriteFormat()
{
    if (mWriteFormatStack.size() < 2) return false;
    mWriteFormatStack.pop_back();
    return true;
}

uint32_t Self::GetWriteFormat()
{
    if (mWriteFormatStack.empty()) return kDefaultWriteFormat;
    return mWriteFormatStack.back();
}

// ---- RVA hook adapters ----

using Adapters = cGZBufferResourceFactoryAdapters;

Adapters::Self *__fastcall Adapters::Construct(void *memory, void *)
{
    return ::new (memory) Self;
}

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::QueryInterface(riid, out);
}

Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

bool __fastcall Adapters::CreateResource(Self *self, void *, uint32_t type, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::CreateResource(type, riid, out);
}

bool __fastcall Adapters::ReadRecord(Self *self, void *, cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record)
{
    [[msvc::forceinline_calls]] return self->Self::ReadRecord(resource, record);
}

bool __fastcall Adapters::WriteRecord(Self *self, void *, cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record)
{
    [[msvc::forceinline_calls]] return self->Self::WriteRecord(resource, record);
}

bool __fastcall Adapters::ReadBufferFromFile(Face *face, void *, const cIGZString *path, cIGZBuffer **out, uint32_t unused3,
                                             const cGZColorType *colorType, uint32_t unused5)
{
    [[msvc::forceinline_calls]] return static_cast<Self &>(*face).Self::ReadBufferFromFile(path, out, unused3, colorType,
                                                                                           unused5);
}

bool __fastcall Adapters::WriteBufferToFile(Face *face, void *, const cIGZString *path, cIGZBuffer *buffer)
{
    [[msvc::forceinline_calls]] return static_cast<Self &>(*face).Self::WriteBufferToFile(path, buffer);
}

bool __fastcall Adapters::ReadBufferFromBitmapResource(Face *face, void *, HMODULE module, uint32_t resourceId,
                                                       cIGZBuffer **out)
{
    [[msvc::forceinline_calls]] return static_cast<Self &>(*face).Self::ReadBufferFromBitmapResource(module, resourceId, out);
}

bool __fastcall Adapters::ReadBufferFromModuleBitmapResource(Face *face, void *, uint32_t resourceId, cIGZBuffer **out,
                                                             uint32_t unused3, const cGZColorType *colorType,
                                                             uint32_t unused5)
{
    [[msvc::forceinline_calls]] return static_cast<Self &>(*face).Self::ReadBufferFromModuleBitmapResource(
        resourceId, out, unused3, colorType, unused5);
}

bool __fastcall Adapters::ReadBufferFromRecord(Face *face, void *, cIGZBuffer **out, cIGZPersistDBSerialRecord *record,
                                               uint32_t unused3)
{
    [[msvc::forceinline_calls]] return static_cast<Self &>(*face).Self::ReadBufferFromRecord(out, record, unused3);
}

bool __fastcall Adapters::WriteBufferToRecord(Face *face, void *, cIGZBuffer *buffer, cIGZPersistDBSerialRecord *record)
{
    [[msvc::forceinline_calls]] return static_cast<Self &>(*face).Self::WriteBufferToRecord(buffer, record);
}

void __fastcall Adapters::SetColorType(Face *face, void *, const cGZColorType &colorType)
{
    [[msvc::forceinline_calls]] static_cast<Self &>(*face).Self::SetColorType(colorType);
}

bool __fastcall Adapters::PushWriteFormat(Face *face, void *, uint32_t format)
{
    [[msvc::forceinline_calls]] return static_cast<Self &>(*face).Self::PushWriteFormat(format);
}

bool __fastcall Adapters::PopWriteFormat(Face *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self &>(*face).Self::PopWriteFormat();
}

uint32_t __fastcall Adapters::GetWriteFormat(Face *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self &>(*face).Self::GetWriteFormat();
}
