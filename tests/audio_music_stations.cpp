// Differential tests for the player's own radio stations (lane 261224b): cTSAudioCustomPlaylistManager
// (src/audio/cTSAudioCustomPlaylistManager.h) and the reader of its file, cTSCustomStationLoader.
//
// AudioCustomStations_Run: a manager built by the original's constructor (0x23a84c, which reads the file: 0x23ae14) against
// ours, driven through its own table by the same operations: FindPlaylist (0x23aa82), GetCount, GetPlaylists, AddSounds
// (0x23a9c1), FindOrCreatePlaylist (0x23a8f0), RemovePlaylist (0x23aa34), Save (0x23b06d, 0x23b072), QueryInterface
// (0x23adc1), and at the end the last Release (0x23b028, with the destructor 0x23a88a). The parser is a fake that hands the
// loader a made-up sequence of elements when it is asked to parse, so the loader's slots (0x23ab7a, 0x23aac3, the constant
// ones, QueryInterface 0x23adf0) and its last Release (0x23b049, with the destructor 0x23a898) run as in the
// game. The writer is a fake that logs what it is given. Files are real ones in the test's sandbox; the options' folder
// (0x1d0c00) is stood in for, and so is setting a file's attributes.
//
// 0x23a84c narrowed: the original's constructor writes neither the count nor the load buffer (0x23a865..0x23a86b are all it
// writes): the memory is zero here on both sides. DEVIATION(init) in the source.
// 0x23ae14 narrowed: nor does it write the loader's count (0x23af26..0x23af38 write +0 and +8..+0x18, then it calls AddRef): zero as well.
// 0x23aac3 narrowed: a station's end only comes when a station has had a name: 0x23ab5a hands the name on, null as it is, and
// the manager calls it (0x23aa9e).
// 0x23aac3: the original also takes the music manager (0x23ab36) and lets it go unused; stood in for on its side only.
#include "audio_music_fixture.h"
#include "code_patch.h"
#include "difftest.h"
#include "impfx.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"
#include "wide_file_functions.h"

#include "app/AppInit.h"
#include "audio/cTSAudioCustomPlaylistManager.h"
#include "audio/cTSCustomStationLoader.h"
#include "gz/cGZXmlWriter.h"
#include "gz/cIGZExpatXmlParser.h"
#include "rz/PathFileOps.h"
#include "rz/StaticGetters.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <random>
#include <utility>
#include <string>
#include <vector>

namespace musicstations_test {

using musicfx::Blob;
using musicfx::EvText;
using musicfx::Text;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using svcfx::P;
using Manager = cTSAudioCustomPlaylistManager;
using Loader = cTSCustomStationLoader;

const void *OurManagerTable()
{
    shape::CodePatch noFile(shape::CodeOf(&Manager::LoadStations), shape::CodeOf(+[](void *) {}));
    return musicfx::OurTable<Manager, 0>();
}
const vtpair::Entry kPairs[] = {
    {"cTSCustomStationLoader", Loader::kVTable, [] { return musicfx::OurTable<Loader, 0>(static_cast<cITSAudioCustomPlaylistManager *>(nullptr)); }},
};
REGISTER_VT_PAIRS(kPairs);

enum : unsigned { kCom = 0, kParser, kWriter, kXml };

template <class R, class... A> R Slot(void *face, unsigned slot, A... a)
{
    auto fn = reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slot]);
    return fn(face, a...);
}

// ---- what the case is ----
struct World {
    bool parser, writer;
    int file;            // 0 none, 1 empty, 2 with text, 3 in a folder that is not there
    uint32_t script;     // the elements the parser finds
};
World gWorld;
std::string gFolder;
std::mt19937 gRng;
Loader *gLoader; // what the parser was given

const char *const kNames[] = {"Mine", "mine", "Road trip music, the long one", "", "Two"};
const char *const kElements[] = {"CustomStations", "Station", "Station", "Songs", "Song", "Song", "Song", "station", "Son", "Name"};
const char *const kAttributes[] = {"Name", "ID1", "ID2", "ID", "name"};
const char *const kValues[] = {"0x00000001", "0xffffffff", "0x1234abcd", "0", "12", "zz", "", "0x80000000", "Mine", "Other"};

