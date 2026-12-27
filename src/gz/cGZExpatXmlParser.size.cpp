// cGZExpatXmlParser (lane 261206l). See the header.
#include "gz/cGZExpatXmlParser.h"

#include <xmlparse.h>

namespace {

constexpr uint32_t kIidUnknown = 1; // cIGZUnknown
constexpr char kNamespaceSeparator = '@';
constexpr char kExternalEntityEncoding[] = "UTF-8";

} // namespace

// The layout (the handler set as the deque's element is checked by the HandlerSet copy and destructor bodies, 0x1ab4c8 and
// 0x1ab5c2).
struct cGZExpatXmlParserLayout {
    static_assert(sizeof(cGZExpatXmlParser) == 0x94);
    static_assert(sizeof(cGZExpatXmlParser::HandlerSet) == 0x18);
    static_assert(sizeof(std::deque<cGZExpatXmlParser::HandlerSet>) == 0x14, "the original's deque: proxy, map, size, "
                                                                            "offset, count");
    static_assert(offsetof(cGZExpatXmlParser, mRefCount) == 0x04);
    static_assert(offsetof(cGZExpatXmlParser, mHandlerStack) == 0x08);
    static_assert(offsetof(cGZExpatXmlParser, mContentHandler) == 0x1c);
    static_assert(offsetof(cGZExpatXmlParser, mExternalEntityReferenceHandler) == 0x20);
    static_assert(offsetof(cGZExpatXmlParser, mDtdHandler) == 0x24);
    static_assert(offsetof(cGZExpatXmlParser, mDefaultHandler) == 0x28);
    static_assert(offsetof(cGZExpatXmlParser, mCommentHandler) == 0x2c);
    static_assert(offsetof(cGZExpatXmlParser, mProcessingInstructionHandler) == 0x30);
    static_assert(offsetof(cGZExpatXmlParser, mParser) == 0x34);
    static_assert(offsetof(cGZExpatXmlParser, mUnused38) == 0x38);
    static_assert(offsetof(cGZExpatXmlParser, mBase) == 0x3c);
    static_assert(offsetof(cGZExpatXmlParser, mEncoding) == 0x5c);
    static_assert(offsetof(cGZExpatXmlParser, mIgnoreNamespaces) == 0x7c);
    static_assert(offsetof(cGZExpatXmlParser, mErrorCode) == 0x80);
    static_assert(offsetof(cGZExpatXmlParser, mLineNumber) == 0x84);
    static_assert(offsetof(cGZExpatXmlParser, mColumnNumber) == 0x88);
    static_assert(offsetof(cGZExpatXmlParser, mByteIndex) == 0x8c);
    static_assert(offsetof(cGZExpatXmlParser, mByteCount) == 0x90);
};

// ORIGINAL-BUG: 0x1ab54b does not free an expat parser still held (a document fed without its final chunk, or a parser made
// by GetBuffer and never parsed): it leaks.
cGZExpatXmlParser::~cGZExpatXmlParser() = default;

