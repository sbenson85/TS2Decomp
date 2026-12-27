#include "gz/cGZPersistBinaryReader.h"

#include "game/game.h"
#include "game/vtable.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZIStream.h"
#include "gz/cIGZPersistDBSegmentNamespace.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "gz/cIGZPersistResource.h"
#include "ifaces/cGZFramework.h"
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistResourceManager.h"
#include "rz/RZAutoRef.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cSGResource.h"

#include <cstdint>
#include <new>

cIGZPersistReader *__cdecl cGZPersistBinaryReader::Create() { return new cGZPersistBinaryReader; }

bool cGZPersistBinaryReader::QueryInterface(uint32_t id, void **out)
{
    if (out == nullptr) return false;
    if (id != kIdFirst && id != kIdSecond) return false;
    *out = this;
    AddRef();
    return true;
}

// The scalar getters: the original reads into the stack slot holding its pushed `this`, so a failed stream read gives
// bytes of the this pointer there; here it gives zero.
bool cGZPersistBinaryReader::GetBool()
{
    uint8_t value = 0;
    mStream->GetUint8(&value);
    return value != 0;
}

int8_t cGZPersistBinaryReader::GetSint8()
{
    int8_t value = 0;
    mStream->GetSint8(&value);
    return value;
}

uint8_t cGZPersistBinaryReader::GetUint8()
{
    uint8_t value = 0;
    mStream->GetUint8(&value);
    return value;
}

int16_t cGZPersistBinaryReader::GetSint16()
{
    int16_t value = 0;
    mStream->GetSint16(&value);
    return value;
}

uint16_t cGZPersistBinaryReader::GetUint16()
{
    uint16_t value = 0;
    mStream->GetUint16(&value);
    return value;
}

int32_t cGZPersistBinaryReader::GetSint32()
{
    int32_t value = 0;
    mStream->GetSint32(&value);
    return value;
}

uint32_t cGZPersistBinaryReader::GetUint32()
{
    uint32_t value = 0;
    mStream->GetUint32(&value);
    return value;
}

float cGZPersistBinaryReader::GetFloat32()
{
    float value = 0;
    mStream->GetFloat32(&value);
    return value;
}

double cGZPersistBinaryReader::GetFloat64()
{
    double value = 0;
    mStream->GetFloat64(&value);
    return value;
}

void cGZPersistBinaryReader::GetBoolArray(bool *dst, uint32_t count)
{
    // A failed read repeats the previous byte.
    uint8_t value = 0;
    for (uint32_t i = 0; i < count; ++i) {
        mStream->GetUint8(&value);
        *dst++ = value != 0;
    }
}

bool cGZPersistBinaryReader::GetVoid(void *dst, uint32_t size)
{
    return static_cast<uint8_t>(mStream->GetVoid(dst, size)) != 0;
}

void cGZPersistBinaryReader::GetSint16Array(int16_t *dst, uint32_t count)
{
    if (mDelegate != nullptr) {
        mDelegate->GetFieldSint16Array(dst, count);
        return;
    }
    for (uint32_t i = 0; i < count; ++i) mStream->GetSint16(dst + i);
}

void cGZPersistBinaryReader::GetUint16Array(uint16_t *dst, uint32_t count)
{
    if (mDelegate != nullptr) {
        mDelegate->GetFieldUint16Array(dst, count);
        return;
    }
    for (uint32_t i = 0; i < count; ++i) mStream->GetUint16(dst + i);
}

void cGZPersistBinaryReader::GetSint32Array(int32_t *dst, uint32_t count)
{
    if (mDelegate != nullptr) {
        mDelegate->GetFieldSint32Array(dst, count);
        return;
    }
    for (uint32_t i = 0; i < count; ++i) mStream->GetSint32(dst + i);
}

void cGZPersistBinaryReader::GetUint32Array(uint32_t *dst, uint32_t count)
{
    if (mDelegate != nullptr) {
        mDelegate->GetFieldUint32Array(dst, count);
        return;
    }
    for (uint32_t i = 0; i < count; ++i) mStream->GetUint32(dst + i);
}

void cGZPersistBinaryReader::GetFloat32Array(float *dst, uint32_t count)
{
    if (mDelegate != nullptr) {
        mDelegate->GetFieldFloat32Array(dst, count);
        return;
    }
    for (uint32_t i = 0; i < count; ++i) mStream->GetFloat32(dst + i);
}

