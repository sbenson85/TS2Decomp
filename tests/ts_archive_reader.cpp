// Differential tests for src/ts/cTSArchiveReader.* (standalone shape).
//
// Covers every own virtual slot on cTSArchiveReader (0xeb9084, slots 0-20 including folded AddRef 0x148fb0,
// GetFileName 0x142840, and GetType 0x23eec0), creator 0xcca700, constructor 0xcc8920, destructor 0xcc98a0,
// deleting destructor 0xcc9d20, ReadHeader 0xccb300, ExtractFileToPath 0xcca220, GetArchiveFileBaseName 0xcca800,
// ArchiveFileHasGuid 0xccb2b0, AttachArchiveXmlHandler 0xccb930, SetArchiveXmlHandlerLanguage 0xccc2a0, and
// trap-vtable adapter tests proving no adapter dispatches virtually.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "vt_pairs.h"
#include "app/AppServices2.h"
#include "game/game.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZExpatXmlParser.h"
#include "rz/StaticGetters.h"
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "rz/cRZString.h"
#include "ts/cTSArchiveReader.h"
#include "ts/cTSArchiveWriter.h"
#include "ts/cTSArchiveXMLHandler.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>
#include <windows.h>

namespace {

// Original RVAs
constexpr uint32_t kGameNew = 0x824632;
constexpr uint32_t kGameSizedDelete = 0x824624;
constexpr uint32_t kGameAtoi = 0x830972;
constexpr uint32_t kGameGZCOM = 0x1ae18d;
constexpr uint32_t kGameMagicString = 0x11079a0;
constexpr uint32_t kIatFindFirstFileA = 0xd9a1f8;
constexpr uint32_t kIatFindClose = 0xd9a1f4;

constexpr uint32_t kReaderCreate = 0xcca700;
constexpr uint32_t kReaderCtor = 0xcc8920;
constexpr uint32_t kReaderDtor = 0xcc98a0;
constexpr uint32_t kReaderDeletingDtor = 0xcc9d20;
constexpr uint32_t kReaderQueryInterface = 0xccb5f0;
constexpr uint32_t kReaderRelease = 0xccb9e0;
constexpr uint32_t kReaderSetFileName = 0xccbee0;
constexpr uint32_t kReaderSetLanguage = 0xccc270;
constexpr uint32_t kReaderGetFileCount = 0xcca8b0;
constexpr uint32_t kReaderGetFileDetails = 0xccaa00;
constexpr uint32_t kReaderGetFileInfo = 0xcca8f0;
constexpr uint32_t kReaderGetRequiredPackCount = 0xccab60;
constexpr uint32_t kReaderGetRequiredPack = 0xccab90;
constexpr uint32_t kReaderGetGameVersionCount = 0xccabe0;
constexpr uint32_t kReaderGetGameVersion = 0xccac10;
constexpr uint32_t kReaderGetCodeVersion = 0xccab40;
constexpr uint32_t kReaderGetArchiveVersion = 0xcca7e0;
constexpr uint32_t kReaderSetDestDir = 0xccb6e0;
constexpr uint32_t kReaderExtractAll = 0xcca330;
constexpr uint32_t kReaderExtractFile = 0xcca590;
constexpr uint32_t kReaderWriteHeaderToFile = 0xccbe00;
constexpr uint32_t kReaderReadHeader = 0xccb300;
constexpr uint32_t kReaderExtractFileToPath = 0xcca220;
constexpr uint32_t kFileBaseName = 0xcca800;
constexpr uint32_t kFileHasGuid = 0xccb2b0;
constexpr uint32_t kAttachXmlHandler = 0xccb930;
constexpr uint32_t kSetXmlHandlerLang = 0xccc2a0;

// Verified callees redirected in the unhooked image so Win32/CRT imports don't trap
constexpr uint32_t kRZFileDefaultCtor = 0x1c0d1d;
constexpr uint32_t kRZFilePathCtor = 0x1c0c07;
constexpr uint32_t kRZFileDtor = 0x1c0e6d;
constexpr uint32_t kRZFilePathExists = 0x1c1242;
constexpr uint32_t kRZFileOpen = 0x1c285d;
constexpr uint32_t kRZFileClose = 0x1c0faa;
constexpr uint32_t kRZFileRead = 0x1c2c6e;
constexpr uint32_t kRZFileWrite = 0x1c3bec;
constexpr uint32_t kRZFileNameCtor = 0x1c7ef4;
constexpr uint32_t kRZFileNameDtor = 0x1c0eb2;
constexpr uint32_t kRZFileNameGetFull = 0x1c882a;
constexpr uint32_t kRZFileNameGetDrive = 0x1c87c7;
constexpr uint32_t kRZFileNameSetFile = 0x1c8b5f;
constexpr uint32_t kRZFileNameIsAbsFile = 0x1c8936;
constexpr uint32_t kDirectoryExists = 0x1c4f94;
constexpr uint32_t kXmlHandlerCtor = 0xcc8bd0;
constexpr uint32_t kFileInfoDtor = 0xcc9700;

// ---- heap & CRT patches ----

void *gWatchedFree = nullptr;
size_t gWatchedFreeSize = 0;
DWORD gWatchThread = 0;

void *__cdecl GameNew(size_t n) { return ::operator new(n); }

void __cdecl GameSizedDelete(void *p, size_t n)
{
    if (p != nullptr && p == gWatchedFree && GetCurrentThreadId() == gWatchThread) {
        gWatchedFreeSize = n;
        gWatchedFree = nullptr;
    }
    std::free(p);
}

int __cdecl GameAtoi(const char *s) { return std::atoi(s); }

struct HeapScope {
    shape::CodePatch gameNew{kGameNew, reinterpret_cast<const void *>(&GameNew)};
    shape::CodePatch gameDel{kGameSizedDelete, reinterpret_cast<const void *>(&GameSizedDelete)};
    shape::CodePatch oursDel{reinterpret_cast<void *>(static_cast<void (*)(void *, size_t)>(&::operator delete)),
                             reinterpret_cast<const void *>(&GameSizedDelete)};
    shape::CodePatch atoiPatch{kGameAtoi, reinterpret_cast<const void *>(&GameAtoi)};
    HeapScope() { gWatchThread = GetCurrentThreadId(); }
    ~HeapScope() { gWatchedFree = nullptr; }
};

// Wrappers for verified cRZFile / cRZFileName / DirectoryExists callees so the original image uses our Win32 imports.
cRZFile *__fastcall WrapFileDefaultCtor(void *mem, void *) { return ::new (mem) cRZFile(); }
cRZFile *__fastcall WrapFilePathCtor(void *mem, void *, const cIGZString *path) { return ::new (mem) cRZFile(*path); }
void __fastcall WrapFileDtor(cRZFile *f, void *) { f->cRZFile::~cRZFile(); }
bool __cdecl WrapPathExists(const cIGZString *path) { return cRZFile::PathExists(*path); }
bool __fastcall WrapFileOpen(cRZFile *f, void *, uint32_t a, uint32_t c, uint32_t s) { return f->cRZFile::Open(a, c, s); }
bool __fastcall WrapFileClose(cRZFile *f, void *) { return f->cRZFile::Close(); }
bool __fastcall WrapFileRead(cRZFile *f, void *, void *dst, uint32_t n) { return f->cRZFile::Read(dst, n); }
bool __fastcall WrapFileWrite(cRZFile *f, void *, const void *src, uint32_t n) { return f->cRZFile::Write(src, n); }
cRZFileName *__fastcall WrapFileNameCtor(void *mem, void *, const cRZString *p) { return ::new (mem) cRZFileName(*p); }
void __fastcall WrapFileNameDtor(cRZFileName *fn, void *) { fn->~cRZFileName(); }
cRZString *__fastcall WrapFileNameGetFull(cRZFileName *fn, void *, cRZString *o) { return fn->GetFullPath(o); }
cRZString *__fastcall WrapFileNameGetDrive(cRZFileName *fn, void *, cRZString *o) { return fn->GetDrivePath(o); }
bool __fastcall WrapFileNameSetFile(cRZFileName *fn, void *, const cRZString *s, bool p) { return fn->SetFileName(s, p); }
bool __fastcall WrapFileNameIsAbsFile(cRZFileName *fn, void *) { return fn->IsAbsoluteFile(); }
bool __cdecl WrapDirectoryExists(cRZString *path) { return as2::DirectoryExists(path); }

struct ReaderCalleePatches {
    shape::CodePatch p1{kRZFileDefaultCtor, reinterpret_cast<const void *>(&WrapFileDefaultCtor)};
    shape::CodePatch p2{kRZFilePathCtor, reinterpret_cast<const void *>(&WrapFilePathCtor)};
    shape::CodePatch p3{kRZFileDtor, reinterpret_cast<const void *>(&WrapFileDtor)};
    shape::CodePatch p4{kRZFilePathExists, reinterpret_cast<const void *>(&WrapPathExists)};
    shape::CodePatch p5{kRZFileOpen, reinterpret_cast<const void *>(&WrapFileOpen)};
    shape::CodePatch p6{kRZFileClose, reinterpret_cast<const void *>(&WrapFileClose)};
    shape::CodePatch p7{kRZFileRead, reinterpret_cast<const void *>(&WrapFileRead)};
    shape::CodePatch p8{kRZFileWrite, reinterpret_cast<const void *>(&WrapFileWrite)};
    shape::CodePatch p9{kRZFileNameCtor, reinterpret_cast<const void *>(&WrapFileNameCtor)};
    shape::CodePatch p10{kRZFileNameDtor, reinterpret_cast<const void *>(&WrapFileNameDtor)};
    shape::CodePatch p11{kRZFileNameGetFull, reinterpret_cast<const void *>(&WrapFileNameGetFull)};
    shape::CodePatch p12{kRZFileNameGetDrive, reinterpret_cast<const void *>(&WrapFileNameGetDrive)};
    shape::CodePatch p13{kRZFileNameSetFile, reinterpret_cast<const void *>(&WrapFileNameSetFile)};
    shape::CodePatch p14{kRZFileNameIsAbsFile, reinterpret_cast<const void *>(&WrapFileNameIsAbsFile)};
    shape::CodePatch p15{kDirectoryExists, reinterpret_cast<const void *>(&WrapDirectoryExists)};
    shape::CodePatch p16{kXmlHandlerCtor, reinterpret_cast<const void *>(&cTSArchiveXMLHandlerAdapters::Construct)};
    shape::CodePatch p17{kFileInfoDtor, reinterpret_cast<const void *>(&cTSArchiveWriterAdapters::DestructFileInfo)};

