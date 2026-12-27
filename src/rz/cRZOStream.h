#pragma once
#include "game/owned.h"
#include "gz/cIGZOStream.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cIGZVariant.h"

#include <cstddef>
#include <cstdint>

class cIGZSerializable;
class cIGZString;

// cRZOStream: the binary output stream base (implements cIGZOStream; the game's table 0xda29bc). The typed setters
// convert one value and hand it to the raw write, slot 17 (SetVoid), which subclasses implement (pure here, as Flush and
// GetError are). The raw write's result is passed back unchanged, so the setters return its whole eax. Integers are
// byte-swapped unless the stream is in the machine's order; floats never are. The object is 0x10 bytes; subclasses add
// their fields after it. RVAs are 1.18.0.187.
class cRZOStream : public cIGZOStream {
public:
    static constexpr uint32_t kVTable = 0xda29bc;
    static const void *OwnVTable(); // ours (vtable pairs, tests/vt_pairs.cpp)
    static constexpr uint32_t kGZIID_cIGZUnknown = 0x00000001;
    // The second IID QueryInterface accepts. The interface it names is not identified yet.
    static constexpr uint32_t kGZIID_Unidentified = 0xc51b11cb;

    // 0x1b4f60: no references, the machine's order, no owner. (Byte-identical to a constructor library matching named
    // SingleWaitBlock.)
    cRZOStream();
    // 0x1b4f75 (ret 4): no references, the order flag the low byte of `order` (SetByteOrder), no owner.
    explicit cRZOStream(uint32_t order);
    // 0x1b52fb: releases the owner (slot 2), if there is one. The deleting destructor (slot 21, 0x1b580a) frees 0x10.
    ~cRZOStream() noexcept(false) override; // noexcept(false): the owner's cRZAutoRefCount

    bool QueryInterface(uint32_t riid, void **ppvObj) override; // slot 0, 0x1b5f6c: cIGZUnknown and kGZIID_Unidentified
    uint32_t AddRef() override;                                 // slot 1 (0x148fb0, shared)
    // Slot 2, 0x1b5fc4 (shared by 12 classes, not hooked): above one reference, decrement and return the new count;
    // otherwise delete (slot 21, flags 1) and return 0.
    uint32_t Release() override;

    uint32_t SetSint8(int8_t value) override;       // slot 4, 0x1b63e7 (slot 5 is the same body)
    uint32_t SetUint8(uint8_t value) override;      // slot 5, 0x1b63e7
    uint32_t SetSint16(int16_t value) override;     // slot 6, 0x1b621c
    uint32_t SetUint16(uint16_t value) override;    // slot 7, 0x1b6459
    uint32_t SetSint32(int32_t value) override;     // slot 8, 0x1b62b0 (slot 9 is the same body)
    uint32_t SetUint32(uint32_t value) override;    // slot 9, 0x1b62b0
    uint32_t SetSint64(int64_t value) override;     // slot 10, 0x1b634c (ret 8; slot 11 is the same body)
    uint32_t SetUint64(uint64_t value) override;    // slot 11, 0x1b634c
    uint32_t SetFloat32(float value) override;      // slot 12, 0x1b5ffc
    uint32_t SetFloat64(double value) override;     // slot 13, 0x1b608b
    // Slot 14, 0x1b61c9: the length as a packed integer, then the characters (no terminator). 1 for an empty string;
    // otherwise the low byte of the raw write's result.
    uint8_t SetRZCharStr(const char *text) override;
    // Slot 15, 0x1b6118: the same encoding from a cIGZString (Strlen, ToChar). A byte, zero-extended.
    uint32_t SetGZStr(const cIGZString *text) override;
    // Slot 16, 0x1b60fc: the serializable's Write (slot 3) with this stream, its result zero-extended.
    uint32_t SetGZSerializable(cIGZSerializable *serializable) override;
    // Slot 19, 0x1b6617 (shared, not hooked): holds `owner` counted (AddRef new, Release old); returns the address of
    // the held pointer (the original's assignment's this).
    void *SetOwner(cIGZVariant *owner) override;
    cIGZVariant *GetOwner() override;             // slot 20 (0x145770, shared)
    bool SetByteOrder(uint32_t order) override;   // slot 22, 0x1b5f3c (shared, not hooked): the flag; true
    bool Reset() override;                        // slot 23 (0x144910, shared): true

