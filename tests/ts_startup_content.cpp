// cTSStartupController's content steps: InstallStagedObjects 0xc3e374, InstallStagedSkins 0xc3ea24, InstallStagedPatterns
// 0xc3f189, OpenContentLog 0xc3f885, ReadContentLog 0xc3fa67 (with its body 0xc3dea8 and the handler's attachment 0xc3e295),
// AddStagingDirectoryOption 0xc3faaf, CopyOptionDirectories 0xc3d9df and CopyUSToUKEnglishNames 0xc3d49a. Both sides run in the
// same small world (startup_content_world.h); its log, the files left in the sandbox and the controller's state are compared.
//
// Narrowings (states the originals crash, leak or read rubbish in; ours alone is run there):
//   - InstallStagedObjects (0xc3e374), InstallStagedSkins (0xc3ea24), InstallStagedPatterns (0xc3f189):
//     * an installed package that can't be opened, a version text list that can't be loaded, or a content log without a writer
//       (mContentLogWriter at +0xf8): the originals dereference a null pointer; ours leaves the step, takes no version, or skips writing;
//     * a version record shorter than "SCVersion" (10 bytes): the originals compare past the heap allocation; ours ends the search;
//     * leak fix: all three originals allocate the version record buffer and never free it; ours uses a local std::vector<char>.
//   - AddStagingDirectoryOption (0xc3faaf): when the registry key lacks StagingDir (0xc3fb71-0xc3fb85 ignores RegQueryValueExA's
//     error and calls strlen on the uninitialised stack buffer) or holds a value filling the 0x400-byte buffer without NUL,
//     ours keeps the default directory (tested on ours alone).
// Not compared: the package's GetSegmentGroup call whose result the installers drop, and the order of the reference counting
// (only that every reference is given back).
#include "startup_content_world.h"

#include "ts_services_fixture.h"

#include "app/AppServices2.h"
#include "app/SpecialFolders.h"
#include "gz/cGZAny.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPropertySet.h"
#include "rz/PathFileOps.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "ts/cTSAppCommonImpl.h"
#include "ts/cTSStartupController.h"
#include "ts/cTSStartupControllerManifest.h"
#include "ui/cTSUIServiceManager.h"

#include <set>

