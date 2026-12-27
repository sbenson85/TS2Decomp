#include "hook/hooks.h"
#include "ts/TSNeighborhoodPaths.h"

namespace {

// Lane 261216l: neighbourhood directory path builders (__cdecl).
const HookSpec kHooks[] = {
    {"BuildNeighborhoodCharactersPath", 0xc0b150, 32, 0xcb51f9de,
     reinterpret_cast<void *>(&BuildNeighborhoodCharactersPath)},
    {"BuildNeighborhoodCharactersPathFromChars", 0xc0b1b9, 32, 0xa3057b4e,
     reinterpret_cast<void *>(&BuildNeighborhoodCharactersPathFromChars)},
    {"BuildNeighborhoodLotsPath", 0xc0b232, 32, 0xcb51f9de,
     reinterpret_cast<void *>(&BuildNeighborhoodLotsPath)},
    {"BuildNeighborhoodLotsPathFromChars", 0xc0b29b, 32, 0xa3057b4e,
     reinterpret_cast<void *>(&BuildNeighborhoodLotsPathFromChars)},
    {"BuildNeighborhoodPath", 0xc0b314, 32, 0xfda56953,
     reinterpret_cast<void *>(&BuildNeighborhoodPath)},
    {"BuildNeighborhoodPathFromChars", 0xc0b362, 32, 0x4e43d7cd,
     reinterpret_cast<void *>(&BuildNeighborhoodPathFromChars)},
    {"BuildNeighborhoodStorytellingPath", 0xc0b3c0, 32, 0xcb51f9de,
     reinterpret_cast<void *>(&BuildNeighborhoodStorytellingPath)},
    {"BuildNeighborhoodThumbnailsPath", 0xc0b429, 32, 0xcb51f9de,
     reinterpret_cast<void *>(&BuildNeighborhoodThumbnailsPath)},
    {"BuildNeighborhoodThumbnailsPathFromChars", 0xc0b492, 32, 0xa3057b4e,
     reinterpret_cast<void *>(&BuildNeighborhoodThumbnailsPathFromChars)},
};
REGISTER_HOOKS(kHooks);

} // namespace
