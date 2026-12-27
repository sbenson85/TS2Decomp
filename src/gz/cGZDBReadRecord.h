#pragma once
#include "game/owned.h"
#include "gz/cGZPersistDBSerialRecord.h"

#include <cstddef>
#include <cstdint>

// The packed file's records. cGZDBRecordPackedFile is their common base over cGZPersistDBSerialRecord (the kind and the
// error byte); its subclasses are the two read records here, cGZDBReadRecordPackedFile (the bytes stay in the .package
// file and are read on demand through a 0x1000-byte cache; 0x1060 bytes) and cGZDBReadRecordRAM (the bytes are a
// counted block in memory; 0x58 bytes), and the write record (cGZDBWriteRecordPackedFile.h). RVAs are 1.18.0.187.
//
// Vtables (the serial record's four faces):
//   file  primary 0xe5f534 (67 slots)  +4 0xe5f644 (21)  +0x20 0xe5f69c (24)  +0x30 0xe5f700 (24)
//   RAM   primary 0xe5f764 (64 slots)  +4 0xe5f868 (21)  +0x20 0xe5f8c0 (24)  +0x30 0xe5f924 (24)
// The primary tables are the serial record's with the raw read (27) and raw write (51) filled in, slots 52-56 (size,
// position, seek), 62 (Invalidate) and 63 (SetError); the file variant adds 64-66 (the cache). The +4 tables' slots 8-14
// are thunks to the primary's 27, 51 and 52-56.
//
// Every operation first asks GetAccessFlags (the record face's slot 5): zero means the record is closed and the
// operation fails (the file variant's GetFieldVoid then also sets the error byte).
class cGZDBRecordPackedFile : public cGZPersistDBSerialRecord {
public:
    static constexpr uint32_t kKindFile = 1, kKindRAM = 2, kKindMemory = 3; // kind 3: the write record

    uint32_t Kind() const { return mKind; }

    // The records live in the RZMemory heap (the segment's allocations, and the deleting destructors' free). Null on
    // failure: the segment then makes no record.
    static void *operator new(size_t size) noexcept;
    static void operator delete(void *block);

    // Both stream faces' slot 18 (0x3730d0, folded across classes): the error byte.
    uint32_t GetError() override;

    // Slot 62: closes the record for good (access flags 0, the child dropped, back to the start), whatever the segment
    // does with it next.
    virtual void Invalidate() = 0;
    // Slot 63 (0x9afde0, folded across classes): how a failed read marks the record.
    virtual void SetError(uint8_t error);

protected:
    // The serial record's part gets the key, the segment's record-owner face (`file` + 4, or null) as the child and the
    // flag dword; then the kind and no error.
    cGZDBRecordPackedFile(const cGZPersistResourceKey *key, void *file, uint32_t flag, uint32_t kind);
    ~cGZDBRecordPackedFile() noexcept(false) override;

    uint32_t mKind; // +0x44: kKindFile, kKindRAM or kKindMemory
    uint8_t mError; // +0x48

    friend struct cGZDBRecordPackedFileLayoutCheck;
};

struct cGZDBRecordPackedFileLayoutCheck {
    static_assert(offsetof(cGZDBRecordPackedFile, mKind) == 0x44, "kind at +0x44");
    static_assert(offsetof(cGZDBRecordPackedFile, mError) == 0x48, "error at +0x48");
};

// ---- The file-backed record (0x1060 bytes) ----------------------------------------------------------------------------

class cGZDBReadRecordPackedFile : public cGZDBRecordPackedFile {
public:
    static constexpr uint32_t kVTable = 0xe5f534;
    static constexpr uint32_t kRecordVTable = 0xe5f644;
    static constexpr uint32_t kOStreamVTable = 0xe5f69c;
    static constexpr uint32_t kIStreamVTable = 0xe5f700;
    static constexpr uint32_t kObjectSize = 0x1060;
    static constexpr uint32_t kCacheBytes = 0x1000;
    static constexpr uint32_t kIdSegment = 0x656b8f0c; // the segment's interface id (ReadSource asks the child for it)
    // Ours, one per face (vtable pairs, tests/vt_pairs.cpp).
    static const void *OwnVTable();
    static const void *OwnRecordVTable();
    static const void *OwnOStreamVTable();
    static const void *OwnIStreamVTable();

    // 0x9a6de0 (ret 0x14): kind 1, the record's file offset and size, position 0, an empty cache, and the access flags 1.
    cGZDBReadRecordPackedFile(uint32_t offset, uint32_t size, const cGZPersistResourceKey *key, void *file, uint32_t flag);
    // The deleting destructor is 0x9a78e0 (reached through the faces' slot 19/21 adjustors 0x9a76c6, 0x9a76ce, 0x9a76d6).
    ~cGZDBReadRecordPackedFile() noexcept(false) override;

