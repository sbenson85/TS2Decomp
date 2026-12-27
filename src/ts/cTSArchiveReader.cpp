#include "ts/cTSArchiveReader.h"

#include "app/AppServices2.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZExpatXmlParser.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/StaticGetters.h"
#include "rz/cRZFileName.h"

#include <cstring>
#include <new>

namespace {

constexpr char kArchiveMagicHeader[] = "Sims2 Packager 1.0";
constexpr uint32_t kArchiveMagicHeaderLen = sizeof(kArchiveMagicHeader) - 1;
constexpr uint32_t kMinHeaderLength = kArchiveMagicHeaderLen + sizeof(uint32_t);
constexpr uint32_t kClsidExpatXmlParser = 0x6b6b01d1;
constexpr uint32_t kDeleteThis = 1u;

// RAII wrapper for cRZFileName::GetFullPath / GetDrivePath which placement-construct into raw memory.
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

cRZString GetFullPathCopy(cRZFileName &fileName)
{
    PlacementRZString buf;
    fileName.GetFullPath(buf.Raw());
    buf.MarkConstructed();
    return buf.Get();
}

cRZString GetDrivePathCopy(cRZFileName &fileName)
{
    PlacementRZString buf;
    fileName.GetDrivePath(buf.Raw());
    buf.MarkConstructed();
    return buf.Get();
}

} // namespace

// --- Direct EA helpers ---

cRZString GetArchiveFileBaseName(const cTSArchiveFileInfo &info)
{
    cRZFileName parsed(info.mFileName);
    return *parsed.GetName();
}

bool ArchiveFileHasGuid(const cTSArchiveFileInfo &info)
{
    return (info.mGuid[0] | info.mGuid[1] | info.mGuid[2] | info.mGuid[3]) != 0;
}

bool AttachArchiveXmlHandler(cTSArchiveXMLHandler *handler, cIGZExpatXmlParser *parser)
{
    if (parser == nullptr) {
        return false;
    }
    return parser->SetContentHandler(static_cast<cIGZExpatContentHandler *>(handler)) &&
           parser->SetExternalEntityReferenceHandler(
               static_cast<cIGZExpatExternalEntityReferenceHandler *>(handler)) &&
           parser->SetDtdHandler(static_cast<cIGZExpatDtdHandler *>(handler)) &&
           parser->SetCommentHandler(static_cast<cIGZExpatCommentHandler *>(handler)) &&
           parser->SetDefaultHandler(static_cast<cIGZExpatDefaultHandler *>(handler)) &&
           parser->SetProcessingInstructionHandler(
               static_cast<cIGZExpatProcessingInstructionHandler *>(handler));
}

bool SetArchiveXmlHandlerLanguage(cTSArchiveXMLHandler *handler, const cRZString &language)
{
    if (&handler->mLanguage.mString != &language.mString) {
        handler->mLanguage.mString = language.mString;
    }
    return !handler->mLanguage.mString.empty();
}

// --- cTSArchiveReader ---

cTSArchiveReader::cTSArchiveReader()
    : mRefCount(0), mHeaderRead(false), mHeaderLength(0), mCodeVersion(0), mArchiveVersion(0)
{
}

cTSArchiveReader::~cTSArchiveReader()
{
    if (mFile.IsOpen()) {
        mFile.Close();
    }
}

bool cTSArchiveReader::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cRZString::kGZIID_cIGZUnknown && riid != cITSArchiveReader::kIid) {
        return false;
    }
    *ppv = this;
    AddRef();
    return true;
}

uint32_t cTSArchiveReader::AddRef()
{
    return ++mRefCount;
}

uint32_t cTSArchiveReader::Release()
{
    if (mRefCount > 1) {
        return --mRefCount;
    }
    delete this;
    return 0;
}

bool cTSArchiveReader::SetFileName(const cIGZString &fileName)
{
    const uint32_t len = fileName.Strlen();
    const char *data = fileName.Data();
    cRZString newPath(data, len);
    if (mFilePath.mString != newPath.mString) {
        mHeaderRead = false;
    }
    mFilePath.mString = newPath.mString;
    mFile.SetPath(mFilePath);
    return !mFilePath.mString.empty();
}