    void **mSlotFirst = nullptr;
    void **mSlotClose = nullptr;
    void *mSavedFindFirst = nullptr;
    void *mSavedFindClose = nullptr;

    ReaderCalleePatches()
    {
        mSlotFirst = GameAddress<void *>(kIatFindFirstFileA);
        mSlotClose = GameAddress<void *>(kIatFindClose);
        DWORD old1 = 0, old2 = 0;
        VirtualProtect(mSlotFirst, sizeof(void *), PAGE_READWRITE, &old1);
        VirtualProtect(mSlotClose, sizeof(void *), PAGE_READWRITE, &old2);
        mSavedFindFirst = *mSlotFirst;
        mSavedFindClose = *mSlotClose;
        *mSlotFirst = reinterpret_cast<void *>(&FindFirstFileA);
        *mSlotClose = reinterpret_cast<void *>(&FindClose);
    }

    ~ReaderCalleePatches()
    {
        *mSlotFirst = mSavedFindFirst;
        *mSlotClose = mSavedFindClose;
    }
};

// Initializes the static cRZString at 0x11079a0 ("Sims2 Packager 1.0") for the unhooked original ReadHeader.
struct MagicStringScope {
    uint8_t mSaved[sizeof(cRZString)];

    MagicStringScope()
    {
        auto *slot = GameAddress<cRZString>(kGameMagicString);
        std::memcpy(mSaved, slot, sizeof(mSaved));
        ::new (slot) cRZString("Sims2 Packager 1.0");
    }

    ~MagicStringScope()
    {
        auto *slot = GameAddress<cRZString>(kGameMagicString);
        slot->~cRZString();
        std::memcpy(slot, mSaved, sizeof(mSaved));
    }
};

// RAII temp directory for real file tests (cleaned up on destruction).
struct TempDir {
    std::string mPath;
    std::vector<std::string> mFiles;
    std::vector<std::string> mSubDirs;

    TempDir()
    {
        static uint32_t sSeq = 0;
        std::wstring leaf = L"ts2_arch_rd_" + std::to_wstring(GetCurrentProcessId()) + L"_" +
                            std::to_wstring(GetTickCount()) + L"_" + std::to_wstring(++sSeq);
        std::wstring wpath = difftest::SandboxPath(leaf);
        CreateDirectoryW(wpath.c_str(), nullptr);
        const int n = WideCharToMultiByte(CP_UTF8, 0, wpath.c_str(), -1, nullptr, 0, nullptr, nullptr);
        mPath.resize(n > 0 ? static_cast<size_t>(n - 1) : 0);
        if (n > 1) {
            WideCharToMultiByte(CP_UTF8, 0, wpath.c_str(), -1, mPath.data(), n, nullptr, nullptr);
        }
    }

    std::string MakeSubDir(const std::string &name)
    {
        std::string full = mPath + "\\" + name;
        CreateDirectoryA(full.c_str(), nullptr);
        mSubDirs.push_back(full);
        return full;
    }

    std::string MakeFile(const std::string &name, const std::string &content)
    {
        std::string full = mPath + "\\" + name;
        std::ofstream f(full, std::ios::binary | std::ios::trunc);
        f.write(content.data(), static_cast<std::streamsize>(content.size()));
        f.close();
        mFiles.push_back(full);
        return full;
    }

    std::string TrackPath(const std::string &full)
    {
        mFiles.push_back(full);
        return full;
    }

    std::string Path(const std::string &name) { return TrackPath(mPath + "\\" + name); }