namespace startup_content {

using Ctrl = cTSStartupController;
using Step = void(__fastcall *)(Ctrl *, void *);

struct FakeWriter : cIGZXmlWriter {
    bool QueryInterface(uint32_t, void **) override { Unscripted("writer", "QueryInterface"); }
    uint32_t AddRef() override { return Counted(1); }
    uint32_t Release() override { return Counted(-1); }
    bool StartDocument() override { return Write("document"); }
    bool StartElement(const char *name) override { return Write("<" + std::string(name)); }
    bool EndElement(const char *name) override { return Write(std::string(name) + ">"); }
    bool StartProcessingInstruction(const char *) override { Unscripted("writer", "StartProcessingInstruction"); }
    bool EndProcessingInstruction() override { Unscripted("writer", "EndProcessingInstruction"); }
    bool Attribute(const char *name, const char *value) override { return Write(std::string(name) + "=" + value); }
    bool Text(const char *) override { Unscripted("writer", "Text"); }
    bool CData(const char *) override { Unscripted("writer", "CData"); }
    bool Comment(const char *) override { Unscripted("writer", "Comment"); }

private:
    static bool Write(const std::string &what)
    {
        Log("xml %s", what.c_str());
        return true;
    }
};

void LogController(const Ctrl &controller)
{
    for (const auto &[name, version] : controller.mInstalledVersions) Log("installed %s = %s", name.ToChar(), version.ToChar());
    Log("log path %s, values %u", Shown(controller.mLogPath.ToChar()).c_str(),
        static_cast<unsigned>(controller.mUnidentifiedfc.size()));
}

// ---- the three installers ----

struct InstallerCase {
    uint32_t rva;
    void (Ctrl::*ours)();
    uint32_t stagingOption, installOption;
    uint32_t type;    // a record type the installer treats specially
    const char *name; // the installed package
};
constexpr InstallerCase kInstallers[] = {
    {0xc3e374, &Ctrl::InstallStagedObjects, 0x543599d6, 0xd431eedd, 0x4f424a44, "SCObjects"},
    {0xc3ea24, &Ctrl::InstallStagedSkins, 0x74876d49, 0xf431eeea, 0xac506764, "SCSkins"},
    {0xc3f189, &Ctrl::InstallStagedPatterns, 0x3505f6c3, 0x3505f6b5, 0xcca8e925, "SCPatterns"},
};
constexpr uint32_t kTextList = 0x53545223, kVersionInstance = 0xff648785;
const std::string kVersionRecord("SCVersion\0\x01rest", 15);

using Prepare = void (*)(const InstallerCase &, FakePersist &, Ctrl &);

// One side: `prepare` fills the world and the controller.
enum Side { kOriginal, kOurs };
Lines RunInstaller(difftest::Context &ctx, const InstallerCase &installer, Prepare prepare, Side side, bool withWriter = true)
{
    gLog.clear();
    gLiveReferences = 0;
    difftest::EmptySandbox();
    gOptions = {{installer.stagingOption, Box("staged\\")}, {installer.installOption, Box("installed\\deep\\")}};
    FakePersist persist;
    persist.AddPackage(installer.name);
    CellPatch service(0x10faf6c, &persist);
    FakeWriter writer;
    {
        Ctrl controller;
        if (withWriter) controller.mLogWriter = &writer;
        prepare(installer, persist, controller);
        if (side == kOriginal) ctx.Original<Step>(installer.rva)(&controller, nullptr);
        else (controller.*installer.ours)();
        LogController(controller);
    }
    LogFiles();
    Log("references left %d", gLiveReferences);
    return gLog;
}
Lines CompareInstaller(difftest::Context &ctx, const InstallerCase &installer, const char *what, Prepare prepare)
{
    const Lines original = RunInstaller(ctx, installer, prepare, kOriginal);
    const Lines ours = RunInstaller(ctx, installer, prepare, kOurs);
    const std::string label = std::string(installer.name) + " " + what;
    Compare(ctx, label, original, ours);
    if (!Has(ours, "references left 0")) ctx.Fail("%s: references left", label.c_str());
    return ours;
}

FakePackage &Stage(FakePersist &persist, const std::string &name)
{
    MakeFile("staged\\" + name + ".package", "staged " + name);
    return persist.AddPackage(name);
}
// A version text list in `package`, giving `version`.
void AddVersion(FakePersist &persist, FakePackage &package, const std::string &version, uint32_t group = 7)
{
    package.Add(kTextList, group, kVersionInstance, 0, kVersionRecord);
    persist.AddTexts("texts of " + package.mSegment.mName, {kTextList, group, kVersionInstance, 0}).mTexts[{1, -1}] = version;
}

DIFF_TEST(StartupContent_InstallNothing, 0xc3e374)
{
    svcfx::AllocatorScope allocator;
    OptionScope options;
    for (const InstallerCase &installer : kInstallers) {
        const Lines none = CompareInstaller(ctx, installer, "without a staging directory",
                                            [](const InstallerCase &, FakePersist &, Ctrl &) {});
        if (Has(none, "open")) ctx.Fail("a package opened without a staging directory");
        const Lines empty = CompareInstaller(ctx, installer, "without packages",
                                             [](const InstallerCase &, FakePersist &, Ctrl &) {
                                                 MakeFile("staged\\readme.txt", "no package");
                                             });
        if (Has(empty, "open") || Has(empty, "installed\\")) ctx.Fail("an install without packages");
    }
}

// Every kind of staged package at once; the directory lists them by name.
void PreparePackages(const InstallerCase &installer, FakePersist &persist, Ctrl &controller)
{
    using Version = std::pair<const char *, const char *>;
    MakeFile("installed\\deep\\old.txt", "kept");
    for (const auto &[name, version] : {Version("b_older", "2.0"), Version("c_same", "1.A"), Version("d_newer", "1.0"),
                                        Version("e_unversioned", "1.0"), Version("f_text", "ALPHA")}) {
        controller.mInstalledVersions[cRZString(name)].mString = version;
    }

    FakePackage &fresh = Stage(persist, "a_fresh");
    fresh.Add(0x11, 0x21, 0x31, 0x41);
    for (uint32_t i = 0; i < 4; ++i) fresh.Add(installer.type, 0x100 + i, 0x200 + i, i);
    AddVersion(persist, fresh, "1.5");
    fresh.Add(0x12, 0x22, 0x32);
    persist.AddResource("entry0", {installer.type, 0x100, 0x200, 0});
    persist.AddResource("entry1", {installer.type, 0x101, 0x201, 1});
    persist.AddResource("plain", {0x11, 0x21, 0x31, 0x41});

    for (const auto &[name, version] : {Version("b_older", "1.9"), Version("c_same", "1.a"), Version("d_newer", "1.1"),
                                        Version("f_text", "beta"), Version("g_unknown", "")}) {
        const auto letter = static_cast<uint32_t>(name[0]);
        FakePackage &package = Stage(persist, name);
        AddVersion(persist, package, version, 0x500 + letter);
        package.Add(0x99, letter, 1);
    }
    Stage(persist, "e_unversioned").Add(0x99, 'e', 1);
    Stage(persist, "h_empty");
    MakeFile("staged\\i_unreadable.package", "not opened");
    MakeFile("staged\\j_other.txt", "stays");
    MakeFile("staged\\k_dir.package\\inside.txt", "a directory of that name");
}

DIFF_TEST(StartupContent_InstallPackages, 0xc3ea24)
{
    svcfx::AllocatorScope allocator;
    OptionScope options;
    for (const InstallerCase &installer : kInstallers) {
        const Lines all = CompareInstaller(ctx, installer, "packages", &PreparePackages);
        for (const char *installed : {"copy 11-", "copy 99-64-", "copy 99-66-", "copy 99-67-"})
            if (!Has(all, installed)) ctx.Fail("%s: missing \"%s\"", installer.name, installed);
        for (const char *skipped : {"copy 99-62-", "copy 99-63-", "copy 99-65-"})
            if (Has(all, skipped)) ctx.Fail("%s: unexpected \"%s\"", installer.name, skipped);
        const bool remembers = installer.rva != 0xc3f189;
        if (Has(all, "installed d_newer = 1.1") != remembers) ctx.Fail("%s: the version of an update", installer.name);
        if (Has(all, "a_fresh.package =") || !Has(all, "j_other.txt = stays")) ctx.Fail("%s: files left", installer.name);
    }
}

// The version of one staged package: which record the search takes and where it stops.
DIFF_TEST(StartupContent_FindVersion, 0xc3f189)
{
    svcfx::AllocatorScope allocator;
    OptionScope options;
    struct Search {
        const char *what;
        const char *version; // the one found
        Prepare prepare;
    };
    static const Search kSearches[] = {
        {"other lists first", "7.0",
         [](const InstallerCase &, FakePersist &persist, Ctrl &) {
             FakePackage &package = Stage(persist, "p");
             package.Add(kTextList, 1, 0xff648784, 0, "some other list");
             package.Add(0x43545353, 1, kVersionInstance, 0, "another type");
             AddVersion(persist, package, "7.0");
         }},
        {"another name ends the search", "1.0",
         [](const InstallerCase &, FakePersist &persist, Ctrl &) {
             FakePackage &package = Stage(persist, "p");
             package.Add(kTextList, 1, kVersionInstance, 0, std::string("SCVersioN\0text", 14));
             AddVersion(persist, package, "7.0", 2);
         }},
        {"a longer name ends the search", "1.0",
         [](const InstallerCase &, FakePersist &persist, Ctrl &) {
             FakePackage &package = Stage(persist, "p");
             package.Add(kTextList, 1, kVersionInstance, 0, "SCVersion2 and more");
             AddVersion(persist, package, "7.0", 2);
         }},
        {"no size, then unreadable, then good", "7.0",
         [](const InstallerCase &, FakePersist &persist, Ctrl &) {
             FakePackage &package = Stage(persist, "p");
             package.mSegment.mRecords.push_back({{kTextList, 1, kVersionInstance, 0}, kVersionRecord, 0xffffffff});
             package.mSegment.mRecords.push_back({{kTextList, 2, kVersionInstance, 0}, kVersionRecord, 15, false});
             AddVersion(persist, package, "7.0", 3);
         }},
        {"exactly the name", "7.0",
         [](const InstallerCase &, FakePersist &persist, Ctrl &) {
             FakePackage &package = Stage(persist, "p");
             AddVersion(persist, package, "7.0");
             package.mSegment.mRecords.back().data.resize(10);
             package.mSegment.mRecords.back().size = 10;
         }},
    };
    for (const InstallerCase &installer : kInstallers) {
        for (const Search &search : kSearches) {
            const Lines log = CompareInstaller(ctx, installer, search.what, search.prepare);
            if (!Has(log, std::string("xml uContentVer=") + search.version))
                ctx.Fail("%s, %s: not version %s", installer.name, search.what, search.version);
        }
    }
}

// Resources that aren't persist resources: skins are checked, the other two save the null they get.
DIFF_TEST(StartupContent_NoPersistFace, 0xc3ea24)
{
    svcfx::AllocatorScope allocator;
    OptionScope options;
    for (const InstallerCase &installer : kInstallers) {
        const Lines log = CompareInstaller(
            ctx, installer, "no persist face", [](const InstallerCase &kind, FakePersist &persist, Ctrl &) {
                Stage(persist, "p").Add(kind.type, 1, 2);
                persist.AddResource("faceless", {kind.type, 1, 2, 0}).mIsPersistResource = false;
            });
        if (Has(log, "save <null>") == (installer.rva == 0xc3ea24)) ctx.Fail("%s: null resource", installer.name);
    }
}

// Ours alone: the states the originals can't survive (the narrowings above).
DIFF_TEST(StartupContent_InstallGuards, 0xc3e374)
{
    svcfx::AllocatorScope allocator;
    OptionScope options;
    for (const InstallerCase &installer : kInstallers) {
        const Lines closed = RunInstaller(
            ctx, installer,
            [](const InstallerCase &kind, FakePersist &persist, Ctrl &) {
                Stage(persist, "p").Add(1, 2, 3);
                persist.mPackages.erase(kind.name);
            },
            kOurs);
        if (Has(closed, "commit") || Has(closed, "copy") || !Has(closed, "p.package = staged p"))
            ctx.Fail("%s: installed without a package", installer.name);

        const Lines unlogged = RunInstaller(
            ctx, installer,
            [](const InstallerCase &, FakePersist &persist, Ctrl &) { Stage(persist, "p").Add(1, 2, 3); }, kOurs, false);
        if (!Has(unlogged, "copy 1-2-3-0") || Has(unlogged, "xml")) ctx.Fail("%s: without a log", installer.name);

        const Lines unloaded = RunInstaller(
            ctx, installer,
            [](const InstallerCase &, FakePersist &persist, Ctrl &) {
                Stage(persist, "p").Add(kTextList, 1, kVersionInstance, 0, kVersionRecord);
            },
            kOurs);
        if (!Has(unloaded, "xml uContentVer=1.0")) ctx.Fail("%s: a text list that can't be loaded", installer.name);

        const Lines cut = RunInstaller(
            ctx, installer,
            [](const InstallerCase &, FakePersist &persist, Ctrl &) {
                FakePackage &package = Stage(persist, "p");
                package.Add(kTextList, 1, kVersionInstance, 0, "SCVersion");
                AddVersion(persist, package, "7.0", 2);
            },
            kOurs);
        if (!Has(cut, "xml uContentVer=1.0")) ctx.Fail("%s: a cut version record", installer.name);
        for (const Lines *log : {&closed, &unlogged, &unloaded, &cut})
            if (!Has(*log, "references left 0")) ctx.Fail("%s: references left by a guard", installer.name);
    }
}

// ---- the content log ----

struct FakeFileWriter : cIGZXmlFileWriter {
    FakeWriter *mWriter = nullptr;
    const void *mExpectedStream = nullptr;

