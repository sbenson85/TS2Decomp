#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

struct cGZPersistResourceKey;
class cIGZFileNameToResKeyConverter;
class cIGZPersistDBRecord;
class cIGZPersistDBSegment;
class cIGZPersistRESIDtoExtensionMap;
class cIGZString;
class cRZString;

// cIGZPersistDBSegmentDirectoryFiles (interface id 0x856c8cf7): a segment whose records are the files of one
// directory, one file per resource key. Slot order from the game's table (cGZDBSegmentDirectoryFiles's primary table
// 0xe5ed64, 37 slots). Init, Shutdown, Open, GetPath and SetPath have the names and signatures of
// cIGZPersistDBSegment's slots 3, 4, 5, 11 and 12, so a class with both bases overrides each pair with one function.
class cIGZPersistDBSegmentDirectoryFiles : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x856c8cf7;

    virtual cIGZPersistDBSegment *AsPersistDBSegment() = 0;               // slot 3: the cIGZPersistDBSegment face
    virtual bool Init() = 0;                                              // slot 4
    virtual bool Shutdown() = 0;                                          // slot 5
    virtual uint8_t Open(bool read, bool write) = 0;                      // slot 6
    virtual const cIGZString *GetPathString() = 0;                        // slot 7: the directory, '\\'-terminated
    virtual void GetPath(cIGZString &path) = 0;                           // slot 8
    virtual bool SetPath(const cIGZString &path) = 0;                     // slot 9: refused while open
    virtual void SetGroupID(uint32_t group) = 0;                          // slot 10
    virtual uint32_t GetGroupID() = 0;                                    // slot 11
    virtual cIGZPersistRESIDtoExtensionMap *GetExtensionMap() = 0;        // slot 12: not add-ref'd
    virtual bool CopyExtensionMap(cIGZPersistRESIDtoExtensionMap **out) = 0; // slot 13: a new map, add-ref'd
    virtual bool AddExtension(uint32_t type, const cIGZString &extension) = 0; // slot 14
    virtual void SetHexInstanceDigits(bool leading, bool trailing) = 0;   // slot 15
    virtual void SetHashNameInstances(bool hash) = 0;                     // slot 16: instance = hash of the name
    virtual bool GetFileName(const cGZPersistResourceKey *key, cIGZString *out) = 0; // slot 17
    virtual bool GetFilePath(const cGZPersistResourceKey *key, cIGZString *out) = 0; // slot 18: directory + name
    virtual bool KeyFromFileName(const cIGZString *name, const cIGZString *extension,
                                 cGZPersistResourceKey *out) = 0;         // slot 19
    virtual bool IsResourceFileName(const cIGZString *name) = 0;          // slot 20
    virtual bool NewKey(uint32_t type, cGZPersistResourceKey *out) = 0;   // slot 21: an unused instance
    virtual uint32_t GetFileNames(cIGZString **names, uint32_t max) = 0;  // slot 22
    virtual bool SetKeyConverter(cIGZFileNameToResKeyConverter *converter) = 0; // slot 23
    virtual cIGZFileNameToResKeyConverter *GetKeyConverter() = 0;         // slot 24
    virtual bool GetAutoRefresh() = 0;                                    // slot 25
    virtual bool SetAutoRefresh(bool enable, uint32_t seconds) = 0;       // slot 26
    virtual bool Refresh() = 0;                                           // slot 27: rescan the directory
    virtual void SetMatchInstanceOnly(bool value) = 0;                    // slot 28
    virtual void SetMatchResourceZero(bool value) = 0;                    // slot 29
    virtual void Log(const char *text) = 0;                               // slot 30: does nothing in this build
    virtual bool OpenRecordForWrite(const cGZPersistResourceKey *key, cIGZPersistDBRecord **out) = 0; // slot 31
    virtual bool OpenRecordFile(const cGZPersistResourceKey *key, cIGZPersistDBRecord **out,
                                uint32_t mode) = 0;                       // slot 32
    virtual bool BuildKeyList() = 0;                                      // slot 33
    virtual bool FileChanged(const cRZString *path, bool added) = 0;      // slot 34
    virtual bool GetFileNameFromKey(const cGZPersistResourceKey *key, cIGZString *name,
                                    cIGZString *extension) = 0;           // slot 35
    virtual bool GetFileNameAndExtension(const cGZPersistResourceKey *key, cIGZString *name,
                                         cIGZString *extension) = 0;      // slot 36
};
