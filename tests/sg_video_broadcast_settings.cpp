// Differential tests of nTSSG::cVideoBroadcastManager's settings code (lane 261124g):
//   - VideoBroadcastManager_AddFolder: AddBroadcastFolder 0x2aa120, the image's entry against ours, each on a manager
//     its own constructor built (0x2a9ca0 / ours), destroyed by its own destructor.
// The fakes (tests/sg_video_broadcast_fx.h, section "lane 261124g") are the persist system's resource manager and its
// open segments, the COM director's directory-files object and its segment face, the extension map, and
// DirectoryScan's constructor and destructor (stood in on both sides: the scan's own code is tested on its own). The
// persist getter's cache (0x10faf6c) starts empty (the framework's slot 5 asked) or already the fake persist system.
// Narrowing: the directory-files object always answers the segment iid (as cGZDBSegmentDirectoryFiles does); the
// original goes on through a null segment otherwise (ORIGINAL-BUG in src/sg/cVideoBroadcastManager.cpp).
//   - VideoBroadcastManager_LoadChannels: LoadBroadcastChannels 0x2aa5f0, the ini's code and the option lists stood in.
//   - VideoBroadcastManager_ReadSettings: ReadBroadcastSettings 0x2acc80 with OpenSettingsFile 0x2abd30,
//     FileInstanceOf 0x2abbd0, AddChannel 0x2a9ec0, GroupOfDirectory, the channel's constructor, setters, AddRef and
//     Release run real on both sides; the settings resource's segment, record, record-file wrapper and the ini on it,
//     the user movies option, EnsureDirectory, the channel's Prepare, AddBroadcastFolder and the path resolver under
//     cRZFileName (a fixed current directory) are the fakes. Narrowing:
//     the segment's OpenRecord always gives the record (cGZDBSegmentPackedFile's does for a key FindSegmentWithKey
//     found); the original closes a null record otherwise (ORIGINAL-BUG in src).
//   - VideoBroadcastManager_Initialize: Initialize 0x2ac040 (the manager's face +8), already initialised or not, called
//     once or twice, the held object given or not and one there before (the same or another), the persist system
//     cached, absent or asked for; the message subscription 0x1c0458, the two option lists, PathExists,
//     DirectoryExists, the scan and its ListFiles, the persist system's key list, LoadBroadcastChannels and
//     ReadBroadcastSettings (each tested on its own) and the path resolver are the fakes.
#include "sg_video_broadcast_fx.h"

#include "app/AppInit.h"
#include "app/AppServices2.h"
#include "app/IniFile.h"
#include "misc/UtilitiesC.h"
#include "rz/cRZFile.h"
#include "app/SpecialFolders.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"

#include <algorithm>
#include <iterator>

