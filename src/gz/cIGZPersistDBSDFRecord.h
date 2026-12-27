#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZString;
struct cGZPersistResourceKey;

// cIGZPersistDBSDFRecord (interface id 0x856c8d04): a record of a directory segment (cGZDBSegmentDirectoryFiles), kept
// as one loose file on disk. Slot order from the game's table (cGZDBSDFRecord's primary table 0xe5ead4, 17 slots).
// Slots 3-5 have the names and signatures of cIGZPersistDBSerialRecord's raw size, read and write (its slots 52, 27,
// 51), and slot 10 those of the output stream's Flush, so a class with both bases overrides each pair with one function.
class cIGZPersistDBSDFRecord : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x856c8d04;
    // OpenFile's modes.
    static constexpr uint32_t kModeRead = 1;   // read an existing file
    static constexpr uint32_t kModeWrite = 2;  // write over an existing file, with a backup copy
    static constexpr uint32_t kModeCreate = 3; // write a new or emptied file

    virtual uint32_t GetSize() = 0;                                    // slot 3: the file's length
    virtual bool GetFieldVoid(void *dst, uint32_t size) = 0;           // slot 4: the raw read (read mode only)
    virtual bool SetFieldVoid(const void *src, uint32_t size) = 0;     // slot 5: the raw write (write or create mode)
    virtual uint32_t ReadCounted(void *dst, uint32_t count) = 0;       // slot 6: the bytes read
    virtual uint32_t WriteCounted(const void *src, uint32_t count) = 0; // slot 7: the bytes written
    virtual bool GetPositionTo(int32_t *out) = 0;                      // slot 8
    virtual bool SeekTo(uint32_t position, uint32_t origin) = 0;       // slot 9
    virtual uint32_t Flush() = 0;                                      // slot 10
    // Slots 11-13: a new string (one reference, the caller's) with the file's path, its name with its extension, or its
    // extension. False, *out untouched, when the record is not open.
    virtual bool GetPath(cIGZString **out) = 0;      // slot 11
    virtual bool GetFileName(cIGZString **out) = 0;  // slot 12
    virtual bool GetExtension(cIGZString **out) = 0; // slot 13
    // Slot 14: opens the file at `path` in `mode` as the record `key`.
    virtual bool OpenFile(const cGZPersistResourceKey *key, const cIGZString *path, uint32_t mode) = 0;
    virtual bool CloseFile() = 0; // slot 15: keeps what was written
    virtual bool AbortFile() = 0; // slot 16: puts a written file back as it was
};
