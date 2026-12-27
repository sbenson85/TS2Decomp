#pragma once
// Expat XML handler for Sims2Pack archive headers (standalone shape).
//
// cTSArchiveXMLHandler (0x120 bytes) implements all six cIGZExpat*Handler interfaces in RTTI face order:
//   +0x00 cIGZExpatContentHandler                   (vtable 0xeb90dc, 13 slots: 0-11 + deleting dtor 12)
//   +0x04 cIGZExpatCommentHandler                   (vtable 0xeb9114, 4 slots)
//   +0x08 cIGZExpatDefaultHandler                   (vtable 0xeb9128, 4 slots)
//   +0x0c cIGZExpatDtdHandler                       (vtable 0xeb913c, 4 slots)
//   +0x10 cIGZExpatExternalEntityReferenceHandler   (vtable 0xeb9150, 4 slots)
//   +0x14 cIGZExpatProcessingInstructionHandler     (vtable 0xeb9164, 4 slots)
//
// Constructed by cTSArchiveReader's header parser (0xccb300 -> 0xcc8bd0) with pointers to the reader's output
// containers (files, required packs, game versions, archive type, code version, archive version).
#include "gz/cIGZExpatXmlParser.h"
#include "rz/cRZString.h"
#include "ts/cTSArchiveWriter.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <vector>

// Reader file entry: cTSArchiveFileInfo plus payload byte offset inside the archive (0xb8 bytes).
struct cTSArchiveReaderFileEntry : public cTSArchiveFileInfo {
    static constexpr uint32_t kSize = 0xb8;

    cTSArchiveReaderFileEntry() : mOffset(0) {}
    cTSArchiveReaderFileEntry(const cTSArchiveFileInfo &info, uint32_t offset)
        : cTSArchiveFileInfo(info), mOffset(offset)
    {
    }
    cTSArchiveReaderFileEntry(const cTSArchiveReaderFileEntry &) = default;
    cTSArchiveReaderFileEntry &operator=(const cTSArchiveReaderFileEntry &) = default;
    ~cTSArchiveReaderFileEntry() = default;

    uint32_t mOffset; // +0xb4 byte offset of file payload after archive header
};

static_assert(sizeof(cTSArchiveReaderFileEntry) == cTSArchiveReaderFileEntry::kSize, "cTSArchiveReaderFileEntry size");
static_assert(offsetof(cTSArchiveReaderFileEntry, mOffset) == 0xb4, "cTSArchiveReaderFileEntry layout");

// Lexicographic C-string comparator for mTagMap.
struct cTSArchiveCStrLess {
    bool operator()(const char *a, const char *b) const { return std::strcmp(a, b) < 0; }
};

