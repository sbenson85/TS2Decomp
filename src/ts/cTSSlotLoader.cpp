#include "ts/cTSSlotLoader.h"

#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZString.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "rz/ServiceGetters.h" // CachedServiceGetter
#include "rz/StaticGetters.h"  // GZCOM
#include "rz/cRZVariant.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSSlot.h"
#include "ts/cTSSlotDescriptor.h"
#include "ts/cTSStringSet.h"

#include <new>

namespace {
constexpr uint32_t kSerializableIid = 0xe4fda3d4; // cIGZSerializable
constexpr uint32_t kStringSetClass = 0xdb4cb0f9;  // cTSStringSet's framework class
constexpr uint32_t kDescriptorClass = cTSSlotDescriptor::kClassId;

// The persist system (cITSPersistSystem; the cached getter 0xb390c0).
cITSPersistSystem *PersistSystem()
{
    return As<cITSPersistSystem>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
}

// A new slot for each descriptor of one kind: initialised from the descriptor, numbered by its position when the descriptor
// has no segment id of its own, and added to `list` (when there is one).
template <class Slot, class Face, class List>
void AddSlot(Face *created, cTSSlotDescriptor *descriptor, int32_t position, List *list)
{
    if (!created) return;
    cRZAutoRefCount<Face> slot(created);
    cITSSlot *base = created->AsSlot();
    base->InitFromDescriptor(descriptor);
    if (descriptor->GetSegmentId() == -1) base->SetSegmentId(position);
    if (list) list->push_back(slot);
}
} // namespace

cTSSlotLoader::cTSSlotLoader() : mRefCount(0), mKey{}, mStringSetInstance(0) {}

cTSSlotLoader::~cTSSlotLoader() = default;

cITSSlotLoader *cTSSlotLoader::Create() { return new (std::nothrow) cTSSlotLoader; }

bool cTSSlotLoader::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kSerializableIid && riid != cITSSlotLoader::kIid) return false;
    *out = static_cast<cITSSlotLoader *>(this);
    AddRef();
    return true;
}

uint32_t cTSSlotLoader::AddRef() { return ++mRefCount; }