namespace {

using namespace vbfx;
using Mgr = nTSSG::cVideoBroadcastManager;

#define VB_SET_MGR_TABLES(X)                                                                                             \
    X(SetMgrUnknown, "??_7cVideoBroadcastManager@nTSSG@@6BcRZUnknown@@@", 0xdb35f4)                                   \
    X(SetMgrManager, "??_7cVideoBroadcastManager@nTSSG@@6BcIVideoBroadcastManager@1@@", 0xdb3610)                       \
    X(SetMgrMessage, "??_7cVideoBroadcastManager@nTSSG@@6BcIGZMessageTarget2@@@", 0xdb3638)                             \
    X(SetMgrConverter, "??_7cVideoBroadcastManager@nTSSG@@6BcIGZFileNameToResKeyConverter@@@", 0xdb364c)
VTFACES_TABLES(VB_SET_MGR_TABLES);

uint32_t MgrWord(uint32_t w)
{
    w = VTFACES_MAP(VB_SET_MGR_TABLES, w, w);
    if (w == P(cRZString::VTable()) || w == P(GameAddress<void>(cRZString::kVTable))) return 0x05150000u;
    return SetNorm(w);
}

// The manager's words, its set and map counts, the settings path's text and the flags.
void DumpMgr(Blob &b, uint8_t *obj)
{
    for (uint32_t at = 0; at < 0x20; at += 4) b.push_back(at == 0x14 ? Word(obj, at) & 0xff : MgrWord(Word(obj, at)));
    b.push_back(Word(obj, 0x24)), b.push_back(Word(obj, 0x2c));
    const Mgr *const m = reinterpret_cast<const Mgr *>(obj);
    const std::string &text = m->mSettingsPath.mString.mString;
    b.push_back(MgrWord(Word(obj, 0x30)));
    b.push_back(uint32_t(text.size())), b.push_back(TextHash(text.c_str(), uint32_t(text.size())));
    b.push_back(Word(obj, 0x4c));
    b.push_back(Word(obj, 0x50) & 0xffffff);
}

enum PathId : unsigned {
    pScanEmpty, pNoPersist, pCached, pPresent, pNullSegment, pClassMiss, pNoExtMap, pInitFails, pOpenFails, pAdded,
    pCommercial, pNullFramework, kPaths
};
const char *const kPathNames[kPaths] = {
    "the scan finds nothing", "no persist system", "the persist system already cached", "the folder already open",
    "a null segment listed", "no directory-files object", "no extension map", "Init fails", "Open fails",
    "the segment added", "a commercial folder", "no framework"};

using Fn = bool(__fastcall *)(void *, void *, const cRZString *, uint32_t);

struct Entries {
    void *ctor, *dtor, *add;
};

void RunSide(Blob &b, const Entries &e, uint32_t seed, const char *folder, bool commercial, bool cached,
             Paths<kPaths> *paths)
{
    std::mt19937 draw(seed * 3 + 2), fill(seed * 7 + 5);
    StartSettingsSide(draw);
    void **const cell = GameAddress<void *>(0x10faf6c);
    *cell = cached ? &gSetPersist : nullptr;
    shape::DeleteRecorder deletes;
    deletes.Begin();
    uint8_t *const obj = static_cast<uint8_t *>(::operator new(Mgr::kSize));
    for (uint32_t at = 0; at < Mgr::kSize; at += 4) *reinterpret_cast<uint32_t *>(obj + at) = fill() % 2 ? 0 : fill();
    CallFn(e.ctor, obj, 0, nullptr);
    gSetMgr = obj;
    // Called once, or twice (as LoadBroadcastChannels 0x2aa5f0 calls it per folder: the second meets the first's path).
    alignas(cRZString) uint8_t dirMemory[sizeof(cRZString)];
    cRZString &dir = *reinterpret_cast<cRZString *>(dirMemory);
    dir.Construct(folder);
    const uint32_t calls = 1 + (draw() % 3 == 0);
    for (uint32_t k = 0; k < calls; ++k) {
        const uint32_t r = reinterpret_cast<Fn>(e.add)(obj, nullptr, &dir, commercial ? 1u : 0x100u);
        b.push_back(0x5a00u | k), b.push_back(r & 0xff);
        DumpMgr(b, obj);
        DumpSettingsFakes(b);
        b.push_back(P(*cell) == P(&gSetPersist) ? 1u : *cell ? 2u : 0u);
    }
    // The caller's folder string is untouched.
    b.push_back(uint32_t(dir.mString.size())), b.push_back(TextHash(dir.mString.c_str(), uint32_t(dir.mString.size())));
    dir.Destruct();
    CallFn(e.dtor, obj, 0, nullptr);
    deletes.End();
    b.push_back(uint32_t(deletes.Count()));
    for (int i = 0; i < deletes.Count(); ++i) b.push_back(deletes.At(i).block == obj ? 0x0b000000u : 0x0c000000u), b.push_back(deletes.At(i).size);
    deletes.Release();
    ::operator delete(obj);
    DumpSettingsFakes(b);
    gSetMgr = nullptr;
    *cell = nullptr;
    if (paths) {
        if (!SetCalls(kSetScanNew)) return;
        if (gSetScanCount == 0) paths->Hit(pScanEmpty);
        if (cached) paths->Hit(pCached);
        if (gSetFrameworkNull && !cached) paths->Hit(pNullFramework);
        if (gSetScanCount && !SetCalls(kSetSegCount)) paths->Hit(pNoPersist);
        if (SetCalls(kSetSegCount) && !SetCalls(kSetClass)) paths->Hit(pPresent);
        if (SetCalls(kSetSegAt) > SetCalls(kSetGetPath)) paths->Hit(pNullSegment);
        if (SetCalls(kSetClass) > SetCalls(kSetFilesQuery)) paths->Hit(pClassMiss);
        if (SetCalls(kSetExtMap) > 0 && gSetExtMapNull) paths->Hit(pNoExtMap);
        if (SetCalls(kSetInit) > SetCalls(kSetOpen)) paths->Hit(pInitFails);
        if (SetCalls(kSetOpen) > SetCalls(kSetAddSegment)) paths->Hit(pOpenFails);
        if (SetCalls(kSetAddSegment)) paths->Hit(pAdded);
        if (commercial && SetCalls(kSetSetPath)) paths->Hit(pCommercial);
    }
}

DIFF_TEST(VideoBroadcastManager_AddFolder, 0x2aa120)
{
    using A = nTSSG::cVideoBroadcastManagerAdapters;
    const Entries e[2] = {
        {ctx.Original<void *>(0x2a9ca0), ctx.Original<void *>(0x2a9db0), ctx.Original<void *>(0x2aa120)},
        {reinterpret_cast<void *>(&A::Construct), reinterpret_cast<void *>(&A::Destruct),
         reinterpret_cast<void *>(&A::AddBroadcastFolder)}};
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    FakeAllocatorService allocator(ctx);
    shape::StandIn service(0x14323fu, &RZFramework, &SetStandService);
    shape::StandIn director(0x1ae18du, &GZCOM, &SetStandDirector);
    shape::StandIn scanNew(0x1c48dau, &DirectoryScanAdapters::Construct, &SetScanNew);
    shape::StandIn scanEnd(0x1c49ebu, &DirectoryScanAdapters::Destruct, &SetScanEnd);
    void **const cell = GameAddress<void *>(0x10faf6c);
    void *const savedCell = *cell;
    Paths<kPaths> paths{kPathNames};
    const char *const what = "video broadcast manager AddBroadcastFolder";
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed * 5 + 1);
        const char *const folder = kSetFolders[rng() % std::size(kSetFolders)];
        const bool commercial = rng() % 2, cached = rng() % 3 == 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            out[side].reserve(1u << 14);
            RunSide(out[side], e[side], seed, folder, commercial, cached, side == 0 ? &paths : nullptr);
        }
        if (!Same(ctx, out[0], out[1], what, seed)) break;
    }
    *cell = savedCell;
    paths.Check(ctx, what);
}

