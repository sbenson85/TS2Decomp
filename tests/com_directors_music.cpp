// The audio director's splash music and output mode (src/rz/COMDirectorsAudioMusic.size.cpp): StartSplashMusic 0x20f028,
// ApplyDefaultOutputMode 0x20f60e, PlaySplashMusic 0x20f805, and 0x20e122, the reference to the sound renderer the second
// takes (an instantiation of QueryServiceInto).
//
// Method: the director is a block of its size whose own slots answer through a fake (its slot 12, the framework's COM
// object); the framework, the services and everything they hand out are recording fakes (drawfx). Stood in for on both sides:
// cRZFile::PathExists 0x1c1242, GetAppOptionList 0x1d0c60 (it fills the list with the seed's directories) and, for
// StartSplashMusic, PlaySplashMusic, which has its own test. The reporter's slot 2 (vtable 0xda3e6c) logs its line.
//
// Compared: the answers, every call in its order with its arguments (keys, paths, group ids, property names, volumes), the
// director's references and splash key, and all counts at the end.
//
// Narrowing: 0x20f805 keeps its reference to the settings until it returns (0x20fa45), ours until the volume is read: the calls
// of the settings' AddRef and Release are not compared, their count at the end is.
#include "code_patch.h"
#include "difftest.h"
#include "fake_iface.h"
#include "fuzz_helpers.h"
#include "ts_services_fixture.h" // AllocatorScope
#include "vt_pairs.h"

#include "app/AppInit.h"
#include "gz/cGZAny.h"
#include "gz/cGZSndEaRenderer.h"
#include "gz/cIGZPropertySet.h"
#include "rz/COMDirectors.h"
#include "rz/MiscHelpersA.h"
#include "rz/ServiceGetters.h"
#include "rz/cRZFile.h"
#include "rz/cRZString.h"

#include <cstring>
#include <list>
#include <optional>
#include <random>
#include <string>
#include <vector>

namespace {

using comdir::AudioDirector;
using comdir::AudioServiceRefs;
using drawfx::Fake;
using drawfx::Note;
using drawfx::P;
using drawfx::Ptr;
using drawfx::Ret;

FAKE_IFACE(kDirector, 13, {12, "GZCOM", ""});
FAKE_IFACE(kFrameWork, 6, {5, "GetSystemService", "uua"});
FAKE_IFACE(kCom, 4, {3, "GetClassObject", "uua", Ret::Byte});
FAKE_IFACE(kPersist, 6, {5, "GetResource", "W4uauu", Ret::Byte});
FAKE_IFACE(kProperties, 11, {9, "GetPropertyValue", "aa", Ret::Byte}, {10, "HasProperty", "a", Ret::Byte});
FAKE_IFACE(kResources, 35, {27, "AddSegment", "a", Ret::Byte}, {34, "FindSegmentWithKey", "W4a", Ret::Byte});
FAKE_IFACE(kRenderer, 13, {3, "Init", "", Ret::Byte}, {4, "Shutdown", "", Ret::Byte}, {12, "SetOutputMode", "u", Ret::Byte});
FAKE_IFACE(kDirectoryFiles, 24, {4, "Init", "", Ret::Byte}, {6, "Open", "bb", Ret::Byte}, {9, "SetPath", "S", Ret::Byte},
           {10, "SetGroupID", "u"}, {12, "GetExtensionMap", ""}, {15, "SetHexInstanceDigits", "bb"},
           {16, "SetHashNameInstances", "b"}, {23, "SetKeyConverter", "a", Ret::Byte});
FAKE_IFACE(kExtensionMap, 4, {3, "AddExtension", "uS", Ret::Byte});
FAKE_IFACE(kSegment, 23, {22, "OpenRecord", "W4au", Ret::Byte});
FAKE_IFACE(kDecoders, 12, {11, "CreateDecoder", "aa", Ret::Byte});
FAKE_IFACE(kSound, 26, {3, "Init", "", Ret::Byte}, {6, "Play", "uuu", Ret::Byte}, {21, "SetVolume", "u", Ret::Byte},
           {25, "SetPan", "u", Ret::Byte});
FAKE_IFACE(kSourceHolder, 4, {3, "SetDataSource", "au", Ret::Byte});
FAKE_IFACE(kUnknown, 3);

constexpr uint32_t kFrameworkCell = 0x10c9378, kPersistCell = 0x10faf6c;
constexpr uint32_t kDirectorTag = 0x7d000000;

struct World {
    Fake director, framework, com, persist, settings, savedMode, resources, renderer, files, extensions, converter, segment,
        record, stream, decoders, source, sound, holder, before;
    alignas(8) uint8_t block[sizeof(AudioDirector)];
    std::vector<std::string> directories;
    cRZString *mode; // DefaultOutputMode's text
    std::mt19937 answers;
    unsigned failPercent;
    uint32_t musicVolume;
    bool hasVolume, hasMode, musicOn, saysMusicOn;

