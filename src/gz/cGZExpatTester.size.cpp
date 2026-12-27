// cGZExpatTester (src/gz/cGZExpatTester.h). Built for size (/O1) in the game.
#include "gz/cGZExpatTester.h"

#include "rz/cRZString.h"

#include <cctype>
#include <new>

#pragma comment(linker, "/alternatename:_ts2_cGZExpatTester_Content_vftable=??_7cGZExpatTester@@6BcIGZExpatContentHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZExpatTester_Comment_vftable=??_7cGZExpatTester@@6BcIGZExpatCommentHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZExpatTester_Default_vftable=??_7cGZExpatTester@@6BcIGZExpatDefaultHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZExpatTester_Dtd_vftable=??_7cGZExpatTester@@6BcIGZExpatDtdHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZExpatTester_ExternalEntity_vftable=??_7cGZExpatTester@@6BcIGZExpatExternalEntityReferenceHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZExpatTester_ProcessingInstruction_vftable=??_7cGZExpatTester@@6BcIGZExpatProcessingInstructionHandler@@@")

// 0x1ab28e
cIGZExpatContentHandler *__cdecl cGZExpatTester::Create() { return new (std::nothrow) cGZExpatTester; }

// 0x1ab1d0
cGZExpatTester::cGZExpatTester() = default;

// 0x1ab200 (deleting: 0x1ab24c)
cGZExpatTester::~cGZExpatTester() noexcept = default;

// 0x1ac1d1
bool cGZExpatTester::QueryInterface(uint32_t riid, void **ppv)
{
    switch (riid) {
    case 1: // cIGZUnknown
    case kContentHandlerIid: *ppv = static_cast<cIGZExpatContentHandler *>(this); break;
    case kCommentHandlerIid: *ppv = static_cast<cIGZExpatCommentHandler *>(this); break;
    case kDefaultHandlerIid: *ppv = static_cast<cIGZExpatDefaultHandler *>(this); break;
    case kDtdHandlerIid: *ppv = static_cast<cIGZExpatDtdHandler *>(this); break;
    case kExternalEntityHandlerIid: *ppv = static_cast<cIGZExpatExternalEntityReferenceHandler *>(this); break;
    case kProcessingInstructionHandlerIid: *ppv = static_cast<cIGZExpatProcessingInstructionHandler *>(this); break;
    default: return false;
    }
    AddRef();
    return true;
}

// 0x1ac25a
uint32_t cGZExpatTester::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

// 0x1ac165
bool cGZExpatTester::StartElement(const char * /*name*/, const char **attributes, uint32_t /*attributeCount*/,
                                  uint32_t /*specifiedAttributeCount*/)
{
    if (!attributes) return true;
    for (; *attributes; attributes += 2) {
        const cRZString name(attributes[0]);
        const cRZString value(attributes[1]);
    }
    return true;
}

// 0x1ac0ad (one body with Comment)
bool cGZExpatTester::EndElement(const char *name)
{
    const cRZString text(name);
    return true;
}

bool cGZExpatTester::Comment(const char *data)
{
    const cRZString text(data);
    return true;
}

// 0x1ac085
bool cGZExpatTester::CharacterData(const char *text, uint32_t length)
{
    for (uint32_t i = 0; i < length; ++i) (void)std::isspace(static_cast<unsigned char>(text[i])); // the answer is not used
    return true;
}

// 0x1ac115
bool cGZExpatTester::InternalParsedEntityDecl(const char *name, const char *text)
{
    const cRZString entityName(name);
    const cRZString entityText(text);
    return true;
}

// 0x1ac0d7
bool cGZExpatTester::Default(const char *text, uint32_t length)
{
    cRZString copy;
    copy.FromChar(text, length);
    return true;
}
