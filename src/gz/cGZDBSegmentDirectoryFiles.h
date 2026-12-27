#pragma once
#include <cstddef>
#include <cstdint>
#include <list>
#include <unordered_map>
#include <vector>

#include "game/owned.h"
#include "gz/cGZDBSDFRecord.h"
#include "gz/cGZPersistDBSegment.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cGZRESIDtoExtensionMap.h"
#include "gz/cIGZPersistDBSegmentDirectoryFiles.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/GameAllocator.h" // GZServiceAllocator
#include "rz/cRZCallbackTimer.h"
#include "rz/cRZRandom.h"
#include "rz/cRZString.h"

class DirectoryScan;
class cIGZFileNameToResKeyConverter;
class cIGZPersistResourceKeyFilter;

// The containers are MSVC 14.40 std::unordered_map / std::list, the same types and layout the game uses, so the
// game's tables can be worked on with ours. The hashers are not noexcept on purpose: the game's clear() is the
// plain one (free every node, reset every bucket), which MSVC uses only when the hasher may throw.

// The file table hashes a key by its instance and compares all four fields.
struct DirKeyHash {
    size_t operator()(const cGZPersistResourceKey &key) const { return key.instance; }
};
struct DirKeyEqual {
    bool operator()(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b) const
    {
        return a.type == b.type && a.group == b.group && a.instance == b.instance && a.resource == b.resource;
    }
};

// A cached answer to "which file has this instance with resource 0 ignored" (see FindEntry).
struct DirInstanceProbe {
    bool found;
    uint32_t resource; // the resource of the file that matched
};
struct DirInstanceHash {
    size_t operator()(uint32_t instance) const { return instance; }
};

// A counted pointer to an open record. Destroying it releases the record, as the game's list node destructor does.
struct DirOpenRecord {
    cGZDBSDFRecord *record = nullptr;
    explicit DirOpenRecord(cGZDBSDFRecord *r) : record(r) {}
    DirOpenRecord(const DirOpenRecord &other) : record(other.record)
    {
        if (record) record->AddRef();
    }
    DirOpenRecord &operator=(const DirOpenRecord &) = delete;
    ~DirOpenRecord()
    {
        if (record) record->Release();
    }
    // The record's handle as the game compares it (its cGZPersistDBRecord face; null for a null record).
    const cIGZPersistDBRecord *Face() const { return static_cast<const cGZPersistDBRecord *>(record); }
};

// One file of the directory: its name (relative to the segment's path) and its open records, newest first.
struct DirFileEntry {
    cRZString name;
    std::list<DirOpenRecord> open;

    DirFileEntry() = default;
    // 0x99e3e0: constructs an entry with `fileName` and an empty open-record list.
    explicit DirFileEntry(const cRZString &fileName) : name(fileName) {}
    // 0x99e2c0: copies `name` and each open record (AddRef on each non-null record).
    DirFileEntry(const DirFileEntry &other) = default;
    DirFileEntry(DirFileEntry &&) = default;
    DirFileEntry &operator=(const DirFileEntry &) = delete;
    // 0x99e7b0: destroys `open` (releasing each record) then `name`.
    ~DirFileEntry() = default;

    // 0x9a0d70: removes the first open record whose handle is `face`.
    void RemoveOpenRecord(const cIGZPersistDBRecord *face);
};

using DirProbeMap = std::unordered_map<uint32_t, DirInstanceProbe, DirInstanceHash>;
using DirFileMap = std::unordered_map<cGZPersistResourceKey, DirFileEntry, DirKeyHash, DirKeyEqual>;
static_assert(sizeof(DirProbeMap) == 0x20 && sizeof(DirFileMap) == 0x20, "MSVC unordered_map layout");
static_assert(sizeof(DirFileEntry) == 0x28, "file entry: name and list");

// The key list GetResourceKeyList appends to: its memory comes from the allocator service.
using DirKeyVector = std::vector<cGZPersistResourceKey, GZServiceAllocator<cGZPersistResourceKey>>;

