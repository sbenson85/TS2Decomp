#pragma once
#include <cstddef>
#include <cstdint>

#include "game/owned.h"
#include "gz/cIGZSerializableStream.h"
#include "rz/cRZIStream.h"
#include "rz/cRZOStream.h"

// cRZSerializableStream: an in-memory byte buffer that is an output stream, an input stream and a serializable at once
// (base of cTSPersistDBRecord, which adds its fields from +0x38). RVAs are 1.18.0.187.
//
// Its faces are its bases, in the game's order:
//   +0x00  cRZOStream (cIGZOStream), the game's table 0xe61a3c (25 slots: the stream's 24 and SetError)
//   +0x10  cRZIStream (cIGZIStream), 0xe61aa4 (24 slots)
//   +0x20  cIGZSerializableStream (cIGZSerializable), 0xe61b08 (14 slots)
// The byte order, reset, error and reference-counting slots of the three faces are one member each here.
//
// The buffer: mData holds mCapacity bytes, of which mSize are written and mPosition read. Buffers come from operator
// new[] (zero-filled) and go back through operator delete[].
class cRZSerializableStream : public cRZOStream, public cRZIStream, public cIGZSerializableStream {
public:
    static constexpr uint32_t kVTable = 0xe61a3c;
    static constexpr uint32_t kVTableIStream = 0xe61aa4;
    static constexpr uint32_t kVTableSerializable = 0xe61b08;
    static constexpr uint32_t kIdSerializableStream = 0x853d26de;
    static constexpr uint32_t kIdSerializable = 0xe4fda3d4;
    static constexpr int kReleaseDeleteSlot = 21; // the deleting destructor
    static constexpr int kGetErrorSlot = 18;      // GetError, in the primary table
    static constexpr int kSetErrorSlot = 24;
    static constexpr int kAddRefSlot = 1;
    // Ours (vtable pairs, tests/vt_pairs.cpp): the words our constructor stores at +0, +0x10 and +0x20.
    static const void *OwnVTable();
    static const void *OwnIStreamVTable();
    static const void *OwnSerializableVTable();

    // 0x9cbcf3 (ret 4): both stream bases with the byte-order flag `order`, an empty buffer, then SetByteOrder(order).
    explicit cRZSerializableStream(uint32_t order);
    // 0x9cbd43: Reset (frees the buffer), then the two stream bases (each releases its owner, if any). The deleting
    // destructor (slot 21, 0x9cbd79) frees 0x38.
    ~cRZSerializableStream() noexcept(false) override;

    // Slot 0, 0x9cbe22 (ret 8): the serializable ids give the +0x20 face with a reference added; anything else is
    // cRZOStream's answer, then cRZIStream's.
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override;  // slot 1 (0x148fb0, shared): cRZOStream's
    uint32_t Release() override; // slot 2 (0x9cbed8, a jmp to cRZOStream's 0x1b5fc4)

    // Output stream.
    uint32_t Flush() override; // slot 3 (0x140fe0, shared): nothing. The original leaves eax as it found it; 0 here.
    // Slot 17, 0x9cbeed (ret 8): appends n bytes from src after growing the buffer by n; then !GetError(). Nothing but
    // the GetError call when src or n is 0. The original's al, zero-extended here.
    uint32_t SetVoid(const void *src, uint32_t n) override;
    // Slot 18 of the stream faces, slot 13 of the serializable one (0x1d12a0, shared): the error flag (al; zero-extended
    // here).
    uint32_t GetError() override;
    // Slot 22, 0x9cbdee (ret 4): while no buffer is allocated, both bases' byte-order flags become the low byte of
    // `order`. True.
    bool SetByteOrder(uint32_t order) override;
    // Slot 23, 0x9cbf2f: frees the buffer and zeroes the size, capacity and position. True.
    bool Reset() override;

    // Input stream.
    // Slot 3, 0x9cbf71 (ret 4): moves the position forward n bytes when that many remain and clears the error flag;
    // sets it otherwise. Then !GetError() (al; zero-extended here).
    uint32_t Skip(uint32_t n) override;
    // Slot 17, 0x9cbda0 (ret 8): Skip, copying the n bytes to dst.
    uint32_t GetVoid(void *dst, uint32_t n) override;

    // Serializable.
    // Slot 3, 0x9cbfab (ret 4): the size (out's SetUint32), then the bytes (its SetVoid); only a zero size when the
    // stream has no data. True.
    bool Write(ifaces::cIGZOStream *out) override;
    // Slot 4, 0x9cbe85 (ret 4): a size (in's GetUint32), room for that many bytes, then the bytes (its GetVoid); the
    // error flag when the room cannot be had. True.
    bool Read(ifaces::cIGZIStream *in) override;
    uint32_t GetGZCLSID() override;     // slot 5 (0x6c6b0, shared): 0
    cIGZOStream *GetOStream() override; // slot 6 (0x1f0880, shared): the +0 face
    cIGZIStream *GetIStream() override; // slot 7 (0x1f0860): the +0x10 face
    uint8_t *GetData() override;        // slot 10 (0x149d00, shared): the buffer
    uint32_t GetDataSize() override;    // slot 11 (0x147a30, shared): bytes written
    uint32_t GetCapacity() override;    // slot 12 (0x46390, shared): bytes allocated