void DumpPlaylist(Blob &b, cITSAudioSoundPlaylist *face)
{
    if (!face) return b.push_back(0xdead0001);
    auto *const list = static_cast<cTSAudioSoundPlaylist *>(face);
    b.push_back(vtpair::IsTable(vtpair::WordAt(list, 8), cTSAudioSoundPlaylist::kPlaylistVTable) ? 0x9147u : 0xbadu);
    b.push_back(list->mRefCount);
    b.push_back(list->mFlags);
    b.push_back(list->mInitialized);
    b.push_back(uint32_t(list->mSoundIds.size()));
    b.push_back(list->mCurrent == list->mSoundIds.begin());
    for (uint64_t id : list->mSoundIds) b.push_back(uint32_t(id)), b.push_back(uint32_t(id >> 32));
}
void DumpManager(Blob &b, Manager *manager, bool ours)
{
    b.push_back(vtpair::WordAt(manager) == (ours ? P(OurManagerTable()) : P(GameAddress<void>(Manager::kVTable))) ? 0x3a9u : 0xbadu);
    b.push_back(manager->mRefCount);
    b.push_back(P(manager->mLoadBuffer));
    b.push_back(uint32_t(manager->mPlaylists.size()));
    for (const CustomPlaylist *entry : manager->mPlaylists) {
        DumpPlaylist(b, entry->playlist.Get());
        Text(b, static_cast<const cRZString *>(entry->name.Get()));
    }
}
void DumpLoader(Blob &b, Loader *loader)
{
    b.push_back(vtpair::IsTable(vtpair::WordAt(loader), Loader::kVTable) ? 0x10ad : 0xbad);
    b.push_back(uint32_t(loader->mRefCount));
    Text(b, static_cast<const cRZString *>(loader->mStationName.Get()));
    b.push_back(uint32_t(loader->mSongs.size()));
    for (uint64_t id : loader->mSongs) b.push_back(uint32_t(id)), b.push_back(uint32_t(id >> 32));
    b.push_back(svcfx::Norm(P(loader->mManager.Get())));
}

// ---- fakes ----
uint32_t MakeObject(Obj *, uint32_t *a)
{
    Obj *made = nullptr;
    if (a[0] == 0x6b6b01d1 && a[1] == cIGZExpatXmlParser::kIid && gWorld.parser) made = &F(kParser);
    if (a[0] == 0x0c7e8d17 && a[1] == cIGZXmlFileWriter::kIid && gWorld.writer) made = &F(kWriter);
    if (!made) return 0;
    ++made->refs;
    *static_cast<void **>(reinterpret_cast<void *>(uintptr_t(a[2]))) = made;
    return 1;
}
uint32_t TakeHandler(Obj *, uint32_t *a)
{
    gLoader = reinterpret_cast<Loader *>(uintptr_t(a[0]));
    svcfx::AddRange(gLoader, sizeof(Loader), 0x7b000000);
    DumpLoader(svcfx::gEv, gLoader);
    return 1;
}
// The text, then the elements the script says, each through the loader's own slots.
uint32_t Parse(Obj *, uint32_t *a)
{
    EvText(std::string(reinterpret_cast<const char *>(uintptr_t(a[0])), a[1]));
    std::mt19937 rng(gWorld.script);
    bool named = false;
    for (unsigned n = rng() % 30; n-- > 0;) {
        const char *const element = kElements[rng() % std::size(kElements)];
        switch (rng() % 8) {
        default: {
            const char *attributes[9] = {};
            const unsigned count = rng() % 4;
            for (unsigned i = 0; i < count; ++i) {
                attributes[i * 2] = kAttributes[rng() % std::size(kAttributes)];
                attributes[i * 2 + 1] = kValues[rng() % std::size(kValues)];
                if (!std::strcmp(element, "Station") && !std::strcmp(attributes[i * 2], "Name")) named = true;
            }
            Ev(Slot<uint32_t>(gLoader, 3, element, static_cast<const char **>(attributes), count * 2, count * 2) & 0xff);
            break;
        }
        case 5:
        case 6:
            if (!named && !std::strcmp(element, "Station")) break; // see the file comment
            Ev(Slot<uint32_t>(gLoader, 4, element) & 0xff);
            break;
        case 7:
            Ev(Slot<uint32_t>(gLoader, 5, "text", 4u) & 0xff);
            Ev(Slot<uint32_t>(gLoader, 6) & 0xff);
            Ev(Slot<uint32_t>(gLoader, 7) & 0xff);
            Ev(Slot<uint32_t>(gLoader, 8, 1u, 2u) & 0xff);
            Ev(Slot<uint32_t>(gLoader, 9, 1u) & 0xff);
            Ev(Slot<uint32_t>(gLoader, 10, "a", "b") & 0xff);
            Ev(Slot<uint32_t>(gLoader, 11, "a", "b", "c", "d") & 0xff);
            break;
        }
        DumpLoader(svcfx::gEv, gLoader);
    }
    return 1;
}
uint32_t WriterQuery(Obj *, uint32_t *a)
{
    if (a[0] != cIGZXmlWriter::kIid) return 0;
    ++F(kXml).refs;
    *static_cast<void **>(reinterpret_cast<void *>(uintptr_t(a[1]))) = &F(kXml);
    return 1;
}
uint32_t LogTexts(Obj *, uint32_t *a)
{
    EvText(reinterpret_cast<const char *>(uintptr_t(a[0])));
    return 1;
}
uint32_t LogTwoTexts(Obj *, uint32_t *a)
{
    EvText(reinterpret_cast<const char *>(uintptr_t(a[0])));
    EvText(reinterpret_cast<const char *>(uintptr_t(a[1])));
    return 1;
}

