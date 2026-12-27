#include "gz/cGZPersistBinaryWriter.h"
#include "gz/cGZPersistBinaryReader.h" // the shared interface ids

#include "game/game.h"
#include "game/vtable.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZOStream.h"
#include "gz/cIGZPersistDBSegmentNamespace.h"
#include "gz/cIGZPersistResource.h"
#include "ifaces/cIGZPersistWriter.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cSGResource.h"

#include <new>

cIGZPersistWriter *__cdecl cGZPersistBinaryWriter::Create() { return new cGZPersistBinaryWriter; }

// Interface ids are compared directly, as in cRZOStream.
bool cGZPersistBinaryWriter::QueryInterface(uint32_t riid, void **ppvObj)
{
    if (!ppvObj) return false;
    if (riid != kGZIID_cIGZUnknown && riid != kGZIID_cIGZPersistWriter && riid != kGZIID_cGZPersistBinaryWriter) return false;
    *ppvObj = this;
    AddRef();
    return true;
}

uint32_t cGZPersistBinaryWriter::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

cIGZPersistWriteContext *cGZPersistBinaryWriter::BackContext()
{
    return static_cast<cIGZPersistWriteContext *>(static_cast<cIGZUnknown *>(mElements.back().Get()));
}

cIGZOStream *cGZPersistBinaryWriter::GetCurrent()
{
    return BackContext()->GetCurrent();
}

uint32_t cGZPersistBinaryWriter::SetUint8(uint8_t value)
{
    return GetCurrent()->SetUint8(value);
}

uint32_t cGZPersistBinaryWriter::SetSint8(int8_t value)
{
    return GetCurrent()->SetSint8(value);
}

uint32_t cGZPersistBinaryWriter::SetSint16(int16_t value)
{
    return GetCurrent()->SetSint16(value);
}

uint32_t cGZPersistBinaryWriter::SetUint16(uint16_t value)
{
    return GetCurrent()->SetUint16(value);
}

uint32_t cGZPersistBinaryWriter::SetSint32(int32_t value)
{
    return GetCurrent()->SetSint32(value);
}

uint32_t cGZPersistBinaryWriter::SetUint32(uint32_t value)
{
    return GetCurrent()->SetUint32(value);
}

uint32_t cGZPersistBinaryWriter::SetFloat32(float value)
{
    return GetCurrent()->SetFloat32(value);
}

uint32_t cGZPersistBinaryWriter::SetFloat64(double value)
{
    return GetCurrent()->SetFloat64(value);
}

uint32_t cGZPersistBinaryWriter::SetVoid(const void *data, uint32_t size)
{
    return GetCurrent()->SetVoid(data, size);
}

uint32_t cGZPersistBinaryWriter::WriteRZCharStr(const char *text)
{
    return GetCurrent()->SetRZCharStr(text);
}

uint32_t cGZPersistBinaryWriter::WriteGZStr(const cIGZString *text)
{
    return GetCurrent()->SetGZStr(text);
}

uint32_t cGZPersistBinaryWriter::SetUint8Array(const uint8_t *data, uint32_t count)
{
    uint32_t result = 0;
    for (uint32_t i = 0; i < count; ++i) result = GetCurrent()->SetUint8(data[i]);
    return result;
}

uint32_t cGZPersistBinaryWriter::SetSint16Array(const int16_t *data, uint32_t count)
{
    uint32_t result = 0;
    for (uint32_t i = 0; i < count; ++i) result = GetCurrent()->SetSint16(data[i]);
    return result;
}

uint32_t cGZPersistBinaryWriter::SetUint16Array(const uint16_t *data, uint32_t count)
{
    uint32_t result = 0;
    for (uint32_t i = 0; i < count; ++i) result = GetCurrent()->SetUint16(data[i]);
    return result;
}

uint32_t cGZPersistBinaryWriter::SetSint32Array(const int32_t *data, uint32_t count)
{
    uint32_t result = 0;
    for (uint32_t i = 0; i < count; ++i) result = GetCurrent()->SetSint32(data[i]);
    return result;
}

uint32_t cGZPersistBinaryWriter::SetUint32Array(const uint32_t *data, uint32_t count)
{
    uint32_t result = 0;
    for (uint32_t i = 0; i < count; ++i) result = GetCurrent()->SetUint32(data[i]);
    return result;
}

uint32_t cGZPersistBinaryWriter::SetFloat32Array(const float *data, uint32_t count)
{
    uint32_t result = 0;
    for (uint32_t i = 0; i < count; ++i) result = GetCurrent()->SetFloat32(data[i]);
    return result;
}

uint32_t cGZPersistBinaryWriter::SetFloat64Array(const double *data, uint32_t count)
{
    uint32_t result = 0;
    for (uint32_t i = 0; i < count; ++i) result = GetCurrent()->SetFloat64(data[i]);
    return result;
}

// Writes a serializable object: its type id, then the object writes itself with this writer. A null object writes 0.
void cGZPersistBinaryWriter::WriteSerialized(cIGZPersistSerializableReferent *object)
{
    if (!object) {
        GetCurrent()->SetUint32(0);
        return;
    }
    cPersistTypeInfo info = object->GetTypeInfo();
    GetCurrent()->SetUint32(info.mTypeId);
    if (info.mName) info.mName->Release();
    object->Write(As<ifaces::cIGZPersistWriter>(this));
}

