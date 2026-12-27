#pragma once
#include "game/owned.h"
#include "game/import_slots.h"
#include "rz/cRZIStream.h"
#include "rz/cRZOStream.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <fstream>

class cIGZString;

// The text and file streams built on cRZOStream and cRZIStream. RVAs are 1.18.0.187.
//
// The streams are real classes on cRZOStream (cIGZOStream) and cRZIStream (cIGZIStream): their constructors store our
// compiler's tables, the game's tables (0xda2b4c, 0xda2bb0, 0xda2c14, 0xda2c78) reach the same members through the
// hooks.
//
// cRZTextOStream (0x10 bytes, vtable 0xda2b4c) writes every value as text: each setter formats it into a local
// cRZString with cRZString::Sprintf and a format string the game keeps behind a pointer cell, then writes the text
// through slot 14 (SetRZCharStr), which this class leaves pure (_purecall), as it does Flush; subclasses supply them.
//
// cRZTextODSStream (0x10 bytes, vtable 0xda2bb0) is a text stream whose slot 14 is OutputDebugStringA.
//
// cRZOFStream (0x18 bytes, vtable 0xda2c14) owns a heap std::ofstream. Constructed binary, each setter is cRZOStream's
// (raw bytes through slot 17, its SetVoid = ofstream::write); otherwise cRZTextOStream's (text through slot 14 =
// operator<<). cDebugStream (rz/cDebugStream.h) derives from it.
//
// cRZIFStream (0x18 bytes, vtable 0xda2c78) owns a heap std::ifstream (skipws cleared). Binary, each getter is
// cRZIStream's (raw bytes through slot 17, its GetVoid = istream::read); otherwise the value is extracted as text with
// operator>>. Every getter returns rdstate() == 0.
//
// Our std::ofstream/ifstream are the same MSVC 14.40 classes as the game's (the size checks are in
// RZFileStreams.size.cpp); the game never touches the stream pointer outside these members.
//
// Return widths: the text setters answer slot 14's byte, zero-extended into the interface's word (the original leaves
// the rest of eax as the callee left it; no caller reads more than the byte).

class cRZTextOStream : public cRZOStream {
public:
    static constexpr uint32_t kVTable = 0xda2b4c;
    static const void *OwnVTable(); // ours: the word our constructor stores (a vtable pair, tests/vt_pairs.cpp)
    // The format strings are read through pointer cells (owned statics, below), SetVoid's hex dump strings are owned
    // statics too.
    static constexpr uint32_t kHexDumpBytesPerLine = 25;
    static constexpr uint32_t kHexDumpBufferSize = 0x104;

    // 0x1b4fab (matched to a library body, not hooked): cRZOStream's default constructor, then this table.
    cRZTextOStream();
    // 0x1b5319: cRZOStream's destructor. The deleting destructor (slot 21, 0x1b5848) frees 0x10.
    ~cRZTextOStream() noexcept(false) override;

    // Each setter formats its value and returns slot 14's result.
    uint32_t SetSint8(int8_t value) override;     // slot 4, 0x1b63f6: "%d"
    uint32_t SetUint8(uint8_t value) override;    // slot 5, 0x1b65c3: "%u"
    uint32_t SetSint16(int16_t value) override;   // slot 6, 0x1b624d
    uint32_t SetUint16(uint16_t value) override;  // slot 7, 0x1b648d
    uint32_t SetSint32(int32_t value) override;   // slot 8, 0x1b62dd
    uint32_t SetUint32(uint32_t value) override;  // slot 9, 0x1b64f0
    uint32_t SetSint64(int64_t value) override;   // slot 10, 0x1b6383 (ret 8): "%lld"
    uint32_t SetUint64(uint64_t value) override;  // slot 11, 0x1b655f (ret 8): "%llu"
    uint32_t SetFloat32(float value) override;    // slot 12, 0x1b600b: "%g"
    // Slot 13, 0x1b609a (ret 8). The value is narrowed to float before it is formatted.
    uint32_t SetFloat64(double value) override;
    // Slot 14: pure here (the game's table holds _purecall); each subclass writes the text its way.
    uint8_t SetRZCharStr(const char *text) override = 0;
    // Slot 15, 0x1b6153: slot 14 with the string's ToChar.
    uint32_t SetGZStr(const cIGZString *text) override;
    // Slot 17, 0x1b6648 (ret 8): a hex dump. The header, then each byte (as a sign-extended int) with the byte format,
    // a newline after every 25th byte, and a final newline; each through slot 14. Stops at the first failed write.
    // Returns 1, or 0 when a write failed.
    uint32_t SetVoid(const void *data, uint32_t size) override;
    // Slot 18 (0x144910, a body shared with other classes, not hooked): 1.
    uint32_t GetError() override;

private:
    uint8_t WriteText(const char *text); // slot 14
    uint8_t WriteFormatted(const char *format, int32_t value);
};
static_assert(sizeof(cRZTextOStream) == 0x10, "cRZTextOStream adds no fields");