// cGZDBSegmentDirectoryFiles: a database segment backed by a directory of loose files (one file per resource key),
// next to the .package segments (cGZDBSegmentPackedFile). RVAs are 1.18.0.187.
//
// Faces in the game's order:
//   +0  cIGZPersistDBSegmentDirectoryFiles 0xe5ed64 (37 slots)
//   +4  cGZPersistDBSegment                0xe5edfc (50 slots; QueryInterface, AddRef, Release, Init, Shutdown, Open,
//                                                    GetPath, SetPath and the deleting destructor are shared with the
//                                                    +0 face, the game's +4 entries being adjustor thunks)
//
// Files are named by their key: the instance in hex (and the group, when it is not the segment's), or through a key
// converter set with SetKeyConverter; the extension gives the type (the extension map, filled from the "CN_DBSDF"
// registry entries on Open). The table of files is built on Open (BuildKeyList, from the segment cache when it still
// matches the directory) and kept up to date by Refresh, on a timer when auto-refresh is on.
class cGZDBSegmentDirectoryFiles : public cIGZPersistDBSegmentDirectoryFiles, public cGZPersistDBSegment {
public:
    static constexpr uint32_t kVTable = 0xe5ed64;    // the game's tables
    static constexpr uint32_t kSubVTable = 0xe5edfc;
    static const void *OwnVTable();                  // ours (vtable pairs, tests/vt_pairs.cpp)
    static const void *OwnSegmentVTable();           // the +4 face's
    static constexpr uint32_t kIdSelf = cIGZPersistDBSegmentDirectoryFiles::kIid; // +0

    // 0x99e4c0: empty tables and path, the hex naming with leading digits, a refresh period of 120 seconds, the random
    // source seeded from the clock.
    cGZDBSegmentDirectoryFiles();
    // 0x99ebf0 (the deleting destructor; the +4 face's slot 33 is its thunk 0x99eaeb): Shutdown, then the members (the
    // timer, then the key converter's reference) and the base. noexcept because ~cRZAutoRefCount is noexcept(false)
    // (mKeyConverter), which would otherwise make this destructor potentially-throwing against the base's (C2694).
    ~cGZDBSegmentDirectoryFiles() noexcept override;
    cGZDBSegmentDirectoryFiles(const cGZDBSegmentDirectoryFiles &) = delete;
    cGZDBSegmentDirectoryFiles &operator=(const cGZDBSegmentDirectoryFiles &) = delete;

    // cIGZUnknown, for both faces.
    // Slot 0, 0x9a2660: kIdSelf answers the +0 face; any other id goes to the base (the +4 face's ids).
    bool QueryInterface(uint32_t riid, void **ppvObj) override;
    // Slot 1, 0x99f310 (folded with other classes' counters, so not hooked): the count goes up by one.
    uint32_t AddRef() override;
    // Slot 2, 0x9a27b0: the count goes down by one; at zero, Destroy (the count is not reset) and 0.
    uint32_t Release() override;