    ~TempDir()
    {
        for (const auto &p : mFiles) {
            DeleteFileA(p.c_str());
        }
        for (auto it = mSubDirs.rbegin(); it != mSubDirs.rend(); ++it) {
            RemoveDirectoryA(it->c_str());
        }
        RemoveDirectoryA(mPath.c_str());
    }
};

std::string ReadAllBytes(const std::string &path)
{
    std::ifstream f(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}

// ---- Lightweight XML parser fake driving cIGZExpatContentHandler ----

class FakeExpatXmlParser : public cIGZExpatXmlParser {
public:
    uint32_t mRefCount = 0;
    int mFailSetAt = -1;
    int mSetCalls = 0;
    bool mFailParse = false;
    cIGZExpatContentHandler *mContent = nullptr;
    cIGZExpatExternalEntityReferenceHandler *mExtEntity = nullptr;
    cIGZExpatDtdHandler *mDtd = nullptr;
    cIGZExpatCommentHandler *mComment = nullptr;
    cIGZExpatDefaultHandler *mDefault = nullptr;
    cIGZExpatProcessingInstructionHandler *mPI = nullptr;

    std::string mLastParsed;
    bool mLastIsFinal = false;

    bool QueryInterface(uint32_t riid, void **ppv) override
    {
        if (riid != 1 && riid != cIGZExpatXmlParser::kIid) return false;
        *ppv = this;
        AddRef();
        return true;
    }
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override
    {
        if (--mRefCount == 0) {
            delete this;
            return 0;
        }
        return mRefCount;
    }

    // Minimal recursive XML driver for Sims2Package manifests: handles <Tag attr="val">, </Tag>, <![CDATA[...]]>, and text.
    bool Parse(const char *data, uint32_t length, bool isFinal) override
    {
        mLastParsed.assign(data ? data : "", data ? length : 0);
        mLastIsFinal = isFinal;
        if (mFailParse) return false;
        if (!mContent) return true;

        size_t pos = 0;
        const size_t n = mLastParsed.size();
        while (pos < n) {
            if (mLastParsed[pos] == '<') {
                if (pos + 9 <= n && mLastParsed.compare(pos, 9, "<![CDATA[") == 0) {
                    size_t end = mLastParsed.find("]]>", pos + 9);
                    if (end == std::string::npos) return false;
                    mContent->StartCdataSection();
                    mContent->CharacterData(mLastParsed.data() + pos + 9, static_cast<uint32_t>(end - (pos + 9)));
                    mContent->EndCdataSection();
                    pos = end + 3;
                } else if (pos + 2 <= n && mLastParsed[pos + 1] == '?') {
                    size_t end = mLastParsed.find("?>", pos + 2);
                    if (end == std::string::npos) return false;
                    pos = end + 2;
                } else if (pos + 2 <= n && mLastParsed[pos + 1] == '/') {
                    size_t end = mLastParsed.find('>', pos + 2);
                    if (end == std::string::npos) return false;
                    std::string tag = mLastParsed.substr(pos + 2, end - (pos + 2));
                    mContent->EndElement(tag.c_str());
                    pos = end + 1;
                } else {
                    size_t end = mLastParsed.find('>', pos + 1);
                    if (end == std::string::npos) return false;
                    std::string inside = mLastParsed.substr(pos + 1, end - (pos + 1));
                    bool selfClose = !inside.empty() && inside.back() == '/';
                    if (selfClose) inside.pop_back();

                    size_t sp = inside.find(' ');
                    std::string tag = (sp == std::string::npos) ? inside : inside.substr(0, sp);
                    std::vector<std::string> attrStorage;
                    if (sp != std::string::npos) {
                        size_t p = sp + 1;
                        while (p < inside.size()) {
                            while (p < inside.size() && inside[p] == ' ') ++p;
                            size_t eq = inside.find('=', p);
                            if (eq == std::string::npos) break;
                            std::string k = inside.substr(p, eq - p);
                            size_t q1 = inside.find('"', eq + 1);
                            if (q1 == std::string::npos) break;
                            size_t q2 = inside.find('"', q1 + 1);
                            if (q2 == std::string::npos) break;
                            std::string v = inside.substr(q1 + 1, q2 - (q1 + 1));
                            attrStorage.push_back(k);
                            attrStorage.push_back(v);
                            p = q2 + 1;
                        }
                    }
                    std::vector<const char *> attrPtrs;
                    for (const auto &s : attrStorage) attrPtrs.push_back(s.c_str());
                    attrPtrs.push_back(nullptr);
                    mContent->StartElement(tag.c_str(), attrPtrs.data(), static_cast<uint32_t>(attrStorage.size()),
                                           static_cast<uint32_t>(attrStorage.size()));
                    if (selfClose) mContent->EndElement(tag.c_str());
                    pos = end + 1;
                }
            } else {
                size_t next = mLastParsed.find('<', pos);
                if (next == std::string::npos) next = n;
                if (next > pos) {
                    mContent->CharacterData(mLastParsed.data() + pos, static_cast<uint32_t>(next - pos));
                }
                pos = next;
            }
        }
        return true;
    }

    void *GetBuffer(uint32_t) override { return nullptr; }
    bool ParseBuffer(uint32_t, bool) override { return false; }
    bool SetEncoding(const cIGZString &) override { return true; }
    bool SetIgnoreNamespaces(bool) override { return true; }
    bool SetContentHandler(cIGZExpatContentHandler *h) override
    {
        if (mSetCalls++ == mFailSetAt) return false;
        mContent = h;
        return true;
    }
    bool SetExternalEntityReferenceHandler(cIGZExpatExternalEntityReferenceHandler *h) override
    {
        if (mSetCalls++ == mFailSetAt) return false;
        mExtEntity = h;
        return true;
    }
    bool SetDtdHandler(cIGZExpatDtdHandler *h) override
    {
        if (mSetCalls++ == mFailSetAt) return false;
        mDtd = h;
        return true;
    }
    bool SetCommentHandler(cIGZExpatCommentHandler *h) override
    {
        if (mSetCalls++ == mFailSetAt) return false;
        mComment = h;
        return true;
    }
    bool SetDefaultHandler(cIGZExpatDefaultHandler *h) override
    {
        if (mSetCalls++ == mFailSetAt) return false;
        mDefault = h;
        return true;
    }
    bool SetProcessingInstructionHandler(cIGZExpatProcessingInstructionHandler *h) override
    {
        if (mSetCalls++ == mFailSetAt) return false;
        mPI = h;
        return true;
    }
    void PushHandlers(const char *) override {}
    void PopHandlers() override {}
    uint32_t GetErrorCode() override { return kErrorNone; }
    bool GetErrorString(cIGZString &, uint32_t) override { return false; }
    int32_t GetCurrentLineNumber() override { return 0; }
    int32_t GetCurrentColumnNumber() override { return 0; }
    int32_t GetCurrentByteIndex() override { return 0; }
    int32_t GetCurrentByteCount() override { return 0; }
    bool SetBase(const cIGZString &) override { return true; }
    bool GetBase(cIGZString &) override { return true; }
};

class FakeCOMForParser : public cIGZCOM {
public:
    bool mFailParse = false;
    uint32_t mLastClsid = 0;
    uint32_t mLastIid = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t GetClassObject(uint32_t clsid, uint32_t riid, void **ppvObj) override
    {
        mLastClsid = clsid;
        mLastIid = riid;
        auto *p = new FakeExpatXmlParser();
        p->mFailParse = mFailParse;
        p->AddRef();
        *ppvObj = static_cast<cIGZExpatXmlParser *>(p);
        return 1;
    }
    cIGZFrameWork *FrameWork() override { return nullptr; }
    bool AddLibrary(const cIGZString &) override { return false; }
    void FreeUnusedLibraries() override {}
    bool CreateGuid(uint32_t *) override { return false; }
    bool CreateGuids(uint32_t *, uint32_t) override { return false; }
    bool RealInit() override { return true; }
    void RealShutdown() override {}
    void SetServiceRunning(bool) override {}
    uint32_t EnumerateLibraries(LibraryCallback, void *) override { return 0; }
    uint32_t EnumerateLibrariesToArray(void **, uint32_t *) override { return 0; }
};

FakeCOMForParser *gFakeCOM = nullptr;
cIGZCOM *__cdecl FakeGZCOM() { return gFakeCOM; }

struct COMScope {
    FakeCOMForParser mCom;
    shape::CodePatch mPatchGame{kGameGZCOM, reinterpret_cast<const void *>(&FakeGZCOM)};
    shape::CodePatch mPatchOurs{reinterpret_cast<void *>(&GZCOM), reinterpret_cast<const void *>(&FakeGZCOM)};
    COMScope() { gFakeCOM = &mCom; }
    ~COMScope() { gFakeCOM = nullptr; }
};

// Helper to build a valid Sims2Pack binary blob.
std::string BuildArchiveBytes(const std::string &xml, const std::string &payloads)
{
    const std::string magic = "Sims2 Packager 1.0";
    const uint32_t totalHeaderLen = static_cast<uint32_t>(magic.size() + 4 + xml.size());
    std::string out = magic;
    out.append(reinterpret_cast<const char *>(&totalHeaderLen), 4);
    out.append(xml);
    out.append(payloads);
    return out;
}

std::string MakeSampleXml(const std::string &payload1, const std::string &payload2)
{
    std::string xml = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>";
    xml += "<Sims2Package type=\"lot\">";
    xml += "<ArchiveVersion>1</ArchiveVersion>";
    xml += "<RequiredPacks><ContentPack>EP1</ContentPack><ContentPack>EP2</ContentPack></RequiredPacks>";
    xml += "<GameVersion>1.0,2.1</GameVersion>";
    xml += "<CodeVersion>42</CodeVersion>";

    xml += "<PackagedFile>";
    xml += "<Name>C:\\dir\\first_file.package</Name>";
    xml += "<Length>" + std::to_string(payload1.size()) + "</Length>";
    xml += "<Type>lot</Type>";
    xml += "<Identifiers><Crc>0102030405060708090a0b0c0d0e0f10</Crc>"
           "<Guid>112233445566778899aabbccddeeff00</Guid><Version>2.0</Version></Identifiers>";
    xml += "<Offset>0</Offset>";
    xml += "<DisplayName><![CDATA[First Lot]]></DisplayName>";
    xml += "<Description><![CDATA[English Desc]]></Description>";
    xml += "<LocaleText language=\"es\"><![CDATA[Spanish Desc]]></LocaleText>";
    xml += "</PackagedFile>";

    xml += "<PackagedFile>";
    xml += "<Name>second_file.sim</Name>";
    xml += "<Length>" + std::to_string(payload2.size()) + "</Length>";
    xml += "<Type>sim</Type>";
    xml += "<Identifiers><Version>1.5</Version></Identifiers>";
    xml += "<Offset>" + std::to_string(payload1.size()) + "</Offset>";
    xml += "<DisplayName><![CDATA[Second Sim]]></DisplayName>";
    xml += "<Description><![CDATA[No Guid Desc]]></Description>";
    xml += "</PackagedFile>";

    xml += "</Sims2Package>";
    return xml;
}

bool EqualFileInfo(const cTSArchiveFileInfo &a, const cTSArchiveFileInfo &b)
{
    return std::memcmp(a.mGuid, b.mGuid, sizeof(a.mGuid)) == 0 && a.mVersion.mString == b.mVersion.mString &&
           a.mType.mString == b.mType.mString && a.mFileName.mString == b.mFileName.mString &&
           a.mDisplayName.mString == b.mDisplayName.mString && a.mDescription.mString == b.mDescription.mString &&
           a.mLength == b.mLength;
}

bool EqualReaderEntries(const std::vector<cTSArchiveReaderFileEntry> &a, const std::vector<cTSArchiveReaderFileEntry> &b)
{
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (!EqualFileInfo(a[i], b[i]) || a[i].mOffset != b[i].mOffset) return false;
    }
    return true;
}

bool EqualStringVec(const std::vector<cRZString> &a, const std::vector<cRZString> &b)
{
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (a[i].mString != b[i].mString) return false;
    }
    return true;
}

bool EqualStringMap(const cTSArchiveStringMap &a, const cTSArchiveStringMap &b)
{
    if (a.size() != b.size()) return false;
    auto ia = a.begin(), ib = b.begin();
    for (; ia != a.end(); ++ia, ++ib) {
        if (ia->first.mString != ib->first.mString || ia->second.mString != ib->second.mString) return false;
    }
    return true;
}

bool EqualReaderState(const cTSArchiveReader &a, const cTSArchiveReader &b)
{
    return a.mRefCount == b.mRefCount && a.mFilePath.mString == b.mFilePath.mString &&
           a.mArchiveType.mString == b.mArchiveType.mString && a.mLanguage.mString == b.mLanguage.mString &&
           a.mFile.mPath.mString == b.mFile.mPath.mString && a.mFile.mOpen == b.mFile.mOpen &&
           a.mHeaderRead == b.mHeaderRead && a.mHeaderLength == b.mHeaderLength &&
           EqualStringMap(a.mDestinationDirs, b.mDestinationDirs) && EqualReaderEntries(a.mFiles, b.mFiles) &&
           EqualStringVec(a.mRequiredPacks, b.mRequiredPacks) && EqualStringVec(a.mGameVersions, b.mGameVersions) &&
           a.mCodeVersion == b.mCodeVersion && a.mArchiveVersion == b.mArchiveVersion;
}

template <typename R, typename... Args>
R CallSlot(void *obj, size_t slot, Args... args)
{
    void *const *vt = nullptr;
    std::memcpy(&vt, obj, sizeof(vt));
    using Fn = R(__thiscall *)(void *, Args...);
    return reinterpret_cast<Fn>(vt[slot])(obj, args...);
}

