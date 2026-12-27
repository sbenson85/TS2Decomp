#include "world/PropertySetKeyIO.h"

#include "gz/cGZAny.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistDBSegmentNamespace.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ts/cTSPersistDBSegmentT.h"
#include "world/PersistService.h"

namespace {

constexpr const char *kTypeFormat = "%srestypeid";
constexpr const char *kGroupFormat = "%sgroupid";
constexpr const char *kInstanceFormat = "%sid";

constexpr uint32_t kOwnFileGroup = 0xffffffff; // "the file this key is in"
constexpr uint32_t kGroupKindMask = 0xff000000;
constexpr uint32_t kTemporaryGroup = 0x7f000000;
constexpr uint32_t kPackedFileGroup = 0x6f000000;

// The group a key read from `segment` gets: the segment's own group where `group` stands for the segment's file.
uint32_t GroupInSegment(uint32_t group, cIGZUnknown *segment)
{
    if (group != kOwnFileGroup && (group & kGroupKindMask) != kTemporaryGroup) return group;

    cRZAutoRefCount<cITSPersistDBSegment> source;
    if (!segment || !segment->QueryInterface(cITSPersistDBSegment::kIid, source.AsPPVoid())) return group;

    cITSPersistSystem *const persist = nTSWorld::PersistSystem();
    const bool isOwnFile =
        group == persist->GetGroupIdForFileName(source->GetPersistDBSegment()) || group == kOwnFileGroup;

    // A segment whose namespace has no group of its own leaves the stored one.
    cRZAutoRefCount<cIGZUnknown> held;
    auto *const file = static_cast<cIGZPersistDBSegment *>(source->GetPersistDBSegment());
    const bool hasNamespace = file->GetNamespace(held.AsOut());
    const bool hasGroup = !hasNamespace ||
                          static_cast<cIGZPersistDBSegmentNamespace *>(held.Get())->GetGroup() != kOwnFileGroup;
    return hasGroup && isOwnFile ? source->GetSegmentGroup() : group;
}

} // namespace

bool ReadProperty(cIGZPropertySetString *set, const char *name, cIGZAny &value)
{
    const GZServiceString key(name);
    return set->GetPropertyValue(&key, &value);
}

void WriteProperty(cIGZPropertySetString *set, const char *name, cIGZAny &value)
{
    const GZServiceString key(name);
    set->SetProperty(&key, &value);
}

bool __cdecl ReadResourceKeyFromPropertySet(cGZPersistResourceKey *key, const char *prefix, cIGZPropertySetString *set,
                                            cIGZUnknown *segment)
{
    gz::AnyUint32 value(0);
    cRZString name;

    name.Sprintf(kTypeFormat, prefix);
    if (ReadProperty(set, name.ToChar(), value)) key->type = value.mValue;

    name.Sprintf(kGroupFormat, prefix);
    if (ReadProperty(set, name.ToChar(), value)) key->group = GroupInSegment(value.mValue, segment);

    name.Sprintf(kInstanceFormat, prefix);
    if (ReadProperty(set, name.ToChar(), value)) key->instance = value.mValue;
    return true;
}

bool __cdecl WriteResourceKeyToPropertySet(const cGZPersistResourceKey *key, const char *prefix,
                                           cIGZPropertySetString *set)
{
    cRZString name;

    name.Sprintf(kTypeFormat, prefix);
    gz::AnyUint32 type(key->type);
    WriteProperty(set, name.ToChar(), type);

    name.Sprintf(kGroupFormat, prefix);
    uint32_t storedGroup = key->group;
    if ((storedGroup & kGroupKindMask) == kPackedFileGroup) {
        cRZAutoRefCount<cIGZPersistDBSegment> file;
        cITSPersistSystem *const persist = nTSWorld::PersistSystem();
        static_cast<cIGZPersistResourceManager *>(persist->GetResourceManager())->FindSegmentWithKey(*key, file.AsOut());
        if (file) storedGroup = persist->GetGroupIdForFileName(file.Get());
    }
    gz::AnyUint32 group(storedGroup);
    WriteProperty(set, name.ToChar(), group);

    name.Sprintf(kInstanceFormat, prefix);
    gz::AnyUint32 instance(key->instance);
    WriteProperty(set, name.ToChar(), instance);
    return true;
}