    // cIGZPersistDBSegmentDirectoryFiles (the +0 face).
    // Slot 3, 0x1c04e0 (shared): the +4 face.
    cIGZPersistDBSegment *AsPersistDBSegment() override;
    // Slot 4, 0x9a1de0 (+4 slot 3): marks the segment initialised. True.
    bool Init() override;
    // Slot 5, 0x9a2a60 (+4 slot 4): true at once unless initialised. Otherwise stops the refresh timer, closes when
    // open, resets the path, ids, next instance and hex naming, drops the scan, the extensions and the files, releases
    // the key converter and returns the base's Shutdown.
    bool Shutdown() override;
    // Slot 6, 0x9a1fc0 (+4 slot 5): true at once when already open. Not initialised, an empty path or neither access
    // asked: logged, false. For writing with mWriteNeedsDirectory the directory must exist. Fills the extension map
    // from the registry's "CN_DBSDF" entries for the group (AddRegisteredExtensions), then BuildKeyList answers; on
    // success with auto-refresh the timer is started.
    uint8_t Open(bool read, bool write) override;
    // Slot 7, 0x1d3f80 (shared): the path.
    const cIGZString *GetPathString() override;
    // Slot 8, 0x9a1b70 (+4 slot 11): path = the directory.
    void GetPath(cIGZString &path) override;
    // Slot 9, 0x9a29c0 (+4 slot 12): false while open or for an empty path. Otherwise stores it, a '\\' appended unless
    // it ends in one or in '/'. True.
    bool SetPath(const cIGZString &path) override;
    // Slot 10, 0x1d44f0 (shared).
    void SetGroupID(uint32_t group) override;
    // Slot 11, 0x1d3db0 (folded with the +4 face's GetSegmentID: the same body at another offset).
    uint32_t GetGroupID() override;
    // Slot 12, 0x1d3ae0 (shared): the extension map itself, no reference added.
    cIGZPersistRESIDtoExtensionMap *GetExtensionMap() override;
    // Slot 13, 0x9a1bb0: a new map (one reference) holding a copy of the extensions, into *out. True.
    bool CopyExtensionMap(cIGZPersistRESIDtoExtensionMap **out) override;
    // Slot 14, 0x99ed70: the extension map's AddExtension.
    bool AddExtension(uint32_t type, const cIGZString &extension) override;
    // Slot 15, 0x9a28b0: which hex digits of a file name are its instance (see KeyFromFileName).
    void SetHexInstanceDigits(bool leading, bool trailing) override;
    // Slot 16, 0x9a28a0: names without hex digits get the hash of the name as instance.
    void SetHashNameInstances(bool hash) override;
    // Slot 17, 0x9a14a0: EnsureOpen; false when FindEntry finds nothing, else out = the file's name. True.
    bool GetFileName(const cGZPersistResourceKey *key, cIGZString *out) override;
    // Slot 18, 0x9a1520: GetFileName into a local; on success out = the path followed by the name.
    bool GetFilePath(const cGZPersistResourceKey *key, cIGZString *out) override;
    // Slot 19, 0x9a15f0: the key a file name (without extension) and extension stand for. With a key converter: the
    // joined name answers through it. Else instance and group come from hex digits: with mHexLeading, 8 leading hex
    // digits are the instance (16: then the group); else with mHexTrailing, 8 trailing ones the instance (16: instance
    // then group); else with mHashNameInstances the instance is Crc24(name) | 0xff000000; the group is the segment's
    // unless read. The extension gives the type (else false). out = {type, group, instance} (resource untouched); the
    // namespace translates it in place. True.
    bool KeyFromFileName(const cIGZString *name, const cIGZString *extension, cGZPersistResourceKey *out) override;
    // Slot 20, 0x9a1e80: with a key converter it answers. Else the name without extension and the extension (its
    // leading '.' removed) go to KeyFromFileName with a scratch key.
    bool IsResourceFileName(const cIGZString *fileName) override;
    // Slot 21, 0x9a1100: EnsureOpen; false unless initialised. out = {type, group, n} for n counting up from
    // mNextInstance (advanced past each n tried) until a key is not in the files table; true then. False when
    // mNextInstance reaches 0xffffffff.
    bool NewKey(uint32_t type, cGZPersistResourceKey *out) override;
    // Slot 22, 0x9a0c80: under the lock, EnsureOpen; without names the file count, else the file names into
    // names[0..] in table order until max or a null entry; the count written.
    uint32_t GetFileNames(cIGZString **names, uint32_t max) override;
    // Slot 23, 0x9a2980: the new converter gets a reference (when it is not null and differs) before the old one is
    // released. True.
    bool SetKeyConverter(cIGZFileNameToResKeyConverter *converter) override;
    // Slot 24, 0x24ad60 (shared): no reference added.
    cIGZFileNameToResKeyConverter *GetKeyConverter() override;
    // Slot 25, 0x67ef90 (shared).
    bool GetAutoRefresh() override;
    // Slot 26, 0x9a2920: a change of `enable` stops the timer, or starts it when initialised. The period becomes
    // max(seconds, 15). True.
    bool SetAutoRefresh(bool enable, uint32_t seconds) override;
    // Slot 27, 0x9a00b0: false unless initialised. Lists the directory's files and keeps those IsResourceFileName
    // accepts, lowercased; when some are kept and the table has files, the table's names (lowercased) are matched
    // against them: every unmatched name is reported removed and every unmatched listed file added (FileChanged); true
    // when anything was reported. With auto-refresh the timer is restarted with a fresh random delay.
    bool Refresh() override;
    // Slot 28, 0x1d3ac0: FindEntry may match a key with resource 0 by its instance alone.
    void SetMatchInstanceOnly(bool value) override;
    // Slot 29, 0x1d3aa0 (shared): FindEntry may match a key with a resource by its resource-0 file.
    void SetMatchResourceZero(bool value) override;
    // Slot 30, 0x300a0 (shared, empty in this build): the log the other slots write to.
    void Log(const char *text) override;
    // Slot 31, 0x9a0990: OpenRecordFile for writing.
    bool OpenRecordForWrite(const cGZPersistResourceKey *key, cIGZPersistDBRecord **out) override;
    // Slot 32, 0x9a2110 (access: 1 read, 2 write, 3 create; the game's log calls it OpenRecordInternal): EnsureOpen;
    // false (logged) unless initialised or with access 0. A key FindEntry doesn't find can't be read; a file with open
    // records can't be written or created, nor read when its newest record is open for writing (each logged). The
    // file name: GetFileNameAndExtension (joined with '.') to create, else GetFileName. A new record is opened on the
    // segment's path + name; on success it joins the front of the file's open list (a new file gets an entry named by
    // the name) and its handle answers out; failing that it is removed from the open list of the entry at the exact
    // key (ORIGINAL-BUG, see the .cpp). True only when both succeeded.
    bool OpenRecordFile(const cGZPersistResourceKey *key, cIGZPersistDBRecord **out, uint32_t access) override;
    // Slot 33, 0x99f360: false (logged) when the directory is missing. With a segment cache and a volume stamp the key
    // list is read from the cache record {0xa079ce1b, 0, Crc32(path)} (stamp, count, then key, name size and name per
    // file); when that fails the directory is listed: every file whose name gives a key is added, a key already present
    // is logged. Then the list is written back to the cache when there is one. True. Needs mScan: Open makes it first
    // (the game's only caller), and listing the directory goes through it unchecked.
    bool BuildKeyList() override;
    // Slot 34, 0x99ed80 (a file name relative to the path): a file appeared in or left the directory. EnsureOpen.
    // Added: the name's key gets an entry named by it unless the table has the key already; false. Removed: the first
    // file in table order with no open records whose lowercased name equals the name exactly is erased; true then,
    // else false.
    bool FileChanged(const cRZString *fileName, bool added) override;
    // Slot 35, 0x9a2fb0: the key, translated by the namespace when there is one, goes to the key converter when there
    // is one. Otherwise the extension map must know the type (else logged, false); name = the instance in hex, or
    // instance and group when the group is not the segment's. True.
    bool GetFileNameFromKey(const cGZPersistResourceKey *key, cIGZString *name, cIGZString *extension) override;
    // Slot 36, 0x9a2fa0: GetFileNameFromKey.
    bool GetFileNameAndExtension(const cGZPersistResourceKey *key, cIGZString *name, cIGZString *extension) override;