void cGZPersistBinaryReader::GetFloat64Array(double *dst, uint32_t count)
{
    if (mDelegate != nullptr) {
        mDelegate->GetFieldFloat64Array(dst, count);
        return;
    }
    for (uint32_t i = 0; i < count; ++i) mStream->GetFloat64(dst + i);
}

bool cGZPersistBinaryReader::GetObjectRef(uint32_t iid, void **out)
{
    // These flags (and the index below) are read into uninitialised stack in the original: on a
    // failed read their values are undefined there, so any value is as faithful as another.
    uint8_t present = 0, second = 0;
    mStream->GetUint8(&present);
    if (present == 0) {
        *out = nullptr;
        return false;
    }

    const Entry &entry = mEntries.back();
    mStream->GetUint8(&second);
    uint32_t index = 0;
    mStream->GetUint32(&index);

    *out = nullptr;
    auto *element = static_cast<cIGZUnknown *>((second != 0 ? entry.mResources : entry.mObjects).data()[index].Get());
    if (element == nullptr) return false;

    return element->QueryInterface(iid, out);
}

// ---- the counted reference -----------------------------------------------------------------------------

void cGZPersistBinaryReader::Ref::Hold(void *object)
{
    if (object != nullptr) As<::cIGZUnknown>(object)->AddRef();
}

void cGZPersistBinaryReader::Ref::Drop(void *object)
{
    if (object != nullptr) As<::cIGZUnknown>(object)->Release();
}

// ---- small slots -----------------------------------------------------------------------------------------

bool cGZPersistBinaryReader::GetGZStr(cIGZString *text)
{
    return mStream->GetGZStr(text) != 0;
}

bool cGZPersistBinaryReader::Skip(uint32_t count)
{
    return static_cast<uint8_t>(mStream->Skip(count)) != 0;
}

uint32_t cGZPersistBinaryReader::ReadObject(uint32_t iid, void **out)
{
    uint32_t classId = 0; // uninitialised stack in the original; a failed read leaves it as it was
    mStream->GetUint32(&classId);
    if (classId == 0) {
        *out = nullptr;
        return 0;
    }
    void *created = nullptr;
    GZCOM()->GetClassObject(classId, kReadObjectIid, &created);
    // The created object is used without a null test, as in the original.
    auto *object = static_cast<cIGZPersistSerializableReferent *>(created);
    object->Read(As<ifaces::cIGZPersistReader>(this));
    object->QueryInterface(iid, out);
    return object->Release();
}

cPersistTypeInfo *cGZPersistBinaryReader::ReadTypeInfo(cPersistTypeInfo *info)
{
    cRZString *text = new cRZString;
    text->AddRef();
    // ORIGINAL-BUG: whatever name the record held is overwritten without a release.
    info->mName = text;
    mStream->GetGZStr(text);
    mStream->GetUint32(&info->mTypeId);
    mStream->GetUint32(&info->mVersion);
    return info;
}

cGZPersistBinaryReader::cGZPersistBinaryReader() : mRefCount(0), mStream(nullptr), mDelegate(nullptr), mGroup(0) {}

uint32_t cGZPersistBinaryReader::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

cGZPersistBinaryReader::~cGZPersistBinaryReader() = default;

// ---- ReadRoot ----------------------------------------------------------------------------------------------

namespace {

// The resource manager's lookup: the resource under `key` asked for kResourceIid into *out (null when absent).
void FindResource(ifaces::cIGZPersistResourceManager *manager, cGZPersistResourceKey *key, void **out)
{
    manager->GetResource(key, cGZPersistBinaryReader::kResourceIid, out, 0u, 0u);
}

} // namespace

