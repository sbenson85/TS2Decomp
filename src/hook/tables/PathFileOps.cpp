#include "hook/hooks.h"
#include "rz/PathFileOps.h"

namespace {

// Lane QK (N-c2): two of cRZFile's path statics, __cdecl; lane QN (N-d2): the temporary file names.
const HookSpec kHooks[] = {
    {"PathFileTime", 0x1c2068, 32, 0x4a09f73b, reinterpret_cast<void *>(&PathFileTime)},
    {"PathDelete", 0x1c2e25, 32, 0x3ef72e18, reinterpret_cast<void *>(&PathDelete)},
    {"GetTempDirectory", 0x1c1f9c, 32, 0x047f6d99, reinterpret_cast<void *>(&GetTempDirectory)},
    {"TrimToByteLength", 0x1c236b, 32, 0x4a37c08b, reinterpret_cast<void *>(&TrimToByteLength)},
    {"MakeTempFileIn", 0x1c23bf, 32, 0x84d59812, reinterpret_cast<void *>(&MakeTempFileIn)},
    {"MakeTempFile", 0x1c255e, 32, 0x95020a78, reinterpret_cast<void *>(&MakeTempFile)},
    // Lane 261203q: the path parts.
    {"ExtensionOf", 0x1c1e0e, 32, 0x8d89c611, reinterpret_cast<void *>(&ExtensionOf)},
    {"FileNameOf", 0x1c1ea9, 32, 0x1fc3a241, reinterpret_cast<void *>(&FileNameOf)},
    {"MakePathText", 0x1c27d2, 32, 0xd9a78b18, reinterpret_cast<void *>(&MakePathText)},
    {"JoinPath", 0x1c2732, 32, 0x963412c5, reinterpret_cast<void *>(&JoinPath)},
    // Lane 261213n: file creation, disk space, writability, subpath, attributes, and directory removal.
    {"PathCreateOrTouch", 0x1c116e, 32, 0xc99f1d42, reinterpret_cast<void *>(&PathCreateOrTouch)},
    {"PathFreeDiskSpace", 0x1c1a65, 32, 0xe7df7560, reinterpret_cast<void *>(&PathFreeDiskSpace)},
    {"PathIsWritable", 0x1c2182, 32, 0x2be5540e, reinterpret_cast<void *>(&PathIsWritable)},
    {"PathIsSubpath", 0x1c2269, 32, 0xed6cc756, reinterpret_cast<void *>(&PathIsSubpath)},
    {"PathSetAttributes", 0x1c3505, 32, 0xc91b8b3f, reinterpret_cast<void *>(&PathSetAttributes)},
    {"RemoveDirectoryPath", 0x1c5fa0, 32, 0x40ce20a3, reinterpret_cast<void *>(&RemoveDirectoryPath)},
    // Lane 261216l: recursive directory attribute preparation helper.
    {"PrepareTreeForDelete", 0x1c628f, 32, 0xa147a43b, reinterpret_cast<void *>(&PrepareTreeForDelete)},
    // Lane 261222ze: the recursive directory copy.
    {"CopyDirectoryTree", 0x1c4a73, 32, 0x290d0b0f, reinterpret_cast<void *>(&CopyDirectoryTree)},
    {"PathSetTime", 0x1c37b1, 32, 0xca8457e8, reinterpret_cast<void *>(&PathSetTime)},
};
REGISTER_HOOKS(kHooks);

} // namespace
