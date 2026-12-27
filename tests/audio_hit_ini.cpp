// Differential tests for cHitIniFile (lane 261223t, src/gz/cHitIniFile.h): the whole class.
//
// The original side is a file the original constructors (0xb2a803, 0xb2a876, 0xb2a8ec) built, with the game's tables; ours one
// our constructors built, with the compiler's tables for the even seeds and the game's with our hooks in them for the odd
// ones. Both read the same real ini file in the sandbox, with every section the class knows: its text is random, the files
// and packages it names are there or not. What the sections set up is fake and logs: the framework (cell 0x10c9378, and the
// game's cached copy 0x10f5194) with its command line, the sound system, the sound manager, the HIT manager, the resource
// manager (its cached copy 0x10f51a8 too), the COM registry (GZCOM, stood in on both sides) and what it makes: packages,
// directories, creators, the record file. A slot a fake does not define ends the test.
//
// Compared: every result, the log (texts by their hash), every reference count, the object (count, the groups, both flags, the
// data directory, the record file, the path, the vtable words as pairs), and the creators' sections (0x10fae60).
//
// RVAs: 0xb2a803 0xb2a876 0xb2a8ec 0xb2a958 0xb2a9b3 0xb2a9d2; cRZIniFile's slots 0xb2ca72 0xb2ac7f 0xb2cae7 0xb2ac97;
// cIHitIniFile's 0xb2ca26 0xb2ca8a 0xb2a9f3 0xb2b57a 0xb2ac8f 0xb2caa5 0xb2ca82; the sections 0xb2ba2e 0xb2be3d 0xb2baf3
// 0xb2b8b5 0xb2b83e 0xb2bc71 0xb2bb80; their entries 0xb2c49b 0xb2c170 0xb2bf48 0xb2c2a8 0xb2c9f5 0xb2c86f 0xb2b157; the
// callbacks 0xb2b374 0xb2b3d6 0xb2b4b9 0xb2b535.
//
// Narrowings (each also in the function's status row):
// - 0xb2a803 without a sound system leaves the "file found" flag as the memory had it (0xb2a82c clears only the one before
//   it); ours says no. The test's memory has 0 there.
// - 0xb2b8b5 calls the HIT manager unchecked (0xb2b9c6). It is there whenever this runs in the test.
// - 0xb2b4b9 calls the creator the sound manager finds unchecked (0xb2b50a). The test's manager always finds one.
// - 0xb2b535 calls the settings the creator answers unchecked (0xb2b566). The test's creators always answer.
// - 0xb2b157 calls the cached resource manager unchecked (0xb2b17b). It is there whenever this runs in the test.
// - 0xb2c2a8 calls the resource manager (0xb2c3f1) and the segment's directory face (0xb2c3e4) unchecked. Both are there.
// - 0xb2c49b calls the package that the registry says it made (0xb2c6b0) and its segment face (0xb2c6f6) unchecked. The
//   test's registry makes what it says it makes.
// - 0xb2bb80 asks for the resource manager once for each entry (0xb2bc0a), ours once in all: only the number of requests
//   differs, which no service can tell. It isn't logged.
#include "audio_hit_fakes.h"
#include "impfx.h"

#include "gz/cGZPersistResourceManager.h"
#include "gz/cGZSndMgr.h"
#include "gz/cHitIniFile.h"
#include "gz/cIGZDBSegmentPackedFile.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistDBSegmentDirectoryFiles.h"
#include "rz/StaticGetters.h"
#include "rz/cRZFile.h"

#include <windows.h>

#include <functional>
#include <iterator>
#include <memory>
#include <string>

extern "C" const uint8_t ts2_hit_ini_vt0, ts2_hit_ini_vt40; // our two tables, by the compiler's names
#pragma comment(linker, "/alternatename:_ts2_hit_ini_vt0=??_7cHitIniFile@@6BcRZIniFile@@@")
#pragma comment(linker, "/alternatename:_ts2_hit_ini_vt40=??_7cHitIniFile@@6BcIHitIniFile@@@")

