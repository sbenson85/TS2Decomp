#define _CRT_SECURE_NO_WARNINGS // the original uses the unchecked _vsnprintf family: so do we
#include "gz/MaterialCommandThrowers.h"

#include "gz/CommandParser.h" // cError
#include "gz/cIGZUnknown.h"

#include <cstdarg>
#include <cstdio>

namespace nGZSceneGraph {

namespace cp = nGZCommandParser;

namespace {
char (&TextureErrorBuffer())[0x800] { return ts2_rva_10f7bc8; }
char (&ReleasingErrorBuffer())[0x800] { return ts2_rva_10f83c8; }
} // namespace

void __cdecl ThrowIfNullTexture(const void *p, const char *fmt, ...)
{
    if (p) return;
    constexpr int kBufferSize = sizeof(TextureErrorBuffer());
    char *const message = TextureErrorBuffer();
    va_list ap;
    va_start(ap, fmt);
    // ORIGINAL-BUG: as nGZCommandParser::ThrowUnless (an unterminated message at 2048 characters, and the message used
    // as the error's format string, its arguments the words the original's frame holds: the same frame as ThrowUnless's).
    _vsnprintf(message, kBufferSize, fmt, ap);
    va_end(ap);
    // The original passes its va_list word after va_end has cleared it (MSVC's va_end nulls the pointer): pass that 0.
    throw cp::cError(message, message, static_cast<uint32_t>(kBufferSize), fmt, 0u, cp::cError::VTable(), 0u, 0u, 0u, 0u, 0u, 0xfu, 0u);
}

void __cdecl ThrowIfNullReleasing(cIGZUnknown *p, const char *fmt, ...)
{
    if (p) {
        p->Release();
        return;
    }
    constexpr int kBufferSize = sizeof(ReleasingErrorBuffer());
    char *const message = ReleasingErrorBuffer();
    va_list ap;
    va_start(ap, fmt);
    // ORIGINAL-BUG: as ThrowIfNullTexture. This frame also holds the exception registration after the half-built error
    // (the previous handler, which depends on the caller, then the handler and the state); a message with more than
    // eleven conversions reads those, and ours passes only the eleven words both have.
    _vsnprintf(message, kBufferSize, fmt, ap);
    va_end(ap);
    // The original passes its va_list word after va_end has cleared it (MSVC's va_end nulls the pointer): pass that 0.
    throw cp::cError(message, message, static_cast<uint32_t>(kBufferSize), fmt, 0u, cp::cError::VTable(), 0u, 0u, 0u, 0u, 0u, 0xfu);
}

} // namespace nGZSceneGraph