const cIGZString *cTSArchiveReader::GetFileName()
{
    return &mFilePath;
}

bool cTSArchiveReader::SetLanguage(const cRZString &language)
{
    if (&mLanguage.mString != &language.mString) {
        mLanguage.mString = language.mString;
    }
    return !mLanguage.mString.empty();
}

const cIGZString *cTSArchiveReader::GetType()
{
    return &mArchiveType;
}

bool cTSArchiveReader::GetFileCount(uint32_t &outCount)
{
    if (!ReadHeader()) {
        return false;
    }
    outCount = static_cast<uint32_t>(mFiles.size());
    return true;
}

bool cTSArchiveReader::GetFileDetails(uint32_t index, cIGZString &fileName, uint32_t &length, cIGZString &type,
                                      cIGZString &description, bool &hasGuid, uint32_t *guid, cIGZString &version)
{
    if (!ReadHeader() || index >= mFiles.size()) {
        return false;
    }
    const cTSArchiveReaderFileEntry &entry = mFiles[index];
    cRZString baseName = GetArchiveFileBaseName(entry);
    fileName = baseName;
    length = entry.mLength;
    type = entry.mType;
    description = entry.mDescription;
    hasGuid = ArchiveFileHasGuid(entry);
    std::memcpy(guid, entry.mGuid, sizeof(entry.mGuid));
    version = entry.mVersion;
    return true;
}

bool cTSArchiveReader::GetFileInfo(uint32_t index, cTSArchiveFileInfo &outInfo)
{
    if (!ReadHeader() || index >= mFiles.size()) {
        return false;
    }
    outInfo = mFiles[index];
    return true;
}

bool cTSArchiveReader::GetRequiredPackCount(uint32_t &outCount)
{
    if (!ReadHeader()) {
        return false;
    }
    outCount = static_cast<uint32_t>(mRequiredPacks.size());
    return true;
}

bool cTSArchiveReader::GetRequiredPack(uint32_t index, cIGZString &outPack)
{
    if (!ReadHeader() || index >= mRequiredPacks.size()) {
        return false;
    }
    outPack.Copy(mRequiredPacks[index]);
    return true;
}

bool cTSArchiveReader::GetGameVersionCount(uint32_t &outCount)
{
    if (!ReadHeader()) {
        return false;
    }
    outCount = static_cast<uint32_t>(mGameVersions.size());
    return true;
}

bool cTSArchiveReader::GetGameVersion(uint32_t index, cIGZString &outVersion)
{
    if (!ReadHeader() || index >= mGameVersions.size()) {
        return false;
    }
    outVersion.Copy(mGameVersions[index]);
    return true;
}

uint32_t cTSArchiveReader::GetCodeVersion()
{
    if (!ReadHeader()) {
        return 0;
    }
    return mCodeVersion;
}

uint32_t cTSArchiveReader::GetArchiveVersion()
{
    if (!ReadHeader()) {
        return 0;
    }
    return mArchiveVersion;
}

bool cTSArchiveReader::SetDestinationDirectory(const cIGZString &fileType, const cIGZString &directory)
{
    const uint32_t dirLen = directory.Strlen();
    const char *dirData = directory.Data();
    cRZFileName parsedDir(cRZString(dirData, dirLen));

    cRZString fullDirPath = GetFullPathCopy(parsedDir);
    if (!as2::DirectoryExists(&fullDirPath) || fileType.Strlen() == 0) {
        return false;
    }

    cRZString drivePath = GetDrivePathCopy(parsedDir);

    const uint32_t typeLen = fileType.Strlen();
    const char *typeData = fileType.Data();
    cRZString typeKey(typeData, typeLen);
    mDestinationDirs.emplace(typeKey, drivePath);
    return true;
}