    // cGZPersistDBSegment (the +4 face's own slots).
    // Slot 6, 0x99f340: the access EnsureOpen opens with. True.
    bool AutoOpen(bool read, bool write) override;
    // Slot 7, 0x1d3df0.
    bool IsOpen() const override;
    // Slot 8, 0x1d3e00.
    bool IsWritable() const override;
    // Slot 9, 0x99f980: true at once unless open. Closes every open record (no null check) and empties each file's
    // open list (releasing the records), then clears the state, the extensions and the files and drops the scan. True.
    uint8_t Close() override;
    // Slot 10, 0x144910 (shared, not hooked): nothing to flush. True.
    uint8_t Flush() override { return true; }
    // Slot 15, 0x1d3db0 (folded with the +0 face's GetGroupID).
    uint32_t GetSegmentID() const override;
    // Slot 16, 0x9a2a20: the group follows the first segment id set. True.
    bool SetSegmentID(const uint32_t *id) override;
    // Slot 34, 0x9a0ee0: Shutdown through the +0 face, then the base's Destroy (the deleting destructor).
    void Destroy() override;

protected:
    // Slot 35, 0x9a0bf0: EnsureOpen, then whether FindEntry finds the key.
    bool DoTestForRecord(const cGZPersistResourceKey &key) override;
    // Slot 36, 0x9a0650: EnsureOpen; -1 unless initialised, or (logged) when FindEntry finds nothing. Every open record
    // open for writing answers its size (the last answer counts); that answer when it is not -1, else the file's length
    // (-1 when there is no file).
    uint32_t DoGetRecordSize(const cGZPersistResourceKey &key) override;
    // Slot 37, 0x9a08e0: EnsureOpen; mode bit 1 opens for writing, else bit 0 for reading, else false.
    bool DoOpenRecord(const cGZPersistResourceKey &key, cIGZPersistDBRecord **out, uint32_t mode) override;
    // Slot 38, 0x99ff20: OpenRecordFile to create; on success the instance's probe is erased.
    bool DoCreateNewRecord(const cGZPersistResourceKey &key, cIGZPersistDBRecord **out) override;
    // Slots 39 (0x99fe80) and 40 (0x99fde0): the record's key finds its file, whose first open record with that handle
    // is closed (or aborted) and removed. False when the file or the record is not found, or the record is null.
    bool DoCloseRecord(cIGZPersistDBRecord *record) override;
    bool DoAbortRecord(cIGZPersistDBRecord *record) override;
    // Slot 41, 0x99ff60: EnsureOpen; false unless initialised, when FindEntry finds nothing or when the file has open
    // records (each logged). Else the entry is erased, the file deleted (its answer ignored) and the instance's probe
    // erased. True.
    bool DoDeleteRecord(const cGZPersistResourceKey &key) override;
    // Slot 42, 0x9a09b0: EnsureOpen; -1 and *size = 0 unless initialised, when FindEntry finds nothing or when the
    // file's only open record is open for writing (each logged). Without a buffer: *size = 0 and the file's length.
    // Else the file is opened for reading: failing, *size = 0 and -1; else min(length, *size) bytes are read into it,
    // *size = the count read, and that count returned.
    uint32_t DoReadRecord(const cGZPersistResourceKey &key, void *data, uint32_t *size) override;
    // Slot 43, 0x1474a0 (shared, not hooked): records are written through their handles only.
    bool DoWriteRecord(const cGZPersistResourceKey &, const void *, uint32_t) override { return false; }
    // Slot 44, 0x9a0630: DoGetResourceKeyList without a list.
    uint32_t DoGetRecordCount(cIGZPersistResourceKeyFilter *filter) override;
    // Slot 45, 0x9a0810: EnsureOpen; counts the files, in table order, that the filter accepts (all of them without
    // one), appending their keys to the list when there is one.
    uint32_t DoGetResourceKeyList(cIGZPersistResourceKeyList *list, cIGZPersistResourceKeyFilter *filter) override;
    // Slot 47, 0x9a0520, no EnsureOpen: false unless initialised or when FindEntry finds nothing. Else *changeId = 0
    // and, unless the file's only open record is open for writing, when the file has a length and a modification time
    // that is not 0, *changeId = time ^ length. True.
    bool DoGetRecordChangeID(const cGZPersistResourceKey &key, uint32_t *changeId) override;

public:
    // Non-virtual helpers (public for their hook rows).
    // 0x9a0f00: the files table's entry for key, else the end. See the .cpp for the instance-only matching through
    // the probes.
    DirFileMap::iterator FindEntry(const cGZPersistResourceKey &key);
    // 0x9a1df0: forgets the probe of key->instance.
    void EraseProbe(const cGZPersistResourceKey *key);
    // 0x9a2f30 (a __thiscall on the files table; __fastcall takes it in ecx the same way).
    static void __fastcall ClearFiles(DirFileMap *files);
    // 0x9a11c0 (__cdecl): the stamp BuildKeyList checks the cached key list against. The path is copied without one
    // trailing separator; the volume of its drive (GetVolumeInformationA on "<drive>\", or on null when the path names
    // no drive) decides: a volume that answers with a file system name not starting with "NTFS" gives 0; otherwise
    // (a name starting with NTFS, or the call failed) the directory's modification time (PathFileTime 0x1c2068 with 2).
    // The same as DirectoryListing's FolderStamp (0x1f6870), which the game builds as its own copy.
    static uint32_t __cdecl VolumeStamp(const cRZString &path);
    // 0x9a2b30: unless the timer runs, a random delay in [period, 2 * period] seconds; the timer calls
    // RefreshCallback with this once after it.
    void StartRefreshTimer();

private:
    // The prologue the record functions share: when not open and an auto-open access is set, Open with it; if that
    // fails and both accesses are set, Open again for reading only.
    void EnsureOpen();
    // DoCloseRecord and DoAbortRecord.
    bool FinishRecord(cIGZPersistDBRecord *record, bool abort);