class cTSArchiveXMLHandler : public cIGZExpatContentHandler,
                             public cIGZExpatCommentHandler,
                             public cIGZExpatDefaultHandler,
                             public cIGZExpatDtdHandler,
                             public cIGZExpatExternalEntityReferenceHandler,
                             public cIGZExpatProcessingInstructionHandler {
public:
    static constexpr uint32_t kSize = 0x120;
    static constexpr uint32_t kVTableContent = 0xeb90dc;
    static constexpr uint32_t kVTableComment = 0xeb9114;
    static constexpr uint32_t kVTableDefault = 0xeb9128;
    static constexpr uint32_t kVTableDtd = 0xeb913c;
    static constexpr uint32_t kVTableExtEntity = 0xeb9150;
    static constexpr uint32_t kVTablePI = 0xeb9164;

    static constexpr uint32_t kIidContentHandler = 0x4b6b9c9b;
    static constexpr uint32_t kIidCommentHandler = 0x6b6b9ca9;
    static constexpr uint32_t kIidDefaultHandler = 0x6b6b9ca6;
    static constexpr uint32_t kIidDtdHandler = 0x4b6b9ca3;
    static constexpr uint32_t kIidExternalEntityReferenceHandler = 0x4b6b9c9f;
    static constexpr uint32_t kIidProcessingInstructionHandler = 0x6b6b9cad;

    enum TagId : uint32_t {
        kTagSims2Package = 0,
        kTagRequiredPacks = 1,
        kTagContentPack = 2,
        kTagArchiveVersion = 3,
        kTagGameVersion = 4,
        kTagCodeVersion = 5,
        kTagPackagedFile = 6,
        kTagName = 7,
        kTagLength = 8,
        kTagType = 9,
        kTagCrc = 10,
        kTagGuid = 11,
        kTagOffset = 12,
        kTagAssetId = 13,
        kTagDisplayName = 14,
        kTagDescription = 15,
        kTagUnknown = 16,
        kTagLocaleText = 17,
        kTagLanguage = 18,
        kTagVersion = 19,
        kTagIdentifiers = 20,
    };

    // Active element frame pushed in StartElement and popped in EndElement (0x2c bytes).
    struct XmlElement {
        static constexpr uint32_t kSize = 0x2c;

        XmlElement(TagId tagId, const char **attributes); // 0xcc8120
        XmlElement(const XmlElement &) = default;
        XmlElement(XmlElement &&) = default;
        XmlElement &operator=(const XmlElement &) = default;
        XmlElement &operator=(XmlElement &&) = default;
        ~XmlElement() = default;

        TagId mTagId;                     // +0x00
        cRZString mText;                  // +0x04 accumulated character data
        cTSArchiveStringMap mAttributes;  // +0x24 attribute name -> value
    };

    cTSArchiveXMLHandler(std::vector<cTSArchiveReaderFileEntry> *outFiles,
                         std::vector<cRZString> *outRequiredPacks,
                         std::vector<cRZString> *outGameVersions,
                         cRZString *outArchiveType,
                         uint32_t *outCodeVersion,
                         uint32_t *outArchiveVersion); // 0xcc8bd0
    virtual ~cTSArchiveXMLHandler();                   // 0xcc9b90 (body), 0xcc9d80 (deleting dtor, slot 12)

    cTSArchiveXMLHandler(const cTSArchiveXMLHandler &) = delete;
    cTSArchiveXMLHandler &operator=(const cTSArchiveXMLHandler &) = delete;

    // cIGZUnknown (shared across all 6 faces; compiler emits MI adjustor thunks)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0xccb650
    uint32_t AddRef() override;                              // folded 0x165e30
    uint32_t Release() override;                             // folded 0xc3e330

    // cIGZExpatContentHandler (face +0)
    bool StartElement(const char *name, const char **attributes, uint32_t attributeCount,
                      uint32_t specifiedAttributeCount) override;                      // slot 3, 0xccb230
    bool EndElement(const char *name) override;                                        // slot 4, 0xccada0
    bool CharacterData(const char *text, uint32_t length) override;                    // slot 5, 0xccace0
    bool StartCdataSection() override;                                                 // slot 6, folded 0x144910
    bool EndCdataSection() override;                                                   // slot 7, folded 0x144910
    bool UnidentifiedSlot8(uint32_t a, uint32_t b) override;                           // slot 8, folded 0x1477b0
    bool UnidentifiedSlot9(uint32_t a) override;                                       // slot 9, folded 0x148260
    bool InternalParsedEntityDecl(const char *name, const char *text) override;        // slot 10, folded 0x1477b0
    bool NotationDecl(const char *name, const char *base, const char *systemId,
                      const char *publicId) override;                                  // slot 11, folded 0x1ac160

    // Secondary handler faces (+4, +8, +12, +16, +20): all return true
    bool Comment(const char *data) override;                                           // +4 slot 3, folded 0x148260
    bool Default(const char *text, uint32_t length) override;                          // +8 slot 3, folded 0x1477b0
    bool UnparsedEntityDecl(const char *entityName, const char *base, const char *systemId,
                            const char *publicId, const char *notationName) override;  // +12 slot 3, folded 0x1ac110
    bool UnidentifiedExternalEntityReference(uint32_t a, uint32_t b, uint32_t c, uint32_t d,
                                             uint32_t e) override;                     // +16 slot 3, folded 0x1ac110
    bool ProcessingInstruction(const char *target, const char *data) override;         // +20 slot 3, folded 0x1477b0

    // Direct non-virtual helpers
    void ResetCurrentFile();                   // 0xccba00
    TagId LookupTag(const char *name) const;   // 0xccac60
    TagId GetAncestorTag(uint32_t depth) const; // 0xccab00

    uint32_t mRefCount;                                        // +0x18 starts at 0
    std::map<const char *, TagId, cTSArchiveCStrLess> mTagMap; // +0x1c tag name -> TagId
    std::vector<XmlElement> mElementStack;                     // +0x24 open XML elements
    cTSArchiveFileInfo mCurrentFile;                           // +0x30 file currently being parsed
    uint32_t mCurrentFileOffset;                               // +0xe4 offset of current file
    cRZString mLanguage;                                       // +0xe8 target language for LocaleText override
    std::vector<cTSArchiveReaderFileEntry> *mOutFiles;         // +0x108
    std::vector<cRZString> *mOutRequiredPacks;                 // +0x10c
    std::vector<cRZString> *mOutGameVersions;                  // +0x110
    cRZString *mOutArchiveType;                                // +0x114
    uint32_t *mOutCodeVersion;                                 // +0x118
    uint32_t *mOutArchiveVersion;                              // +0x11c
};

