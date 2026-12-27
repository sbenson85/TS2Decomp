#pragma once
// Sims2Pack archive writer and shared archive file metadata (standalone shape).
//
// cTSArchiveFileInfo (0xb4 bytes) describes one packaged file (GUID, version, type, path, display name, description,
// length). cTSArchiveWriter (0x80 bytes, vtable 0xeb9048, 14 slots, framework class / iid 0xad50ac22) collects archive
// metadata, required packs, game version, and packaged files (with optional per-language descriptions), then writes a
// ".Sims2Pack" archive: magic header ("Sims2 Packager 1.0"), 4-byte total header length, XML manifest built via
// cIGZXmlBufferWriter, and the raw bytes of each packaged file.
//
// Creation: cTSCommonCOMDirector registers creator 0xcca760 (which calls constructor 0xcc8ac0).
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <vector>

class cIGZXmlWriter;

// Comparator for std::map<cRZString, cRZString> matching the image's std::string::operator< ordering.
struct cTSArchiveStringLess {
    bool operator()(const cRZString &a, const cRZString &b) const { return a.mString < b.mString; }
};

using cTSArchiveStringMap = std::map<cRZString, cRZString, cTSArchiveStringLess>;

// Metadata for a single packaged file inside a Sims2Pack archive (0xb4 bytes).
struct cTSArchiveFileInfo {
    static constexpr uint32_t kSize = 0xb4;

    cTSArchiveFileInfo();                                // 0xcc8810
    cTSArchiveFileInfo(const cTSArchiveFileInfo &other); // 0xcc85f0
    ~cTSArchiveFileInfo();                               // 0xcc9700
    cTSArchiveFileInfo &operator=(const cTSArchiveFileInfo &other);

    uint32_t mGuid[4];      // +0x00 128-bit GUID/CRC (four 32-bit words)
    cRZString mVersion;     // +0x10 defaults to "0"
    cRZString mType;        // +0x30 asset type tag (e.g. "lot", "sim")
    cRZString mFileName;    // +0x50 source file path (writer) or packaged file name (reader)
    cRZString mDisplayName; // +0x70 display name (CDATA)
    cRZString mDescription; // +0x90 description (CDATA)
    uint32_t mLength;       // +0xb0 byte length (populated by reader)
};

static_assert(sizeof(cTSArchiveFileInfo) == cTSArchiveFileInfo::kSize, "cTSArchiveFileInfo size");
static_assert(offsetof(cTSArchiveFileInfo, mGuid) == 0x00 && offsetof(cTSArchiveFileInfo, mVersion) == 0x10 &&
                  offsetof(cTSArchiveFileInfo, mType) == 0x30 && offsetof(cTSArchiveFileInfo, mFileName) == 0x50 &&
                  offsetof(cTSArchiveFileInfo, mDisplayName) == 0x70 &&
                  offsetof(cTSArchiveFileInfo, mDescription) == 0x90 &&
                  offsetof(cTSArchiveFileInfo, mLength) == 0xb0,
              "cTSArchiveFileInfo layout");

// 0xcca1f0 (__cdecl): formats a 4-word GUID as "%08x%08x%08x%08x" into `out` and returns `out`.
cIGZString *__cdecl FormatArchiveGuid(const uint32_t guid[4], cIGZString *out);

// 0xccc2e0 (__cdecl): parses up to 32 hex digits from the right end of `hexStr` into 4 words at `out`,
// zero-filling any leading words not covered, and returns `out`.
uint32_t *__cdecl ParseArchiveGuid(const cRZString &hexStr, uint32_t out[4]);

// Writer file entry: cTSArchiveFileInfo plus per-language localized descriptions (0xbc bytes).
struct cTSArchiveWriterFileEntry : public cTSArchiveFileInfo {
    static constexpr uint32_t kSize = 0xbc;