class cRZTextODSStream : public cRZTextOStream {
public:
    static constexpr uint32_t kVTable = 0xda2bb0;
    static const void *OwnVTable();

    cRZTextODSStream();                              // 0x1b4f99: the text stream's constructor, then this table
    ~cRZTextODSStream() noexcept(false) override;    // 0x1b530e; the deleting destructor (slot 21, 0x1b5829) frees 0x10

    // Slot 3 (0x140fe0, shared, not hooked): nothing. The original leaves eax as it found it; ours answers 0.
    uint32_t Flush() override;
    uint8_t SetRZCharStr(const char *text) override; // slot 14, 0x1b61fe (ret 4): OutputDebugStringA(text); 1
};
static_assert(sizeof(cRZTextODSStream) == 0x10, "cRZTextODSStream adds no fields");

class cRZOFStream : public cRZTextOStream {
public:
    static constexpr uint32_t kVTable = 0xda2c14;
    static const void *OwnVTable();
    static constexpr int kShareDenyNone = 0x40; // _SH_DENYNO

    // 0x1b4dd2 (ret 0x14): opens `path` (converted with RZText::ConvertStringToString, encoding -1). The open mode is
    // computed from the raw argument bytes: ((append ^ 1) * 8 + 8) | (binary << 5) | out, so append 0 is trunc, 1 is
    // app. Then the flags and SetByteOrder(order). A failed allocation leaves no stream.
    cRZOFStream(const cIGZString &path, uint8_t binary, uint32_t order, uint8_t autoFlush, uint8_t append);
    // 0x1b4e80 (ret 0x14): the same from a char string (a cRZString built from it first).
    cRZOFStream(const char *path, uint8_t binary, uint32_t order, uint8_t autoFlush, uint8_t append);
    // 0x1b52d8: deletes the std::ofstream (if any). The deleting destructor (slot 21, 0x1b57eb) frees 0x18.
    ~cRZOFStream() noexcept(false) override;

    // Slot 3, 0x1b5939: ostream::flush. The original leaves flush's stream reference in eax; ours answers 0.
    uint32_t Flush() override;
    // Binary: cRZOStream's setter; text: cRZTextOStream's. The result is the callee's.
    uint32_t SetSint8(int8_t value) override;      // slot 4, 0x1b63d8
    uint32_t SetUint8(uint8_t value) override;     // slot 5, 0x1b65b4
    uint32_t SetSint16(int16_t value) override;    // slot 6, 0x1b620d
    uint32_t SetUint16(uint16_t value) override;   // slot 7, 0x1b644a
    uint32_t SetSint32(int32_t value) override;    // slot 8, 0x1b62a1
    uint32_t SetUint32(uint32_t value) override;   // slot 9, 0x1b64e1
    uint32_t SetSint64(int64_t value) override;    // slot 10, 0x1b632f (ret 8)
    uint32_t SetUint64(uint64_t value) override;   // slot 11, 0x1b6542 (ret 8)
    uint32_t SetFloat32(float value) override;     // slot 12, 0x1b5fdb
    uint32_t SetFloat64(double value) override;    // slot 13, 0x1b6069 (ret 8)
    // Slot 14, 0x1b616d: text: operator<< and !fail(); binary: slot 17 with strlen(text). Then, with auto-flush, slot
    // 3. Returns the write's result.
    uint8_t SetRZCharStr(const char *text) override;
    uint32_t SetGZStr(const cIGZString *text) override; // slot 15, 0x1b6109
    // Slot 17, 0x1b661f (ret 8): ofstream::write; returns rdstate() == 0.
    uint32_t SetVoid(const void *data, uint32_t size) override;
    // Slot 18, 0x1b5941 (one body with cRZIFStream's, not hooked): rdstate() != 0.
    uint32_t GetError() override;

protected:
    std::ofstream *mStream; // +0x10 (the offsets are checked in the constructor)
    uint8_t mBinary;        // +0x14
    uint8_t mAutoFlush;     // +0x15
};
static_assert(sizeof(cRZOFStream) == 0x18, "cRZOFStream is 0x18 bytes");

