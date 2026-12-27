#include "ts/cTSArchiveWriter.h"

#include "game/game.h"
#include "gz/cGZXmlWriter.h"
#include "gz/cRZAutoRefCount.h"
#include "misc/HexParse.h"
#include "rz/StaticGetters.h"
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "ts/cTSProductInfo.h"

#include <cstring>
#include <new>

namespace {

constexpr char kDefaultArchiveType[] = "assets";
constexpr char kArchiveExtension[] = ".Sims2Pack";
constexpr char kArchiveMagicHeader[] = "Sims2 Packager 1.0";
constexpr uint32_t kArchiveMagicHeaderLen = sizeof(kArchiveMagicHeader) - 1;
constexpr uint32_t kArchiveFormatVersion = 1;

constexpr char kTagSims2Package[] = "Sims2Package";
constexpr char kTagRequiredPacks[] = "RequiredPacks";
constexpr char kTagContentPack[] = "ContentPack";
constexpr char kTagArchiveVersion[] = "ArchiveVersion";
constexpr char kTagGameVersion[] = "GameVersion";
constexpr char kTagCodeVersion[] = "CodeVersion";
constexpr char kTagPackagedFile[] = "PackagedFile";
constexpr char kTagName[] = "Name";
constexpr char kTagLength[] = "Length";
constexpr char kTagType[] = "Type";
constexpr char kTagIdentifiers[] = "Identifiers";
constexpr char kTagCrc[] = "Crc";
constexpr char kTagGuid[] = "Guid";
constexpr char kTagVersion[] = "Version";
constexpr char kTagOffset[] = "Offset";
constexpr char kTagDisplayName[] = "DisplayName";
constexpr char kTagDescription[] = "Description";
constexpr char kTagLocaleText[] = "LocaleText";
constexpr char kAttrType[] = "type";
constexpr char kAttrLanguage[] = "language";

// RAII wrapper for cRZFileName::GetFullPath / GetFileName which placement-construct into raw memory.
struct PlacementRZString {
    alignas(cRZString) uint8_t mStorage[sizeof(cRZString)];
    bool mConstructed = false;

    cRZString *Raw() { return reinterpret_cast<cRZString *>(mStorage); }
    void MarkConstructed() { mConstructed = true; }
    cRZString &Get() { return *Raw(); }

    ~PlacementRZString()
    {
        if (mConstructed) {
            Raw()->~cRZString();
        }
    }
};

} // namespace

// --- cTSArchiveFileInfo ---

cTSArchiveFileInfo::cTSArchiveFileInfo() : mGuid{0, 0, 0, 0}, mVersion("0"), mLength(0) {}

cTSArchiveFileInfo::cTSArchiveFileInfo(const cTSArchiveFileInfo &other)
    : mGuid{other.mGuid[0], other.mGuid[1], other.mGuid[2], other.mGuid[3]},
      mVersion(other.mVersion),
      mType(other.mType),
      mFileName(other.mFileName),
      mDisplayName(other.mDisplayName),
      mDescription(other.mDescription),
      mLength(other.mLength)
{
}

cTSArchiveFileInfo::~cTSArchiveFileInfo() = default;

cTSArchiveFileInfo &cTSArchiveFileInfo::operator=(const cTSArchiveFileInfo &other)
{
    if (this != &other) {
        std::memcpy(mGuid, other.mGuid, sizeof(mGuid));
        mVersion.mString = other.mVersion.mString;
        mType.mString = other.mType.mString;
        mFileName.mString = other.mFileName.mString;
        mDisplayName.mString = other.mDisplayName.mString;
        mDescription.mString = other.mDescription.mString;
        mLength = other.mLength;
    }
    return *this;
}

cIGZString *__cdecl FormatArchiveGuid(const uint32_t guid[4], cIGZString *out)
{
    out->Sprintf("%08x%08x%08x%08x", guid[0], guid[1], guid[2], guid[3]);
    return out;
}