uint32_t cTSSlotLoader::Release()
{
    if (mRefCount < 2) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

uint32_t cTSSlotLoader::GetGZCLSID() { return kMagic; }

// The record: the class id word, the version, a zero word, the descriptor count and the descriptors. The stream's metadata
// carries the version for the descriptors' own formats.
bool cTSSlotLoader::Write(ifaces::cIGZOStream *stream)
{
    stream->SetMetadata(new cRZVariant(uint32_t(kVersion)));
    stream->SetUint32(kMagic);
    stream->SetUint32(kVersion);
    stream->SetUint32(0);
    const uint32_t count = static_cast<uint32_t>(mDescriptors.size());
    stream->SetUint32(count);
    for (uint32_t i = 0; i < count; ++i) mDescriptors[i]->Write(stream);
    return !stream->GetError();
}

bool cTSSlotLoader::Read(ifaces::cIGZIStream *stream)
{
    uint32_t classId = 0;
    uint32_t version = 0;
    uint32_t spare = 0;
    stream->GetUint32(&classId); // (not checked)
    stream->GetUint32(&version);
    stream->GetUint32(&spare);
    if (version - kOldestVersion > kVersion - kOldestVersion) return false;
    stream->SetMetadata(new cRZVariant(uint32_t(version)));

    uint32_t count = 0;
    stream->GetUint32(&count);
    mDescriptors.clear();
    for (uint32_t i = 0; i < count; ++i) {
        cRZAutoRefCount<cITSSlotDescriptor> descriptor;
        GZCOM()->GetClassObject(kDescriptorClass, cITSSlotDescriptor::kIid, descriptor.AsPPVoid());
        descriptor->Read(stream);
        mDescriptors.push_back(descriptor);
    }
    return !stream->GetError();
}

bool cTSSlotLoader::SetFileRef(cITSObjectFileRef *fileRef, uint16_t stringSetInstance)
{
    mFileRef.Assign(fileRef);
    mStringSetInstance = stringSetInstance;
    mStringSet.Assign(nullptr);
    return true;
}

// The slot's segment id is the 1-based position of its name in the string set the package keeps for slot names.
void cTSSlotLoader::GetSlotName(cITSSlot *slot, cIGZString *out)
{
    if (!mStringSet) {
        if (mStringSetInstance != 0) {
            GZCOM()->GetClassObject(kStringSetClass, cITSStringSet::kIid, mStringSet.AsPPVoid());
            mStringSet->LoadFromFile(mFileRef.Get(), mStringSetInstance);
        }
        if (!mStringSet) {
            out->FromChar("");
            return;
        }
    }
    if (slot->GetSegmentId() >= 1 && slot->GetSegmentId() <= static_cast<int32_t>(mStringSet->GetStringCount(0))) {
        mStringSet->GetStringInto(out, static_cast<uint32_t>(slot->GetSegmentId()), 0);
    } else {
        out->FromChar("");
    }
}

bool cTSSlotLoader::BuildSlots(uint32_t instance, ObjectSlotList *objects, RoutingSlotList *routing,
                               TargetSlotList *targets)
{
    const bool uncached = mKey.group == 0;
    if (uncached && PersistSystem()->ReadResourceFromSegment(this, mFileRef.Get(), instance, 0) != 0) return false;

    int32_t position = 1;
    const size_t count = mDescriptors.size();
    for (size_t i = 0; i < count; ++i, ++position) {
        auto *descriptor = static_cast<cTSSlotDescriptor *>(mDescriptors[i].Get());
        switch (descriptor->GetType()) {
        case 0: AddSlot<cTSObjectSlot>(cTSObjectSlot::Create(), descriptor, position, objects); break;
        case 3: AddSlot<cTSRoutingSlot>(cTSRoutingSlot::Create(), descriptor, position, routing); break;
        case 4: AddSlot<cTSTargetSlot>(cTSTargetSlot::Create(), descriptor, position, targets); break;
        default: break; // 1 (and anything unknown): no slot
        }
    }
    if (uncached) ClearDescriptors();
    return true;
}

bool cTSSlotLoader::ReadFromFile(uint32_t instance)
{
    return PersistSystem()->ReadResourceFromSegment(this, mFileRef.Get(), instance, 0) == 0;
}

bool cTSSlotLoader::WriteToFile(uint32_t instance, const DescriptorList *descriptors)
{
    if (&mDescriptors != descriptors) mDescriptors = *descriptors;
    cITSPersistSystem *persist = PersistSystem();
    if (persist->WriteResourceToFileRef(this, mFileRef.Get(), instance) != 0) return false;
    const cGZPersistResourceKey key = {kClassId, mFileRef->GetGroup(), static_cast<uint32_t>(static_cast<int16_t>(instance)), 0};
    static_cast<cIGZPersistResourceManager *>(persist->GetResourceManager())->ForgetResource(key);
    return true;
}

cITSSlotLoader::DescriptorList *cTSSlotLoader::GetDescriptors() { return &mDescriptors; }

void cTSSlotLoader::ClearDescriptors() { mDescriptors.clear(); }

cIGZPersistResource *cTSSlotLoader::GetPersistResource() { return this; }

cGZPersistResourceKey cTSSlotLoader::GetKey() { return mKey; }

bool cTSSlotLoader::SetKey(const cGZPersistResourceKey &key)
{
    mKey = key;
    return true;
}

uint32_t cTSSlotLoader::GetType() { return mKey.type; }

uint32_t cTSSlotLoader::GetGroup() { return mKey.group; }

uint32_t cTSSlotLoader::GetInstance() { return mKey.instance; }

bool cTSSlotLoader::SetType(uint32_t type)
{
    mKey.type = type;
    return true;
}

bool cTSSlotLoader::SetGroup(uint32_t group)
{
    mKey.group = group;
    return true;
}

bool cTSSlotLoader::SetInstance(uint32_t instance)
{
    mKey.instance = instance;
    return true;
}

uint32_t cTSSlotLoader::GetRefCount() { return mRefCount; }
