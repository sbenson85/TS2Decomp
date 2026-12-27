#pragma once
#include "gz/cIGZExpatXmlParser.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <deque>

// cGZExpatXmlParser (0x94 bytes, vtable 0xda25a0; framework class 0x6b6b01d1, made by 0x1ab2a4): the framework's XML parser
// object, a wrapper over James Clark's expat 1.2 (MIT License: Copyright (c) 1998, 1999, 2000 Thai Open Source Software Center
// Ltd; our build of the version the game links, the target ts2expat12 in CMakeLists.txt; db/third-party.jsonl). The expat
// parser is made on first use (Parse, GetBuffer) from the handlers held then, and dropped at the end of a document or at
// the first error. Its callbacks (static members below) pass expat's reports on to the handlers. Lane 261206l.
class cGZExpatXmlParser : public cIGZExpatXmlParser {
public:
    static constexpr uint32_t kClassId = 0x6b6b01d1;

    cGZExpatXmlParser() = default; // 0x1ab454
    ~cGZExpatXmlParser() override; // 0x1ab54b; the deleting destructor 0x1ab640

    bool QueryInterface(uint32_t iid, void **out) override; // slot 0, 0x1abcf1
    uint32_t AddRef() override;                             // slot 1 (the folded 0x148fb0, not hooked)
    uint32_t Release() override;                            // slot 2, 0x1abd29

    bool Parse(const char *data, uint32_t length, bool isFinal) override; // slot 3, 0x1abadd
    void *GetBuffer(uint32_t length) override;                            // slot 4, 0x1ab860
    bool ParseBuffer(uint32_t length, bool isFinal) override;             // slot 5, 0x1abb52
    bool SetEncoding(const cIGZString &encoding) override;                // slot 6, 0x1abe43
    bool SetIgnoreNamespaces(bool ignore) override;                       // slot 7, 0x1abe93
    bool SetContentHandler(cIGZExpatContentHandler *handler) override;    // slot 8, 0x1abdef
    bool SetExternalEntityReferenceHandler(cIGZExpatExternalEntityReferenceHandler *handler) override; // slot 9, 0x1abe77
    bool SetDtdHandler(cIGZExpatDtdHandler *handler) override;            // slot 10, 0x1abe27
    bool SetCommentHandler(cIGZExpatCommentHandler *handler) override;    // slot 11, 0x1abdd3
    bool SetDefaultHandler(cIGZExpatDefaultHandler *handler) override;    // slot 12, 0x1abe0b
    bool SetProcessingInstructionHandler(cIGZExpatProcessingInstructionHandler *handler) override; // slot 13, 0x1abeaa
    void PushHandlers(const char *elementName) override;                  // slot 14, 0x1abc1a
    void PopHandlers() override;                                          // slot 15, 0x1abba5
    uint32_t GetErrorCode() override;                                     // slot 16, 0x1ab7e0
    bool GetErrorString(cIGZString &out, uint32_t errorCode) override;    // slot 17, 0x1ab883
    int32_t GetCurrentLineNumber() override;                              // slot 18, 0x1ab7c4
    int32_t GetCurrentColumnNumber() override;                            // slot 19, 0x1ab7a8
    int32_t GetCurrentByteIndex() override;                               // slot 20, 0x1ab78c
    int32_t GetCurrentByteCount() override;                               // slot 21, 0x1ab770
    bool SetBase(const cIGZString &base) override;                        // slot 22, 0x1abd98
    bool GetBase(cIGZString &out) override;                               // slot 23, 0x1ab807

    using XML_Parser = void *; // expat 1.2's opaque parser handle

