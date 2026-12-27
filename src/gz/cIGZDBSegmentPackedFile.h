#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZPersistDBSegment;
class cIGZPersistResourceKeyFilter;
class cIGZString;
struct PackedFileInfo;

// cIGZDBSegmentPackedFile (interface id 0x286d4a6a): a DBPF .package file segment's own face. Slot order from the
// game's table (cGZDBSegmentPackedFile's primary table 0xe5fc58, 59 slots). Records are named by their four-dword key
// (type, group, instance, resource). Init, Shutdown, GetPath and SetPath have the names and signatures of
// cIGZPersistDBSegment's slots 3, 4, 11 and 12, so a class with both bases overrides each pair with one function.
class cIGZDBSegmentPackedFile : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x286d4a6a;

    virtual void *AsPersistDBSegment() = 0;                               // slot 3: the cIGZPersistDBSegment face
    virtual bool Init() = 0;                                              // slot 4
    virtual bool Shutdown() = 0;                                          // slot 5
    virtual uint32_t GetBaseOffset() = 0;                                 // slot 6: the package's offset in the file
    virtual bool SetBaseOffset(uint32_t offset) = 0;                      // slot 7: refused while open
    virtual void GetPath(cIGZString &path) = 0;                           // slot 8
    virtual bool SetPath(const cIGZString &path) = 0;                     // slot 9: refused while open
    virtual void GetFileUserVersion(uint32_t *major, uint32_t *minor) = 0; // slot 10: the header's
    virtual void GetUserVersion(uint32_t *major, uint32_t *minor) = 0;    // slot 11: what the next header gets
    virtual void SetUserVersion(uint32_t major, uint32_t minor) = 0;      // slot 12
    virtual bool GetDates(uint32_t *created, uint32_t *modified) = 0;     // slot 13
    virtual bool SetBuffering(uint32_t readSize, uint32_t writeSize) = 0; // slot 14
    virtual bool SetOptions(uint32_t options) = 0;                        // slot 15
    virtual void SetCompactRatio(float ratio) = 0;                        // slot 16: Flush compacts above it
    virtual void SetAcceptBadHoles(uint8_t accept) = 0;                  // slot 17: Open accepts a bad hole table
    virtual void SetCreateIfMissing(uint8_t value) = 0;                   // slot 18
    virtual bool IsRecordOpen(const uint32_t *key) = 0;                   // slot 19: a pending record has the key
    virtual bool CreateRecordFile(void *record, void **out) = 0;          // slot 20: a cIGZFile over a record
    virtual uint8_t ImportFile(const uint32_t *key, cIGZString *path) = 0; // slot 21: a file stored as a record
    virtual void *GetFile() = 0;                                          // slot 22: the cIGZFile
    virtual uint8_t ReopenIfDirty() = 0;                                  // slot 23
    virtual bool IsDirty() = 0;                                           // slot 24
    virtual uint32_t GetGroupInfo() = 0;                                  // slot 25
    virtual void SetGroupInfo(uint32_t value) = 0;                        // slot 26
    virtual uint32_t GetRecordStoredSize(const uint32_t *key) = 0;        // slot 27
    virtual uint32_t ReadRecordData(const uint32_t *key, void *dst, uint32_t *size) = 0; // slot 28: the stored bytes
    // Slot 29: true or false, declared 32-bit (callers test the whole eax).
    virtual uint32_t WriteRecordData(const uint32_t *key, const void *data, uint32_t size) = 0;
    virtual uint32_t GetRecordOffset(const uint32_t *key) = 0;            // slot 30
    virtual uint32_t CountTypes() = 0;                                    // slot 31
    virtual uint32_t CountGroups() = 0;                                   // slot 32
    virtual uint32_t SetRefTracking(uint8_t enable) = 0;                  // slot 33
    virtual uint32_t CopyToFile(void *path, cIGZPersistResourceKeyFilter *filter, uint32_t useOtherList, uint32_t keep) = 0; // slot 34
    virtual uint32_t CopyRecordsTo(cIGZPersistDBSegment *other, cIGZPersistResourceKeyFilter *filter, uint32_t useOtherList, uint32_t keep) = 0; // slot 35
    virtual uint8_t Compact() = 0;                                        // slot 36
    virtual bool VisitAllRecords() = 0;                                   // slot 37
    virtual bool SetCompressAll(uint8_t value) = 0;                       // slot 38
    virtual bool EditCompressedTypes(uint32_t type, bool add) = 0;        // slot 39
    virtual bool EditCompressedGroups(uint32_t group, bool add) = 0;      // slot 40
    virtual bool IsRecordCompressed(const uint32_t *key) = 0;             // slot 41
    virtual void SetRecordFullSize(const uint32_t *key, uint8_t useArg, uint32_t size) = 0; // slot 42
    virtual uint32_t GetCompressedStoredSize(const uint32_t *key) = 0;    // slot 43
    virtual bool AllocateSpace(uint32_t *outOffset, uint32_t length) = 0; // slot 44
    virtual bool AddFreeRange(uint32_t offset, uint32_t length) = 0;      // slot 45
    virtual bool Reserved46(uint32_t a, uint32_t b, uint32_t c) = 0;      // slot 46: always false
    virtual bool GetFreeRangeTotals(uint32_t *count, uint32_t *total) = 0; // slot 47
    virtual uint32_t GetIndexMinorVersion() = 0;                          // slot 48: the header's
    virtual void SetMatchFlagA(uint8_t value) = 0;                        // slot 49
    virtual void SetMatchFlagB(uint8_t value) = 0;                        // slot 50
    virtual void GetInfo(PackedFileInfo *out) = 0;                        // slot 51
    virtual bool GetRecordFlag(const uint32_t *key) = 0;                  // slot 52
    virtual bool OpenRecordForWrite(const uint32_t *key, void **out) = 0; // slot 53
    virtual uint8_t ExportRecord(const uint32_t *key, cIGZString *path) = 0; // slot 54: a record written to a file
    virtual bool SeekTo(uint32_t offset) = 0;                             // slot 55
    virtual bool ReadAt(void *dst, uint32_t offset, uint32_t length) = 0; // slot 56
    virtual bool ReadCountedAt(void *dst, uint32_t offset, uint32_t *length) = 0; // slot 57
    virtual bool WriteAt(const void *src, uint32_t offset, uint32_t length) = 0;  // slot 58
};
