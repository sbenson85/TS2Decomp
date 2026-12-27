// Differential test for cTSAudioMusicDirectory and FindTrackTitle (lane 261224b, src/audio/cTSAudioMusicDirectory.h).
//
// AudioMusicDirectory_Run: a directory built by the original's constructor (0x236cee) against ours, each driven by the same
// random operations through its own side's members, then released (0x237da7's Release, the deleting destructor 0x237053, the
// destructor 0x236f28): Init (0x237d64), Load (0x2383aa), LoadSettings (0x238159), SaveSettings (0x2386c5), Shutdown
// (0x23877d), Unload (0x237a12), ClearTrackNames (0x23757b), RebuildHitList (0x238276), AddSegmentTracks (0x23709e),
// AddTracks (0x237111), AddTrack (0x237138), MountFolder (0x2376ae), UnmountGroup (0x237ade), SetTrackEnabled (0x237bf4),
// IsTrackEnabled (0x237cfa), GetTrackName (0x237cb9), FindTrackId (0x237d27), GetTrackNames (0x237d60), FindTrackTitle
// (0x233d0a), QueryInterface (0x2386b0).
//
// Every service is a recording fake: the COM framework, the persist system with one string set, the resource manager, the HIT
// manager, the sound manager and its creator, the audio resource manager, the package segment and the folder's, the hit list.
// The settings are a real file in the test's sandbox, written and read by each side's own code. Stood in on both sides: the
// options (0x1d0c00, 0xb39470, 0xb394b0), whether a folder is there (0x1c4f94), making one (0x1c5031).
#include "audio_music_fixture.h"
#include "code_patch.h"
#include "difftest.h"
#include "impfx.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"
#include "vtable_faces.h"
#include "wide_file_functions.h"

#include "app/AppInit.h"
#include "app/AppServices2.h"
#include "app/SpecialFolders.h"
#include "audio/cTSAudioMusicDirectory.h"
#include "audio/cTSAudioResourceManager.h"
#include "audio/cTSAudioSoundInstanceServices.h"
#include "gz/cGZAny.h"
#include "gz/cGZSndMgr.h"
#include "gz/cIGZFileNameToResKeyConverter.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistDBSegmentDirectoryFiles.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "rz/StaticGetters.h"
#include "ts/cTSStringSet.h"

#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <random>
#include <string>
#include <vector>

#define MUSICDIR_TABLES(X) X(MusicDirectoryVt, "??_7cTSAudioMusicDirectory@@6B@", 0xdac670)
VTFACES_TABLES(MUSICDIR_TABLES);

