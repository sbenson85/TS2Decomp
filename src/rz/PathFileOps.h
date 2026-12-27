#pragma once
#include "game/import_slots.h"
#include "game/owned.h"

#include <cstdint>

class cIGZString;
class cRZString;

// cRZFile's path statics that have no cRZFile member (lane QK, N-c2; QN; 261203q). RVAs are 1.18.0.187.
//
// 0x1c2068 (__cdecl): a time of the file at `path`, found with the CRT's _stat64i32 on the system code page text of the
// path. `which` 1 is the creation time, 2 the modification time and 3 the access time (each the low dword of the 64-bit
// value). 0 when the file cannot be examined, or for any other `which`.
// Callers: the packed file's open check (cGZDBSegmentPackedFile, with 2).
uint32_t __cdecl PathFileTime(const cIGZString *path, int32_t which);

// 0x1c37b1 (__cdecl): sets the modification (`which` 2) or access (3) time of the file at `path`, in seconds since 1970, and
// keeps its other time. Whether it did; false for any other `which`.
bool __cdecl PathSetTime(const cIGZString *path, int32_t which, int32_t seconds);

// 0x1c2e25 (__cdecl): deletes the file at `path`: the wide DeleteFile from the game's table of wide file functions (cRZFile's,
// RVA 0x10cb5f0) when it is filled, with the UTF-16 text, else DeleteFileA with the system code page text. Whether it
// succeeded. The original returns in al only (the rest of eax is left over).
// Callers: the write record (when it drops its temporary file), the segment's export and compaction.
bool __cdecl PathDelete(const cIGZString *path);

// ---- Temporary file names (lane QN, N-d2) ----------------------------------------------------------------------------------

// 0x1c1f9c (__cdecl): the system's temporary directory (with its trailing backslash) in `out`. The wide GetTempPathW of the
// game's table (WideFileFunctions::getTempPath, 0x10cb604) when it and GetLongPathNameW (0x10cb600) are filled: the short path
// expanded in place, then the UTF-16 text converted into `out`; else GetTempPathA (import slot 0xd9a21c), GetLongPathNameA
// (0x10cb5fc) when filled, and the text converted from the system code page. False (and `out` untouched) when the
// system call returns 0.
bool __cdecl GetTempDirectory(cIGZString *out);

// 0x1c236b (__cdecl): shortens the text to at most `maxBytes` bytes, never inside a character (RZText::CharLength with
// the default encoding finds the characters); nothing happens to a text that already fits or is empty.
void __cdecl TrimToByteLength(cRZString *text, uint32_t maxBytes);

// 0x1c23bf (__cdecl): makes a new, empty file in `directory` with a name built from `*name` (the prefix, cut to 244 bytes; "RZ_"
// when empty), the time in seconds (counting down by one for each name that is taken) and `suffix` (".tmp" when null):
// "<directory><prefix><time><suffix>". CREATE_NEW opens (access 3, creation 0, sharing 0) decide: the first name that
// opens wins, the file is closed and its full path stored in `*name`. Gives up after 10000 names (false, `*name` as it was).
bool __cdecl MakeTempFileIn(const cIGZString *directory, cIGZString *name, const cIGZString *suffix);

// 0x1c255e (__cdecl): the same in the system's temporary directory (GetTempDirectory; an empty directory text, so a relative
// name, when that fails).
bool __cdecl MakeTempFile(cIGZString *name, const cIGZString *suffix);

// ---- Path parts (lane 261203q) ---------------------------------------------------------------------------------------------

// 0x1c1e0e (__cdecl): the extension of `path` (from its last '.' after the last separator, the '.' included; empty when
// there is none), split by appbase::SplitPath, handed to `out`'s FromChar. Whether it is not empty (al only).
// Callers: the segment's file records (cGZDBSDFRecord::GetExtension), the directory segment's file name checks, the font
// system's file kind.
bool __cdecl ExtensionOf(const cIGZString *path, cIGZString *out);

// 0x1c1ea9 (__cdecl): the file name of `path` (no drive or directory), with its extension when `withExtension` is set, handed
// to `out`'s FromChar. Whether it is not empty (al only).
bool __cdecl FileNameOf(const cIGZString *path, cIGZString *out, bool withExtension);

// 0x1c27d2 (__cdecl): the CRT's _makepath: `drive`'s first character and ':', `directory` with a '\' added unless it ends in
// '\' or '/', `name`, and `extension` with a '.' added unless it starts with one, each skipped when null or empty, into
// `out` (terminated). Nothing bounds `out`: the caller gives room for every part (JoinPath sizes it from them).
void __cdecl MakePathText(char *out, const char *drive, const char *directory, const char *name, const char *extension);