bool cTSArchiveReader::ExtractAllFiles()
{
    if (!ReadHeader()) {
        return false;
    }

    for (const cTSArchiveReaderFileEntry &entry : mFiles) {
        if (mDestinationDirs.find(entry.mType) == mDestinationDirs.end()) {
            return false;
        }
    }

    bool ok = true;
    for (uint32_t i = 0; i < mFiles.size() && ok; ++i) {
        auto it = mDestinationDirs.find(mFiles[i].mType);
        cRZFileName outPath(it->second);
        cRZString baseName = GetArchiveFileBaseName(mFiles[i]);
        outPath.SetFileName(&baseName, false);

        cRZString fullOutPath = GetFullPathCopy(outPath);
        ok = ExtractFileToPath(i, fullOutPath);
    }
    // ORIGINAL-BUG (0xcca330): closes mFile while leaving mHeaderRead == true, so a subsequent
    // ExtractFile or WriteHeaderToFile skips ReadHeader and fails seeking/reading the closed handle.
    mFile.Close();
    return ok;
}

bool cTSArchiveReader::ExtractFile(uint32_t index, const cIGZString &destPath)
{
    if (!ReadHeader() || index >= mFiles.size()) {
        return false;
    }

    const uint32_t len = destPath.Strlen();
    const char *data = destPath.Data();
    cRZFileName outPath(cRZString(data, len));

    if (!outPath.IsAbsoluteFile()) {
        cRZString baseName = GetArchiveFileBaseName(mFiles[index]);
        outPath.SetFileName(&baseName, false);
    }

    cRZString fullOutPath = GetFullPathCopy(outPath);
    return ExtractFileToPath(index, fullOutPath);
}

bool cTSArchiveReader::WriteHeaderToFile(const cIGZString &destPath)
{
    if (!ReadHeader()) {
        return false;
    }

    bool ok = false;
    cRZFile outFile(destPath);
    if (outFile.Open(2, 1, 1)) {
        // Note: if ExtractAllFiles previously closed mFile while leaving mHeaderRead == true
        // (see ORIGINAL-BUG at 0xcca330), ReadHeader above is a no-op and Read below fails.
        mFile.Seek(0, 0);
        mReadBuffer.resize(mHeaderLength);
        if (mFile.Read(mReadBuffer.data(), mHeaderLength) && outFile.Write(mReadBuffer.data(), mHeaderLength)) {
            ok = true;
        }
        outFile.Close();
    }
    return ok;
}

bool cTSArchiveReader::ReadHeader()
{
    if (mHeaderRead) {
        return true;
    }

    mFiles.clear();
    if (!mFile.IsOpen() && !mFile.Open(1, 2, 1)) {
        mHeaderRead = false;
        return false;
    }

    bool ok = false;
    std::vector<char> magicBuf(kArchiveMagicHeaderLen);
    mFile.Seek(0, 0);
    if (mFile.Read(magicBuf.data(), kArchiveMagicHeaderLen) &&
        std::memcmp(magicBuf.data(), kArchiveMagicHeader, kArchiveMagicHeaderLen) == 0 &&
        mFile.Read(&mHeaderLength, sizeof(mHeaderLength))) {
        // ORIGINAL-BUG (0xccb300): original subtracts kArchiveMagicHeaderLen + 4 unchecked,
        // underflowing to ~4 GB and throwing out of the COM call when mHeaderLength < 22.
        if (mHeaderLength < kMinHeaderLength) {
            mFile.Close();
            mHeaderRead = false;
            return false;
        }
        const uint32_t xmlLen = mHeaderLength - kMinHeaderLength;
        std::vector<char> xmlBuf(xmlLen);
        if (mFile.Read(xmlBuf.data(), xmlLen)) {
            cRZAutoRefCount<cTSArchiveXMLHandler> handler(new cTSArchiveXMLHandler(
                &mFiles, &mRequiredPacks, &mGameVersions, &mArchiveType, &mCodeVersion, &mArchiveVersion));
            cRZAutoRefCount<cIGZExpatXmlParser> parser;
            GZCOM()->GetClassObject(kClsidExpatXmlParser, cIGZExpatXmlParser::kIid, parser.AsPPVoid());
            AttachArchiveXmlHandler(handler.Get(), parser.Get());
            SetArchiveXmlHandlerLanguage(handler.Get(), mLanguage);
            if (parser->Parse(xmlBuf.data(), xmlLen, true) && !mFiles.empty()) {
                ok = true;
            }
        }
    }

    mHeaderRead = ok;
    return ok;
}