    bool GetFieldVoid(void *dst, uint32_t n) override;       // slot 27, 0x9abc70 (ret 8)
    bool SetFieldVoid(const void *src, uint32_t n) override; // slot 51, 0x9afdf0 (ret 8): a file record is read-only
    uint32_t GetSize() override;                             // slot 52 (0x16e970, folded): the size
    // What a second reader of the same record is built from (the segment's DoOpenRecord): the place and the size.
    uint32_t FileOffset() const { return mOffset; }
    uint32_t DataSize() const { return mSize; }
    bool SetSize(uint32_t size) override;                    // slot 53 (0x18a7a0, folded): false
    uint32_t GetPosition() override;                         // slot 54 (0x1e0950, folded): the position
    // Slot 55, 0x9afa20 (ret 4; the RAM record's slot 55 is the same folded body): a position inside the record.
    bool SeekAbsolute(uint32_t position) override;
    bool SeekRelative(int32_t offset) override;              // slot 56, 0x9afb10 (ret 4)
    void Invalidate() override;                              // slot 62, 0x9a9ff0

    // Slot 64, 0x9af120 (ret 0xc): `n` bytes at file offset `offset`, through the segment (the child).
    virtual bool ReadSource(void *dst, uint32_t offset, uint32_t n);
    // Slot 65, 0x9ae500 (ret 8): `n` bytes at the position through the cache, refilling it as needed.
    virtual bool ReadBuffered(void *dst, uint32_t n);
    // Slot 66, 0x9a8050: the cached bytes from the position on (0 when the position is outside the cache).
    virtual uint32_t CachedRemaining();

private:
    uint32_t mOffset;       // +0x4c: where the record's bytes start in the file
    uint32_t mPosition;     // +0x50
    uint32_t mSize;         // +0x54
    uint32_t mCacheStart;   // +0x58: the position of mCache[0]; 0xffffffff: empty
    uint32_t mCacheLength;  // +0x5c
    uint8_t mCache[kCacheBytes]; // +0x60

    friend struct cGZDBReadRecordPackedFileLayoutCheck;
};

struct cGZDBReadRecordPackedFileLayoutCheck {
    static_assert(offsetof(cGZDBReadRecordPackedFile, mOffset) == 0x4c, "file offset at +0x4c");
    static_assert(offsetof(cGZDBReadRecordPackedFile, mPosition) == 0x50, "position at +0x50");
    static_assert(offsetof(cGZDBReadRecordPackedFile, mSize) == 0x54, "size at +0x54");
    static_assert(offsetof(cGZDBReadRecordPackedFile, mCacheStart) == 0x58, "cache start at +0x58");
    static_assert(offsetof(cGZDBReadRecordPackedFile, mCacheLength) == 0x5c, "cache length at +0x5c");
    static_assert(offsetof(cGZDBReadRecordPackedFile, mCache) == 0x60, "cache at +0x60");
    static_assert(sizeof(cGZDBReadRecordPackedFile) == cGZDBReadRecordPackedFile::kObjectSize, "0x1060 bytes");
};

// ---- The memory-backed record (0x58 bytes) ----------------------------------------------------------------------------

class cGZDBReadRecordRAM : public cGZDBRecordPackedFile {
public:
    static constexpr uint32_t kVTable = 0xe5f764;
    static constexpr uint32_t kRecordVTable = 0xe5f868;
    static constexpr uint32_t kOStreamVTable = 0xe5f8c0;
    static constexpr uint32_t kIStreamVTable = 0xe5f924;
    static constexpr uint32_t kObjectSize = 0x58;
    static const void *OwnVTable();
    static const void *OwnRecordVTable();
    static const void *OwnOStreamVTable();
    static const void *OwnIStreamVTable();

    // 0x9a6e60 (ret 0x14): kind 2 over a counted block (a reference count dword, the bytes after it), of which the
    // record takes a reference; position 0 and the access flags 1.
    cGZDBReadRecordRAM(uint32_t *block, uint32_t size, const cGZPersistResourceKey *key, void *file, uint32_t flag);
    // The deleting destructor is 0x9a7950: releases the block, then as the file record's.
    ~cGZDBReadRecordRAM() noexcept(false) override;

    bool GetFieldVoid(void *dst, uint32_t n) override;       // slot 27, 0x9abd20 (ret 8)
    bool SetFieldVoid(const void *src, uint32_t n) override; // slot 51, 0x9afe20 (ret 8): never up to the size
    uint32_t GetSize() override;                             // slot 52 (folded, as the file record's)
    // What a second reader of the same record shares (the segment's DoOpenRecord): the counted block and the size.
    uint32_t *Block() const { return mBlock; }
    uint32_t DataSize() const { return mSize; }
    bool SetSize(uint32_t size) override;                    // slot 53 (folded): false
    uint32_t GetPosition() override;                         // slot 54 (folded)
    bool SeekAbsolute(uint32_t position) override;           // slot 55 (0x9afa20, the file record's body)
    bool SeekRelative(int32_t offset) override;              // slot 56, 0x9afb50 (ret 4): signed
    void Invalidate() override;                              // slot 62, 0x9aa020: also releases the block

private:
    // Drops the record's reference of the block; the last one gives it back to the global allocator.
    static void ReleaseBlock(uint32_t *block);
    const uint8_t *Bytes() const { return reinterpret_cast<const uint8_t *>(mBlock + 1); }

