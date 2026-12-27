#pragma once
// What the music classes (cTSAudioMusicManager and the directories, states and playing instances it owns) share: the
// music log channel, the lists of names they hand out, and the 64-bit ids they make from names. Lane 261224b;
// docs/subsystems/audio.md.
#include "game/owned.h"
#include "gz/cIGZString.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/GameAllocator.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZStd.h"

#include <cstdint>
#include <list>

TS2_OWNED_STATIC(const char *, ff5f10); // the audio log channel's name ("TSAudio")
TS2_OWNED_STATIC(const char *, ff5f18); // the music log channel's name ("TSAudioMusic     ")

namespace music {

// Names of stations or tracks, counted (nodes from the allocator service).
using NameList = std::list<cRZAutoRefCount<cIGZString>, GZServiceAllocator<cRZAutoRefCount<cIGZString>>>;

// A report line of `file` to `channel`, through the reporter's table as every report of the game.
template <class... Args>
void Report(const char *file, const char *channel, uint32_t line, uint32_t level, const char *format, Args... args)
{
    cRZStd log(8, file, line);
    cRZStd *const report = &log;
    report->Report(channel, level, format, args...);
}

// The group a name stands for: CRC24 of the text as it is, marked as a private group.
inline uint32_t GroupOf(const char *name) { return StringKeyParser::Crc24(name, false) | 0xff000000u; }

// The word a name stands for: CRC32 of the lowercased text.
inline uint32_t WordOf(const char *name) { return StringKeyParser::Crc32(name, true); }

// The 64-bit id of a name: its group in the low word, its word in the high one.
inline uint64_t IdOf(const char *name)
{
    const uint64_t high = WordOf(name);
    return high << 32 | GroupOf(name);
}

inline uint32_t LowWord(uint64_t id) { return static_cast<uint32_t>(id); }
inline uint32_t HighWord(uint64_t id) { return static_cast<uint32_t>(id >> 32); }

// The property set resources with the music settings: type and group words, then the name's.
constexpr uint32_t kSettingsType = 0xebfee33f, kSettingsGroup = 0x4c1940c5;
// cIGZPropertySetString.
constexpr uint32_t kSettingsIid = 0x4bb0d269;

} // namespace music