// ---- LoadBroadcastChannels 0x2aa5f0 ----

// The image's operator delete (0x824624) stood in for by the heap's, as its operator new is (GameNew).
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

// Absolute, as Initialize's are (a relative one makes cRZFileName ask the process's current directory).
const char *const kLoadPaths[] = {"C:\\TS2\\TSData\\Res\\Movies\\Broadcasts.ini", "D:/Docs/EA Games/Channels.ini",
                                  "E:\\a\\b\\", "C:\\TS2\\TSData\\Res\\Movies\\a longer name.ini", "F:\\x.ini"};

enum LoadPathId : unsigned {
    lNoNames, lUnknownSection, lGames, lNotGames, lFolder, lEmptyFolder, lNoDirs, lCommercial, lNoCommercial,
    lUserDirs, lManyNames, kLoadPathCount
};
const char *const kLoadPathNames[kLoadPathCount] = {
    "no [Broadcasts] names", "a name without its section", "IsGames 1", "IsGames other", "a folder under dirs",
    "an empty or missing folder", "a folder with no dirs", "a commercial folder", "no commercial folder",
    "user dirs", "three names or more"};

using LoadFn = void(__fastcall *)(void *, void *, const cRZString *);

void RunLoadSide(Blob &b, void *ctor, void *dtor, void *load, const LoadWorld &world, const char *iniPath,
                 uint32_t seed)
{
    std::mt19937 fill(seed * 11 + 3);
    gEventCount = 0;
    std::memset(gEvents, 0, sizeof gEvents);
    gLoad = world;
    gLoadIni = nullptr;
    uint8_t *const obj = static_cast<uint8_t *>(::operator new(Mgr::kSize));
    for (uint32_t at = 0; at < Mgr::kSize; at += 4) *reinterpret_cast<uint32_t *>(obj + at) = fill();
    CallFn(ctor, obj, 0, nullptr);
    gSetMgr = obj;
    // The flags as an earlier call left them.
    obj[0x50] = uint8_t(fill() % 2), obj[0x51] = uint8_t(fill() % 2), obj[0x52] = uint8_t(fill() % 2);
    alignas(cRZString) uint8_t pathMemory[sizeof(cRZString)];
    cRZString &path = *reinterpret_cast<cRZString *>(pathMemory);
    path.Construct(iniPath);
    reinterpret_cast<LoadFn>(load)(obj, nullptr, &path);
    DumpMgr(b, obj);
    b.push_back(gEventCount);
    for (unsigned i = 0; i < gEventCount; ++i) b.push_back(gEvents[i]);
    b.push_back(gLoadIni == nullptr);
    b.push_back(uint32_t(path.mString.size())), b.push_back(TextHash(path.mString.c_str(), uint32_t(path.mString.size())));
    path.Destruct();
    CallFn(dtor, obj, 0, nullptr);
    ::operator delete(obj);
    gSetMgr = nullptr;
}