    uint32_t *mBlock;   // +0x4c: the counted block (the count, then the bytes); null once invalidated
    uint32_t mPosition; // +0x50
    uint32_t mSize;     // +0x54

    friend struct cGZDBReadRecordRAMLayoutCheck;
};

struct cGZDBReadRecordRAMLayoutCheck {
    static_assert(offsetof(cGZDBReadRecordRAM, mBlock) == 0x4c, "block at +0x4c");
    static_assert(offsetof(cGZDBReadRecordRAM, mPosition) == 0x50, "position at +0x50");
    static_assert(offsetof(cGZDBReadRecordRAM, mSize) == 0x54, "size at +0x54");
    static_assert(sizeof(cGZDBReadRecordRAM) == cGZDBReadRecordRAM::kObjectSize, "0x58 bytes");
};

extern "C" const OwnedVTable ts2_cGZDBReadRecordPackedFile_vftable;
extern "C" const OwnedVTable ts2_cGZDBReadRecordPackedFile_record_vftable;
extern "C" const OwnedVTable ts2_cGZDBReadRecordPackedFile_ostream_vftable;
extern "C" const OwnedVTable ts2_cGZDBReadRecordPackedFile_istream_vftable;
extern "C" const OwnedVTable ts2_cGZDBReadRecordRAM_vftable;
extern "C" const OwnedVTable ts2_cGZDBReadRecordRAM_record_vftable;
extern "C" const OwnedVTable ts2_cGZDBReadRecordRAM_ostream_vftable;
extern "C" const OwnedVTable ts2_cGZDBReadRecordRAM_istream_vftable;
extern "C" const uint8_t cGZDBReadRecordPackedFile_Constructor; // for the 0x9a6de0 row
extern "C" const uint8_t cGZDBReadRecordRAM_Constructor;        // for the 0x9a6e60 row
inline const void *cGZDBReadRecordPackedFile::OwnVTable() { return &ts2_cGZDBReadRecordPackedFile_vftable; }
inline const void *cGZDBReadRecordPackedFile::OwnRecordVTable() { return &ts2_cGZDBReadRecordPackedFile_record_vftable; }
inline const void *cGZDBReadRecordPackedFile::OwnOStreamVTable() { return &ts2_cGZDBReadRecordPackedFile_ostream_vftable; }
inline const void *cGZDBReadRecordPackedFile::OwnIStreamVTable() { return &ts2_cGZDBReadRecordPackedFile_istream_vftable; }
inline const void *cGZDBReadRecordRAM::OwnVTable() { return &ts2_cGZDBReadRecordRAM_vftable; }
inline const void *cGZDBReadRecordRAM::OwnRecordVTable() { return &ts2_cGZDBReadRecordRAM_record_vftable; }
inline const void *cGZDBReadRecordRAM::OwnOStreamVTable() { return &ts2_cGZDBReadRecordRAM_ostream_vftable; }
inline const void *cGZDBReadRecordRAM::OwnIStreamVTable() { return &ts2_cGZDBReadRecordRAM_istream_vftable; }

// The hook rows' entry points (__thiscall bodies as __fastcall with the unused edx): each runs our member, qualified,
// on the object it is given, so the slots the body calls go through the object's own tables.
struct cGZDBReadRecordAdapters {
    using File = cGZDBReadRecordPackedFile;
    using RAM = cGZDBReadRecordRAM;
    static File *__fastcall FileDeletingDestructor(File *self, void *, uint32_t flags);
    static bool __fastcall FileGetFieldVoid(File *self, void *, void *dst, uint32_t n);
    static bool __fastcall FileSetFieldVoid(File *self, void *, const void *src, uint32_t n);
    static bool __fastcall FileSeekAbsolute(File *self, void *, uint32_t position);
    static bool __fastcall FileSeekRelative(File *self, void *, int32_t offset);
    static void __fastcall FileInvalidate(File *self, void *);
    static bool __fastcall FileReadSource(File *self, void *, void *dst, uint32_t offset, uint32_t n);
    static bool __fastcall FileReadBuffered(File *self, void *, void *dst, uint32_t n);
    static uint32_t __fastcall FileCachedRemaining(File *self, void *);
    static RAM *__fastcall RAMDeletingDestructor(RAM *self, void *, uint32_t flags);
    static bool __fastcall RAMGetFieldVoid(RAM *self, void *, void *dst, uint32_t n);
    static bool __fastcall RAMSetFieldVoid(RAM *self, void *, const void *src, uint32_t n);
    static bool __fastcall RAMSeekRelative(RAM *self, void *, int32_t offset);
    static void __fastcall RAMInvalidate(RAM *self, void *);
};
