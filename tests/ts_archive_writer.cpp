// Differential tests for src/ts/cTSArchiveWriter.* and src/ts/cTSArchiveXMLHandler.* (standalone shape).
//
// Covers every own virtual slot on cTSArchiveWriter (0xeb9048, slots 0-13 including folded AddRef/Release 0x14a1f0/
// GetFileName/GetType 0x23eec0) and cTSArchiveXMLHandler (0xeb90dc..0xeb9164, all 6 MI faces + adjustor thunks +
// folded Release 0xc3e330 + default return-true 0x1ac110 slots),
// constructors, destructors, creator 0xcca760, direct EA helpers (cTSArchiveFileInfo, cTSArchiveWriterFileEntry,
// FormatArchiveGuid, ParseArchiveGuid, WriteHeader, XmlElement, ResetCurrentFile, LookupTag, GetAncestorTag), and
// trap-vtable adapter tests proving no adapter dispatches virtually.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "vt_pairs.h"
#include "game/game.h"
#include "gz/cGZXmlWriter.h"
#include "gz/cIGZCOM.h"
#include "rz/StaticGetters.h"
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "rz/cRZString.h"
#include "ts/cTSArchiveWriter.h"
#include "ts/cTSArchiveXMLHandler.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <random>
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

constexpr uint32_t kFileInfoCtor = 0xcc8810;
constexpr uint32_t kFileInfoCopyCtor = 0xcc85f0;
constexpr uint32_t kFileInfoDtor = 0xcc9700;
constexpr uint32_t kFormatGuid = 0xcca1f0;
constexpr uint32_t kParseGuid = 0xccc2e0;
constexpr uint32_t kWriterEntryCtor = 0xcc80a0;

constexpr uint32_t kWriterCreate = 0xcca760;
constexpr uint32_t kWriterCtor = 0xcc8ac0;
constexpr uint32_t kWriterDtor = 0xcc9a90;
constexpr uint32_t kWriterWriteHeader = 0xccc430;

constexpr uint32_t kXmlElemCtor = 0xcc8120;
constexpr uint32_t kXmlHandlerCtor = 0xcc8bd0;
constexpr uint32_t kXmlHandlerReset = 0xccba00;
constexpr uint32_t kXmlHandlerLookup = 0xccac60;
constexpr uint32_t kXmlHandlerAncestor = 0xccab00;

// Verified callees redirected in the unhooked image so Win32/CRT imports don't trap
constexpr uint32_t kRZFilePathExists = 0x1c1242;
constexpr uint32_t kRZFileCtor = 0x1c0c07;
constexpr uint32_t kRZFileDtor = 0x1c0e6d;
constexpr uint32_t kRZFileOpen = 0x1c285d;
constexpr uint32_t kRZFileClose = 0x1c0faa;
constexpr uint32_t kRZFileLength = 0x1c230b;
constexpr uint32_t kRZFileRead = 0x1c2c6e;
constexpr uint32_t kRZFileWrite = 0x1c3bec;
constexpr uint32_t kRZFileNameCtor = 0x1c7ef4;
constexpr uint32_t kRZFileNameDtor = 0x1c0eb2;
constexpr uint32_t kRZFileNameGetExt = 0x1c87ed;
constexpr uint32_t kRZFileNameSetExt = 0x1c8abb;
constexpr uint32_t kRZFileNameGetFull = 0x1c882a;
constexpr uint32_t kRZFileNameGetFile = 0x1c8804;
constexpr uint32_t kRZStringSprintf = 0x1ad6f7;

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

// Wrappers for verified cRZFile / cRZFileName callees so the original image uses our Win32 imports.
bool __cdecl WrapPathExists(const cIGZString *path) { return cRZFile::PathExists(*path); }
cRZFile *__fastcall WrapFileCtor(void *mem, void *, const cIGZString *path) { return ::new (mem) cRZFile(*path); }
void __fastcall WrapFileDtor(cRZFile *f, void *) { f->cRZFile::~cRZFile(); }
bool __fastcall WrapFileOpen(cRZFile *f, void *, uint32_t a, uint32_t c, uint32_t s) { return f->cRZFile::Open(a, c, s); }
bool __fastcall WrapFileClose(cRZFile *f, void *) { return f->cRZFile::Close(); }
uint32_t __fastcall WrapFileLength(cRZFile *f, void *) { return f->cRZFile::Length(); }
bool __fastcall WrapFileRead(cRZFile *f, void *, void *dst, uint32_t n) { return f->cRZFile::Read(dst, n); }
bool __fastcall WrapFileWrite(cRZFile *f, void *, const void *src, uint32_t n) { return f->cRZFile::Write(src, n); }
cRZFileName *__fastcall WrapFileNameCtor(void *mem, void *, const cRZString *p) { return ::new (mem) cRZFileName(*p); }
void __fastcall WrapFileNameDtor(cRZFileName *fn, void *) { fn->~cRZFileName(); }
cRZString *__fastcall WrapFileNameGetExt(cRZFileName *fn, void *) { return fn->GetExtension(); }
bool __fastcall WrapFileNameSetExt(cRZFileName *fn, void *, const cRZString *e, bool p) { return fn->SetExtension(e, p); }
cRZString *__fastcall WrapFileNameGetFull(cRZFileName *fn, void *, cRZString *o) { return fn->GetFullPath(o); }
cRZString *__fastcall WrapFileNameGetFile(cRZFileName *fn, void *, cRZString *o) { return fn->GetFileName(o); }

cRZString *__cdecl WrapSprintf(cRZString *self, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    self->cRZString::SprintfVaList(fmt, args);
    va_end(args);
    return self;
}

struct FileAndStringPatches {
    shape::CodePatch p1{kRZFilePathExists, reinterpret_cast<const void *>(&WrapPathExists)};
    shape::CodePatch p2{kRZFileCtor, reinterpret_cast<const void *>(&WrapFileCtor)};
    shape::CodePatch p3{kRZFileDtor, reinterpret_cast<const void *>(&WrapFileDtor)};
    shape::CodePatch p4{kRZFileOpen, reinterpret_cast<const void *>(&WrapFileOpen)};
    shape::CodePatch p5{kRZFileClose, reinterpret_cast<const void *>(&WrapFileClose)};
    shape::CodePatch p6{kRZFileLength, reinterpret_cast<const void *>(&WrapFileLength)};
    shape::CodePatch p7{kRZFileRead, reinterpret_cast<const void *>(&WrapFileRead)};
    shape::CodePatch p8{kRZFileWrite, reinterpret_cast<const void *>(&WrapFileWrite)};
    shape::CodePatch p9{kRZFileNameCtor, reinterpret_cast<const void *>(&WrapFileNameCtor)};
    shape::CodePatch p10{kRZFileNameDtor, reinterpret_cast<const void *>(&WrapFileNameDtor)};
    shape::CodePatch p11{kRZFileNameGetExt, reinterpret_cast<const void *>(&WrapFileNameGetExt)};
    shape::CodePatch p12{kRZFileNameSetExt, reinterpret_cast<const void *>(&WrapFileNameSetExt)};
    shape::CodePatch p13{kRZFileNameGetFull, reinterpret_cast<const void *>(&WrapFileNameGetFull)};
    shape::CodePatch p14{kRZFileNameGetFile, reinterpret_cast<const void *>(&WrapFileNameGetFile)};
    shape::CodePatch p15{kRZStringSprintf, reinterpret_cast<const void *>(&WrapSprintf)};
};

// RAII temp directory for real file tests (cleaned up on destruction).
struct TempDir {
    std::string mPath;
    std::vector<std::string> mFiles;