void *__cdecl StandCom() { return &F(kCom); }
bool __cdecl StandOptionText(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t mask)
{
    Ev(0x1d0c00);
    Ev(id);
    Ev(a);
    Ev(b);
    Ev(uint32_t(mask));
    static_cast<cRZString *>(out)->mString = gFolder + (gWorld.file == 3 ? "nowhere\\" : "");
    return true;
}
bool __cdecl StandSetAttributes(const cIGZString *path, uint32_t mask, bool enable)
{
    Ev(0x5e7a);
    EvText(static_cast<const cRZString *>(path)->mString);
    Ev(mask);
    Ev(enable);
    Ev(::GetFileAttributesA(static_cast<const cRZString *>(path)->ToChar()) != INVALID_FILE_ATTRIBUTES); // still there
    return true;
}
void **__fastcall StandMusicManager(void **holder) { *holder = nullptr; return holder; }

std::string FilePath() { return gFolder + "customstation.xml"; }

void BuildFakes(uint32_t seed)
{
    std::mt19937 rng(seed * 7919u + 3u);
    svcfx::ResetAll();
    gLoader = nullptr;
    gWorld = {rng() % 8 != 0, rng() % 6 != 0, int(rng() % 8), rng()};
    if (gWorld.file > 3) gWorld.file = 2;
    F(kCom).Set(3, "ddp", 0, &MakeObject);
    F(kParser).Set(8, "x", 0, &TakeHandler); // (logged by what it holds)
    F(kParser).Set(3, "xdd", 0, &Parse);     // (its text)
    F(kWriter).Set(0, "dp", 0, &WriterQuery);
    F(kWriter).Set(3, "pd");
    F(kXml).Set(3, "", 1u);
    F(kXml).Set(4, "x", 0, &LogTexts);
    F(kXml).Set(5, "x", 0, &LogTexts);
    F(kXml).Set(8, "xx", 0, &LogTwoTexts);
    ::DeleteFileA(FilePath().c_str());
    if (gWorld.file == 1 || gWorld.file == 2)
        std::ofstream(FilePath(), std::ios::binary) << (gWorld.file == 1 ? "" : "<CustomStations>\n some text</CustomStations>\n");
    // A hidden file is not written over (CreateFile refuses it): it is deleted first.
    if (gWorld.file == 1) ::SetFileAttributesA(FilePath().c_str(), FILE_ATTRIBUTE_HIDDEN);
}
void DumpFile(Blob &b)
{
    std::ifstream in(FilePath(), std::ios::binary);
    b.push_back(in.is_open());
    if (in.is_open()) Text(b, std::string(std::istreambuf_iterator<char>(in), {}));
}

struct Op {
    unsigned kind;
    uint32_t arg;
};

void RunOp(Blob &b, Manager *manager, const Op &op)
{
    const uint32_t a = op.arg;
    const cRZAutoRefCount<cIGZString> name(new cRZString(kNames[a % 5]));
    switch (op.kind) {
    case 0: DumpPlaylist(b, Slot<cITSAudioSoundPlaylist *>(manager, 3, name.Get())); break;
    case 1: b.push_back(Slot<uint32_t>(manager, 4)); break;
    case 2: b.push_back(Slot<uint32_t>(manager, 5) - P(manager)); break;
    case 3:
    case 4: {
        cITSAudioCustomPlaylistManager::SoundIdVector ids;
        for (unsigned n = (a >> 4) % 4; n-- > 0;) ids.push_back(uint64_t(a >> n) << 32 | (a >> (n * 3) & 0xff));
        b.push_back(Slot<uint32_t>(manager, 6, name.Get(), &ids, uint32_t((a >> 8) % 3 ? 0x100 : 0x101)) & 0xff);
        break;
    }
    case 5: DumpPlaylist(b, Slot<cITSAudioSoundPlaylist *>(manager, 7, name.Get(), uint32_t((a >> 8) % 3 ? 0x100 : 0x101))); break;
    case 6: b.push_back(Slot<uint32_t>(manager, 8, name.Get()) & 0xff); break;
    case 7:
        b.push_back(Slot<uint32_t>(manager, 9) & 0xff);
        DumpFile(b);
        break;
    default: {
        const uint32_t iids[] = {1, Manager::kIid, 0x12345678};
        void *out = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
        b.push_back(Slot<uint32_t>(manager, 0, iids[a % 3], &out) & 0xff);
        b.push_back(svcfx::NormOut(P(out)));
        b.push_back(Slot<uint32_t>(manager, 1));
        if (manager->mRefCount > 1) b.push_back(Slot<uint32_t>(manager, 2));
        break;
    }
    }
    Text(b, static_cast<const cRZString *>(name.Get()));
}

} // namespace musicstations_test

