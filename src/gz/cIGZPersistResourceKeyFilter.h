#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

// cIGZPersistResourceKeyFilter: chooses which resource keys a key listing takes (a segment's or the resource manager's
// GetResourceKeyList, the packed-file index's). Slot 3 IsKeyIncluded(key), slot 4 the deleting destructor.
class cIGZPersistResourceKeyFilter : public cIGZUnknown {
public:
    virtual bool IsKeyIncluded(const uint32_t *key) = 0; // slot 3 (key: type, group, instance)
    virtual ~cIGZPersistResourceKeyFilter() = default;   // slot 4
};
