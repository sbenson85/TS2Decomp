#include "ts/cTSArchiveXMLHandler.h"

#include "rz/cRZIniFile.h"

#include <cstdlib>
#include <new>
#include <utility>

namespace {

constexpr char kStrSims2Package[] = "Sims2Package";
constexpr char kStrRequiredPacks[] = "RequiredPacks";
constexpr char kStrContentPack[] = "ContentPack";
constexpr char kStrArchiveVersion[] = "ArchiveVersion";
constexpr char kStrGameVersion[] = "GameVersion";
constexpr char kStrCodeVersion[] = "CodeVersion";
constexpr char kStrPackagedFile[] = "PackagedFile";
constexpr char kStrName[] = "Name";
constexpr char kStrLength[] = "Length";
constexpr char kStrType[] = "Type";
constexpr char kStrIdentifiers[] = "Identifiers";
constexpr char kStrCrc[] = "Crc";
constexpr char kStrGuid[] = "Guid";
constexpr char kStrVersion[] = "Version";
constexpr char kStrOffset[] = "Offset";
constexpr char kStrAssetId[] = "AssetId";
constexpr char kStrDisplayName[] = "DisplayName";
constexpr char kStrDescription[] = "Description";
constexpr char kStrLocaleText[] = "LocaleText";
constexpr char kAttrType[] = "type";
constexpr char kAttrLanguage[] = "language";
constexpr char kListDelimiter[] = ",";

bool IsZeroGuid(const uint32_t guid[4])
{
    return guid[0] == 0 && guid[1] == 0 && guid[2] == 0 && guid[3] == 0;
}

} // namespace

// --- cTSArchiveXMLHandler::XmlElement ---

cTSArchiveXMLHandler::XmlElement::XmlElement(TagId tagId, const char **attributes) : mTagId(tagId)
{
    if (attributes != nullptr) {
        for (const char **pair = attributes; pair[0] != nullptr; pair += 2) {
            cRZString key(pair[0]);
            cRZString value(pair[1]);
            mAttributes.insert(std::make_pair(key, value));
        }
    }
}

// --- cTSArchiveXMLHandler ---

cTSArchiveXMLHandler::cTSArchiveXMLHandler(std::vector<cTSArchiveReaderFileEntry> *outFiles,
                                           std::vector<cRZString> *outRequiredPacks,
                                           std::vector<cRZString> *outGameVersions,
                                           cRZString *outArchiveType,
                                           uint32_t *outCodeVersion,
                                           uint32_t *outArchiveVersion)
    : mRefCount(0),
      mCurrentFileOffset(0),
      mOutFiles(outFiles),
      mOutRequiredPacks(outRequiredPacks),
      mOutGameVersions(outGameVersions),
      mOutArchiveType(outArchiveType),
      mOutCodeVersion(outCodeVersion),
      mOutArchiveVersion(outArchiveVersion)
{
    ResetCurrentFile();

    mTagMap[kStrSims2Package] = kTagSims2Package;
    mTagMap[kStrRequiredPacks] = kTagRequiredPacks;
    mTagMap[kStrContentPack] = kTagContentPack;
    mTagMap[kStrArchiveVersion] = kTagArchiveVersion;
    mTagMap[kStrGameVersion] = kTagGameVersion;
    mTagMap[kStrCodeVersion] = kTagCodeVersion;
    mTagMap[kStrPackagedFile] = kTagPackagedFile;
    mTagMap[kStrName] = kTagName;
    mTagMap[kStrLength] = kTagLength;
    mTagMap[kStrType] = kTagType;
    mTagMap[kStrIdentifiers] = kTagIdentifiers;
    mTagMap[kStrCrc] = kTagCrc;
    mTagMap[kStrGuid] = kTagGuid;
    mTagMap[kStrVersion] = kTagVersion;
    mTagMap[kStrOffset] = kTagOffset;
    mTagMap[kStrAssetId] = kTagAssetId;
    mTagMap[kStrDisplayName] = kTagDisplayName;
    mTagMap[kStrDescription] = kTagDescription;
    mTagMap[kStrLocaleText] = kTagLocaleText;
    mTagMap[kAttrLanguage] = kTagLanguage;
}