DIFF_TEST(VideoBroadcastManager_LoadChannels, 0x2aa5f0)
{
    using A = nTSSG::cVideoBroadcastManagerAdapters;
    void *const ctor[2] = {ctx.Original<void *>(0x2a9ca0), reinterpret_cast<void *>(&A::Construct)};
    void *const dtor[2] = {ctx.Original<void *>(0x2a9db0), reinterpret_cast<void *>(&A::Destruct)};
    void *const load[2] = {ctx.Original<void *>(0x2aa5f0), reinterpret_cast<void *>(&A::LoadBroadcastChannels)};
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    FakeAllocatorService allocator(ctx);
    shape::StandIn iniNew(0x9c5d11u, const_cast<uint8_t *>(&cRZIniFile_Constructor), &LoadIniNew);
    shape::StandIn iniEnd(0x9c5e5du, const_cast<uint8_t *>(&cRZIniFile_Destructor), &LoadIniEnd);
    shape::StandIn forEach(0x9c5ef2u, shape::OurVirtualBody<cRZIniFile>(&cRZIniFile::ForEachKey), &LoadForEach);
    shape::StandIn get(0x9c679fu, shape::OurVirtualBody<cRZIniFile>(&cRZIniFile::GetString), &LoadGet);
    shape::StandIn dirs(0x1d0c60u, &appinit::GetAppOptionList, &LoadDirectories);
    shape::StandIn add(0x2aa120u, &Mgr::AddBroadcastFolder, &LoadAdd);
    Paths<kLoadPathCount> paths{kLoadPathNames};
    const char *const what = "video broadcast manager LoadBroadcastChannels";
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed * 13 + 7);
        const LoadWorld world = MakeLoadWorld(rng);
        const char *const iniPath = kLoadPaths[rng() % std::size(kLoadPaths)];
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            out[side].reserve(1u << 13);
            RunLoadSide(out[side], ctor[side], dtor[side], load[side], world, iniPath, seed);
        }
        if (!Same(ctx, out[0], out[1], what, seed)) break;
        // The paths, from the world (the same for both sides once they agree).
        if (world.nameCount == 0) paths.Hit(lNoNames);
        if (world.nameCount >= 3) paths.Hit(lManyNames);
        for (uint32_t i = 0; i < world.nameCount; ++i) {
            std::string name = world.names[i];
            while (!name.empty() && (name.front() == ' ' || name.front() == '\t')) name.erase(0, 1);
            while (!name.empty() && (name.back() == ' ' || name.back() == '\t')) name.pop_back();
            for (char &c : name) c = char(std::tolower(uint8_t(c)));
            const LoadSection *sec = nullptr;
            for (uint32_t k = 0; k < world.sectionCount && !sec; ++k)
                if (name == world.sections[k].name) sec = &world.sections[k];
            if (!sec) {
                paths.Hit(lUnknownSection);
                continue;
            }
            paths.Hit(sec->isGames && std::strtoul(sec->isGames, nullptr, 0) == 1 ? lGames : lNotGames);
            const bool folder = sec->folder && *sec->folder, commercial = sec->commercial && *sec->commercial;
            if (!folder) paths.Hit(lEmptyFolder);
            if (folder && world.gameCount + world.userCount == 0) paths.Hit(lNoDirs);
            if (folder && world.gameCount) paths.Hit(lFolder);
            if ((folder || commercial) && world.userCount) paths.Hit(lUserDirs);
            paths.Hit(commercial ? lCommercial : lNoCommercial);
        }
    }
    paths.Check(ctx, what);
}

