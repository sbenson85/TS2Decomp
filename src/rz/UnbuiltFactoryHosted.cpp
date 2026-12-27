// The factory of a class we haven't built, where the game's image is mapped (ts2host, the differential tests): the game's.
// By itself in a file, so that a program with standalone/unbuilt_factories.cpp doesn't take this one from the library.
#include "game/game.h"
#include "rz/COMDirectors.h"

namespace comdir {

void *UnbuiltFactory(uint32_t gameRva)
{
    return GameAddress<void>(gameRva);
}

} // namespace comdir
