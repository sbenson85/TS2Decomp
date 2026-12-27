#include "rz/cRZTextFile.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <new>

// Our vtable under a C name (cRZTextFile::OwnVTable, the header): the compiler's table for the class.
#pragma comment(linker, "/alternatename:_ts2_cRZTextFile_vftable=??_7cRZTextFile@@6B@")

namespace {

// The first two bytes of a file, read as a little-endian uint16: FE FF (big-endian UTF-16) and
// FF FE (little-endian UTF-16).
constexpr uint16_t kBomBigEndian = 0xfffe;
constexpr uint16_t kBomLittleEndian = 0xfeff;

} // namespace

// Construction and destruction ------------------------------------------------------------------

cRZTextFile::cRZTextFile()
{
    SetBuffering(kBufferSize, kBufferSize);
}

cRZTextFile::cRZTextFile(const cIGZString &path) : cRZFile(path)
{
    SetBuffering(kBufferSize, kBufferSize);
}

cRZTextFile::cRZTextFile(const char *path) : cRZFile(path)
{
    SetBuffering(kBufferSize, kBufferSize);
}

// Open ------------------------------------------------------------------------------------------

bool cRZTextFile::Open(uint32_t access, uint32_t creation, uint32_t sharing)
{
    if (!cRZFile::Open(access, creation, sharing)) return false;
    // A file shorter than two bytes has no mark (and the read below is skipped).
    if (Length() < 2) return true;
    // Read as a 16-bit value: the original zeroes a 4-byte local and compares only its low word.
    uint16_t mark = 0;
    if (!Read(&mark, 2)) return true;
    if (mark == kBomBigEndian || mark == kBomLittleEndian) {
        mCharSize = 2;
        mByteOrderMark = true;  // the read position stays after the mark
    } else {
        SeekToPosition(0);
    }
    return true;
}

bool cRZTextFile::WriteLine(const char *text, uint32_t length)
{
    if (!Write(text, length)) return false;
    if (mCharSize == 2) {
        const uint16_t lineEnd[2] = {0x0d, 0x0a};
        return Write(lineEnd, 4);
    }
    const uint16_t lineEnd = 0x0a0d;
    return Write(&lineEnd, 2);
}

bool __cdecl cRZTextFile::WriteFormatted(const char *format, ...)
{
    constexpr int kStackSize = 0x400;
    constexpr int kMaxHeapSize = 100000;

    char stackBuf[kStackSize];
    std::memset(stackBuf, 0, sizeof(stackBuf));

    va_list args;
    va_start(args, format);
    int length = _vsnprintf(stackBuf, kStackSize, format, args);
    va_end(args);

    char *heapBuf = nullptr;
    const char *text = stackBuf;

    if (length >= kStackSize) {
        heapBuf = new char[kStackSize + 1];
        va_start(args, format);
        _vsnprintf(heapBuf, kStackSize + 1, format, args);
        va_end(args);
        text = heapBuf;
    } else if (length < 0) {
        for (int size = 0x800; size < kMaxHeapSize; size *= 2) {
            delete[] heapBuf;
            heapBuf = new char[static_cast<size_t>(size)];
            va_start(args, format);
            length = _vsnprintf(heapBuf, static_cast<size_t>(size), format, args);
            va_end(args);
            if (length >= 0) {
                break;
            }
        }
        text = heapBuf;
        if (length < 0) {
            delete[] heapBuf;
            return true;
        }
    }

    WriteLine(text, static_cast<uint32_t>(length));
    delete[] heapBuf;
    return true;
}

// The game's RVAs (the header): each runs the member qualified.
using A = cRZTextFileAdapters;

A::Self *__fastcall A::Construct(Self *self, void *) { return ::new (self) Self(); }
A::Self *__fastcall A::ConstructChar(Self *self, void *, const char *path) { return ::new (self) Self(path); }
A::Self *__fastcall A::ConstructString(Self *self, void *, const cIGZString &path) { return ::new (self) Self(path); }
// The implicit destructor is emitted in each object that uses it, so the deleting destructor calls the hooked
// out-of-line copy (0x1bab55), as the game's does.
__declspec(noinline) void __fastcall A::Destructor(Self *self, void *) { [[msvc::forceinline_calls]] self->Self::~Self(); }
A::Self *__fastcall A::DeletingDestructor(Self *self, void *edx, uint32_t flags)
{
    Destructor(self, edx); // edx: the unused register parameter, passed on as it came
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall A::Open(Self *self, void *, uint32_t access, uint32_t creation, uint32_t sharing)
{
    [[msvc::forceinline_calls]] return self->Self::Open(access, creation, sharing);
}