// ---- ReadBroadcastSettings 0x2acc80 ----

enum ReadPathId : unsigned {
    rNoPersist, rCached, rNoSegment, rNoSerial, rNoWrapper, rOpened, rNoNames, rSkipped, rNewChannel, rPrepareFails,
    rKept, rTwoKept, rFolder, rCommercial, rNoCommercial, rReused, rFile, rNoFile, kReadPathCount
};
const char *const kReadPathNames[kReadPathCount] = {
    "no persist system", "the persist system cached", "no segment with the key", "no serial face",
    "no record file object", "the file opened", "no [Broadcasts] names", "a channel already there", "a new channel",
    "Prepare fails", "a channel kept", "two channels kept", "a folder", "a commercial folder", "no commercial folder",
    "a folder read from an earlier section (the kept string)", "a File", "no File"};

using ReadFn = void(__fastcall *)(void *, void *, const cGZPersistResourceKey *);

// Each channel in the map: its key, table (tagged), count, the bytes and words the reader sets, its name's text.
void DumpChannels(Blob &b, uint8_t *obj)
{
    const auto &channels = reinterpret_cast<const Mgr *>(obj)->mChannels;
    b.push_back(uint32_t(channels.size()));
    for (const auto &[key, ref] : channels) {
        const auto *const c = reinterpret_cast<const uint8_t *>(ref.Get());
        b.push_back(key);
        b.push_back(VTFACES_MAP(VB_CHANNEL_TABLES, Word(c, 0), Word(c, 0)));
        b.push_back(Word(c, 4)), b.push_back(c[8]);
        // +0x32/+0x33 are padding neither constructor writes (the heap's bytes): not compared.
        for (uint32_t at = 0x2c; at < 0x48; at += 4) b.push_back(at == 0x30 ? Word(c, at) & 0xffff : Word(c, at));
        b.push_back(Word(c, 0x64)), b.push_back(c[0x94]);
        const std::string &name = ref.Get()->mName.mString.mString;
        b.push_back(uint32_t(name.size())), b.push_back(TextHash(name.c_str(), uint32_t(name.size())));
    }
}

struct ReadCase {
    LoadWorld world;
    ReadWorld read;
    cGZPersistResourceKey key;
    bool cached;
};

