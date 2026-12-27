#pragma once
#include <cstddef>
#include <cstdint>

#include "game/owned.h"
#include "gz/cIGZDBSerialRecordAsIGZFile.h"
#include "gz/cIGZFile.h"
#include "gz/cIGZPersistDBSerialRecord.h"

// cGZDBSerialRecordAsIGZFile: presents a cIGZPersistDBSerialRecord (the wrapped record) as a cIGZFile. Two interfaces:
// cIGZDBSerialRecordAsIGZFile at +0 (vtable 0xe5fbb0, whose slot 6 is the deleting destructor) and cIGZFile at +4
// (vtable 0xe5fbd0). RVAs are 1.18.0.187. Size 0x10: +8 the reference count, +0xc the wrapped record.
//
// The wrapper holds one reference to its record (null when none) and reaches the record through its interface.
// A new wrapper starts with a count of 0: its creator takes the first reference. The file face's own methods (Open,
// Flush, Remove, Copy, the path setters...) are the answers of a file that cannot do those things.
class cGZDBSerialRecordAsIGZFile : public cIGZDBSerialRecordAsIGZFile, public cIGZFile {
public:
    static constexpr uint32_t kVTable = 0xe5fbb0;     // the game's primary table
    static constexpr uint32_t kFileVTable = 0xe5fbd0; // its cIGZFile table
    static constexpr uint32_t kGZIID_cIGZUnknown = 0x00000001;
    static constexpr uint32_t kGZIID_cIGZFile = 0xe0203645;
    static constexpr uint32_t kGZIID_Self = 0x8a32c0ac; // cIGZDBSerialRecordAsIGZFile (not named in db/)

    // The wrapper takes a reference to `record` (when not null).
    explicit cGZDBSerialRecordAsIGZFile(cIGZPersistDBSerialRecord *record);
    virtual ~cGZDBSerialRecordAsIGZFile(); // slot 6, 0x9a7b30: closes and releases the record

    static const void *OwnVTable();     // our primary table: the image-free stand-in for kVTable
    static const void *OwnFileVTable(); // our cIGZFile table

    // cIGZUnknown (slots 0-2, 0x9adad0 / 0x145260 / 0x9af990; the file face's go through thunks to the same bodies).
    bool QueryInterface(uint32_t riid, void **ppvObj) override;
    uint32_t AddRef() override;
    uint32_t Release() override;

    // cIGZDBSerialRecordAsIGZFile.
    bool SetRecord(cIGZPersistDBSerialRecord *record) override; // 0x9afcd0
    cIGZPersistDBSerialRecord *GetRecord() override;            // 0x145770
    cIGZFile *AsFile() override;                                // 0x1c04e0

    // cIGZFile.
    bool Open(uint32_t access, uint32_t creation, uint32_t sharing) override; // 0x1474a0: never
    bool IsOpen() const override;                                             // 0x17da80: there is a record
    bool Close() override;                                                    // 0x9a8090
    int32_t Position() const override;                                        // 0x9ada80
    uint32_t Length() override;                                               // 0x9ad730
    bool SetLength(uint32_t length) override;                                 // 0x9b01e0
    int32_t SeekToBegin() override;                                           // 0x9afbe0
    int32_t SeekToEnd() override;                                             // 0x9afc10
    int32_t SeekToRelativePosition(int32_t offset) override;                  // 0x9afc80
    int32_t SeekToPosition(int32_t position) override;                        // 0x9afc50
    int32_t Seek(int32_t offset, uint32_t origin) override;                   // 0x9af9c0 (0 begin, 1 current, 2 end)
    bool Read(void *dst, uint32_t length) override;                           // 0x9ae4e0
    bool ReadWithCount(void *dst, uint32_t &length) override;                 // 0x9af930
    bool Write(const void *src, uint32_t length) override;                    // 0x9b1180
    bool WriteWithCount(const void *src, uint32_t &length) override;          // 0x9b26b0 (length becomes 0 when the write fails)
    bool Flush() override;
    bool SysFlush() override;
    bool Remove() override;
    bool Rename(const cIGZString &newPath) override;
    bool Exists() override; // there is a record
    bool Copy(const cIGZString &sourcePath, uint8_t overwrite) override;
    bool Copy(const cIGZFile *sourceFile, uint8_t overwrite) override;
    void GetPath(cIGZString &out) const override;
    const cIGZString *GetPath() const override; // 0x9ac870: the shared empty path string
    const char *GetPathCStr() const override;
    void SetPath(const cIGZString &path) override;
    void SetPath(const char *path) override;
    bool GetOpenModes(uint32_t *access, uint32_t *creation, uint32_t *sharing) const override; // 0x9ac800
    uintptr_t GetBuffering(int32_t *read, int32_t *write) const override;
    bool SetBuffering(int32_t readSize, int32_t writeSize) override;

private:
    uint32_t mRefCount = 0;                // +0x08
    cIGZPersistDBSerialRecord *mRecord;    // +0x0c: an owned reference
};

// Two table words, the count and the record: the layout the game's callers rely on.
static_assert(sizeof(cGZDBSerialRecordAsIGZFile) == 0x10, "cGZDBSerialRecordAsIGZFile: size");

// GetPath's static path string (a cRZString, 0x20 bytes) and its init guard, owned statics (owned.h): the image's
// objects in the hooked game, standalone/owned_statics.cpp's otherwise.
TS2_OWNED_STATIC(uint8_t, 10f500c)[0x20];
TS2_OWNED_STATIC(int, 10f502c);

// Our two vtables (the primary one, and the cIGZFile one at +4): the symbols alias the class's own tables (the pragmas
// are in the .cpp and standalone/owned_statics.cpp).
extern "C" const OwnedVTable ts2_cGZDBSerialRecordAsIGZFile_vftable;
extern "C" const OwnedVTable ts2_cGZDBSerialRecordAsIGZFile_file_vftable;
inline const void *cGZDBSerialRecordAsIGZFile::OwnVTable() { return &ts2_cGZDBSerialRecordAsIGZFile_vftable; }
inline const void *cGZDBSerialRecordAsIGZFile::OwnFileVTable() { return &ts2_cGZDBSerialRecordAsIGZFile_file_vftable; }
