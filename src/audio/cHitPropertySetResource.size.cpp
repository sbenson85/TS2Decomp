// cHitPropertySetResource (lane 261223o): see cHitPropertySetResource.h. The game built this module for size (/O1).
#include "audio/cHitPropertySetResource.h"

#include "gz/cGZPropertySetSerializer.h"

#include <new>

// 0xb2e226
bool cHitPropertySetResource::QueryInterface(uint32_t riid, void **out)
{
    if (riid != cIHitResource::kIid && riid != cIHitResource::kPersistResourceIid)
        return cGZPropertySetUint32::QueryInterface(riid, out);
    *out = static_cast<cIHitResource *>(this);
    AddRef();
    return true;
}

// 0xb2fa29
bool cHitPropertySetResource::Read(cIGZIStream *stream, uint32_t a, uint32_t b)
{
    switch (mKey.type) {
    case kXmlType: return ReadXml(stream, a, b);
    case kBinaryType: return ReadBinary(stream, a, b);
    default: return false;
    }
}

// 0xb309a1
bool cHitPropertySetResource::Write(cIGZOStream *stream, uint32_t a, uint32_t b)
{
    switch (mKey.type) {
    case kXmlType: return WriteXml(stream, a, b);
    case kBinaryType: return WriteBinary(stream, a, b);
    default: return false;
    }
}

// 0xb2d4f1
bool cHitPropertySetResource::Clone(uint32_t riid, void **out)
{
    auto *const clone = new cHitPropertySetResource(mKey);
    clone->CopyFrom(this);
    if (clone->QueryInterface(riid, out)) return true;
    delete clone; // DEVIATION(leak-fix): 0xb2d4f1 forgets the copy when it does not have the interface
    return false;
}

// slot 15, 0xb30853
bool cHitPropertySetResource::ReadBinary(cIGZIStream *stream, uint32_t, uint32_t)
{
    cGZPropertySetSerializerUint32 serializer;
    return serializer.Read(stream, this);
}

// slot 16, 0xb30853
bool cHitPropertySetResource::ReadXml(cIGZIStream *stream, uint32_t, uint32_t)
{
    cGZPropertySetSerializerUint32 serializer;
    return serializer.Read(stream, this);
}

// slot 17, 0xb3139d
bool cHitPropertySetResource::WriteXml(cIGZOStream *stream, uint32_t, uint32_t)
{
    cGZPropertySetSerializerUint32 serializer;
    return serializer.Write(stream, this, false);
}

// slot 18, 0xb30a5a
bool cHitPropertySetResource::WriteBinary(cIGZOStream *stream, uint32_t, uint32_t)
{
    cGZPropertySetSerializerUint32 serializer;
    return serializer.Write(stream, this, true);
}

// 0xb2ceab
cHitPropertySetResource *__fastcall cHitPropertySetResourceAdapters::Construct(void *memory, void *,
                                                                              const cGZPersistResourceKey &key)
{
    return ::new (memory) cHitPropertySetResource(key);
}