// 0x1c2732 (__cdecl): `out` becomes the path MakePathText joins from the four strings' texts (a null string is empty text).
// The original joins into a 264-byte stack buffer that long parts overrun; ours sizes the buffer from the parts.
void __cdecl JoinPath(cRZString *out, const cRZString *drive, const cRZString *directory, const cRZString *name,
                      const cRZString *extension);

// ---- File creation, attributes, writability, disk space, and directory removal (lane 261213n) -------------------------------

// 0x1c116e (__cdecl): opens `path` with GENERIC_READ, shared read/write, OPEN_ALWAYS (creates it if absent). When `truncate`
// is set, seeks to 0 and calls SetEndOfFile. Closes the handle and returns whether the open succeeded (al only).
bool __cdecl PathCreateOrTouch(const cIGZString *path, bool truncate);

// 0x1c1a65 (__cdecl): free bytes available to the caller on the drive of `path` (SplitPath drive + "\\"). Tries
// WideFileFunctions::getDiskFreeSpaceEx (W), then getDiskFreeSpaceExA, then GetDiskFreeSpaceA (32-bit product, zero-extended).
uint64_t __cdecl PathFreeDiskSpace(const cIGZString *path);

// 0x1c2182 (__cdecl): whether `path` can be opened for writing (if it exists: cRZFile::Open(2, 2, 1) and Close; if it does
// not exist: PathCreateOrTouch(path, false) followed by PathDelete(path)).
bool __cdecl PathIsWritable(const cIGZString *path);

// 0x1c2269 (__cdecl): whether `prefix` is a case-insensitive path prefix of `path` ('\\' and '/' compare equal; if `prefix`
// does not end in a separator, `path` must end or have a separator immediately after `prefix`).
bool __cdecl PathIsSubpath(const char *prefix, const char *path);

// 0x1c3505 (__cdecl): updates file attributes of `path` according to `mask` and `enable`. Bit 0x2 = writable (clears/sets
// FILE_ATTRIBUTE_READONLY), 0x18 = unsupported (returns false), 0x20 = ARCHIVE, 0x40 = HIDDEN, 0x80 = SYSTEM, 0x1000 =
// READONLY. Writes back only if the resulting Win32 attribute mask changed.
bool __cdecl PathSetAttributes(const cIGZString *path, uint32_t mask, bool enable);

// 0x1c5fa0 (__cdecl): removes directory `path` (appending '\\' if not ending in '\\' or '/'). If `recursive` is true and the
// first removal fails with an error other than ERROR_FILE_NOT_FOUND (2), ERROR_PATH_NOT_FOUND (3), or ERROR_WRITE_PROTECT (19)
// while DirectoryExists is true, recursively removes subdirectories, deletes files, and retries removal.
bool __cdecl RemoveDirectoryPath(const cRZString *path, bool recursive);

// 0x1c628f (__cdecl): walks the directory tree under `path` (normalising separators to '\\'), recursing into
// subdirectories and calling PathSetAttributes on every non-directory entry. Returns the bitwise AND of all results.
bool __cdecl PrepareTreeForDelete(const cRZString *path, uint32_t mask, bool enable);

// 0x1c4a73 (__cdecl): copies the directory `from` and everything below it into `to`, which is created when `from` has any
// entry; `overwrite` replaces files that exist. Goes on after a file that can't be copied; true when every copy succeeded.
bool __cdecl CopyDirectoryTree(const cRZString *from, const cRZString *to, bool overwrite);

// The import slots the ANSI branches call through: the game's slots in the hooked game (tests bind them), kernel32's entries
// in an image-free program (standalone/owned_statics.cpp).
TS2_OWNED_STATIC(void *, d9a1f0); // DeleteFileA
TS2_OWNED_STATIC(void *, d9a21c); // GetTempPathA
TS2_OWNED_STATIC(void *, d9a1ac); // CreateFileA
TS2_OWNED_STATIC(void *, d9a1b0); // SetFilePointer
TS2_OWNED_STATIC(void *, d9a210); // SetEndOfFile
TS2_OWNED_STATIC(void *, d9a200); // GetDiskFreeSpaceA
TS2_OWNED_STATIC(void *, d9a214); // SetFileAttributesA
TS2_OWNED_STATIC(void *, d9a240); // RemoveDirectoryA
// d9a118 (GetLastError) is declared in game/import_slots.h.
