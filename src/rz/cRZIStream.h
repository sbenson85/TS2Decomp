#pragma once
#include "game/owned.h"
#include "gz/cIGZIStream.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cIGZVariant.h"

#include <cstddef>
#include <cstdint>

class cIGZString;

// cRZIStream: the binary input stream base (implements cIGZIStream; the game's table 0xda2a20). The typed getters read
// through the raw read, slot 17 (GetVoid), which subclasses implement (pure here, as Skip and GetError are) and, unless
// the stream is in the machine's order, reverse the bytes of an integer in place; floats are never swapped. The object is
// 0x10 bytes; subclasses add their fields after it. AddRef, Release, SetOwner, GetOwner, SetByteOrder and Reset are the
// same code as cRZOStream's (shared, not hooked). RVAs are 1.18.0.187.
class cRZIStream : public cIGZIStream {
public:
    static constexpr uint32_t kVTable = 0xda2a20;
    static const void *OwnVTable(); // ours (vtable pairs, tests/vt_pairs.cpp)
    // The two interface ids QueryInterface accepts. The original subtracts 1 first, then compares with 0x051b11bc.
    static constexpr uint32_t kGZIID_cIGZUnknown = 0x00000001;
    static constexpr uint32_t kGZIID_Unidentified = 0x051b11bd; // the interface it names is not identified yet

    // 0x1b4d6d: no references, the machine's order, no owner (the byte-identical twin of cRZOStream's, db/families.jsonl).
    cRZIStream();
    // 0x1b4d82 (ret 4): no references, the order flag the low byte of `order`, no owner.
    explicit cRZIStream(uint32_t order);
    // 0x1b52af: releases the owner (slot 2), if there is one. The deleting destructor (slot 21, 0x1b578e) frees 0x10.
    ~cRZIStream() noexcept(false) override; // noexcept(false): the owner's cRZAutoRefCount

    bool QueryInterface(uint32_t riid, void **ppvObj) override; // slot 0, 0x1b5f48
    uint32_t AddRef() override;                                 // slot 1 (0x148fb0, shared)
    // Slot 2 (0x1b5fc4, shared): above one reference, decrement and return the new count; otherwise delete and return 0.
    uint32_t Release() override;

    bool GetSint8(int8_t *value) override;     // slot 4, 0x1b5e0f: GetVoid(value, 1) (slot 5 is the same body)
    bool GetUint8(uint8_t *value) override;    // slot 5, 0x1b5e0f
    bool GetSint16(int16_t *value) override;   // slot 6, 0x1b5c5b: swapped unless in the machine's order (and slot 7)
    bool GetUint16(uint16_t *value) override;  // slot 7, 0x1b5c5b
    bool GetSint32(int32_t *value) override;   // slot 8, 0x1b5cca (slot 9 is the same body)
    bool GetUint32(uint32_t *value) override;  // slot 9, 0x1b5cca
    bool GetSint64(int64_t *value) override;   // slot 10, 0x1b5da9 (slot 11 is the same body)
    bool GetUint64(uint64_t *value) override;  // slot 11, 0x1b5da9
    bool GetFloat32(float *value) override;    // slot 12, 0x1b5982: GetVoid(value, 4), no swap
    bool GetFloat64(double *value) override;   // slot 13, 0x1b59c0: GetVoid(value, 8), no swap
    // Slot 14, 0x1b5b86 (ret 8): reads a packed length, then min(length, size) characters into buffer and a terminator,
    // then skips (slot 3) the rest. 1 when the stream has no error.
    // ORIGINAL-BUG: the terminator is written at buffer[min(length, size)], one past the buffer when length >= size (and
    // at buffer[0] for size 0).
    uint8_t GetRZCharStr(char *buffer, uint32_t size) override;
    // Slot 15, 0x1b5a4d: empties the string (FromChar of the empty literal), reads a packed length and appends the
    // characters in chunks of at most 0xff. 1 when no error.
    uint8_t GetGZStr(cIGZString *text) override;
    // Slot 16, 0x1b59ce: the serializable's slot 4 (Read) with this stream; its answer (the original passes the whole eax on; Read answers a bool).
    uint32_t GetGZSerializable(cIGZSerializable *serializable) override;
    // Slot 19 (0x1b6617, shared): holds `owner` counted; returns the address of the held pointer.
    void *SetOwner(cIGZVariant *owner) override;
    cIGZVariant *GetOwner() override;            // slot 20 (0x145770, shared)
    bool SetByteOrder(uint32_t order) override;  // slot 22 (0x1b5f3c, shared): the flag; true
    bool Reset() override;                       // slot 23 (0x144910, shared): true

