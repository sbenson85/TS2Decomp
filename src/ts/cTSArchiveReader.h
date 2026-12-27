#pragma once
// Sims2Pack archive reader (standalone shape).
//
// cTSArchiveReader (0x14c bytes, vtable 0xeb9084, 21 slots, framework class / iid 0x2d524d58) opens a ".Sims2Pack"
// archive, validates the magic header ("Sims2 Packager 1.0") and 4-byte total header length, parses the XML manifest
// via cIGZExpatXmlParser + cTSArchiveXMLHandler, and exposes archive metadata (type, code/archive version, required
// packs, game versions, packaged file list) plus single-file, bulk, and header extraction.
//
// Creation: cTSCommonCOMDirector registers creator 0xcca700 (which calls constructor 0xcc8920).
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "rz/cRZFile.h"
#include "rz/cRZString.h"
#include "ts/cTSArchiveWriter.h"
#include "ts/cTSArchiveXMLHandler.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cIGZExpatXmlParser;

// 0xcca800 (__thiscall on cTSArchiveFileInfo): returns the base file name (without directory or extension) of
// `info.mFileName`.
cRZString GetArchiveFileBaseName(const cTSArchiveFileInfo &info);

// 0xccb2b0 (__thiscall on cTSArchiveFileInfo): returns true if any of the four GUID words in `info.mGuid` is nonzero.
bool ArchiveFileHasGuid(const cTSArchiveFileInfo &info);

// 0xccb930 (__thiscall on cTSArchiveXMLHandler): registers all six Expat handler faces of `handler` on `parser`.
bool AttachArchiveXmlHandler(cTSArchiveXMLHandler *handler, cIGZExpatXmlParser *parser);

// 0xccc2a0 (__thiscall on cTSArchiveXMLHandler): assigns `handler->mLanguage` and returns whether it is non-empty.
bool SetArchiveXmlHandlerLanguage(cTSArchiveXMLHandler *handler, const cRZString &language);

// cITSArchiveReader interface (iid 0x2d524d58, 21 slots matching 0xeb9084).
class cITSArchiveReader : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x2d524d58;

    virtual bool SetFileName(const cIGZString &fileName) = 0;                                          // slot 3
    virtual const cIGZString *GetFileName() = 0;                                                       // slot 4
    virtual bool SetLanguage(const cRZString &language) = 0;                                           // slot 5
    virtual const cIGZString *GetType() = 0;                                                           // slot 6
    virtual bool GetFileCount(uint32_t &outCount) = 0;                                                 // slot 7
    virtual bool GetFileDetails(uint32_t index, cIGZString &fileName, uint32_t &length,
                                cIGZString &type, cIGZString &description, bool &hasGuid,
                                uint32_t *guid, cIGZString &version) = 0;                              // slot 8
    virtual bool GetFileInfo(uint32_t index, cTSArchiveFileInfo &outInfo) = 0;                         // slot 9
    virtual bool GetRequiredPackCount(uint32_t &outCount) = 0;                                         // slot 10
    virtual bool GetRequiredPack(uint32_t index, cIGZString &outPack) = 0;                             // slot 11
    virtual bool GetGameVersionCount(uint32_t &outCount) = 0;                                          // slot 12
    virtual bool GetGameVersion(uint32_t index, cIGZString &outVersion) = 0;                           // slot 13
    virtual uint32_t GetCodeVersion() = 0;                                                             // slot 14
    virtual uint32_t GetArchiveVersion() = 0;                                                          // slot 15
    virtual bool SetDestinationDirectory(const cIGZString &fileType, const cIGZString &directory) = 0; // slot 16
    virtual bool ExtractAllFiles() = 0;                                                                // slot 17
    virtual bool ExtractFile(uint32_t index, const cIGZString &destPath) = 0;                          // slot 18
    virtual bool WriteHeaderToFile(const cIGZString &destPath) = 0;                                    // slot 19
    virtual ~cITSArchiveReader() = default;                                                            // slot 20
};

class cTSArchiveReader : public cITSArchiveReader {
public:
    static constexpr uint32_t kSize = 0x14c;
    static constexpr uint32_t kVTable = 0xeb9084;

    cTSArchiveReader();           // 0xcc8920
    ~cTSArchiveReader() override; // 0xcc98a0 (body), 0xcc9d20 (deleting dtor, slot 20)