namespace musicdirectory_test {

using musicfx::Blob;
using musicfx::EvText;
using musicfx::Text;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using svcfx::P;
using Directory = cTSAudioMusicDirectory;

const vtpair::Entry kPairs[] = {
    {"cTSAudioMusicDirectory", Directory::kVTable, []() -> const void * { return &VTF_MusicDirectoryVt; }},
};
REGISTER_VT_PAIRS(kPairs);

enum : unsigned {
    kCom = 0, kFramework, kPersist, kResources, kHitMan, kSounds, kCreator, kAudio, kSegment, kFiles, kConverter, kMap, kHitList,
    kNamesSet,
};

// ---- what the case is ----
struct World {
    bool hitList, hitListInit, names, resources, hitMan, creator, files, filesInit, filesOpen, converter, found, isFolder,
        fileName, hitSegment, gameKeys;
    int highestOption;
    uint32_t options;
    uint32_t nameCount;
    bool gameFolder, userFolder; // whether they are there
    uint32_t keys;               // the seed of the keys lists give
};
World gWorld;
std::string gFolder;

const char *const kTypes[] = {"Radio", "salsa", "Nowhere"}; // the last has no folder
const char *const kOwnNames[] = {"", "Alpha", "beta", "Gamma Ray", "alpha", "Last one", ""};
const char *const kGameNames[] = {"none", "Der Alpha", "Zweite", "", "Der alpha", "Letztes", ""};
cRZString *gOwn[7], *gGame[7];

uint64_t IdFor(std::mt19937 &rng)
{
    const char *const name = kOwnNames[1 + rng() % 5];
    std::string lower(name);
    for (char &c : lower) c = char(std::tolower(uint8_t(c)));
    switch (rng() % 6) {
    case 0: return music::IdOf(name);
    case 1: return music::IdOf(lower.c_str());
    case 2: return music::GroupOf(name);
    case 3: return uint64_t(7) << 32 | music::GroupOf(name);
    case 4: return uint64_t(music::WordOf(name)) << 32 | 5;
    default: return uint64_t(rng() % 2) << 32 | rng() % 4;
    }
}
cGZPersistResourceKey KeyFor(std::mt19937 &rng)
{
    const uint64_t id = IdFor(rng);
    cGZPersistResourceKey key;
    key.type = 0x2026960b;
    key.group = rng() % 3;
    key.instance = uint32_t(id);
    key.resource = uint32_t(id >> 32);
    return key;
}
void LogKey(uint32_t key)
{
    for (int i = 0; i < 4; ++i) Ev(reinterpret_cast<const uint32_t *>(uintptr_t(key))[i]);
}
void FillKeys(uint32_t list)
{
    std::mt19937 rng(gWorld.keys);
    auto &keys = *reinterpret_cast<cIGZPersistResourceKeyList *>(uintptr_t(list));
    for (unsigned n = rng() % 5; n-- > 0;) keys.push_back(KeyFor(rng));
}

// ---- fakes ----
uint32_t HandOut(uint32_t out, bool yes, unsigned fake)
{
    if (!yes) return 0x100;
    ++F(fake).refs;
    *static_cast<void **>(reinterpret_cast<void *>(uintptr_t(out))) = &F(fake);
    return 0x101;
}
uint32_t MakeObject(Obj *, uint32_t *a)
{
    if (a[0] == 0x7b1acfcd && a[1] == cITSAudioSoundPlaylist::kIid) return HandOut(a[2], gWorld.hitList, kHitList);
    if (a[0] == 0xa079ce1b && a[1] == cIGZPersistDBSegmentDirectoryFiles::kIid) return HandOut(a[2], gWorld.files, kFiles);
    if (a[0] == 0x4df25a9d && a[1] == cIGZFileNameToResKeyConverter::kIid) return HandOut(a[2], gWorld.converter, kConverter);
    return 0;
}
uint32_t GetService(Obj *, uint32_t *a) { return HandOut(a[2], gWorld.resources && a[1] == 0x656b8efc, kResources); }
uint32_t GetNames(Obj *, uint32_t *a)
{
    LogKey(a[0]);
    const auto *const key = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    return HandOut(a[2], gWorld.names && key[2] % 2 == 0, kNamesSet);
}
uint32_t ListKeys(Obj *, uint32_t *a)
{
    if (gWorld.gameKeys == (a[1] % 2 != 0)) FillKeys(a[0]);
    return 1;
}
uint32_t CountNames(Obj *, uint32_t *) { return gWorld.nameCount; }
uint32_t GetName(Obj *, uint32_t *a) { return P(a[1] == 0 ? gOwn[a[0]] : gGame[a[0]]); }
uint32_t FindSegment(Obj *, uint32_t *a)
{
    LogKey(a[0]);
    return HandOut(a[1], gWorld.found, kSegment);
}
uint32_t SegmentQuery(Obj *, uint32_t *a)
{
    return HandOut(a[1], gWorld.isFolder && a[0] == cIGZPersistDBSegmentDirectoryFiles::kIid, kFiles);
}
uint32_t SegmentKeys(Obj *, uint32_t *a)
{
    FillKeys(a[0]);
    return 1;
}
uint32_t FilesQuery(Obj *, uint32_t *a) { return HandOut(a[1], a[0] == cIGZPersistDBSegment::kIID, kSegment); }
uint32_t TakeText(Obj *, uint32_t *a)
{
    EvText(reinterpret_cast<const cRZString *>(uintptr_t(a[0]))->mString);
    return 1;
}
uint32_t TakeExtension(Obj *, uint32_t *a)
{
    EvText(reinterpret_cast<const cRZString *>(uintptr_t(a[1]))->mString);
    return 1;
}
uint32_t FileNameOf(Obj *, uint32_t *a)
{
    LogKey(a[0]);
    if (!gWorld.fileName) return 0x100;
    const auto *const key = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    reinterpret_cast<cRZString *>(uintptr_t(a[1]))->mString = key[2] % 2 ? "C:\\Music\\Some.Song.mp3" : "C:\\Music\\aardvark.wav";
    return 1;
}
uint32_t GetCreator(Obj *, uint32_t *a) { return HandOut(a[2], gWorld.creator, kCreator); }
uint32_t QuerySegment(Obj *, uint32_t *a) { return HandOut(a[2], gWorld.hitSegment, kSegment); }

void *__cdecl StandCom() { return &F(kCom); }
void *__cdecl StandAudio()
{
    Ev(0x23668c);
    return &F(kAudio);
}
bool __cdecl StandOptionText(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t mask)
{
    for (uint32_t w : {0x1d0c00u, id, a, b, uint32_t(mask)}) Ev(w);
    static_cast<cRZString *>(out)->mString = gFolder;
    return true;
}
uint32_t __cdecl StandHighestOption() { return uint32_t(gWorld.highestOption); }
uint32_t __cdecl StandIsOptionSet(uint32_t index)
{
    Ev(0xb394b0);
    Ev(index);
    return gWorld.options >> index & 1 | 0x100;
}
bool __cdecl StandDirectoryExists(cRZString *path)
{
    Ev(0x1c4f94);
    EvText(path->mString);
    return path->mString == "C:\\Game\\Music" ? gWorld.gameFolder : gWorld.userFolder;
}
uint8_t __cdecl StandEnsureDirectory(cRZString *path)
{
    Ev(0x1c5031);
    EvText(path->mString);
    return 1;
}

std::string SettingsFile(const std::string &type) { return gFolder + type + "/settings"; }

void SetWorld(std::mt19937 &rng)
{
    const auto mostly = [&rng](unsigned n) { return rng() % n != 0; };
    gWorld.hitList = mostly(8);
    gWorld.hitListInit = mostly(8);
    gWorld.names = mostly(5);
    gWorld.resources = mostly(8);
    gWorld.hitMan = mostly(5);
    gWorld.creator = mostly(3);
    gWorld.files = mostly(8);
    gWorld.filesInit = mostly(8);
    gWorld.filesOpen = mostly(8);
    gWorld.converter = mostly(4);
    gWorld.found = mostly(4);
    gWorld.isFolder = mostly(3);
    gWorld.fileName = mostly(4);
    gWorld.hitSegment = mostly(3);
    gWorld.gameKeys = mostly(2);
    gWorld.highestOption = int(rng() % 5) - 1;
    gWorld.options = rng();
    gWorld.nameCount = mostly(5) ? 4 + rng() % 3 : rng() % 2;
    gWorld.gameFolder = mostly(2);
    gWorld.userFolder = mostly(2);
    gWorld.keys = rng();
    F(kHitList).ret[3] = gWorld.hitListInit ? 0x101 : 0x100;
    F(kFiles).ret[4] = gWorld.filesInit ? 0x101 : 0x100;
    F(kFiles).ret[6] = gWorld.filesOpen ? 0x103 : 0x100;
    *GameAddress<void *>(0x10f51bc) = &F(kHitMan);
}

void BuildFakes(uint32_t seed)
{
    svcfx::ResetAll();
    F(kCom).Set(3, "ddp", 0, &MakeObject);
    F(kFramework).Set(5, "ddp", 0, &GetService);
    F(kPersist).Set(5, "xdpdd", 0, &GetNames); // (the key's words)
    F(kPersist).Set(35, "pd", 0, &ListKeys);
    F(kNamesSet).Set(5, "d", 0, &CountNames);
    F(kNamesSet).Set(6, "dd", 0, &GetName);
    F(kResources).Set(27, "p");
    F(kResources).Set(30, "p");
    F(kResources).Set(34, "xp", 0, &FindSegment); // (the key's words)
    F(kSegment).Set(0, "dp", 0, &SegmentQuery);
    F(kSegment).Set(19, "pd", 0, &SegmentKeys);
    F(kFiles).Set(0, "dp", 0, &FilesQuery);
    F(kFiles).Set(4, "");
    F(kFiles).Set(6, "dd");
    F(kFiles).Set(9, "x", 0, &TakeText); // (the path's text)
    F(kFiles).Set(10, "d");
    F(kFiles).Set(12, "", &F(kMap));
    F(kFiles).Set(15, "dd");
    F(kFiles).Set(16, "d");
    F(kFiles).Set(17, "xp", 0, &FileNameOf); // (the key's words)
    F(kFiles).Set(23, "p");
    F(kMap).Set(3, "dx", 0, &TakeExtension); // (the extension's text)
    F(kHitMan).Set(44, "dp");
    F(kHitMan).Set(45, "ddp", 0, &QuerySegment);
    F(kHitMan).Set(46, "d");
    F(kSounds).Set(28, "ddp", 0, &GetCreator);
    F(kCreator).Set(5, "d");
    F(kAudio).Set(7, "p");
    F(kHitList).Set(3, "");
    F(kHitList).Set(4, "");
    F(kHitList).Set(7, "dd");
    F(kHitList).Set(9, "");
    std::mt19937 rng(seed * 7919u + 3u);
    SetWorld(rng);
    const bool garbage = rng() % 4 == 0;
    for (const char *type : kTypes) {
        ::DeleteFileA(SettingsFile(type).c_str());
        if (garbage) std::ofstream(SettingsFile(type), std::ios::binary) << "not settings at all, not settings";
    }
}

// ---- the directory as words ----
const uint32_t kWords[] = {0, 1, 2, 3, 5};
void Dump(Blob &b, Directory *directory)
{
    b.push_back(vtpair::IsTable(vtpair::WordAt(directory), Directory::kVTable) ? 0xd14e : 0xbad);
    b.push_back(directory->mRefCount);
    Text(b, &directory->mType);
    b.push_back(svcfx::Norm(P(directory->mHitList.Get())));
    Text(b, &directory->mGameFolder);
    Text(b, &directory->mUserFolder);
    b.push_back(uint32_t(directory->mTrackNames.size()));
    for (const auto &name : directory->mTrackNames) Text(b, static_cast<const cRZString *>(name.Get()));
    b.push_back(uint32_t(directory->mTracks.size()));
    for (const Directory::Track &track : directory->mTracks) {
        b.push_back(uint32_t(track.id));
        b.push_back(uint32_t(track.id >> 32));
        Text(b, &track.name);
        b.push_back(track.enabled);
    }
    b.push_back(directory->mSettings.Get() != nullptr);
    if (!directory->mSettings) return;
    std::vector<uint32_t> words(std::begin(kWords), std::end(kWords));
    for (int i = 1; i <= 5; ++i) {
        words.push_back(music::GroupOf(kOwnNames[i]));
        std::string lower(kOwnNames[i]);
        for (char &c : lower) c = char(std::tolower(uint8_t(c)));
        words.push_back(music::GroupOf(lower.c_str()));
    }
    for (uint32_t word : words) {
        gz::AnyBoolean value(false);
        const bool has = directory->mSettings->HasProperty(&word);
        b.push_back(has);
        if (has) b.push_back(directory->mSettings->GetPropertyValue(&word, &value)), b.push_back(value.mValue);
    }
}
void DumpFile(Blob &b, const std::string &type)
{
    std::ifstream in(SettingsFile(type), std::ios::binary);
    b.push_back(in.is_open());
    if (in.is_open()) Text(b, std::string(std::istreambuf_iterator<char>(in), {}));
}

// The original's file streams need its CRT's stream table and the STL's locks, which the harness does not make, and its
// classic locale, which the first stream does (tests/rz_file_streams.cpp has the reasons). Done with the game's own heap,
// before the test's is patched in, as they outlive the test; the classic locale's object is given back as it was.
struct OriginalStreams {
    static constexpr uint32_t kClassicLocale = 0x10df6cc;
    uint8_t saved[8];
    explicit OriginalStreams(difftest::Context &ctx)
    {
        std::memcpy(saved, ctx.image.At<uint8_t>(kClassicLocale), sizeof(saved));
        uint32_t dummy = 0;
        if (*ctx.image.At<int32_t>(0x104f49c) == -1) ctx.Original<void *(__thiscall *)(void *)>(0x821884)(&dummy);
        if (*ctx.image.At<void *>(0x10dfcb4) == nullptr) ctx.Original<int(__cdecl *)()>(0x838d0d)();
        const cRZString path(gFolder + "warm");
        uint32_t stream[16];
        ctx.Original<void *(__thiscall *)(void *, const void *, uint32_t, uint32_t, uint32_t, uint32_t)>(0x1b4dd2)(stream, &path, 1, 1, 0, 0);
        ctx.Original<void(__thiscall *)(void *)>(0x1b52d8)(stream);
        ctx.Original<void *(__thiscall *)(void *, const void *, uint32_t, uint32_t)>(0x1b4cdc)(stream, &path, 1, 1);
        ctx.Original<void(__thiscall *)(void *)>(0x1b528c)(stream);
        ::DeleteFileA(path.mString.c_str());
    }
    ~OriginalStreams() { std::memcpy(GameAddress<uint8_t>(kClassicLocale), saved, sizeof(saved)); }
};

struct Op {
    unsigned kind;
    uint32_t arg;
};

template <class R, class... A> R Slot(void *face, unsigned slot, A... a)
{
    auto fn = reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slot]);
    return fn(face, a...);
}

