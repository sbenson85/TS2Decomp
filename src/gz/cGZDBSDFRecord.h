#pragma once
#include "game/owned.h"
#include "gz/cGZPersistDBSerialRecord.h"
#include "gz/cIGZPersistDBSDFRecord.h"
#include "rz/cRZFile.h"

#include <cstddef>
#include <cstdint>

// The seek origins SeekTo passes to the file, by the record's origin (u32[3] at 0xe5e9f4: 0, 1, 2; the original reads past
// it for a larger origin, which ours refuses).
TS2_OWNED_STATIC(const uint32_t, e5e9f4)[3];

// cGZDBSDFRecord: a record of a directory segment (cGZDBSegmentDirectoryFiles), stored as one loose file that the
// record reads and writes as it goes. RVAs are 1.18.0.187. Faces in the game's order:
//   +0     cIGZPersistDBSDFRecord   0xe5ead4 (17 slots)
//   +4     cGZPersistDBSerialRecord 0xe5eb1c (62 slots)
//   +8     cGZPersistDBRecord       0xe5ec18 (21 slots)
//   +0x24  cRZOStream               0xe5ec70
//   +0x34  cRZIStream               0xe5ecd4
// Object: 0x188 bytes, built in place by the segment (OpenRecordFile, 0x9a2110); the deleting destructor 0x99eb00 frees
// it (reached through the +8, +0x24 and +0x34 adjustors 0x99ead3, 0x99eadb, 0x99eae3).
//
// Writing over an existing file (mode 2) first copies it to a temporary backup file; CloseFile drops the backup and
// AbortFile copies it back. Reads need mode 1, writes mode 2 or 3 (WriteCounted only "not 1"), and seeking mode 1.
class cGZDBSDFRecord : public cIGZPersistDBSDFRecord, public cGZPersistDBSerialRecord {
public:
    static constexpr uint32_t kVTable = 0xe5ead4;
    static constexpr uint32_t kSerialVTable = 0xe5eb1c;  // +4
    static constexpr uint32_t kRecordVTable = 0xe5ec18;  // +8
    static constexpr uint32_t kOStreamVTable = 0xe5ec70; // +0x24
    static constexpr uint32_t kIStreamVTable = 0xe5ecd4; // +0x34
    static constexpr uint32_t kFileBuffer = 0x1000; // the file's read and write buffers
    // Ours, one per face (vtable pairs, tests/vt_pairs.cpp).
    static const void *OwnVTable();
    static const void *OwnSerialVTable();
    static const void *OwnRecordVTable();
    static const void *OwnOStreamVTable();
    static const void *OwnIStreamVTable();

    // Inlined in OpenRecordFile: the serial record's part (0x99b840: no key, `segment` the child, values as stored),
    // closed, with both files unnamed and no mode.
    explicit cGZDBSDFRecord(cIGZUnknown *segment);
    // 0x99eb00 (the deleting destructor): a file still open is put back as AbortFile does; frees 0x188.
    ~cGZDBSDFRecord() noexcept(false) override;

    // cIGZUnknown, for all five faces.
    bool QueryInterface(uint32_t riid, void **ppvObj) override; // slot 0, 0x9a2610: kIid here, the rest the serial record's
    uint32_t AddRef() override;                                 // slot 1, 0x99f2e0: the serial record's
    uint32_t Release() override;                                // slot 2, 0x9a2780: the serial record's

    // cIGZPersistDBSDFRecord. Each needs the record open; the file is mFile.
    uint32_t GetSize() override;                                    // slot 3, 0x9a1c50: the length; -1 when closed
    bool GetFieldVoid(void *dst, uint32_t size) override;           // slot 4, 0x9a1460
    bool SetFieldVoid(const void *src, uint32_t size) override;     // slot 5, 0x9a28d0
    uint32_t ReadCounted(void *dst, uint32_t count) override;       // slot 6, 0x9a2740
    uint32_t WriteCounted(const void *src, uint32_t count) override; // slot 7, 0x9a2bd0
    bool GetPositionTo(int32_t *out) override;                      // slot 8, 0x9a2ba0: *out 0 when closed
    bool SeekTo(uint32_t position, uint32_t origin) override;       // slot 9, 0x9a27e0: not past the end
    // Slot 10, 0x9a10d0 (and the output stream's slot 3, thunk 0x9a10e9): the file's Flush when open and not reading.
    uint32_t Flush() override;
    bool GetPath(cIGZString **out) override;      // slot 11, 0x9a1b00
    bool GetFileName(cIGZString **out) override;  // slot 12, 0x9a1a60 (0x1c1ea9 with the extension)
    bool GetExtension(cIGZString **out) override; // slot 13, 0x9a13c0 (0x1c1e0e)
    // Slot 14, 0x9a1c80: the mode and its access flags first (1 read, 2 write; an unknown mode none), even when
    // already open (false then). Opens the file with 4 KB buffers: mode 1 for reading an existing file, 2 for writing
    // an existing one (after the backup copy), 3 for writing a new or emptied one. On success the key and open; a failed
    // open (not a failed backup) runs AbortFile.
    bool OpenFile(const cGZPersistResourceKey *key, const cIGZString *path, uint32_t mode) override;
    bool CloseFile() override; // slot 15, 0x99fa50: the file closed, a mode-2 backup removed
    bool AbortFile() override; // slot 16, 0x99ed10: the file closed, a mode-2 file copied back from its backup