uint32_t *__cdecl ParseArchiveGuid(const cRZString &hexStr, uint32_t out[4])
{
    out[0] = 0;
    out[1] = 0;
    out[2] = 0;
    out[3] = 0;

    int32_t remaining = static_cast<int32_t>(hexStr.mString.size());
    int wordIdx = 3;
    while (remaining > 0 && wordIdx >= 0) {
        uint32_t chunkLen = (remaining > 8) ? 8u : static_cast<uint32_t>(remaining);
        remaining -= static_cast<int32_t>(chunkLen);
        cRZString chunk;
        chunk.mString.assign(hexStr.mString, static_cast<size_t>(remaining), chunkLen);
        out[wordIdx] = hexparse::ParseHex32(chunk.ToChar());
        --wordIdx;
    }
    return out;
}

// --- cTSArchiveWriterFileEntry ---

cTSArchiveWriterFileEntry::cTSArchiveWriterFileEntry(const cTSArchiveFileInfo &info) : cTSArchiveFileInfo(info) {}

// --- cTSArchiveWriter ---

cTSArchiveWriter::cTSArchiveWriter() : mRefCount(0), mArchiveType(kDefaultArchiveType) {}

cTSArchiveWriter::~cTSArchiveWriter() = default;

bool cTSArchiveWriter::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cRZString::kGZIID_cIGZUnknown && riid != cITSArchiveWriter::kIid) {
        return false;
    }
    *ppv = this;
    AddRef();
    return true;
}

uint32_t cTSArchiveWriter::AddRef()
{
    return ++mRefCount;
}

uint32_t cTSArchiveWriter::Release()
{
    if (--mRefCount != 0) {
        return mRefCount;
    }
    delete this;
    return 0;
}

bool cTSArchiveWriter::SetFileName(const cIGZString &fileName)
{
    const uint32_t len = fileName.Strlen();
    const char *data = fileName.Data();
    cRZFileName parsed(cRZString(data, len));

    cRZString ext(*parsed.GetExtension());
    if (ext.Strlen() == 0) {
        cRZString defaultExt(kArchiveExtension);
        parsed.SetExtension(&defaultExt, false);
    }

    PlacementRZString fullPath;
    parsed.GetFullPath(fullPath.Raw());
    fullPath.MarkConstructed();

    mFilePath.mString = fullPath.Get().mString;
    return !mFilePath.mString.empty();
}

const cIGZString *cTSArchiveWriter::GetFileName()
{
    return &mFilePath;
}

bool cTSArchiveWriter::SetType(const cIGZString &type)
{
    mArchiveType = type;
    return true;
}

const cIGZString *cTSArchiveWriter::GetType()
{
    return &mArchiveType;
}

bool cTSArchiveWriter::AddFile(const cIGZString &type, const cIGZString &fileName, const uint32_t *guid,
                               const cIGZString &version, const cIGZString &description)
{
    cTSArchiveFileInfo info;
    info.mType = type;
    info.mFileName = fileName;
    std::memcpy(info.mGuid, guid, sizeof(info.mGuid));
    info.mVersion = version;
    info.mDescription = description;
    return AddFileInfo(info);
}

bool cTSArchiveWriter::AddFileInfo(const cTSArchiveFileInfo &info)
{
    if (info.mType.mString.empty()) {
        return false;
    }
    if (!cRZFile::PathExists(info.mFileName)) {
        return false;
    }
    mFiles.emplace_back(info);
    return true;
}

bool cTSArchiveWriter::AddLocaleDescription(const uint32_t *guid, const cIGZString &language, const cIGZString &text)
{
    for (cTSArchiveWriterFileEntry &entry : mFiles) {
        if (std::memcmp(entry.mGuid, guid, sizeof(entry.mGuid)) == 0) {
            const uint32_t len = language.Strlen();
            const char *data = language.Data();
            cRZString key(data, len);
            entry.mLocaleTexts[key] = text;
            return true;
        }
    }
    return false;
}