// The hook rows' entry points (__thiscall bodies as __fastcall with the unused edx): each runs our member on the object
// it is given, qualified, so the virtual calls inside go through the object's own table (the game's on a game-built
// object).
struct cRZTextOStreamAdapters {
    static cRZTextOStream *__fastcall DeletingDestructor(cRZTextOStream *self, void *, uint32_t flags);
    static uint32_t __fastcall SetSint8(cRZTextOStream *self, void *, int8_t value);
    static uint32_t __fastcall SetUint8(cRZTextOStream *self, void *, uint8_t value);
    static uint32_t __fastcall SetSint16(cRZTextOStream *self, void *, int16_t value);
    static uint32_t __fastcall SetUint16(cRZTextOStream *self, void *, uint16_t value);
    static uint32_t __fastcall SetSint32(cRZTextOStream *self, void *, int32_t value);
    static uint32_t __fastcall SetUint32(cRZTextOStream *self, void *, uint32_t value);
    static uint32_t __fastcall SetSint64(cRZTextOStream *self, void *, int64_t value);
    static uint32_t __fastcall SetUint64(cRZTextOStream *self, void *, uint64_t value);
    static uint32_t __fastcall SetFloat32(cRZTextOStream *self, void *, float value);
    static uint32_t __fastcall SetFloat64(cRZTextOStream *self, void *, double value);
    static uint32_t __fastcall SetGZStr(cRZTextOStream *self, void *, const cIGZString *text);
    static uint32_t __fastcall SetVoid(cRZTextOStream *self, void *, const void *data, uint32_t size);
};

struct cRZTextODSStreamAdapters {
    static cRZTextODSStream *__fastcall DeletingDestructor(cRZTextODSStream *self, void *, uint32_t flags);
    static uint8_t __fastcall SetRZCharStr(cRZTextODSStream *self, void *, const char *text);
};

struct cRZOFStreamAdapters {
    static cRZOFStream *__fastcall DeletingDestructor(cRZOFStream *self, void *, uint32_t flags);
    static uint32_t __fastcall Flush(cRZOFStream *self, void *);
    static uint32_t __fastcall SetSint8(cRZOFStream *self, void *, int8_t value);
    static uint32_t __fastcall SetUint8(cRZOFStream *self, void *, uint8_t value);
    static uint32_t __fastcall SetSint16(cRZOFStream *self, void *, int16_t value);
    static uint32_t __fastcall SetUint16(cRZOFStream *self, void *, uint16_t value);
    static uint32_t __fastcall SetSint32(cRZOFStream *self, void *, int32_t value);
    static uint32_t __fastcall SetUint32(cRZOFStream *self, void *, uint32_t value);
    static uint32_t __fastcall SetSint64(cRZOFStream *self, void *, int64_t value);
    static uint32_t __fastcall SetUint64(cRZOFStream *self, void *, uint64_t value);
    static uint32_t __fastcall SetFloat32(cRZOFStream *self, void *, float value);
    static uint32_t __fastcall SetFloat64(cRZOFStream *self, void *, double value);
    static uint8_t __fastcall SetRZCharStr(cRZOFStream *self, void *, const char *text);
    static uint32_t __fastcall SetGZStr(cRZOFStream *self, void *, const cIGZString *text);
    static uint32_t __fastcall SetVoid(cRZOFStream *self, void *, const void *data, uint32_t size);
};

