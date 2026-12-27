#pragma once
#include <cstdint>

#include "game/owned.h"
#include "rz/cRZIStream.h"
#include "rz/cRZOStream.h"

// The null streams (RVAs 1.18.0.187): the framework's StdIn / StdOut / StdErr objects (src/gz/GZFramework.size.cpp)
// and their few other users. Real classes on cRZIStream and cRZOStream: their constructors store our compiler's
// tables; the game's tables (0xda2ae8, 0xda2a84) reach the same members through the hooks.

// The null input stream: every read fails and marks the stream failed; GetError answers the flag.
class cRZNullIStream : public cRZIStream {
public:
    static constexpr uint32_t kVTable = 0xda2ae8;
    static const void *OwnVTable(); // ours: the word our constructor stores (a vtable pair, tests/vt_pairs.cpp)

    cRZNullIStream();                            // 0x1b4da6: cRZIStream(0), not failed
    ~cRZNullIStream() noexcept(false) override;  // 0x1b52c2; the deleting destructor (slot 21, 0x1b57ad) frees 0x14

    // Skip and the raw read: mark the stream failed and answer 0 (the original's al, zero-extended here).
    uint32_t Skip(uint32_t count) override;              // slot 3, 0x1b672b (ret 4)
    uint32_t GetVoid(void *data, uint32_t size) override; // slot 17, 0x1b5f33 (ret 8)
    // Slot 18 (0x150f10, a 4-byte body shared with other classes, not hooked): the failed flag (al; zero-extended).
    uint32_t GetError() override;

protected:
    bool mFailed = false; // +0x10
};
static_assert(sizeof(cRZNullIStream) == 0x14, "layout: the size 0x1b57ad frees");

// The null output stream: writes are accepted and dropped. It adds no fields to cRZOStream.
class cRZNullOStream : public cRZOStream {
public:
    static constexpr uint32_t kVTable = 0xda2a84;
    static const void *OwnVTable();

    cRZNullOStream();                            // 0x1b4dbe: cRZOStream(0)
    ~cRZNullOStream() noexcept(false) override;  // 0x1b52cd; the deleting destructor (slot 21, 0x1b57cc) frees 0x10

    // Slot 3 (0x140fe0, shared, not hooked): nothing. The original leaves eax as it found it; ours answers 0.
    uint32_t Flush() override;
    // Slot 17 (0x1477b0, shared, not hooked): drops the bytes; al = 1 (zero-extended here).
    uint32_t SetVoid(const void *data, uint32_t size) override;
    // Slot 18 (0x147480, shared, not hooked): al = 0 (zero-extended here).
    uint32_t GetError() override;
};
static_assert(sizeof(cRZNullOStream) == 0x10, "layout: the size 0x1b57cc frees");

// The hook rows' entry points (__thiscall bodies as __fastcall with the unused edx).
struct cRZNullStreamAdapters {
    static uint32_t __fastcall Skip(cRZNullIStream *self, void *, uint32_t count);
    static uint32_t __fastcall GetVoid(cRZNullIStream *self, void *, void *data, uint32_t size);
    static cRZNullIStream *__fastcall DeletingDestructorI(cRZNullIStream *self, void *, uint32_t flags);
    static cRZNullOStream *__fastcall DeletingDestructorO(cRZNullOStream *self, void *, uint32_t flags);
};

// Our tables and the constructors / destructors under C names (cRZNullStreams.size.cpp, /alternatename).
extern "C" const OwnedVTable ts2_cRZNullIStream_vftable; // ??_7cRZNullIStream@@6B@
extern "C" const OwnedVTable ts2_cRZNullOStream_vftable; // ??_7cRZNullOStream@@6B@
extern "C" const uint8_t cRZNullIStream_Constructor;     // 0x1b4da6
extern "C" const uint8_t cRZNullIStream_Destructor;      // 0x1b52c2
extern "C" const uint8_t cRZNullOStream_Constructor;     // 0x1b4dbe
extern "C" const uint8_t cRZNullOStream_Destructor;      // 0x1b52cd
inline const void *cRZNullIStream::OwnVTable() { return &ts2_cRZNullIStream_vftable; }
inline const void *cRZNullOStream::OwnVTable() { return &ts2_cRZNullOStream_vftable; }
