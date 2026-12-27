#pragma once
#include "game/owned.h"
#include "rz/cRZFile.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <string>

// cRZFile with text support: a byte-order mark is looked for when the file is opened, and two
// line buffers (narrow and wide) and a cRZString sit after the base class.
// Original vtable: RVA 0xda43c4 (1.18.0.187), 34 slots, the same as cRZFile's apart from slots 3
// (Open) and 33 (deleting destructor). Its instance is 0xf4 bytes.
class cRZTextFile : public cRZFile {
public:
    static constexpr uint32_t kVTable = 0xda43c4; // the game's
    // Ours: the table our constructors store (a vtable pair with 0xda43c4, tests/vt_pairs.cpp).
    static const void *OwnVTable();
    static constexpr uint32_t kSize = 0xf4;
    static constexpr int32_t kBufferSize = 0x1000; // the buffer sizes the constructors set

    cRZTextFile();                                 // 0x1c3f3e
    explicit cRZTextFile(const char *path);        // 0x1c3ec4
    explicit cRZTextFile(const cIGZString &path);  // 0x1c3e4a
    // The destructor is implicit (0x1bab55; slot 33 deletes, 0x1c3ff8): it destroys the members, then cRZFile.

    bool Open(uint32_t access, uint32_t creation, uint32_t sharing) override; // slot 3, 0x1c401a

    // 0x1c4347: writes the text (Write, slot 16), then the line end in a second Write: CR LF as two bytes, or as two
    // UTF-16 units when the character size is 2. Stops after the first when that fails; returns the last Write's result.
    bool WriteLine(const char *text, uint32_t length);

    // 0x1c4396 (__cdecl variadic): formats via _vsnprintf into a 1024-byte stack buffer (growing on the heap up to
    // 100000 bytes if needed), writes the resulting line via WriteLine, and returns true.
    bool __cdecl WriteFormatted(const char *format, ...);

    // The line readers (app/ReportBlockers.h has the details; defined in app/ReportBlockers.size.cpp).
    bool ReadLine(cIGZString &out);                 // 0x1c408f: the next line into `out`
    bool ReadLine(char *buffer, uint32_t &length);  // 0x1c42bf: the next line, at most `length` bytes of it

    // The constructors clear both. Open only sets them when the file starts with a UTF-16
    // byte-order mark (the two bytes read as 0xfffe or 0xfeff); it never clears them.
    int32_t mCharSize = 0;          // 0x9c: 2 after a byte-order mark
    bool mByteOrderMark = false;    // 0xa0: true after a byte-order mark
    std::string mLine;              // 0xa4: narrow line buffer
    std::u16string mWide;           // 0xbc: wide line buffer
    cRZString mText;                // 0xd4
};

static_assert(sizeof(cRZTextFile) == cRZTextFile::kSize, "cRZTextFile size");
static_assert(offsetof(cRZTextFile, mCharSize) == 0x9c, "cRZTextFile layout");
static_assert(offsetof(cRZTextFile, mByteOrderMark) == 0xa0, "cRZTextFile layout");
static_assert(offsetof(cRZTextFile, mLine) == 0xa4, "cRZTextFile layout");
static_assert(offsetof(cRZTextFile, mWide) == 0xbc, "cRZTextFile layout");
static_assert(offsetof(cRZTextFile, mText) == 0xd4, "cRZTextFile layout");

// The game's RVAs (src/hook/tables/cRZTextFile.cpp): each runs the member qualified (cRZFileAdapters, cRZFile.h).
struct cRZTextFileAdapters {
    using Self = cRZTextFile;
    static Self *__fastcall Construct(Self *self, void *);                                 // 0x1c3f3e
    static Self *__fastcall ConstructChar(Self *self, void *, const char *path);           // 0x1c3ec4
    static Self *__fastcall ConstructString(Self *self, void *, const cIGZString &path);   // 0x1c3e4a
    static void __fastcall Destructor(Self *self, void *);                                 // 0x1bab55
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);        // 0x1c3ff8
    static bool __fastcall Open(Self *self, void *, uint32_t access, uint32_t creation, uint32_t sharing);
};

extern "C" const OwnedVTable ts2_cRZTextFile_vftable;
inline const void *cRZTextFile::OwnVTable() { return &ts2_cRZTextFile_vftable; }