    AudioDirector *Director() { return reinterpret_cast<AudioDirector *>(block); }
};
World gW;

uint32_t GiveUnlessItFails(uint32_t out, Fake &fake)
{
    if (gW.answers() % 100 < gW.failPercent) return 0;
    ++fake.refs;
    GiveOut(out, fake);
    return 1;
}
std::string NameOf(uint32_t name) { return std::string(*reinterpret_cast<const GZServiceString *>(uintptr_t(name))); }
void NoteText(const char *label, const std::string &text)
{
    Note(label, 0u);
    drawfx::gLog.back().text = text;
}

void Build(drawfx::Cells &cells, uint32_t seed)
{
    std::mt19937 rng(seed * 4243 + 3);
    const auto chance = [&](unsigned percent) { return rng() % 100 < percent; };
    gW.answers.seed(seed + 9);
    gW.failPercent = chance(50) ? 0 : 12;

    for (uint8_t &byte : gW.block) byte = static_cast<uint8_t>(rng());
    AudioDirector *const director = gW.Director();
    for (cIGZUnknown *&ref : director->mRefs.refs) ref = nullptr;
    gW.director.Reset<kDirector>(1);
    gW.director.Returns(12, &gW.com);
    gW.director.Embed(gW.block);
    drawfx::AddRange(gW.block, sizeof gW.block, kDirectorTag);

    gW.framework.Reset<kFrameWork>(2);
    gW.framework.On(5, [](Fake &, const uint32_t *a) {
        if (a[0] == 0x0ac1887e && a[1] == 0x4bb0d269) return GiveUnlessItFails(a[2], gW.settings);
        if (a[0] == 0x056b906e && a[1] == 0x656b8efc) return GiveUnlessItFails(a[2], gW.resources);
        if (a[0] == 0xe99b3207 && a[1] == 0x899b182d) return GiveUnlessItFails(a[2], gW.renderer);
        return 0u;
    });
    gW.com.Reset<kCom>(3);
    gW.com.On(3, [](Fake &, const uint32_t *a) {
        if (a[0] == 0xa079ce1b && a[1] == 0x856c8cf7) return GiveUnlessItFails(a[2], gW.files);
        if (a[0] == 0x4df25a9d && a[1] == 0x489b753d) return GiveUnlessItFails(a[2], gW.converter);
        if (a[0] == 0xcce5d633 && a[1] == 0xcce5d62f) return GiveUnlessItFails(a[2], gW.decoders);
        if (a[0] == 0xa99b181a && a[1] == 0x206077d2) return GiveUnlessItFails(a[2], gW.sound);
        return 0u;
    });
    gW.persist.Reset<kPersist>(4);
    gW.persist.On(5, [](Fake &, const uint32_t *a) { return GiveUnlessItFails(a[2], gW.savedMode); });

    static const uint32_t kVolumes[] = {0, 1, 50, 99, 100, 101, 0x400000, 0xffffffff};
    static const char *const kModes[] = {"mono", "stereo", "4.0", "5.1", "MONO", "Stereo", "7.1", "", "stereo ", "a mode with a long name"};
    gW.musicVolume = chance(50) ? rng() % 101 : kVolumes[rng() % 8];
    gW.hasVolume = chance(80);
    gW.hasMode = chance(90);
    gW.musicOn = chance(85);
    gW.saysMusicOn = chance(80);
    gW.mode = new cRZString(kModes[rng() % 10]);
    gW.mode->AddRef();
    gW.settings.Reset<kProperties>(5);
    gW.settings.On(9, [](Fake &, const uint32_t *a) {
        const std::string name = NameOf(a[0]);
        NoteText("the property's name", name);
        if (name == "MusicVolume") {
            auto *const value = reinterpret_cast<gz::AnyUint32 *>(uintptr_t(a[1]));
            Note("the default", {value->GetType(), value->mValue});
            value->mValue = gW.musicVolume;
            return 1u;
        }
        auto *const value = reinterpret_cast<gz::AnyBoolean *>(uintptr_t(a[1]));
        Note("the default", {value->GetType(), value->mValue});
        if (!gW.saysMusicOn) return 0u;
        value->mValue = gW.musicOn;
        return 1u;
    });
    gW.settings.On(10, [](Fake &, const uint32_t *a) {
        NoteText("the property's name", NameOf(a[0]));
        return uint32_t(gW.hasVolume);
    });
    gW.savedMode.Reset<kProperties>(6);
    gW.savedMode.On(9, [](Fake &, const uint32_t *a) {
        NoteText("the property's name", NameOf(a[0]));
        auto *const value = reinterpret_cast<gz::AnyString *>(uintptr_t(a[1]));
        Note("the default", {value->GetType(), P(value->mString)});
        if (!gW.hasMode) return 0u;
        gW.mode->AddRef();
        value->mString = gW.mode;
        return 1u;
    });

    gW.resources.Reset<kResources>(7);
    gW.resources.On(34, [](Fake &, const uint32_t *a) { return GiveUnlessItFails(a[1], gW.segment); });
    gW.renderer.Reset<kRenderer>(8);
    gW.files.Reset<kDirectoryFiles>(9);
    gW.files.Returns(12, chance(90) ? &gW.extensions : nullptr);
    gW.files.AddFace(0x656b8f0c, gW.segment);
    gW.extensions.Reset<kExtensionMap>(10);
    gW.converter.Reset<kUnknown>(11);
    gW.segment.Reset<kSegment>(12);
    gW.segment.On(22, [](Fake &, const uint32_t *a) { return GiveUnlessItFails(a[1], gW.record); });
    gW.record.Reset<kUnknown>(13);
    if (chance(93)) gW.record.AddFace(0xc56b8f08, gW.stream);
    gW.stream.Reset<kUnknown>(14);
    gW.decoders.Reset<kDecoders>(15);
    gW.decoders.On(11, [](Fake &, const uint32_t *a) { return GiveUnlessItFails(a[1], gW.source); });
    gW.source.Reset<kUnknown>(16);
    gW.sound.Reset<kSound>(17);
    gW.sound.AddFace(0x09d002d2, gW.holder);
    gW.holder.Reset<kSourceHolder>(18);
    gW.before.Reset<kUnknown>(19);
    if (chance(50)) {
        gW.before.refs = 5;
        director->mRefs[AudioServiceRefs::kSplashSound] = reinterpret_cast<cIGZUnknown *>(&gW.before);
    }

    static const char *const kDirectories[] = {"C:/Game/TSData/", "C:/Game/EP1/TSData/", "D:/", "", "C:/Game/a much longer directory/TSData/"};
    gW.directories.clear();
    for (unsigned n = rng() % 5; n; --n) gW.directories.push_back(kDirectories[rng() % 5]);
    cells.Set(kFrameworkCell, chance(97) ? &gW.framework : nullptr);
    cells.Set(kPersistCell, &gW.persist);
}

bool __cdecl StandPathExists(const cIGZString &path)
{
    NoteText("PathExists", path.ToChar());
    return gW.answers() % 4 != 0;
}
bool __cdecl StandAppOptionList(uint32_t id, void *list, uint32_t a, uint32_t b, int32_t mask)
{
    Note("GetAppOptionList", {id, a, b, uint32_t(mask)});
    auto *const strings = static_cast<std::list<GZString, GZServiceAllocator<GZString>> *>(list);
    for (const std::string &directory : gW.directories) strings->emplace_back(directory.c_str());
    return true;
}
uint32_t __fastcall StandPlaySplashMusic(AudioDirector *self, void *, const cGZPersistResourceKey *key)
{
    Note("PlaySplashMusic", {Ptr(self), key->type, key->group, key->instance, key->resource});
    return fuzz::DirtyBool(gW.answers() % 2 != 0, 0);
}
void *__cdecl GameNew(size_t size) { return ::operator new(size); }
void __cdecl GameDelete(void *block, size_t) { ::operator delete(block); }

// The reporter's slot 2, on both sides' tables.
void __cdecl NoteReport(cRZStd *self, const char *channel, uint32_t level, const char *format, const char *text)
{
    Note("report", {self->mLine, self->mFlags, level});
    drawfx::gLog.back().text = std::string(self->mFile) + '|' + channel + '|' + format + '|' + text;
}
struct ReportPatch {
    void **slot = GameAddress<void *>(cRZStd::kVTable + 8);
    void *saved = *slot;
    std::optional<vtpair::MirrorSlots> ours;
    ReportPatch()
    {
        DWORD old;
        VirtualProtect(slot, 4, PAGE_READWRITE, &old);
        *slot = reinterpret_cast<void *>(&NoteReport);
        ours.emplace(cRZStd::kVTable, GameAddress<void *>(cRZStd::kVTable), std::initializer_list<unsigned>{2});
    }
    ReportPatch(const ReportPatch &) = delete;
    ReportPatch &operator=(const ReportPatch &) = delete;
    ~ReportPatch() { *slot = saved; }
};

struct Stands {
    svcfx::AllocatorScope allocator;
    ReportPatch report;
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    shape::StandIn exists{0x1c1242, &cRZFile::PathExists, &StandPathExists};
    shape::StandIn options{0x1d0c60, &appinit::GetAppOptionList, &StandAppOptionList};
};

// `call(ours)` on both sides from each seed's world; how many of the original's calls were of `slot` of `iface`.
template <class Call>
unsigned Compare(difftest::Context &ctx, const char *name, uint32_t cases, const drawfx::Iface &iface, unsigned slot, Call &&call)
{
    const Stands stands;
    unsigned seen = 0;
    for (const uint32_t seed : fuzz::Seeds(cases)) {
        const auto side = [&](bool ours) {
            drawfx::Cells cells;
            return drawfx::Side([&] { Build(cells, seed); },
                                [&] {
                                    call(ours);
                                    const AudioDirector *const director = gW.Director();
                                    for (const cIGZUnknown *ref : director->mRefs.refs) Note("reference", Ptr(ref));
                                    const cGZPersistResourceKey &key = director->mSplashMusicKey;
                                    Note("splash key", {key.type, key.group, key.instance, key.resource});
                                    for (const Fake *f : drawfx::gFakes) Note("count", {f->id, uint32_t(f->refs)});
                                    Note("the mode's count", gW.mode->mRefCount);
                                    delete gW.mode;
                                });
        };
        auto original = side(false), replaced = side(true);
        ++ctx.cases;
        for (const drawfx::Call &c : original.first) seen += c.iface == &iface && c.slot == slot;
        for (drawfx::Log *log : {&original.first, &replaced.first})
            std::erase_if(*log, [](const drawfx::Call &c) { return c.iface && c.object == 5 && (c.slot == 1 || c.slot == 2); });
        if (!original.second.empty()) ctx.Fail("%s seed %u: original side: %s", name, seed, original.second[0].c_str());
        if (!drawfx::Same(ctx, original.first, replaced.first, name, seed, replaced.second)) break;
    }
    return seen;
}

} // namespace