void RunReadSide(Blob &b, void *ctor, void *dtor, void *read, const ReadCase &rc, uint32_t seed, Paths<kReadPathCount> *paths)
{
    std::mt19937 draw(seed * 3 + 2), fill(seed * 11 + 3);
    StartSettingsSide(draw);
    StartReadSide(rc.read);
    gLoad = rc.world;
    gLoadIni = nullptr;
    void **const cell = GameAddress<void *>(0x10faf6c);
    *cell = rc.cached ? &gSetPersist : nullptr;
    uint8_t *const obj = static_cast<uint8_t *>(::operator new(Mgr::kSize));
    for (uint32_t at = 0; at < Mgr::kSize; at += 4) *reinterpret_cast<uint32_t *>(obj + at) = fill();
    CallFn(ctor, obj, 0, nullptr);
    gSetMgr = obj;
    obj[0x50] = uint8_t(fill() % 2), obj[0x51] = uint8_t(fill() % 2), obj[0x52] = uint8_t(fill() % 2);
    const cGZPersistResourceKey key = rc.key;
    reinterpret_cast<ReadFn>(read)(obj, nullptr, &key);
    DumpMgr(b, obj);
    DumpChannels(b, obj);
    const uint32_t kept = uint32_t(reinterpret_cast<const Mgr *>(obj)->mChannels.size());
    DumpSettingsFakes(b);
    DumpReadFakes(b);
    b.push_back(gLoadIni == nullptr);
    b.push_back(P(*cell) == P(&gSetPersist) ? 1u : *cell ? 2u : 0u);
    b.push_back(key.type), b.push_back(key.group), b.push_back(key.instance), b.push_back(key.resource);
    CallFn(dtor, obj, 0, nullptr);
    ::operator delete(obj);
    DumpSettingsFakes(b);
    DumpReadFakes(b);
    gSetMgr = nullptr;
    *cell = nullptr;
    if (!paths) return;
    const bool reached = rc.cached || (!gSetFrameworkNull && gSetHasPersist);
    if (!reached) paths->Hit(rNoPersist);
    if (rc.cached) paths->Hit(rCached);
    if (ReadCalls(kReadFind) && !ReadCalls(kReadOpenRecord)) paths->Hit(rNoSegment);
    if (ReadCalls(kReadOpenRecord) && !rc.read.queryAnswers) paths->Hit(rNoSerial);
    if (ReadCalls(kReadClass) && !ReadCalls(kReadAsFile)) paths->Hit(rNoWrapper);
    if (!ReadCalls(kReadIniOnFile)) return;
    paths->Hit(rOpened);
    if (rc.world.nameCount == 0) paths->Hit(rNoNames);
    const unsigned made = ReadCalls(kReadPrepare);
    if (made < rc.world.nameCount) paths->Hit(rSkipped);
    if (made) paths->Hit(rNewChannel);
    if (made > kept) paths->Hit(rPrepareFails);
    if (kept) paths->Hit(rKept);
    if (kept >= 2) paths->Hit(rTwoKept);
    // The sections the channels were made from, in order (a name seen before is skipped).
    std::vector<std::string> seen;
    bool folderRead = false;
    for (uint32_t i = 0; i < rc.world.nameCount; ++i) {
        std::string name = rc.world.names[i];
        while (!name.empty() && (name.front() == ' ' || name.front() == '\t')) name.erase(0, 1);
        while (!name.empty() && (name.back() == ' ' || name.back() == '\t')) name.pop_back();
        for (char &c : name) c = char(std::tolower(uint8_t(c)));
        if (std::find(seen.begin(), seen.end(), name) != seen.end()) continue;
        seen.push_back(name);
        const LoadSection *sec = nullptr;
        for (uint32_t k = 0; k < rc.world.sectionCount && !sec; ++k)
            if (name == rc.world.sections[k].name) sec = &rc.world.sections[k];
        const char *const folder = sec ? sec->folder : nullptr, *const commercial = sec ? sec->commercial : nullptr;
        if ((!folder || !commercial) && folderRead) paths->Hit(rReused);
        if (folder && *folder) paths->Hit(rFolder);
        paths->Hit(commercial && *commercial ? rCommercial : rNoCommercial);
        paths->Hit(sec && sec->file && *sec->file ? rFile : rNoFile);
        folderRead = folderRead || (folder && *folder) || (commercial && *commercial);
    }
}

DIFF_TEST(VideoBroadcastManager_ReadSettings, 0x2acc80)
{
    using A = nTSSG::cVideoBroadcastManagerAdapters;
    void *const ctor[2] = {ctx.Original<void *>(0x2a9ca0), reinterpret_cast<void *>(&A::Construct)};
    void *const dtor[2] = {ctx.Original<void *>(0x2a9db0), reinterpret_cast<void *>(&A::Destruct)};
    void *const read[2] = {ctx.Original<void *>(0x2acc80), reinterpret_cast<void *>(&A::ReadBroadcastSettings)};
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    FakeAllocatorService allocator(ctx);
    shape::StandIn service(0x14323fu, &RZFramework, &SetStandService);
    shape::StandIn director(0x1ae18du, &GZCOM, &SetStandDirector);
    shape::StandIn iniOnFile(0x9c5d85u, const_cast<uint8_t *>(&cRZIniFile_FileConstructor), &ReadIniOnFile);
    shape::StandIn iniEnd(0x9c5e5du, const_cast<uint8_t *>(&cRZIniFile_Destructor), &LoadIniEnd);
    shape::StandIn forEach(0x9c5ef2u, shape::OurVirtualBody<cRZIniFile>(&cRZIniFile::ForEachKey), &LoadForEach);
    shape::StandIn get(0x9c679fu, shape::OurVirtualBody<cRZIniFile>(&cRZIniFile::GetString), &LoadGet);
    shape::StandIn movies(0x1d0c00u, &appinit::GetAppOptionText, &ReadUserMovies);
    shape::StandIn ensure(0x1c5031u, &folders::EnsureDirectory, &ReadEnsure);
    shape::StandIn prepare(0x3bd610u, &nTSSG::cVideoBroadcastChannel::Prepare, &ReadPrepare);
    shape::StandIn add(0x2aa120u, &Mgr::AddBroadcastFolder, &LoadAdd);
    shape::StandIn resolve(0x1c33dfu, &inifile::ResolvePathString, &ReadResolve);
    void **const cell = GameAddress<void *>(0x10faf6c);
    void *const savedCell = *cell;
    Paths<kReadPathCount> paths{kReadPathNames};
    const char *const what = "video broadcast manager ReadBroadcastSettings";
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed * 17 + 9);
        ReadCase rc{};
        rc.world = MakeReadWorld(rng, rc.read);
        rc.key = {rng(), rng(), rng(), rng()};
        rc.cached = rng() % 3 == 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            out[side].reserve(1u << 14);
            RunReadSide(out[side], ctor[side], dtor[side], read[side], rc, seed, side == 0 ? &paths : nullptr);
        }
        if (!Same(ctx, out[0], out[1], what, seed)) break;
    }
    *cell = savedCell;
    paths.Check(ctx, what);
}

