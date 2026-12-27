#pragma once
// The log lines of cTSAudioAmbienceSystem and cTSAudioAmbienceLayer.
#include "game/owned.h"
#include "rz/cRZStd.h"

#include <cstdint>

TS2_OWNED_STATIC(const char *, ff5f10); // the audio log channel, "TSAudio"
TS2_OWNED_STATIC(const char *, ff5f14); // the ambience log channel, "TSAudioAmbience" padded with blanks

namespace audioambience {

inline const char *AudioLogChannel() { return ts2_rva_ff5f10; }
inline const char *AmbienceLogChannel() { return ts2_rva_ff5f14; }

enum LogLevel : uint32_t { kProblem = 2, kDetail = 5 };

// Each line names its source file; Report is called through the table.
template <class... A>
void Report(const char *file, uint32_t line, const char *channel, LogLevel level, const char *format, A... args)
{
    cRZStd log(8, file, line);
    cRZStd *const report = &log;
    report->Report(channel, level, format, args...);
}

} // namespace audioambience