bool cTSArchiveWriter::AddRequiredPack(const cIGZString &packName)
{
    if (packName.Strlen() == 0) {
        return false;
    }
    const uint32_t len = packName.Strlen();
    const char *data = packName.Data();
    mRequiredPacks.emplace_back(data, len);
    return true;
}

bool cTSArchiveWriter::SetGameVersion(const cIGZString &version)
{
    if (version.Strlen() == 0) {
        return false;
    }
    mGameVersion = version;
    return true;
}

bool cTSArchiveWriter::Write(uint8_t createMode)
{
    cRZAutoRefCount<cIGZXmlWriter> xmlWriter;
    cIGZCOM *com = GZCOM();
    // ORIGINAL-BUG: 0xccbb82..0xccbb98 — `result` holds GetClassObject()'s boolean and is not cleared when
    // WriteHeader() returns false, so Write() returns true without opening the output file in that case.
    bool result = static_cast<uint8_t>(
                      com->GetClassObject(cIGZXmlBufferWriter::kIid, cIGZXmlWriter::kIid, xmlWriter.AsPPVoid())) != 0;
    if (result && WriteHeader(xmlWriter.Get())) {
        cRZAutoRefCount<cIGZXmlBufferWriter> bufWriter;
        xmlWriter->QueryInterface(cIGZXmlBufferWriter::kIid, bufWriter.AsPPVoid());
        const uint32_t xmlLen = bufWriter->GetLength();

        cRZFile outFile(mFilePath);
        result = outFile.Open(2, createMode, 1);
        if (result) {
            bool ok = outFile.Write(kArchiveMagicHeader, kArchiveMagicHeaderLen);
            uint32_t headerTotalLen = kArchiveMagicHeaderLen + 4 + xmlLen;
            ok = ok && outFile.Write(&headerTotalLen, sizeof(headerTotalLen));
            ok = ok && outFile.Write(bufWriter->GetText(), xmlLen);

            std::vector<char> copyBuf;
            for (const cTSArchiveWriterFileEntry &entry : mFiles) {
                if (!ok) {
                    break;
                }
                cRZFile inFile(entry.mFileName);
                const uint32_t fileLen = inFile.Length();
                copyBuf.resize(fileLen);
                ok = inFile.Open(1, 2, 1) && inFile.Read(copyBuf.data(), fileLen) &&
                     outFile.Write(copyBuf.data(), fileLen);
                inFile.Close();
            }
            outFile.Close();
            result = ok;
        }
    }
    return result;
}