void cGZPersistBinaryWriter::WriteObjectRef(cIGZUnknown *object)
{
    void *referent = nullptr;
    if (object) object->QueryInterface(cGZPersistBinaryReader::kSerializableIid, &referent);
    auto *face = static_cast<cIGZPersistSerializableReferent *>(referent);
    WriteFlaggedObject(face);
    if (face) face->Release();
}

// Writes a flag (object != null) and, for an object, a second flag (its owner is not the context's) followed by the
// object's index in the context or its owner's index among the dependent resources.
uint32_t cGZPersistBinaryWriter::WriteFlaggedObject(cIGZPersistSerializableReferent *object)
{
    const uint32_t result = GetCurrent()->SetUint8(object != nullptr ? 1 : 0);
    if (!object) return result;
    void *owner = object->GetOwnerInfo();
    const bool foreign = BackContext()->GetOwner() != owner;
    GetCurrent()->SetUint8(foreign ? 1 : 0);
    cIGZPersistWriteContext *context = BackContext();
    const uint32_t index = context->GetOwner() == owner ? context->GetObjectIndex(object)
                                                        : context->GetResourceIndex(owner);
    return GetCurrent()->SetUint32(index);
}

// Writes the name string, then the type id and version.
uint32_t cGZPersistBinaryWriter::WriteTypeInfo(const cPersistTypeInfo *info)
{
    auto *name = static_cast<const cIGZString *>(static_cast<cRZString *>(info->mName));
    GetCurrent()->SetGZStr(name);
    GetCurrent()->SetUint32(info->mTypeId);
    return GetCurrent()->SetUint32(info->mVersion);
}

// ---- WriteRoot -----------------------------------------------------------------------------------------------

namespace {

constexpr uint32_t kGroupContextIid = cGZPersistBinaryReader::kGroupContextIid;
constexpr uint32_t kWriteContextClass = 0xbb194c78;
constexpr uint32_t kWriteContextIid = 0x9b194c66;
constexpr uint32_t kVersionWord = 0xffff0001; // version 1: dependent keys carry the instance's high word

} // namespace

// The stream gets: the version word 0xffff0001, the dependent resource count, per resource its key (after the group
// face maps it) as group, instance, instance high word, type; the object count, a type id per object; then each object
// writes itself, the stream is flushed, and every dependent resource submits its key. Counts and items are asked of
// the context again on every step, as the original does.
void cGZPersistBinaryWriter::WriteRoot(cIGZPersistResource2 *root, cIGZOStream *stream, cIGZUnknown *context)
{
    cIGZPersistDBSegmentNamespace *groupFace = nullptr;
    mGroup = 0;
    if (context != nullptr && context->QueryInterface(kGroupContextIid, reinterpret_cast<void **>(&groupFace)))
        mGroup = groupFace->GetGroup();

    void *created = nullptr;
    GZCOM()->GetClassObject(kWriteContextClass, kWriteContextIid, &created);
    // The deque's element is a counted copy of `created` (stored, then AddRef when non-null); `created` itself is
    // released at the end.
    mElements.emplace_back(created);
    BackContext()->WriteRoot(root, stream, context);

    GetCurrent()->SetUint32(kVersionWord);
    uint32_t count = BackContext()->GetResourceCount();
    GetCurrent()->SetUint32(count);

    cGZPersistResourceKey key;    // what the resource reports
    cGZPersistResourceKey mapped; // its mapped copy
    for (uint32_t i = 0; i < BackContext()->GetResourceCount(); ++i) {
        nGZSceneGraph::cISGResource *entry = BackContext()->GetResource(i);
        key = entry->GetPersistResourceConst()->GetKey();
        mapped = key;
        if (groupFace != nullptr) groupFace->MapKeyForSave(&key, &mapped);
        cIGZOStream *out = GetCurrent();
        out->SetUint32(mapped.group);
        out->SetUint32(mapped.instance);
        out->SetUint32(mapped.resource);
        out->SetUint32(mapped.type);
    }

    count = BackContext()->GetObjectCount();
    GetCurrent()->SetUint32(count);
    for (uint32_t i = 0; i < BackContext()->GetObjectCount(); ++i) {
        const cPersistTypeInfo info = BackContext()->GetObject(i)->GetTypeInfo();
        GetCurrent()->SetUint32(info.mTypeId);
        if (info.mName != nullptr) info.mName->Release();
    }
    for (uint32_t i = 0; i < BackContext()->GetObjectCount(); ++i)
        BackContext()->GetObject(i)->Write(As<ifaces::cIGZPersistWriter>(this));
    GetCurrent()->Flush();
    for (uint32_t i = 0; i < BackContext()->GetResourceCount(); ++i)
        BackContext()->GetResource(i)->SubmitKeyToService();

    mElements.pop_back();
    if (created != nullptr) static_cast<cIGZUnknown *>(created)->Release();
    if (groupFace != nullptr) groupFace->Release();
}

cGZPersistBinaryWriter::~cGZPersistBinaryWriter() = default;