void RunOp(difftest::Context &ctx, Blob &b, Directory *directory, const Op &op, bool ours)
{
    std::mt19937 rng(op.arg);
    using U64 = uint64_t;
    switch (op.kind) {
    case 0:
    case 1: b.push_back(ours ? directory->Init() : ctx.Original<bool(__thiscall *)(void *)>(0x237d64)(directory)); break;
    case 2: b.push_back(ours ? directory->LoadSettings() : ctx.Original<bool(__thiscall *)(void *)>(0x238159)(directory)); break;
    case 3: b.push_back(ours ? directory->SaveSettings() : ctx.Original<bool(__thiscall *)(void *)>(0x2386c5)(directory)); break;
    case 4: b.push_back(ours ? directory->Shutdown() : ctx.Original<bool(__thiscall *)(void *)>(0x23877d)(directory)); break;
    case 5: b.push_back(ours ? directory->Unload() : ctx.Original<bool(__thiscall *)(void *)>(0x237a12)(directory)); break;
    case 6: ours ? directory->ClearTrackNames() : ctx.Original<void(__thiscall *)(void *)>(0x23757b)(directory); break;
    case 7: b.push_back(ours ? directory->RebuildHitList() : ctx.Original<bool(__thiscall *)(void *)>(0x238276)(directory)); break;
    case 8: {
        auto *const segment = rng() % 5 ? reinterpret_cast<cIGZPersistDBSegment *>(&F(kSegment)) : nullptr;
        b.push_back(ours ? directory->AddSegmentTracks(segment)
                         : ctx.Original<bool(__thiscall *)(void *, void *)>(0x23709e)(directory, segment));
        break;
    }
    case 9:
    case 10: {
        const cGZPersistResourceKey key = KeyFor(rng);
        b.push_back(ours ? directory->AddTrack(key) : ctx.Original<bool(__thiscall *)(void *, const void *)>(0x237138)(directory, &key));
        break;
    }
    case 11: {
        cIGZPersistResourceKeyList keys;
        for (unsigned n = rng() % 4; n-- > 0;) keys.push_back(KeyFor(rng));
        b.push_back(ours ? directory->AddTracks(keys) : ctx.Original<bool(__thiscall *)(void *, const void *)>(0x237111)(directory, &keys));
        break;
    }
    case 12: {
        const char *const folders[] = {"", "C:\\Songs", "C:\\Songs\\", "C:/Songs/", "x"};
        const char *const lists[] = {"mp3,wav", "mp3", "", ",x", "a,b,c", "a,"};
        const cRZString folder(folders[rng() % 5]), extensions(lists[rng() % 6]);
        void *out = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
        const uint32_t iid = rng() % 3 ? uint32_t(cIGZPersistDBSegment::kIID) : 0x1234u, group = rng(), type = rng();
        const uint32_t hash = rng() % 2;
        const bool done = ours ? directory->MountFolder(group, type, folder, extensions, hash != 0, iid, &out)
                               : ctx.Original<bool(__thiscall *)(void *, uint32_t, uint32_t, const cRZString *, const cRZString *, uint32_t,
                                                              uint32_t, void **)>(0x2376ae)(directory, group, type, &folder, &extensions,
                                                                                            hash, iid, &out);
        b.push_back(done);
        b.push_back(svcfx::NormOut(P(out)));
        break;
    }
    case 13: ours ? directory->UnmountGroup(op.arg) : ctx.Original<void(__thiscall *)(void *, uint32_t)>(0x237ade)(directory, op.arg); break;
    case 14:
    case 15:
    case 16: {
        // A track that is there, or an id near one.
        U64 id = IdFor(rng);
        if (!directory->mTracks.empty() && rng() % 4) {
            auto it = directory->mTracks.begin();
            std::advance(it, rng() % directory->mTracks.size());
            id = it->id ^ (rng() % 6 == 0 ? 1ull << 32 : 0) ^ (rng() % 6 == 0 ? 1ull : 0);
        }
        const uint32_t enabled = rng() % 2 ? 0x101 : 0x100;
        if (op.kind != 14) ours ? directory->SetTrackEnabled(id, (enabled & 1) != 0) : ctx.Original<void(__thiscall *)(void *, U64, uint32_t)>(0x237bf4)(directory, id, enabled);
        b.push_back(ours ? directory->IsTrackEnabled(id) : ctx.Original<bool(__thiscall *)(void *, U64)>(0x237cfa)(directory, id));
        cRZString name("unset");
        b.push_back(ours ? directory->GetTrackName(id, &name)
                         : ctx.Original<bool(__thiscall *)(void *, U64, void *)>(0x237cb9)(directory, id, static_cast<cIGZString *>(&name)));
        Text(b, &name);
        break;
    }
    case 17: {
        cRZString name(kOwnNames[rng() % 7]);
        if (!directory->mTracks.empty() && rng() % 3) name.mString = directory->mTracks.back().name.mString;
        if (rng() % 4 == 0)
            for (char &c : name.mString) c = char(std::toupper(uint8_t(c)));
        const cIGZString *const face = &name;
        const U64 id = ours ? directory->FindTrackId(face) : ctx.Original<U64(__thiscall *)(void *, const void *)>(0x237d27)(directory, face);
        b.push_back(uint32_t(id));
        b.push_back(uint32_t(id >> 32));
        b.push_back((ours ? P(directory->GetTrackNames()) : P(ctx.Original<void *(__thiscall *)(void *)>(0x237d60)(directory))) - P(directory));
        break;
    }
    case 18: {
        cRZString title("unset");
        const U64 id = IdFor(rng);
        cIGZString *const face = &title;
        b.push_back(ours ? FindTrackTitle(face, id) : ctx.Original<bool(__cdecl *)(void *, U64)>(0x233d0a)(face, id));
        Text(b, &title);
        break;
    }
    case 19: {
        void *out = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
        const bool ok = Slot<uint32_t>(directory, 0, rng() % 2 ? 1u : 0xabcdu, &out) & 0xff;
        b.push_back(ok);
        b.push_back(svcfx::NormOut(P(out)));
        b.push_back(Slot<uint32_t>(directory, 1));
        b.push_back(Slot<uint32_t>(directory, 2));
        if (ok) b.push_back(Slot<uint32_t>(directory, 2));
        break;
    }
    case 20: directory->mGameFolder.mString = rng() % 2 ? "C:\\Game\\Music" : ""; break;
    default: SetWorld(rng); break;
    }
}

} // namespace musicdirectory_test

