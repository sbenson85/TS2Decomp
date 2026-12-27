#pragma once
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZPropertySet.h"

class cIGZAny;
class cIGZUnknown;

// Named values of a string-keyed property set. The original builds each key as a temporary allocator-service string, in
// line at every read and write.
// Reads `name` into `value`; false (value unchanged) when the set has no such property.
bool ReadProperty(cIGZPropertySetString *set, const char *name, cIGZAny &value);
void WriteProperty(cIGZPropertySetString *set, const char *name, cIGZAny &value);

// A resource key in a property set is three numbers under a common prefix: "<prefix>restypeid", "<prefix>groupid" and
// "<prefix>id". The fourth word (`resource`) is neither written nor read. Both functions always answer true.
// RVAs are 1.18.0.187.

// 0xb42460: fills the fields of `key` whose property is present. A group that stands for "this file" (0xffffffff, or a
// temporary 0x7f...... group) becomes the group of `segment`, the database segment the set came from (may be null).
bool __cdecl ReadResourceKeyFromPropertySet(cGZPersistResourceKey *key, const char *prefix, cIGZPropertySetString *set,
                                            cIGZUnknown *segment);

// 0xb42750: writes the three properties. A packed-file group (0x6f......) is written as the group of the file that holds
// the resource, when the resource manager finds one.
bool __cdecl WriteResourceKeyToPropertySet(const cGZPersistResourceKey *key, const char *prefix,
                                           cIGZPropertySetString *set);