cTSArchiveXMLHandler::~cTSArchiveXMLHandler() = default;

bool cTSArchiveXMLHandler::QueryInterface(uint32_t riid, void **ppv)
{
    void *face = nullptr;
    switch (riid) {
    case cRZString::kGZIID_cIGZUnknown:
    case kIidContentHandler:
        face = static_cast<cIGZExpatContentHandler *>(this);
        break;
    case kIidCommentHandler:
        face = static_cast<cIGZExpatCommentHandler *>(this);
        break;
    case kIidDefaultHandler:
        face = static_cast<cIGZExpatDefaultHandler *>(this);
        break;
    case kIidDtdHandler:
        face = static_cast<cIGZExpatDtdHandler *>(this);
        break;
    case kIidExternalEntityReferenceHandler:
        face = static_cast<cIGZExpatExternalEntityReferenceHandler *>(this);
        break;
    case kIidProcessingInstructionHandler:
        face = static_cast<cIGZExpatProcessingInstructionHandler *>(this);
        break;
    default:
        return false;
    }
    *ppv = face;
    AddRef();
    return true;
}

uint32_t cTSArchiveXMLHandler::AddRef()
{
    return ++mRefCount;
}

uint32_t cTSArchiveXMLHandler::Release()
{
    if (--mRefCount != 0) {
        return mRefCount;
    }
    delete this;
    return 0;
}

bool cTSArchiveXMLHandler::StartElement(const char *name, const char **attributes, uint32_t, uint32_t)
{
    const TagId tag = LookupTag(name);
    mElementStack.emplace_back(tag, attributes);
    return true;
}

bool cTSArchiveXMLHandler::EndElement(const char *name)
{
    const TagId tag = LookupTag(name);
    XmlElement &top = mElementStack.back();

    switch (tag) {
    case kTagSims2Package: {
        const auto it = top.mAttributes.find(cRZString(kAttrType));
        if (it != top.mAttributes.end()) {
            mOutArchiveType->mString = it->second.mString;
        }
        break;
    }
    case kTagRequiredPacks:
    case kTagAssetId:
    case kTagUnknown:
    case kTagLanguage:
        break;
    case kTagContentPack:
        if (GetAncestorTag(1) == kTagRequiredPacks) {
            mOutRequiredPacks->push_back(top.mText);
        }
        break;
    case kTagArchiveVersion:
        *mOutArchiveVersion = static_cast<uint32_t>(std::atoi(top.mText.ToChar()));
        break;
    case kTagGameVersion: {
        cRZString remaining(top.mText, 0, 0xffffffffu);
        remaining.mString.append(kListDelimiter);
        while (!remaining.mString.empty()) {
            cRZString token;
            rzini::SplitOff(remaining, kListDelimiter, token);
            mOutGameVersions->push_back(token);
        }
        break;
    }
    case kTagCodeVersion:
        *mOutCodeVersion = static_cast<uint32_t>(std::atoi(top.mText.ToChar()));
        break;
    case kTagPackagedFile:
        mOutFiles->emplace_back(mCurrentFile, mCurrentFileOffset);
        ResetCurrentFile();
        break;
    case kTagName:
        if (GetAncestorTag(1) == kTagPackagedFile) {
            mCurrentFile.mFileName.mString = top.mText.mString;
        }
        break;
    case kTagLength:
        if (GetAncestorTag(1) == kTagPackagedFile) {
            mCurrentFile.mLength = static_cast<uint32_t>(std::atoi(top.mText.ToChar()));
        }
        break;
    case kTagType:
        if (GetAncestorTag(1) == kTagPackagedFile) {
            mCurrentFile.mType.mString = top.mText.mString;
        }
        break;
    case kTagCrc:
        if (GetAncestorTag(1) == kTagIdentifiers || GetAncestorTag(1) == kTagPackagedFile) {
            if (IsZeroGuid(mCurrentFile.mGuid)) {
                ParseArchiveGuid(top.mText, mCurrentFile.mGuid);
            }
        }
        break;
    case kTagGuid:
        if (GetAncestorTag(1) == kTagIdentifiers || GetAncestorTag(1) == kTagPackagedFile) {
            ParseArchiveGuid(top.mText, mCurrentFile.mGuid);
        }
        break;
    case kTagOffset:
        if (GetAncestorTag(1) == kTagPackagedFile) {
            mCurrentFileOffset = static_cast<uint32_t>(std::atoi(top.mText.ToChar()));
        }
        break;
    case kTagDisplayName:
        if (GetAncestorTag(1) == kTagPackagedFile && mCurrentFile.mDisplayName.mString.empty()) {
            mCurrentFile.mDisplayName.mString = top.mText.mString;
        }
        break;
    case kTagDescription:
        if (GetAncestorTag(1) == kTagPackagedFile && mCurrentFile.mDescription.mString.empty()) {
            mCurrentFile.mDescription.mString = top.mText.mString;
        }
        break;
    case kTagLocaleText:
        if (GetAncestorTag(1) == kTagPackagedFile && !mLanguage.mString.empty()) {
            // Original uses std::map::operator[] (default-inserting empty string if "language" is absent);
            // safe because `top` is popped immediately below.
            if (top.mAttributes[cRZString(kAttrLanguage)].IsEqual(mLanguage, true)) {
                mCurrentFile.mDescription.mString = top.mText.mString;
            }
        }
        break;
    case kTagVersion:
        if (GetAncestorTag(1) == kTagIdentifiers || GetAncestorTag(1) == kTagPackagedFile) {
            mCurrentFile.mVersion.mString = top.mText.mString;
        }
        break;
    default:
        break;
    }

    mElementStack.pop_back();
    return true;
}