bool cTSArchiveWriter::WriteHeader(cIGZXmlWriter *xmlWriter)
{
    if (!xmlWriter->StartDocument() || !xmlWriter->StartElement(kTagSims2Package) ||
        !xmlWriter->Attribute(kAttrType, mArchiveType.ToChar())) {
        return false;
    }

    bool ok = true;

    // The original intentionally ignores return values from ArchiveVersion, ContentPack, GameVersion, and
    // CodeVersion element calls (verified by TSArchiveWriter_WriteHeader fail-at-every-call sweep).
    xmlWriter->StartElement(kTagArchiveVersion);
    cRZString archiveVer;
    archiveVer.Sprintf("%u", kArchiveFormatVersion);
    xmlWriter->Text(archiveVer.ToChar());
    xmlWriter->EndElement(kTagArchiveVersion);

    if (!mRequiredPacks.empty()) {
        ok = xmlWriter->StartElement(kTagRequiredPacks);
        for (const cRZString &pack : mRequiredPacks) {
            xmlWriter->StartElement(kTagContentPack);
            xmlWriter->Text(pack.ToChar());
            xmlWriter->EndElement(kTagContentPack);
        }
        ok = ok && xmlWriter->EndElement(kTagRequiredPacks);
    }

    if (!mGameVersion.mString.empty()) {
        xmlWriter->StartElement(kTagGameVersion);
        xmlWriter->Text(mGameVersion.ToChar());
        xmlWriter->EndElement(kTagGameVersion);
    }

    xmlWriter->StartElement(kTagCodeVersion);
    cRZString codeVer;
    const uint32_t versionNum = cTSProductInfo::RunningProduct();
    codeVer.Sprintf("%d", versionNum);
    xmlWriter->Text(codeVer.ToChar());
    xmlWriter->EndElement(kTagCodeVersion);

    uint32_t offset = 0;
    if (ok) {
        for (const cTSArchiveWriterFileEntry &entry : mFiles) {
            ok = xmlWriter->StartElement(kTagPackagedFile);

            cRZFileName parsedName(entry.mFileName);
            cRZFile fileObj(entry.mFileName);
            const uint32_t fileLen = fileObj.Length();

            if (ok && xmlWriter->StartElement(kTagName)) {
                PlacementRZString leafName;
                parsedName.GetFileName(leafName.Raw());
                leafName.MarkConstructed();
                ok = xmlWriter->Text(leafName.Get().ToChar());
            } else {
                ok = false;
            }

            if (ok && xmlWriter->EndElement(kTagName) && xmlWriter->StartElement(kTagLength)) {
                cRZString lenStr;
                lenStr.Sprintf("%d", fileLen);
                ok = xmlWriter->Text(lenStr.ToChar());
            } else {
                ok = false;
            }

            ok = ok && xmlWriter->EndElement(kTagLength) && xmlWriter->StartElement(kTagType) &&
                 xmlWriter->Text(entry.mType.ToChar()) && xmlWriter->EndElement(kTagType) &&
                 xmlWriter->StartElement(kTagIdentifiers);

            cRZString guidStr;
            FormatArchiveGuid(entry.mGuid, &guidStr);

            ok = ok && xmlWriter->StartElement(kTagCrc) && xmlWriter->Text(guidStr.ToChar()) &&
                 xmlWriter->EndElement(kTagCrc) && xmlWriter->StartElement(kTagGuid) &&
                 xmlWriter->Text(guidStr.ToChar()) && xmlWriter->EndElement(kTagGuid) &&
                 xmlWriter->StartElement(kTagVersion) && xmlWriter->Text(entry.mVersion.ToChar()) &&
                 xmlWriter->EndElement(kTagVersion);

            if (ok && xmlWriter->EndElement(kTagIdentifiers) && xmlWriter->StartElement(kTagOffset)) {
                cRZString offsetStr;
                offsetStr.Sprintf("%d", offset);
                ok = xmlWriter->Text(offsetStr.ToChar());
            } else {
                ok = false;
            }

            const bool closedOffset = ok && xmlWriter->EndElement(kTagOffset);
            offset += fileLen;

            ok = closedOffset && xmlWriter->StartElement(kTagDisplayName) &&
                 xmlWriter->CData(entry.mDisplayName.ToChar()) && xmlWriter->EndElement(kTagDisplayName) &&
                 xmlWriter->StartElement(kTagDescription) && xmlWriter->CData(entry.mDescription.ToChar()) &&
                 xmlWriter->EndElement(kTagDescription);

            for (const auto &kv : entry.mLocaleTexts) {
                if (!ok) {
                    break;
                }
                ok = xmlWriter->StartElement(kTagLocaleText) && xmlWriter->Attribute(kAttrLanguage, kv.first.ToChar()) &&
                     xmlWriter->CData(kv.second.ToChar()) && xmlWriter->EndElement(kTagLocaleText);
            }

            ok = ok && xmlWriter->EndElement(kTagPackagedFile);
            if (!ok) {
                break;
            }
        }
    }

    return ok && xmlWriter->EndElement(kTagSims2Package);
}

// --- cTSArchiveWriterAdapters ---

cTSArchiveFileInfo *__fastcall cTSArchiveWriterAdapters::ConstructFileInfo(void *memory, void *)
{
    return ::new (memory) cTSArchiveFileInfo();
}

cTSArchiveFileInfo *__fastcall cTSArchiveWriterAdapters::CopyConstructFileInfo(void *memory, void *,
                                                                               const cTSArchiveFileInfo *other)
{
    return ::new (memory) cTSArchiveFileInfo(*other);
}