    cTSArchiveReader(const cTSArchiveReader &) = delete;
    cTSArchiveReader &operator=(const cTSArchiveReader &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override;                                           // slot 0, 0xccb5f0
    uint32_t AddRef() override;                                                                        // slot 1, folded 0x148fb0
    uint32_t Release() override;                                                                       // slot 2, 0xccb9e0
    bool SetFileName(const cIGZString &fileName) override;                                             // slot 3, 0xccbee0
    const cIGZString *GetFileName() override;                                                          // slot 4, folded 0x142840
    bool SetLanguage(const cRZString &language) override;                                              // slot 5, 0xccc270
    const cIGZString *GetType() override;                                                              // slot 6, folded 0x23eec0
    bool GetFileCount(uint32_t &outCount) override;                                                    // slot 7, 0xcca8b0
    bool GetFileDetails(uint32_t index, cIGZString &fileName, uint32_t &length,
                        cIGZString &type, cIGZString &description, bool &hasGuid,
                        uint32_t *guid, cIGZString &version) override;                                 // slot 8, 0xccaa00
    bool GetFileInfo(uint32_t index, cTSArchiveFileInfo &outInfo) override;                            // slot 9, 0xcca8f0
    bool GetRequiredPackCount(uint32_t &outCount) override;                                            // slot 10, 0xccab60
    bool GetRequiredPack(uint32_t index, cIGZString &outPack) override;                                // slot 11, 0xccab90
    bool GetGameVersionCount(uint32_t &outCount) override;                                             // slot 12, 0xccabe0
    bool GetGameVersion(uint32_t index, cIGZString &outVersion) override;                              // slot 13, 0xccac10
    uint32_t GetCodeVersion() override;                                                                // slot 14, 0xccab40
    uint32_t GetArchiveVersion() override;                                                             // slot 15, 0xcca7e0
    bool SetDestinationDirectory(const cIGZString &fileType, const cIGZString &directory) override;    // slot 16, 0xccb6e0
    bool ExtractAllFiles() override;                                                                   // slot 17, 0xcca330
    bool ExtractFile(uint32_t index, const cIGZString &destPath) override;                             // slot 18, 0xcca590
    bool WriteHeaderToFile(const cIGZString &destPath) override;                                       // slot 19, 0xccbe00

    // 0xccb300: lazily opens mFile, validates the magic header, and parses the XML manifest into member containers.
    bool ReadHeader();

    // 0xcca220: writes packaged file `index` to `destPath` (returns true without overwriting if `destPath` exists).
    bool ExtractFileToPath(uint32_t index, const cIGZString &destPath);

    uint32_t mRefCount;                                 // +0x04 starts at 0
    cRZString mFilePath;                                // +0x08 source .Sims2Pack path
    cRZString mArchiveType;                             // +0x28 archive type parsed from XML
    cRZString mLanguage;                                // +0x48 preferred language for LocaleText
    cRZFile mFile;                                      // +0x68 open handle to the archive file
    bool mHeaderRead;                                   // +0x104 true once ReadHeader() succeeded
    uint32_t mHeaderLength;                             // +0x108 total header byte length (magic + 4 + XML)
    cTSArchiveStringMap mDestinationDirs;               // +0x10c file type -> destination directory path
    std::vector<char> mReadBuffer;                      // +0x114 scratch buffer for file/header extraction
    std::vector<cTSArchiveReaderFileEntry> mFiles;      // +0x120 parsed packaged file entries
    std::vector<cRZString> mRequiredPacks;              // +0x12c required expansion/stuff pack names
    std::vector<cRZString> mGameVersions;               // +0x138 parsed game version tokens
    uint32_t mCodeVersion;                              // +0x144 parsed CodeVersion
    uint32_t mArchiveVersion;                           // +0x148 parsed ArchiveVersion
};

static_assert(sizeof(cTSArchiveReader) == cTSArchiveReader::kSize, "cTSArchiveReader size");
static_assert(offsetof(cTSArchiveReader, mRefCount) == 0x04 && offsetof(cTSArchiveReader, mFilePath) == 0x08 &&
                  offsetof(cTSArchiveReader, mArchiveType) == 0x28 && offsetof(cTSArchiveReader, mLanguage) == 0x48 &&
                  offsetof(cTSArchiveReader, mFile) == 0x68 && offsetof(cTSArchiveReader, mHeaderRead) == 0x104 &&
                  offsetof(cTSArchiveReader, mHeaderLength) == 0x108 &&
                  offsetof(cTSArchiveReader, mDestinationDirs) == 0x10c &&
                  offsetof(cTSArchiveReader, mReadBuffer) == 0x114 && offsetof(cTSArchiveReader, mFiles) == 0x120 &&
                  offsetof(cTSArchiveReader, mRequiredPacks) == 0x12c &&
                  offsetof(cTSArchiveReader, mGameVersions) == 0x138 &&
                  offsetof(cTSArchiveReader, mCodeVersion) == 0x144 &&
                  offsetof(cTSArchiveReader, mArchiveVersion) == 0x148,
              "cTSArchiveReader layout");

// Hook entry points (non-virtual adapters for the image's RVAs).
struct cTSArchiveReaderAdapters {
    // Creation & lifecycle
    static cTSArchiveReader *__cdecl Create();
    static cTSArchiveReader *__fastcall Construct(void *memory, void *edx);
    static void __fastcall Destruct(cTSArchiveReader *self, void *edx);
    static cTSArchiveReader *__fastcall DeletingDestruct(cTSArchiveReader *self, void *edx, uint32_t flags);

