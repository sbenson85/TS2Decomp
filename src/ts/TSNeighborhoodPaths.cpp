#include "ts/TSNeighborhoodPaths.h"

#include "app/AppInit.h"
#include "gz/cIGZString.h"

#include <cstring>

namespace {

constexpr uint32_t kUserNeighborhoodsOptionId = 0x4c4324c5u;
constexpr uint32_t kBaseNeighborhoodsOptionId = 0x8ce453edu;
constexpr char kPathSeparator = '/';

constexpr char kCharactersDir[] = "Characters";
constexpr char kLotsDir[] = "Lots";
constexpr char kStorytellingDir[] = "Storytelling";
constexpr char kThumbnailsDir[] = "Thumbnails";

bool BuildPath(const cIGZString *name, cIGZString *out, bool userData, int32_t mask, const char *subdir,
               uint32_t subdirLen)
{
    if (!out) return false;
    const uint32_t optionId = userData ? kUserNeighborhoodsOptionId : kBaseNeighborhoodsOptionId;
    appinit::GetAppOptionText(optionId, out, 1, 0, mask);
    out->Append(*name);
    out->Append(&kPathSeparator, 1);
    if (subdir) {
        out->Append(subdir, subdirLen);
        out->Append(&kPathSeparator, 1);
    }
    return true;
}

bool BuildPathFromChars(const char *name, cIGZString *out, bool userData, int32_t mask, const char *subdir,
                        uint32_t subdirLen)
{
    if (!out) return false;
    const uint32_t optionId = userData ? kUserNeighborhoodsOptionId : kBaseNeighborhoodsOptionId;
    appinit::GetAppOptionText(optionId, out, 1, 0, mask);
    out->Append(name, static_cast<uint32_t>(std::strlen(name)));
    out->Append(&kPathSeparator, 1);
    if (subdir) {
        out->Append(subdir, subdirLen);
        out->Append(&kPathSeparator, 1);
    }
    return true;
}

} // namespace

// 0xc0b150 (__cdecl)
bool __cdecl BuildNeighborhoodCharactersPath(const cIGZString *name, cIGZString *out, bool userData, int32_t mask)
{
    return BuildPath(name, out, userData, mask, kCharactersDir, sizeof(kCharactersDir) - 1);
}

// 0xc0b1b9 (__cdecl)
bool __cdecl BuildNeighborhoodCharactersPathFromChars(const char *name, cIGZString *out, bool userData, int32_t mask)
{
    return BuildPathFromChars(name, out, userData, mask, kCharactersDir, sizeof(kCharactersDir) - 1);
}

// 0xc0b232 (__cdecl)
bool __cdecl BuildNeighborhoodLotsPath(const cIGZString *name, cIGZString *out, bool userData, int32_t mask)
{
    return BuildPath(name, out, userData, mask, kLotsDir, sizeof(kLotsDir) - 1);
}

// 0xc0b29b (__cdecl)
bool __cdecl BuildNeighborhoodLotsPathFromChars(const char *name, cIGZString *out, bool userData, int32_t mask)
{
    return BuildPathFromChars(name, out, userData, mask, kLotsDir, sizeof(kLotsDir) - 1);
}

// 0xc0b314 (__cdecl)
bool __cdecl BuildNeighborhoodPath(const cIGZString *name, cIGZString *out, bool userData, int32_t mask)
{
    return BuildPath(name, out, userData, mask, nullptr, 0);
}

// 0xc0b362 (__cdecl)
bool __cdecl BuildNeighborhoodPathFromChars(const char *name, cIGZString *out, bool userData, int32_t mask)
{
    return BuildPathFromChars(name, out, userData, mask, nullptr, 0);
}

// 0xc0b3c0 (__cdecl)
bool __cdecl BuildNeighborhoodStorytellingPath(const cIGZString *name, cIGZString *out, bool userData, int32_t mask)
{
    return BuildPath(name, out, userData, mask, kStorytellingDir, sizeof(kStorytellingDir) - 1);
}

// 0xc0b429 (__cdecl)
bool __cdecl BuildNeighborhoodThumbnailsPath(const cIGZString *name, cIGZString *out, bool userData, int32_t mask)
{
    return BuildPath(name, out, userData, mask, kThumbnailsDir, sizeof(kThumbnailsDir) - 1);
}

// 0xc0b492 (__cdecl)
bool __cdecl BuildNeighborhoodThumbnailsPathFromChars(const char *name, cIGZString *out, bool userData, int32_t mask)
{
    return BuildPathFromChars(name, out, userData, mask, kThumbnailsDir, sizeof(kThumbnailsDir) - 1);
}
