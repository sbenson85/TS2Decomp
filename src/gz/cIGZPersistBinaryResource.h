#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

// cIGZPersistBinaryResource (interface id 0xca63d8e9): the face of cGZPersistBinaryResource (+0x1c) that holds a record's
// raw bytes. For classes in the standalone shape (docs/standalone-shape.md) to derive from. RVAs 1.18.0.187.
class cIGZPersistBinaryResource : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xca63d8e9;

    virtual bool SetData(const void *data, uint32_t size) = 0; // slot 3: copies the bytes; none empties it. Always true
    virtual void *GetData() = 0;                               // slot 4: the resource's own copy (null when empty)
    virtual uint32_t GetSize() = 0;                            // slot 5: bytes of data
};