    DirProbeMap mProbes;                 // +0x1c: instance -> cached FindEntry answer
    bool mInitialized = false;           // +0x3c: Init sets it, Shutdown clears it
    bool mWriteNeedsDirectory = false;   // +0x3d: Open for writing fails unless the directory exists
    // Unused: the constructor (0x99e4c0) sets it to true and nothing reads it.
    bool mUnused3E = true;         // +0x3e
    uint32_t mNextInstance = 1;          // +0x40: next instance NewKey tries
    uint32_t mState = 0;                 // +0x44: bit 0 open for reading, bit 1 for writing
    bool mAutoOpenRead = false;          // +0x48: AutoOpen
    bool mAutoOpenWrite = false;         // +0x49
    cRZString mPath;                     // +0x4c: the directory, '\\'-terminated
    DirectoryScan *mScan = nullptr;      // +0x6c: the directory's scan, made by Open
    uint32_t mGroupID = 0;               // +0x70: the group of keys named by instance alone
    uint32_t mSegmentID = 0;             // +0x74: SetSegmentID stores it, Shutdown clears it; nothing here reads it
    bool mHexLeading = true;             // +0x78: SetHexInstanceDigits
    bool mHexTrailing = false;           // +0x79
    bool mHashNameInstances = false;     // +0x7a
    cGZRESIDtoExtensionMap mExtensionMap; // +0x7c: type <-> file extension
    DirFileMap mFiles;                   // +0x8c: resource key -> file
    cRZAutoRefCount<cIGZFileNameToResKeyConverter> mKeyConverter; // +0xac: released after the timer is destroyed
    bool mMatchInstanceOnly = false;     // +0xb0
    bool mMatchResourceZero = false;     // +0xb1
    bool mAutoRefresh = false;           // +0xb2
    uint32_t mRefreshSeconds = 120;      // +0xb4: at least 15; the timer runs between this and twice this
    cRZCallbackTimer mTimer;             // +0xb8: the refresh timer
    cRZRandom mRandom;                   // +0xe0: the refresh delays
    // Unused: the last 12 bytes of the 0xf8-byte object, which the constructor (0x99e4c0) leaves as allocated and
    // nothing touches.
    uint8_t mUnusedEC[12];         // +0xec