// The stream holds: [0xffff0000 | version] (optional), the dependent resource count, per resource its group,
// instance, (instance high word from version 1 on) and type; then the object count, and a class id per object (the
// first is the root's and is not used). Each dependent resource is looked up through the resource manager in the
// reader's group (when one is set, differs, and there is a context), then its own group (unless it is the fallback
// group), then the fallback group; a type of 0 or a resource found nowhere gives a null entry. The original also
// formats "Null dependent resource ..." messages into a local cRZString on those paths and destroys it unused (a
// stripped log): no effect outside its own stack and heap block, left out here.
void cGZPersistBinaryReader::ReadRoot(cIGZPersistResource2 *root, cIGZIStream *stream, cIGZUnknown *context)
{
    cIGZPersistResource *resource = root->GetPersistResource();
    if (resource == nullptr) return;
    cGZPersistResourceKey key = resource->GetKey();

    mGroup = 0;
    cIGZPersistDBSegmentNamespace *groupFace = nullptr;
    bool groupSetHere = false;
    if (context != nullptr &&
        context->QueryInterface(kGroupContextIid, reinterpret_cast<void **>(&groupFace))) {
        mGroup = groupFace->GetGroup();
        if (mGroup == 0xffffffffu) {
            mGroup = key.group;
            groupFace->SetGroup(key.group);
            groupSetHere = true;
        }
    }

    {
        const Ref held(stream);
        mEntries.emplace_back(held);
    }
    Entry &entry = mEntries.back();
    entry.mRecord.Reset();
    stream->QueryInterface(kSerialRecordIid, entry.mRecord.Out());
    mStream = stream;
    mDelegate = static_cast<cIGZPersistDBSerialRecord *>(entry.mRecord.Get());

    RZAutoRef manager{nullptr};
    cIGZFrameWork *framework = RZFramework();
    if (framework != nullptr)
        As<ifaces::cGZFramework>(framework)->GetSystemService(0x56b906eu, 0x656b8efcu, &manager.mObject);
    // The manager is used without a null test, as in the original.
    auto *resources = As<ifaces::cIGZPersistResourceManager>(manager.mObject);
    const bool known = resources->IsResourceCached(&key);
    if (!known) resources->CacheResourceWithKey(&key, As<ifaces::cIGZPersistResource>(root->GetPersistResource()));

    uint32_t first = 0;
    stream->GetUint32(&first);
    uint32_t version = 0;
    uint32_t resourceCount = first;
    if ((first & 0xffff0000u) == 0xffff0000u) {
        version = first & 0xffffu;
        stream->GetUint32(&resourceCount);
    }

    uint32_t word = 0; // one stack word for every field, as in the original
    for (uint32_t i = 0; i < resourceCount; ++i) {
        cGZPersistResourceKey listed{0, 0, 0, 0};
        stream->GetUint32(&word);
        listed.group = word;
        stream->GetUint32(&word);
        listed.instance = word;
        if (version >= 1) {
            stream->GetUint32(&word);
            listed.resource = word;
        }
        stream->GetUint32(&word);
        listed.type = word;

        cGZPersistResourceKey wanted = listed;
        if (groupFace != nullptr) groupFace->MapKeyOnLoad(&listed, &wanted);

        Ref found;
        if (wanted.type != 0) {
            const uint32_t ownGroup = wanted.group;
            // (mGroup is only non-zero when a context gave it, so no separate context test is needed)
            if (mGroup != ownGroup && mGroup != 0) {
                wanted.group = mGroup;
                FindResource(resources, &wanted, found.Out());
            }
            if (found.Get() == nullptr && ownGroup != kFallbackGroup) {
                wanted.group = ownGroup;
                FindResource(resources, &wanted, found.Out());
            }
            if (found.Get() == nullptr) {
                wanted.group = kFallbackGroup;
                FindResource(resources, &wanted, found.Out());
            }
        }
        entry.mResources.push_back(found);
    }

    uint32_t objectCount = 0;
    stream->GetUint32(&objectCount);
    {
        const Ref held(root);
        entry.mObjects.push_back(held);
    }
    uint32_t classId = 0;
    stream->GetUint32(&classId); // the root's own class id: read past
    for (uint32_t i = 1; i < objectCount; ++i) {
        stream->GetUint32(&classId);
        if (classId == 0) {
            entry.mObjects.push_back(Ref());
            continue;
        }
        Ref created;
        cIGZCOM *objectFramework = GZCOM();
        objectFramework->GetClassObject(classId, kSerializableIid, created.Out());
        entry.mObjects.push_back(created);
    }
    for (uint32_t i = 0; i < objectCount; ++i) {
        auto *object = static_cast<cIGZPersistSerializableReferent *>(entry.mObjects.data()[i].Get());
        if (object != nullptr) object->Read(As<ifaces::cIGZPersistReader>(this));
    }

    if (!known) resources->ForgetResource(&key);

    mEntries.pop_back();
    if (mEntries.empty()) {
        mStream = nullptr;
        mDelegate = nullptr;
    } else {
        mStream = static_cast<cIGZIStream *>(mEntries.back().mStream.Get());
        mDelegate = static_cast<cIGZPersistDBSerialRecord *>(mEntries.back().mRecord.Get());
    }

    if (groupSetHere) groupFace->SetGroup(0xffffffffu);
    manager.ReleaseObject();
    if (groupFace != nullptr) groupFace->Release();
}