// Our tables and the constructors / destructors under C names (RZFileStreams.size.cpp, /alternatename): the hook rows
// call them directly.
extern "C" const OwnedVTable ts2_cRZTextOStream_vftable;       // ??_7cRZTextOStream@@6B@
extern "C" const OwnedVTable ts2_cRZTextODSStream_vftable;     // ??_7cRZTextODSStream@@6B@
extern "C" const OwnedVTable ts2_cRZOFStream_vftable;          // ??_7cRZOFStream@@6B@
extern "C" const uint8_t cRZTextOStream_Constructor;           // 0x1b4fab (not hooked: tests and SetupLogging's callers)
extern "C" const uint8_t cRZTextOStream_Destructor;            // 0x1b5319
extern "C" const uint8_t cRZTextODSStream_Constructor;         // 0x1b4f99
extern "C" const uint8_t cRZTextODSStream_Destructor;          // 0x1b530e
extern "C" const uint8_t cRZOFStream_ConstructorFromString;    // 0x1b4dd2
extern "C" const uint8_t cRZOFStream_ConstructorFromChars;     // 0x1b4e80
extern "C" const uint8_t cRZOFStream_Destructor;               // 0x1b52d8
inline const void *cRZTextOStream::OwnVTable() { return &ts2_cRZTextOStream_vftable; }
inline const void *cRZTextODSStream::OwnVTable() { return &ts2_cRZTextODSStream_vftable; }
inline const void *cRZOFStream::OwnVTable() { return &ts2_cRZOFStream_vftable; }

class cRZIFStream : public cRZIStream {
public:
    static constexpr uint32_t kVTable = 0xda2c78;
    static constexpr int kShareDenyNone = 0x40; // _SH_DENYNO
    // The text-mode 64-bit getters collect at most this many characters after the first.
    static constexpr int kMaxDigits = 20;
    static constexpr int kDigitBufferSize = 27;

    static const void *OwnVTable(); // ours: the word our constructor stores (a vtable pair, tests/vt_pairs.cpp)

    // 0x1b4cdc (ret 0xc): cRZIStream(order), then opens `path` (converted as in cRZOFStream) with mode
    // (binary << 5) | in, computed from the raw byte, and clears skipws.
    cRZIFStream(const cIGZString &path, uint8_t binary, uint32_t order);
    // 0x1b528c: deletes the std::ifstream (if any). The deleting destructor (slot 21, 0x1b576f) frees 0x18.
    ~cRZIFStream() noexcept(false) override;

    // The getters answer good() (rdstate() == 0); Skip, GetVoid and GetError zero-extend their byte into the
    // interface's word (cIGZIStream.h, return widths).
    uint32_t Skip(uint32_t count) override;          // slot 3, 0x1b6704: ignore(count, EOF), either mode
    bool GetSint8(int8_t *value) override;           // slot 4, 0x1b5ddd: >> char
    bool GetUint8(uint8_t *value) override;          // slot 5, 0x1b5ddd (GetSint8's body)
    bool GetSint16(int16_t *value) override;         // slot 6, 0x1b5c2b: >> short
    bool GetUint16(uint16_t *value) override;        // slot 7, 0x1b5e1d: >> unsigned short
    bool GetSint32(int32_t *value) override;         // slot 8, 0x1b5c9a: >> long
    bool GetUint32(uint32_t *value) override;        // slot 9, 0x1b5e4d: >> unsigned long
    // Slot 10, 0x1b5d04. Text: a sign or digit, then up to 20 more characters of any kind (read
    // through slot 5), parsed with rztext::ParseInt64.
    // ORIGINAL-BUG: when the first character is neither a sign nor a digit, the original tests the
    // uninitialised first byte of its buffer and, if nonzero, goes on collecting characters. Ours
    // starts from a zeroed buffer, so it stops there (the original's common outcome).
    bool GetSint64(int64_t *value) override;
    // Slot 11, 0x1b5e7d. Text: a digit or '+' (not kept), then characters up to 20 in the buffer.
    bool GetUint64(uint64_t *value) override;
    bool GetFloat32(float *value) override;          // slot 12, 0x1b5952: >> float
    bool GetFloat64(double *value) override;         // slot 13, 0x1b5990: >> double
    // Slot 14, 0x1b5b46 (ret 8). Text: istream::get(buf, size, '\0').
    uint8_t GetRZCharStr(char *buffer, uint32_t size) override;
    // Slot 15, 0x1b59db. Text: characters up to a NUL, then the string's slot 17 (copy from a
    // cIGZString) with them.
    // ORIGINAL-BUG: the original's character is uninitialised and a failed read leaves it as it
    // was, so a stream that ends before a NUL loops forever, appending the last character (or
    // garbage). Ours stops at the first failed read.
    uint8_t GetGZStr(cIGZString *text) override;
    // Slot 17, 0x1b5f0a (ret 8): istream::read, either mode.
    uint32_t GetVoid(void *data, uint32_t size) override;
    // Slot 18, 0x1b5941 (one body with cRZOFStream::GetError, not hooked: each keeps its stream at +0x10):
    // rdstate() != 0.
    uint32_t GetError() override;

protected:
    std::ifstream *mStream;  // +0x10 (the offsets are checked in the constructor)
    uint8_t mBinary;         // +0x14

private:
    bool Good() const;
};
static_assert(sizeof(cRZIFStream) == 0x18, "cRZIFStream is 0x18 bytes");