    bool QueryInterface(uint32_t riid, void **out) override
    {
        Log("file writer query %x", riid);
        *out = mWriter;
        Counted(1);
        return true;
    }
    uint32_t AddRef() override { return Counted(1); }
    uint32_t Release() override { return Counted(-1); }
    void SetStream(cIGZUnknown *stream, bool indent) override
    {
        Log("stream is the log file %d, indent %d", static_cast<const void *>(stream) == mExpectedStream, indent);
    }
};

struct FakeParser : cIGZExpatXmlParser {
    unsigned mAccepted = 6; // how many handlers it takes
    unsigned mAsked = 0;
    bool mParses = true;
    cIGZExpatContentHandler *mContent = nullptr;

    // The handler by its offset in the object, whose first face is the content handler.
    bool Take(const char *what, const void *face)
    {
        Log("parser takes %s +%d", what,
            static_cast<int>(static_cast<const char *>(face) - reinterpret_cast<const char *>(mContent)));
        return mAsked++ < mAccepted;
    }
    bool QueryInterface(uint32_t, void **) override { Unscripted("parser", "QueryInterface"); }
    uint32_t AddRef() override { return Counted(1); }
    uint32_t Release() override { return Counted(-1); }
    // The file is its own script: one call a line, "<name attribute value ...", "=text" or ">name".
    bool Parse(const char *data, uint32_t length, bool isFinal) override
    {
        const std::string text(data, length);
        Log("parse %s final %d", text.c_str(), isFinal);
        for (size_t at = 0; at < text.size();) {
            const size_t end = (std::min)(text.find('\n', at), text.size());
            const std::string line = text.substr(at + 1, end - at - 1);
            if (text[at] == '<') {
                StartElement(line);
            } else if (text[at] == '=') {
                mContent->CharacterData(line.data(), static_cast<uint32_t>(line.size()));
            } else {
                mContent->EndElement(line.c_str());
            }
            at = end + 1;
        }
        return mParses;
    }
    void StartElement(const std::string &line)
    {
        Lines words(1);
        for (char c : line) {
            if (c == ' ') {
                words.emplace_back();
            } else {
                words.back() += c;
            }
        }
        std::vector<const char *> attributes;
        for (size_t i = 1; i < words.size(); ++i) attributes.push_back(words[i].c_str());
        const auto count = static_cast<uint32_t>(attributes.size() / 2);
        attributes.push_back(nullptr);
        mContent->StartElement(words[0].c_str(), attributes.data(), count, count);
    }
    void *GetBuffer(uint32_t) override { Unscripted("parser", "GetBuffer"); }
    bool ParseBuffer(uint32_t, bool) override { Unscripted("parser", "ParseBuffer"); }
    bool SetEncoding(const cIGZString &) override { Unscripted("parser", "SetEncoding"); }
    bool SetIgnoreNamespaces(bool) override { Unscripted("parser", "SetIgnoreNamespaces"); }
    bool SetContentHandler(cIGZExpatContentHandler *handler) override
    {
        mContent = handler;
        return Take("content", handler);
    }
    bool SetExternalEntityReferenceHandler(cIGZExpatExternalEntityReferenceHandler *handler) override
    {
        return Take("external entities", handler);
    }
    bool SetDtdHandler(cIGZExpatDtdHandler *handler) override { return Take("dtd", handler); }
    bool SetCommentHandler(cIGZExpatCommentHandler *handler) override { return Take("comments", handler); }
    bool SetDefaultHandler(cIGZExpatDefaultHandler *handler) override { return Take("default", handler); }
    bool SetProcessingInstructionHandler(cIGZExpatProcessingInstructionHandler *handler) override
    {
        return Take("instructions", handler);
    }
    void PushHandlers(const char *) override { Unscripted("parser", "PushHandlers"); }
    void PopHandlers() override { Unscripted("parser", "PopHandlers"); }
    uint32_t GetErrorCode() override { Unscripted("parser", "GetErrorCode"); }
    bool GetErrorString(cIGZString &, uint32_t) override { Unscripted("parser", "GetErrorString"); }
    int32_t GetCurrentLineNumber() override { Unscripted("parser", "GetCurrentLineNumber"); }
    int32_t GetCurrentColumnNumber() override { Unscripted("parser", "GetCurrentColumnNumber"); }
    int32_t GetCurrentByteIndex() override { Unscripted("parser", "GetCurrentByteIndex"); }
    int32_t GetCurrentByteCount() override { Unscripted("parser", "GetCurrentByteCount"); }
    bool SetBase(const cIGZString &) override { Unscripted("parser", "SetBase"); }
    bool GetBase(cIGZString &) override { Unscripted("parser", "GetBase"); }
};

struct FakeCOM : cIGZCOM {
    void *mAnswer = nullptr;