bool cTSArchiveReader::ExtractFileToPath(uint32_t index, const cIGZString &destPath)
{
    if (cRZFile::PathExists(destPath)) {
        return true;
    }

    bool ok = false;
    cRZFile outFile(destPath);
    if (outFile.Open(2, 1, 1)) {
        // Unchecked index matches original 0xcca220; internal callers bounds-check index first.
        const cTSArchiveReaderFileEntry &entry = mFiles[index];
        mReadBuffer.resize(entry.mLength);
        mFile.Seek(static_cast<int32_t>(mHeaderLength + entry.mOffset), 0);
        if (mFile.Read(mReadBuffer.data(), entry.mLength) && outFile.Write(mReadBuffer.data(), entry.mLength)) {
            ok = true;
        }
        outFile.Close();
    }
    return ok;
}

// --- cTSArchiveReaderAdapters ---

cTSArchiveReader *__cdecl cTSArchiveReaderAdapters::Create()
{
    return new cTSArchiveReader();
}

cTSArchiveReader *__fastcall cTSArchiveReaderAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSArchiveReader();
}

void __fastcall cTSArchiveReaderAdapters::Destruct(cTSArchiveReader *self, void *)
{
    self->cTSArchiveReader::~cTSArchiveReader();
}

cTSArchiveReader *__fastcall cTSArchiveReaderAdapters::DeletingDestruct(cTSArchiveReader *self, void *, uint32_t flags)
{
    self->cTSArchiveReader::~cTSArchiveReader();
    if ((flags & kDeleteThis) != 0) {
        ::operator delete(self, sizeof(cTSArchiveReader));
    }
    return self;
}

bool __fastcall cTSArchiveReaderAdapters::QueryInterface(cTSArchiveReader *self, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return self->cTSArchiveReader::QueryInterface(riid, ppv);
}

uint32_t __fastcall cTSArchiveReaderAdapters::Release(cTSArchiveReader *self, void *)
{
    [[msvc::forceinline_calls]] return self->cTSArchiveReader::Release();
}

bool __fastcall cTSArchiveReaderAdapters::SetFileName(cTSArchiveReader *self, void *, const cIGZString *fileName)
{
    [[msvc::forceinline_calls]] return self->cTSArchiveReader::SetFileName(*fileName);
}

bool __fastcall cTSArchiveReaderAdapters::SetLanguage(cTSArchiveReader *self, void *, const cRZString *language)
{
    [[msvc::forceinline_calls]] return self->cTSArchiveReader::SetLanguage(*language);
}

bool __fastcall cTSArchiveReaderAdapters::GetFileCount(cTSArchiveReader *self, void *, uint32_t *outCount)
{
    [[msvc::forceinline_calls]] return self->cTSArchiveReader::GetFileCount(*outCount);
}

bool __fastcall cTSArchiveReaderAdapters::GetFileDetails(cTSArchiveReader *self, void *, uint32_t index,
                                                         cIGZString *fileName, uint32_t *length, cIGZString *type,
                                                         cIGZString *description, bool *hasGuid, uint32_t *guid,
                                                         cIGZString *version)
{
    [[msvc::forceinline_calls]] return self->cTSArchiveReader::GetFileDetails(index, *fileName, *length, *type,
                                                                              *description, *hasGuid, guid, *version);
}

bool __fastcall cTSArchiveReaderAdapters::GetFileInfo(cTSArchiveReader *self, void *, uint32_t index,
                                                      cTSArchiveFileInfo *outInfo)
{
    [[msvc::forceinline_calls]] return self->cTSArchiveReader::GetFileInfo(index, *outInfo);
}

