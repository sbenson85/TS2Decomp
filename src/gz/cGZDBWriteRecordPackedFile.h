#pragma once
#include "game/owned.h"
#include "gz/cGZDBReadRecord.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cRZFile;

// cGZDBWriteRecordPackedFile: the packed file's write record (0x64 bytes), the third cGZDBRecordPackedFile (kind 3). It
// collects the record's bytes in memory; when the record grows past about two megabytes (or is opened over a larger
// existing record) the bytes move to a temporary file, the sink, and the record passes its reads and writes on to that
// file. FlushToSegment writes the bytes back into the segment. RVAs are 1.18.0.187.
//
// Vtables (the serial record's four faces):
//   primary 0xe5f988 (65 slots)  +4 0xe5fa90 (21)  +0x20 0xe5fae8 (24)  +0x30 0xe5fb4c (24)
// The primary table is the serial record's with the raw read (27) and raw write (51) filled in, the stream-like part
// (52 size, 53 set size, 54 position, 55 seek, 56 seek relative), 62 (Invalidate), 63 (SetError) and 64 (FlushToSegment).
// The +4 table's slots 8-14 and 19 are adjustors to the primary's; the stream faces' slot 21 is the deleting destructor.
//
// Every operation first asks GetAccessFlags (the record face's slot 5): zero means the record is closed and the
// operation fails. The sink is a cRZFile, still hook-shaped: it is called through its file interface (ifaces::cIGZFile).
class cGZDBWriteRecordPackedFile : public cGZDBRecordPackedFile {
public:
    static constexpr uint32_t kVTable = 0xe5f988;
    static constexpr uint32_t kRecordVTable = 0xe5fa90;
    static constexpr uint32_t kOStreamVTable = 0xe5fae8;
    static constexpr uint32_t kIStreamVTable = 0xe5fb4c;
    static constexpr uint32_t kObjectSize = 0x64;
    static constexpr uint32_t kInitialCapacity = 0x80; // the constructor reserves this much
    static constexpr uint32_t kMemoryLimit = 2000000;  // 0x1e8480: from here on the bytes go to a temporary file
    static constexpr uint32_t kSmallWrite = 0x40;      // appends of fewer bytes are made byte by byte
    static constexpr uint32_t kCopyChunk = 0x4000;     // bytes moved at a time between the segment and the file
    static constexpr uint32_t kIdSegment = 0x656b8f0c; // the segment's interface id (asked of the child)
    // Ours, one per face (vtable pairs, tests/vt_pairs.cpp).
    static const void *OwnVTable();
    static const void *OwnRecordVTable();
    static const void *OwnOStreamVTable();
    static const void *OwnIStreamVTable();

    // 0x9a70f0 (ret 0x14): kind 3, an empty buffer, position 0, no sink, the access flags 3 and 0x80 bytes reserved.
    // `offset` and `size` describe the existing record in the segment, which is read into the record (an empty `size`
    // means a new record): a size over two million bytes goes to a temporary file (named "Record_<type>_...", made by the
    // unique-name function 0x1c255e) in 0x4000-byte chunks, with the position put back afterwards; if the file cannot be
    // had, or any step fails, the file is closed, deleted and dropped and the whole record is read into the buffer.
    // The copy into the file covers the segment bytes from `offset` to `size` (see the ORIGINAL-BUG in the .cpp).
    cGZDBWriteRecordPackedFile(uint32_t offset, uint32_t size, const cGZPersistResourceKey *key, void *file, uint32_t flag);
    // Inlined in the segment's OpenRecordForWrite (no RVA of its own): a record over bytes the caller already has (a
    // decompressed record), copied into the buffer; nothing is reserved first.
    cGZDBWriteRecordPackedFile(const void *bytes, uint32_t length, const cGZPersistResourceKey *key, void *file, uint32_t flag);
    // The deleting destructor is 0x9a7b80 (reached through the faces' slot 19/21 adjustors 0x9a76fe, 0x9a7706,
    // 0x9a770e): the sink dropped (a file that is still open is closed and deleted), the buffer freed.
    ~cGZDBWriteRecordPackedFile() noexcept(false) override;