    TempDir()
    {
        std::wstring leaf = L"ts2_archive_test_" + std::to_wstring(GetCurrentProcessId()) + L"_" +
                            std::to_wstring(GetTickCount());
        std::wstring wpath = difftest::SandboxPath(leaf);
        CreateDirectoryW(wpath.c_str(), nullptr);
        const int n = WideCharToMultiByte(CP_UTF8, 0, wpath.c_str(), -1, nullptr, 0, nullptr, nullptr);
        mPath.resize(n > 0 ? static_cast<size_t>(n - 1) : 0);
        if (n > 1) {
            WideCharToMultiByte(CP_UTF8, 0, wpath.c_str(), -1, mPath.data(), n, nullptr, nullptr);
        }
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

    std::string Path(const std::string &name)
    {
        std::string full = mPath + "\\" + name;
        mFiles.push_back(full);
        return full;
    }

    ~TempDir()
    {
        for (const auto &p : mFiles) {
            DeleteFileA(p.c_str());
        }
        RemoveDirectoryA(mPath.c_str());
    }
};

std::string ReadAllBytes(const std::string &path)
{
    std::ifstream f(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}

// ---- Scripted recording cIGZXmlWriter fake ----

class ScriptedXmlWriter : public cIGZXmlWriter {
public:
    int mFailAt = -1;
    int mCallCount = 0;
    uint32_t mRefCount = 1;
    std::vector<std::string> mLog;

    bool Record(const std::string &entry)
    {
        const int idx = mCallCount++;
        mLog.push_back(entry);
        return idx != mFailAt;
    }

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override { return --mRefCount; }
    bool StartDocument() override { return Record("StartDocument"); }
    bool StartElement(const char *name) override { return Record(std::string("Start:") + (name ? name : "<null>")); }
    bool EndElement(const char *name) override { return Record(std::string("End:") + (name ? name : "<null>")); }
    bool StartProcessingInstruction(const char *t) override { return Record(std::string("StartPI:") + (t ? t : "")); }
    bool EndProcessingInstruction() override { return Record("EndPI"); }
    bool Attribute(const char *n, const char *v) override
    {
        return Record(std::string("Attr:") + (n ? n : "") + "=" + (v ? v : ""));
    }
    bool Text(const char *t) override { return Record(std::string("Text:") + (t ? t : "")); }
    bool CData(const char *t) override { return Record(std::string("CData:") + (t ? t : "")); }
    bool Comment(const char *t) override { return Record(std::string("Comment:") + (t ? t : "")); }
};

// ---- Fake cIGZCOM for cTSArchiveWriter::Write ----

class FakeArchiveCOM : public cIGZCOM {
public:
    bool mSucceed = true;
    bool mFailWriter = false;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t GetClassObject(uint32_t clsid, uint32_t iid, void **out) override
    {
        if (!mSucceed || clsid != cIGZXmlBufferWriter::kIid || iid != cIGZXmlWriter::kIid) {
            return 0;
        }
        if (mFailWriter) {
            auto *w = new ScriptedXmlWriter();
            w->mFailAt = 0;
            w->mRefCount = 0;
            *out = static_cast<cIGZXmlWriter *>(w);
            w->AddRef();
            return 1;
        }
        auto *buf = new cGZXmlBufferWriter();
        return buf->QueryInterface(iid, out) ? 1u : 0u;
    }
    cIGZFrameWork *FrameWork() override { return nullptr; }
    bool AddLibrary(const cIGZString &) override { return false; }
    void FreeUnusedLibraries() override {}
    bool CreateGuid(uint32_t *) override { return false; }
    bool CreateGuids(uint32_t *, uint32_t) override { return false; }
    bool RealInit() override { return false; }
    void RealShutdown() override {}
    void SetServiceRunning(bool) override {}
    uint32_t EnumerateLibraries(LibraryCallback, void *) override { return 0; }
    uint32_t EnumerateLibrariesToArray(void **, uint32_t *) override { return 0; }
};

FakeArchiveCOM *gActiveCOM = nullptr;
cIGZCOM *__cdecl FakeGZCOM() { return gActiveCOM; }

// ---- Comparison helpers ----

bool EqualFileInfo(const cTSArchiveFileInfo &a, const cTSArchiveFileInfo &b)
{
    return std::memcmp(a.mGuid, b.mGuid, sizeof(a.mGuid)) == 0 && a.mVersion.mString == b.mVersion.mString &&
           a.mType.mString == b.mType.mString && a.mFileName.mString == b.mFileName.mString &&
           a.mDisplayName.mString == b.mDisplayName.mString && a.mDescription.mString == b.mDescription.mString &&
           a.mLength == b.mLength;
}

bool EqualStringMap(const cTSArchiveStringMap &a, const cTSArchiveStringMap &b)
{
    if (a.size() != b.size()) return false;
    auto ia = a.begin();
    auto ib = b.begin();
    for (; ia != a.end(); ++ia, ++ib) {
        if (ia->first.mString != ib->first.mString || ia->second.mString != ib->second.mString) return false;
    }
    return true;
}

bool EqualWriterState(const cTSArchiveWriter &a, const cTSArchiveWriter &b)
{
    if (a.mRefCount != b.mRefCount || a.mFilePath.mString != b.mFilePath.mString ||
        a.mArchiveType.mString != b.mArchiveType.mString || a.mGameVersion.mString != b.mGameVersion.mString ||
        a.mFiles.size() != b.mFiles.size() || a.mRequiredPacks.size() != b.mRequiredPacks.size()) {
        return false;
    }
    for (size_t i = 0; i < a.mFiles.size(); ++i) {
        if (!EqualFileInfo(a.mFiles[i], b.mFiles[i]) ||
            !EqualStringMap(a.mFiles[i].mLocaleTexts, b.mFiles[i].mLocaleTexts)) {
            return false;
        }
    }
    for (size_t i = 0; i < a.mRequiredPacks.size(); ++i) {
        if (a.mRequiredPacks[i].mString != b.mRequiredPacks[i].mString) return false;
    }
    return true;
}

bool EqualReaderEntries(const std::vector<cTSArchiveReaderFileEntry> &a,
                        const std::vector<cTSArchiveReaderFileEntry> &b)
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

// ---- Trap vtable helper ----

bool gTrapHit = false;
void __fastcall Trap4(void *, void *, uint32_t) { gTrapHit = true; }
void __fastcall Trap8(void *, void *, uint32_t, uint32_t) { gTrapHit = true; }
void __fastcall Trap12(void *, void *, uint32_t, uint32_t, uint32_t) { gTrapHit = true; }
void __fastcall Trap16(void *, void *, uint32_t, uint32_t, uint32_t, uint32_t) { gTrapHit = true; }
void __fastcall Trap20(void *, void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) { gTrapHit = true; }

template <typename Ret, typename... Args>
Ret CallSlot(void *obj, unsigned slot, Args... args)
{
    void *vtRaw = nullptr;
    std::memcpy(&vtRaw, obj, sizeof(vtRaw));
    void **vt = static_cast<void **>(vtRaw);
    using Fn = Ret(__thiscall *)(void *, Args...);
    return reinterpret_cast<Fn>(vt[slot])(obj, args...);
}

// ============================================================================
// 1. cTSArchiveFileInfo, cTSArchiveWriterFileEntry, FormatArchiveGuid, ParseArchiveGuid
// ============================================================================
DIFF_TEST(TSArchive_FileInfoAndGuidHelpers, 0xcc8810)
{
    // Also covers: 0xcc85f0, 0xcc9700, 0xcca1f0, 0xccc2e0, 0xcc80a0
    HeapScope heap;
    FileAndStringPatches patches;

    using CtorFn = cTSArchiveFileInfo *(__thiscall *)(void *);
    using CopyFn = cTSArchiveFileInfo *(__thiscall *)(void *, const cTSArchiveFileInfo *);
    using DtorFn = void(__thiscall *)(cTSArchiveFileInfo *);
    using EntryCtorFn = cTSArchiveWriterFileEntry *(__thiscall *)(void *, const cTSArchiveFileInfo *);
    using FormatFn = cIGZString *(__cdecl *)(const uint32_t *, cIGZString *);
    using ParseFn = uint32_t *(__cdecl *)(const cRZString *, uint32_t *);

    auto origCtor = ctx.Original<CtorFn>(kFileInfoCtor);
    auto origCopy = ctx.Original<CopyFn>(kFileInfoCopyCtor);
    auto origDtor = ctx.Original<DtorFn>(kFileInfoDtor);
    auto origEntryCtor = ctx.Original<EntryCtorFn>(kWriterEntryCtor);
    auto origFormat = ctx.Original<FormatFn>(kFormatGuid);
    auto origParse = ctx.Original<ParseFn>(kParseGuid);

    // Default construct + destruct
    {
        ++ctx.cases;
        alignas(cTSArchiveFileInfo) uint8_t bufA[sizeof(cTSArchiveFileInfo)];
        alignas(cTSArchiveFileInfo) uint8_t bufB[sizeof(cTSArchiveFileInfo)];
        std::memset(bufA, 0xcd, sizeof(bufA));
        std::memset(bufB, 0xcd, sizeof(bufB));

        cTSArchiveFileInfo *a = origCtor(bufA);
        cTSArchiveFileInfo *b = cTSArchiveWriterAdapters::ConstructFileInfo(bufB, nullptr);
        if (a != reinterpret_cast<cTSArchiveFileInfo *>(bufA) || b != reinterpret_cast<cTSArchiveFileInfo *>(bufB) ||
            !EqualFileInfo(*a, *b)) {
            ctx.Fail("cTSArchiveFileInfo default ctor mismatch");
            return;
        }
        origDtor(a);
        cTSArchiveWriterAdapters::DestructFileInfo(b, nullptr);
    }

    // Copy construct + WriterEntry construct with short & heap strings
    std::mt19937 rng(0x261214u);
    for (int i = 0; i < 16; ++i) {
        ++ctx.cases;
        cTSArchiveFileInfo src;
        for (int w = 0; w < 4; ++w) src.mGuid[w] = rng();
        src.mVersion.mString = (i & 1) ? "1.23.45.678901234567890" : "2";
        src.mType.mString = (i & 2) ? "very_long_archive_asset_type_string" : "lot";
        src.mFileName.mString = (i & 4) ? "C:\\some\\very\\deep\\path\\to\\package_file.package" : "a.pkg";
        src.mDisplayName.mString = (i & 8) ? "Long Display Name Exceeding SSO Buffer" : "Lot 1";
        src.mDescription.mString = (i & 1) ? "Long Description Text Exceeding Sixteen Bytes" : "desc";
        src.mLength = rng();

        alignas(cTSArchiveFileInfo) uint8_t copyA[sizeof(cTSArchiveFileInfo)];
        alignas(cTSArchiveFileInfo) uint8_t copyB[sizeof(cTSArchiveFileInfo)];
        cTSArchiveFileInfo *ca = origCopy(copyA, &src);
        cTSArchiveFileInfo *cb = cTSArchiveWriterAdapters::CopyConstructFileInfo(copyB, nullptr, &src);
        if (!EqualFileInfo(*ca, *cb)) {
            origDtor(ca);
            cTSArchiveWriterAdapters::DestructFileInfo(cb, nullptr);
            ctx.Fail("cTSArchiveFileInfo copy ctor mismatch");
            return;
        }
        origDtor(ca);
        cTSArchiveWriterAdapters::DestructFileInfo(cb, nullptr);

        alignas(cTSArchiveWriterFileEntry) uint8_t entA[sizeof(cTSArchiveWriterFileEntry)];
        alignas(cTSArchiveWriterFileEntry) uint8_t entB[sizeof(cTSArchiveWriterFileEntry)];
        cTSArchiveWriterFileEntry *ea = origEntryCtor(entA, &src);
        cTSArchiveWriterFileEntry *eb = cTSArchiveWriterAdapters::ConstructWriterEntry(entB, nullptr, &src);
        if (!EqualFileInfo(*ea, *eb) || !EqualStringMap(ea->mLocaleTexts, eb->mLocaleTexts)) {
            ea->~cTSArchiveWriterFileEntry();
            eb->~cTSArchiveWriterFileEntry();
            ctx.Fail("cTSArchiveWriterFileEntry ctor mismatch");
            return;
        }
        ea->~cTSArchiveWriterFileEntry();
        eb->~cTSArchiveWriterFileEntry();
    }

    // FormatArchiveGuid (0xcca1f0)
    const uint32_t guids[][4] = {
        {0, 0, 0, 0},
        {0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu},
        {0x01234567u, 0x89abcdefu, 0x00000001u, 0xdeadbeefu},
    };
    for (const auto &g : guids) {
        ++ctx.cases;
        cRZString outA, outB;
        cIGZString *ra = origFormat(g, &outA);
        cIGZString *rb = FormatArchiveGuid(g, &outB);
        if (ra != &outA || rb != &outB || outA.mString != outB.mString) {
            ctx.Fail("FormatArchiveGuid mismatch: orig=%s ours=%s", outA.ToChar(), outB.ToChar());
            return;
        }
    }

    // ParseArchiveGuid (0xccc2e0)
    const char *hexCases[] = {
        "",
        "0",
        "1a2b",
        "deadbeef",
        "123456789",
        "0123456789abcdef",
        "0123456789abcdef01234567",
        "0123456789abcdef0123456789ABCDEF",
        "ffff0123456789abcdef0123456789abcdef",
        "  0x1234",
        "zzzzzzzz",
    };
    for (const char *hex : hexCases) {
        ++ctx.cases;
        cRZString s(hex);
        uint32_t outA[4] = {0xaaaaaaaa, 0xaaaaaaaa, 0xaaaaaaaa, 0xaaaaaaaa};
        uint32_t outB[4] = {0xaaaaaaaa, 0xaaaaaaaa, 0xaaaaaaaa, 0xaaaaaaaa};
        uint32_t *ra = origParse(&s, outA);
        uint32_t *rb = ParseArchiveGuid(s, outB);
        if (ra != outA || rb != outB || std::memcmp(outA, outB, sizeof(outA)) != 0) {
            ctx.Fail("ParseArchiveGuid mismatch on '%s'", hex);
            return;
        }
    }
}

// ============================================================================
// 2. cTSArchiveWriter slots (0..13) & lifecycle through compiler-emitted vtable
// ============================================================================
DIFF_TEST(TSArchiveWriter_SlotsAndLifecycle, 0xccb620)
{
    // Covers: 0xcca760, 0xcc8ac0, 0xcc9a90, 0xcc9d50, 0xccb620, 0xccbff0, 0xccc250,
    //         0xcc9e80, 0xcc9db0, 0xcc9f30, 0xcca090, 0xcca1c0
    HeapScope heap;
    FileAndStringPatches patches;
    TempDir tmp;
    const std::string f1 = tmp.MakeFile("one.package", "hello world");
    const std::string f2 = tmp.MakeFile("two.package", "0123456789abcdef");
    const std::string missing = tmp.Path("does_not_exist.package");

    using CreateFn = cTSArchiveWriter *(__cdecl *)();
    auto origCreate = ctx.Original<CreateFn>(kWriterCreate);

    cTSArchiveWriter *a = origCreate();
    cTSArchiveWriter *b = cTSArchiveWriterAdapters::Create();
    ++ctx.cases;
    if (!a || !b || !EqualWriterState(*a, *b)) {
        ctx.Fail("Create mismatch");
        return;
    }

    // Slot 0: QueryInterface (valid & invalid IIDs)
    const uint32_t iids[] = {0u, 1u, cITSArchiveWriter::kIid, 0x12345678u};
    for (uint32_t iid : iids) {
        ++ctx.cases;
        void *outA = reinterpret_cast<void *>(0xdeadbeef);
        void *outB = reinterpret_cast<void *>(0xdeadbeef);
        const bool ra = CallSlot<bool>(a, 0, iid, &outA);
        const bool rb = CallSlot<bool>(b, 0, iid, &outB);
        if (ra != rb || (ra && (outA != a || outB != b)) || (!ra && (outA != outB)) || !EqualWriterState(*a, *b)) {
            ctx.Fail("QueryInterface mismatch for iid=0x%x", iid);
            return;
        }
    }

    // Slot 1 & 2: AddRef & Release (non-zero)
    ++ctx.cases;
    const uint32_t addA = CallSlot<uint32_t>(a, 1);
    const uint32_t addB = CallSlot<uint32_t>(b, 1);
    const uint32_t relA = CallSlot<uint32_t>(a, 2);
    const uint32_t relB = CallSlot<uint32_t>(b, 2);
    if (addA != addB || relA != relB || !EqualWriterState(*a, *b)) {
        ctx.Fail("AddRef/Release mismatch");
        return;
    }

    // Slot 3 & 4: SetFileName & GetFileName
    const std::string names[] = {
        tmp.Path("my_archive"),
        tmp.Path("already_ext.Sims2Pack"),
        tmp.Path("custom.zip"),
        "",
    };
    for (const std::string &name : names) {
        ++ctx.cases;
        cRZString s(name.c_str());
        const bool ra = CallSlot<bool>(a, 3, static_cast<const cIGZString *>(&s));
        const bool rb = CallSlot<bool>(b, 3, static_cast<const cIGZString *>(&s));
        const cIGZString *ga = CallSlot<const cIGZString *>(a, 4);
        const cIGZString *gb = CallSlot<const cIGZString *>(b, 4);
        if (ra != rb || std::strcmp(ga->ToChar(), gb->ToChar()) != 0 || !EqualWriterState(*a, *b)) {
            ctx.Fail("SetFileName/GetFileName mismatch on '%s'", name.c_str());
            return;
        }
    }

    // Slot 5 & 6: SetType & GetType
    {
        ++ctx.cases;
        const cIGZString *defA = CallSlot<const cIGZString *>(a, 6);
        const cIGZString *defB = CallSlot<const cIGZString *>(b, 6);
        if (std::strcmp(defA->ToChar(), defB->ToChar()) != 0) {
            ctx.Fail("Default GetType mismatch");
            return;
        }
        cRZString t("lot_custom_type_long_string");
        const bool ra = CallSlot<bool>(a, 5, static_cast<const cIGZString *>(&t));
        const bool rb = CallSlot<bool>(b, 5, static_cast<const cIGZString *>(&t));
        const cIGZString *ga = CallSlot<const cIGZString *>(a, 6);
        const cIGZString *gb = CallSlot<const cIGZString *>(b, 6);
        if (ra != rb || std::strcmp(ga->ToChar(), gb->ToChar()) != 0 || !EqualWriterState(*a, *b)) {
            ctx.Fail("SetType/GetType mismatch");
            return;
        }
    }

    // Slot 7 & 8: AddFile & AddFileInfo (empty type, missing file, existing files)
    const uint32_t g1[4] = {0x11111111u, 0x22222222u, 0x33333333u, 0x44444444u};
    const uint32_t g2[4] = {0x11111111u, 0x22222222u, 0x33333333u, 0x44444445u};
    const uint32_t gMiss[4] = {0x99999999u, 0x88888888u, 0x77777777u, 0x66666666u};
    {
        cRZString empty(""), type("lot"), path1(f1.c_str()), path2(f2.c_str()), pathMiss(missing.c_str());
        cRZString ver("1"), desc("A nice lot description");

        ++ctx.cases;
        if (CallSlot<bool>(a, 7, &empty, &path1, g1, &ver, &desc) !=
            CallSlot<bool>(b, 7, &empty, &path1, g1, &ver, &desc)) {
            ctx.Fail("AddFile empty type mismatch");
            return;
        }
        ++ctx.cases;
        if (CallSlot<bool>(a, 7, &type, &pathMiss, g1, &ver, &desc) !=
            CallSlot<bool>(b, 7, &type, &pathMiss, g1, &ver, &desc)) {
            ctx.Fail("AddFile missing path mismatch");
            return;
        }
        for (int k = 0; k < 3; ++k) {
            ++ctx.cases;
            const uint32_t *g = (k == 0) ? g1 : g2;
            const cRZString &p = (k == 0) ? path1 : path2;
            const bool ra = CallSlot<bool>(a, 7, &type, &p, g, &ver, &desc);
            const bool rb = CallSlot<bool>(b, 7, &type, &p, g, &ver, &desc);
            if (!ra || ra != rb || !EqualWriterState(*a, *b)) {
                ctx.Fail("AddFile existing file %d mismatch", k);
                return;
            }
        }
    }

    // Slot 9: AddLocaleDescription (miss, hit, overwrite, second language)
    {
        ++ctx.cases;
        cRZString langEn("en"), langEs("es"), text1("English desc"), text2("Updated English"), textEs("Descripcion");
        if (CallSlot<bool>(a, 9, gMiss, &langEn, &text1) != CallSlot<bool>(b, 9, gMiss, &langEn, &text1)) {
            ctx.Fail("AddLocaleDescription miss mismatch");
            return;
        }
        if (CallSlot<bool>(a, 9, g1, &langEn, &text1) != CallSlot<bool>(b, 9, g1, &langEn, &text1) ||
            CallSlot<bool>(a, 9, g1, &langEn, &text2) != CallSlot<bool>(b, 9, g1, &langEn, &text2) ||
            CallSlot<bool>(a, 9, g2, &langEs, &textEs) != CallSlot<bool>(b, 9, g2, &langEs, &textEs) ||
            !EqualWriterState(*a, *b)) {
            ctx.Fail("AddLocaleDescription hit mismatch");
            return;
        }
    }

    // Slot 10: AddRequiredPack (empty, 1, 2, 3)
    {
        ++ctx.cases;
        cRZString empty(""), p1("EP1"), p2("EP2_University_Long_Name"), p3("SP1");
        if (CallSlot<bool>(a, 10, &empty) != CallSlot<bool>(b, 10, &empty) ||
            CallSlot<bool>(a, 10, &p1) != CallSlot<bool>(b, 10, &p1) ||
            CallSlot<bool>(a, 10, &p2) != CallSlot<bool>(b, 10, &p2) ||
            CallSlot<bool>(a, 10, &p3) != CallSlot<bool>(b, 10, &p3) || !EqualWriterState(*a, *b)) {
            ctx.Fail("AddRequiredPack mismatch");
            return;
        }
    }

    // Slot 11: SetGameVersion (empty, non-empty)
    {
        ++ctx.cases;
        cRZString empty(""), gv("1.18.0.187,2.0.0.1");
        if (CallSlot<bool>(a, 11, &empty) != CallSlot<bool>(b, 11, &empty) ||
            CallSlot<bool>(a, 11, &gv) != CallSlot<bool>(b, 11, &gv) || !EqualWriterState(*a, *b)) {
            ctx.Fail("SetGameVersion mismatch");
            return;
        }
    }

    // Slot 2 final Release -> deletes object via slot 13 deleting dtor (frees 0x80 bytes)
    ++ctx.cases;
    while (a->mRefCount > 1) {
        CallSlot<uint32_t>(a, 2);
        CallSlot<uint32_t>(b, 2);
    }
    gWatchedFree = a;
    gWatchedFreeSize = 0;
    const uint32_t finA = CallSlot<uint32_t>(a, 2);
    const size_t freedA = gWatchedFreeSize;

    gWatchedFree = b;
    gWatchedFreeSize = 0;
    const uint32_t finB = CallSlot<uint32_t>(b, 2);
    const size_t freedB = gWatchedFreeSize;
    if (finA != 0 || finB != 0 || freedA != sizeof(cTSArchiveWriter) || freedB != sizeof(cTSArchiveWriter)) {
        ctx.Fail("Final Release free mismatch: a=(%u,%zu) b=(%u,%zu)", finA, freedA, finB, freedB);
        return;
    }

    // Placement Construct (0xcc8ac0) + Destruct (0xcc9a90) + DeletingDestruct flags=0
    {
        ++ctx.cases;
        using CtorFn = cTSArchiveWriter *(__thiscall *)(void *);
        using DtorFn = void(__thiscall *)(cTSArchiveWriter *);
        alignas(cTSArchiveWriter) uint8_t memA[sizeof(cTSArchiveWriter)];
        alignas(cTSArchiveWriter) uint8_t memB[sizeof(cTSArchiveWriter)];
        cTSArchiveWriter *pa = ctx.Original<CtorFn>(kWriterCtor)(memA);
        cTSArchiveWriter *pb = cTSArchiveWriterAdapters::Construct(memB, nullptr);
        if (!EqualWriterState(*pa, *pb)) {
            ctx.Fail("Placement ctor mismatch");
            return;
        }
        CallSlot<cTSArchiveWriter *>(pa, 13, 0u);
        CallSlot<cTSArchiveWriter *>(pb, 13, 0u);
        pa = ctx.Original<CtorFn>(kWriterCtor)(memA);
        pb = cTSArchiveWriterAdapters::Construct(memB, nullptr);
        ctx.Original<DtorFn>(kWriterDtor)(pa);
        cTSArchiveWriterAdapters::Destruct(pb, nullptr);
    }
}

// ============================================================================
// 3. cTSArchiveWriter::WriteHeader (0xccc430) and Write (0xccbb20)
// ============================================================================
DIFF_TEST(TSArchiveWriter_WriteHeaderAndWrite, 0xccc430)
{
    // Covers: 0xccc430, 0xccbb20
    HeapScope heap;
    FileAndStringPatches patches;
    TempDir tmp;

    const std::string payload1 = "Small file payload 12345";
    const std::string payload2(5000, 'X'); // >4KB to exercise vector growth and shrink
    const std::string f1 = tmp.MakeFile("first.package", payload1);
    const std::string f2 = tmp.MakeFile("second.package", payload2);

    auto populate = [&](cTSArchiveWriter *w, bool withExtras) {
        cRZString type("lot"), ver("1.0"), desc("My <Desc> & \"Quotes\"");
        cRZString p1(f1.c_str()), p2(f2.c_str());
        const uint32_t g1[4] = {0x01020304u, 0x05060708u, 0x090a0b0cu, 0x0d0e0f10u};
        const uint32_t g2[4] = {0xaabbccddu, 0xeeff0011u, 0x22334455u, 0x66778899u};
        CallSlot<bool>(w, 7, &type, &p1, g1, &ver, &desc);
        CallSlot<bool>(w, 7, &type, &p2, g2, &ver, &desc);
        if (withExtras) {
            cRZString en("en"), fr("fr"), tEn("Hello"), tFr("Bonjour");
            CallSlot<bool>(w, 9, g1, &en, &tEn);
            CallSlot<bool>(w, 9, g1, &fr, &tFr);
            cRZString pack1("EP1"), pack2("EP2");
            CallSlot<bool>(w, 10, &pack1);
            CallSlot<bool>(w, 10, &pack2);
            cRZString gv("1.18.0.187");
            CallSlot<bool>(w, 11, &gv);
        }
    };

    using WriteHeaderFn = bool(__thiscall *)(cTSArchiveWriter *, cIGZXmlWriter *);
    auto origWriteHeader = ctx.Original<WriteHeaderFn>(kWriterWriteHeader);

    // A. Scripted WriteHeader: fail at EVERY single XML call index (0..N) to test every branch
    {
        cTSArchiveWriter wA, wB;
        populate(&wA, true);
        populate(&wB, true);

        ScriptedXmlWriter probe;
        origWriteHeader(&wA, &probe);
        const int totalCalls = probe.mCallCount;

        for (int failAt = -1; failAt < totalCalls; ++failAt) {
            ++ctx.cases;
            ScriptedXmlWriter sA, sB;
            sA.mFailAt = failAt;
            sB.mFailAt = failAt;
            const bool ra = origWriteHeader(&wA, &sA);
            const bool rb = wB.WriteHeader(&sB);
            if (ra != rb || sA.mLog != sB.mLog) {
                ctx.Fail("WriteHeader mismatch at failAt=%d (ra=%d rb=%d logA=%zu logB=%zu)", failAt, ra, rb,
                         sA.mLog.size(), sB.mLog.size());
                return;
            }
        }
    }

    // B. WriteHeader with no files, no required packs, no game version
    {
        ++ctx.cases;
        cTSArchiveWriter wA, wB;
        cGZXmlBufferWriter bufA, bufB;
        const bool ra = origWriteHeader(&wA, &bufA);
        const bool rb = wB.WriteHeader(&bufB);
        if (ra != rb || std::strcmp(bufA.GetText(), bufB.GetText()) != 0) {
            ctx.Fail("WriteHeader empty mismatch");
            return;
        }
    }

    // C. cTSArchiveWriter::Write (0xccbb20): initialize image magic string at 0x11079a0
    {
        cRZString *imgMagic = GameAddress<cRZString>(kGameMagicString);
        uint8_t savedMagic[sizeof(cRZString)];
        std::memcpy(savedMagic, imgMagic, sizeof(savedMagic));
        ::new (imgMagic) cRZString("Sims2 Packager 1.0");

        FakeArchiveCOM fakeCom;
        gActiveCOM = &fakeCom;
        shape::CodePatch comPatchGame{kGameGZCOM, reinterpret_cast<const void *>(&FakeGZCOM)};
        shape::CodePatch comPatchOurs{reinterpret_cast<void *>(&GZCOM), reinterpret_cast<const void *>(&FakeGZCOM)};

        auto cleanup = [&]() {
            imgMagic->~cRZString();
            std::memcpy(imgMagic, savedMagic, sizeof(savedMagic));
            gActiveCOM = nullptr;
        };

        using CreateFn = cTSArchiveWriter *(__cdecl *)();
        auto origCreate = ctx.Original<CreateFn>(kWriterCreate);

        // Case 1: GetClassObject fails -> returns false
        {
            ++ctx.cases;
            fakeCom.mSucceed = false;
            cTSArchiveWriter *a = origCreate();
            cTSArchiveWriter *b = cTSArchiveWriterAdapters::Create();
            const bool ra = CallSlot<bool>(a, 12, uint8_t(1));
            const bool rb = CallSlot<bool>(b, 12, uint8_t(1));
            CallSlot<cTSArchiveWriter *>(a, 13, 1u);
            CallSlot<cTSArchiveWriter *>(b, 13, 1u);
            if (ra != false || rb != false) {
                cleanup();
                ctx.Fail("Write GetClassObject fail mismatch");
                return;
            }
        }

        // Case 2: WriteHeader fails -> original returns true without opening file
        // ORIGINAL-BUG: 0xccbb82..0xccbb98 — Write() leaves result=true when WriteHeader() returns false
        {
            ++ctx.cases;
            fakeCom.mSucceed = true;
            fakeCom.mFailWriter = true;
            cTSArchiveWriter *a = origCreate();
            cTSArchiveWriter *b = cTSArchiveWriterAdapters::Create();
            const bool ra = CallSlot<bool>(a, 12, uint8_t(1));
            const bool rb = CallSlot<bool>(b, 12, uint8_t(1));
            CallSlot<cTSArchiveWriter *>(a, 13, 1u);
            CallSlot<cTSArchiveWriter *>(b, 13, 1u);
            if (ra != rb || ra != true) {
                cleanup();
                ctx.Fail("Write WriteHeader fail mismatch (ra=%d rb=%d)", ra, rb);
                return;
            }
        }

        // Case 3: Full real archive write to disk (2 files + extras), compare exact bytes
        {
            ++ctx.cases;
            fakeCom.mSucceed = true;
            fakeCom.mFailWriter = false;
            const std::string outPathA = tmp.Path("outA.Sims2Pack");
            const std::string outPathB = tmp.Path("outB.Sims2Pack");
            cRZString sOutA(outPathA.c_str()), sOutB(outPathB.c_str());

            cTSArchiveWriter *a = origCreate();
            cTSArchiveWriter *b = cTSArchiveWriterAdapters::Create();
            CallSlot<bool>(a, 3, static_cast<const cIGZString *>(&sOutA));
            CallSlot<bool>(b, 3, static_cast<const cIGZString *>(&sOutB));
            populate(a, true);
            populate(b, true);

            const bool ra = CallSlot<bool>(a, 12, uint8_t(1));
            const bool rb = CallSlot<bool>(b, 12, uint8_t(1));
            CallSlot<cTSArchiveWriter *>(a, 13, 1u);
            CallSlot<cTSArchiveWriter *>(b, 13, 1u);

            const std::string bytesA = ReadAllBytes(outPathA);
            const std::string bytesB = ReadAllBytes(outPathB);
            if (!ra || ra != rb || bytesA.empty() || bytesA != bytesB) {
                cleanup();
                ctx.Fail("Write full archive mismatch (ra=%d rb=%d lenA=%zu lenB=%zu)", ra, rb, bytesA.size(),
                         bytesB.size());
                return;
            }
        }

        // Case 4: Unopenable output path -> returns false
        {
            ++ctx.cases;
            fakeCom.mSucceed = true;
            fakeCom.mFailWriter = false;
            cRZString badPath((tmp.mPath + "\\nonexistent_sub\\out.Sims2Pack").c_str());
            cTSArchiveWriter *a = origCreate();
            cTSArchiveWriter *b = cTSArchiveWriterAdapters::Create();
            CallSlot<bool>(a, 3, static_cast<const cIGZString *>(&badPath));
            CallSlot<bool>(b, 3, static_cast<const cIGZString *>(&badPath));
            const bool ra = CallSlot<bool>(a, 12, uint8_t(1));
            const bool rb = CallSlot<bool>(b, 12, uint8_t(1));
            CallSlot<cTSArchiveWriter *>(a, 13, 1u);
            CallSlot<cTSArchiveWriter *>(b, 13, 1u);
            if (ra != false || rb != false) {
                cleanup();
                ctx.Fail("Write bad path mismatch");
                return;
            }
        }

        cleanup();
    }
}

// ============================================================================
// 4. cTSArchiveWriterAdapters trap-vtable test
// ============================================================================
DIFF_TEST(TSArchiveWriter_Adapters, 0xccbff0)
{
    // Covers adapter non-virtual dispatch for: 0xccb620, 0xccbff0, 0xccc250, 0xcc9e80,
    // 0xcc9db0, 0xcc9f30, 0xcca090, 0xcca1c0, 0xccbb20, 0xcc9d50, 0xccc430
    HeapScope heap;
    FileAndStringPatches patches;
    TempDir tmp;
    const std::string f1 = tmp.MakeFile("ad.package", "adapter_data");

    using CtorFn = cTSArchiveWriter *(__thiscall *)(void *);
    alignas(cTSArchiveWriter) uint8_t buf[sizeof(cTSArchiveWriter)];
    cTSArchiveWriter *obj = ctx.Original<CtorFn>(kWriterCtor)(buf);

    void *trappedVt[14];
    std::memcpy(trappedVt, shape::GameVTable(cTSArchiveWriter::kVTable), sizeof(trappedVt));
    trappedVt[0] = reinterpret_cast<void *>(&Trap8);
    trappedVt[3] = reinterpret_cast<void *>(&Trap4);
    trappedVt[5] = reinterpret_cast<void *>(&Trap4);
    trappedVt[7] = reinterpret_cast<void *>(&Trap20);
    trappedVt[9] = reinterpret_cast<void *>(&Trap12);
    trappedVt[10] = reinterpret_cast<void *>(&Trap4);
    trappedVt[11] = reinterpret_cast<void *>(&Trap4);
    trappedVt[12] = reinterpret_cast<void *>(&Trap4);
    trappedVt[13] = reinterpret_cast<void *>(&Trap4);
    shape::VTableAt(obj, 0) = trappedVt;

    ++ctx.cases;
    gTrapHit = false;
    void *out = nullptr;
    if (!cTSArchiveWriterAdapters::QueryInterface(obj, nullptr, cITSArchiveWriter::kIid, &out) || out != obj) {
        ctx.Fail("Adapter QI failed");
        return;
    }
    cRZString path(tmp.Path("ad_out").c_str()), type("lot"), file(f1.c_str()), ver("1"), desc("d");
    const uint32_t g[4] = {1, 2, 3, 4};
    if (!cTSArchiveWriterAdapters::SetFileName(obj, nullptr, &path) ||
        !cTSArchiveWriterAdapters::SetType(obj, nullptr, &type) ||
        !cTSArchiveWriterAdapters::AddFile(obj, nullptr, &type, &file, g, &ver, &desc)) {
        ctx.Fail("Adapter Set/AddFile failed");
        return;
    }
    trappedVt[8] = reinterpret_cast<void *>(&Trap4);
    cTSArchiveFileInfo info;
    info.mType.mString = "lot";
    info.mFileName.mString = f1;
    if (!cTSArchiveWriterAdapters::AddFileInfo(obj, nullptr, &info)) {
        ctx.Fail("Adapter AddFileInfo failed");
        return;
    }
    cRZString lang("en"), ltext("lt"), pack("EP1"), gv("1.18");
    if (!cTSArchiveWriterAdapters::AddLocaleDescription(obj, nullptr, g, &lang, &ltext) ||
        !cTSArchiveWriterAdapters::AddRequiredPack(obj, nullptr, &pack) ||
        !cTSArchiveWriterAdapters::SetGameVersion(obj, nullptr, &gv)) {
        ctx.Fail("Adapter Locale/Pack/Ver failed");
        return;
    }
    ScriptedXmlWriter xml;
    if (!cTSArchiveWriterAdapters::WriteHeader(obj, nullptr, &xml)) {
        ctx.Fail("Adapter WriteHeader failed");
        return;
    }
    {
        FakeArchiveCOM fakeCom;
        fakeCom.mSucceed = false;
        gActiveCOM = &fakeCom;
        shape::CodePatch comPatchOurs{reinterpret_cast<void *>(&GZCOM), reinterpret_cast<const void *>(&FakeGZCOM)};
        if (cTSArchiveWriterAdapters::Write(obj, nullptr, 1u) != false) {
            gActiveCOM = nullptr;
            ctx.Fail("Adapter Write failed");
            return;
        }
        gActiveCOM = nullptr;
    }
    cTSArchiveWriterAdapters::DeletingDestruct(obj, nullptr, 0u);
    if (gTrapHit) {
        ctx.Fail("Adapter dispatched through vtable trap!");
        return;
    }
}

// ============================================================================
// 5. cTSArchiveXMLHandler: all 6 MI faces, adjustor thunks, helpers, and XML parsing
// ============================================================================
DIFF_TEST(TSArchiveXMLHandler_SlotsAndParsing, 0xccada0)
{
    // Covers: 0xcc8120, 0xcc8bd0, 0xcc9b90, 0xcc9d80, 0xccb650, 0xccb230, 0xccada0,
    //         0xccace0, 0xccba00, 0xccac60, 0xccab00, plus MI QI thunks
    //         0xccb6b5, 0xccb6bd, 0xccb6d5, 0xccb6c5, 0xccb6cd
    HeapScope heap;
    FileAndStringPatches patches;

    // A. XmlElement ctor (0xcc8120) directly: empty, multiple pairs, duplicate key
    {
        using ElemCtorFn = cTSArchiveXMLHandler::XmlElement *(__thiscall *)(void *, uint32_t, const char **);
        auto origElemCtor = ctx.Original<ElemCtorFn>(kXmlElemCtor);

        const char *emptyAttrs[] = {nullptr};
        const char *dupAttrs[] = {"type", "lot", "lang", "en", "type", "ignored_dup", nullptr};
        const char **cases[] = {emptyAttrs, dupAttrs};
        for (const char **attrs : cases) {
            ++ctx.cases;
            alignas(cTSArchiveXMLHandler::XmlElement) uint8_t memA[sizeof(cTSArchiveXMLHandler::XmlElement)];
            alignas(cTSArchiveXMLHandler::XmlElement) uint8_t memB[sizeof(cTSArchiveXMLHandler::XmlElement)];
            auto *ea = origElemCtor(memA, cTSArchiveXMLHandler::kTagSims2Package, attrs);
            auto *eb = cTSArchiveXMLHandlerAdapters::ConstructElement(memB, nullptr,
                                                                      cTSArchiveXMLHandler::kTagSims2Package, attrs);
            if (ea->mTagId != eb->mTagId || ea->mText.mString != eb->mText.mString ||
                !EqualStringMap(ea->mAttributes, eb->mAttributes)) {
                ea->~XmlElement();
                eb->~XmlElement();
                ctx.Fail("XmlElement ctor mismatch");
                return;
            }
            ea->~XmlElement();
            eb->~XmlElement();
        }
    }

    // B. Construct both handlers (orig via 0xcc8bd0 on heap, ours via new)
    std::vector<cTSArchiveReaderFileEntry> filesA, filesB;
    std::vector<cRZString> packsA, packsB, versA, versB;
    cRZString typeA, typeB;
    uint32_t codeVerA = 0, codeVerB = 0, archVerA = 0, archVerB = 0;

    using HandlerCtorFn = cTSArchiveXMLHandler *(__thiscall *)(void *, std::vector<cTSArchiveReaderFileEntry> *,
                                                               std::vector<cRZString> *, std::vector<cRZString> *,
                                                               cRZString *, uint32_t *, uint32_t *);
    auto origCtor = ctx.Original<HandlerCtorFn>(kXmlHandlerCtor);

    void *rawA = ::operator new(sizeof(cTSArchiveXMLHandler));
    cTSArchiveXMLHandler *hA = origCtor(rawA, &filesA, &packsA, &versA, &typeA, &codeVerA, &archVerA);
    auto *hB = new cTSArchiveXMLHandler(&filesB, &packsB, &versB, &typeB, &codeVerB, &archVerB);

    // C. Test QueryInterface / AddRef / Release through ALL 6 MI faces (+0, +4, +8, +12, +16, +20)
    const uint32_t faceOffsets[6] = {0, 4, 8, 12, 16, 20};
    const uint32_t validIids[7] = {
        1u,
        cTSArchiveXMLHandler::kIidContentHandler,
        cTSArchiveXMLHandler::kIidCommentHandler,
        cTSArchiveXMLHandler::kIidDefaultHandler,
        cTSArchiveXMLHandler::kIidDtdHandler,
        cTSArchiveXMLHandler::kIidExternalEntityReferenceHandler,
        cTSArchiveXMLHandler::kIidProcessingInstructionHandler,
    };
    const uint32_t expectedOffset[7] = {0, 0, 4, 8, 12, 16, 20};

    for (unsigned f = 0; f < 6; ++f) {
        void *faceA = reinterpret_cast<uint8_t *>(hA) + faceOffsets[f];
        void *faceB = reinterpret_cast<uint8_t *>(hB) + faceOffsets[f];

        for (unsigned k = 0; k < 7; ++k) {
            ++ctx.cases;
            void *outA = nullptr, *outB = nullptr;
            const bool ra = CallSlot<bool>(faceA, 0, validIids[k], &outA);
            const bool rb = CallSlot<bool>(faceB, 0, validIids[k], &outB);
            const ptrdiff_t offA = reinterpret_cast<uint8_t *>(outA) - reinterpret_cast<uint8_t *>(hA);
            const ptrdiff_t offB = reinterpret_cast<uint8_t *>(outB) - reinterpret_cast<uint8_t *>(hB);
            if (!ra || !rb || offA != static_cast<ptrdiff_t>(expectedOffset[k]) || offA != offB ||
                hA->mRefCount != hB->mRefCount) {
                ctx.Fail("MI QI mismatch face=%u iid=0x%x", f, validIids[k]);
                return;
            }
        }
        ++ctx.cases;
        void *badA = reinterpret_cast<void *>(0x1234), *badB = reinterpret_cast<void *>(0x1234);
        if (CallSlot<bool>(faceA, 0, 0xdeadbeefu, &badA) != false ||
            CallSlot<bool>(faceB, 0, 0xdeadbeefu, &badB) != false) {
            ctx.Fail("MI QI invalid iid mismatch face=%u", f);
            return;
        }
        if (CallSlot<uint32_t>(faceA, 1) != CallSlot<uint32_t>(faceB, 1) ||
            CallSlot<uint32_t>(faceA, 2) != CallSlot<uint32_t>(faceB, 2)) {
            ctx.Fail("MI AddRef/Release mismatch face=%u", f);
            return;
        }
    }

    // D. Test all default return-true slots on face +0 (slots 6-11) and secondary faces (+4..+20 slot 3)
    ++ctx.cases;
    if (CallSlot<bool>(hA, 6) != CallSlot<bool>(hB, 6) || CallSlot<bool>(hA, 7) != CallSlot<bool>(hB, 7) ||
        CallSlot<bool>(hA, 8, 1u, 2u) != CallSlot<bool>(hB, 8, 1u, 2u) ||
        CallSlot<bool>(hA, 9, 3u) != CallSlot<bool>(hB, 9, 3u) ||
        CallSlot<bool>(hA, 10, "e", "t") != CallSlot<bool>(hB, 10, "e", "t") ||
        CallSlot<bool>(hA, 11, "n", "b", "s", "p") != CallSlot<bool>(hB, 11, "n", "b", "s", "p") ||
        CallSlot<bool>(reinterpret_cast<uint8_t *>(hA) + 4, 3, "c") !=
            CallSlot<bool>(reinterpret_cast<uint8_t *>(hB) + 4, 3, "c") ||
        CallSlot<bool>(reinterpret_cast<uint8_t *>(hA) + 8, 3, "d", 1u) !=
            CallSlot<bool>(reinterpret_cast<uint8_t *>(hB) + 8, 3, "d", 1u) ||
        CallSlot<bool>(reinterpret_cast<uint8_t *>(hA) + 12, 3, "e", "b", "s", "p", "n") !=
            CallSlot<bool>(reinterpret_cast<uint8_t *>(hB) + 12, 3, "e", "b", "s", "p", "n") ||
        CallSlot<bool>(reinterpret_cast<uint8_t *>(hA) + 16, 3, 1u, 2u, 3u, 4u, 5u) !=
            CallSlot<bool>(reinterpret_cast<uint8_t *>(hB) + 16, 3, 1u, 2u, 3u, 4u, 5u) ||
        CallSlot<bool>(reinterpret_cast<uint8_t *>(hA) + 20, 3, "t", "d") !=
            CallSlot<bool>(reinterpret_cast<uint8_t *>(hB) + 20, 3, "t", "d")) {
        ctx.Fail("Default return-true slot mismatch");
        return;
    }

    // E. Test LookupTag (0xccac60) on all 20 tags + unknown
    using LookupFn = uint32_t(__thiscall *)(const cTSArchiveXMLHandler *, const char *);
    auto origLookup = ctx.Original<LookupFn>(kXmlHandlerLookup);
    const char *allTags[] = {
        "Sims2Package", "RequiredPacks", "ContentPack", "ArchiveVersion", "GameVersion", "CodeVersion",
        "PackagedFile", "Name",          "Length",      "Type",           "Identifiers", "Crc",
        "Guid",         "Version",       "Offset",      "AssetId",        "DisplayName", "Description",
        "LocaleText",   "language",      "UnknownTag",  "",
    };
    for (const char *tag : allTags) {
        ++ctx.cases;
        if (origLookup(hA, tag) != static_cast<uint32_t>(hB->LookupTag(tag))) {
            ctx.Fail("LookupTag mismatch on '%s'", tag);
            return;
        }
    }

    // F. Drive full XML event stream through StartElement / CharacterData / EndElement
    const char *noAttrs[] = {nullptr};
    const char *pkgAttrs[] = {"type", "lot", nullptr};
    const char *langEnAttrs[] = {"language", "en", nullptr};
    const char *langEsAttrs[] = {"language", "es", nullptr};

    auto start = [&](const char *name, const char **attrs) {
        CallSlot<bool>(hA, 3, name, attrs, 0u, 0u);
        CallSlot<bool>(hB, 3, name, attrs, 0u, 0u);
    };
    auto chars = [&](const char *text) {
        const uint32_t len = static_cast<uint32_t>(std::strlen(text));
        CallSlot<bool>(hA, 5, text, len);
        CallSlot<bool>(hB, 5, text, len);
    };
    auto end = [&](const char *name) {
        CallSlot<bool>(hA, 4, name);
        CallSlot<bool>(hB, 4, name);
    };

    chars("ignored_empty");

    hA->mLanguage.mString = "es";
    hB->mLanguage.mString = "es";

    start("Sims2Package", pkgAttrs);
    chars("ignored_root_ws");

    start("ArchiveVersion", noAttrs); chars("1"); end("ArchiveVersion");
    start("CodeVersion", noAttrs); chars("17"); end("CodeVersion");

    start("RequiredPacks", noAttrs);
    chars("ignored_rp_ws");
    start("ContentPack", noAttrs); chars("EP"); chars("1"); end("ContentPack");
    start("ContentPack", noAttrs); chars("EP2"); end("ContentPack");
    end("RequiredPacks");

    start("ContentPack", noAttrs); chars("IGNORED"); end("ContentPack");
    start("GameVersion", noAttrs); chars("1.0,2.1,3.2"); end("GameVersion");

    start("PackagedFile", noAttrs);
    chars("ignored_pf_ws");

    using AncestorFn = uint32_t(__thiscall *)(const cTSArchiveXMLHandler *, uint32_t);
    auto origAncestor = ctx.Original<AncestorFn>(kXmlHandlerAncestor);
    for (uint32_t d = 0; d < 4; ++d) {
        ++ctx.cases;
        if (origAncestor(hA, d) != static_cast<uint32_t>(hB->GetAncestorTag(d))) {
            ctx.Fail("GetAncestorTag mismatch at depth=%u", d);
            return;
        }
    }

    start("Name", noAttrs); chars("lot1.package"); end("Name");
    start("Length", noAttrs); chars("4096"); end("Length");
    start("Type", noAttrs); chars("lot"); end("Type");
    start("Offset", noAttrs); chars("128"); end("Offset");
    start("Identifiers", noAttrs);
    start("Crc", noAttrs); chars("00000001000000020000000300000004"); end("Crc");
    start("Crc", noAttrs); chars("ffffffffffffffffffffffffffffffff"); end("Crc");
    start("Guid", noAttrs); chars("deadbeef1234567890abcdef01020304"); end("Guid");
    start("Version", noAttrs); chars("2.5"); end("Version");
    end("Identifiers");
    start("AssetId", noAttrs); chars("unused"); end("AssetId");
    start("UnknownElem", noAttrs); chars("ignored"); end("UnknownElem");
    start("DisplayName", noAttrs); chars("First Name"); end("DisplayName");
    start("DisplayName", noAttrs); chars("Second Name Ignored"); end("DisplayName");
    start("Description", noAttrs); chars("Base Desc"); end("Description");
    start("Description", noAttrs); chars("Second Desc Ignored"); end("Description");
    start("LocaleText", langEnAttrs); chars("Wrong Lang"); end("LocaleText");
    start("LocaleText", noAttrs); chars("No Lang Attr"); end("LocaleText");
    start("LocaleText", langEsAttrs); chars("Spanish Override"); end("LocaleText");
    end("PackagedFile");

    hA->mLanguage.mString.clear();
    hB->mLanguage.mString.clear();
    start("PackagedFile", noAttrs);
    start("Name", noAttrs); chars("file2.package"); end("Name");
    start("Crc", noAttrs); chars("000000000000000000000000000000ff"); end("Crc");
    start("Crc", noAttrs); chars("11111111222222223333333344444444"); end("Crc");
    start("Version", noAttrs); chars("3"); end("Version");
    start("Description", noAttrs); chars("Keep Me"); end("Description");
    start("LocaleText", langEsAttrs); chars("Should Not Override"); end("LocaleText");
    end("PackagedFile");

    // Misplaced tags outside PackagedFile / Identifiers must be ignored by ancestor guards
    start("Name", noAttrs); chars("misplaced.package"); end("Name");
    start("Length", noAttrs); chars("9999"); end("Length");
    start("Type", noAttrs); chars("misplaced_type"); end("Type");
    start("Offset", noAttrs); chars("777"); end("Offset");
    start("Version", noAttrs); chars("9.9"); end("Version");
    start("Guid", noAttrs); chars("1234567890abcdef1234567890abcdef"); end("Guid");

    end("Sims2Package");

    ++ctx.cases;
    if (!EqualFileInfo(hA->mCurrentFile, hB->mCurrentFile) || hA->mCurrentFileOffset != hB->mCurrentFileOffset) {
        ctx.Fail("XMLHandler misplaced-tag guard mismatch");
        return;
    }

    hA->mCurrentFile.mLength = 777;
    hB->mCurrentFile.mLength = 777;
    hA->mCurrentFileOffset = 888;
    hB->mCurrentFileOffset = 888;
    ctx.Original<void(__thiscall *)(cTSArchiveXMLHandler *)>(kXmlHandlerReset)(hA);
    hB->ResetCurrentFile();

    ++ctx.cases;
    if (!EqualReaderEntries(filesA, filesB) || !EqualStringVec(packsA, packsB) || !EqualStringVec(versA, versB) ||
        typeA.mString != typeB.mString || codeVerA != codeVerB || archVerA != archVerB ||
        !EqualFileInfo(hA->mCurrentFile, hB->mCurrentFile) || hA->mCurrentFileOffset != hB->mCurrentFileOffset) {
        ctx.Fail("XMLHandler parsed output mismatch");
        return;
    }

    // Final Release through secondary face (+20) frees both handlers (0x120 bytes)
    ++ctx.cases;
    while (hA->mRefCount > 1) {
        CallSlot<uint32_t>(hA, 2);
        CallSlot<uint32_t>(hB, 2);
    }
    gWatchedFree = hA;
    gWatchedFreeSize = 0;
    const uint32_t finA = CallSlot<uint32_t>(reinterpret_cast<uint8_t *>(hA) + 20, 2);
    const size_t freedA = gWatchedFreeSize;

    gWatchedFree = hB;
    gWatchedFreeSize = 0;
    const uint32_t finB = CallSlot<uint32_t>(reinterpret_cast<uint8_t *>(hB) + 20, 2);
    const size_t freedB = gWatchedFreeSize;
    if (finA != 0 || finB != 0 || freedA != sizeof(cTSArchiveXMLHandler) || freedB != sizeof(cTSArchiveXMLHandler)) {
        ctx.Fail("XMLHandler final Release free mismatch: a=(%u,%zu) b=(%u,%zu)", finA, freedA, finB, freedB);
        return;
    }
}

// ============================================================================
// 6. cTSArchiveXMLHandlerAdapters trap-vtable test
// ============================================================================
DIFF_TEST(TSArchiveXMLHandler_Adapters, 0xccb650)
{
    // Covers adapter non-virtual dispatch for: 0xccb650, 0xccb230, 0xccada0, 0xccace0,
    // 0xcc9d80, 0xcc8bd0, 0xcc9b90, 0xccba00, 0xccac60, 0xccab00
    HeapScope heap;
    FileAndStringPatches patches;

    std::vector<cTSArchiveReaderFileEntry> files;
    std::vector<cRZString> packs, vers;
    cRZString type;
    uint32_t codeVer = 0, archVer = 0;

    alignas(cTSArchiveXMLHandler) uint8_t buf[sizeof(cTSArchiveXMLHandler)];
    cTSArchiveXMLHandler *obj = cTSArchiveXMLHandlerAdapters::Construct(buf, nullptr, &files, &packs, &vers, &type,
                                                                        &codeVer, &archVer);

    void *trappedVt[13];
    std::memcpy(trappedVt, shape::GameVTable(cTSArchiveXMLHandler::kVTableContent), sizeof(trappedVt));
    trappedVt[0] = reinterpret_cast<void *>(&Trap8);
    trappedVt[3] = reinterpret_cast<void *>(&Trap16);
    trappedVt[4] = reinterpret_cast<void *>(&Trap4);
    trappedVt[5] = reinterpret_cast<void *>(&Trap8);
    trappedVt[12] = reinterpret_cast<void *>(&Trap4);
    shape::VTableAt(obj, 0) = trappedVt;

    ++ctx.cases;
    gTrapHit = false;
    void *out = nullptr;
    if (!cTSArchiveXMLHandlerAdapters::QueryInterface(obj, nullptr, cTSArchiveXMLHandler::kIidCommentHandler, &out) ||
        out != reinterpret_cast<uint8_t *>(obj) + 4) {
        ctx.Fail("XMLHandler adapter QI failed");
        return;
    }
    const char *attrs[] = {nullptr};
    if (!cTSArchiveXMLHandlerAdapters::StartElement(obj, nullptr, "ArchiveVersion", attrs, 0, 0) ||
        !cTSArchiveXMLHandlerAdapters::CharacterData(obj, nullptr, "42", 2) ||
        cTSArchiveXMLHandlerAdapters::LookupTag(obj, nullptr, "ArchiveVersion") !=
            cTSArchiveXMLHandler::kTagArchiveVersion ||
        cTSArchiveXMLHandlerAdapters::GetAncestorTag(obj, nullptr, 0) != cTSArchiveXMLHandler::kTagArchiveVersion ||
        !cTSArchiveXMLHandlerAdapters::EndElement(obj, nullptr, "ArchiveVersion") || archVer != 42u) {
        ctx.Fail("XMLHandler adapter parsing failed");
        return;
    }
    cTSArchiveXMLHandlerAdapters::ResetCurrentFile(obj, nullptr);
    cTSArchiveXMLHandlerAdapters::DeletingDestruct(obj, nullptr, 0u);
    if (gTrapHit) {
        ctx.Fail("XMLHandler adapter dispatched through vtable trap!");
        return;
    }
}

} // namespace