using namespace musicdirectory_test;

DIFF_TEST(AudioMusicDirectory_Run, 0x236cee)
{
    gFolder.clear();
    for (wchar_t c : difftest::SandboxPath(L"music_")) gFolder += char(c);
    OriginalStreams streams(ctx);
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    musicfx::GameHeap heap;
    musicfx::ReportLog reports;
    testhelp::ScopedWideFileFunctions wide;
    musicfx::RealImport currentDirectory("GetCurrentDirectoryW"), driveType("GetDriveTypeW"), fullPath("GetFullPathNameW");
    shape::StandIn com(0x1ae18d, &GZCOM, &StandCom);
    shape::StandIn audio(0x23668c, &GetCachedAudioResourceManager, &StandAudio);
    shape::StandIn optionText(0x1d0c00, &appinit::GetAppOptionText, &StandOptionText);
    shape::StandIn highest(0xb39470, &appinit::HighestOptionBit, &StandHighestOption);
    shape::StandIn isSet(0xb394b0, &appinit::IsOptionSet, &StandIsOptionSet);
    shape::StandIn exists(0x1c4f94, &as2::DirectoryExists, &StandDirectoryExists);
    shape::StandIn ensure(0x1c5031, &folders::EnsureDirectory, &StandEnsureDirectory);
    globals.Set(0x10c9378, &F(kFramework));
    globals.Set(0x10faf6c, &F(kPersist));
    globals.Set(0x10f51b8, &F(kSounds));
    globals.Set(0x10f51bc, &F(kHitMan));
    for (int i = 0; i < 7; ++i) gOwn[i] = new cRZString(kOwnNames[i]), gGame[i] = new cRZString(kGameNames[i]);
    for (int i = 0; i < 2; ++i) ::CreateDirectoryA((gFolder + kTypes[i]).c_str(), nullptr);

    for (uint32_t seed = 1; seed <= 2500; ++seed) {
        std::mt19937 rng(seed);
        std::vector<Op> ops;
        if (rng() % 4) ops.push_back({0, rng()});
        for (unsigned n = 2 + rng() % 25; n-- > 0;) ops.push_back({rng() % 22, rng()});
        const std::string type = kTypes[rng() % 8 ? rng() % 2 : 2];
        std::vector<Blob> results[2];
        for (int side = 0; side < 2; ++side) {
            BuildFakes(seed);
            const cRZString typeText(type);
            void *const memory = ::operator new(sizeof(Directory));
            std::memset(memory, 0xc5, sizeof(Directory));
            svcfx::AddRange(memory, sizeof(Directory), 0x7d000000);
            Directory *const directory = side ? ::new (memory) Directory(typeText)
                                              : ctx.Original<Directory *(__thiscall *)(void *, const void *)>(0x236cee)(memory, &typeText);
            Slot<uint32_t>(directory, 1); // the owner's reference
            Blob built;
            Dump(built, directory);
            results[side].push_back(std::move(built));
            directory->mUserFolder.mString = gFolder + type + "/"; // what Load makes it: the settings stay in the sandbox
            for (size_t i = 0; i <= ops.size(); ++i) {
                Blob b;
                if (i < ops.size()) {
                    RunOp(ctx, b, directory, ops[i], side == 1);
                    Dump(b, directory);
                } else {
                    b.push_back(Slot<uint32_t>(directory, 2)); // the last release destroys it
                }
                DumpFile(b, type);
                b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
                svcfx::gEv.clear();
                svcfx::CaptureFakes(b);
                results[side].push_back(std::move(b));
            }
        }
        for (size_t i = 0; i < results[0].size(); ++i)
            if (!svcfx::Same(ctx, results[0][i], results[1][i], "AudioMusicDirectory_Run", seed)) {
                ctx.Fail("  at op %u of %u (kind %u)", unsigned(i) - 1, unsigned(ops.size()), i && i <= ops.size() ? ops[i - 1].kind : 99u);
                return;
            }
    }
    for (const char *name : kTypes) ::DeleteFileA(SettingsFile(name).c_str());
    for (int i = 0; i < 2; ++i) ::RemoveDirectoryA((gFolder + kTypes[i]).c_str());
    for (int i = 0; i < 7; ++i) delete gOwn[i], delete gGame[i];
}