    explicit cTSArchiveWriterFileEntry(const cTSArchiveFileInfo &info); // 0xcc80a0
    cTSArchiveWriterFileEntry(const cTSArchiveWriterFileEntry &) = default;
    cTSArchiveWriterFileEntry(cTSArchiveWriterFileEntry &&) = default;
    cTSArchiveWriterFileEntry &operator=(const cTSArchiveWriterFileEntry &) = default;
    cTSArchiveWriterFileEntry &operator=(cTSArchiveWriterFileEntry &&) = default;
    ~cTSArchiveWriterFileEntry() = default;

    cTSArchiveStringMap mLocaleTexts; // +0xb4 language -> localized description
};

static_assert(sizeof(cTSArchiveWriterFileEntry) == cTSArchiveWriterFileEntry::kSize, "cTSArchiveWriterFileEntry size");
static_assert(offsetof(cTSArchiveWriterFileEntry, mLocaleTexts) == 0xb4, "cTSArchiveWriterFileEntry layout");

// cITSArchiveWriter interface (iid 0xad50ac22, 14 slots matching 0xeb9048).
class cITSArchiveWriter : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xad50ac22;

    virtual bool SetFileName(const cIGZString &fileName) = 0;                                         // slot 3
    virtual const cIGZString *GetFileName() = 0;                                                      // slot 4
    virtual bool SetType(const cIGZString &type) = 0;                                                 // slot 5
    virtual const cIGZString *GetType() = 0;                                                          // slot 6
    virtual bool AddFile(const cIGZString &type, const cIGZString &fileName, const uint32_t *guid,
                         const cIGZString &version, const cIGZString &description) = 0;               // slot 7
    virtual bool AddFileInfo(const cTSArchiveFileInfo &info) = 0;                                     // slot 8
    virtual bool AddLocaleDescription(const uint32_t *guid, const cIGZString &language,
                                      const cIGZString &text) = 0;                                    // slot 9
    virtual bool AddRequiredPack(const cIGZString &packName) = 0;                                     // slot 10
    virtual bool SetGameVersion(const cIGZString &version) = 0;                                       // slot 11
    virtual bool Write(uint8_t createMode) = 0;                                                       // slot 12
    virtual ~cITSArchiveWriter() = default;                                                           // slot 13
};

class cTSArchiveWriter : public cITSArchiveWriter {
public:
    static constexpr uint32_t kSize = 0x80;
    static constexpr uint32_t kVTable = 0xeb9048;

    cTSArchiveWriter();           // 0xcc8ac0
    ~cTSArchiveWriter() override; // 0xcc9a90 (body), 0xcc9d50 (deleting dtor, slot 13)