    // 0x1b588e (ret 8): reads a packed integer (7 bits per byte, low group first, 0x80 continues) through slot 5 into
    // *out; the second argument is unused. Always returns 0. A failed read leaves its byte as it was; the original's
    // byte buffer starts out holding the bytes of `this` (twice), which is mirrored here.
    // ORIGINAL-BUG: the byte buffer is 8 bytes on the stack and the loop does not stop at its end, so a stream of 8 or
    // more continuation bytes smashes the stack.
    uint32_t GetPackedUint32(uint32_t *out, void *unused);

protected:
    uint32_t mRefCount = 0; // +4
    // +8: nonzero takes integers as stored (the machine's order); zero byte-reverses them after reading. Floats ignore it.
    uint8_t mSkipByteSwap;
    cRZAutoRefCount<cIGZVariant> mOwner; // +0xc: released by the destructor; set by SetOwner

    friend struct cRZIStreamLayoutCheck;
};

struct cRZIStreamLayoutCheck {
    static_assert(sizeof(cRZIStream) == 16, "cRZIStream: vtable, count, byte-order flag at +8, owner at +0xc");
    static_assert(offsetof(cRZIStream, mRefCount) == 4, "cRZIStream: count at +4");
    static_assert(offsetof(cRZIStream, mSkipByteSwap) == 8, "cRZIStream: byte-order flag at +8");
    static_assert(offsetof(cRZIStream, mOwner) == 12, "cRZIStream: owner at +0xc");
};

// The hook rows' entry points (__thiscall bodies as __fastcall with the unused edx): each runs our member on the object
// it is given, the game's or a hand-built subclass's (the qualified call keeps the object's own table for the slots the
// body calls).
struct cRZIStreamAdapters {
    static cRZIStream *__fastcall DeletingDestructor(cRZIStream *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(cRZIStream *self, void *, uint32_t riid, void **ppvObj);
    static bool __fastcall GetSint8(cRZIStream *self, void *, int8_t *value);
    static bool __fastcall GetSint16(cRZIStream *self, void *, int16_t *value);
    static bool __fastcall GetSint32(cRZIStream *self, void *, int32_t *value);
    static bool __fastcall GetSint64(cRZIStream *self, void *, int64_t *value);
    static bool __fastcall GetFloat32(cRZIStream *self, void *, float *value);
    static bool __fastcall GetFloat64(cRZIStream *self, void *, double *value);
    static uint8_t __fastcall GetRZCharStr(cRZIStream *self, void *, char *buffer, uint32_t size);
    static uint8_t __fastcall GetGZStr(cRZIStream *self, void *, cIGZString *text);
    static uint32_t __fastcall GetGZSerializable(cRZIStream *self, void *, cIGZSerializable *serializable);
};

// Our vtable and the constructors / destructor under C names (cRZIStream.size.cpp, /alternatename): the hook rows call
// them directly.
extern "C" const OwnedVTable ts2_cRZIStream_vftable;  // ??_7cRZIStream@@6B@
extern "C" const uint8_t cRZIStream_Constructor;      // ??0cRZIStream@@QAE@XZ (0x1b4d6d)
extern "C" const uint8_t cRZIStream_ConstructorOrder; // ??0cRZIStream@@QAE@I@Z (0x1b4d82)
extern "C" const uint8_t cRZIStream_Destructor;       // ??1cRZIStream@@UAE@XZ (0x1b52af)
inline const void *cRZIStream::OwnVTable() { return &ts2_cRZIStream_vftable; }

// The game's table (owned.h): the image's in the hooked game, ours (standalone/owned_statics.cpp) otherwise.
TS2_OWNED_STATIC(const OwnedVTable, da2a20);