    bool QueryInterface(uint32_t, void **) override { Unscripted("com", "QueryInterface"); }
    uint32_t AddRef() override { Unscripted("com", "AddRef"); }
    uint32_t Release() override { Unscripted("com", "Release"); }
    uint32_t GetClassObject(uint32_t classId, uint32_t iid, void **out) override
    {
        Log("class object %x as %x", classId, iid);
        if (mAnswer == nullptr) return 0;
        *out = mAnswer;
        return Counted(1);
    }
    cIGZFrameWork *FrameWork() override { Unscripted("com", "FrameWork"); }
    bool AddLibrary(const cIGZString &) override { Unscripted("com", "AddLibrary"); }
    void FreeUnusedLibraries() override { Unscripted("com", "FreeUnusedLibraries"); }
    bool CreateGuid(uint32_t *) override { Unscripted("com", "CreateGuid"); }
    bool CreateGuids(uint32_t *, uint32_t) override { Unscripted("com", "CreateGuids"); }
    bool RealInit() override { Unscripted("com", "RealInit"); }
    void RealShutdown() override { Unscripted("com", "RealShutdown"); }
    void SetServiceRunning(bool) override { Unscripted("com", "SetServiceRunning"); }
    uint32_t EnumerateLibraries(LibraryCallback, void *) override { Unscripted("com", "EnumerateLibraries"); }
    uint32_t EnumerateLibrariesToArray(void **, uint32_t *) override { Unscripted("com", "EnumerateLibrariesToArray"); }
};
FakeCOM *gCOM = nullptr;
cIGZCOM *__cdecl StandGZCOM() { return gCOM; }

constexpr uint32_t kLogDirectoryOption = 0xf4876cc9;

DIFF_TEST(StartupContent_OpenContentLog, 0xc3f885)
{
    OptionScope options;
    shape::StandIn com(0x1ae18d, &GZCOM, &StandGZCOM);
    enum { kGood, kNoClass, kNotCreatable, kSecondTime, kCases };
    for (int which = 0; which < kCases; ++which) {
        Lines logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            gLiveReferences = 0;
            difftest::EmptySandbox();
            gOptions = {{kLogDirectoryOption, Box(which == kNotCreatable ? "club\\log\\" : "club\\log")}};
            if (which == kNotCreatable) MakeFile("club\\log\\uContent.xml\\in the way.txt", "");
            FakeCOM fakeCOM;
            gCOM = &fakeCOM;
            FakeWriter writer, oldWriter;
            FakeFileWriter fileWriter;
            fileWriter.mWriter = &writer;
            if (which != kNoClass) fakeCOM.mAnswer = &fileWriter;
            {
                Ctrl controller;
                fileWriter.mExpectedStream = &controller.mLogFile;
                if (which == kSecondTime) controller.mLogWriter = &oldWriter;
                if (side == 0) ctx.Original<Step>(0xc3f885)(&controller, nullptr);
                else controller.OpenContentLog();
                Log("open %d, file %s, writer %d", controller.mLogFile.IsOpen(),
                    Shown(controller.mLogFile.GetPathCStr()).c_str(), controller.mLogWriter.Get() == &writer);
                uint32_t access = 0, creation = 0, sharing = 0;
                controller.mLogFile.GetOpenModes(&access, &creation, &sharing);
                Log("modes %u %u %u", access, creation, sharing);
                controller.mLogFile.Close();
                LogController(controller);
            }
            LogFiles();
            Log("references left %d", gLiveReferences);
            logs[side] = gLog;
        }
        Compare(ctx, "OpenContentLog case " + std::to_string(which), logs[0], logs[1]);
        if (Has(logs[1], "xml ContentId=sims2_club") != (which == kGood || which == kSecondTime))
            ctx.Fail("OpenContentLog case %d: the log's start", which);
        if (!Has(logs[1], "references left 0")) ctx.Fail("OpenContentLog case %d: references left", which);
    }
}