    // Slot 24 (0x6f7410, shared), the stream's own, past the output interface's: stores the error flag.
    virtual void SetError(uint8_t error);

    // 0x9cbff6: bytes between the position and the size; 0 when the position is past the size (the original's unsigned
    // subtraction wraps there).
    uint32_t Remaining() const;
    // 0x9cbffd (ret 4): when the capacity is below n, replaces the buffer with a zeroed one of exactly n bytes holding
    // a copy of the first mSize bytes. Always true: the allocation throws rather than fail (ReplaceBuffer).
    bool Reserve(uint32_t n);
    // 0x9cc050 (ret 4): when capacity - size is not above n, replaces the buffer with a zeroed one of capacity + n +
    // 0x80 bytes holding a copy of the first mSize bytes. Always true, as Reserve.
    bool Grow(uint32_t n);

protected:
    uint32_t mSize = 0;       // +0x24
    uint32_t mCapacity = 0;   // +0x28
    uint32_t mPosition = 0;   // +0x2c
    uint8_t mError = 0;       // +0x30
    uint8_t *mData = nullptr; // +0x34

private:
    // Replaces the buffer with a zeroed one of `bytes` bytes holding the first mSize bytes of the old one.
    bool ReplaceBuffer(uint32_t bytes);

    friend struct cRZSerializableStreamLayoutCheck;
};

struct cRZSerializableStreamLayoutCheck {
    static_assert(sizeof(cRZSerializableStream) == 0x38, "the size 0x9cbd79 frees");
    static_assert(offsetof(cRZSerializableStream, mSize) == 0x24, "size at +0x24");
    static_assert(offsetof(cRZSerializableStream, mCapacity) == 0x28, "capacity at +0x28");
    static_assert(offsetof(cRZSerializableStream, mPosition) == 0x2c, "position at +0x2c");
    static_assert(offsetof(cRZSerializableStream, mError) == 0x30, "error flag at +0x30");
    static_assert(offsetof(cRZSerializableStream, mData) == 0x34, "data at +0x34");
};

// The hook rows' entry points (__thiscall bodies as __fastcall with the unused edx): each runs our member, qualified,
// on the face it is given (the game's object or ours), so the slots the body calls go through the object's own tables.
struct cRZSerializableStreamAdapters {
    static cRZSerializableStream *__fastcall DeletingDestructor(cRZSerializableStream *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(cRZSerializableStream *self, void *, uint32_t riid, void **out);
    static uint32_t __fastcall SetVoid(cRZSerializableStream *self, void *, const void *src, uint32_t n);
    static bool __fastcall SetByteOrder(cRZSerializableStream *self, void *, uint32_t order);
    static bool __fastcall Reset(cRZSerializableStream *self, void *);
    static uint32_t __fastcall Skip(cRZIStream *face, void *, uint32_t n);
    static uint32_t __fastcall GetVoid(cRZIStream *face, void *, void *dst, uint32_t n);
    static bool __fastcall Write(cIGZSerializableStream *face, void *, ifaces::cIGZOStream *out);
    static bool __fastcall Read(cIGZSerializableStream *face, void *, ifaces::cIGZIStream *in);
    // The +0x10 and +0x20 faces' thunks into the members above.
    static bool __fastcall QueryInterfaceIS(cRZIStream *face, void *, uint32_t riid, void **out);
    static bool __fastcall QueryInterfaceSS(cIGZSerializableStream *face, void *, uint32_t riid, void **out);
    static uint32_t __fastcall ReleaseIS(cRZIStream *face, void *);
    static uint32_t __fastcall ReleaseSS(cIGZSerializableStream *face, void *);
    static cRZSerializableStream *__fastcall DeletingDestructorIS(cRZIStream *face, void *, uint32_t flags);
    static bool __fastcall SetByteOrderIS(cRZIStream *face, void *, uint32_t order);
    static bool __fastcall SetByteOrderSS(cIGZSerializableStream *face, void *, uint32_t order);
    static bool __fastcall ResetIS(cRZIStream *face, void *);
    static bool __fastcall ResetSS(cIGZSerializableStream *face, void *);
};

// Our tables and the constructor / destructor under C names (cRZSerializableStream.size.cpp, /alternatename).
extern "C" const OwnedVTable ts2_cRZSerializableStream_vftable;              // ??_7...@@6BcRZOStream@@@
extern "C" const OwnedVTable ts2_cRZSerializableStream_istream_vftable;      // ??_7...@@6BcRZIStream@@@
extern "C" const OwnedVTable ts2_cRZSerializableStream_serializable_vftable; // ??_7...@@6BcIGZSerializableStream@@@
extern "C" const uint8_t cRZSerializableStream_Constructor;                  // ??0cRZSerializableStream@@QAE@I@Z
extern "C" const uint8_t cRZSerializableStream_Destructor;                   // ??1cRZSerializableStream@@UAE@XZ
inline const void *cRZSerializableStream::OwnVTable() { return &ts2_cRZSerializableStream_vftable; }
inline const void *cRZSerializableStream::OwnIStreamVTable() { return &ts2_cRZSerializableStream_istream_vftable; }
inline const void *cRZSerializableStream::OwnSerializableVTable()
{
    return &ts2_cRZSerializableStream_serializable_vftable;
}