bool cGZExpatXmlParser::QueryInterface(uint32_t iid, void **out)
{
    if (iid != kIid && iid != kIidUnknown) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cGZExpatXmlParser::AddRef() { return ++mRefCount; }

uint32_t cGZExpatXmlParser::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

bool cGZExpatXmlParser::EnsureParser()
{
    if (mParser) return true;
    if (!mContentHandler) return false;
    mParser = mIgnoreNamespaces ? XML_ParserCreate(mEncoding.ToChar())
                                : XML_ParserCreateNS(mEncoding.ToChar(), kNamespaceSeparator);
    if (mParser) {
        XML_SetUserData(mParser, this);
        XML_SetElementHandler(mParser, &OnStartElement, &OnEndElement);
        XML_SetCharacterDataHandler(mParser, &OnCharacterData);
        XML_SetCommentHandler(mParser, &OnComment);
        XML_SetCdataSectionHandler(mParser, &OnStartCdataSection, &OnEndCdataSection);
        XML_SetDefaultHandlerExpand(mParser, &OnDefault);
        XML_SetNotationDeclHandler(mParser, &OnNotationDecl);
        XML_SetUnparsedEntityDeclHandler(mParser, &OnUnparsedEntityDecl);
        // ORIGINAL-BUG: 0x1ab665 reports failure here but keeps the half-set-up parser, which the next call then uses.
        if (mDtdHandler && !XML_SetParamEntityParsing(mParser, XML_PARAM_ENTITY_PARSING_ALWAYS)) return false;
        XML_SetInternalParsedEntityDeclHandler(mParser, &OnInternalParsedEntityDecl);
        XML_SetExternalEntityRefHandler(mParser, &OnExternalEntityRef);
        XML_SetProcessingInstructionHandler(mParser, &OnProcessingInstruction);
    }
    return mParser != nullptr;
}

bool cGZExpatXmlParser::CacheErrorPosition()
{
    mErrorCode = XML_GetErrorCode(mParser);
    mLineNumber = XML_GetCurrentLineNumber(mParser);
    mColumnNumber = XML_GetCurrentColumnNumber(mParser);
    mByteIndex = XML_GetCurrentByteIndex(mParser);
    mByteCount = XML_GetCurrentByteCount(mParser);
    return mErrorCode != kErrorNone;
}

bool cGZExpatXmlParser::Parse(const char *data, uint32_t length, bool isFinal)
{
    if (!data || !length) return false;
    if (!mParser && !EnsureParser()) return false;
    XML_Parse(mParser, data, static_cast<int>(length), isFinal);
    const uint32_t error = XML_GetErrorCode(mParser);
    if (error != kErrorNone) CacheErrorPosition();
    // ORIGINAL-BUG: 0x1abadd frees the parser after a chunk that parsed cleanly even when it is not the last one, so a
    // document fed in pieces loses its state after the first; every caller in the game parses in one final call.
    if (isFinal || error == kErrorNone) {
        XML_ParserFree(mParser);
        mParser = nullptr;
    }
    return error == kErrorNone;
}

void *cGZExpatXmlParser::GetBuffer(uint32_t length)
{
    if (!mParser) EnsureParser();
    return XML_GetBuffer(mParser, static_cast<int>(length));
}

bool cGZExpatXmlParser::ParseBuffer(uint32_t length, bool isFinal)
{
    // No parser is made here: called without one (no GetBuffer first), expat gets a null parser, undefined on both sides.
    XML_ParseBuffer(mParser, static_cast<int>(length), isFinal);
    const uint32_t error = XML_GetErrorCode(mParser);
    if (error != kErrorNone) CacheErrorPosition();
    // ORIGINAL-BUG: 0x1abb52, as Parse: a clean chunk frees the parser even when more is to come.
    if (isFinal || error == kErrorNone) {
        XML_ParserFree(mParser);
        mParser = nullptr;
    }
    return error == kErrorNone;
}

bool cGZExpatXmlParser::SetEncoding(const cIGZString &encoding)
{
    mEncoding.Copy(encoding);
    if (mParser) XML_SetEncoding(mParser, mEncoding.ToChar());
    return true;
}

bool cGZExpatXmlParser::SetIgnoreNamespaces(bool ignore)
{
    // Only before a parser is made: it is created with or without namespace processing.
    if (mParser) return false;
    mIgnoreNamespaces = ignore;
    return true;
}

bool cGZExpatXmlParser::SetContentHandler(cIGZExpatContentHandler *handler)
{
    mContentHandler = handler;
    return mContentHandler.Get() != nullptr;
}

bool cGZExpatXmlParser::SetExternalEntityReferenceHandler(cIGZExpatExternalEntityReferenceHandler *handler)
{
    mExternalEntityReferenceHandler = handler;
    return mExternalEntityReferenceHandler.Get() != nullptr;
}

bool cGZExpatXmlParser::SetDtdHandler(cIGZExpatDtdHandler *handler)
{
    mDtdHandler = handler;
    return mDtdHandler.Get() != nullptr;
}

bool cGZExpatXmlParser::SetCommentHandler(cIGZExpatCommentHandler *handler)
{
    mCommentHandler = handler;
    return mCommentHandler.Get() != nullptr;
}

bool cGZExpatXmlParser::SetDefaultHandler(cIGZExpatDefaultHandler *handler)
{
    mDefaultHandler = handler;
    return mDefaultHandler.Get() != nullptr;
}

bool cGZExpatXmlParser::SetProcessingInstructionHandler(cIGZExpatProcessingInstructionHandler *handler)
{
    mProcessingInstructionHandler = handler;
    return mProcessingInstructionHandler.Get() != nullptr;
}

void cGZExpatXmlParser::PushHandlers(const char *)
{
    const HandlerSet current{mContentHandler,  mExternalEntityReferenceHandler, mDtdHandler,
                             mDefaultHandler,  mCommentHandler,                  mProcessingInstructionHandler};
    mHandlerStack.push_back(current);
}

void cGZExpatXmlParser::PopHandlers()
{
    // No empty check: popping an empty stack is undefined on both sides (every caller pairs it with PushHandlers).
    const HandlerSet saved = mHandlerStack.back();
    SetContentHandler(saved.content.Get());
    SetExternalEntityReferenceHandler(saved.externalEntityReference.Get());
    SetDtdHandler(saved.dtd.Get());
    SetDefaultHandler(saved.defaultHandler.Get());
    SetCommentHandler(saved.comment.Get());
    // ORIGINAL-BUG: 0x1abba5 sets the processing-instruction handler held now, not the saved one, so a handler set after
    // PushHandlers survives the pop.
    SetProcessingInstructionHandler(mProcessingInstructionHandler.Get());
    mHandlerStack.pop_back();
}

cIGZExpatXmlParser::Error cGZExpatXmlParser::TranslateError(uint32_t expatError)
{
    if (expatError > kErrorNotStandalone) return kErrorNone;
    return static_cast<Error>(expatError);
}

uint32_t cGZExpatXmlParser::GetErrorCode()
{
    if (mParser) mErrorCode = XML_GetErrorCode(mParser);
    return TranslateError(mErrorCode);
}

bool cGZExpatXmlParser::GetErrorString(cIGZString &out, uint32_t errorCode)
{
    const char *const text = XML_ErrorString(static_cast<int>(errorCode));
    if (text) out.FromChar(text);
    return text != nullptr;
}

int32_t cGZExpatXmlParser::GetCurrentLineNumber()
{
    if (mParser) mLineNumber = XML_GetCurrentLineNumber(mParser);
    return mLineNumber;
}

int32_t cGZExpatXmlParser::GetCurrentColumnNumber()
{
    if (mParser) mColumnNumber = XML_GetCurrentColumnNumber(mParser);
    return mColumnNumber;
}

int32_t cGZExpatXmlParser::GetCurrentByteIndex()
{
    if (mParser) mByteIndex = XML_GetCurrentByteIndex(mParser);
    return mByteIndex;
}

int32_t cGZExpatXmlParser::GetCurrentByteCount()
{
    if (mParser) mByteCount = XML_GetCurrentByteCount(mParser);
    return mByteCount;
}

bool cGZExpatXmlParser::SetBase(const cIGZString &base)
{
    mBase.Copy(base);
    if (!mParser) return true;
    return XML_SetBase(mParser, mBase.ToChar()) != 0;
}

bool cGZExpatXmlParser::GetBase(cIGZString &out)
{
    if (!mParser) {
        out.Copy(mBase);
    } else {
        // ORIGINAL-BUG: 0x1ab807 refreshes its own copy from expat but never writes `out`, so with a parser the answer is
        // whatever `out` held already.
        const char *const base = XML_GetBase(mParser);
        if (base)
            mBase.FromChar(base);
        else
            mBase.mString.clear();
    }
    return out.Strlen() != 0;
}

// ---- the expat callbacks ----

void cGZExpatXmlParser::OnStartElement(void *userData, const char *name, const char **attributes)
{
    auto *const self = static_cast<cGZExpatXmlParser *>(userData);
    cIGZExpatContentHandler *const handler = self->mContentHandler.Get();
    uint32_t count = 0;
    if (attributes)
        while (attributes[count]) ++count;
    if (handler)
        handler->StartElement(name, attributes, count,
                              static_cast<uint32_t>(XML_GetSpecifiedAttributeCount(self->mParser)));
}

void cGZExpatXmlParser::OnEndElement(void *userData, const char *name)
{
    if (cIGZExpatContentHandler *const handler = static_cast<cGZExpatXmlParser *>(userData)->mContentHandler.Get())
        handler->EndElement(name);
}

void cGZExpatXmlParser::OnCharacterData(void *userData, const char *text, int length)
{
    if (cIGZExpatContentHandler *const handler = static_cast<cGZExpatXmlParser *>(userData)->mContentHandler.Get())
        handler->CharacterData(text, static_cast<uint32_t>(length));
}

void cGZExpatXmlParser::OnComment(void *userData, const char *data)
{
    if (cIGZExpatCommentHandler *const handler = static_cast<cGZExpatXmlParser *>(userData)->mCommentHandler.Get())
        handler->Comment(data);
}

void cGZExpatXmlParser::OnStartCdataSection(void *userData)
{
    if (cIGZExpatContentHandler *const handler = static_cast<cGZExpatXmlParser *>(userData)->mContentHandler.Get())
        handler->StartCdataSection();
}

void cGZExpatXmlParser::OnEndCdataSection(void *userData)
{
    if (cIGZExpatContentHandler *const handler = static_cast<cGZExpatXmlParser *>(userData)->mContentHandler.Get())
        handler->EndCdataSection();
}

void cGZExpatXmlParser::OnDefault(void *userData, const char *text, int length)
{
    if (cIGZExpatDefaultHandler *const handler = static_cast<cGZExpatXmlParser *>(userData)->mDefaultHandler.Get())
        handler->Default(text, static_cast<uint32_t>(length));
}

void cGZExpatXmlParser::OnNotationDecl(void *userData, const char *name, const char *base, const char *systemId,
                                       const char *publicId)
{
    if (cIGZExpatContentHandler *const handler = static_cast<cGZExpatXmlParser *>(userData)->mContentHandler.Get())
        handler->NotationDecl(name, base, systemId, publicId);
}

void cGZExpatXmlParser::OnUnparsedEntityDecl(void *userData, const char *entityName, const char *base,
                                             const char *systemId, const char *publicId, const char *notationName)
{
    if (cIGZExpatDtdHandler *const handler = static_cast<cGZExpatXmlParser *>(userData)->mDtdHandler.Get())
        handler->UnparsedEntityDecl(entityName, base, systemId, publicId, notationName);
}

void cGZExpatXmlParser::OnInternalParsedEntityDecl(void *userData, const char *name, const char *text, int)
{
    if (cIGZExpatContentHandler *const handler = static_cast<cGZExpatXmlParser *>(userData)->mContentHandler.Get())
        handler->InternalParsedEntityDecl(name, text);
}

int cGZExpatXmlParser::OnExternalEntityRef(XML_Parser parser, const char *context, const char *, const char *,
                                           const char *)
{
    // ORIGINAL-BUG: 0x1ab9f0 makes a sub-parser for the entity and drops it (it leaks, and the entity is never parsed);
    // the external-entity-reference handler is never called. The whole 30-byte body is one call,
    // XML_ExternalEntityParserCreate(parser, context, "UTF-8") (0x62f0), and `result != 0`: no XML_ParserFree and no
    // XML_Parse of the sub-parser. Expat turns a 0 return into error 21 (kErrorExternalEntityHandling), which the test
    // reads through GetErrorCode; the sub-parser itself (expat's heap) is not observed.
    return XML_ExternalEntityParserCreate(parser, context, kExternalEntityEncoding) != nullptr;
}

void cGZExpatXmlParser::OnProcessingInstruction(void *userData, const char *target, const char *data)
{
    if (cIGZExpatProcessingInstructionHandler *const handler =
            static_cast<cGZExpatXmlParser *>(userData)->mProcessingInstructionHandler.Get())
        handler->ProcessingInstruction(target, data);
}

cIGZExpatXmlParser *cGZExpatXmlParserAdapters::Create() { return new cGZExpatXmlParser; }