DIFF_TEST(StartupContent_ReadContentLog, 0xc3fa67)
{
    svcfx::AllocatorScope allocator;
    OptionScope options;
    shape::StandIn com(0x1ae18d, &GZCOM, &StandGZCOM);
    static const char kLog[] = "<uContentList\n=text\n<targetContent ContentId sims2_club\n"
                               "<uContentDef uContentId Alpha uContentVer 1.2\n>uContentDef\n"
                               "<uContentDef uContentVer 3 uContentId known extra x\n=text\n>uContentDef\n"
                               "<other uContentId no uContentVer 9\n>other\n"
                               "<uContentDef uContentId Alpha uContentVer 1.3\n>uContentDef\n>targetContent\n>uContentList";
    static const char kShortLog[] = "<uContentDef uContentId Kept uContentVer 5\n>uContentDef";
    struct Case {
        const char *file; // null: there is none
        unsigned handlersAccepted;
        bool parses;
    };
    std::vector<Case> cases = {{nullptr, 6, true}, {"", 6, true}, {kLog, 6, true}, {kShortLog, 6, false}};
    for (unsigned accepted = 0; accepted < 6; ++accepted) cases.push_back({kShortLog, accepted, true});
    for (size_t which = 0; which < cases.size(); ++which) {
        Lines logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            gLiveReferences = 0;
            difftest::EmptySandbox();
            gOptions = {{kLogDirectoryOption, Box("club\\log\\")}};
            if (cases[which].file) MakeFile("club\\log\\uContent.xml", cases[which].file);
            FakeCOM fakeCOM;
            gCOM = &fakeCOM;
            FakeParser parser;
            parser.mAccepted = cases[which].handlersAccepted;
            parser.mParses = cases[which].parses;
            fakeCOM.mAnswer = static_cast<cIGZExpatXmlParser *>(&parser);
            {
                Ctrl controller;
                controller.mUnidentifiedfc.assign(3, 0x77);
                controller.mInstalledVersions[cRZString("known")].mString = "2";
                if (side == 0) ctx.Original<Step>(0xc3fa67)(&controller, nullptr);
                else controller.ReadContentLog();
                LogController(controller);
            }
            LogFiles();
            Log("references left %d", gLiveReferences);
            logs[side] = gLog;
        }
        const std::string label = "ReadContentLog case " + std::to_string(which);
        Compare(ctx, label, logs[0], logs[1]);
        if (Has(logs[1], "parse ") != (cases[which].file != nullptr)) ctx.Fail("%s: parse", label.c_str());
        if (!Has(logs[1], "references left 0")) ctx.Fail("%s: references left", label.c_str());
        if (cases[which].file == kLog && !(Has(logs[1], "installed Alpha = 1.3") && Has(logs[1], "installed known = 3")))
            ctx.Fail("%s: versions", label.c_str());
    }
}