// ---- Initialize 0x2ac040 ----

enum InitPathId : unsigned {
    iAlready, iNoFramework, iHeld, iHeldSame, iHeldChanged, iNoPersist, iCached, iUserFound, iUserMissing,
    iTwoUserDirs, iNoGameDir, iListFails, iIniLoaded, iNotIni, iIniMissing, iTwoGameDirs, iKeys, iTwoKeys, iSecond,
    kInitPathCount
};
const char *const kInitPathNames[kInitPathCount] = {
    "already initialised", "no framework", "the held object given", "the held object already there",
    "a different held object there before", "no persist system", "the persist system cached", "a Broadcast.ini loaded",
    "a Broadcast.ini missing", "two user directories or more", "a game directory missing", "a listing finds nothing",
    "a game .ini loaded", "a file not .ini", "a game .ini missing", "two game directories or more", "settings keys",
    "two settings keys or more", "called twice"};

using InitFn = bool(__fastcall *)(void *, void *);

struct InitCase {
    InitWorld world;
    bool already, cached, heldGiven, twice;
    uint32_t before; // +0x1c before: 0 none, 1 the held object, 2 another
};

void RunInitSide(Blob &b, void *ctor, void *dtor, void *init, const InitCase &ic, uint32_t seed,
                 Paths<kInitPathCount> *paths)
{
    std::mt19937 draw(seed * 3 + 2), fill(seed * 11 + 3);
    StartSettingsSide(draw);
    StartInitSide(ic.world, ic.heldGiven);
    void **const cell = GameAddress<void *>(0x10faf6c);
    *cell = ic.cached ? &gSetPersist : nullptr;
    uint8_t *const obj = static_cast<uint8_t *>(::operator new(Mgr::kSize));
    for (uint32_t at = 0; at < Mgr::kSize; at += 4) *reinterpret_cast<uint32_t *>(obj + at) = fill();
    CallFn(ctor, obj, 0, nullptr);
    gSetMgr = obj;
    obj[0x14] = ic.already;
    if (ic.before) {
        FakeSet &held = ic.before == 1 ? gInitHeld : gInitOld;
        ++held.refs; // the manager's own count
        *reinterpret_cast<FakeSet **>(obj + 0x1c) = &held;
    }
    for (uint32_t k = 0; k < (ic.twice ? 2u : 1u); ++k) {
        const uint32_t r = reinterpret_cast<InitFn>(init)(obj + 8, nullptr);
        b.push_back(0x5b00u | k), b.push_back(r & 0xff);
        DumpMgr(b, obj);
        DumpSettingsFakes(b);
        DumpInitFakes(b);
        b.push_back(P(*cell) == P(&gSetPersist) ? 1u : *cell ? 2u : 0u);
    }
    CallFn(dtor, obj, 0, nullptr);
    ::operator delete(obj);
    DumpSettingsFakes(b);
    DumpInitFakes(b);
    gSetMgr = nullptr;
    *cell = nullptr;
    if (!paths) return;
    if (ic.already) paths->Hit(iAlready);
    if (ic.twice && !ic.already) paths->Hit(iSecond);
    if (!InitCalls(kInitWalk)) return;
    if (gSetFrameworkNull) paths->Hit(iNoFramework);
    if (ic.heldGiven && !gSetFrameworkNull) paths->Hit(iHeld);
    if (ic.before == 1 && ic.heldGiven && !gSetFrameworkNull) paths->Hit(iHeldSame);
    if (ic.before == 2) paths->Hit(iHeldChanged);
    if (ic.cached) paths->Hit(iCached);
    if (!InitCalls(kInitDirs)) {
        paths->Hit(iNoPersist);
        return;
    }
    const unsigned loads = InitCalls(kInitLoad), checks = InitCalls(kInitPathExists);
    if (gInitUserLoads) paths->Hit(iUserFound);
    if (gInitUserChecks > gInitUserLoads) paths->Hit(iUserMissing);
    if (ic.world.userCount >= 2) paths->Hit(iTwoUserDirs);
    if (ic.world.gameCount >= 2) paths->Hit(iTwoGameDirs);
    if (InitCalls(kInitDirExists) > InitCalls(kInitList)) paths->Hit(iNoGameDir);
    if (gInitListFails) paths->Hit(iListFails);
    if (loads > gInitUserLoads) paths->Hit(iIniLoaded);
    if (gInitListed > checks - gInitUserChecks) paths->Hit(iNotIni);
    if (checks - gInitUserChecks > loads - gInitUserLoads) paths->Hit(iIniMissing);
    if (InitCalls(kInitRead)) paths->Hit(iKeys);
    if (InitCalls(kInitRead) >= 2) paths->Hit(iTwoKeys);
}

