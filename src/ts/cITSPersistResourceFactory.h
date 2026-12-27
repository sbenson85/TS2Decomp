#pragma once
#include "gz/cIGZPersistResourceFactory.h"
#include "gz/cIGZPersistResourceManager.h"

#include <cstdint>

// cITSPersistResourceFactory (interface id 0xa56b8e23): a resource factory that also serves resources by key, for the
// types cTSPersistSystem hands to it instead of looking in its database segments. The original's name and base (RTTI);
// the method names are ours, after the resource manager methods that forward to them. Both pop the five arguments.
class cITSPersistResourceFactory : public cIGZPersistResourceFactory {
public:
    // slot 7
    virtual cGZRawBool GetResource(const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t a4, uint32_t a5) = 0;
    // slot 8
    virtual cGZRawBool GetPrivateResource(const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t a4,
                                          uint32_t a5) = 0;
};
