#include "ui/UISounds.h"

#include "gz/cHitTrackPlayerServices.h" // GetCachedSoundSystem
#include "rz/StringKeyParser.h"

namespace {

// cIGZSndSys's events
constexpr uint32_t kPlayEvent = 1;
constexpr uint32_t kStopEvent = 2;

constexpr uint32_t kNamedSound = 0xff000000; // with the 24-bit hash of the name: the sound's id

} // namespace

// 0x743ed4
bool __cdecl PlayUISound(const char *name, uint32_t player)
{
    if (!name || !GetCachedSoundSystem()) return false;
    return GetCachedSoundSystem()->PostEvent(kPlayEvent, StringKeyParser::Crc24(name, false) | kNamedSound, player, 0, 0);
}

// 0x744860
bool __cdecl StopUISounds(uint32_t player)
{
    return GetCachedSoundSystem() && GetCachedSoundSystem()->PostEvent(kStopEvent, player, 0, 0, 0);
}