void __fastcall cTSArchiveWriterAdapters::DestructFileInfo(cTSArchiveFileInfo *self, void *)
{
    self->~cTSArchiveFileInfo();
}

cTSArchiveWriterFileEntry *__fastcall cTSArchiveWriterAdapters::ConstructWriterEntry(void *memory, void *,
                                                                                     const cTSArchiveFileInfo *info)
{
    return ::new (memory) cTSArchiveWriterFileEntry(*info);
}

cTSArchiveWriter *__cdecl cTSArchiveWriterAdapters::Create()
{
    return new cTSArchiveWriter();
}

cTSArchiveWriter *__fastcall cTSArchiveWriterAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSArchiveWriter();
}

void __fastcall cTSArchiveWriterAdapters::Destruct(cTSArchiveWriter *self, void *)
{
    self->cTSArchiveWriter::~cTSArchiveWriter();
}

cTSArchiveWriter *__fastcall cTSArchiveWriterAdapters::DeletingDestruct(cTSArchiveWriter *self, void *, uint32_t flags)
{
    self->cTSArchiveWriter::~cTSArchiveWriter();
    if ((flags & 1u) != 0) {
        ::operator delete(self, sizeof(cTSArchiveWriter));
    }
    return self;
}

bool __fastcall cTSArchiveWriterAdapters::QueryInterface(cTSArchiveWriter *self, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return self->cTSArchiveWriter::QueryInterface(riid, ppv);
}

bool __fastcall cTSArchiveWriterAdapters::SetFileName(cTSArchiveWriter *self, void *, const cIGZString *fileName)
{
    [[msvc::forceinline_calls]] return self->cTSArchiveWriter::SetFileName(*fileName);
}

bool __fastcall cTSArchiveWriterAdapters::SetType(cTSArchiveWriter *self, void *, const cIGZString *type)
{
    [[msvc::forceinline_calls]] return self->cTSArchiveWriter::SetType(*type);
}

bool __fastcall cTSArchiveWriterAdapters::AddFile(cTSArchiveWriter *self, void *, const cIGZString *type,
                                                  const cIGZString *fileName, const uint32_t *guid,
                                                  const cIGZString *version, const cIGZString *description)
{
    [[msvc::forceinline_calls]] return self->cTSArchiveWriter::AddFile(*type, *fileName, guid, *version, *description);
}

bool __fastcall cTSArchiveWriterAdapters::AddFileInfo(cTSArchiveWriter *self, void *, const cTSArchiveFileInfo *info)
{
    [[msvc::forceinline_calls]] return self->cTSArchiveWriter::AddFileInfo(*info);
}

bool __fastcall cTSArchiveWriterAdapters::AddLocaleDescription(cTSArchiveWriter *self, void *, const uint32_t *guid,
                                                               const cIGZString *language, const cIGZString *text)
{
    [[msvc::forceinline_calls]] return self->cTSArchiveWriter::AddLocaleDescription(guid, *language, *text);
}

bool __fastcall cTSArchiveWriterAdapters::AddRequiredPack(cTSArchiveWriter *self, void *, const cIGZString *packName)
{
    [[msvc::forceinline_calls]] return self->cTSArchiveWriter::AddRequiredPack(*packName);
}

bool __fastcall cTSArchiveWriterAdapters::SetGameVersion(cTSArchiveWriter *self, void *, const cIGZString *version)
{
    [[msvc::forceinline_calls]] return self->cTSArchiveWriter::SetGameVersion(*version);
}

bool __fastcall cTSArchiveWriterAdapters::Write(cTSArchiveWriter *self, void *, uint32_t createMode)
{
    [[msvc::forceinline_calls]] return self->cTSArchiveWriter::Write(static_cast<uint8_t>(createMode & 0xffu));
}

bool __fastcall cTSArchiveWriterAdapters::WriteHeader(cTSArchiveWriter *self, void *, cIGZXmlWriter *xmlWriter)
{
    return self->WriteHeader(xmlWriter);
}
