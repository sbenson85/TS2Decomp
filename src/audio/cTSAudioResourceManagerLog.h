#pragma once
// The log lines of cTSAudioResourceManager's two sources.
#include "game/owned.h"
#include "rz/cRZStd.h"

#include <cstdint>

TS2_OWNED_STATIC(const char *, ff5f10); // the audio log channel, "TSAudio"

namespace audioresources {

inline const char *AudioLogChannel() { return ts2_rva_ff5f10; }

enum LogLevel : uint32_t { kProblem = 2, kDetail = 5 };

// The original names its source file in each line; Report is called through the table.
template <class... A> void Log(uint32_t line, LogLevel level, const char *format, A... args)
{
    cRZStd log(8, "C:\\dev\\sims2remaster\\DL\\TS\\TSAudioD\\source\\TSAudioResourceManager.cpp", line);
    cRZStd *const report = &log;
    report->Report(AudioLogChannel(), level, format, args...);
}

} // namespace audioresources