DIFF_TEST(VideoBroadcastManager_Initialize, 0x2ac040)
{
    using A = nTSSG::cVideoBroadcastManagerAdapters;
    void *const ctor[2] = {ctx.Original<void *>(0x2a9ca0), reinterpret_cast<void *>(&A::Construct)};
    void *const dtor[2] = {ctx.Original<void *>(0x2a9db0), reinterpret_cast<void *>(&A::Destruct)};
    void *const init[2] = {ctx.Original<void *>(0x2ac040), reinterpret_cast<void *>(&A::Initialize)};
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    FakeAllocatorService allocator(ctx);
    shape::StandIn service(0x14323fu, &RZFramework, &SetStandService);
    shape::StandIn walk(0x1c0458u, &MessageIdSet::AddNotifications, &InitWalk);
    shape::StandIn dirs(0x1d0c60u, &appinit::GetAppOptionList, &InitDirectories);
    shape::StandIn exists(0x1c1242u, &cRZFile::PathExists, &InitPathExists);
    shape::StandIn dirExists(0x1c4f94u, &as2::DirectoryExists, &InitDirExists);
    shape::StandIn scanNew(0x1c48dau, &DirectoryScanAdapters::Construct, &SetScanNew);
    shape::StandIn scanEnd(0x1c49ebu, &DirectoryScanAdapters::Destruct, &SetScanEnd);
    shape::StandIn list(0x1c5bbdu, &::DirectoryScan::ListFiles, &InitListFiles);
    shape::StandIn resolve(0x1c33dfu, &inifile::ResolvePathString, &ReadResolve);
    shape::StandIn load(0x2aa5f0u, &Mgr::LoadBroadcastChannels, &InitLoad);
    shape::StandIn read(0x2acc80u, &Mgr::ReadBroadcastSettings, &InitRead);
    void **const cell = GameAddress<void *>(0x10faf6c);
    void *const savedCell = *cell;
    Paths<kInitPathCount> paths{kInitPathNames};
    const char *const what = "video broadcast manager Initialize";
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed * 19 + 4);
        InitCase ic{};
        ic.world = MakeInitWorld(rng);
        ic.already = rng() % 8 == 0;
        ic.cached = rng() % 3 == 0;
        ic.heldGiven = rng() % 3 != 0;
        ic.twice = rng() % 6 == 0;
        ic.before = rng() % 3;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            out[side].reserve(1u << 13);
            RunInitSide(out[side], ctor[side], dtor[side], init[side], ic, seed, side == 0 ? &paths : nullptr);
        }
        if (!Same(ctx, out[0], out[1], what, seed)) break;
    }
    *cell = savedCell;
    paths.Check(ctx, what);
}

} // namespace