// The handler's attachment to no parser at all.
DIFF_TEST(StartupContent_AttachToNothing, 0xc3e295)
{
    using Attach = bool(__fastcall *)(cManifestXMLHandler *, void *, cIGZExpatXmlParser *);
    svcfx::AllocatorScope allocator;
    std::vector<uint32_t> controllerVector;
    cManifestXMLHandler handler(&controllerVector);
    if (ctx.Original<Attach>(0xc3e295)(&handler, nullptr, nullptr)) ctx.Fail("the original takes a null parser");
    if (handler.AttachTo(nullptr)) ctx.Fail("ours takes a null parser");
}

// ---- directories ----

std::set<std::string> gDirectories;
bool gCreates;

bool __cdecl StandDirectoryExists(cRZString *path)
{
    Log("exists %s", path->ToChar());
    return gDirectories.count(path->mString) != 0;
}
uint8_t __cdecl StandEnsureDirectory(cRZString *path)
{
    Log("ensure %s", path->ToChar());
    return gCreates;
}
bool __cdecl StandRemoveDirectory(const cRZString *path, bool recursive)
{
    Log("remove %s %d", path->ToChar(), recursive);
    gDirectories.erase(path->mString);
    return true;
}
bool __cdecl StandPrepareTree(const cRZString *path, uint32_t mask, bool enable)
{
    Log("prepare %s %x %d", path->ToChar(), mask, enable);
    return true;
}
bool __cdecl StandCopyTree(const cRZString *from, const cRZString *to, bool overwrite)
{
    Log("copy %s -> %s %d", from->ToChar(), to->ToChar(), overwrite);
    return true;
}

// The source option by product bit: an existing directory, a missing one, or (0x4) none.
constexpr uint32_t kTargetOption = 0x7a, kSourceOption = 0x50;
bool __cdecl StandProductText(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t mask)
{
    Log("option %x %u %u %x", id, a, b, mask);
    std::string &text = static_cast<cRZString *>(out)->mString;
    if (!text.empty()) Log("the text is not empty");
    if (id == kTargetOption) {
        text = "target";
        return true;
    }
    text = "source" + std::to_string(static_cast<uint32_t>(mask));
    return mask != 0x4;
}
unsigned gListed;
bool __cdecl StandOptionList(uint32_t id, void *list, uint32_t a, uint32_t b, int32_t mask)
{
    Log("list %x %u %u %d", id, a, b, mask);
    static const char *const kTexts[] = {"first", "a second directory with a long name", "third"};
    for (unsigned i = 0; i < gListed; ++i) static_cast<ts::OptionStringList *>(list)->emplace_back(kTexts[i]);
    return true;
}

DIFF_TEST(StartupContent_CopyOptionDirectories, 0xc3d9df)
{
    svcfx::AllocatorScope allocator;
    using Fn = void(__cdecl *)(uint32_t, uint32_t, uint32_t, bool);
    shape::StandIn text(0x1d0c00, &appinit::GetAppOptionText, &StandProductText);
    shape::StandIn list(0x1d0c60, &appinit::GetAppOptionList, &StandOptionList);
    shape::StandIn exists(0x1c4f94, &as2::DirectoryExists, &StandDirectoryExists);
    shape::StandIn remove(0x1c5fa0, &RemoveDirectoryPath, &StandRemoveDirectory);
    shape::StandIn prepare(0x1c628f, &PrepareTreeForDelete, &StandPrepareTree);
    shape::StandIn copy(0x1c4a73, &CopyDirectoryTree, &StandCopyTree);
    bool copied = false, listed = false;
    for (uint32_t mask : {0u, 1u, 0x80000001u, 0x16u, 0xffffffffu}) {
        for (int targetExists = 0; targetExists < 2; ++targetExists) {
            for (int clear = 0; clear < 2; ++clear) {
                for (gListed = 0; gListed <= 3; ++gListed) {
                    Lines logs[2];
                    for (int side = 0; side < 2; ++side) {
                        gLog.clear();
                        gDirectories = {"source1", "source2", "source4", "source2147483648"};
                        if (targetExists) gDirectories.insert("target");
                        (side == 0 ? ctx.Original<Fn>(0xc3d9df) : &Ctrl::CopyOptionDirectories)(kTargetOption, kSourceOption,
                                                                                              mask, clear != 0);
                        logs[side] = gLog;
                    }
                    Compare(ctx, "CopyOptionDirectories", logs[0], logs[1]);
                    copied |= Has(logs[1], "copy source2147483648 -> target 1");
                    listed |= Has(logs[1], "copy third -> target 1");
                }
            }
        }
    }
    if (!copied || !listed) ctx.Fail("CopyOptionDirectories: a way of copying not taken");
}