// Trap functions for adapter non-virtual dispatch tests.
bool gTrapHit = false;
uint32_t __fastcall Trap0(void *, void *) { gTrapHit = true; return 0; }
uint32_t __fastcall Trap4(void *, void *, uint32_t) { gTrapHit = true; return 0; }
uint32_t __fastcall Trap8(void *, void *, uint32_t, uint32_t) { gTrapHit = true; return 0; }
uint32_t __fastcall Trap32(void *, void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
                           uint32_t)
{
    gTrapHit = true;
    return 0;
}

// ============================================================================
// 1. Direct EA helpers: GetArchiveFileBaseName (0xcca800), ArchiveFileHasGuid (0xccb2b0),
//    AttachArchiveXmlHandler (0xccb930), SetArchiveXmlHandlerLanguage (0xccc2a0)
// ============================================================================
DIFF_TEST(TSArchiveReader_Helpers, 0xcca800)
{
    // Covers: 0xcca800, 0xccb2b0, 0xccb930, 0xccc2a0
    HeapScope heap;
    ReaderCalleePatches patches;

    // A. GetArchiveFileBaseName (0xcca800)
    using BaseNameFn = cRZString *(__thiscall *)(const cTSArchiveFileInfo *, void *);
    auto origBaseName = ctx.Original<BaseNameFn>(kFileBaseName);

    const char *paths[] = {
        "C:\\dir\\sub\\lot_01.package",
        "plain_file.sim",
        "noext",
        "",
        "D:\\very_long_directory_name_exceeding_sso\\long_asset_name_123456.package",
    };
    for (const char *p : paths) {
        cTSArchiveFileInfo info;
        info.mFileName.mString = p;

        alignas(cRZString) uint8_t rawA[sizeof(cRZString)];
        std::memset(rawA, 0xaa, sizeof(rawA));
        cRZString *resA = origBaseName(&info, rawA);
        cRZString resB = GetArchiveFileBaseName(info);

        ++ctx.cases;
        const bool match = (resA == reinterpret_cast<cRZString *>(rawA)) && (resA->mString == resB.mString);
        resA->~cRZString();
        if (!match) {
            ctx.Fail("GetArchiveFileBaseName mismatch for '%s'", p);
            return;
        }
    }

    // B. ArchiveFileHasGuid (0xccb2b0)
    using HasGuidFn = bool(__thiscall *)(const cTSArchiveFileInfo *);
    auto origHasGuid = ctx.Original<HasGuidFn>(kFileHasGuid);

    const uint32_t guids[][4] = {
        {0, 0, 0, 0},
        {1, 0, 0, 0},
        {0, 2, 0, 0},
        {0, 0, 3, 0},
        {0, 0, 0, 4},
        {0xffffffffu, 0x12345678u, 0x9abcdef0u, 0x00000001u},
    };
    for (const auto &g : guids) {
        cTSArchiveFileInfo info;
        std::memcpy(info.mGuid, g, sizeof(g));
        const bool a = origHasGuid(&info);
        const bool b = ArchiveFileHasGuid(info);
        ++ctx.cases;
        if (a != b) {
            ctx.Fail("ArchiveFileHasGuid mismatch for {%x,%x,%x,%x}: orig=%d ours=%d", g[0], g[1], g[2], g[3], a, b);
            return;
        }
    }

    // C. AttachArchiveXmlHandler (0xccb930)
    using AttachFn = bool(__thiscall *)(cTSArchiveXMLHandler *, cIGZExpatXmlParser *);
    auto origAttach = ctx.Original<AttachFn>(kAttachXmlHandler);

    std::vector<cTSArchiveReaderFileEntry> files;
    std::vector<cRZString> packs, vers;
    cRZString archType;
    uint32_t codeVer = 0, archVer = 0;
    cTSArchiveXMLHandler handler(&files, &packs, &vers, &archType, &codeVer, &archVer);

    // Null parser
    ++ctx.cases;
    if (origAttach(&handler, nullptr) != AttachArchiveXmlHandler(&handler, nullptr) ||
        AttachArchiveXmlHandler(&handler, nullptr) != false) {
        ctx.Fail("AttachArchiveXmlHandler null parser mismatch");
        return;
    }

    // Fail at each of the 6 Set*Handler calls, then succeed on all 6 (-1)
    for (int failAt = -1; failAt < 6; ++failAt) {
        FakeExpatXmlParser pA, pB;
        pA.mFailSetAt = failAt;
        pB.mFailSetAt = failAt;

        const bool rA = origAttach(&handler, &pA);
        const bool rB = AttachArchiveXmlHandler(&handler, &pB);

        ++ctx.cases;
        if (rA != rB || pA.mSetCalls != pB.mSetCalls || pA.mContent != pB.mContent || pA.mExtEntity != pB.mExtEntity ||
            pA.mDtd != pB.mDtd || pA.mComment != pB.mComment || pA.mDefault != pB.mDefault || pA.mPI != pB.mPI) {
            ctx.Fail("AttachArchiveXmlHandler mismatch at failAt=%d: r=(%d,%d) calls=(%d,%d)", failAt, rA, rB,
                     pA.mSetCalls, pB.mSetCalls);
            return;
        }
        if (failAt == -1) {
            if (!rB || reinterpret_cast<uintptr_t>(pB.mContent) != reinterpret_cast<uintptr_t>(&handler) + 0 ||
                reinterpret_cast<uintptr_t>(pB.mComment) != reinterpret_cast<uintptr_t>(&handler) + 4 ||
                reinterpret_cast<uintptr_t>(pB.mDefault) != reinterpret_cast<uintptr_t>(&handler) + 8 ||
                reinterpret_cast<uintptr_t>(pB.mDtd) != reinterpret_cast<uintptr_t>(&handler) + 12 ||
                reinterpret_cast<uintptr_t>(pB.mExtEntity) != reinterpret_cast<uintptr_t>(&handler) + 16 ||
                reinterpret_cast<uintptr_t>(pB.mPI) != reinterpret_cast<uintptr_t>(&handler) + 20) {
                ctx.Fail("AttachArchiveXmlHandler face offset mismatch");
                return;
            }
        }
    }

    // D. SetArchiveXmlHandlerLanguage (0xccc2a0)
    using SetLangFn = bool(__thiscall *)(cTSArchiveXMLHandler *, const cRZString *);
    auto origSetLang = ctx.Original<SetLangFn>(kSetXmlHandlerLang);

    cTSArchiveXMLHandler hA(&files, &packs, &vers, &archType, &codeVer, &archVer);
    cTSArchiveXMLHandler hB(&files, &packs, &vers, &archType, &codeVer, &archVer);

    const char *langs[] = {"es", "", "en_US_long_locale_string_over_sso", "fr"};
    for (const char *l : langs) {
        cRZString ls(l);
        const bool rA = origSetLang(&hA, &ls);
        const bool rB = SetArchiveXmlHandlerLanguage(&hB, ls);
        ++ctx.cases;
        if (rA != rB || hA.mLanguage.mString != hB.mLanguage.mString) {
            ctx.Fail("SetArchiveXmlHandlerLanguage mismatch on '%s'", l);
            return;
        }
    }
    // Self-assignment
    ++ctx.cases;
    if (origSetLang(&hA, &hA.mLanguage) != SetArchiveXmlHandlerLanguage(&hB, hB.mLanguage) ||
        hA.mLanguage.mString != hB.mLanguage.mString) {
        ctx.Fail("SetArchiveXmlHandlerLanguage self-assign mismatch");
        return;
    }
}