static_assert(sizeof(cTSArchiveXMLHandler::XmlElement) == cTSArchiveXMLHandler::XmlElement::kSize, "XmlElement size");
static_assert(offsetof(cTSArchiveXMLHandler::XmlElement, mTagId) == 0x00 &&
                  offsetof(cTSArchiveXMLHandler::XmlElement, mText) == 0x04 &&
                  offsetof(cTSArchiveXMLHandler::XmlElement, mAttributes) == 0x24,
              "XmlElement layout");
static_assert(sizeof(cTSArchiveXMLHandler) == cTSArchiveXMLHandler::kSize, "cTSArchiveXMLHandler size");
static_assert(offsetof(cTSArchiveXMLHandler, mRefCount) == 0x18 && offsetof(cTSArchiveXMLHandler, mTagMap) == 0x1c &&
                  offsetof(cTSArchiveXMLHandler, mElementStack) == 0x24 &&
                  offsetof(cTSArchiveXMLHandler, mCurrentFile) == 0x30 &&
                  offsetof(cTSArchiveXMLHandler, mCurrentFileOffset) == 0xe4 &&
                  offsetof(cTSArchiveXMLHandler, mLanguage) == 0xe8 &&
                  offsetof(cTSArchiveXMLHandler, mOutFiles) == 0x108 &&
                  offsetof(cTSArchiveXMLHandler, mOutRequiredPacks) == 0x10c &&
                  offsetof(cTSArchiveXMLHandler, mOutGameVersions) == 0x110 &&
                  offsetof(cTSArchiveXMLHandler, mOutArchiveType) == 0x114 &&
                  offsetof(cTSArchiveXMLHandler, mOutCodeVersion) == 0x118 &&
                  offsetof(cTSArchiveXMLHandler, mOutArchiveVersion) == 0x11c,
              "cTSArchiveXMLHandler layout");

// Hook entry points (non-virtual adapters for the image's RVAs).
struct cTSArchiveXMLHandlerAdapters {
    static cTSArchiveXMLHandler::XmlElement *__fastcall ConstructElement(void *memory, void *edx, uint32_t tagId,
                                                                         const char **attributes);
    static cTSArchiveXMLHandler *__fastcall Construct(void *memory, void *edx,
                                                      std::vector<cTSArchiveReaderFileEntry> *outFiles,
                                                      std::vector<cRZString> *outRequiredPacks,
                                                      std::vector<cRZString> *outGameVersions,
                                                      cRZString *outArchiveType, uint32_t *outCodeVersion,
                                                      uint32_t *outArchiveVersion);
    static void __fastcall Destruct(cTSArchiveXMLHandler *self, void *edx);
    static cTSArchiveXMLHandler *__fastcall DeletingDestruct(cTSArchiveXMLHandler *self, void *edx, uint32_t flags);

    static bool __fastcall QueryInterface(cTSArchiveXMLHandler *self, void *edx, uint32_t riid, void **ppv);
    static bool __fastcall StartElement(cTSArchiveXMLHandler *self, void *edx, const char *name,
                                        const char **attributes, uint32_t attributeCount,
                                        uint32_t specifiedAttributeCount);
    static bool __fastcall EndElement(cTSArchiveXMLHandler *self, void *edx, const char *name);
    static bool __fastcall CharacterData(cTSArchiveXMLHandler *self, void *edx, const char *text, uint32_t length);

    static void __fastcall ResetCurrentFile(cTSArchiveXMLHandler *self, void *edx);
    static uint32_t __fastcall LookupTag(const cTSArchiveXMLHandler *self, void *edx, const char *name);
    static uint32_t __fastcall GetAncestorTag(const cTSArchiveXMLHandler *self, void *edx, uint32_t depth);
};