DIFF_TEST(COMDirectorsMusic_StartSplashMusic, 0x20f028)
{
    const shape::StandIn play{0x20f805, &AudioDirector::PlaySplashMusic, &StandPlaySplashMusic};
    const unsigned added = Compare(ctx, "StartSplashMusic", 3000, kResources, 27, [&](bool ours) {
        Note("answer", ours ? gW.Director()->StartSplashMusic() : ctx.Original<bool(__thiscall *)(void *)>(0x20f028)(gW.block));
    });
    fuzz::RequireOccurred(ctx, "a splash folder added", added);
}

DIFF_TEST(COMDirectorsMusic_PlaySplashMusic, 0x20f805)
{
    const unsigned played = Compare(ctx, "PlaySplashMusic", 3000, kSound, 6, [&](bool ours) {
        const cGZPersistResourceKey key = {0x2026960b, 0xff000000u | gW.answers(), gW.answers(), gW.answers()};
        Note("answer", ours ? gW.Director()->PlaySplashMusic(key)
                            : ctx.Original<bool(__thiscall *)(void *, const void *)>(0x20f805)(gW.block, &key));
    });
    fuzz::RequireOccurred(ctx, "the music played", played);
}

DIFF_TEST(COMDirectorsMusic_ApplyDefaultOutputMode, 0x20f60e)
{
    const unsigned set = Compare(ctx, "ApplyDefaultOutputMode", 1500, kRenderer, 12, [&](bool ours) {
        if (ours) AudioDirector::ApplyDefaultOutputMode();
        else ctx.Original<void(__cdecl *)()>(0x20f60e)();
    });
    fuzz::RequireOccurred(ctx, "an output mode set", set);
}

DIFF_TEST(COMDirectorsMusic_RendererReference, 0x20e122)
{
    Compare(ctx, "the renderer's reference", 100, kFrameWork, 5, [&](bool ours) {
        void *renderer = reinterpret_cast<void *>(0x5a5a5a5a);
        void **const answer = ours ? QueryServiceInto<cGZSndEaRenderer::kServiceId, cIGZSndEaRenderer::kIid>(&renderer)
                                   : ctx.Original<void **(__thiscall *)(void **)>(0x20e122)(&renderer);
        Note("answer", {answer == &renderer, Ptr(renderer)});
    });
}