    // Slot 27, 0x9abd70 (ret 8): with a sink, the sink's read. Otherwise false when the bytes from the position on do not
    // hold `size` of them; else the bytes at the position, which moves on.
    bool GetFieldVoid(void *out, uint32_t size) override;
    // Slot 51, 0x9afe70 (ret 8): with a sink, the sink's write. Otherwise, when the position plus the count (signed)
    // reaches two million and no temporary file has been tried, one is made and the buffer so far, then these bytes, are
    // written to it (the buffer is emptied, the position zeroed, the answer true); if that fails the file is dropped and
    // the buffer path below runs. In the buffer: an append at the end of fewer than 0x40 bytes is made byte by byte;
    // otherwise the buffer grows (zero-filled) to the end of the write and the bytes are copied at the position. False
    // (nothing written) when the write would end past 4 GB.
    bool SetFieldVoid(const void *src, uint32_t n) override;
    uint32_t GetSize() override;                   // slot 52, 0x9acb80: 0 when closed; the sink's length, or the buffer's
    bool SetSize(uint32_t size) override;          // slot 53, 0x9b0360 (ret 4): the sink's, or the buffer resized
    uint32_t GetPosition() override;               // slot 54, 0x9ac910: 0 when closed; the sink's, or the position
    // Slot 55, 0x9afac0 (ret 4): with a sink, whether its seek lands on `position`; otherwise the position is set.
    bool SeekAbsolute(uint32_t position) override;
    // Slot 56, 0x9afb90 (ret 4): the 64-bit sum of GetPosition() and the signed offset; false when it is negative,
    // otherwise SeekAbsolute with its low 32 bits (both through the vtable).
    bool SeekRelative(int32_t offset) override;
    // Slot 63 (SetError) and the stream faces' slot 18 (0x3730d0, the error byte, folded with the read records') are
    // cGZDBRecordPackedFile's. Slot 62, 0x9aa070: access flags 0, the child dropped, the sink dropped as in the
    // destructor, the buffer emptied (its memory kept), the temporary-file byte and the position cleared.
    void Invalidate() override;
    // Slot 64, 0x9b2550 (ret 8): writes the record's bytes into the segment at file offset `offset` (at most `size` of them):
    // false when closed or when the child is not the segment (QueryChild with its id). With a sink, the file is copied in
    // 0x4000-byte chunks from its start and its position is put back; otherwise the buffer's first min(size, buffer size)
    // bytes are written in one call. The segment reference is released. True if every write succeeded. A new virtual
    // here (no base class has slot 64), so it has no `override`.
    virtual bool FlushToSegment(uint32_t offset, uint32_t size);

private:
    // Makes the temporary file: a name "Record_%08x_" (the key's type) made unique by 0x1c255e, a new cRZFile stored in
    // mSink and opened (access 3, creation 3, sharing 1). True when it is open; the sink is kept (for the caller to drop)
    // once the name was made, null when no name could be had. Not a function of the original.
    bool CreateSink(uint32_t keyType);
    // The temporary file, dropped: a file that is still open is closed and deleted (0x1c2e25 on its path), then it is
    // deleted as an object and the sink cleared. Not a function of the original (inlined in four).
    void DropSink();

    std::vector<char> mBuffer; // +0x4c: the bytes while there is no sink
    uint32_t mPosition;        // +0x58
    cRZFile *mSink;            // +0x5c: the temporary file, or null; owned (made by CreateSink, freed by DropSink)
    bool mTriedFile;           // +0x60: the temporary file has been tried (set before the attempt: one failure is final)

    friend struct cGZDBWriteRecordPackedFileLayoutCheck;
};

struct cGZDBWriteRecordPackedFileLayoutCheck {
    static_assert(offsetof(cGZDBWriteRecordPackedFile, mBuffer) == 0x4c, "buffer at +0x4c");
    static_assert(offsetof(cGZDBWriteRecordPackedFile, mPosition) == 0x58, "position at +0x58");
    static_assert(offsetof(cGZDBWriteRecordPackedFile, mSink) == 0x5c, "sink at +0x5c");
    static_assert(offsetof(cGZDBWriteRecordPackedFile, mTriedFile) == 0x60, "tried byte at +0x60");
    static_assert(sizeof(cGZDBWriteRecordPackedFile) == cGZDBWriteRecordPackedFile::kObjectSize, "0x64 bytes");
};

extern "C" const OwnedVTable ts2_cGZDBWriteRecordPackedFile_vftable;
extern "C" const OwnedVTable ts2_cGZDBWriteRecordPackedFile_record_vftable;
extern "C" const OwnedVTable ts2_cGZDBWriteRecordPackedFile_ostream_vftable;
extern "C" const OwnedVTable ts2_cGZDBWriteRecordPackedFile_istream_vftable;
extern "C" const uint8_t cGZDBWriteRecordPackedFile_Constructor; // for the 0x9a70f0 row
inline const void *cGZDBWriteRecordPackedFile::OwnVTable() { return &ts2_cGZDBWriteRecordPackedFile_vftable; }
inline const void *cGZDBWriteRecordPackedFile::OwnRecordVTable() { return &ts2_cGZDBWriteRecordPackedFile_record_vftable; }
inline const void *cGZDBWriteRecordPackedFile::OwnOStreamVTable() { return &ts2_cGZDBWriteRecordPackedFile_ostream_vftable; }
inline const void *cGZDBWriteRecordPackedFile::OwnIStreamVTable() { return &ts2_cGZDBWriteRecordPackedFile_istream_vftable; }

// The hook rows' entry points: each runs our member, qualified, on the object it is given.
struct cGZDBWriteRecordPackedFileAdapters {
    using W = cGZDBWriteRecordPackedFile;
    static W *__fastcall DeletingDestructor(W *self, void *, uint32_t flags);
    static bool __fastcall GetFieldVoid(W *self, void *, void *out, uint32_t size);
    static bool __fastcall SetFieldVoid(W *self, void *, const void *src, uint32_t n);
    static uint32_t __fastcall GetSize(W *self, void *);
    static bool __fastcall SetSize(W *self, void *, uint32_t size);
    static uint32_t __fastcall GetPosition(W *self, void *);
    static bool __fastcall SeekAbsolute(W *self, void *, uint32_t position);
    static bool __fastcall SeekRelative(W *self, void *, int32_t offset);
    static void __fastcall Invalidate(W *self, void *);
    static bool __fastcall FlushToSegment(W *self, void *, uint32_t offset, uint32_t size);
};
