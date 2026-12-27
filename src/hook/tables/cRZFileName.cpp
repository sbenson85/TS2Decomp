#include "hook/hooks.h"
#include "rz/cRZFileName.h"

namespace {

// 0x1c8800 (GetName, 4 bytes, shared) cannot be hooked. 0x1c0f3b's return value is whatever the
// caller's eax held, which no caller uses.
const HookSpec kHooks[] = {
    {"cRZFileName_Construct", 0x1c7ef4, 32, 0x4215f4ce, const_cast<uint8_t *>(&cRZFileName_ConstructorPath)},
    {"cRZFileName_Destruct", 0x1c0eb2, 32, 0xefbf94be, const_cast<uint8_t *>(&cRZFileName_Destructor)},
    {"cRZFileName_Init", 0x1c8bb8, 32, 0xfb89dfe1, MemberAddress(&cRZFileName::Init)},
    {"cRZFileName_GetDrive", 0x1c87ba, 13, 0x27f959d3, MemberAddress(&cRZFileName::GetDrive)},
    {"cRZFileName_GetDirectory", 0x1c87ac, 14, 0xa8d707de, MemberAddress(&cRZFileName::GetDirectory)},
    {"cRZFileName_GetExtension", 0x1c87ed, 14, 0x055c97bc, MemberAddress(&cRZFileName::GetExtension)},
    {"cRZFileName_Assemble", 0x1c898e, 32, 0xe9ac8bfc, MemberAddress(&cRZFileName::Assemble)},
    {"cRZFileName_GetFullPath", 0x1c882a, 32, 0x65d4487f, MemberAddress(&cRZFileName::GetFullPath)},
    {"cRZFileName_GetDrivePath", 0x1c87c7, 32, 0x24f93eb0, MemberAddress(&cRZFileName::GetDrivePath)},
    {"cRZFileName_IsAbsoluteFile", 0x1c8936, 32, 0x838a395c, MemberAddress(&cRZFileName::IsAbsoluteFile)},
    {"cRZFileName_IsAbsoluteDirectory", 0x1c88cd, 32, 0x0e923a3b, MemberAddress(&cRZFileName::IsAbsoluteDirectory)},
    {"cRZFileName_NormaliseDrive", 0x1c86fe, 32, 0xcf4a04f6, reinterpret_cast<void *>(&cRZFileName::NormaliseDrive)},
    {"cRZFileName_NormaliseDirectory", 0x1c86a1, 32, 0x800bc9e1, reinterpret_cast<void *>(&cRZFileName::NormaliseDirectory)},
    {"cRZFileName_NormaliseExtension", 0x1c875f, 32, 0x6fd8ead7, reinterpret_cast<void *>(&cRZFileName::NormaliseExtension)},
    {"cRZFileName_SplitInto", 0x1c39bc, 32, 0xd168c58d, reinterpret_cast<void *>(&cRZFileName::SplitInto)},
    {"cRZFileName_NormaliseSeparators", 0x1c0f3b, 32, 0xd6e178f5, reinterpret_cast<void *>(&cRZFileName::NormaliseSeparators)},
    {"cRZFileName_ConstructEmpty", 0x1c7f30, 32, 0x078fb097, const_cast<uint8_t *>(&cRZFileName_Constructor)},
    // Lane 261213n: GetFileName, setters, and comparisons.
    {"cRZFileName_CompareDirectory", 0x1c7faa, 32, 0x712530b2, MemberAddress(&cRZFileName::CompareDirectory)},
    {"cRZFileName_CompareDrive", 0x1c8132, 31, 0x9e35250a, MemberAddress(&cRZFileName::CompareDrive)},
    {"cRZFileName_CompareDrivePath", 0x1c8151, 32, 0x27170fb3, MemberAddress(&cRZFileName::CompareDrivePath)},
    {"cRZFileName_CompareExtension", 0x1c8325, 31, 0x2b35e7c1, MemberAddress(&cRZFileName::CompareExtension)},
    {"cRZFileName_CompareName", 0x1c8344, 32, 0x2b7c1b24, MemberAddress(&cRZFileName::CompareName)},
    {"cRZFileName_CompareFullPath", 0x1c8365, 32, 0x5b5bc506, MemberAddress(&cRZFileName::CompareFullPath)},
    {"cRZFileName_GetFileName", 0x1c8804, 32, 0xe952c597, MemberAddress(&cRZFileName::GetFileName)},
    {"cRZFileName_SetDrivePath", 0x1c8a65, 32, 0x11de5691, MemberAddress(&cRZFileName::SetDrivePath)},
    {"cRZFileName_SetExtension", 0x1c8abb, 32, 0xbbd61da4, MemberAddress(&cRZFileName::SetExtension)},
    {"cRZFileName_SetName", 0x1c8b12, 32, 0x5b05a4f7, MemberAddress(&cRZFileName::SetName)},
    {"cRZFileName_SetFileName", 0x1c8b5f, 32, 0xb26bcfd3, MemberAddress(&cRZFileName::SetFileName)},
    // Lane 261213t: split-on-demand extension and name accessors.
    {"cRZFileName_GetExtensionSplit", 0x1c860b, 32, 0x862644e2, MemberAddress(&cRZFileName::GetExtensionSplit)},
    {"cRZFileName_GetNameSplit", 0x1c8674, 32, 0xffa30265, MemberAddress(&cRZFileName::GetNameSplit)},
    // Lane 261215u: the path check and the unique names over it.
    {"cRZFileName_Exists", 0x1c8644, 32, 0x18b49c8b, MemberAddress(&cRZFileName::Exists)},
    {"cRZFileName_MakeUniqueName", 0x1c1853, 32, 0x27b37df4,
     reinterpret_cast<void *>(&cRZFileName::MakeUniqueName)},
};
REGISTER_HOOKS(kHooks);

} // namespace
