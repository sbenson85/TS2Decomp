#pragma once
#include "rz/cRZString.h"
#include "sg/cSharedChannel.h"

#include <cstdint>

// Helpers shared by the IK classes (cIKChain, cIKTarget; lane 261118n).
namespace nGZSceneDBAnim::ik {

// The type-info string a GetTypeInfo builds: a new cRZString holding `name` (length characters), reference count 0.
// Short names (<16 chars, i.e. "cIKChain" / "cIKTarget") are SSO-identical (capacity 15 at +0x18); longer names use
// std::string heap storage (unlike the original's fixed 0x20-byte buffer of capacity 0x1f).
inline ::cRZString *NewTypeNameString(const char *name, uint32_t length)
{
    return new ::cRZString(name, length);
}

// The type record every IK GetTypeInfo fills: the new string, AddRef'd (its slot 1) into out, the type id, the version.
inline SharedChannelTypeName *FillTypeInfo(SharedChannelTypeName *out, const char *name, uint32_t length,
                                           uint32_t typeId, uint32_t version)
{
    ::cRZString *const string = NewTypeNameString(name, length);
    out->name = string;
    string->AddRef();
    out->typeId = typeId;
    out->count = version;
    return out;
}

} // namespace nGZSceneDBAnim::ik
