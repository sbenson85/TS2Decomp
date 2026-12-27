#pragma once
#include "gz/cIGZExpatXmlParser.h"
#include "rz/GameAllocator.h" // GZServiceAllocator
#include "rz/cRZString.h"
#include "ts/cTSArchiveWriter.h"     // cTSArchiveStringMap
#include "ts/cTSArchiveXMLHandler.h" // cTSArchiveCStrLess

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

// cManifestXMLHandler (0x70 bytes): the expat handler that reads the content log uContent.xml for
// cTSStartupController::ReadContentLog. Each uContentDef element gives one installed package: its name (uContentId) and its
// version (uContentVer). The same six interfaces, interface ids and element stack as cTSArchiveXMLHandler. RVAs are
// 1.18.0.187; lane 261222ze.
class cManifestXMLHandler : public cIGZExpatContentHandler,
                            public cIGZExpatCommentHandler,
                            public cIGZExpatDefaultHandler,
                            public cIGZExpatDtdHandler,
                            public cIGZExpatExternalEntityReferenceHandler,
                            public cIGZExpatProcessingInstructionHandler {
public:
    static constexpr uint32_t kVTableContent = 0xe99e64; // the game's, 13 slots
    static constexpr uint32_t kVTableComment = 0xe99e9c;
    static constexpr uint32_t kVTableDefault = 0xe99eb0;
    static constexpr uint32_t kVTableDtd = 0xe99ec4;
    static constexpr uint32_t kVTableExternalEntity = 0xe99ed8;
    static constexpr uint32_t kVTableProcessingInstruction = 0xe99eec;

    enum TagId : uint32_t {
        kTagOther = 0,
        kTagContentDef = 1, // uContentDef
    };

    // An open element (0x2c bytes).
    struct XmlElement {
        XmlElement(TagId tagId, const char **attributes); // 0xc3cea5; `attributes`: name, value, ..., null

        TagId mTagId;                    // +0x00
        cRZString mText;                 // +0x04 its character data
        cTSArchiveStringMap mAttributes; // +0x24 value by name
    };

    using StringVector = std::vector<cRZString, GZServiceAllocator<cRZString>>;

    explicit cManifestXMLHandler(std::vector<uint32_t> *controllerVector); // 0xc3cf92
    virtual ~cManifestXMLHandler(); // 0xc3d176; slot 12, the deleting destructor, 0xc3d2b6
    cManifestXMLHandler(const cManifestXMLHandler &) = delete;
    cManifestXMLHandler &operator=(const cManifestXMLHandler &) = delete;

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0xc3e1e9
    uint32_t AddRef() override;                              // slot 1, folded 0x165e30
    uint32_t Release() override;                             // slot 2, folded 0xc3e330

    // cIGZExpatContentHandler
    bool StartElement(const char *name, const char **attributes, uint32_t attributeCount,
                      uint32_t specifiedAttributeCount) override;               // slot 3, 0xc3de50
    bool EndElement(const char *name) override;                                 // slot 4, 0xc3dda0
    bool CharacterData(const char *text, uint32_t length) override;             // slot 5, 0xc3dd0e
    bool StartCdataSection() override;                                          // slots 6-11: folded, true
    bool EndCdataSection() override;
    bool UnidentifiedSlot8(uint32_t a, uint32_t b) override;
    bool UnidentifiedSlot9(uint32_t a) override;
    bool InternalParsedEntityDecl(const char *name, const char *text) override;
    bool NotationDecl(const char *name, const char *base, const char *systemId, const char *publicId) override;

    // The other interfaces' slot 3: folded, true.
    bool Comment(const char *data) override;
    bool Default(const char *text, uint32_t length) override;
    bool UnparsedEntityDecl(const char *entityName, const char *base, const char *systemId, const char *publicId,
                            const char *notationName) override;
    bool UnidentifiedExternalEntityReference(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e) override;
    bool ProcessingInstruction(const char *target, const char *data) override;

    // 0xc3e295 (ret 4): registers the handler for everything `parser` reports, stopping at the first refusal; false for a null
    // parser.
    bool AttachTo(cIGZExpatXmlParser *parser);

    TagId LookupTag(const char *name) const; // 0xc3dced

    uint32_t mRefCount = 0;                                    // +0x18
    std::map<const char *, TagId, cTSArchiveCStrLess> mTagMap; // +0x1c
    std::vector<XmlElement> mElementStack;                     // +0x24
    // UNKNOWN: the constructor (through 0xc3e36f) clears it; no slot of the class reads it.
    uint32_t mUnidentified30 = 0;                              // +0x30
    // UNKNOWN: 0xc3cf92 builds it empty and 0xc3d176 destroys it; no slot of the class uses it (the archive handler has its
    // language there).
    cRZString mUnidentified34;                                 // +0x34
    // UNKNOWN: cTSStartupController::mUnidentifiedfc, kept by the constructor and never used.
    std::vector<uint32_t> *mUnidentified54;                    // +0x54
    StringVector mContentIds;                                  // +0x58 the packages' names
    StringVector mContentVersions;                             // +0x64 their versions, in the same order
};
static_assert(sizeof(cManifestXMLHandler::XmlElement) == 0x2c);
static_assert(offsetof(cManifestXMLHandler::XmlElement, mText) == 0x04);
static_assert(offsetof(cManifestXMLHandler::XmlElement, mAttributes) == 0x24);
static_assert(sizeof(cManifestXMLHandler) == 0x70);
static_assert(offsetof(cManifestXMLHandler, mRefCount) == 0x18);
static_assert(offsetof(cManifestXMLHandler, mTagMap) == 0x1c);
static_assert(offsetof(cManifestXMLHandler, mElementStack) == 0x24);
static_assert(offsetof(cManifestXMLHandler, mUnidentified30) == 0x30);
static_assert(offsetof(cManifestXMLHandler, mUnidentified34) == 0x34);
static_assert(offsetof(cManifestXMLHandler, mUnidentified54) == 0x54);
static_assert(offsetof(cManifestXMLHandler, mContentIds) == 0x58);
static_assert(offsetof(cManifestXMLHandler, mContentVersions) == 0x64);