// ---- the staging directory ----

struct Registry {
    LONG open, query;
    std::string value;
} gRegistry;

LONG WINAPI FakeOpenKey(HKEY root, const char *name, DWORD options, REGSAM access, HKEY *out)
{
    Log("open key %p %s %u %x", root, name, static_cast<unsigned>(options), static_cast<unsigned>(access));
    if (gRegistry.open == ERROR_SUCCESS) *out = reinterpret_cast<HKEY>(static_cast<uintptr_t>(0x1234));
    return gRegistry.open;
}
LONG WINAPI FakeQueryValue(HKEY key, const char *name, DWORD *reserved, DWORD *type, BYTE *data, DWORD *size)
{
    Log("query %p %s reserved %d type %d size %u", key, name, reserved != nullptr, type != nullptr,
        static_cast<unsigned>(*size));
    if (gRegistry.query == ERROR_SUCCESS) std::memcpy(data, gRegistry.value.data(), gRegistry.value.size());
    return gRegistry.query;
}
LONG WINAPI FakeCloseKey(HKEY key)
{
    Log("close key %p", key);
    return 0;
}
uint8_t __cdecl StandSpecialFolder(int32_t kind, cRZString *path, uint8_t ensure)
{
    Log("special folder %d %u", kind, ensure);
    path->mString = "C:\\Users\\sim\\Documents";
    return 1;
}
bool __cdecl StandAddOption(uint32_t group, uint32_t id, const char *text, uint32_t flag, int32_t length)
{
    Log("add option %x %u %s %u %d", group, id, text, flag, length);
    return true;
}

DIFF_TEST(StartupContent_AddStagingDirectoryOption, 0xc3faaf)
{
    using Fn = bool(__cdecl *)();
    CellPatch open(0xd9a028, reinterpret_cast<void *>(&FakeOpenKey));
    CellPatch query(0xd9a054, reinterpret_cast<void *>(&FakeQueryValue));
    CellPatch close(0xd9a02c, reinterpret_cast<void *>(&FakeCloseKey));
    shape::StandIn folder(0x1c50d6, &folders::GetSpecialFolderPath, &StandSpecialFolder);
    shape::StandIn ensure(0x1c5031, &folders::EnsureDirectory, &StandEnsureDirectory);
    shape::StandIn add(0x1d0d10, &appinit::AddAppOption, &StandAddOption);
    const auto run = [&](int side) {
        gLog.clear();
        const bool added = side == 0 ? ctx.Original<Fn>(0xc3faaf)() : Ctrl::AddStagingDirectoryOption();
        Log("added %d", added);
        return gLog;
    };
    const Registry cases[] = {{ERROR_FILE_NOT_FOUND, 0, ""},
                              {ERROR_SUCCESS, ERROR_SUCCESS, std::string("D:\\Staging\\\0rest", 16)},
                              {ERROR_SUCCESS, ERROR_SUCCESS, std::string(0x3ff, 'x') + '\0'},
                              {ERROR_SUCCESS, ERROR_SUCCESS, std::string(1, '\0')}};
    for (const Registry &registry : cases) {
        gRegistry = registry;
        for (int creates = 0; creates < 2; ++creates) {
            gCreates = creates != 0;
            const Lines original = run(0), ours = run(1);
            Compare(ctx, "AddStagingDirectoryOption", original, ours);
            if (Has(ours, "add option") != gCreates) ctx.Fail("AddStagingDirectoryOption: the option");
        }
    }
    // Ours alone (the narrowing above): no value, and a value that fills the buffer without a zero.
    gCreates = true;
    gRegistry = {ERROR_SUCCESS, ERROR_FILE_NOT_FOUND, ""};
    if (!Has(run(1), "f4876cc9 0 C:/Users/sim/Documents/EA Games/Sims Club/ 0")) ctx.Fail("no StagingDir: not the default");
    gRegistry = {ERROR_SUCCESS, ERROR_SUCCESS, std::string(0x400, 'y')};
    if (run(1).size() != 7 || gLog[4] != "ensure " + std::string(0x400, 'y')) ctx.Fail("a full StagingDir");
}

// ---- the UK English names ----

struct FakeSettings : cIGZPropertySetString {
    bool mHas = false;
    uint8_t mCopied = 0;