struct cRZIFStreamAdapters {
    static cRZIFStream *__fastcall DeletingDestructor(cRZIFStream *self, void *, uint32_t flags);
    static uint32_t __fastcall Skip(cRZIFStream *self, void *, uint32_t count);
    static bool __fastcall GetSint8(cRZIFStream *self, void *, int8_t *value);
    static bool __fastcall GetSint16(cRZIFStream *self, void *, int16_t *value);
    static bool __fastcall GetUint16(cRZIFStream *self, void *, uint16_t *value);
    static bool __fastcall GetSint32(cRZIFStream *self, void *, int32_t *value);
    static bool __fastcall GetUint32(cRZIFStream *self, void *, uint32_t *value);
    static bool __fastcall GetSint64(cRZIFStream *self, void *, int64_t *value);
    static bool __fastcall GetUint64(cRZIFStream *self, void *, uint64_t *value);
    static bool __fastcall GetFloat32(cRZIFStream *self, void *, float *value);
    static bool __fastcall GetFloat64(cRZIFStream *self, void *, double *value);
    static uint8_t __fastcall GetRZCharStr(cRZIFStream *self, void *, char *buffer, uint32_t size);
    static uint8_t __fastcall GetGZStr(cRZIFStream *self, void *, cIGZString *text);
    static uint32_t __fastcall GetVoid(cRZIFStream *self, void *, void *data, uint32_t size);
};

extern "C" const OwnedVTable ts2_cRZIFStream_vftable; // ??_7cRZIFStream@@6B@
extern "C" const uint8_t cRZIFStream_Constructor;     // 0x1b4cdc
extern "C" const uint8_t cRZIFStream_Destructor;      // 0x1b528c
inline const void *cRZIFStream::OwnVTable() { return &ts2_cRZIFStream_vftable; }

namespace rzfilestreams {
// 0x1b5fa4 (__cdecl, the result built in the caller's storage): `path` converted with RZText::ConvertStringToString,
// encoding -1.
cRZString __cdecl ConvertPath(const cIGZString &path);
} // namespace rzfilestreams

// The text streams' data, owned (lane RU): the hooked build's are the image's, an image-free program's are
// standalone/owned_statics.cpp's (the tables aliased to our compiler's).
TS2_OWNED_STATIC(const char *, ff2414); // "%d": 8/16/32-bit signed (sign-extended)
TS2_OWNED_STATIC(const char *, ff2418); // "%u": 8/16/32-bit unsigned (zero-extended)
TS2_OWNED_STATIC(const char *, ff241c); // "%lld"
TS2_OWNED_STATIC(const char *, ff2420); // "%llu"
TS2_OWNED_STATIC(const char *, ff2424); // "%g": both float sizes, passed as a double
TS2_OWNED_STATIC(const char, da2dcc)[]; // SetVoid's header: a newline, "HEXDUMP:", a newline
TS2_OWNED_STATIC(const char, da2dd8)[]; // SetVoid's byte: two hex digits and a space
TS2_OWNED_STATIC(const char, d9e644)[]; // "\n"
// OutputDebugStringA's import slot: ts2_rva_d9a110 (game/import_slots.h).
TS2_OWNED_STATIC(const OwnedVTable, da2b4c);
TS2_OWNED_STATIC(const OwnedVTable, da2bb0);
TS2_OWNED_STATIC(const OwnedVTable, da2c14); // cRZOFStream's
TS2_OWNED_STATIC(const OwnedVTable, da2c78); // cRZIFStream's