    // 0x1b58ee (ret 4): 7 bits per byte, low group first, continuation flag 0x80, written through slot 5 one byte at a
    // time (the argument to slot 5 keeps the upper 24 bits of `value` in its last call). Returns the last slot 5
    // result.
    uint32_t SetPackedUint32(uint32_t value);

    // 0x1b6734 (__stdcall, ret 8): reverses the eight bytes of a 64-bit value.
    static uint64_t __stdcall ByteSwap64(uint64_t value);

protected:
    uint32_t mRefCount = 0; // +4
    // +8: nonzero writes integers as stored (host order, little-endian); zero byte-swaps them. Only the low byte is
    // tested. Floats ignore it.
    uint8_t mNativeOrder;
    cRZAutoRefCount<cIGZVariant> mOwner; // +0xc: released by the destructor; set by SetOwner

    friend struct cRZOStreamLayoutCheck;
};

struct cRZOStreamLayoutCheck {
    static_assert(sizeof(cRZOStream) == 16, "cRZOStream: vtable, count, byte-order flag at +8, owner at +0xc");
    static_assert(offsetof(cRZOStream, mRefCount) == 4, "cRZOStream: count at +4");
    static_assert(offsetof(cRZOStream, mNativeOrder) == 8, "cRZOStream: byte-order flag at +8");
    static_assert(offsetof(cRZOStream, mOwner) == 12, "cRZOStream: owner at +0xc");
};

// The hook rows' entry points (__thiscall bodies as __fastcall with the unused edx): each runs our member on the object
// it is given, the game's or a hand-built subclass's (the qualified call keeps the object's own table for the slots the
// body calls).
struct cRZOStreamAdapters {
    static cRZOStream *__fastcall DeletingDestructor(cRZOStream *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(cRZOStream *self, void *, uint32_t riid, void **ppvObj);
    static uint32_t __fastcall AddRef(cRZOStream *self, void *);
    static uint32_t __fastcall Release(cRZOStream *self, void *);
    static uint32_t __fastcall SetSint8(cRZOStream *self, void *, int8_t value);
    static uint32_t __fastcall SetSint16(cRZOStream *self, void *, int16_t value);
    static uint32_t __fastcall SetUint16(cRZOStream *self, void *, uint16_t value);
    static uint32_t __fastcall SetSint32(cRZOStream *self, void *, int32_t value);
    static uint32_t __fastcall SetSint64(cRZOStream *self, void *, int64_t value);
    static uint32_t __fastcall SetFloat32(cRZOStream *self, void *, float value);
    static uint32_t __fastcall SetFloat64(cRZOStream *self, void *, double value);
    static uint8_t __fastcall SetRZCharStr(cRZOStream *self, void *, const char *text);
    static uint32_t __fastcall SetGZStr(cRZOStream *self, void *, const cIGZString *text);
    static uint32_t __fastcall SetGZSerializable(cRZOStream *self, void *, cIGZSerializable *serializable);
    static void *__fastcall SetOwner(cRZOStream *self, void *, cIGZVariant *owner);
    static cIGZVariant *__fastcall GetOwner(cRZOStream *self, void *);
    static bool __fastcall SetByteOrder(cRZOStream *self, void *, uint32_t order);
    static bool __fastcall Reset(cRZOStream *self, void *);
};

// Our vtable and the constructors / destructor under C names (cRZOStream.size.cpp, /alternatename): the hook rows call
// them directly.
extern "C" const OwnedVTable ts2_cRZOStream_vftable;  // ??_7cRZOStream@@6B@
extern "C" const uint8_t cRZOStream_Constructor;      // ??0cRZOStream@@QAE@XZ (0x1b4f60)
extern "C" const uint8_t cRZOStream_ConstructorOrder; // ??0cRZOStream@@QAE@I@Z (0x1b4f75)
extern "C" const uint8_t cRZOStream_Destructor;       // ??1cRZOStream@@UAE@XZ (0x1b52fb)

inline const void *cRZOStream::OwnVTable() { return &ts2_cRZOStream_vftable; }
