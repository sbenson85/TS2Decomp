// Differential tests for cTSAudioResourceManager's ini files and the segments they name (lane 261224a,
// src/audio/cTSAudioResourceManagerMaps.size.cpp).
//
// AudioResourceMaps_Run: BuildResourceMaps (0x22cf55), once or twice, on a manager that the original constructor built and on
// one of ours. The sandbox has a data directory with packages, directories of sounds, a language's directory, and a directory
// with ini files of random text, which the application's option names. The persist system knows of ini files that are
// resources; the segments' records hand out the same files. So these run too: LoadIniResource (0x22d308), LoadIniFile
// (0x22d995), RegisterResourceFactories (0x22ce86), CreateDirectorySegment (0x22c208), the callbacks 0x22cc28, 0x22cb79 and
// 0x22cbb1, and on the original side its cHitIniFile (tests/audio_hit_ini.cpp), DirectoryScan (tests/rz_directory_scan.cpp),
// cRZFileName and AddSegmentKeys.
//
// AudioResourceMaps_DirectorySegment: CreateDirectorySegment alone, for the interfaces and the results that LoadIniFile
// doesn't ask for.
//
// The services are fakes that log: the persist system, its resource manager, the framework, the sound system, the HIT
// manager, the registry and the segments and directories it makes. Stood in for on both sides: GZCOM (0x1ae18d), the
// application's options (0x1d0c00, 0x1d0c60), the stopwatch's Restart and Elapsed (0x1c95ec, 0x1c9256) and the log line
// (cRZStd's slot 2). Compared: the log, the filters, the segments by the id of their path, the groups to preload, the keys,
// the property set and every reference count.
//
// Narrowings (each also in the function's status row):
// - 0x22cc28 logs its message as a format (0x22cd1a): the message is compared, not what a '%' in it takes from the stack.
// - 0x22d995 starts a stopwatch that nothing reads (0x22d9c9): ours has none.
#include "audio_hit_fakes.h"
#include "impfx.h"
#include "ts_services_fixture.h" // AllocatorScope

#include "app/AppInit.h"
#include "audio/cTSAudioResourceManager.h"
#include "gz/cGZAny.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cHitIniFile.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistDBSegmentDirectoryFiles.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "rz/StaticGetters.h"
#include "rz/cRZFile.h"
#include "rz/cRZStd.h"
#include "rz/cRZStopwatch.h"

#include <windows.h>

#include <cstdarg>
#include <iterator>
#include <list>
#include <string>