bool __fastcall cTSArchiveReaderAdapters::GetRequiredPackCount(cTSArchiveReader *self, void *, uint32_t *outCount)
{
    [[msvc::forceinline_calls]] return self->cTSArchiveReader::GetRequiredPackCount(*outCount);
}

bool __fastcall cTSArchiveReaderAdapters::GetRequiredPack(cTSArchiveReader *self, void *, uint32_t index,
                                                          cIGZString *outPack)
{
    [[msvc::forceinline_calls]] return self->cTSArchiveReader::GetRequiredPack(index, *outPack);
}

bool __fastcall cTSArchiveReaderAdapters::GetGameVersionCount(cTSArchiveReader *self, void *, uint32_t *outCount)
{
    [[msvc::forceinline_calls]] return self->cTSArchiveReader::GetGameVersionCount(*outCount);
}

bool __fastcall cTSArchiveReaderAdapters::GetGameVersion(cTSArchiveReader *self, void *, uint32_t index,
                                                         cIGZString *outVersion)
{
    [[msvc::forceinline_calls]] return self->cTSArchiveReader::GetGameVersion(index, *outVersion);
}

uint32_t __fastcall cTSArchiveReaderAdapters::GetCodeVersion(cTSArchiveReader *self, void *)
{
    [[msvc::forceinline_calls]] return self->cTSArchiveReader::GetCodeVersion();
}

uint32_t __fastcall cTSArchiveReaderAdapters::GetArchiveVersion(cTSArchiveReader *self, void *)
{
    [[msvc::forceinline_calls]] return self->cTSArchiveReader::GetArchiveVersion();
}

bool __fastcall cTSArchiveReaderAdapters::SetDestinationDirectory(cTSArchiveReader *self, void *,
                                                                  const cIGZString *fileType,
                                                                  const cIGZString *directory)
{
    [[msvc::forceinline_calls]] return self->cTSArchiveReader::SetDestinationDirectory(*fileType, *directory);
}

bool __fastcall cTSArchiveReaderAdapters::ExtractAllFiles(cTSArchiveReader *self, void *)
{
    [[msvc::forceinline_calls]] return self->cTSArchiveReader::ExtractAllFiles();
}

bool __fastcall cTSArchiveReaderAdapters::ExtractFile(cTSArchiveReader *self, void *, uint32_t index,
                                                      const cIGZString *destPath)
{
    [[msvc::forceinline_calls]] return self->cTSArchiveReader::ExtractFile(index, *destPath);
}

bool __fastcall cTSArchiveReaderAdapters::WriteHeaderToFile(cTSArchiveReader *self, void *, const cIGZString *destPath)
{
    [[msvc::forceinline_calls]] return self->cTSArchiveReader::WriteHeaderToFile(*destPath);
}

bool __fastcall cTSArchiveReaderAdapters::ReadHeader(cTSArchiveReader *self, void *)
{
    return self->ReadHeader();
}

bool __fastcall cTSArchiveReaderAdapters::ExtractFileToPath(cTSArchiveReader *self, void *, uint32_t index,
                                                            const cIGZString *destPath)
{
    return self->ExtractFileToPath(index, *destPath);
}

cRZString *__fastcall cTSArchiveReaderAdapters::GetFileBaseName(const cTSArchiveFileInfo *self, void *, void *outMemory)
{
    return ::new (outMemory) cRZString(GetArchiveFileBaseName(*self));
}

bool __fastcall cTSArchiveReaderAdapters::FileHasGuid(const cTSArchiveFileInfo *self, void *)
{
    return ArchiveFileHasGuid(*self);
}

bool __fastcall cTSArchiveReaderAdapters::AttachXmlHandler(cTSArchiveXMLHandler *self, void *,
                                                           cIGZExpatXmlParser *parser)
{
    return AttachArchiveXmlHandler(self, parser);
}

bool __fastcall cTSArchiveReaderAdapters::SetXmlHandlerLanguage(cTSArchiveXMLHandler *self, void *,
                                                                const cRZString *language)
{
    return SetArchiveXmlHandlerLanguage(self, *language);
}