bool cTSArchiveXMLHandler::CharacterData(const char *text, uint32_t length)
{
    if (!mElementStack.empty()) {
        XmlElement &top = mElementStack.back();
        switch (top.mTagId) {
        case kTagSims2Package:
        case kTagRequiredPacks:
        case kTagPackagedFile:
        case kTagUnknown:
            break;
        default:
            top.mText.mString.append(text, length);
            break;
        }
    }
    return true;
}

bool cTSArchiveXMLHandler::StartCdataSection() { return true; }
bool cTSArchiveXMLHandler::EndCdataSection() { return true; }
bool cTSArchiveXMLHandler::UnidentifiedSlot8(uint32_t, uint32_t) { return true; }
bool cTSArchiveXMLHandler::UnidentifiedSlot9(uint32_t) { return true; }
bool cTSArchiveXMLHandler::InternalParsedEntityDecl(const char *, const char *) { return true; }
bool cTSArchiveXMLHandler::NotationDecl(const char *, const char *, const char *, const char *) { return true; }
bool cTSArchiveXMLHandler::Comment(const char *) { return true; }
bool cTSArchiveXMLHandler::Default(const char *, uint32_t) { return true; }
bool cTSArchiveXMLHandler::UnparsedEntityDecl(const char *, const char *, const char *, const char *, const char *)
{
    return true;
}
bool cTSArchiveXMLHandler::UnidentifiedExternalEntityReference(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t)
{
    return true;
}
bool cTSArchiveXMLHandler::ProcessingInstruction(const char *, const char *) { return true; }

void cTSArchiveXMLHandler::ResetCurrentFile()
{
    mCurrentFile = cTSArchiveFileInfo();
    mCurrentFileOffset = 0;
}

cTSArchiveXMLHandler::TagId cTSArchiveXMLHandler::LookupTag(const char *name) const
{
    const auto it = mTagMap.find(name);
    if (it != mTagMap.end()) {
        return it->second;
    }
    return kTagUnknown;
}