namespace {

using Manager = cTSAudioResourceManager;

uint32_t TextOf(const cIGZString *text) { return Hash(text->ToChar()); }

// ---- the sandbox's files ----

std::string SandboxFile(const char *name)
{
    std::string path;
    for (const wchar_t c : difftest::SandboxPath(std::wstring(name, name + std::strlen(name)))) path += char(c);
    return path;
}
void WriteText(const std::string &path, const std::string &text)
{
    const HANDLE file = CreateFileA(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    DWORD written = 0;
    if (file == INVALID_HANDLE_VALUE || !WriteFile(file, text.data(), DWORD(text.size()), &written, nullptr))
        std::fprintf(stderr, "cannot write %s\n", path.c_str());
    CloseHandle(file);
}
std::string WithSlashes(std::string path)
{
    for (char &c : path)
        if (c == '\\') c = '/';
    return path;
}

// ---- the segments ----

constexpr uint32_t kDirectoryClass = 0xa079ce1b;
constexpr uint32_t kRecordFileClass = 0x0a32c0da, kRecordFileIid = 0x8a32c0ac;

struct Segment : Fake {
    Face segment, directory;
};
constexpr unsigned kMaxSegments = 64, kKnownSegments = 3; // the first ones have the ini files that are resources
Segment gSegments[kMaxSegments];
unsigned gSegmentCount;
Object gFramework, gSoundSystem, gHitMan, gManager, gPersist, gRegistry, gExtensions, gRecord, gRecordFile;
bool gHasHitMan, gHasManager, gHasCachedManager, gHasDirectories, gHasExtensions, gInits, gOpens, gRecordOpens, gOpensPackages;
unsigned gIniResources; // how many ini files are resources
cRZString *gDataDirectory;
std::string gLanguage, gIniDirectories[2];
unsigned gIniDirectoryCount;
std::string gSegmentPath;

// A cRZFile acting as cGZDBSerialRecordAsIGZFile (see tests/audio_hit_ini.cpp).
struct ResourceFile : cRZFile {
    using cRZFile::cRZFile;
    void SetPath(const cIGZString &) override {}
    void SetPath(const char *) override {}
};
cRZFile *gResourceFile;

Segment &SegmentOf(Face *face) { return *static_cast<Segment *>(face->owner); }
uint32_t IndexOf(Face *face) { return uint32_t(&SegmentOf(face) - gSegments); }
void *Counted(Object &object)
{
    ++object.refs;
    return &object.face;
}

uint32_t __fastcall SegmentQuery(Face *face, void *, uint32_t iid, void **out)
{
    Segment &segment = SegmentOf(face);
    Log({0x500, IndexOf(face), iid});
    if (iid == cIGZPersistDBSegment::kIID) *out = &segment.segment;
    else if (iid == cIGZPersistDBSegmentDirectoryFiles::kIid) *out = &segment.directory;
    else return Bool(false);
    ++segment.refs;
    return Bool(true);
}
uint32_t __fastcall SegmentInit(Face *face, void *)
{
    Log({0x503, IndexOf(face)});
    return Bool(gInits);
}
uint32_t __fastcall SegmentOpen(Face *face, void *, uint32_t read, uint32_t write)
{
    Log({0x505, IndexOf(face), read & 0xff, write & 0xff});
    return Bool(gOpens);
}
void __fastcall SegmentGetPath(Face *face, void *, cIGZString *out)
{
    out->FromChar((gSegmentPath + std::to_string(IndexOf(face)) + ".Package").c_str());
}
uint32_t __fastcall SegmentSetPath(Face *face, void *, const cIGZString *path)
{
    Log({0x512, IndexOf(face), TextOf(path)});
    return Bool(true);
}
uint32_t __fastcall SegmentSetId(Face *face, void *, const uint32_t *id)
{
    Log({0x516, IndexOf(face), *id});
    return Bool(true);
}
void __fastcall SegmentSetCache(Face *face, void *, void *cache) { Log({0x517, IndexOf(face), P(cache)}); }
// Every segment has a sound, a sound definition and a hit list in each of two groups. Without a resource manager there is
// none: what two keys with an id are called is asked of the manager unchecked (0x22e7ff).
uint32_t __fastcall SegmentKeys(Face *face, void *, cIGZPersistResourceKeyList *keys, void *filter)
{
    Log({0x519, IndexOf(face), P(filter)});
    if (!gHasManager) return 0;
    for (const uint32_t type : {0x2026960bu, 0x0b9eb87eu, 0x7b1acfcdu})
        for (uint32_t group = 2; group < 4; ++group) keys->push_back({type, group, IndexOf(face), group});
    return 6;
}
uint32_t __fastcall SegmentOpenRecord(Face *face, void *, const uint32_t *key, void **out, uint32_t mode)
{
    Log({0x522, IndexOf(face), key[0], key[1], key[2], key[3], mode & 0xff});
    if (!gRecordOpens) return Bool(false);
    *out = Counted(gRecord);
    return Bool(true);
}
template <uint32_t Code> uint32_t __fastcall Flag(Face *face, void *, uint32_t value)
{
    Log({Code, IndexOf(face), value & 0xff});
    return kDirty;
}
Face *__fastcall DirectoryAsSegment(Face *face, void *) { return &SegmentOf(face).segment; }
void __fastcall DirectorySetGroup(Face *face, void *, uint32_t group) { Log({0x710, IndexOf(face), group}); }
Face *__fastcall DirectoryGetExtensions(Face *, void *) { return gHasExtensions ? &gExtensions.face : nullptr; }
void __fastcall DirectorySetDigits(Face *face, void *, uint32_t a, uint32_t b) { Log({0x715, IndexOf(face), a & 0xff, b & 0xff}); }
uint32_t __fastcall DirectorySetConverter(Face *face, void *, uint32_t *converter)
{
    Log({0x723, IndexOf(face),
         converter && vtpair::IsTableOf(converter[0], gOurs ? vtpair::Side::Ours : vtpair::Side::Original, 0xe81720),
         converter ? converter[1] : 0});
    ::operator delete(converter);
    return Bool(true);
}
uint32_t __fastcall DirectoryGetFileName(Face *face, void *, const uint32_t *key, cIGZString *out)
{
    Log({0x717, IndexOf(face), key[0], key[1], key[2], key[3]});
    out->FromChar(key[1] == 2 ? "two" : "three");
    return Bool(true);
}
uint32_t __fastcall ExtensionsAdd(Face *, void *, uint32_t type, const cIGZString *extension)
{
    Log({0x803, type, TextOf(extension)});
    return Bool(true);
}
Table gSegmentTable{S(0, &SegmentQuery), S(3, &SegmentInit), S(5, &SegmentOpen), S(11, &SegmentGetPath), S(12, &SegmentSetPath),
                    S(16, &SegmentSetId), S(17, &SegmentSetCache), S(19, &SegmentKeys), S(22, &SegmentOpenRecord)};
Table gDirectoryTable{S(0, &SegmentQuery), S(3, &DirectoryAsSegment), S(10, &DirectorySetGroup), S(12, &DirectoryGetExtensions),
                      S(15, &DirectorySetDigits), S(16, &Flag<0x716>), S(17, &DirectoryGetFileName), S(23, &DirectorySetConverter), S(28, &Flag<0x728>),
                      S(29, &Flag<0x729>)};
Table gExtensionsTable{S(3, &ExtensionsAdd)};

uint32_t __fastcall RecordQuery(Face *face, void *, uint32_t, void **out)
{
    ++gRecord.refs;
    *out = face;
    return Bool(true);
}
Table gRecordTable{S(0, &RecordQuery)};
uint32_t __fastcall RecordFileSetRecord(Face *, void *, void *) { return Bool(true); }
cRZFile *__fastcall RecordFileAsFile(Face *, void *) { return gResourceFile; }
Table gRecordFileTable{S(3, &RecordFileSetRecord), S(5, &RecordFileAsFile)};

Segment *NewSegment()
{
    if (gSegmentCount == kMaxSegments) return nullptr;
    Segment &made = gSegments[gSegmentCount++];
    ++made.refs;
    return &made;
}

// ---- the services ----

uint32_t __fastcall GetClassObject(Face *, void *, uint32_t classId, uint32_t iid, void **out)
{
    Log({0x103, classId, iid, P(*out)});
    if (classId == kDirectoryClass && iid == cIGZPersistDBSegmentDirectoryFiles::kIid && gHasDirectories) {
        Segment *const made = NewSegment();
        if (made) *out = &made->directory;
        return Bool(made != nullptr);
    }
    if (classId == kRecordFileClass && iid == kRecordFileIid) {
        *out = Counted(gRecordFile);
        return Bool(true);
    }
    return Bool(false);
}
Face *__cdecl StandGZCOM() { return &gRegistry.face; }
Table gRegistryTable{S(3, &GetClassObject)};

uint32_t __fastcall GetSystemService(Face *, void *, uint32_t id, uint32_t iid, void **out)
{
    Object *service = nullptr;
    if (id == 0x23cecba0 && iid == 0x106077d2) service = &gSoundSystem;
    else if (id == 0x1b2ce671 && iid == 0xbb1bd9a8) service = gHasHitMan ? &gHitMan : nullptr;
    else if (id == 0x056b906e && iid == 0x656b8efc) service = gHasManager ? &gManager : nullptr;
    if (!service) return Bool(false);
    *out = Counted(*service);
    return Bool(true);
}
Table gFrameworkTable{S(5, &GetSystemService)};
const cIGZString *__fastcall SystemGetName(Face *, void *) { return gDataDirectory; }
Table gSoundSystemTable{S(20, &SystemGetName)};

void __fastcall HitSetSegment(Face *, void *, uint32_t group, Face *segment)
{
    Log({0xc44, group, IndexOf(segment), segment == &SegmentOf(segment).segment});
}
uint32_t __fastcall HitAddTypeGroup(Face *, void *, uint32_t type, uint32_t group)
{
    Log({0xc49, type, group});
    return Bool(true);
}
Table gHitManTable{S(44, &HitSetSegment), S(49, &HitAddTypeGroup)};

uint32_t __fastcall ManagerRegister(Face *, void *, uint32_t classId, uint32_t type, void *factory)
{
    Log({0xd20, classId, type, P(factory)});
    return Bool(true);
}
uint32_t __fastcall ManagerFindSegment(Face *, void *, const uint32_t *key, void **out)
{
    Log({0xd34, key[0], key[1], key[2], key[3]});
    if (key[2] >= kKnownSegments) return Bool(false);
    ++gSegments[key[2]].refs;
    *out = &gSegments[key[2]].segment;
    return Bool(true);
}
uint32_t __fastcall ManagerAdd(Face *, void *, Face *segment)
{
    Log({0xd29, IndexOf(segment), segment == &SegmentOf(segment).segment});
    return Bool(true);
}
Face *__fastcall ManagerDefault(Face *, void *) { return &gSegments[2].segment; }
Table gManagerTable{S(20, &ManagerRegister), S(29, &ManagerAdd), S(34, &ManagerFindSegment), S(47, &ManagerDefault)};

Face *__fastcall PersistManager(Face *, void *) { return &gManager.face; }
uint32_t __fastcall PersistOpenSegment(Face *, void *, uint32_t iid, void **out, uint32_t mode, const cRZString *folder,
                                       const cRZString *name, uint32_t a, uint32_t b)
{
    Log({0xe22, iid, P(*out), mode, TextOf(folder), TextOf(name), a & 0xff, b & 0xff});
    Segment *const made = gOpensPackages ? NewSegment() : nullptr;
    if (made) *out = &made->segment;
    return Bool(made != nullptr);
}
uint32_t __fastcall PersistListKeys(Face *, void *, cIGZPersistResourceKeyList *keys, uint32_t type)
{
    Log({0xe35, type, uint32_t(keys->size())});
    // The last key's segment isn't found.
    for (uint32_t i = 0; i < gIniResources; ++i) keys->push_back({type, 0x22, i == 3 ? 9 : i, 0x44});
    return gIniResources;
}
Table gPersistTable{S(3, &PersistManager), S(22, &PersistOpenSegment), S(35, &PersistListKeys)};

const std::pair<Object *, Table *> kObjects[] = {
    {&gFramework, &gFrameworkTable}, {&gSoundSystem, &gSoundSystemTable}, {&gHitMan, &gHitManTable}, {&gManager, &gManagerTable},
    {&gPersist, &gPersistTable}, {&gRegistry, &gRegistryTable}, {&gExtensions, &gExtensionsTable}, {&gRecord, &gRecordTable},
    {&gRecordFile, &gRecordFileTable}};

// ---- stand-ins ----

bool __cdecl StandOptionText(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t mask)
{
    Log({0xf00, id, TextOf(out), a, b, uint32_t(mask)});
    out->FromChar(gLanguage.c_str());
    return true;
}
bool __cdecl StandOptionList(uint32_t id, void *list, uint32_t a, uint32_t b, int32_t mask)
{
    auto &directories = *static_cast<std::list<GZString, GZServiceAllocator<GZString>> *>(list);
    Log({0xf01, id, uint32_t(directories.size()), a, b, uint32_t(mask)});
    for (unsigned i = 0; i < gIniDirectoryCount; ++i) directories.emplace_back(gIniDirectories[i].c_str());
    return true;
}
void __fastcall StandRestart(cRZStopwatch *watch, void *) { watch->mStart = 0x99; }
uint32_t __fastcall StandElapsed(const cRZStopwatch *watch, void *)
{
    Log({0xf03, uint32_t(watch->mMode), uint32_t(watch->mStart)});
    return 0x1234;
}

constexpr uint32_t kDuplicateLine = 0x477;
void __cdecl StandReport(cRZStd *line, const char *channel, uint32_t level, const char *format, ...)
{
    Log({0xf04, Hash(line->mFile), line->mLine, Hash(channel), level, Hash(format)});
    if (line->mLine == kDuplicateLine) return; // see the narrowings
    va_list arguments;
    va_start(arguments, format);
    for (const char *at = std::strchr(format, '%'); at; at = std::strchr(at + 1, '%'))
        gLog.push_back(at[1] == 's' ? Hash(va_arg(arguments, const char *)) : va_arg(arguments, uint32_t));
    va_end(arguments);
}
struct ReportPatch {
    static constexpr unsigned kSlot = 2;
    void **slot = GameAddress<void *>(cRZStd::kVTable) + kSlot;
    void *saved;
    DWORD protection;
    ReportPatch()
    {
        VirtualProtect(slot, sizeof(void *), PAGE_READWRITE, &protection);
        saved = *slot;
        *slot = reinterpret_cast<void *>(&StandReport);
    }
    ~ReportPatch() { *slot = saved; }
};

// An import of the image that goes to Windows for the test's length.
struct RealImport : Cell<void *> {
    explicit RealImport(const char *name) : Cell(impfx::FindImport(name))
    {
        *at = reinterpret_cast<void *>(GetProcAddress(GetModuleHandleA("kernel32.dll"), name));
    }
};

struct Environment {
    svcfx::AllocatorScope allocator;
    GameHeap heap;
    Cell<void *> framework{0x10c9378}, cachedFramework{0x10f5194}, cachedManager{0x10f51a8};
    RealImport currentDirectory{"GetCurrentDirectoryW"}, driveType{"GetDriveTypeW"}, fullPath{"GetFullPathNameW"},
        findFirst{"FindFirstFileA"}, findNext{"FindNextFileA"}, findClose{"FindClose"};
    shape::StandIn registry{0x1ae18d, &GZCOM, &StandGZCOM};
    shape::StandIn optionText{0x1d0c00, &appinit::GetAppOptionText, &StandOptionText};
    shape::StandIn optionList{0x1d0c60, &appinit::GetAppOptionList, &StandOptionList};
    shape::StandIn restart{0x1c95ec, &cRZStopwatch::Restart, &StandRestart};
    shape::StandIn elapsed{0x1c9256, &cRZStopwatch::Elapsed, &StandElapsed};
    ReportPatch report;
    vtpair::MirrorSlots ourReport{cRZStd::kVTable, GameAddress<void *>(cRZStd::kVTable), {ReportPatch::kSlot}};
    cRZString dataDirectory{"unused"};
    char workingDirectory[MAX_PATH]; // the sandbox, meanwhile: without "tsdata/" in the path the paths are relative ones

    Environment()
    {
        gDataDirectory = &dataDirectory;
        GetCurrentDirectoryA(sizeof(workingDirectory), workingDirectory);
        for (const char *directory : {"tsdata", "tsdata/ini", "tsdata/ini2", "tsdata/sounds", "tsdata/none", "tsdata/res",
                                      "tsdata/res/locale", "tsdata/res/locale/english", "tsdata/res/locale/english/voice"})
            CreateDirectoryA(SandboxFile(directory).c_str(), nullptr);
        for (const char *file : {"tsdata/one.package", "tsdata/two.package", "tsdata/sounds/a.wav",
                                 "tsdata/res/locale/english/one.package", "tsdata/res/locale/english/voice/b.wav"})
            WriteText(SandboxFile(file), "1");
        SetCurrentDirectoryA(SandboxFile("").c_str());
    }
    ~Environment() { SetCurrentDirectoryA(workingDirectory); }
};

// ---- the ini files ----

std::string Number(uint32_t value, std::mt19937 &rng)
{
    char text[16];
    std::snprintf(text, sizeof(text), rng() % 2 ? "0x%x" : "%u", value);
    return text;
}
template <size_t Count> std::string Any(const char *const (&texts)[Count], std::mt19937 &rng) { return texts[rng() % Count]; }

std::string PackageValue(std::mt19937 &rng)
{
    static const char *const kValues[] = {"%DataDirectory%one.package", "two.package", "%DataDirectory%none.package",
                                          "%DataDirectory%%Language%\\one.package", "%Language%\\one.package",
                                          "%DataDirectory%%language%\\one.package", "%DataDirectory%.\\one.package"};
    return Any(kValues, rng);
}
std::string DirectoryValue(std::mt19937 &rng)
{
    static const char *const kValues[] = {"0xa079ce1b;%DataDirectory%sounds",
                                          "0xa079ce1b;%DataDirectory%Sounds/",
                                          "1;%DataDirectory%none",
                                          "2;%DataDirectory%missing",
                                          ";%DataDirectory%res/locale/%Language%\\voice",
                                          "3;res\\locale\\%Language%\\voice",
                                          "%DataDirectory%sounds",
                                          "3;%DataDirectory%res\\locale\\%language%\\voice"};
    return Any(kValues, rng);
}
std::string TypesValue(std::mt19937 &rng)
{
    static const char *const kExtensions[] = {":wav", ":mp3", ":spx:more", "", ":"};
    std::string text;
    for (unsigned n = rng() % 4; n; --n) {
        text += Number(0x40 + rng() % 4, rng);
        text += Any(kExtensions, rng);
        if (n > 1 || rng() % 4 == 0) text += ",";
    }
    return text;
}
std::string FactoryValue(std::mt19937 &rng) { return Number(rng() % 3 ? 0x700 + rng() % 9 : 0x5b945038, rng); }
std::string PlainValue(std::mt19937 &rng) { return "value" + std::to_string(rng() % 9); }

std::string RandomIni(std::mt19937 &rng)
{
    struct Section {
        const char *name;
        std::string (*value)(std::mt19937 &);
    };
    constexpr Section kSections[] = {{"ResourceFactories", &FactoryValue}, {"PackedDBSegments", &PackageValue},
                                     {"DBSegments", &DirectoryValue}, {"DBSegmentDirectoryFiles", &TypesValue},
                                     {"SampleDataSegments", &PlainValue}, {"TrackDefSegments", &PlainValue},
                                     {"MusicDirectories", &PlainValue}};
    std::string text;
    const auto line = [&](const std::string &key, const std::string &value) { text += key + " = " + value + "\r\n"; };
    for (const Section &section : kSections) {
        if (rng() % 8 == 0) continue;
        text += "[" + std::string(section.name) + "]\r\n";
        if (rng() % 3 == 0) line(rng() % 2 ? "BEGIN_GROUP" : "Begin_Group", "x");
        for (unsigned n = rng() % 6; n; --n) line(Number(1 + rng() % 5, rng), section.value(rng));
        if (rng() % 3 == 0) line("END_GROUP", "x");
    }
    return text;
}

// ---- a run ----

void ResetFakes(std::mt19937 &rng)
{
    gLog.clear();
    for (const auto &[object, table] : kObjects) {
        object->refs = 100;
        object->face = {table->slot, object};
    }
    for (Segment &segment : gSegments) {
        segment.refs = 100;
        segment.segment = {gSegmentTable.slot, &segment};
        segment.directory = {gDirectoryTable.slot, &segment};
    }
    gSegmentCount = kKnownSegments;
    *GameAddress<void *>(0x10c9378) = *GameAddress<void *>(0x10f5194) = &gFramework.face;
    *GameAddress<void *>(0x10f51a8) = nullptr;
    gHasHitMan = rng() % 6 != 0;
    gHasManager = rng() % 6 != 0;
    gHasDirectories = rng() % 6 != 0;
    gHasExtensions = rng() % 6 != 0;
    gInits = rng() % 6 != 0;
    gOpens = rng() % 6 != 0;
    gRecordOpens = rng() % 6 != 0;
    gOpensPackages = rng() % 6 != 0;
    gIniResources = rng() % 5;
    gIniDirectoryCount = rng() % 3;
    const auto path = [&](const char *name) {
        const std::string text = SandboxFile(name);
        return rng() % 6 ? WithSlashes(text) : text;
    };
    gSegmentPath = path(rng() % 4 ? "TSData/Packages" : "Packages");
    gLanguage = path(rng() % 4 ? "TSData/Res/Locale/English/" : "Locale/");
    gIniDirectories[0] = path(rng() % 6 ? "TSData/Ini/" : "TSData/None/");
    gIniDirectories[1] = path("TSData/Ini2/");
}

Manager *NewManager(difftest::Context &ctx)
{
    void *const memory = GameNew(sizeof(Manager));
    auto *const manager = gOurs ? cTSAudioResourceManagerAdapters::Construct(memory, nullptr)
                                : static_cast<Manager *>(ctx.Original<void *(__thiscall *)(void *)>(0x22b1d9)(memory));
    ++gPersist.refs;
    void *const persist = &gPersist.face;
    std::memcpy(reinterpret_cast<uint8_t *>(manager) + offsetof(Manager, mPersist), &persist, sizeof(persist));
    // Types and a property of an earlier life, for BuildResourceMaps to forget.
    for (auto *filter : {&manager->mDataSourceFilter, &manager->mSoundDefinitionFilter, &manager->mHitListFilter}) filter->mTypes.insert(0x77);
    const GZServiceString name("5");
    gz::AnyString text("before");
    manager->GetPropertySet()->SetProperty(&name, &text);
    manager->AddRef();
    return manager;
}
void DumpKeys(Words &out, const AudioKeyList &keys)
{
    out.push_back(uint32_t(keys.size()));
    for (const cGZPersistResourceKey &key : keys) out.insert(out.end(), {key.type, key.group, key.instance, key.resource});
}
Words Dump(Manager *manager)
{
    Words out;
    for (const auto *filter : {&manager->mDataSourceFilter, &manager->mSoundDefinitionFilter, &manager->mHitListFilter}) {
        for (const auto *set : {&filter->mTypes, &filter->mGroups}) {
            out.push_back(uint32_t(set->size()));
            out.insert(out.end(), set->begin(), set->end());
        }
    }
    out.push_back(uint32_t(manager->mPreloadGroups.size()));
    out.insert(out.end(), manager->mPreloadGroups.begin(), manager->mPreloadGroups.end());
    for (const auto &[pathId, segment] : manager->mSegments)
        out.insert(out.end(), {pathId, IndexOf(reinterpret_cast<Face *>(segment.Get()))});
    DumpKeys(out, manager->mSoundDefinitionPreload);
    DumpKeys(out, manager->mHitListPreload);
    DumpKeys(out, manager->mDataSourcePreload);
    for (uint32_t i = 0; i < 6; ++i) {
        const GZServiceString name(std::to_string(i).c_str()), hexName(("0x" + std::to_string(i)).c_str());
        for (const GZServiceString *key : {&name, &hexName}) {
            gz::AnyString value;
            out.push_back(manager->GetPropertySet()->GetPropertyValue(key, &value));
            out.push_back(value.mString ? TextOf(value.mString) : 0);
        }
    }
    return out;
}
void DumpFakes(Words &out)
{
    for (const auto &[object, table] : kObjects) out.push_back(uint32_t(object->refs));
    for (const Segment &segment : gSegments) out.push_back(uint32_t(segment.refs));
}

} // namespace

DIFF_TEST(AudioResourceMaps_Run, 0x22cf55, 0x22d308, 0x22d995, 0x22ce86, 0x22c208, 0x22cc28, 0x22cb79, 0x22cbb1)
{
    const Environment environment;
    gContext = &ctx;
    for (uint32_t seed = 1; seed <= 3000 && ctx.failures.empty(); ++seed) {
        ++ctx.cases;
        std::mt19937 textRng(seed);
        for (const char *name : {"tsdata/ini/Hitlab.ini", "tsdata/ini/TSAudio1.ini", "tsdata/ini/tsaudio2.ini",
                                 "tsdata/ini2/HITLAB.INI", "tsdata/ini2/TSAudio3.txt", "resource.ini"})
            WriteText(SandboxFile(name), RandomIni(textRng));
        Words log[2], state[2], fakes[2];
        for (int side = 0; side < 2; ++side) {
            gOurs = side == 1;
            ctx.Mark(((gOurs ? "ours: seed " : "original: seed ") + std::to_string(seed)).c_str());
            std::mt19937 rng(seed * 2654435761u + 3);
            ResetFakes(rng);
            gResourceFile = new ResourceFile(SandboxFile("resource.ini").c_str());
            gResourceFile->AddRef();
            Manager *const manager = NewManager(ctx);
            for (unsigned n = 1 + (rng() % 4 == 0); n; --n) {
                if (gOurs) manager->BuildResourceMaps();
                else ctx.Original<void(__thiscall *)(void *)>(0x22cf55)(manager);
                const Words after = Dump(manager);
                state[side].insert(state[side].end(), after.begin(), after.end());
                DumpFakes(fakes[side]);
            }
            manager->Release();
            DumpFakes(fakes[side]);
            fakes[side].push_back(gResourceFile->Release());
            log[side] = gLog;
        }
        Differs(ctx, "calls", log[0], log[1], seed) || Differs(ctx, "managers", state[0], state[1], seed) ||
            Differs(ctx, "fakes", fakes[0], fakes[1], seed);
    }
}

DIFF_TEST(AudioResourceMaps_DirectorySegment, 0x22c208)
{
    const Environment environment;
    gContext = &ctx;
    static const char *const kDirectories[] = {"tsdata/sounds", "tsdata/sounds/", "tsdata/none", "tsdata/missing"};
    for (uint32_t seed = 1; seed <= 1000 && ctx.failures.empty(); ++seed) {
        ++ctx.cases;
        Words log[2], fakes[2];
        for (int side = 0; side < 2; ++side) {
            gOurs = side == 1;
            ctx.Mark(((gOurs ? "ours: seed " : "original: seed ") + std::to_string(seed)).c_str());
            std::mt19937 rng(seed * 2654435761u + 5);
            ResetFakes(rng);
            const cRZString directory(SandboxFile(kDirectories[rng() % 8 < 5 ? rng() % 2 : rng() % 4]).c_str());
            const cRZString types(TypesValue(rng).c_str());
            const uint32_t group = rng(), iid = rng() % 4 ? cIGZPersistDBSegment::kIID : 0x77;
            void *segment = nullptr, **const out = rng() % 4 ? &segment : nullptr;
            const bool made = gOurs ? Manager::CreateDirectorySegment(group, directory, types, iid, out)
                                    : ctx.Original<bool(__thiscall *)(void *, uint32_t, const cRZString *, const cRZString *, uint32_t,
                                                                      void **)>(0x22c208)(nullptr, group, &directory, &types, iid, out);
            fakes[side] = {made, P(segment)};
            DumpFakes(fakes[side]);
            log[side] = gLog;
        }
        Differs(ctx, "calls", log[0], log[1], seed) || Differs(ctx, "fakes", fakes[0], fakes[1], seed);
    }
}

// A section's callbacks ask whether they got what to fill, which BuildResourceMaps always gives.
DIFF_TEST(AudioResourceMaps_NothingToFill, 0x22cbb1, 0x22cb79)
{
    const Environment environment;
    using Callback = void(__cdecl *)(const cIGZString *, const cIGZString *, void *);
    const cRZString key("0x12"), value("text");
    ctx.Original<Callback>(0x22cbb1)(&key, &value, nullptr);
    ctx.Original<Callback>(0x22cb79)(&key, &value, nullptr);
    Manager::AddProperty(&key, &value, nullptr);
    Manager::AddGroup(&key, &value, nullptr);
    ++ctx.cases;
}