    friend struct cGZDBSegmentDirectoryFilesAdapters;
    friend struct cGZDBSegmentDirectoryFilesLayoutCheck;
};

struct cGZDBSegmentDirectoryFilesLayoutCheck {
    using F = cGZDBSegmentDirectoryFiles;
    static_assert(sizeof(F) == 0xf8, "cGZDBSegmentDirectoryFiles: 0xf8 bytes (the size 0x99ebf0 frees)");
    static_assert(offsetof(F, mRefCount) == 8, "count at +8");
    static_assert(offsetof(F, mSegmentCache) == 0x14 && offsetof(F, mNamespace) == 0x18, "base members");
    static_assert(offsetof(F, mProbes) == 0x1c, "probes at +0x1c");
    static_assert(offsetof(F, mInitialized) == 0x3c, "+0x3c");
    static_assert(offsetof(F, mWriteNeedsDirectory) == 0x3d, "+0x3d");
    static_assert(offsetof(F, mUnused3E) == 0x3e, "+0x3e");
    static_assert(offsetof(F, mNextInstance) == 0x40, "+0x40");
    static_assert(offsetof(F, mState) == 0x44, "state at +0x44");
    static_assert(offsetof(F, mAutoOpenRead) == 0x48 && offsetof(F, mAutoOpenWrite) == 0x49, "+0x48");
    static_assert(offsetof(F, mPath) == 0x4c, "path at +0x4c");
    static_assert(offsetof(F, mScan) == 0x6c, "scan at +0x6c");
    static_assert(offsetof(F, mGroupID) == 0x70 && offsetof(F, mSegmentID) == 0x74, "ids at +0x70");
    static_assert(offsetof(F, mHexLeading) == 0x78 && offsetof(F, mHashNameInstances) == 0x7a, "+0x78");
    static_assert(offsetof(F, mExtensionMap) == 0x7c, "extension map at +0x7c");
    static_assert(offsetof(F, mFiles) == 0x8c, "files at +0x8c");
    static_assert(offsetof(F, mKeyConverter) == 0xac, "+0xac");
    static_assert(offsetof(F, mMatchInstanceOnly) == 0xb0 && offsetof(F, mAutoRefresh) == 0xb2, "+0xb0");
    static_assert(offsetof(F, mRefreshSeconds) == 0xb4, "+0xb4");
    static_assert(offsetof(F, mTimer) == 0xb8, "timer at +0xb8");
    static_assert(offsetof(F, mRandom) == 0xe0, "random at +0xe0");
    static_assert(offsetof(F, mUnusedEC) == 0xec, "+0xec");
};