// ============================================================================
// 2. cTSArchiveReader lifecycle, COM slots, ReadHeader & metadata query slots (0..15, 20)
// ============================================================================
DIFF_TEST(TSArchiveReader_LifecycleAndMetadata, 0xccb5f0)
{
    // Covers: 0xcca700, 0xcc8920, 0xcc98a0, 0xcc9d20, 0xccb5f0, 0x148fb0, 0xccb9e0,
    // 0xccbee0, 0x142840, 0xccc270, 0x23eec0, 0xcca8b0, 0xccaa00, 0xcca8f0,
    // 0xccab60, 0xccab90, 0xccabe0, 0xccac10, 0xccab40, 0xcca7e0, 0xccb300
    HeapScope heap;
    ReaderCalleePatches patches;
    MagicStringScope magicScope;
    COMScope comScope;
    TempDir tmp;

    // A. Create (0xcca700) & Construct (0xcc8920)
    auto origCreate = ctx.Original<cTSArchiveReader *(__cdecl *)()>(kReaderCreate);
    cTSArchiveReader *rA = origCreate();
    cTSArchiveReader *rB = cTSArchiveReaderAdapters::Create();

    ++ctx.cases;
    if (!EqualReaderState(*rA, *rB)) {
        ctx.Fail("Create initial state mismatch");
        return;
    }

    // B. QueryInterface (slot 0), AddRef (slot 1), Release (slot 2)
    const uint32_t iids[] = {0u, 1u, cITSArchiveReader::kIid, 0xdeadbeefu};
    for (uint32_t iid : iids) {
        void *outA = reinterpret_cast<void *>(0x11111111u);
        void *outB = reinterpret_cast<void *>(0x11111111u);
        const bool qA = CallSlot<bool>(rA, 0, iid, &outA);
        const bool qB = CallSlot<bool>(rB, 0, iid, &outB);
        ++ctx.cases;
        if (qA != qB || (qA && (outA != rA || outB != rB)) || (!qA && (outA != outB)) ||
            rA->mRefCount != rB->mRefCount) {
            ctx.Fail("QueryInterface mismatch for iid=0x%x", iid);
            return;
        }
    }

    // AddRef / Release decrementing from 2 -> 1
    ++ctx.cases;
    if (CallSlot<uint32_t>(rA, 1) != CallSlot<uint32_t>(rB, 1) ||
        CallSlot<uint32_t>(rA, 2) != CallSlot<uint32_t>(rB, 2) || rA->mRefCount != rB->mRefCount) {
        ctx.Fail("AddRef/Release count mismatch");
        return;
    }

    // C. SetLanguage (slot 5)
    for (const char *lang : {"", "es", "fr_FR_long_language_string_over_sso", "es"}) {
        cRZString ls(lang);
        ++ctx.cases;
        if (CallSlot<bool>(rA, 5, &ls) != CallSlot<bool>(rB, 5, &ls) ||
            rA->mLanguage.mString != rB->mLanguage.mString) {
            ctx.Fail("SetLanguage mismatch on '%s'", lang);
            return;
        }
    }
    // Self-assign SetLanguage
    ++ctx.cases;
    if (CallSlot<bool>(rA, 5, &rA->mLanguage) != CallSlot<bool>(rB, 5, &rB->mLanguage)) {
        ctx.Fail("SetLanguage self-assign mismatch");
        return;
    }

    // D. SetFileName (slot 3) & GetFileName (slot 4)
    {
        cRZString emptyStr("");
        ++ctx.cases;
        if (CallSlot<bool>(rA, 3, &emptyStr) != CallSlot<bool>(rB, 3, &emptyStr) ||
            CallSlot<const cIGZString *>(rA, 4)->ToChar() != std::string("") ||
            CallSlot<const cIGZString *>(rB, 4)->ToChar() != std::string("")) {
            ctx.Fail("SetFileName empty mismatch");
            return;
        }
    }

    // E. ReadHeader failure paths + all metadata slots failing when ReadHeader fails
    auto checkAllMetadataFail = [&](const char *label) -> bool {
        uint32_t cntA = 0x99u, cntB = 0x99u;
        cRZString sA1("init"), sB1("init"), sA2("init"), sB2("init"), sA3("init"), sB3("init"), sA4("init"),
            sB4("init");
        uint32_t lenA = 77, lenB = 77;
        bool hgA = true, hgB = true;
        uint32_t gA[4] = {9, 9, 9, 9}, gB[4] = {9, 9, 9, 9};
        cTSArchiveFileInfo fiA, fiB;

        ++ctx.cases;
        if (CallSlot<bool>(rA, 7, &cntA) != CallSlot<bool>(rB, 7, &cntB) || cntA != cntB ||
            CallSlot<bool>(rA, 8, 0u, static_cast<cIGZString *>(&sA1), &lenA, static_cast<cIGZString *>(&sA2),
                           static_cast<cIGZString *>(&sA3), &hgA, gA, static_cast<cIGZString *>(&sA4)) !=
                CallSlot<bool>(rB, 8, 0u, static_cast<cIGZString *>(&sB1), &lenB, static_cast<cIGZString *>(&sB2),
                               static_cast<cIGZString *>(&sB3), &hgB, gB, static_cast<cIGZString *>(&sB4)) ||
            CallSlot<bool>(rA, 9, 0u, &fiA) != CallSlot<bool>(rB, 9, 0u, &fiB) ||
            CallSlot<bool>(rA, 10, &cntA) != CallSlot<bool>(rB, 10, &cntB) ||
            CallSlot<bool>(rA, 11, 0u, static_cast<cIGZString *>(&sA1)) !=
                CallSlot<bool>(rB, 11, 0u, static_cast<cIGZString *>(&sB1)) ||
            CallSlot<bool>(rA, 12, &cntA) != CallSlot<bool>(rB, 12, &cntB) ||
            CallSlot<bool>(rA, 13, 0u, static_cast<cIGZString *>(&sA1)) !=
                CallSlot<bool>(rB, 13, 0u, static_cast<cIGZString *>(&sB1)) ||
            CallSlot<uint32_t>(rA, 14) != CallSlot<uint32_t>(rB, 14) ||
            CallSlot<uint32_t>(rA, 15) != CallSlot<uint32_t>(rB, 15) || !EqualReaderState(*rA, *rB)) {
            ctx.Fail("Metadata failure mismatch (%s)", label);
            return false;
        }
        return true;
    };

    // 1) Non-existent file
    {
        cRZString missing(tmp.Path("does_not_exist.Sims2Pack").c_str());
        CallSlot<bool>(rA, 3, &missing);
        CallSlot<bool>(rB, 3, &missing);
        if (!checkAllMetadataFail("missing file")) return;
    }

    // 2) Truncated magic header
    {
        cRZString shortFile(tmp.MakeFile("short.Sims2Pack", "Sims2").c_str());
        CallSlot<bool>(rA, 3, &shortFile);
        CallSlot<bool>(rB, 3, &shortFile);
        if (!checkAllMetadataFail("short magic")) return;
        rA->mFile.Close();
        rB->mFile.Close();
    }

    // 3) Bad magic header
    {
        cRZString badMagic(tmp.MakeFile("bad_magic.Sims2Pack", "NotAValidPackager!12345678").c_str());
        CallSlot<bool>(rA, 3, &badMagic);
        CallSlot<bool>(rB, 3, &badMagic);
        if (!checkAllMetadataFail("bad magic")) return;
        rA->mFile.Close();
        rB->mFile.Close();
    }

    // 4) Good magic, truncated 4-byte length
    {
        cRZString truncLen(tmp.MakeFile("trunc_len.Sims2Pack", "Sims2 Packager 1.0\x01\x02").c_str());
        CallSlot<bool>(rA, 3, &truncLen);
        CallSlot<bool>(rB, 3, &truncLen);
        if (!checkAllMetadataFail("truncated length")) return;
        rA->mFile.Close();
        rB->mFile.Close();
    }

    // 5) Good magic + length, truncated XML payload
    {
        std::string blob = "Sims2 Packager 1.0";
        uint32_t hdrLen = 18 + 4 + 100;
        blob.append(reinterpret_cast<const char *>(&hdrLen), 4);
        blob.append("<Sims2Package/>");
        cRZString truncXml(tmp.MakeFile("trunc_xml.Sims2Pack", blob).c_str());
        CallSlot<bool>(rA, 3, &truncXml);
        CallSlot<bool>(rB, 3, &truncXml);
        if (!checkAllMetadataFail("truncated xml")) return;
        rA->mFile.Close();
        rB->mFile.Close();
    }

    // 5b) Good magic + mHeaderLength < 22 (our side only: original 0xccb300 underflows to ~4 GB and throws)
    {
        std::string blob = "Sims2 Packager 1.0";
        uint32_t badHdrLen = 21u;
        blob.append(reinterpret_cast<const char *>(&badHdrLen), 4);
        cRZString underflowPath(tmp.MakeFile("underflow_len.Sims2Pack", blob).c_str());
        CallSlot<bool>(rB, 3, &underflowPath);
        uint32_t cntB = 0x99u;
        ++ctx.cases;
        if (CallSlot<bool>(rB, 7, &cntB) != false || cntB != 0x99u || rB->mHeaderRead || rB->mFile.mOpen) {
            ctx.Fail("ReadHeader mHeaderLength < 22 guard failed: hdrRead=%d open=%d", rB->mHeaderRead,
                     rB->mFile.mOpen);
            return;
        }
    }

    // 6) Valid header, parser returns false
    {
        std::string p1 = "hello_payload_1";
        std::string p2 = "payload_two";
        std::string blob = BuildArchiveBytes(MakeSampleXml(p1, p2), p1 + p2);
        cRZString path(tmp.MakeFile("parse_fail.Sims2Pack", blob).c_str());
        CallSlot<bool>(rA, 3, &path);
        CallSlot<bool>(rB, 3, &path);
        comScope.mCom.mFailParse = true;
        if (!checkAllMetadataFail("parser returns false")) return;
        comScope.mCom.mFailParse = false;
        rA->mFile.Close();
        rB->mFile.Close();
    }

    // 7) Valid XML with zero PackagedFile entries -> ReadHeader must return false
    {
        std::string emptyXml = "<Sims2Package type=\"empty\"><ArchiveVersion>1</ArchiveVersion></Sims2Package>";
        cRZString path(tmp.MakeFile("empty_files.Sims2Pack", BuildArchiveBytes(emptyXml, "")).c_str());
        CallSlot<bool>(rA, 3, &path);
        CallSlot<bool>(rB, 3, &path);
        if (!checkAllMetadataFail("zero packaged files")) return;
        rA->mFile.Close();
        rB->mFile.Close();
    }

    // F. Valid archive: ReadHeader succeeds, all metadata slots match!
    const std::string payload1 = "First file binary payload data!";
    const std::string payload2 = "Second file payload";
    const std::string validBlob = BuildArchiveBytes(MakeSampleXml(payload1, payload2), payload1 + payload2);
    cRZString validPath(tmp.MakeFile("valid.Sims2Pack", validBlob).c_str());

    CallSlot<bool>(rA, 3, &validPath);
    CallSlot<bool>(rB, 3, &validPath);

    uint32_t fileCountA = 0, fileCountB = 0;
    const bool fcA = CallSlot<bool>(rA, 7, &fileCountA);
    const bool fcB = CallSlot<bool>(rB, 7, &fileCountB);
    ++ctx.cases;
    if (!fcA || !fcB || fileCountA != 2 || fileCountB != 2 || !EqualReaderState(*rA, *rB)) {
        ctx.Fail("GetFileCount mismatch: a=(%d,%u) b=(%d,%u)", fcA, fileCountA, fcB, fileCountB);
        return;
    }

    // GetType (slot 6) & GetFileName (slot 4)
    ++ctx.cases;
    if (std::string(CallSlot<const cIGZString *>(rA, 6)->ToChar()) !=
            std::string(CallSlot<const cIGZString *>(rB, 6)->ToChar()) ||
        std::string(CallSlot<const cIGZString *>(rB, 6)->ToChar()) != "lot" ||
        std::string(CallSlot<const cIGZString *>(rA, 4)->ToChar()) !=
            std::string(CallSlot<const cIGZString *>(rB, 4)->ToChar())) {
        ctx.Fail("GetType/GetFileName mismatch after ReadHeader");
        return;
    }

    // GetFileDetails (slot 8) & GetFileInfo (slot 9) for indices 0, 1, and out-of-range 2
    for (uint32_t idx = 0; idx < 3; ++idx) {
        cRZString fnA, fnB, tyA, tyB, dsA, dsB, vrA, vrB;
        uint32_t lnA = 0x55u, lnB = 0x55u;
        bool hgA = false, hgB = false;
        uint32_t gdA[4] = {0}, gdB[4] = {0};

        const bool dA = CallSlot<bool>(rA, 8, idx, static_cast<cIGZString *>(&fnA), &lnA,
                                       static_cast<cIGZString *>(&tyA), static_cast<cIGZString *>(&dsA), &hgA, gdA,
                                       static_cast<cIGZString *>(&vrA));
        const bool dB = CallSlot<bool>(rB, 8, idx, static_cast<cIGZString *>(&fnB), &lnB,
                                       static_cast<cIGZString *>(&tyB), static_cast<cIGZString *>(&dsB), &hgB, gdB,
                                       static_cast<cIGZString *>(&vrB));

        cTSArchiveFileInfo fiA, fiB;
        const bool iA = CallSlot<bool>(rA, 9, idx, &fiA);
        const bool iB = CallSlot<bool>(rB, 9, idx, &fiB);

        ++ctx.cases;
        if (dA != dB || iA != iB || fnA.mString != fnB.mString || lnA != lnB || tyA.mString != tyB.mString ||
            dsA.mString != dsB.mString || hgA != hgB || std::memcmp(gdA, gdB, sizeof(gdA)) != 0 ||
            vrA.mString != vrB.mString || !EqualFileInfo(fiA, fiB)) {
            ctx.Fail("GetFileDetails/GetFileInfo mismatch at idx=%u", idx);
            return;
        }
        if (idx == 0 && (!dB || !hgB || dsB.mString != "Spanish Desc" || fnB.mString != "first_file")) {
            ctx.Fail("Unexpected file 0 details: desc='%s' fn='%s' hasGuid=%d", dsB.mString.c_str(),
                     fnB.mString.c_str(), hgB);
            return;
        }
        if (idx == 1 && (!dB || hgB || fnB.mString != "second_file")) {
            ctx.Fail("Unexpected file 1 details: hasGuid=%d fn='%s'", hgB, fnB.mString.c_str());
            return;
        }
        if (idx == 2 && (dB || iB)) {
            ctx.Fail("Out-of-range index 2 should fail");
            return;
        }
    }

    // GetRequiredPackCount (10), GetRequiredPack (11), GetGameVersionCount (12), GetGameVersion (13)
    uint32_t rpCntA = 0, rpCntB = 0, gvCntA = 0, gvCntB = 0;
    ++ctx.cases;
    if (!CallSlot<bool>(rA, 10, &rpCntA) || !CallSlot<bool>(rB, 10, &rpCntB) || rpCntA != 2 || rpCntB != 2 ||
        !CallSlot<bool>(rA, 12, &gvCntA) || !CallSlot<bool>(rB, 12, &gvCntB) || gvCntA != 2 || gvCntB != 2) {
        ctx.Fail("RequiredPack/GameVersion count mismatch");
        return;
    }
    for (uint32_t idx = 0; idx < 3; ++idx) {
        cRZString rpA("x"), rpB("x"), gvA("x"), gvB("x");
        const bool okRpA = CallSlot<bool>(rA, 11, idx, static_cast<cIGZString *>(&rpA));
        const bool okRpB = CallSlot<bool>(rB, 11, idx, static_cast<cIGZString *>(&rpB));
        const bool okGvA = CallSlot<bool>(rA, 13, idx, static_cast<cIGZString *>(&gvA));
        const bool okGvB = CallSlot<bool>(rB, 13, idx, static_cast<cIGZString *>(&gvB));
        ++ctx.cases;
        if (okRpA != okRpB || rpA.mString != rpB.mString || okGvA != okGvB || gvA.mString != gvB.mString) {
            ctx.Fail("RequiredPack/GameVersion item mismatch at idx=%u", idx);
            return;
        }
    }

    // GetCodeVersion (14) & GetArchiveVersion (15)
    ++ctx.cases;
    if (CallSlot<uint32_t>(rA, 14) != 42u || CallSlot<uint32_t>(rB, 14) != 42u ||
        CallSlot<uint32_t>(rA, 15) != 1u || CallSlot<uint32_t>(rB, 15) != 1u) {
        ctx.Fail("CodeVersion/ArchiveVersion mismatch");
        return;
    }

    // SetFileName with SAME path keeps mHeaderRead == true; DIFFERENT path resets mHeaderRead == false
    CallSlot<bool>(rA, 3, &validPath);
    CallSlot<bool>(rB, 3, &validPath);
    ++ctx.cases;
    if (!rA->mHeaderRead || !rB->mHeaderRead) {
        ctx.Fail("SetFileName same path should preserve mHeaderRead");
        return;
    }
    cRZString otherPath(tmp.Path("other.Sims2Pack").c_str());
    CallSlot<bool>(rA, 3, &otherPath);
    CallSlot<bool>(rB, 3, &otherPath);
    ++ctx.cases;
    if (rA->mHeaderRead || rB->mHeaderRead) {
        ctx.Fail("SetFileName different path should clear mHeaderRead");
        return;
    }

    // Final Release (slot 2) while mFile is still open on valid.Sims2Pack (SetFileName only updates mPath, not the open
    // handle) destroys and frees sizeof(cTSArchiveReader) == 0x14c and releases the OS file handle.
    while (rA->mRefCount > 1) {
        CallSlot<uint32_t>(rA, 2);
        CallSlot<uint32_t>(rB, 2);
    }
    ++ctx.cases;
    if (!rA->mFile.mOpen || !rB->mFile.mOpen) {
        ctx.Fail("Expected mFile to remain open before final Release");
        return;
    }
    gWatchedFree = rA;
    gWatchedFreeSize = 0;
    const uint32_t finA = CallSlot<uint32_t>(rA, 2);
    const size_t freedA = gWatchedFreeSize;

    gWatchedFree = rB;
    gWatchedFreeSize = 0;
    const uint32_t finB = CallSlot<uint32_t>(rB, 2);
    const size_t freedB = gWatchedFreeSize;

    ++ctx.cases;
    if (finA != 0 || finB != 0 || freedA != sizeof(cTSArchiveReader) || freedB != sizeof(cTSArchiveReader) ||
        !DeleteFileA(validPath.ToChar())) {
        ctx.Fail("Final Release free or handle-close mismatch: a=(%u,%zu) b=(%u,%zu)", finA, freedA, finB, freedB);
        return;
    }

    // Release at refcount 0 also deletes immediately (mRefCount <= 1)
    cTSArchiveReader *zA = origCreate();
    cTSArchiveReader *zB = cTSArchiveReaderAdapters::Create();
    gWatchedFree = zA;
    gWatchedFreeSize = 0;
    const uint32_t zrA = CallSlot<uint32_t>(zA, 2);
    const size_t zfA = gWatchedFreeSize;
    gWatchedFree = zB;
    gWatchedFreeSize = 0;
    const uint32_t zrB = CallSlot<uint32_t>(zB, 2);
    const size_t zfB = gWatchedFreeSize;
    ++ctx.cases;
    if (zrA != 0 || zrB != 0 || zfA != sizeof(cTSArchiveReader) || zfB != sizeof(cTSArchiveReader)) {
        ctx.Fail("Zero-refcount Release mismatch: a=(%u,%zu) b=(%u,%zu)", zrA, zfA, zrB, zfB);
        return;
    }
}