using namespace musicstations_test;

DIFF_TEST(AudioCustomStations_Run, 0x23a84c)
{
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    musicfx::GameHeap heap;
    musicfx::Seeds seeds;
    musicfx::gZeroedSize = sizeof(Loader); // see the file comment
    testhelp::ScopedWideFileFunctions wide;
    shape::StandIn com(0x1ae18d, &GZCOM, &StandCom);
    shape::StandIn optionText(0x1d0c00, &appinit::GetAppOptionText, &StandOptionText);
    shape::StandIn setAttributes(0x1c3505, &PathSetAttributes, &StandSetAttributes);
    shape::CodePatch musicManager(0x2365be, shape::CodeOf(&StandMusicManager));
    impfx::Imports imports(ctx);
    gFolder.clear();
    for (wchar_t c : difftest::SandboxPath(L"stations_")) gFolder += char(c);

    for (uint32_t seed = 1; seed <= 1200; ++seed) {
        std::mt19937 rng(seed);
        std::vector<Op> ops;
        for (unsigned n = rng() % 25; n-- > 0;) ops.push_back({rng() % 9, rng()});
        std::vector<Blob> results[2];
        for (int side = 0; side < 2; ++side) {
            BuildFakes(seed);
            void *const memory = ::operator new(sizeof(Manager));
            std::memset(memory, 0, sizeof(Manager)); // see the file comment
            svcfx::AddRange(memory, sizeof(Manager), 0x7d000000);
            Manager *manager;
            if (side) manager = ::new (memory) Manager;
            else manager = ctx.Original<Manager *(__thiscall *)(void *)>(0x23a84c)(memory);
            const auto finish = [&](Blob b) {
                b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
                svcfx::gEv.clear();
                svcfx::CaptureFakes(b);
                results[side].push_back(std::move(b));
            };
            Blob built;
            DumpManager(built, manager, side == 1);
            DumpFile(built);
            finish(built);
            Slot<uint32_t>(manager, 1); // the owner's reference
            for (const Op &op : ops) {
                Blob b;
                RunOp(b, manager, op);
                DumpManager(b, manager, side == 1);
                finish(b);
            }
            if (gLoader) { // the loader's end: QueryInterface, a counted release, the last one
                Blob b;
                for (uint32_t iid : {1u, Loader::kIid, 0x12345678u}) {
                    void *out = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
                    b.push_back(Slot<uint32_t>(gLoader, 0, iid, &out) & 0xff);
                    b.push_back(svcfx::NormOut(P(out)));
                    b.push_back(uint32_t(gLoader->mRefCount));
                }
                // A station's end without a manager (0x23ab44).
                uint32_t &held = *reinterpret_cast<uint32_t *>(reinterpret_cast<uint8_t *>(gLoader) + offsetof(Loader, mManager));
                const uint32_t kept = std::exchange(held, 0u);
                b.push_back(Slot<uint32_t>(gLoader, 4, "Station") & 0xff);
                b.push_back(Slot<uint32_t>(gLoader, 4, "Songs") & 0xff);
                held = kept;
                b.push_back(Slot<uint32_t>(gLoader, 2));
                b.push_back(Slot<uint32_t>(gLoader, 2));
                b.push_back(Slot<uint32_t>(gLoader, 1));
                b.push_back(Slot<uint32_t>(gLoader, 2));
                b.push_back(Slot<uint32_t>(gLoader, 2));
                DumpManager(b, manager, side == 1);
                finish(b);
            }
            Blob last;
            while (manager->mRefCount > 1) last.push_back(Slot<uint32_t>(manager, 2));
            const CustomPlaylist *const entry = manager->mPlaylists.empty() ? nullptr : manager->mPlaylists.front();
            last.reserve(64);
            last.push_back(Slot<uint32_t>(manager, 2));
            last.push_back(::HeapValidate(::GetProcessHeap(), 0, memory)); // freed
            if (entry) DumpPlaylist(last, entry->playlist.Get()); // but not its entries (ORIGINAL-BUG in the source)
            finish(last);
        }
        for (size_t i = 0; i < results[0].size(); ++i)
            if (!svcfx::Same(ctx, results[0][i], results[1][i], "AudioCustomStations_Run", seed)) {
                ctx.Fail("  at step %u of %u (kind %u)", unsigned(i), unsigned(ops.size()), i && i <= ops.size() ? ops[i - 1].kind : 99u);
                return;
            }
    }
    ::DeleteFileA(FilePath().c_str());
}