    // The handlers PushHandlers saves and PopHandlers restores (0x18 bytes; copied by 0x1ab4c8, destroyed by 0x1ab5c2).
    struct HandlerSet {
        cRZAutoRefCount<cIGZExpatContentHandler> content;
        cRZAutoRefCount<cIGZExpatExternalEntityReferenceHandler> externalEntityReference;
        cRZAutoRefCount<cIGZExpatDtdHandler> dtd;
        cRZAutoRefCount<cIGZExpatDefaultHandler> defaultHandler;
        cRZAutoRefCount<cIGZExpatCommentHandler> comment;
        cRZAutoRefCount<cIGZExpatProcessingInstructionHandler> processingInstruction;
    };

    // An expat error code as GetErrorCode reports it: one of the known codes, anything else kErrorNone (0x1ab8a9).
    static Error TranslateError(uint32_t expatError);

private:
    friend struct cGZExpatXmlParserLayout;

    bool EnsureParser();       // 0x1ab665: makes the expat parser if there is none (needs a content handler)
    bool CacheErrorPosition(); // 0x1abd40: keeps expat's error and position for after the parser is freed

    // The expat callbacks (__cdecl; userData is this object, ExternalEntityRef gets the parser itself).
    static void OnStartElement(void *userData, const char *name, const char **attributes); // 0x1aba77
    static void OnEndElement(void *userData, const char *name);                            // 0x1ab9d9
    static void OnCharacterData(void *userData, const char *text, int length);             // 0x1ab979
    static void OnComment(void *userData, const char *data);                               // 0x1ab993
    static void OnStartCdataSection(void *userData);                                       // 0x1aba62
    static void OnEndCdataSection(void *userData);                                         // 0x1ab9c4
    static void OnDefault(void *userData, const char *text, int length);                   // 0x1ab9aa
    static void OnNotationDecl(void *userData, const char *name, const char *base, const char *systemId,
                               const char *publicId); // 0x1aba28
    static void OnUnparsedEntityDecl(void *userData, const char *entityName, const char *base, const char *systemId,
                                     const char *publicId, const char *notationName); // 0x1ababa
    static void OnInternalParsedEntityDecl(void *userData, const char *name, const char *text, int length); // 0x1aba0e
    static int OnExternalEntityRef(XML_Parser parser, const char *context, const char *base, const char *systemId,
                                   const char *publicId); // 0x1ab9f0
    static void OnProcessingInstruction(void *userData, const char *target, const char *data); // 0x1aba48

    uint32_t mRefCount = 0;
    std::deque<HandlerSet> mHandlerStack; // PushHandlers / PopHandlers
    cRZAutoRefCount<cIGZExpatContentHandler> mContentHandler;
    cRZAutoRefCount<cIGZExpatExternalEntityReferenceHandler> mExternalEntityReferenceHandler;
    cRZAutoRefCount<cIGZExpatDtdHandler> mDtdHandler;
    cRZAutoRefCount<cIGZExpatDefaultHandler> mDefaultHandler;
    cRZAutoRefCount<cIGZExpatCommentHandler> mCommentHandler;
    cRZAutoRefCount<cIGZExpatProcessingInstructionHandler> mProcessingInstructionHandler;
    XML_Parser mParser = nullptr;
    uint32_t mUnused38 = 0; // unused: zeroed by the constructor (0x1ab454), read by nothing in 0x1ab345..0x1abec6
    cRZString mBase;              // SetBase / GetBase
    cRZString mEncoding{"UTF-8"}; // the encoding a new expat parser is made with (SetEncoding)
    bool mIgnoreNamespaces = false;
    // expat's last error and its position, kept by CacheErrorPosition and the getters
    uint32_t mErrorCode = kErrorNone;
    int32_t mLineNumber = 0;
    int32_t mColumnNumber = 0;
    int32_t mByteIndex = 0;
    int32_t mByteCount = 0;
};

// The factory the framework registers for class 0x6b6b01d1 (0x1ab2a4, hooked: src/hook/tables/cGZExpatXmlParser.cpp). Every
// other function of the class is reached only through it (the constructor) or through the object's vtable.
struct cGZExpatXmlParserAdapters {
    static cIGZExpatXmlParser *Create();
};