// ============================================================================
// 3. SetDestinationDirectory (16), ExtractAllFiles (17), ExtractFile (18),
//    WriteHeaderToFile (19), ExtractFileToPath (0xcca220)
// ============================================================================
DIFF_TEST(TSArchiveReader_Extraction, 0xccb6e0)
{
    // Covers: 0xccb6e0, 0xcca330, 0xcca590, 0xccbe00, 0xcca220
    HeapScope heap;
    ReaderCalleePatches patches;
    MagicStringScope magicScope;
    COMScope comScope;
    TempDir tmp;

    const std::string payload1 = "Payload ONE: 0123456789abcdef!";
    const std::string payload2 = "Payload TWO: SimDataBytes";
    const std::string xml = MakeSampleXml(payload1, payload2);
    const std::string archiveBlob = BuildArchiveBytes(xml, payload1 + payload2);
    const uint32_t expectedHeaderLen = static_cast<uint32_t>(18 + 4 + xml.size());
    cRZString archivePath(tmp.MakeFile("extract_test.Sims2Pack", archiveBlob).c_str());

    auto origCreate = ctx.Original<cTSArchiveReader *(__cdecl *)()>(kReaderCreate);
    cTSArchiveReader *rA = origCreate();
    cTSArchiveReader *rB = cTSArchiveReaderAdapters::Create();

    // A. Failure when ReadHeader fails (missing archive file inside sandbox)
    {
        cRZString missingPath(tmp.Path("missing_extract.Sims2Pack").c_str());
        CallSlot<bool>(rA, 3, &missingPath);
        CallSlot<bool>(rB, 3, &missingPath);
        cRZString outPath(tmp.Path("unused.bin").c_str());
        ++ctx.cases;
        if (CallSlot<bool>(rA, 17) != CallSlot<bool>(rB, 17) ||
            CallSlot<bool>(rA, 18, 0u, &outPath) != CallSlot<bool>(rB, 18, 0u, &outPath) ||
            CallSlot<bool>(rA, 19, &outPath) != CallSlot<bool>(rB, 19, &outPath)) {
            ctx.Fail("Extraction before valid file mismatch");
            return;
        }
    }

    CallSlot<bool>(rA, 3, &archivePath);
    CallSlot<bool>(rB, 3, &archivePath);

    // B. SetDestinationDirectory (slot 16)
    const std::string dirLotA = tmp.MakeSubDir("lot_a");
    const std::string dirLotB = tmp.MakeSubDir("lot_b");
    const std::string dirSimA = tmp.MakeSubDir("sim_a");
    const std::string dirSimB = tmp.MakeSubDir("sim_b");
    const std::string dirAlt = tmp.MakeSubDir("alt_dir");

    cRZString typeLot("lot"), typeSim("sim"), typeEmpty("");
    cRZString badDir(tmp.Path("no_such_dir\\").c_str());
    cRZString okDirLotA((dirLotA + "\\").c_str());
    cRZString okDirLotB((dirLotB + "\\").c_str());
    cRZString okDirSimA((dirSimA + "\\").c_str());
    cRZString okDirSimB((dirSimB + "\\").c_str());
    cRZString okDirAlt((dirAlt + "\\").c_str());

    // Non-existent dir -> false; empty type -> false
    ++ctx.cases;
    if (CallSlot<bool>(rA, 16, &typeLot, &badDir) != false || CallSlot<bool>(rB, 16, &typeLot, &badDir) != false ||
        CallSlot<bool>(rA, 16, &typeEmpty, &okDirLotA) != false ||
        CallSlot<bool>(rB, 16, &typeEmpty, &okDirLotB) != false) {
        ctx.Fail("SetDestinationDirectory error path mismatch");
        return;
    }

    // Add "lot" dir, then duplicate "lot" dir (emplace must keep FIRST dir!)
    ++ctx.cases;
    if (!CallSlot<bool>(rA, 16, &typeLot, &okDirLotA) || !CallSlot<bool>(rB, 16, &typeLot, &okDirLotB) ||
        !CallSlot<bool>(rA, 16, &typeLot, &okDirAlt) || !CallSlot<bool>(rB, 16, &typeLot, &okDirAlt)) {
        ctx.Fail("SetDestinationDirectory valid/duplicate failed");
        return;
    }
    // ExtractAllFiles fails because "sim" has no destination directory yet
    ++ctx.cases;
    if (CallSlot<bool>(rA, 17) != false || CallSlot<bool>(rB, 17) != false) {
        ctx.Fail("ExtractAllFiles should fail when 'sim' dest dir missing");
        return;
    }

    // Add "sim" dir, now ExtractAllFiles extracts both files and closes mFile!
    ++ctx.cases;
    if (!CallSlot<bool>(rA, 16, &typeSim, &okDirSimA) || !CallSlot<bool>(rB, 16, &typeSim, &okDirSimB) ||
        !CallSlot<bool>(rA, 17) || !CallSlot<bool>(rB, 17)) {
        ctx.Fail("ExtractAllFiles failed");
        return;
    }

    const std::string outLotA = tmp.TrackPath(dirLotA + "\\first_file");
    const std::string outLotB = tmp.TrackPath(dirLotB + "\\first_file");
    const std::string outSimA = tmp.TrackPath(dirSimA + "\\second_file");
    const std::string outSimB = tmp.TrackPath(dirSimB + "\\second_file");

    ++ctx.cases;
    if (rA->mFile.mOpen || rB->mFile.mOpen || ReadAllBytes(outLotA) != payload1 || ReadAllBytes(outLotB) != payload1 ||
        ReadAllBytes(outSimA) != payload2 || ReadAllBytes(outSimB) != payload2) {
        ctx.Fail("ExtractAllFiles output or close mismatch");
        return;
    }

    // C. Reopen via new readers for ExtractFile (slot 18), ExtractFileToPath (0xcca220), WriteHeaderToFile (slot 19)
    CallSlot<uint32_t>(rA, 2);
    CallSlot<uint32_t>(rB, 2);

    rA = origCreate();
    rB = cTSArchiveReaderAdapters::Create();
    CallSlot<bool>(rA, 3, &archivePath);
    CallSlot<bool>(rB, 3, &archivePath);

    // Out-of-range index on ExtractFile
    {
        cRZString dst(tmp.Path("oob.bin").c_str());
        ++ctx.cases;
        if (CallSlot<bool>(rA, 18, 5u, &dst) != false || CallSlot<bool>(rB, 18, 5u, &dst) != false) {
            ctx.Fail("ExtractFile OOB should fail");
            return;
        }
    }

    // ExtractFile with absolute file path
    {
        const std::string pA = tmp.Path("single_a.bin");
        const std::string pB = tmp.Path("single_b.bin");
        cRZString sA(pA.c_str()), sB(pB.c_str());
        ++ctx.cases;
        if (!CallSlot<bool>(rA, 18, 0u, &sA) || !CallSlot<bool>(rB, 18, 0u, &sB) ||
            ReadAllBytes(pA) != payload1 || ReadAllBytes(pB) != payload1) {
            ctx.Fail("ExtractFile absolute file path mismatch");
            return;
        }
    }

    // ExtractFile with directory path (IsAbsoluteFile() == false -> appends GetArchiveFileBaseName)
    {
        const std::string subA = tmp.MakeSubDir("extdir_a");
        const std::string subB = tmp.MakeSubDir("extdir_b");
        cRZString dA((subA + "\\").c_str()), dB((subB + "\\").c_str());
        ++ctx.cases;
        if (!CallSlot<bool>(rA, 18, 1u, &dA) || !CallSlot<bool>(rB, 18, 1u, &dB)) {
            ctx.Fail("ExtractFile directory path failed");
            return;
        }
        const std::string fA = tmp.TrackPath(subA + "\\second_file");
        const std::string fB = tmp.TrackPath(subB + "\\second_file");
        if (ReadAllBytes(fA) != payload2 || ReadAllBytes(fB) != payload2) {
            ctx.Fail("ExtractFile directory path content mismatch");
            return;
        }
    }

    // ExtractFileToPath (0xcca220): existing file is NOT overwritten and returns true; bad dir returns false
    {
        using ExtractToPathFn = bool(__thiscall *)(cTSArchiveReader *, uint32_t, const cIGZString *);
        auto origExtractToPath = ctx.Original<ExtractToPathFn>(kReaderExtractFileToPath);

        const std::string exA = tmp.MakeFile("existing_a.bin", "KEEP_ME");
        const std::string exB = tmp.MakeFile("existing_b.bin", "KEEP_ME");
        cRZString sExA(exA.c_str()), sExB(exB.c_str());
        ++ctx.cases;
        if (!origExtractToPath(rA, 0u, &sExA) || !rB->ExtractFileToPath(0u, sExB) ||
            ReadAllBytes(exA) != "KEEP_ME" || ReadAllBytes(exB) != "KEEP_ME") {
            ctx.Fail("ExtractFileToPath existing-file guard mismatch");
            return;
        }

        cRZString badOut(tmp.Path("missing_subdir\\out.bin").c_str());
        ++ctx.cases;
        if (origExtractToPath(rA, 0u, &badOut) != false || rB->ExtractFileToPath(0u, badOut) != false) {
            ctx.Fail("ExtractFileToPath open-failure mismatch");
            return;
        }
    }

    // WriteHeaderToFile (slot 19): success and open-failure
    {
        const std::string hA = tmp.Path("header_a.xml");
        const std::string hB = tmp.Path("header_b.xml");
        cRZString sHA(hA.c_str()), sHB(hB.c_str());
        ++ctx.cases;
        if (!CallSlot<bool>(rA, 19, &sHA) || !CallSlot<bool>(rB, 19, &sHB)) {
            ctx.Fail("WriteHeaderToFile failed");
            return;
        }
        const std::string bytesA = ReadAllBytes(hA);
        const std::string bytesB = ReadAllBytes(hB);
        if (bytesA.size() != expectedHeaderLen || bytesA != bytesB ||
            bytesB != archiveBlob.substr(0, expectedHeaderLen)) {
            ctx.Fail("WriteHeaderToFile content mismatch: len=(%zu,%zu) expected=%u", bytesA.size(), bytesB.size(),
                     expectedHeaderLen);
            return;
        }

        cRZString badHdrOut(tmp.Path("missing_subdir\\hdr.xml").c_str());
        ++ctx.cases;
        if (CallSlot<bool>(rA, 19, &badHdrOut) != false || CallSlot<bool>(rB, 19, &badHdrOut) != false) {
            ctx.Fail("WriteHeaderToFile open-failure mismatch");
            return;
        }
    }

    // Read failure on closed mFile during ExtractFileToPath & WriteHeaderToFile
    {
        rA->mFile.Close();
        rB->mFile.Close();
        cRZString fA(tmp.Path("closed_read_a.bin").c_str());
        cRZString fB(tmp.Path("closed_read_b.bin").c_str());
        cRZString hA(tmp.Path("closed_hdr_a.bin").c_str());
        cRZString hB(tmp.Path("closed_hdr_b.bin").c_str());
        ++ctx.cases;
        if (CallSlot<bool>(rA, 18, 0u, &fA) != false || CallSlot<bool>(rB, 18, 0u, &fB) != false ||
            CallSlot<bool>(rA, 19, &hA) != false || CallSlot<bool>(rB, 19, &hB) != false) {
            ctx.Fail("Read failure on closed mFile mismatch");
            return;
        }
    }

    CallSlot<uint32_t>(rA, 2);
    CallSlot<uint32_t>(rB, 2);
}