cTSArchiveXMLHandler::TagId cTSArchiveXMLHandler::GetAncestorTag(uint32_t depth) const
{
    if (depth < mElementStack.size()) {
        return mElementStack[mElementStack.size() - 1 - depth].mTagId;
    }
    return kTagUnknown;
}

// --- cTSArchiveXMLHandlerAdapters ---

cTSArchiveXMLHandler::XmlElement *__fastcall cTSArchiveXMLHandlerAdapters::ConstructElement(void *memory, void *,
                                                                                            uint32_t tagId,
                                                                                            const char **attributes)
{
    return ::new (memory) cTSArchiveXMLHandler::XmlElement(static_cast<cTSArchiveXMLHandler::TagId>(tagId), attributes);
}

cTSArchiveXMLHandler *__fastcall cTSArchiveXMLHandlerAdapters::Construct(
    void *memory, void *, std::vector<cTSArchiveReaderFileEntry> *outFiles, std::vector<cRZString> *outRequiredPacks,
    std::vector<cRZString> *outGameVersions, cRZString *outArchiveType, uint32_t *outCodeVersion,
    uint32_t *outArchiveVersion)
{
    return ::new (memory) cTSArchiveXMLHandler(outFiles, outRequiredPacks, outGameVersions, outArchiveType,
                                               outCodeVersion, outArchiveVersion);
}

void __fastcall cTSArchiveXMLHandlerAdapters::Destruct(cTSArchiveXMLHandler *self, void *)
{
    self->cTSArchiveXMLHandler::~cTSArchiveXMLHandler();
}

cTSArchiveXMLHandler *__fastcall cTSArchiveXMLHandlerAdapters::DeletingDestruct(cTSArchiveXMLHandler *self, void *,
                                                                                uint32_t flags)
{
    self->cTSArchiveXMLHandler::~cTSArchiveXMLHandler();
    if ((flags & 1u) != 0) {
        ::operator delete(self, sizeof(cTSArchiveXMLHandler));
    }
    return self;
}

bool __fastcall cTSArchiveXMLHandlerAdapters::QueryInterface(cTSArchiveXMLHandler *self, void *, uint32_t riid,
                                                             void **ppv)
{
    [[msvc::forceinline_calls]] return self->cTSArchiveXMLHandler::QueryInterface(riid, ppv);
}

bool __fastcall cTSArchiveXMLHandlerAdapters::StartElement(cTSArchiveXMLHandler *self, void *, const char *name,
                                                           const char **attributes, uint32_t attributeCount,
                                                           uint32_t specifiedAttributeCount)
{
    [[msvc::forceinline_calls]] return self->cTSArchiveXMLHandler::StartElement(name, attributes, attributeCount,
                                                                                specifiedAttributeCount);
}

bool __fastcall cTSArchiveXMLHandlerAdapters::EndElement(cTSArchiveXMLHandler *self, void *, const char *name)
{
    [[msvc::forceinline_calls]] return self->cTSArchiveXMLHandler::EndElement(name);
}

bool __fastcall cTSArchiveXMLHandlerAdapters::CharacterData(cTSArchiveXMLHandler *self, void *, const char *text,
                                                            uint32_t length)
{
    [[msvc::forceinline_calls]] return self->cTSArchiveXMLHandler::CharacterData(text, length);
}

void __fastcall cTSArchiveXMLHandlerAdapters::ResetCurrentFile(cTSArchiveXMLHandler *self, void *)
{
    self->ResetCurrentFile();
}

uint32_t __fastcall cTSArchiveXMLHandlerAdapters::LookupTag(const cTSArchiveXMLHandler *self, void *, const char *name)
{
    return static_cast<uint32_t>(self->LookupTag(name));
}

uint32_t __fastcall cTSArchiveXMLHandlerAdapters::GetAncestorTag(const cTSArchiveXMLHandler *self, void *,
                                                                 uint32_t depth)
{
    return static_cast<uint32_t>(self->GetAncestorTag(depth));
}