    cTSArchiveWriter(const cTSArchiveWriter &) = delete;
    cTSArchiveWriter &operator=(const cTSArchiveWriter &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override;                                          // slot 0, 0xccb620
    uint32_t AddRef() override;                                                                       // slot 1, folded 0x148fb0
    uint32_t Release() override;                                                                      // slot 2, folded 0x14a1f0
    bool SetFileName(const cIGZString &fileName) override;                                            // slot 3, 0xccbff0
    const cIGZString *GetFileName() override;                                                         // slot 4, folded 0x142840
    bool SetType(const cIGZString &type) override;                                                    // slot 5, 0xccc250
    const cIGZString *GetType() override;                                                             // slot 6, folded 0x23eec0
    bool AddFile(const cIGZString &type, const cIGZString &fileName, const uint32_t *guid,
                 const cIGZString &version, const cIGZString &description) override;                  // slot 7, 0xcc9e80
    bool AddFileInfo(const cTSArchiveFileInfo &info) override;                                        // slot 8, 0xcc9db0
    bool AddLocaleDescription(const uint32_t *guid, const cIGZString &language,
                              const cIGZString &text) override;                                       // slot 9, 0xcc9f30
    bool AddRequiredPack(const cIGZString &packName) override;                                        // slot 10, 0xcca090
    bool SetGameVersion(const cIGZString &version) override;                                          // slot 11, 0xcca1c0
    bool Write(uint8_t createMode) override;                                                          // slot 12, 0xccbb20

    // 0xccc430: serializes the Sims2Package XML manifest into `xmlWriter`.
    bool WriteHeader(cIGZXmlWriter *xmlWriter);

    uint32_t mRefCount;                                 // +0x04 starts at 0
    cRZString mFilePath;                                // +0x08 target .Sims2Pack path
    cRZString mArchiveType;                             // +0x28 defaults to "assets"
    std::vector<cTSArchiveWriterFileEntry> mFiles;      // +0x48 packaged file entries
    std::vector<cRZString> mRequiredPacks;              // +0x54 required expansion/stuff pack names
    cRZString mGameVersion;                             // +0x60 comma-delimited game version string
};

static_assert(sizeof(cTSArchiveWriter) == cTSArchiveWriter::kSize, "cTSArchiveWriter size");
static_assert(offsetof(cTSArchiveWriter, mRefCount) == 0x04 && offsetof(cTSArchiveWriter, mFilePath) == 0x08 &&
                  offsetof(cTSArchiveWriter, mArchiveType) == 0x28 && offsetof(cTSArchiveWriter, mFiles) == 0x48 &&
                  offsetof(cTSArchiveWriter, mRequiredPacks) == 0x54 &&
                  offsetof(cTSArchiveWriter, mGameVersion) == 0x60,
              "cTSArchiveWriter layout");

// Hook entry points (non-virtual adapters for the image's RVAs).
struct cTSArchiveWriterAdapters {
    // cTSArchiveFileInfo / cTSArchiveWriterFileEntry
    static cTSArchiveFileInfo *__fastcall ConstructFileInfo(void *memory, void *edx);
    static cTSArchiveFileInfo *__fastcall CopyConstructFileInfo(void *memory, void *edx,
                                                                const cTSArchiveFileInfo *other);
    static void __fastcall DestructFileInfo(cTSArchiveFileInfo *self, void *edx);
    static cTSArchiveWriterFileEntry *__fastcall ConstructWriterEntry(void *memory, void *edx,
                                                                      const cTSArchiveFileInfo *info);

    // cTSArchiveWriter creation & lifecycle
    static cTSArchiveWriter *__cdecl Create();
    static cTSArchiveWriter *__fastcall Construct(void *memory, void *edx);
    static void __fastcall Destruct(cTSArchiveWriter *self, void *edx);
    static cTSArchiveWriter *__fastcall DeletingDestruct(cTSArchiveWriter *self, void *edx, uint32_t flags);

    // cTSArchiveWriter virtual slots & helper
    static bool __fastcall QueryInterface(cTSArchiveWriter *self, void *edx, uint32_t riid, void **ppv);
    static bool __fastcall SetFileName(cTSArchiveWriter *self, void *edx, const cIGZString *fileName);
    static bool __fastcall SetType(cTSArchiveWriter *self, void *edx, const cIGZString *type);
    static bool __fastcall AddFile(cTSArchiveWriter *self, void *edx, const cIGZString *type,
                                   const cIGZString *fileName, const uint32_t *guid, const cIGZString *version,
                                   const cIGZString *description);
    static bool __fastcall AddFileInfo(cTSArchiveWriter *self, void *edx, const cTSArchiveFileInfo *info);
    static bool __fastcall AddLocaleDescription(cTSArchiveWriter *self, void *edx, const uint32_t *guid,
                                                const cIGZString *language, const cIGZString *text);
    static bool __fastcall AddRequiredPack(cTSArchiveWriter *self, void *edx, const cIGZString *packName);
    static bool __fastcall SetGameVersion(cTSArchiveWriter *self, void *edx, const cIGZString *version);
    static bool __fastcall Write(cTSArchiveWriter *self, void *edx, uint32_t createMode);
    static bool __fastcall WriteHeader(cTSArchiveWriter *self, void *edx, cIGZXmlWriter *xmlWriter);
};
