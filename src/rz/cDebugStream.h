#pragma once
#include "game/owned.h"
#include "rz/RZFileStreams.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>

// cDebugStream (RTTI `.?AVcDebugStream@?A0x4e576443@@`, an anonymous-namespace class of the sim code; lane FB): a
// cRZOFStream (vtable 0xdcf704) that also remembers what it was last asked to write. Its table has cRZOFStream's slots
// except the numeric and text setters (4-9, 12, 14, 15) and the deleting destructor (21). Each of those first appends
// the text of the value to mLine, then writes it through cRZOFStream's own setter, and returns that setter's byte. A
// text that equals the newline ("\n", the cell 0x1014980) instead empties mLine (the end of a line: the text collected
// so far is dropped). RVAs are 1.18.0.187.
class cDebugStream : public cRZOFStream {
public:
    static constexpr uint32_t kVTable = 0xdcf704;
    static constexpr uint32_t kSize = 0x58;
    static const void *OwnVTable(); // ours: the word our constructor stores (a vtable pair, tests/vt_pairs.cpp)

    // Built inline in cTSPerson::vf752_24 (0x5144a0): a text file stream (binary 0, order 0, auto-flush 0, append 0),
    // then the table and the two empty strings.
    explicit cDebugStream(const cIGZString &path) : cRZOFStream(path, 0, 0, 0, 0) {}
    // 0x511760: both strings destroyed (+0x38 then +0x18), then cRZOFStream's destructor. The deleting destructor
    // (slot 21, 0x512070) frees 0x58.
    ~cDebugStream() noexcept(false) override;

    // Each returns the base setter's byte, zero-extended (the original leaves the rest of eax as the base left it).
    uint32_t SetSint8(int8_t value) override;     // slot 4, 0x520d70: "%d" of the sign-extended value
    uint32_t SetUint8(uint8_t value) override;    // slot 5, 0x5211f0: "%u"
    uint32_t SetSint16(int16_t value) override;   // slot 6, 0x520bd0
    uint32_t SetUint16(uint16_t value) override;  // slot 7, 0x521050
    uint32_t SetSint32(int32_t value) override;   // slot 8, 0x520ca0
    uint32_t SetUint32(uint32_t value) override;  // slot 9, 0x521120
    uint32_t SetFloat32(float value) override;    // slot 12, 0x520720: "%f" of the value as a double
    uint8_t SetRZCharStr(const char *text) override;      // slot 14, 0x520ab0
    uint32_t SetGZStr(const cIGZString *text) override;   // slot 15, 0x520800

    cRZString mLine;   // +0x18: the current line's text
    cRZString mUnused; // +0x38: constructed and destroyed, never written here
};
static_assert(sizeof(cDebugStream) == cDebugStream::kSize, "cDebugStream is 0x58 bytes");
static_assert(offsetof(cDebugStream, mLine) == 0x18, "cDebugStream: line text at +0x18");
static_assert(offsetof(cDebugStream, mUnused) == 0x38, "cDebugStream: second string at +0x38");

// The hook rows' entry points (see cRZOFStreamAdapters).
struct cDebugStreamAdapters {
    static cDebugStream *__fastcall DeletingDestructor(cDebugStream *self, void *, uint32_t flags);
    static uint32_t __fastcall SetSint8(cDebugStream *self, void *, int8_t value);
    static uint32_t __fastcall SetUint8(cDebugStream *self, void *, uint8_t value);
    static uint32_t __fastcall SetSint16(cDebugStream *self, void *, int16_t value);
    static uint32_t __fastcall SetUint16(cDebugStream *self, void *, uint16_t value);
    static uint32_t __fastcall SetSint32(cDebugStream *self, void *, int32_t value);
    static uint32_t __fastcall SetUint32(cDebugStream *self, void *, uint32_t value);
    static uint32_t __fastcall SetFloat32(cDebugStream *self, void *, float value);
    static uint8_t __fastcall SetRZCharStr(cDebugStream *self, void *, const char *text);
    static uint32_t __fastcall SetGZStr(cDebugStream *self, void *, const cIGZString *text);
};

// Our table and destructor under C names (cDebugStream.cpp, /alternatename).
extern "C" const OwnedVTable ts2_cDebugStream_vftable; // ??_7cDebugStream@@6B@
extern "C" const uint8_t cDebugStream_Destructor;      // 0x511760
inline const void *cDebugStream::OwnVTable() { return &ts2_cDebugStream_vftable; }

TS2_OWNED_STATIC(const OwnedVTable, dcf704);
TS2_OWNED_STATIC(const char *, 1014980); // "\n" (the cell holds d9e644; read by the sim code too)
