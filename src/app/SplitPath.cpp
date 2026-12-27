#include "app/SplitPath.h"

#include <cstdint>
#include <cstring>

namespace appbase {
namespace {

constexpr uint32_t kMaxPart = 0xff; // the part size limit SplitPath applies

uint32_t Min255(uint32_t n)
{
    return n < kMaxPart ? n : kMaxPart;
}

// strncpy of n bytes and a terminator at [n]; n is at most 255 here and the text has no NUL before
// it, so a plain copy gives the same bytes.
void CopyPart(char *out, const char *from, uint32_t n)
{
    std::memcpy(out, from, n);
    out[n] = 0;
}

} // namespace

// ---- 0x1c3a97 ----

void __cdecl SplitPath(const char *path, char *drive, char *dir, char *name, char *ext)
{
    const char *dot = nullptr;
    if (std::strlen(path) >= 1 && path[1] == ':') {
        if (drive) {
            std::memcpy(drive, path, 2);
            drive[2] = 0;
        }
        path += 2;
    } else if (drive) {
        drive[0] = 0;
    }
    const char *nameStart = path;
    const char *end = path;
    const char *lastSeparator = nullptr;
    for (; *end; ++end) {
        if (*end == '\\' || *end == '/') lastSeparator = end + 1;
        else if (*end == '.') dot = end;
    }
    if (lastSeparator) {
        if (dir) CopyPart(dir, path, Min255(static_cast<uint32_t>(lastSeparator - path)));
        nameStart = lastSeparator;
    } else if (dir) {
        dir[0] = 0;
    }
    // A dot before the name start (in the directory part) is no extension.
    if (dot && dot >= nameStart) {
        if (name) CopyPart(name, nameStart, Min255(static_cast<uint32_t>(dot - nameStart)));
        if (ext) CopyPart(ext, dot, Min255(static_cast<uint32_t>(end - dot)));
    } else {
        if (name) CopyPart(name, nameStart, Min255(static_cast<uint32_t>(end - nameStart)));
        if (ext) ext[0] = 0;
    }
}

} // namespace appbase
