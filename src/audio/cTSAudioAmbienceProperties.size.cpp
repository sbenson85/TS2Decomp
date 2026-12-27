#include "audio/cTSAudioAmbienceProperties.h"

#include "gz/cGZAny.h"
#include "gz/cGZPropertySet.h"
#include "gz/cIGZPersistResource.h"
#include "rz/ServiceGetters.h"
#include "rz/StringKeyParser.h"
#include "ts/cTSPersistSystem.h"

namespace {

constexpr uint32_t kPropertySetType = 0xebfee33f, kAudioGroup = 0x4c1940c5;
constexpr uint32_t kPropertySetIid = 0x4bb0d269, kPersistResourceIid = 0x456b8f1d;
constexpr uint32_t kPersistSystemIid = 0x9af5e924;

} // namespace

namespace audioambience {

NameHash HashName(const cIGZString &name)
{
    return {StringKeyParser::Crc24(name.ToChar(), false) | 0xff000000, StringKeyParser::Crc32(name.ToChar(), true)};
}

cGZPersistResourceKey PropertySetKey(NameHash name) { return {kPropertySetType, kAudioGroup, name.instance, name.resource}; }

cRZAutoRefCount<cIGZPersistResourceManager> GetResourceManager()
{
    cRZAutoRefCount<cIGZPersistResourceManager> manager;
    QueryServiceInto<kPersistResourceManagerService, kPersistResourceManagerIid>(manager.AsPPVoid());
    return manager;
}

bool LoadPropertySet(cIGZPersistResourceManager &manager, const cGZPersistResourceKey &key, PropertySetRef &set)
{
    return static_cast<uint8_t>(manager.GetResource(key, kPropertySetIid, set.AsPPVoid(), 0, 0)) != 0;
}

bool LoadPropertySet(const cGZPersistResourceKey &key, PropertySetRef &set)
{
    cITSPersistSystem *const system =
        CachedService<cITSPersistSystem, ts2_rva_10faf6c, kPersistResourceManagerService, kPersistSystemIid>();
    return static_cast<uint8_t>(system->GetResource(&key.type, kPropertySetIid, set.AsPPVoid(), 0, 0)) != 0;
}

void ForgetResource(cIGZUnknown &set)
{
    const cRZAutoRefCount<cIGZPersistResourceManager> manager = GetResourceManager();
    cRZAutoRefCount<cIGZPersistResource> resource;
    if (manager && set.QueryInterface(kPersistResourceIid, resource.AsPPVoid()))
        manager->ForgetResource(resource->GetKey());
}

void ForgetPropertySet(PropertySetRef &set)
{
    if (set) ForgetResource(*set.Get());
    set.Assign(nullptr);
}

float GetFloat(cIGZPropertySetString &properties, const char *name, float fallback)
{
    const GZServiceString key(name);
    gz::AnyFloat32 value(0.0f);
    return properties.GetPropertyValue(&key, &value) ? value.mValue : fallback;
}

bool GetString(cIGZPropertySetString &properties, const char *name, cRZString &value)
{
    const GZServiceString key(name);
    gz::AnyString text;
    if (!properties.GetPropertyValue(&key, &text)) return false;
    value = *text.mString;
    return true;
}

} // namespace audioambience
