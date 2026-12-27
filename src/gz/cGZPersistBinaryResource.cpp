#include "gz/cGZPersistBinaryResource.h"

#include <cstring>

cIGZPersistBinaryResource *__cdecl cGZPersistBinaryResource::Create() { return new cGZPersistBinaryResource; }

cGZPersistBinaryResource::~cGZPersistBinaryResource() { Clear(); }

bool cGZPersistBinaryResource::QueryInterface(uint32_t riid, void **out)
{
    *out = nullptr;
    if (riid != cIGZPersistBinaryResource::kIid) return cGZPersistResource::QueryInterface(riid, out);
    *out = static_cast<cIGZPersistBinaryResource *>(this);
    AddRef();
    return true;
}

bool cGZPersistBinaryResource::SetData(const void *data, uint32_t size)
{
    if (data == nullptr || size == 0) {
        Clear();
        return true;
    }
    if (mCapacity < size) {
        delete[] mData;
        mData = new uint8_t[size];
        mCapacity = size;
    }
    mSize = size;
    std::memcpy(mData, data, size);
    return true;
}

void cGZPersistBinaryResource::Clear()
{
    delete[] mData;
    mData = nullptr;
    mSize = 0;
    mCapacity = 0;
}
