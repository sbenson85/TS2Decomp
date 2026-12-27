#pragma once
// Which of our own functions ran: the TS2_ENTRYTRACE build (CMakeLists.txt; its own build folder, build-entrytrace;
// docs/coverage.md, "Own functions entered"). ts2core and the hook tables are compiled with /Gh, so each of their
// functions starts with `call __penter` (src/hook/entrytrace.asm), which sets one bit for the function, however it was
// entered: from a hook, a vtable of ours, a COM factory or a direct call. Off (the default), nothing of it is built.
//
// Nothing has to be called for that: a TLS callback of the program starts the recorder before the program's own
// initialisers run and writes the file when the process ends through ExitProcess (which is how the game's CRT ends it,
// past our atexit). A process ended by TerminateProcess never gets there; StartEntryTraceWriter is for those.
//
// The file is TS2_ENTRYTRACE_OUT (a file, or a folder that exists), else ts2entries-<yyyymmdd-hhmmss>-<pid>.txt beside
// the program. tools/entrycov.py reads it with the linker map of the same link:
//   # ts2entries 1 host <the program's PE TimeDateStamp, hex; the map's `Timestamp is`>
//   <hex>             one line a function entered: its return address from __penter (start + 5), from the module's base
//   # end <n>         the number of those lines
#include <cstdint>

// Starts recording; does nothing the second time. False when there is no memory for the bitmap (nothing is recorded).
bool EntryTraceInit();

// Writes the file with what was recorded so far. False when it can't be written.
bool EntryTraceDump();

// Also writes the file every few seconds while it changes, from a thread of its own (the host, whose process may be
// ended from outside). Returns a line for the log.
const char *StartEntryTraceWriter();

// Whether __penter recorded this return address (tests).
bool EntryTraceSeen(uintptr_t returnAddress);
