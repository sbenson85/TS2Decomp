#pragma once
// The audio's property sets: resources of the audio group, each named by a key made from its name.
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"

#include <cstdint>

namespace audioambience {

using PropertySetRef = cRZAutoRefCount<cIGZPropertySetString>;

// The two hashes that stand for a name: the last two words of a resource key, or together a sound's id.
struct NameHash {
    uint32_t instance;
    uint32_t resource;
    uint64_t Id() const { return static_cast<uint64_t>(resource) << 32 | instance; }
};
NameHash HashName(const cIGZString &name);

static_assert(sizeof(NameHash) == 8);

cGZPersistResourceKey PropertySetKey(NameHash name);

cRZAutoRefCount<cIGZPersistResourceManager> GetResourceManager();

bool LoadPropertySet(cIGZPersistResourceManager &manager, const cGZPersistResourceKey &key, PropertySetRef &set);

// The same through the persist system.
bool LoadPropertySet(const cGZPersistResourceKey &key, PropertySetRef &set);

// The persist resource manager is told to forget the resource behind a property set, which stays held.
void ForgetResource(cIGZUnknown &set);
// The same, and the set released.
void ForgetPropertySet(PropertySetRef &set);

float GetFloat(cIGZPropertySetString &properties, const char *name, float fallback);

// False without such a string; `value` is then left as it was.
bool GetString(cIGZPropertySetString &properties, const char *name, cRZString &value);

} // namespace audioambience
