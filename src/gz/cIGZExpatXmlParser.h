#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZString;

// The framework's expat parser object (cGZExpatXmlParser, src/gz/cGZExpatXmlParser.h) and the handler interfaces it calls
// back. A client gets a parser from the framework (class 0x6b6b01d1, interface 0x6b6b01cd), gives it a content handler
// and feeds it text; the parser turns expat's C callbacks into calls on the handlers it holds. Lane 261206l.

// cIGZExpatContentHandler (interface id 0x4b6b9c9b): elements, text and the DTD declarations expat reports with them. The
// interface's own vtable (0xda23ec) has default bodies for slots 6-11, each `return false` and shared by every handler
// (0x147480 for slots 6/7, 0x1474b0 for 8/10, 0x18a7a0 for 9, 0x147110 for 11).
class cIGZExpatContentHandler : public cIGZUnknown {
public:
    // slot 3 (ret 0x10): an element's name and expat's attribute list (name, value pairs, null-terminated); the number of
    // non-null entries in that list, and how many of them were given in the document rather than defaulted from the DTD
    // (XML_GetSpecifiedAttributeCount)
    virtual bool StartElement(const char *name, const char **attributes, uint32_t attributeCount,
                              uint32_t specifiedAttributeCount) = 0;
    virtual bool EndElement(const char *name) = 0;                     // slot 4 (ret 4)
    virtual bool CharacterData(const char *text, uint32_t length) = 0; // slot 5 (ret 8): not null-terminated
    virtual bool StartCdataSection() { return false; }                 // slot 6
    virtual bool EndCdataSection() { return false; }                   // slot 7
    // The parser never calls slots 8 and 9 (no expat callback of 0x1ab345..0x1abec6 reaches them) and every implementer
    // keeps the shared defaults (0x1474b0, ret 8; 0x18a7a0, ret 4).
    virtual bool UnidentifiedSlot8(uint32_t, uint32_t) { return false; }
    virtual bool UnidentifiedSlot9(uint32_t) { return false; }
    // slot 10 (ret 8): an internal parsed entity's name and replacement text. The text is not null-terminated: expat 1.2
    // passes its length too, which the parser drops (0x1aba0e), so a handler cannot know where it ends.
    virtual bool InternalParsedEntityDecl(const char *name, const char *text) { return false; }
    // slot 11 (ret 0x10): a notation declaration
    virtual bool NotationDecl(const char *name, const char *base, const char *systemId, const char *publicId)
    {
        return false;
    }
};

// The other handlers have one slot each (their interface vtables: 0xda245c comment, 0xda2448 default, 0xda2434 DTD,
// 0xda2420 external entity reference, 0xda2470 processing instruction).
class cIGZExpatCommentHandler : public cIGZUnknown {
public:
    virtual bool Comment(const char *data) = 0; // slot 3 (ret 4)
};

class cIGZExpatDefaultHandler : public cIGZUnknown {
public:
    virtual bool Default(const char *text, uint32_t length) = 0; // slot 3 (ret 8): not null-terminated
};

class cIGZExpatDtdHandler : public cIGZUnknown {
public:
    // slot 3 (ret 0x14): an unparsed entity declaration
    virtual bool UnparsedEntityDecl(const char *entityName, const char *base, const char *systemId, const char *publicId,
                                    const char *notationName) = 0;
};

class cIGZExpatExternalEntityReferenceHandler : public cIGZUnknown {
public:
    // Slot 3 (ret 0x14, five words) is never called: the parser's external-entity callback (0x1ab9f0) makes a
    // sub-parser instead. The only implementer, cGZExpatTester, answers true (0x1ac110).
    virtual bool UnidentifiedExternalEntityReference(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) = 0;
};

class cIGZExpatProcessingInstructionHandler : public cIGZUnknown {
public:
    virtual bool ProcessingInstruction(const char *target, const char *data) = 0; // slot 3 (ret 8)
};

// cIGZExpatXmlParser (interface id 0x6b6b01cd). Slot order as the parser's vtable (0xda25a0).
class cIGZExpatXmlParser : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x6b6b01cd;

    // The error codes GetErrorCode returns: expat 1.2's XML_Error values.
    enum Error : uint32_t {
        kErrorNone = 0,
        kErrorNoMemory,
        kErrorSyntax,
        kErrorNoElements,
        kErrorInvalidToken,
        kErrorUnclosedToken,
        kErrorPartialChar,
        kErrorTagMismatch,
        kErrorDuplicateAttribute,
        kErrorJunkAfterDocElement,
        kErrorParamEntityRef,
        kErrorUndefinedEntity,
        kErrorRecursiveEntityRef,
        kErrorAsyncEntity,
        kErrorBadCharRef,
        kErrorBinaryEntityRef,
        kErrorAttributeExternalEntityRef,
        kErrorMisplacedXmlPi,
        kErrorUnknownEncoding,
        kErrorIncorrectEncoding,
        kErrorUnclosedCdataSection,
        kErrorExternalEntityHandling,
        kErrorNotStandalone,
    };

    virtual bool Parse(const char *data, uint32_t length, bool isFinal) = 0;  // slot 3 (ret 0xc)
    virtual void *GetBuffer(uint32_t length) = 0;                             // slot 4 (ret 4)
    virtual bool ParseBuffer(uint32_t length, bool isFinal) = 0;              // slot 5 (ret 8)
    virtual bool SetEncoding(const cIGZString &encoding) = 0;                 // slot 6
    virtual bool SetIgnoreNamespaces(bool ignore) = 0;                        // slot 7
    virtual bool SetContentHandler(cIGZExpatContentHandler *handler) = 0;     // slot 8
    virtual bool SetExternalEntityReferenceHandler(cIGZExpatExternalEntityReferenceHandler *handler) = 0; // slot 9
    virtual bool SetDtdHandler(cIGZExpatDtdHandler *handler) = 0;             // slot 10
    virtual bool SetCommentHandler(cIGZExpatCommentHandler *handler) = 0;     // slot 11
    virtual bool SetDefaultHandler(cIGZExpatDefaultHandler *handler) = 0;     // slot 12
    virtual bool SetProcessingInstructionHandler(cIGZExpatProcessingInstructionHandler *handler) = 0; // slot 13
    // slot 14 (ret 4): saves the handlers; the want tree loader (cTSWantTreeLoader::StartElement) passes the element it is
    // handing over, which the parser does not read
    virtual void PushHandlers(const char *elementName) = 0;
    virtual void PopHandlers() = 0;                                           // slot 15
    virtual uint32_t GetErrorCode() = 0;                                      // slot 16: an Error
    virtual bool GetErrorString(cIGZString &out, uint32_t errorCode) = 0;     // slot 17
    virtual int32_t GetCurrentLineNumber() = 0;                               // slot 18
    virtual int32_t GetCurrentColumnNumber() = 0;                             // slot 19
    virtual int32_t GetCurrentByteIndex() = 0;                                // slot 20
    virtual int32_t GetCurrentByteCount() = 0;                                // slot 21
    virtual bool SetBase(const cIGZString &base) = 0;                         // slot 22
    virtual bool GetBase(cIGZString &out) = 0;                                // slot 23
    // slot 24: the deleting destructor (noexcept(false): the parser holds cRZAutoRefCount members)
    virtual ~cIGZExpatXmlParser() noexcept(false) = default;
};
