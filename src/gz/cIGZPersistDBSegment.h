#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

struct cGZPersistResourceKey;
class cIGZPersistDBRecord;
class cIGZPersistResourceKeyFilter;
class cIGZPersistResourceKeyList;
class cIGZString;

// cIGZPersistDBSegment (interface id 0x656b8f0c): one segment of the resource database, a store of records by key (a
// .package file, a directory of files, a set of packed files). Slots 0..32 of every segment's table; the record slots
// (18..32) are implemented once by cGZPersistDBSegment, which takes the segment's lock around its own protected
// virtuals. Keys are passed by address; a record handle is the record's cIGZPersistDBRecord face.
class cIGZPersistDBSegment : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x656b8f0c;

    virtual bool Init() = 0;                                   // 3
    virtual bool Shutdown() = 0;                               // 4
    virtual uint8_t Open(bool read, bool write) = 0;           // 5: the open mode (bit 0 read, bit 1 write), 0 on failure
    virtual bool AutoOpen(bool read, bool write) = 0;          // 6: open on first use with this mode
    virtual bool IsOpen() const = 0;                           // 7
    virtual bool IsWritable() const = 0;                       // 8
    virtual uint8_t Close() = 0;                               // 9
    virtual uint8_t Flush() = 0;                               // 10
    virtual void GetPath(cIGZString &path) = 0;                // 11
    virtual bool SetPath(const cIGZString &path) = 0;          // 12
    virtual bool Lock() = 0;                                   // 13
    virtual bool Unlock() = 0;                                 // 14
    virtual uint32_t GetSegmentID() const = 0;                 // 15
    virtual bool SetSegmentID(const uint32_t *id) = 0;         // 16
    virtual void SetSegmentCache(cIGZUnknown *cache) = 0;      // 17
    virtual uint32_t GetRecordCount(cIGZPersistResourceKeyFilter *filter) = 0; // 18
    virtual uint32_t GetResourceKeyList(cIGZPersistResourceKeyList *list,
                                        cIGZPersistResourceKeyFilter *filter) = 0;                    // 19
    virtual bool TestForRecord(const cGZPersistResourceKey &key) = 0;                                 // 20
    virtual uint32_t GetRecordSize(const cGZPersistResourceKey &key) = 0;                             // 21
    virtual bool OpenRecord(const cGZPersistResourceKey &key, cIGZPersistDBRecord **out, uint32_t mode) = 0; // 22
    virtual bool CreateNewRecord(const cGZPersistResourceKey &key, cIGZPersistDBRecord **out) = 0;    // 23
    virtual bool CloseRecord(cIGZPersistDBRecord *record) = 0;                                        // 24
    virtual bool AbortRecord(cIGZPersistDBRecord *record) = 0;                                        // 25
    virtual bool DeleteRecord(const cGZPersistResourceKey &key) = 0;                                  // 26
    virtual uint32_t ReadRecord(const cGZPersistResourceKey &key, void *data, uint32_t *size) = 0;   // 27
    virtual bool WriteRecord(const cGZPersistResourceKey &key, const void *data, uint32_t size) = 0;  // 28
    virtual uint32_t GetSegmentChangeID() = 0;                                                        // 29
    virtual bool GetRecordChangeID(const cGZPersistResourceKey &key, uint32_t *changeId) = 0;         // 30
    virtual void SetNamespace(cIGZUnknown *ns) = 0;                                                   // 31
    virtual bool GetNamespace(cIGZUnknown **out) = 0;                                                 // 32
};