extern "C" const OwnedVTable ts2_cGZDBSegmentDirectoryFiles_vftable;         // the +0 face's
extern "C" const OwnedVTable ts2_cGZDBSegmentDirectoryFiles_segment_vftable; // the +4 face's
extern "C" const uint8_t cGZDBSegmentDirectoryFiles_Constructor; // cGZDBSegmentDirectoryFiles(), for the 0x99e4c0 row
inline const void *cGZDBSegmentDirectoryFiles::OwnVTable() { return &ts2_cGZDBSegmentDirectoryFiles_vftable; }
inline const void *cGZDBSegmentDirectoryFiles::OwnSegmentVTable()
{
    return &ts2_cGZDBSegmentDirectoryFiles_segment_vftable;
}

// The hook rows' entry points (__thiscall bodies as __fastcall with the unused edx): each runs our member, qualified,
// on the object it is given. The +4 face's own slots receive the cGZPersistDBSegment subobject, as the game's do.
struct cGZDBSegmentDirectoryFilesAdapters {
    using Self = cGZDBSegmentDirectoryFiles;
    using Segment = cGZPersistDBSegment;
    using Key = cGZPersistResourceKey;
    using Record = cIGZPersistDBRecord;
    using Filter = cIGZPersistResourceKeyFilter;
    // +0 face (and the slots it shares with the +4 face)
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);
    static uint32_t __fastcall Release(Self *self, void *);
    static bool __fastcall Init(Self *self, void *);
    static bool __fastcall Shutdown(Self *self, void *);
    static uint8_t __fastcall Open(Self *self, void *, bool read, bool write);
    static void __fastcall GetPath(Self *self, void *, cIGZString &path);
    static bool __fastcall SetPath(Self *self, void *, const cIGZString &path);
    static bool __fastcall CopyExtensionMap(Self *self, void *, cIGZPersistRESIDtoExtensionMap **out);
    static bool __fastcall AddExtension(Self *self, void *, uint32_t type, const cIGZString &extension);
    static void __fastcall SetHexInstanceDigits(Self *self, void *, bool leading, bool trailing);
    static void __fastcall SetHashNameInstances(Self *self, void *, bool hash);
    static bool __fastcall GetFileName(Self *self, void *, const Key *key, cIGZString *out);
    static bool __fastcall GetFilePath(Self *self, void *, const Key *key, cIGZString *out);
    static bool __fastcall KeyFromFileName(Self *self, void *, const cIGZString *name, const cIGZString *extension,
                                           Key *out);
    static bool __fastcall IsResourceFileName(Self *self, void *, const cIGZString *fileName);
    static bool __fastcall NewKey(Self *self, void *, uint32_t type, Key *out);
    static uint32_t __fastcall GetFileNames(Self *self, void *, cIGZString **names, uint32_t max);
    static bool __fastcall SetKeyConverter(Self *self, void *, cIGZFileNameToResKeyConverter *converter);
    static bool __fastcall SetAutoRefresh(Self *self, void *, bool enable, uint32_t seconds);
    static bool __fastcall Refresh(Self *self, void *);
    static void __fastcall SetMatchInstanceOnly(Self *self, void *, bool value);
    static bool __fastcall OpenRecordForWrite(Self *self, void *, const Key *key, Record **out);
    static bool __fastcall OpenRecordFile(Self *self, void *, const Key *key, Record **out, uint32_t access);
    static bool __fastcall BuildKeyList(Self *self, void *);
    static bool __fastcall FileChanged(Self *self, void *, const cRZString *fileName, bool added);
    static bool __fastcall GetFileNameFromKey(Self *self, void *, const Key *key, cIGZString *name,
                                              cIGZString *extension);
    static bool __fastcall GetFileNameAndExtension(Self *self, void *, const Key *key, cIGZString *name,
                                                   cIGZString *extension);
    // +4 face's own slots
    static bool __fastcall AutoOpen(Segment *self, void *, bool read, bool write);
    static bool __fastcall IsOpen(Segment *self, void *);
    static bool __fastcall IsWritable(Segment *self, void *);
    static uint8_t __fastcall Close(Segment *self, void *);
    static bool __fastcall SetSegmentID(Segment *self, void *, const uint32_t *id);
    static void __fastcall Destroy(Segment *self, void *);
    static bool __fastcall DoTestForRecord(Segment *self, void *, const Key &key);
    static uint32_t __fastcall DoGetRecordSize(Segment *self, void *, const Key &key);
    static bool __fastcall DoOpenRecord(Segment *self, void *, const Key &key, Record **out, uint32_t mode);
    static bool __fastcall DoCreateNewRecord(Segment *self, void *, const Key &key, Record **out);
    static bool __fastcall DoCloseRecord(Segment *self, void *, Record *record);
    static bool __fastcall DoAbortRecord(Segment *self, void *, Record *record);
    static bool __fastcall DoDeleteRecord(Segment *self, void *, const Key &key);
    static uint32_t __fastcall DoReadRecord(Segment *self, void *, const Key &key, void *data, uint32_t *size);
    static uint32_t __fastcall DoGetRecordCount(Segment *self, void *, Filter *filter);
    static uint32_t __fastcall DoGetResourceKeyList(Segment *self, void *, cIGZPersistResourceKeyList *list,
                                                    Filter *filter);
    static bool __fastcall DoGetRecordChangeID(Segment *self, void *, const Key &key, uint32_t *changeId);
    // Callbacks: the refresh timer's (0x9a2b90) and the registry enumeration's (0x99fb10: a "CN_DBSDF" entry named by
    // the group in hex lists "type:extension" pairs, comma-separated, an extension marked ":filenameasinstanceid"
    // turning on SetHashNameInstances).
    static void __cdecl RefreshCallback(void *data);
    static void __cdecl AddRegisteredExtensions(const cIGZString *key, const cIGZString *value, void *data);
    // DirFileEntry helpers.
    static void __fastcall DestructDirFileEntry(DirFileEntry *self, void *) { self->~DirFileEntry(); } // 0x99e7b0
    static DirFileEntry *__fastcall CopyDirFileEntry(DirFileEntry *self, void *, const DirFileEntry &other) // 0x99e2c0
    {
        return ::new (self) DirFileEntry(other);
    }
    static DirFileEntry *__fastcall ConstructDirFileEntry(DirFileEntry *self, void *, const cRZString &name) // 0x99e3e0
    {
        return ::new (self) DirFileEntry(name);
    }
};