// ============================================================================
// 4. cTSArchiveReaderAdapters trap-vtable test (proves no adapter dispatches virtually)
// ============================================================================
DIFF_TEST(TSArchiveReader_Adapters, 0xcc8920)
{
    // Covers adapter non-virtual dispatch for: 0xcca700, 0xcc8920, 0xcc98a0, 0xcc9d20, 0xccb5f0, 0xccb9e0,
    // 0xccbee0, 0xccc270, 0xcca8b0, 0xccaa00, 0xcca8f0, 0xccab60, 0xccab90, 0xccabe0, 0xccac10, 0xccab40,
    // 0xcca7e0, 0xccb6e0, 0xcca330, 0xcca590, 0xccbe00, 0xccb300, 0xcca220, 0xcca800, 0xccb2b0, 0xccb930, 0xccc2a0
    HeapScope heap;
    ReaderCalleePatches patches;
    MagicStringScope magicScope;
    COMScope comScope;
    TempDir tmp;

    const std::string payload1 = "AdapterPayload1";
    const std::string payload2 = "AdapterPayload2";
    const std::string blob = BuildArchiveBytes(MakeSampleXml(payload1, payload2), payload1 + payload2);
    cRZString archivePath(tmp.MakeFile("adapter.Sims2Pack", blob).c_str());

    alignas(cTSArchiveReader) uint8_t buf[sizeof(cTSArchiveReader)];
    cTSArchiveReader *obj = cTSArchiveReaderAdapters::Construct(buf, nullptr);

    void *trappedVt[21];
    std::memcpy(trappedVt, shape::GameVTable(cTSArchiveReader::kVTable), sizeof(trappedVt));
    trappedVt[0] = reinterpret_cast<void *>(&Trap8);
    trappedVt[2] = reinterpret_cast<void *>(&Trap0);
    trappedVt[3] = reinterpret_cast<void *>(&Trap4);
    trappedVt[5] = reinterpret_cast<void *>(&Trap4);
    trappedVt[7] = reinterpret_cast<void *>(&Trap4);
    trappedVt[8] = reinterpret_cast<void *>(&Trap32);
    trappedVt[9] = reinterpret_cast<void *>(&Trap8);
    trappedVt[10] = reinterpret_cast<void *>(&Trap4);
    trappedVt[11] = reinterpret_cast<void *>(&Trap8);
    trappedVt[12] = reinterpret_cast<void *>(&Trap4);
    trappedVt[13] = reinterpret_cast<void *>(&Trap8);
    trappedVt[14] = reinterpret_cast<void *>(&Trap0);
    trappedVt[15] = reinterpret_cast<void *>(&Trap0);
    trappedVt[16] = reinterpret_cast<void *>(&Trap8);
    trappedVt[17] = reinterpret_cast<void *>(&Trap0);
    trappedVt[18] = reinterpret_cast<void *>(&Trap8);
    trappedVt[19] = reinterpret_cast<void *>(&Trap4);
    trappedVt[20] = reinterpret_cast<void *>(&Trap4);
    shape::VTableAt(obj, 0) = trappedVt;

    ++ctx.cases;
    gTrapHit = false;
    void *qiOut = nullptr;
    cRZString lang("es");
    uint32_t count = 0, len = 0, guid[4] = {0};
    bool hasGuid = false;
    cRZString fn, ty, desc, ver, pack, gv;
    cTSArchiveFileInfo fi;
    const std::string subLot = tmp.MakeSubDir("ad_lot");
    const std::string subSim = tmp.MakeSubDir("ad_sim");
    cRZString sLot("lot"), sSim("sim"), dLot((subLot + "\\").c_str()), dSim((subSim + "\\").c_str());
    cRZString extOne(tmp.Path("ad_one.bin").c_str());
    cRZString hdrOut(tmp.Path("ad_hdr.xml").c_str());
    tmp.TrackPath(subLot + "\\first_file");
    tmp.TrackPath(subSim + "\\second_file");

    if (!cTSArchiveReaderAdapters::QueryInterface(obj, nullptr, cITSArchiveReader::kIid, &qiOut) || qiOut != obj ||
        !cTSArchiveReaderAdapters::QueryInterface(obj, nullptr, 1u, &qiOut) ||
        cTSArchiveReaderAdapters::Release(obj, nullptr) != 1u ||
        !cTSArchiveReaderAdapters::SetFileName(obj, nullptr, &archivePath) ||
        !cTSArchiveReaderAdapters::SetLanguage(obj, nullptr, &lang) ||
        !cTSArchiveReaderAdapters::ReadHeader(obj, nullptr) ||
        !cTSArchiveReaderAdapters::GetFileCount(obj, nullptr, &count) || count != 2u ||
        !cTSArchiveReaderAdapters::GetFileDetails(obj, nullptr, 0u, &fn, &len, &ty, &desc, &hasGuid, guid, &ver) ||
        !cTSArchiveReaderAdapters::GetFileInfo(obj, nullptr, 0u, &fi) ||
        !cTSArchiveReaderAdapters::GetRequiredPackCount(obj, nullptr, &count) || count != 2u ||
        !cTSArchiveReaderAdapters::GetRequiredPack(obj, nullptr, 0u, &pack) ||
        !cTSArchiveReaderAdapters::GetGameVersionCount(obj, nullptr, &count) || count != 2u ||
        !cTSArchiveReaderAdapters::GetGameVersion(obj, nullptr, 0u, &gv) ||
        cTSArchiveReaderAdapters::GetCodeVersion(obj, nullptr) != 42u ||
        cTSArchiveReaderAdapters::GetArchiveVersion(obj, nullptr) != 1u ||
        !cTSArchiveReaderAdapters::SetDestinationDirectory(obj, nullptr, &sLot, &dLot) ||
        !cTSArchiveReaderAdapters::SetDestinationDirectory(obj, nullptr, &sSim, &dSim) ||
        !cTSArchiveReaderAdapters::WriteHeaderToFile(obj, nullptr, &hdrOut) ||
        !cTSArchiveReaderAdapters::ExtractFile(obj, nullptr, 0u, &extOne) ||
        !cTSArchiveReaderAdapters::ExtractAllFiles(obj, nullptr)) {
        ctx.Fail("cTSArchiveReaderAdapters call failed");
        return;
    }

    // Test helper adapters directly
    alignas(cRZString) uint8_t bnBuf[sizeof(cRZString)];
    cRZString *bn = cTSArchiveReaderAdapters::GetFileBaseName(&fi, nullptr, bnBuf);
    const bool hg = cTSArchiveReaderAdapters::FileHasGuid(&fi, nullptr);
    const bool bnOk = (bn->mString == "first_file") && hg;
    bn->~cRZString();

    std::vector<cTSArchiveReaderFileEntry> hFiles;
    std::vector<cRZString> hPacks, hVers;
    cRZString hType;
    uint32_t hCode = 0, hArch = 0;
    cTSArchiveXMLHandler xmlH(&hFiles, &hPacks, &hVers, &hType, &hCode, &hArch);
    FakeExpatXmlParser fakeP;
    const bool xmlOk = cTSArchiveReaderAdapters::AttachXmlHandler(&xmlH, nullptr, &fakeP) &&
                       cTSArchiveReaderAdapters::SetXmlHandlerLanguage(&xmlH, nullptr, &lang);

    cTSArchiveReaderAdapters::DeletingDestruct(obj, nullptr, 0u);

    cTSArchiveReader *heapObj = cTSArchiveReaderAdapters::Create();
    gWatchedFree = heapObj;
    gWatchedFreeSize = 0;
    cTSArchiveReaderAdapters::DeletingDestruct(heapObj, nullptr, 1u);
    const bool delOk = (gWatchedFreeSize == sizeof(cTSArchiveReader));

    if (!bnOk || !xmlOk || !delOk || gTrapHit) {
        ctx.Fail("Adapter helper or vtable trap failure: bnOk=%d xmlOk=%d delOk=%d trap=%d", bnOk, xmlOk, delOk,
                 gTrapHit);
        return;
    }
}

} // namespace
