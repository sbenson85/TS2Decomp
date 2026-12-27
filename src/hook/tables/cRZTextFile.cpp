#include "hook/hooks.h"
#include "rz/cRZTextFile.h"

namespace {

using A = cRZTextFileAdapters;

const HookSpec kHooks[] = {
    {"cRZTextFile_ConstructDefault", 0x1c3f3e, 32, 0xa7015efc, reinterpret_cast<void *>(&A::Construct)},
    {"cRZTextFile_Construct", 0x1c3ec4, 32, 0xf2a82940, reinterpret_cast<void *>(&A::ConstructChar)},
    {"cRZTextFile_ConstructString", 0x1c3e4a, 32, 0x29ae3981, reinterpret_cast<void *>(&A::ConstructString)},
    {"cRZTextFile_Destruct", 0x1bab55, 32, 0xb2163db1, reinterpret_cast<void *>(&A::Destructor)},
    {"cRZTextFile_DeletingDestructor", 0x1c3ff8, 32, 0x9afb6741, reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cRZTextFile_Open", 0x1c401a, 32, 0xd82c1990, reinterpret_cast<void *>(&A::Open)},
    {"cRZTextFile_WriteLine", 0x1c4347, 32, 0x893ecf0b, MemberAddress(&cRZTextFile::WriteLine)},
    {"cRZTextFile_WriteFormatted", 0x1c4396, 32, 0xb6ff5458, MemberAddress(&cRZTextFile::WriteFormatted)},
};
REGISTER_HOOKS(kHooks);

} // namespace
