#include "gz/cGZDBRecordBitmapRes.h"

#include "game/import_slots.h"
#include "gz/cGZBufferResource.h"

#include <cstring>
#include <new>

#pragma comment(linker, "/alternatename:_ts2_cGZDBRecordBitmapRes_vftable=??_7cGZDBRecordBitmapRes@@6BcIGZPersistDBSerialRecord@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZDBRecordBitmapRes_record_vftable=??_7cGZDBRecordBitmapRes@@6BcGZPersistDBRecord@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZDBRecordBitmapRes_ostream_vftable=??_7cGZDBRecordBitmapRes@@6BcRZOStream@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZDBRecordBitmapRes_istream_vftable=??_7cGZDBRecordBitmapRes@@6BcRZIStream@@@")

namespace {

using Self = cGZDBRecordBitmapRes;

using FindResourceFn = HRSRC(WINAPI *)(HMODULE, LPCSTR, LPCSTR);
using SizeofResourceFn = DWORD(WINAPI *)(HMODULE, HRSRC);
using LoadResourceFn = HGLOBAL(WINAPI *)(HMODULE, HRSRC);
using LockResourceFn = LPVOID(WINAPI *)(HGLOBAL);

} // namespace

Self::cGZDBRecordBitmapRes() : cGZPersistDBSerialRecord(nullptr, 1) {}

Self::~cGZDBRecordBitmapRes() noexcept(false)
{
    delete[] mData;
    mData = nullptr;
}

bool Self::GetFieldVoid(void *dst, uint32_t size)
{
    if (mData == nullptr) return false;
    if (mPosition + size > mSize) return false;
    std::memcpy(dst, mData + mPosition, size);
    mPosition += size;
    return true;
}

uint32_t Self::GetSize()
{
    return mData != nullptr ? mSize : 0;
}

bool Self::OpenBitmapResource(HMODULE module, uint32_t resourceId)
{
    if (mData != nullptr) return false;
    HRSRC const resInfo = ImportSlot<FindResourceFn, &ts2_rva_d9a3bc>()(module, MAKEINTRESOURCEA(resourceId & 0xffff),
                                                                        MAKEINTRESOURCEA(2));
    if (resInfo == nullptr) return false;
    const DWORD rawSize = ImportSlot<SizeofResourceFn, &ts2_rva_d9a3b8>()(module, resInfo);
    mSize = rawSize;
    if (rawSize == 0) return false;
    HGLOBAL const resData = ImportSlot<LoadResourceFn, &ts2_rva_d9a3b4>()(module, resInfo);
    if (resData == nullptr) return false;

    const uint32_t totalSize = mSize + cGZBufferResource::kBmpFileHeaderSize;
    mSize = totalSize;
    uint8_t *const buf = new (std::nothrow) uint8_t[totalSize];
    mData = buf;
    if (buf == nullptr) return false;

    const cGZBufferResource::BmpFileHeader header{
        cGZBufferResource::kBmpMagic, mSize, 0, 0, cGZBufferResource::kBmpPixelOffset};
    std::memcpy(buf, &header, sizeof(header));

    const void *const locked = ImportSlot<LockResourceFn, &ts2_rva_d9a3b0>()(resData);
    std::memcpy(mData + cGZBufferResource::kBmpFileHeaderSize, locked, mSize - cGZBufferResource::kBmpFileHeaderSize);
    return true;
}

bool Self::GetDataSize(uint32_t *out)
{
    *out = GetSize();
    return true;
}

bool Self::AdvancePosition(int32_t offset)
{
    if (mData == nullptr) return false;
    mPosition += static_cast<uint32_t>(offset);
    return true;
}

// ---- RVA hook adapters ----

using Adapters = cGZDBRecordBitmapResAdapters;

void __fastcall Adapters::Destruct(Self *self, void *)
{
    self->Self::~Self();
}

Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

bool __fastcall Adapters::GetFieldVoid(Self *self, void *, void *dst, uint32_t size)
{
    [[msvc::forceinline_calls]] return self->Self::GetFieldVoid(dst, size);
}

uint32_t __fastcall Adapters::GetSize(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::GetSize();
}

bool __fastcall Adapters::OpenBitmapResource(Self *self, void *, HMODULE module, uint32_t resourceId)
{
    [[msvc::forceinline_calls]] return self->Self::OpenBitmapResource(module, resourceId);
}

bool __fastcall Adapters::GetDataSize(Self *self, void *, uint32_t *out)
{
    [[msvc::forceinline_calls]] return self->Self::GetDataSize(out);
}

bool __fastcall Adapters::AdvancePosition(Self *self, void *, int32_t offset)
{
    [[msvc::forceinline_calls]] return self->Self::AdvancePosition(offset);
}
