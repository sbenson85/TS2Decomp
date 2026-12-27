#pragma once

#include <cstdint>

class cIGZString;

// Neighbourhood directory path builders (lane 261216l; RVAs 1.18.0.187).
// Each queries GetAppOptionText with 0x4c4324c5 (user data root) when `userData` is true, or
// 0x8ce453ed (base/install root) when false, then appends the neighbourhood name, '/', and the
// optional subdirectory name followed by '/'. Returns false without touching anything if `out` is null.

// 0xc0b150 (__cdecl): "<root><name>/Characters/"
bool __cdecl BuildNeighborhoodCharactersPath(const cIGZString *name, cIGZString *out, bool userData, int32_t mask);

// 0xc0b1b9 (__cdecl): "<root><name>/Characters/"
bool __cdecl BuildNeighborhoodCharactersPathFromChars(const char *name, cIGZString *out, bool userData, int32_t mask);

// 0xc0b232 (__cdecl): "<root><name>/Lots/"
bool __cdecl BuildNeighborhoodLotsPath(const cIGZString *name, cIGZString *out, bool userData, int32_t mask);

// 0xc0b29b (__cdecl): "<root><name>/Lots/"
bool __cdecl BuildNeighborhoodLotsPathFromChars(const char *name, cIGZString *out, bool userData, int32_t mask);

// 0xc0b314 (__cdecl): "<root><name>/"
bool __cdecl BuildNeighborhoodPath(const cIGZString *name, cIGZString *out, bool userData, int32_t mask);

// 0xc0b362 (__cdecl): "<root><name>/"
bool __cdecl BuildNeighborhoodPathFromChars(const char *name, cIGZString *out, bool userData, int32_t mask);

// 0xc0b3c0 (__cdecl): "<root><name>/Storytelling/"
bool __cdecl BuildNeighborhoodStorytellingPath(const cIGZString *name, cIGZString *out, bool userData, int32_t mask);

// 0xc0b429 (__cdecl): "<root><name>/Thumbnails/"
bool __cdecl BuildNeighborhoodThumbnailsPath(const cIGZString *name, cIGZString *out, bool userData, int32_t mask);

// 0xc0b492 (__cdecl): "<root><name>/Thumbnails/"
bool __cdecl BuildNeighborhoodThumbnailsPathFromChars(const char *name, cIGZString *out, bool userData, int32_t mask);