    bool QueryInterface(uint32_t, void **) override { Unscripted("settings", "QueryInterface"); }
    uint32_t AddRef() override { return Counted(1); }
    uint32_t Release() override { return Counted(-1); }
    bool SetProperty(const GZServiceString *key, void *value) override
    {
        const auto *any = static_cast<const gz::AnyBoolean *>(value);
        Log("setting %s = %u (type %x)", key->c_str(), any->mValue, any->GetType());
        return true;
    }
    bool RemoveProperty(const GZServiceString *) override { Unscripted("settings", "RemoveProperty"); }
    void Clear() override { Unscripted("settings", "Clear"); }
    bool GetFirst(GZServiceString *, void **) override { Unscripted("settings", "GetFirst"); }
    bool GetNext(GZServiceString *, void **) override { Unscripted("settings", "GetNext"); }
    void *GetProperty(const GZServiceString *) override { Unscripted("settings", "GetProperty"); }
    bool GetPropertyValue(const GZServiceString *key, void *out) override
    {
        auto *any = static_cast<gz::AnyBoolean *>(out);
        Log("setting %s? (%u, type %x)", key->c_str(), any->mValue, any->GetType());
        any->mValue = mCopied;
        return mHas;
    }
    bool HasProperty(const GZServiceString *) override { Unscripted("settings", "HasProperty"); }
    uint32_t GetCount() override { Unscripted("settings", "GetCount"); }
    void CopyFrom(cIGZPropertySetT *) override { Unscripted("settings", "CopyFrom"); }
    const char *KeyToString(uint32_t, cIGZString *) override { Unscripted("settings", "KeyToString"); }
};
FakeSettings *gSettings;
ScopedRef *__fastcall StandSettings(ScopedRef *ref)
{
    ref->mObject = gSettings;
    Counted(1);
    return ref;
}

// A character package whose three one-letter texts are `running` in the running language and `original` in the default one.
void AddCharacter(FakePersist &persist, const std::string &folder, const std::string &name, const std::string &running,
                  const std::string &original)
{
    MakeFile("hoods\\" + folder + "\\Characters\\" + name + ".package", "");
    FakePackage &package = persist.AddPackage(name);
    package.mGroup = 0x5000 + static_cast<uint32_t>(persist.mPackages.size());
    FakeTexts &texts = persist.AddTexts("texts of " + name, {0x43545353, package.mGroup, 2000, 0});
    for (uint32_t i = 0; i < 3; ++i) {
        texts.mTexts[{i + 1, -1}] = running.substr(i, 1);
        texts.mTexts[{i + 1, 0}] = original.substr(i, 1);
    }
}
void AddNeighborhoods(FakePersist &persist)
{
    AddCharacter(persist, "N001", "N001_User00000", "abc", "abc");
    AddCharacter(persist, "N001", "N001_User00001", "abc", "xbc");
    AddCharacter(persist, "N001", "N001_User00002", "abc", "abz");
    AddCharacter(persist, "N002", "N002_User00000", "abc", "ayc");
    AddCharacter(persist, "N002", "N002_User00001", "abc", "xyz");
    MakeFile("hoods\\N002\\Characters\\N002_User00002.package", "not opened");
    MakeFile("hoods\\N002\\Characters\\N002_User00003.package", "");
    persist.AddPackage("N002_User00003"); // without texts
    MakeFile("hoods\\N002\\Characters\\notes.txt", "");
    MakeFile("hoods\\Tutorial\\Lots\\lot.package", "no characters");
    MakeFile("hoods\\readme.txt", "");
}

DIFF_TEST(StartupContent_CopyUSToUKEnglishNames, 0xc3d49a)
{
    using Fn = void(__cdecl *)();
    svcfx::AllocatorScope allocator;
    OptionScope options;
    shape::StandIn settings(0x1cbaf3, &AcquireSettingsService, &StandSettings);
    enum { kUK, kUKSetFalse, kUKDone, kUKNotFoundButSet, kUSA, kNoDirectory, kNoNeighborhoods, kCases };
    for (int which = 0; which < kCases; ++which) {
        Lines logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            gLiveReferences = 0;
            svcfx::ResetAll();
            svcfx::F(0).Set(7, "", which == kUSA ? 1u : 2u);
            CellPatch language(0x10f51c8, &svcfx::F(0));
            difftest::EmptySandbox();
            gOptions = {{0x4c4324c5, Box("hoods\\")}};
            FakePersist persist;
            CellPatch service(0x10faf6c, &persist);
            if (which == kNoNeighborhoods) {
                MakeFile("hoods\\file.txt", "");
            } else if (which != kNoDirectory) {
                AddNeighborhoods(persist);
            }
            FakeSettings fakeSettings;
            fakeSettings.mHas = which == kUKSetFalse || which == kUKDone;
            fakeSettings.mCopied = which == kUKDone || which == kUKNotFoundButSet;
            gSettings = &fakeSettings;
            (side == 0 ? ctx.Original<Fn>(0xc3d49a) : &Ctrl::CopyUSToUKEnglishNames)();
            LogFiles();
            Log("references left %d", gLiveReferences);
            logs[side] = gLog;
        }
        const std::string label = "CopyUSToUKEnglishNames case " + std::to_string(which);
        Compare(ctx, label, logs[0], logs[1]);
        if (!Has(logs[1], "references left 0")) ctx.Fail("%s: references left", label.c_str());
        const bool copies = which == kUK || which == kUKSetFalse || which == kUKNotFoundButSet;
        if (Has(logs[1], "texts of N002_User00001 set 2 -1 = y") != copies) ctx.Fail("%s: the texts", label.c_str());
        if (Has(logs[1], "texts of N002_User00000 set")) ctx.Fail("%s: a biography alone", label.c_str());
    }
}

} // namespace startup_content
