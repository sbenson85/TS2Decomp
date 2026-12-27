#include "ts/cTSStartupControllerManifest.h"

cManifestXMLHandler::XmlElement::XmlElement(TagId tagId, const char **attributes) : mTagId(tagId)
{
    for (const char **pair = attributes; pair[0] != nullptr; pair += 2) {
        mAttributes.emplace(cRZString(pair[0]), cRZString(pair[1]));
    }
}

cManifestXMLHandler::cManifestXMLHandler(std::vector<uint32_t> *controllerVector) : mUnidentified54(controllerVector)
{
    mTagMap["uContentDef"] = kTagContentDef;
}

cManifestXMLHandler::~cManifestXMLHandler() {}

bool cManifestXMLHandler::QueryInterface(uint32_t riid, void **out)
{
    void *face = nullptr;
    switch (riid) {
    case cRZString::kGZIID_cIGZUnknown:
    case cTSArchiveXMLHandler::kIidContentHandler:
        face = static_cast<cIGZExpatContentHandler *>(this);
        break;
    case cTSArchiveXMLHandler::kIidCommentHandler:
        face = static_cast<cIGZExpatCommentHandler *>(this);
        break;
    case cTSArchiveXMLHandler::kIidDefaultHandler:
        face = static_cast<cIGZExpatDefaultHandler *>(this);
        break;
    case cTSArchiveXMLHandler::kIidDtdHandler:
        face = static_cast<cIGZExpatDtdHandler *>(this);
        break;
    case cTSArchiveXMLHandler::kIidExternalEntityReferenceHandler:
        face = static_cast<cIGZExpatExternalEntityReferenceHandler *>(this);
        break;
    case cTSArchiveXMLHandler::kIidProcessingInstructionHandler:
        face = static_cast<cIGZExpatProcessingInstructionHandler *>(this);
        break;
    default:
        return false;
    }
    *out = face;
    AddRef();
    return true;
}

uint32_t cManifestXMLHandler::AddRef() { return ++mRefCount; }

uint32_t cManifestXMLHandler::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

bool cManifestXMLHandler::StartElement(const char *name, const char **attributes, uint32_t, uint32_t)
{
    mElementStack.emplace_back(LookupTag(name), attributes);
    return true;
}

bool cManifestXMLHandler::EndElement(const char *name)
{
    if (LookupTag(name) == kTagContentDef) {
        // DEVIATION(ub-fix): 0xc3dda0 uses what it finds unchecked; here a missing attribute reads as an empty text.
        cTSArchiveStringMap &attributes = mElementStack.back().mAttributes;
        mContentIds.push_back(attributes[cRZString("uContentId")]);
        mContentVersions.push_back(attributes[cRZString("uContentVer")]);
    }
    mElementStack.pop_back();
    return true;
}

bool cManifestXMLHandler::CharacterData(const char *text, uint32_t length)
{
    if (!mElementStack.empty()) mElementStack.back().mText.mString.append(text, length);
    return true;
}

bool cManifestXMLHandler::StartCdataSection() { return true; }
bool cManifestXMLHandler::EndCdataSection() { return true; }
bool cManifestXMLHandler::UnidentifiedSlot8(uint32_t, uint32_t) { return true; }
bool cManifestXMLHandler::UnidentifiedSlot9(uint32_t) { return true; }
bool cManifestXMLHandler::InternalParsedEntityDecl(const char *, const char *) { return true; }
bool cManifestXMLHandler::NotationDecl(const char *, const char *, const char *, const char *) { return true; }
bool cManifestXMLHandler::Comment(const char *) { return true; }
bool cManifestXMLHandler::Default(const char *, uint32_t) { return true; }
bool cManifestXMLHandler::UnparsedEntityDecl(const char *, const char *, const char *, const char *, const char *)
{
    return true;
}
bool cManifestXMLHandler::UnidentifiedExternalEntityReference(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t)
{
    return true;
}
bool cManifestXMLHandler::ProcessingInstruction(const char *, const char *) { return true; }

bool cManifestXMLHandler::AttachTo(cIGZExpatXmlParser *parser)
{
    return parser != nullptr && parser->SetContentHandler(this) && parser->SetExternalEntityReferenceHandler(this) &&
           parser->SetDtdHandler(this) && parser->SetCommentHandler(this) && parser->SetDefaultHandler(this) &&
           parser->SetProcessingInstructionHandler(this);
}

cManifestXMLHandler::TagId cManifestXMLHandler::LookupTag(const char *name) const
{
    const auto tag = mTagMap.find(name);
    return tag != mTagMap.end() ? tag->second : kTagOther;
}