    // The serial face's own slots (+4; entered with the serial record's this).
    cIGZPersistDBRecord *AsPersistDBRecord() override; // slot 3, 0x99f330: the +8 face
    bool SetSize(uint32_t size) override;              // slot 53, 0x9a2a40: the file's SetLength
    uint32_t GetPosition() override;                   // slot 54, 0x9a1b90: the file's Position; -1 when closed
    bool SeekAbsolute(uint32_t position) override;     // slot 55, 0x9a2820 (read mode only)
    bool SeekRelative(int32_t offset) override;        // slot 56, 0x9a2860 (read mode only)

    // The mode the record was opened with (0 before the first OpenFile and after closing a mode-2 record).
    uint32_t OpenMode() const { return mMode; }

private:
    bool IsOpenFor(uint32_t mode) const { return mOpen && mMode == mode; }
    // The record's files are called through their interface, as the original does: its calls go through the file's
    // table.
    cIGZFile &File() { return mFile; }
    cIGZFile &BackupFile() { return mBackupFile; }

    bool mOpen;          // +0x48
    cRZFile mFile;       // +0x4c: the record's file
    cRZFile mBackupFile; // +0xe8: mode 2's copy of the file as it was
    uint32_t mMode;      // +0x184

    friend struct cGZDBSDFRecordLayoutCheck;
};

struct cGZDBSDFRecordLayoutCheck {
    static_assert(offsetof(cGZDBSDFRecord, mOpen) == 0x48, "open at +0x48");
    static_assert(offsetof(cGZDBSDFRecord, mFile) == 0x4c, "file at +0x4c");
    static_assert(offsetof(cGZDBSDFRecord, mBackupFile) == 0xe8, "backup file at +0xe8");
    static_assert(offsetof(cGZDBSDFRecord, mMode) == 0x184, "mode at +0x184");
    static_assert(sizeof(cGZDBSDFRecord) == 0x188, "the size 0x99eb00 frees");
};

extern "C" const OwnedVTable ts2_cGZDBSDFRecord_vftable;
extern "C" const OwnedVTable ts2_cGZDBSDFRecord_serial_vftable;
extern "C" const OwnedVTable ts2_cGZDBSDFRecord_record_vftable;
extern "C" const OwnedVTable ts2_cGZDBSDFRecord_ostream_vftable;
extern "C" const OwnedVTable ts2_cGZDBSDFRecord_istream_vftable;
inline const void *cGZDBSDFRecord::OwnVTable() { return &ts2_cGZDBSDFRecord_vftable; }
inline const void *cGZDBSDFRecord::OwnSerialVTable() { return &ts2_cGZDBSDFRecord_serial_vftable; }
inline const void *cGZDBSDFRecord::OwnRecordVTable() { return &ts2_cGZDBSDFRecord_record_vftable; }
inline const void *cGZDBSDFRecord::OwnOStreamVTable() { return &ts2_cGZDBSDFRecord_ostream_vftable; }
inline const void *cGZDBSDFRecord::OwnIStreamVTable() { return &ts2_cGZDBSDFRecord_istream_vftable; }

// The hook rows' entry points (__thiscall bodies as __fastcall with the unused edx): each runs our member, qualified,
// on the face the game enters it with, so the slots the body calls go through the object's own tables.
struct cGZDBSDFRecordAdapters {
    using Self = cGZDBSDFRecord;
    using Serial = cIGZPersistDBSerialRecord; // the +4 face the serial slots are entered with
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppvObj);
    static uint32_t __fastcall AddRef(Self *self, void *);
    static uint32_t __fastcall Release(Self *self, void *);
    static uint32_t __fastcall GetSize(Self *self, void *);
    static bool __fastcall GetFieldVoid(Self *self, void *, void *dst, uint32_t size);
    static bool __fastcall SetFieldVoid(Self *self, void *, const void *src, uint32_t size);
    static uint32_t __fastcall ReadCounted(Self *self, void *, void *dst, uint32_t count);
    static uint32_t __fastcall WriteCounted(Self *self, void *, const void *src, uint32_t count);
    static bool __fastcall GetPositionTo(Self *self, void *, int32_t *out);
    static bool __fastcall SeekTo(Self *self, void *, uint32_t position, uint32_t origin);
    static uint32_t __fastcall Flush(Self *self, void *);
    static bool __fastcall GetPath(Self *self, void *, cIGZString **out);
    static bool __fastcall GetFileName(Self *self, void *, cIGZString **out);
    static bool __fastcall GetExtension(Self *self, void *, cIGZString **out);
    static bool __fastcall OpenFile(Self *self, void *, const cGZPersistResourceKey *key, const cIGZString *path, uint32_t mode);
    static bool __fastcall CloseFile(Self *self, void *);
    static bool __fastcall AbortFile(Self *self, void *);
    static cIGZPersistDBRecord *__fastcall AsPersistDBRecord(Serial *self, void *);
    static bool __fastcall SetSize(Serial *self, void *, uint32_t size);
    static uint32_t __fastcall GetPosition(Serial *self, void *);
    static bool __fastcall SeekAbsolute(Serial *self, void *, uint32_t position);
    static bool __fastcall SeekRelative(Serial *self, void *, int32_t offset);
};