    // Virtual slots
    static bool __fastcall QueryInterface(cTSArchiveReader *self, void *edx, uint32_t riid, void **ppv);
    static uint32_t __fastcall Release(cTSArchiveReader *self, void *edx);
    static bool __fastcall SetFileName(cTSArchiveReader *self, void *edx, const cIGZString *fileName);
    static bool __fastcall SetLanguage(cTSArchiveReader *self, void *edx, const cRZString *language);
    static bool __fastcall GetFileCount(cTSArchiveReader *self, void *edx, uint32_t *outCount);
    static bool __fastcall GetFileDetails(cTSArchiveReader *self, void *edx, uint32_t index, cIGZString *fileName,
                                          uint32_t *length, cIGZString *type, cIGZString *description, bool *hasGuid,
                                          uint32_t *guid, cIGZString *version);
    static bool __fastcall GetFileInfo(cTSArchiveReader *self, void *edx, uint32_t index, cTSArchiveFileInfo *outInfo);
    static bool __fastcall GetRequiredPackCount(cTSArchiveReader *self, void *edx, uint32_t *outCount);
    static bool __fastcall GetRequiredPack(cTSArchiveReader *self, void *edx, uint32_t index, cIGZString *outPack);
    static bool __fastcall GetGameVersionCount(cTSArchiveReader *self, void *edx, uint32_t *outCount);
    static bool __fastcall GetGameVersion(cTSArchiveReader *self, void *edx, uint32_t index, cIGZString *outVersion);
    static uint32_t __fastcall GetCodeVersion(cTSArchiveReader *self, void *edx);
    static uint32_t __fastcall GetArchiveVersion(cTSArchiveReader *self, void *edx);
    static bool __fastcall SetDestinationDirectory(cTSArchiveReader *self, void *edx, const cIGZString *fileType,
                                                   const cIGZString *directory);
    static bool __fastcall ExtractAllFiles(cTSArchiveReader *self, void *edx);
    static bool __fastcall ExtractFile(cTSArchiveReader *self, void *edx, uint32_t index, const cIGZString *destPath);
    static bool __fastcall WriteHeaderToFile(cTSArchiveReader *self, void *edx, const cIGZString *destPath);

    // Direct non-virtual helpers
    static bool __fastcall ReadHeader(cTSArchiveReader *self, void *edx);
    static bool __fastcall ExtractFileToPath(cTSArchiveReader *self, void *edx, uint32_t index,
                                             const cIGZString *destPath);
    static cRZString *__fastcall GetFileBaseName(const cTSArchiveFileInfo *self, void *edx, void *outMemory);
    static bool __fastcall FileHasGuid(const cTSArchiveFileInfo *self, void *edx);
    static bool __fastcall AttachXmlHandler(cTSArchiveXMLHandler *self, void *edx, cIGZExpatXmlParser *parser);
    static bool __fastcall SetXmlHandlerLanguage(cTSArchiveXMLHandler *self, void *edx, const cRZString *language);
};