namespace {

using Adapters = cHitIniFileAdapters;

const vtpair::Entry kPairs[] = {
    {"cHitIniFile +0", cHitIniFile::kVTable, [] { return static_cast<const void *>(&ts2_hit_ini_vt0); }},
    {"cHitIniFile +40", cHitIniFile::kVTable40, [] { return static_cast<const void *>(&ts2_hit_ini_vt40); }},
};
REGISTER_VT_PAIRS(kPairs);
constexpr unsigned kSlots[] = {22, 8};
constexpr uint32_t kFaceOffsets[] = {0, 0x40};
constexpr uint32_t kSize = sizeof(cHitIniFile);

uint32_t TextOf(const cIGZString *text) { return Hash(text->ToChar()); }

// ---- the sandbox's files ----

std::string SandboxFile(const char *name)
{
    std::string path;
    for (const wchar_t c : difftest::SandboxPath(std::wstring(name, name + std::strlen(name)))) path += char(c);
    return path;
}
void WriteText(const char *name, const std::string &text)
{
    const HANDLE file = CreateFileA(SandboxFile(name).c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    DWORD written = 0;
    if (file == INVALID_HANDLE_VALUE || !WriteFile(file, text.data(), DWORD(text.size()), &written, nullptr))
        std::fprintf(stderr, "cannot write %s\n", name);
    CloseHandle(file);
}

// ---- what the registry makes ----

constexpr uint32_t kPackageClass = 0x7001, kDirectoryClass = 0x7002, kTrueButNull = 0xcc;
constexpr uint32_t kRecordFileClass = 0x0a32c0da, kRecordFileIid = 0x8a32c0ac;
constexpr uint32_t kSoundCreatorIid = 0x3af9866f;

struct Segment : Fake {
    Face segment, package, directory;
    bool isPackage;
    std::string path;
};
constexpr unsigned kMaxSegments = 32, kKnownSegments = 3; // the first ones are the resource manager's from the start
Segment gSegments[kMaxSegments];
unsigned gSegmentCount;
Object gFramework, gCommandLine, gSoundSystem, gSoundManager, gHitMan, gManager, gRegistry, gExtensions, gCreator, gRecord, gRecordFile;
bool gHasSoundSystem, gHasSoundManager, gHasHitMan, gHasManager;
bool gNoLegacyKeys, gHasExtensions, gInits, gOpens, gRecordFound, gRecordOpens, gRecordIsSerial, gRecordFileMade;
// A cRZFile acting as cGZDBSerialRecordAsIGZFile: ignores SetPath so cRZIniFile::Load doesn't overwrite the sandbox
// path with an empty mPath (which traps SbCreateFileW when an earlier test enabled wide file functions).
struct ResourceFile : cRZFile {
    using cRZFile::cRZFile;
    void SetPath(const cIGZString &) override {}
    void SetPath(const char *) override {}
};

cRZString *gDataDirectory;
cRZFile *gResourceFile; // what the record file reads: the ini file
std::map<uint32_t, Segment *> gGroups; // the HIT manager's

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
    else if (iid == cIGZDBSegmentPackedFile::kIid && segment.isPackage) *out = &segment.package;
    else if (iid == cIGZPersistDBSegmentDirectoryFiles::kIid) *out = &segment.directory; // whatever it is: see the narrowings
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
void __fastcall SegmentGetPath(Face *face, void *, cIGZString *out) { out->FromChar(SegmentOf(face).path.c_str()); }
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
uint32_t __fastcall SegmentOpenRecord(Face *face, void *, const uint32_t *key, void **out, uint32_t mode)
{
    Log({0x522, IndexOf(face), key[0], key[1], key[2], key[3], mode});
    if (!gRecordOpens) return Bool(false);
    *out = Counted(gRecord);
    return Bool(true);
}
template <uint32_t Code> uint32_t __fastcall Flag(Face *face, void *, uint32_t value)
{
    Log({Code, IndexOf(face), value & 0xff});
    return kDirty;
}
template <uint32_t Code> uint32_t __fastcall Pair(Face *face, void *, uint32_t a, uint32_t b)
{
    Log({Code, IndexOf(face), a, b});
    return Bool(true);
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
uint32_t __fastcall ExtensionsAdd(Face *, void *, uint32_t type, const cIGZString *extension)
{
    Log({0x803, type, TextOf(extension)});
    return Bool(true);
}

Table gSegmentTable{S(0, &SegmentQuery), S(3, &SegmentInit), S(5, &SegmentOpen), S(11, &SegmentGetPath), S(12, &SegmentSetPath),
                    S(16, &SegmentSetId), S(17, &SegmentSetCache), S(22, &SegmentOpenRecord)};
Table gPackageTable{S(0, &SegmentQuery), S(14, &Pair<0x614>), S(49, &Flag<0x649>), S(50, &Flag<0x650>)};
Table gDirectoryTable{S(0, &SegmentQuery), S(3, &DirectoryAsSegment), S(10, &DirectorySetGroup), S(12, &DirectoryGetExtensions),
                      S(15, &DirectorySetDigits), S(16, &Flag<0x716>), S(23, &DirectorySetConverter), S(28, &Flag<0x728>),
                      S(29, &Flag<0x729>)};
Table gExtensionsTable{S(3, &ExtensionsAdd)};

uint32_t __fastcall CreatorQuery(Face *, void *, uint32_t iid, void **out)
{
    Log({0x900, iid});
    *out = Counted(gCreator);
    return Bool(true);
}
// The settings of a sound creator: slot 3 of their face.
uint32_t __fastcall CreatorSet(Face *, void *, uint32_t key, const cIGZString *value, uint32_t c, uint32_t d)
{
    Log({0x903, key, TextOf(value), c, d});
    return kDirty;
}
uint32_t __fastcall CreatorAddType(Face *, void *, uint32_t type, const cIGZString *classId)
{
    Log({0x904, type, TextOf(classId)});
    return Bool(true);
}
Table gCreatorTable{S(0, &CreatorQuery), S(3, &CreatorSet), S(4, &CreatorAddType)};

uint32_t __fastcall RecordQuery(Face *face, void *, uint32_t iid, void **out)
{
    Log({0xa00, iid});
    if (!gRecordIsSerial) return Bool(false);
    ++gRecord.refs;
    *out = face;
    return Bool(true);
}
Table gRecordTable{S(0, &RecordQuery)};
uint32_t __fastcall RecordFileSetRecord(Face *, void *, void *record)
{
    Log({0xb03, P(record)});
    return Bool(true);
}
cRZFile *__fastcall RecordFileAsFile(Face *, void *)
{
    Log({0xb05});
    return gResourceFile;
}
Table gRecordFileTable{S(3, &RecordFileSetRecord), S(5, &RecordFileAsFile)};

uint32_t __fastcall GetClassObject(Face *, void *, uint32_t classId, uint32_t iid, void **out)
{
    Log({0x103, classId, iid, P(*out)});
    if ((classId == kPackageClass && iid == cIGZDBSegmentPackedFile::kIid) ||
        (classId == kDirectoryClass && iid == cIGZPersistDBSegmentDirectoryFiles::kIid)) {
        if (gSegmentCount == kMaxSegments) return Bool(false);
        Segment &made = gSegments[gSegmentCount++];
        made.isPackage = classId == kPackageClass;
        ++made.refs;
        *out = made.isPackage ? &made.package : &made.directory;
        return Bool(true);
    }
    if (classId == kRecordFileClass && iid == kRecordFileIid && gRecordFileMade) {
        *out = Counted(gRecordFile);
        return Bool(true);
    }
    if (iid == kSoundCreatorIid && classId == kTrueButNull) return Bool(true);
    if ((iid == kSoundCreatorIid || iid == cIGZSndDataSourceCreator::kIid) && classId >> 12 == 9) {
        *out = Counted(gCreator);
        return Bool(true);
    }
    return Bool(false);
}
Face *__cdecl StandGZCOM() { return &gRegistry.face; }
Table gRegistryTable{S(3, &GetClassObject)};

// ---- the services ----

uint32_t __fastcall GetSystemService(Face *, void *, uint32_t id, uint32_t iid, void **out)
{
    struct Service {
        uint32_t id, iid;
        bool present;
        Object *object;
    };
    for (const Service &service : {Service{0x1af85bfb, 0x3af85bb7, gHasSoundManager, &gSoundManager},
                                   Service{0x23cecba0, 0x106077d2, gHasSoundSystem, &gSoundSystem},
                                   Service{0x1b2ce671, 0xbb1bd9a8, gHasHitMan, &gHitMan},
                                   Service{0x056b906e, 0x656b8efc, gHasManager, &gManager}})
        if (id == service.id && iid == service.iid && service.present) {
            *out = Counted(*service.object);
            return Bool(true);
        }
    return Bool(false);
}
Face *__fastcall FrameworkCommandLine(Face *, void *) { return &gCommandLine.face; }
Table gFrameworkTable{S(5, &GetSystemService), S(21, &FrameworkCommandLine)};
uint32_t __fastcall IsSwitchPresent(Face *, void *, const cIGZString *name)
{
    Log({0x209, TextOf(name)});
    return Bool(gNoLegacyKeys);
}
Table gCommandLineTable{S(9, &IsSwitchPresent)};
const cIGZString *__fastcall SystemGetName(Face *, void *) { return gDataDirectory; }
uint32_t __fastcall SystemSetNamedValue(Face *, void *, const cIGZString *name, uint32_t value)
{
    Log({0x323, TextOf(name), value});
    return Bool(true);
}
Table gSoundSystemTable{S(20, &SystemGetName), S(23, &SystemSetNamedValue)};

template <uint32_t Code> uint32_t __fastcall Log1(Face *, void *, uint32_t a)
{
    Log({Code, a});
    return Bool(true);
}
template <uint32_t Code> uint32_t __fastcall Log2(Face *, void *, uint32_t a, uint32_t b)
{
    Log({Code, a, b});
    return Bool(true);
}
template <uint32_t Code> uint32_t __fastcall Log3(Face *, void *, uint32_t a, uint32_t b, uint32_t c)
{
    Log({Code, a, b, c});
    return Bool(true);
}
uint32_t __fastcall QueryCreator(Face *, void *, uint32_t id, uint32_t iid, void **out)
{
    Log({0x428, id, iid});
    *out = Counted(gCreator);
    return Bool(true);
}
Table gSoundManagerTable{S(8, &Log1<0x408>), S(10, &Log1<0x410>), S(15, &Log1<0x415>), S(25, &Log2<0x425>), S(28, &QueryCreator)};

bool gTakesTracks;
uint32_t __fastcall HitAddTrackFile(Face *, void *, const cIGZString *path)
{
    Log({0xc09, TextOf(path)});
    return Bool(gTakesTracks);
}
uint32_t __fastcall HitAddTrackResource(Face *, void *, const uint32_t *key)
{
    Log({0xc10, key[0], key[1], key[2], key[3]});
    return Bool(gTakesTracks);
}
void __fastcall HitSetSegment(Face *, void *, uint32_t group, Face *segment)
{
    Log({0xc44, group, IndexOf(segment), segment == &SegmentOf(segment).segment});
    gGroups[group] = &SegmentOf(segment);
}
uint32_t __fastcall HitQuerySegment(Face *, void *, uint32_t group, uint32_t iid, void **out)
{
    Log({0xc45, group, iid});
    const auto found = gGroups.find(group);
    return found == gGroups.end() ? Bool(false) : SegmentQuery(&found->second->segment, nullptr, iid, out);
}
Table gHitManTable{S(9, &HitAddTrackFile), S(10, &HitAddTrackResource), S(44, &HitSetSegment), S(45, &HitQuerySegment),
                   S(49, &Log2<0xc49>)};

uint32_t __fastcall ManagerFindSegment(Face *, void *, const uint32_t *key, void **out)
{
    Log({0xd34, key[0], key[1], key[2], key[3]});
    if (!gRecordFound) return Bool(false);
    ++gSegments[0].refs;
    *out = &gSegments[0].segment;
    return Bool(true);
}
uint32_t __fastcall ManagerCount(Face *, void *) { return kKnownSegments; }
uint32_t __fastcall ManagerGetSegments(Face *, void *, Face **out, uint32_t *count)
{
    Log({0xd38, *count});
    for (unsigned i = 0; i < kKnownSegments; ++i) {
        ++gSegments[i].refs;
        out[i] = &gSegments[i].segment;
    }
    *count = kKnownSegments;
    return kKnownSegments;
}
template <uint32_t Code> uint32_t __fastcall ManagerAdd(Face *, void *, Face *segment)
{
    Log({Code, IndexOf(segment), segment == &SegmentOf(segment).segment});
    return Bool(true);
}
Face *__fastcall ManagerDefault(Face *, void *) { return &gSegments[2].segment; }
Table gManagerTable{S(20, &Log3<0xd20>), S(28, &ManagerAdd<0xd28>), S(29, &ManagerAdd<0xd29>), S(34, &ManagerFindSegment),
                    S(35, &ManagerCount), S(38, &ManagerGetSegments), S(47, &ManagerDefault)};

const std::pair<Object *, Table *> kObjects[] = {
    {&gFramework, &gFrameworkTable}, {&gCommandLine, &gCommandLineTable}, {&gSoundSystem, &gSoundSystemTable},
    {&gSoundManager, &gSoundManagerTable}, {&gHitMan, &gHitManTable}, {&gManager, &gManagerTable},
    {&gRegistry, &gRegistryTable}, {&gExtensions, &gExtensionsTable}, {&gCreator, &gCreatorTable},
    {&gRecord, &gRecordTable}, {&gRecordFile, &gRecordFileTable}};

HitCreatorSections &Sections() { return *GameAddress<HitCreatorSections>(0x10fae60); }

// An import of the image that goes to Windows for the test's length.
struct RealImport : Cell<void *> {
    explicit RealImport(const char *name) : Cell(impfx::FindImport(name))
    {
        *at = reinterpret_cast<void *>(GetProcAddress(GetModuleHandleA("kernel32.dll"), name));
    }
};

struct Environment {
    GameHeap heap;
    Cell<void *> framework{0x10c9378}, cachedFramework{0x10f5194}, cachedManager{0x10f51a8};
    Cell<const cIGZString *> allowKey{0x10fae58};
    // cRZFileName's constructor completes a relative path with these. They only read.
    RealImport currentDirectory{"GetCurrentDirectoryW"}, driveType{"GetDriveTypeW"}, fullPath{"GetFullPathNameW"};
    shape::StandIn registry{0x1ae18d, &GZCOM, &StandGZCOM};
    cRZString allowText{"AllowTextAsKey"}, dataDirectory;
    uint8_t savedSections[sizeof(HitCreatorSections)];
    char workingDirectory[MAX_PATH]; // the sandbox, meanwhile: without a sound system the paths are relative ones

    Environment() : dataDirectory(SandboxFile("").c_str())
    {
        // The game's static initialisers haven't run: the key's cell and the sections are set up here.
        *GameAddress<const cIGZString *>(0x10fae58) = &allowText;
        std::memcpy(savedSections, &Sections(), sizeof(savedSections));
        new (&Sections()) HitCreatorSections;
        gDataDirectory = &dataDirectory;
        GetCurrentDirectoryA(sizeof(workingDirectory), workingDirectory);
        SetCurrentDirectoryA(SandboxFile("").c_str());
        WriteText("one.package", "1");
        WriteText("two.package", "2");
    }
    ~Environment()
    {
        SetCurrentDirectoryA(workingDirectory);
        std::destroy_at(&Sections());
        std::memcpy(static_cast<void *>(&Sections()), savedSections, sizeof(savedSections));
    }
};

void ResetFakes(std::mt19937 &rng)
{
    gLog.clear();
    gGroups.clear();
    Sections().clear();
    for (const auto &[object, table] : kObjects) {
        object->refs = 100;
        object->face = {table->slot, object};
    }
    for (Segment &segment : gSegments) {
        segment.refs = 100;
        segment.segment = {gSegmentTable.slot, &segment};
        segment.package = {gPackageTable.slot, &segment};
        segment.directory = {gDirectoryTable.slot, &segment};
        segment.isPackage = true;
        segment.path.clear();
    }
    gSegmentCount = kKnownSegments;
    gSegments[0].path = SandboxFile("other.package");
    gSegments[1].path = SandboxFile(rng() % 2 ? "ONE.package" : "three.package"); // paths compare without case
    gSegments[1].isPackage = rng() % 2 != 0;
    gSegments[2].path = SandboxFile("sounds");
    *GameAddress<void *>(0x10c9378) = *GameAddress<void *>(0x10f5194) = &gFramework.face;
    *GameAddress<void *>(0x10f51a8) = nullptr;
    gHasSoundSystem = rng() % 6 != 0;
    gHasSoundManager = rng() % 6 != 0;
    gHasHitMan = rng() % 6 != 0;
    gHasManager = rng() % 6 != 0;
    gNoLegacyKeys = rng() % 2 != 0;
    gHasExtensions = rng() % 6 != 0;
    gInits = rng() % 6 != 0;
    gOpens = rng() % 6 != 0;
    gRecordFound = rng() % 6 != 0;
    gRecordOpens = rng() % 6 != 0;
    gRecordIsSerial = rng() % 6 != 0;
    gRecordFileMade = rng() % 6 != 0;
    gTakesTracks = rng() % 2 != 0;
}

// ---- the ini file ----

std::string Number(uint32_t value, std::mt19937 &rng)
{
    char text[16];
    std::snprintf(text, sizeof(text), rng() % 2 ? "0x%x" : "%u", value);
    return text;
}
const char *const kPaths[] = {"%DataDirectory%one.package", " %DataDirectory%two.package ", "%DataDirectory%none.package",
                              "%datadirectory%one.package"};
std::string PathText(std::mt19937 &rng) { return rng() % 5 ? kPaths[rng() % std::size(kPaths)] : SandboxFile("two.package"); }
std::string PackageValue(std::mt19937 &rng)
{
    const std::string id = Number(rng() % 5 ? kPackageClass : 0xbad, rng);
    const std::string group = rng() % 2 ? ";GroupsA;" : ";GroupsB;";
    return id + group + PathText(rng);
}
std::string DirectoryValue(std::mt19937 &rng)
{
    const std::string id = Number(rng() % 5 ? kDirectoryClass : 0xbad, rng);
    return id + (rng() % 2 ? ";%DataDirectory%sounds" : "; C:\\Sounds ");
}
std::string TypesValue(std::mt19937 &rng)
{
    static const char *const kExtensions[] = {":wav", ":mp3", ":spx:more", "", ":"};
    std::string text;
    for (unsigned n = 1 + rng() % 3; n; --n) {
        text += Number(0x40 + rng() % 4, rng);
        text += kExtensions[rng() % std::size(kExtensions)];
        if (n > 1) text += ",";
    }
    return text;
}
std::string NumbersValue(std::mt19937 &rng)
{
    std::string text = Number(rng() % 9, rng);
    for (unsigned n = rng() % 4; n; --n) text += "," + Number(rng() % 9, rng);
    return text;
}
std::string CreatorValue(std::mt19937 &rng)
{
    const std::string classId = Number(rng() % 5 ? 0x9001 : 0xbad, rng);
    return classId + "," + Number(rng() % 4, rng);
}
std::string SettingsValue(std::mt19937 &rng)
{
    static const char *const kValues[] = {"SettingsA", "SettingsB,rest", ",SettingsA", ","};
    return kValues[rng() % std::size(kValues)];
}
std::string NamedValue(std::mt19937 &rng)
{
    const std::string classId = Number(rng() % 99, rng);
    return rng() % 5 ? classId + ",name" + std::to_string(rng() % 9) : classId;
}
std::string FileValue(std::mt19937 &rng) { return "track" + std::to_string(rng() % 9) + ".hit"; }
std::string NumberValue(std::mt19937 &rng) { return Number(rng(), rng); }

std::string RandomIni(std::mt19937 &rng)
{
    struct Section {
        const char *name;
        std::string (*value)(std::mt19937 &);
        uint32_t firstKey;
    };
    constexpr Section kSections[] = {
        {"SndFileDefaultDataSourceClassIds", &NamedValue, 0}, {"PackedDbSegments", &PackageValue, 1},
        {"DBSegments", &DirectoryValue, 1}, {"DBSegmentDirectoryFiles", &TypesValue, 1}, {"TrackDataBlocks", &FileValue, 0},
        {"PackedTrackDataBlocks", &NumbersValue, 0}, {"HitManTypeGroups", &NumbersValue, 0x40},
        {"SndCreators", &SettingsValue, 0x9100}, {"ResourceFactories", &NumberValue, 0x50}, {"GroupsA", &NumberValue, 1},
        {"GroupsB", &NumberValue, 1}, {"CreatorA", &NumberValue, 0x60}, {"CreatorB", &NumberValue, 0x60},
        {"SettingsA", &NumberValue, 0}, {"SettingsB", &NumberValue, 0}};
    std::string text;
    const auto line = [&](const std::string &key, const std::string &value) { text += key + " = " + value + "\r\n"; };
    if (rng() % 6) {
        text += "[Config]\r\n";
        if (rng() % 4) line("DefaultSndDataSourcePlayer2DClassId", NumberValue(rng));
        if (rng() % 4) line("DefaultSndDataSourcePlayer3DClassId", NumberValue(rng));
        static const char *const kAllowed[] = {"true", "True", "false"};
        if (rng() % 4) line("AllowTextAsKey", kAllowed[rng() % 3]);
    }
    for (const Section &section : kSections) {
        if (rng() % 6 == 0) continue;
        text += "[" + std::string(section.name) + "]\r\n";
        if (rng() % 3 == 0) line("BEGIN_GROUP", "x");
        for (unsigned n = rng() % 5; n; --n) {
            const std::string key = Number(section.firstKey + rng() % 9, rng);
            line(key, section.value(rng));
        }
        if (rng() % 3 == 0) line("END_GROUP", "x");
        if (section.value == &SettingsValue && rng() % 2) line(Number(rng() % 2 ? kTrueButNull : 0xbad, rng), "SettingsA");
    }
    if (rng() % 6) {
        text += "[SndDataSourceCreators]\r\n";
        if (rng() % 4) line("CreatorA", CreatorValue(rng));
        if (rng() % 4) line("CreatorB", CreatorValue(rng));
    }
    return text;
}

// ---- a side's file ----

bool gHooked;
const HookedTable &HookedFace(unsigned face)
{
    static const HookedTable tables[] = {MakeHookedTable(cHitIniFile::kVTable, kSlots[0]), MakeHookedTable(cHitIniFile::kVTable40, kSlots[1])};
    return tables[face];
}
template <class T> T &At(cHitIniFile *file, uint32_t offset) { return *reinterpret_cast<T *>(reinterpret_cast<uint8_t *>(file) + offset); }
void UseHookedTables(cHitIniFile *file)
{
    if (gOurs && gHooked)
        for (unsigned face = 0; face < 2; ++face) At<uint32_t>(file, kFaceOffsets[face]) = P(HookedFace(face).data());
}
Words Dump(cHitIniFile *file)
{
    Words out;
    for (unsigned face = 0; face < 2; ++face) {
        const uint32_t word = At<uint32_t>(file, kFaceOffsets[face]);
        out.push_back((gOurs && gHooked && word == P(HookedFace(face).data())) ||
                      vtpair::IsTableOf(word, gOurs ? vtpair::Side::Ours : vtpair::Side::Original, kPairs[face].gameRva));
    }
    out.insert(out.end(), {At<uint32_t>(file, 0x44), At<uint8_t>(file, 0x50), At<uint8_t>(file, 0x51), TextOf(&At<cRZString>(file, 0x54)),
                           At<uint32_t>(file, 0x74), TextOf(&file->mPath), uint32_t(file->mLoaded), uint32_t(file->mEnabled),
                           uint32_t(file->mSections.size()), uint32_t(file->mFile != nullptr)});
    const auto &groups = At<std::set<uint32_t>>(file, 0x48);
    out.push_back(uint32_t(groups.size()));
    out.insert(out.end(), groups.begin(), groups.end());
    return out;
}
void DumpFakes(Words &out)
{
    for (const auto &[object, table] : kObjects) out.push_back(uint32_t(object->refs));
    for (const Segment &segment : gSegments) out.push_back(uint32_t(segment.refs));
    for (const auto &[id, section] : Sections()) out.insert(out.end(), {id, TextOf(&section)});
}

constexpr cGZPersistResourceKey kKey{0x11, 0x22, 0x33, 0x44};
enum class Made { FromPath, FromMissingPath, Empty, FromResource };
cHitIniFile *Build(void *memory, Made how)
{
    if (how == Made::Empty) return Pick(0xb2a8ec, &Adapters::Construct)(memory, nullptr);
    if (how == Made::FromResource) return Pick(0xb2a803, &Adapters::ConstructFromResource)(memory, nullptr, &kKey);
    const cRZString path(SandboxFile(how == Made::FromMissingPath ? "missing.ini" : "hit.ini").c_str());
    return Pick(0xb2a876, &Adapters::ConstructFromPath)(memory, nullptr, &path);
}

using Body = std::function<void(cHitIniFile *file, Words &out, std::mt19937 &rng)>;
struct Call {
    Body body;
    bool needsHitMan = false, needsManager = false;
};
// `made` picks the constructor. A file that isn't found is mostly opened by OpenPath then.
void RunSeeds(difftest::Context &ctx, unsigned seeds, Made (*made)(std::mt19937 &), const Call &(*call)(uint32_t seed))
{
    const Environment environment;
    gContext = &ctx;
    for (uint32_t seed = 1; seed <= seeds && ctx.failures.empty(); ++seed) {
        struct Outcome {
            Words results, log, file, fakes;
        } outcome[2];
        ++ctx.cases;
        std::mt19937 textRng(seed);
        WriteText("hit.ini", RandomIni(textRng));
        const Call &tested = call(seed);
        for (int side = 0; side < 2; ++side) {
            Outcome &out = outcome[side];
            gOurs = side == 1;
            gHooked = seed % 2 != 0;
            std::mt19937 rng(seed * 2654435761u + 3);
            char mark[64];
            std::snprintf(mark, sizeof(mark), "%s: seed %u", gOurs ? "ours" : "original", seed);
            ctx.Mark(mark);
            ResetFakes(rng);
            gHasHitMan |= tested.needsHitMan;
            gHasManager |= tested.needsManager;
            gResourceFile = new ResourceFile(SandboxFile("hit.ini").c_str());
            gResourceFile->AddRef();

            alignas(8) uint8_t buffer[kSize];
            for (uint8_t &byte : buffer) byte = uint8_t(rng());
            buffer[0x51] = 0; // see the narrowings
            cHitIniFile *const file = Build(buffer, made(rng));
            out.file = Dump(file);
            UseHookedTables(file);
            if (!At<uint8_t>(file, 0x51) && rng() % 4) {
                const cRZString path(SandboxFile("hit.ini").c_str());
                out.results.push_back(static_cast<cIHitIniFile *>(file)->OpenPath(path));
            }
            tested.body(file, out.results, rng);
            const Words after = Dump(file);
            out.file.insert(out.file.end(), after.begin(), after.end());
            DumpFakes(out.fakes);
            Pick(0xb2a958, &Adapters::Destruct)(file, nullptr);
            DumpFakes(out.fakes);
            out.fakes.push_back(gResourceFile->Release());
            out.log = gLog;
        }
        Differs(ctx, "results", outcome[0].results, outcome[1].results, seed) || Differs(ctx, "calls", outcome[0].log, outcome[1].log, seed) ||
            Differs(ctx, "files", outcome[0].file, outcome[1].file, seed) || Differs(ctx, "fakes", outcome[0].fakes, outcome[1].fakes, seed);
    }
}

// ---- the calls ----

void __cdecl LogEntry(const cIGZString *key, const cIGZString *value, void *context)
{
    Log({0xe00, TextOf(key), TextOf(value), P(context)});
}
const char *const kNames[] = {"Config", "DBSegments", "HitManTypeGroups", "Nothing"};
const char *const kKeys[] = {"AllowTextAsKey", "defaultsnddatasourceplayer2dclassid", "1", "None"};

template <uint32_t Rva, bool(__fastcall *Ours)(cHitIniFile *, void *)> void Section(cHitIniFile *file, Words &out, std::mt19937 &)
{
    out.push_back(Pick(Rva, Ours)(file, nullptr));
}
cIHitIniFile *Hit(cHitIniFile *file) { return file; }

const Call kCalls[] = {
    {[](cHitIniFile *file, Words &out, std::mt19937 &) { out.push_back(Hit(file)->LoadAll()); }, true, true},
    {[](cHitIniFile *file, Words &out, std::mt19937 &) { out.push_back(Hit(file)->LoadDirectories()); }, false, true},
    {[](cHitIniFile *file, Words &out, std::mt19937 &) { out.push_back(file->LoadScriptsAndCreators()); }},
    // The entries, through either face.
    {[](cHitIniFile *file, Words &out, std::mt19937 &rng) {
        for (int i = 0; i < 3; ++i) {
            const cRZString section(kNames[rng() % std::size(kNames)]), key(kKeys[rng() % std::size(kKeys)]);
            cRZString value("before");
            out.push_back(rng() % 2 ? file->GetString(section, key, &value) : Hit(file)->GetString(section, key, &value));
            out.push_back(TextOf(&value));
            out.push_back(rng() % 2 ? file->ForEachKey(section, &LogEntry, &gLog) : Hit(file)->ForEachKey(section, &LogEntry, &gLog));
        }
    }},
    {[](cHitIniFile *file, Words &out, std::mt19937 &) {
        for (const uint32_t iid : {1u, cIHitIniFile::kIid, 0x77u}) {
            void *face = nullptr;
            out.push_back(Hit(file)->QueryInterface(iid, &face));
            out.push_back(face ? P(face) - P(file) : 0x99);
        }
        out.push_back(Hit(file)->AddRef());
        out.push_back(Hit(file)->Release());
        out.push_back(Hit(file)->Release());
    }},
    {[](cHitIniFile *file, Words &out, std::mt19937 &rng) {
        const cRZString path(SandboxFile(rng() % 2 ? "hit.ini" : "missing.ini").c_str());
        out.push_back(Hit(file)->OpenPath(path));
        out.push_back(file->LoadFromResource(kKey));
        out.push_back(file->ForEachKey(cRZString("DBSegments"), &LogEntry, nullptr));
    }},
    {&Section<0xb2ba2e, &Adapters::LoadPackedSegments>, false, true},
    {&Section<0xb2be3d, &Adapters::LoadTrackFiles>},
    {&Section<0xb2baf3, &Adapters::LoadTrackResources>},
    {&Section<0xb2b8b5, &Adapters::LoadTypeGroups>, true},
    {&Section<0xb2b83e, &Adapters::LoadDataSourceCreators>},
    {&Section<0xb2bc71, &Adapters::LoadSoundCreators>},
    {&Section<0xb2bb80, &Adapters::LoadResourceFactories>},
    // Single entries, for their results.
    {[](cHitIniFile *file, Words &out, std::mt19937 &rng) {
        const uint32_t group = 1 + rng() % 3;
        const cRZString package(PackageValue(rng).c_str()), directory(DirectoryValue(rng).c_str());
        cRZString types(TypesValue(rng).c_str());
        out.push_back(Pick(0xb2c49b, &Adapters::AddPackedSegment)(file, nullptr, group, &package));
        out.push_back(Pick(0xb2c170, &Adapters::AddDirectory)(file, nullptr, group + rng() % 2, &directory));
        out.push_back(Pick(0xb2bf48, &Adapters::AddDirectoryTypes)(file, nullptr, group + rng() % 2, &types));
        out.push_back(TextOf(&types)); // it is read up
        out.push_back(Pick(0xb2c2a8, &Adapters::OpenDirectory)(file, nullptr, group + rng() % 2, &directory));
    }, false, true},
    {[](cHitIniFile *file, Words &out, std::mt19937 &rng) {
        const cRZString path(FileValue(rng).c_str()), key(NumbersValue(rng).c_str());
        out.push_back(Pick(0xb2c9f5, &Adapters::AddTrackFile)(file, nullptr, &path));
        out.push_back(Pick(0xb2c86f, &Adapters::AddTrackResource)(file, nullptr, &key));
    }},
    {[](cHitIniFile *file, Words &out, std::mt19937 &rng) {
        const cRZString path(SandboxFile(rng() % 2 ? "one.package" : "two.package").c_str());
        out.push_back(P(Pick(0xb2b157, &Adapters::FindSegment)(file, nullptr, &path)));
    }, false, true},
};

} // namespace

// Every call, on a file made from a path, one that isn't there, or none.
DIFF_TEST(HitIni_Calls, 0xb2a876, 0xb2a8ec, 0xb2a958, 0xb2a9f3, 0xb2b57a, 0xb2ac97, 0xb2c49b, 0xb2c170, 0xb2bf48, 0xb2c2a8, 0xb2bc71,
          0xb2b8b5, 0xb2b83e, 0xb2bb80, 0xb2b157)
{
    RunSeeds(
        ctx, 4000,
        [](std::mt19937 &rng) {
            const uint32_t how = rng() % 6;
            return how == 0 ? Made::FromMissingPath : how == 1 ? Made::Empty : Made::FromPath;
        },
        [](uint32_t seed) -> const Call & { return kCalls[seed / 2 % std::size(kCalls)]; });
}

// The file read from a resource: each way it can fail, and what is read from it.
DIFF_TEST(HitIni_Resource, 0xb2a803, 0xb2cae7)
{
    static const Call kRead{[](cHitIniFile *file, Words &out, std::mt19937 &rng) {
        if (rng() % 2) out.push_back(file->LoadFromResource(kKey));
        out.push_back(file->ForEachKey(cRZString("DBSegments"), &LogEntry, nullptr));
    }};
    RunSeeds(ctx, 1000, [](std::mt19937 &) { return Made::FromResource; }, [](uint32_t) -> const Call & { return kRead; });
}

// The factory and the ends of a file: Release's last, and the deleting destructor with its flag and without.
DIFF_TEST(HitIni_Lifetime, 0xb2a9d2, 0xb2ca8a, 0xb2a9b3)
{
    const Environment environment;
    gContext = &ctx;
    for (uint32_t seed = 0; seed < 48 && ctx.failures.empty(); ++seed) {
        Words out[2];
        ++ctx.cases;
        for (int side = 0; side < 2; ++side) {
            gOurs = side == 1;
            gHooked = seed % 2 != 0;
            std::mt19937 rng(seed);
            ResetFakes(rng);
            cIHitIniFile *const face = Pick(0xb2a9d2, &cHitIniFile::Create)();
            cHitIniFile *const file = static_cast<cHitIniFile *>(face);
            out[side] = Dump(file);
            UseHookedTables(file);
            At<uint32_t>(file, 0x74) = P(Counted(gRecordFile)); // released with the file
            switch (seed / 2 % 3) {
            case 0:
                face->AddRef();
                face->AddRef();
                out[side].push_back(face->Release());
                out[side].push_back(face->Release());
                break;
            case 1: Pick(0xb2a9b3, &Adapters::DeletingDestructor)(file, nullptr, 1); break;
            default:
                out[side].push_back(Pick(0xb2a9b3, &Adapters::DeletingDestructor)(file, nullptr, 0) == file);
                ::operator delete(static_cast<void *>(file));
            }
            DumpFakes(out[side]);
        }
        Differs(ctx, "outcomes", out[0], out[1], seed);
    }
}
