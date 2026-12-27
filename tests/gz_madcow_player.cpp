// Differential tests for the MadCow players (src/gz/cGZMadCowPlayer.h): cGZMadCowPlayer (0xe9d8d4, 0xe9d920) and
// cGZMadCowPlayerWin (0xe9d228, 0xe9d274, 0xe9d2bc), made by their factories 0xc5a150 and 0xc5a170 on either side and used
// only through their interfaces. Both sides get the same movies, sounds and services (tests/gz_madcow_world.h) and the same
// random calls; the text of every call they make and of their whole state after each step is compared.
//
// What each test is about (the functions its DIFF_TEST line doesn't name):
// - Silent, Sound, LongSound, Window: Init 0xc5c290, Shutdown 0xc5ce70, Open 0xc5cad0, SetSound 0xc5cd10, Play 0xc5cf60, Stop
//   0xc5d1c0, IsPlaying 0xc5c6d0, SetSoundEnabled 0xc5cc60, SetDisplaySize 0xc5ce50, and behind them the sound header
//   0xc5bc30, a picture's decoding 0xc5af90, and what frees the pictures 0xc5a940 and the files 0xc5d970.
// - Window: Init 0xc5c310, Shutdown 0xc5cf10, Activate 0xc5a267, Teardown 0xc5a37d, SetArea 0xc5a2f0.
// - Build: the constructor 0xc5a680, the destructor 0xc5a9e0, the deleting ones 0xc5ad10 and 0xc5a060.
// - Interfaces: QueryInterface 0xc5ca80, AddRef 0xc5ad40, 0xc5a110, Release 0xc5cc30, 0xc5a2b0, and through the other faces
//   0xc5ca69, 0xc5ad4f, 0xc5cc56, 0xc5a27d, 0xc5a285, 0xc5a11b, 0xc5a123, 0xc5a2bb, 0xc5a2c3, 0xc5a03e.
//
// Narrowings:
// - 0xc5cfb0, 0xc5c740 and others: the player's own lock is recursive and the original takes it again inside every chunk's
//   reader (0xc5c7b3, 0xc5c830); that it is held during a call out is compared, not how often.
// - 0xc5b350 (0xc5b381, 0xc5b3a3, 0xc5b3ba), 0xc5b430: GetColorSurfaceBits and GetBoundsPtr, asked for and not used by the
//   original (Draw: 0xc5b50a), are getters without effect in every buffer class; the fakes do not log them.
// - 0xc5cc70: the heap's order of equal first words is not compared (the original's, 0xc5a605,
//   moves up past them); nothing reads it.
// - 0xc5b570: the static 0x10ffff0, which it counts up at 0xc5b75b and nothing reads, is left out.
// - 0xc5c740: a picture the file ends in is not kept (DEVIATION(ub-fix)): the original enters it in its map first
//   (0xc5c8d2), and would decode the missing bits. MadCowPlayer_CutShort compares the rest of the state.
// - 0xc5cba0, 0xc5ad60: no sound chunk is read by a player that plays its sound and has none (0xc5af02 calls it unchecked);
//   the first picture of a file makes one.
// - 0xc5cba0, 0xc5b570: nothing is read from a player whose file is not open, is empty or ends one to three bytes into a
//   chunk's tag: the original reads on forever (0xc5cbef, 0xc5b62a), and so do we (ORIGINAL-BUG at ReadNextChunk).
#include "difftest.h"
#include "drawfx.h"
#include "fuzz_helpers.h"
#include "gz_madcow_world.h"
#include "vtable_faces.h"

#include "gz/BufferPixelFormat.h"
#include "gz/cGZDrawContext.h"

#include <algorithm>
#include <array>
#include <iterator>

namespace {

using namespace madworld;

#define MADCOW_TABLES(X)                                                                                                 \
    X(MadPlayer, "??_7cGZMadCowPlayer@@6BcIGZVideoDecoder@@@", 0xe9d8d4)                                                 \
    X(MadPlayerSound, "??_7cGZMadCowPlayer@@6BcIGZSndDataSource@gzsnd@@@", 0xe9d920)                                     \
    X(MadPlayerWin, "??_7cGZMadCowPlayerWin@@6BcIGZVideoDecoder@@@", 0xe9d228)                                           \
    X(MadPlayerWinSound, "??_7cGZMadCowPlayerWin@@6BcIGZSndDataSource@gzsnd@@@", 0xe9d274)                               \
    X(MadPlayerWinWindow, "??_7cGZMadCowPlayerWin@@6B@", 0xe9d2bc)
VTFACES_TABLES(MADCOW_TABLES);
constexpr vtpair::Entry kPairs[] = {
    {"cGZMadCowPlayer", 0xe9d8d4, [] { return static_cast<const void *>(&VTF_MadPlayer); }},
    {"cGZMadCowPlayer (sound)", 0xe9d920, [] { return static_cast<const void *>(&VTF_MadPlayerSound); }},
    {"cGZMadCowPlayerWin", 0xe9d228, [] { return static_cast<const void *>(&VTF_MadPlayerWin); }},
    {"cGZMadCowPlayerWin (sound)", 0xe9d274, [] { return static_cast<const void *>(&VTF_MadPlayerWinSound); }},
    {"cGZMadCowPlayerWin (window)", 0xe9d2bc, [] { return static_cast<const void *>(&VTF_MadPlayerWinWindow); }},
};
REGISTER_VT_PAIRS(kPairs);

constexpr uint32_t kCreatePlayer = 0xc5a150, kCreateWindow = 0xc5a170;
constexpr uint32_t kWinMgrCell = 0x10f51ac;
constexpr uint32_t kWindowIid = 0x22ba0121;
constexpr size_t kWindowAt = 0x168;
constexpr size_t kContextAt = 0x88, kNeedsRedrawAt = 0x8c, kFlagsAt = 0xe8; // in the window

// Sets a field of the player's, on either side.
template <class T> void Poke(const uint8_t *at, T value) { std::memcpy(const_cast<uint8_t *>(at), &value, sizeof value); }

constexpr drawfx::Slot kCountedSlots[] = {
    {2, drawfx::Ret::Int, true, "QueryInterface", "ua"}, {0, drawfx::Ret::Int, true, "AddRef", ""}, {0, drawfx::Ret::Int, true, "Release", ""}};
constexpr drawfx::Iface kCounted{"Counted", 3, kCountedSlots, false, drawfx::kTestTable};
drawfx::Fake gWinMgr, gKeyboard;

int32_t gScreenWidth, gScreenHeight; // the main window's size
int32_t __fastcall MainWidth(Service *) { return gScreenWidth; }
int32_t __fastcall MainHeight(Service *) { return gScreenHeight; }
ServiceTable<173> gMainWindowTable{{49, shape::CodeOf(&MainWidth)}, {50, shape::CodeOf(&MainHeight)}};
Service gMainWindow{gMainWindowTable.slots};

void __fastcall DrawTextureStretched(Service *, void *, cIGZUnknown *texture, const cGZRect *source, const cGZRect *target)
{
    const auto *const frame = static_cast<const FrameBuffer *>(static_cast<cIGZBuffer *>(texture));
    gWorld->Log("context: %s %d %d %d %d to %d %d %d %d", frame->name.c_str(), source->left, source->top, source->right, source->bottom,
                target->left, target->top, target->right, target->bottom);
}
ServiceTable<64> gContextTable{{39, shape::CodeOf(&DrawTextureStretched)}};
Service gContext{gContextTable.slots};

// One side's player, and everything around it.
struct Stage {
    Stage(const difftest::Context &context, bool isOurs, bool isWindow) : ctx(context), ours(isOurs), window(isWindow)
    {
        using Create = cIGZVideoDecoder *(__cdecl *)();
        const Create create = ours ? (window ? &cGZMadCowPlayerWin::Create : &cGZMadCowPlayer::Create)
                                   : ctx.Original<Create>(window ? kCreateWindow : kCreatePlayer);
        decoder = create();
        gWorld->player = reinterpret_cast<const uint8_t *>(decoder);
        decoder->AddRef();
    }

    void AddFile(std::string name, std::vector<uint8_t> bytes)
    {
        auto &file = files.emplace_back(std::make_unique<MovieFile>());
        file->name = std::move(name);
        file->bytes = std::move(bytes);
    }

    gzsnd::cIGZSndDataSource *Sound() const { return reinterpret_cast<gzsnd::cIGZSndDataSource *>(reinterpret_cast<uint8_t *>(decoder) + 4); }
    cIGZWin *Window() const { return reinterpret_cast<cIGZWin *>(reinterpret_cast<uint8_t *>(decoder) + kWindowAt); }

    void State(bool pictures = true) const
    {
        std::vector<const MovieFile *> all;
        for (const auto &file : files) all.push_back(file.get());
        Describe(decoder, ours, all, pictures);
        if (!window) return;
        std::string text = "  window";
        const uint8_t *const at = gWorld->player + kWindowAt;
        for (size_t offset = 0x0c; offset < 0xf8; offset += 4) {
            const bool known = offset < 0x44 || offset == 0x5c || offset == 0x84 || offset == 0x88 || (offset >= 0xb4 && offset < 0xd8) || offset >= 0xe8;
            if (known) text += " " + std::to_string(At<uint32_t>(at, offset));
        }
        text += " redraw " + std::to_string(At<uint8_t>(at, kNeedsRedrawAt));
        text += At<void *>(at, 0xf8) ? " picture" : " no picture";
        gWorld->Note(text);
    }

    // The last reference goes; every object given or made must be back where it was.
    void End()
    {
        const uint32_t references = decoder->Release();
        gWorld->player = nullptr; // before the next line, which would look at its lock
        gWorld->Log("> last Release: %u", references);
        for (const auto &file : files) gWorld->Note(file->name + " " + std::to_string(file->refs));
        for (const auto &sound : sounds) gWorld->Note(sound->name + " " + std::to_string(sound->refs));
        for (const auto &sound : gWorld->sounds) gWorld->Note(sound->name + " " + std::to_string(sound->refs));
        for (const auto &buffer : gWorld->buffers) gWorld->Note(buffer->Pixels());
    }

    const difftest::Context &ctx;
    bool ours, window;
    cIGZVideoDecoder *decoder;
    std::vector<std::unique_ptr<MovieFile>> files;
    std::vector<std::unique_ptr<FakeSound>> sounds;
};

std::vector<std::string> gLastLog; // the original's, of the last comparison

// Runs `script(stage, rng)` on both sides, in a world `setup(world, rng)` has arranged, and compares what they did.
template <class Setup, class Script>
bool Compare(difftest::Context &ctx, const char *what, uint32_t seed, bool window, Setup setup, Script script)
{
    ++ctx.cases;
    std::vector<std::string> text[2], errors;
    drawfx::Log calls[2];
    for (const bool ours : {false, true}) {
        ctx.Mark(ours ? "ours" : "original");
        Rng rng(seed);
        World world;
        gWorld = &world;
        setup(world, rng);
        Environment environment;
        environment.cells.Set(kWinMgrCell, 0u);
        auto [log, wrong] = drawfx::Side(
            [&] {
                gWinMgr.Reset<fx_slots::cIGZWinMgr>(10);
                gKeyboard.Reset<kCounted>(11);
                gWinMgr.Returns(3, &gMainWindow);
                gWinMgr.Returns(22, 1u); // IsWindowRegistered
                gWinMgr.Returns(39, &gKeyboard);
                *GameAddress<uint32_t>(kWinMgrCell) = drawfx::P(&gWinMgr);
            },
            [&] {
                Stage stage(ctx, ours, window);
                script(stage, rng);
                stage.End();
            });
        text[ours] = std::move(world.log);
        calls[ours] = std::move(log);
        errors.insert(errors.end(), wrong.begin(), wrong.end());
        gWorld = nullptr;
    }
    gLastLog = std::move(text[0]);
    return SameLogs(ctx, gLastLog, text[1], what, seed) && drawfx::Same(ctx, calls[0], calls[1], what, seed, errors);
}
constexpr auto kPlainWorld = [](World &, Rng &) {};

const char *const kAnswers[] = {"false", "true"};

// ---- Random use ----

struct Use {
    bool window = false;
    bool sound = false;     // movies with sound
    bool longSound = false; // chunks long enough to start a sound that is waiting for them
};

MovieShape RandomShape(Rng &rng, const Use &use, uint32_t width, uint32_t height)
{
    constexpr uint32_t kDurations[] = {0x215555, 0x42aaab, 0x0a0000, 0x640000, 0x018001};
    MovieShape shape;
    shape.width = width;
    shape.height = height;
    shape.pictures = 1 + Below(rng, use.longSound ? 6 : 14);
    shape.duration = kDurations[Below(rng, std::size(kDurations))];
    shape.channels = use.sound ? 1 + Below(rng, 2) : 0;
    shape.blocks = use.longSound ? 700 + Below(rng, 900) : Below(rng, 60);
    shape.codec = Below(rng, 12) == 0 ? 7 : 10;
    shape.headerEnds = Below(rng, 2) != 0;
    shape.strangeOffsets = Below(rng, 4) == 0;
    return shape;
}

void UseAtRandom(Stage &stage, Rng &rng, const Use &use)
{
    World &world = *gWorld;
    cIGZVideoDecoder *const decoder = stage.decoder;
    const uint8_t *const player = world.player;
    MovieWriter writer(stage.ctx, rng);
    const uint32_t width = 16 * (1 + Below(rng, 4)), height = 16 * (1 + Below(rng, 4));
    const bool closedFile = Below(rng, 8) == 0; // one of them is not open: nothing is read then (Narrowings)
    for (uint32_t i = 0; i < 4; ++i) {
        const MovieShape shape = RandomShape(rng, use, width, height);
        std::vector<uint8_t> movie = writer.Movie(shape);
        if (Below(rng, 4) == 0) { // something else before the first picture
            writer.mBytes.clear();
            writer.Unknown();
            movie.insert(movie.begin(), writer.mBytes.begin(), writer.mBytes.end());
        }
        stage.AddFile("movie " + std::to_string(i), std::move(movie));
        stage.files.back()->open = !closedFile || i != 3;
    }
    for (uint32_t i = 0; i < 2; ++i) {
        FakeSound &sound = *stage.sounds.emplace_back(std::make_unique<FakeSound>("sound " + std::to_string(i)));
        sound.hasHolder = Below(rng, 6) != 0;
        sound.hasClock = Below(rng, 6) != 0;
        sound.countsSource = !use.window && Below(rng, 2) != 0;
        sound.refusals = Below(rng, 3) == 0 ? Below(rng, 4) : 0;
    }
    const cGZColorType kTargets[] = {{9, 32}, {8, 32}, {5, 16}, {6, 16}, {4, 16}, {7, 16}};
    FrameBuffer target("target");
    target.type = kTargets[Below(rng, std::size(kTargets))];
    target.bounds = {0, 0, static_cast<int32_t>(16 + Below(rng, 49)), static_cast<int32_t>(16 + Below(rng, 49))};
    if (Below(rng, 5) == 0) target.locksLeft = static_cast<int32_t>(Below(rng, 4));

    const bool alwaysSilent = world.soundsLeft == 0; // no sound can be made for it
    if (alwaysSilent) decoder->SetSoundEnabled(false);
    if (Below(rng, 4) != 0) decoder->Init();
    std::vector<uint8_t> samples(60000);
    for (uint32_t step = 0; step < 90; ++step) {
        const bool sound = At<void *>(player, 0xf0) != nullptr, enabled = At<bool>(player, 0xf8), needsHeader = At<bool>(player, 0x9c);
        const bool playing = At<void *>(player, 0x40) != nullptr;
        const bool mayRead = !closedFile && (!enabled || sound || needsHeader || !playing);
        const uint32_t queued = At<uint32_t>(player, 0x18);
        world.now += Below(rng, 3) == 0 ? Below(rng, 400000) : Below(rng, 40000);
        constexpr uint32_t kReadSound = 14;
        switch (use.sound && Below(rng, 5) == 0 ? kReadSound : Below(rng, use.window ? 18 : 15)) {
        case 0:
            if (use.window && (At<uint32_t>(player, kWindowAt + kFlagsAt) & cGZWin::kFlagActivated) == 0 && Below(rng, 2) != 0)
                Poke(player + kWindowAt + kFlagsAt,
                     At<uint32_t>(player, kWindowAt + kFlagsAt) | cGZWin::kFlagOwnBuffer | cGZWin::kFlagIgnoresMouse);
            world.Log("> Init");
            world.Log("%s", kAnswers[decoder->Init()]);
            break;
        case 1:
            if (Below(rng, 4) != 0) continue;
            world.Log("> Shutdown");
            world.Log("%s", kAnswers[decoder->Shutdown()]);
            break;
        case 2:
        case 3: {
            const uint32_t file = Below(rng, 4), mode = Below(rng, 4);
            world.Log("> Open %u %u", file, mode);
            decoder->Open(stage.files[file].get(), mode);
            break;
        }
        case 4: {
            const uint32_t which = Below(rng, 3);
            if (which == 2 && enabled && playing) continue;
            world.Log("> SetSound %u", which);
            world.Log("%s", kAnswers[decoder->SetSound(which == 2 ? nullptr : stage.sounds[which].get())]);
            break;
        }
        case 5:
        case 6:
            world.Log("> Play");
            world.Log("%s", kAnswers[decoder->Play()]);
            break;
        case 7:
            if (Below(rng, 3) != 0) continue;
            world.Log("> Stop");
            world.Log("%s", kAnswers[decoder->Stop()]);
            break;
        case 8:
            world.Log("> IsPlaying");
            world.Log("%s", kAnswers[decoder->IsPlaying()]);
            break;
        case 9: {
            const bool enable = Below(rng, 2) != 0;
            if (alwaysSilent || (enable && !sound && playing)) continue;
            world.Log("> SetSoundEnabled %u", enable);
            decoder->SetSoundEnabled(enable);
            break;
        }
        case 10: {
            const bool none = Below(rng, 4) == 0;
            const uint32_t displayWidth = none ? 0 : 16 + Below(rng, 90), displayHeight = none ? 0 : 16 + Below(rng, 90);
            world.Log("> SetDisplaySize %u %u", displayWidth, displayHeight);
            decoder->SetDisplaySize(displayWidth, displayHeight);
            break;
        }
        case 11: {
            if ((At<uint32_t>(player, 0xd4) == 0 && queued == 0) || (enabled && !sound && alwaysSilent)) continue;
            uint32_t w = 77, h = 88;
            world.Log("> GetSize");
            const bool known = decoder->GetSize(&w, &h);
            world.Log("%s %u %u", kAnswers[known], w, h);
            break;
        }
        case 12:
        case 13: {
            if (!mayRead) continue;
            if (Below(rng, 3) == 0) {
                world.Log("> DrawFrame");
                world.Log("%s", kAnswers[decoder->DrawFrame(&target)]);
                world.Note(target.Pixels());
            } else {
                auto *const untouched = reinterpret_cast<cIGZBuffer *>(&target);
                cIGZBuffer *frame = untouched;
                world.Log("> GetFrame");
                const bool there = decoder->GetFrame(&frame);
                world.Log("%s %s", kAnswers[there], frame == untouched ? "untouched" : frame ? "a frame" : "none");
                if (frame && frame != untouched) frame->Release();
            }
            for (const auto &buffer : world.buffers) world.Note(buffer->Pixels());
            break;
        }
        case kReadSound: {
            if (Below(rng, 6) == 0) {
                const uint32_t order = Below(rng, 5);
                world.Log("> slot 17: %u", order);
                decoder->UnidentifiedSlot17(order, step, order * 7);
                break;
            }
            if (!mayRead) continue;
            const uint32_t bytes = Below(rng, Below(rng, 3) == 0 ? 60000 : 3000);
            world.Log("> Read %u", bytes);
            const uint32_t read = stage.Sound()->Read(samples.data(), bytes);
            world.Log("samples: %s, %u %08x", read != 0 ? "yes" : "none", read, Hash(samples.data(), read));
            break;
        }
        case 15: {
            const int32_t left = static_cast<int32_t>(Below(rng, 50)), top = static_cast<int32_t>(Below(rng, 50));
            const int32_t right = left + (Below(rng, 4) == 0 ? 0 : 16 + static_cast<int32_t>(Below(rng, 90)));
            const int32_t bottom = top + (Below(rng, 4) == 0 ? 0 : 16 + static_cast<int32_t>(Below(rng, 90)));
            world.Log("> SetArea %d %d %d %d", left, top, right, bottom);
            stage.Window()->SetArea(left, top, right, bottom);
            break;
        }
        case 16: {
            if (!mayRead) continue;
            world.Log("> Draw");
            const Service *context = &gContext;
            Poke(player + kWindowAt + kContextAt, context);
            Poke(player + kWindowAt + kNeedsRedrawAt, uint8_t{0});
            world.Log("%s", kAnswers[stage.Window()->Draw()]);
            context = nullptr;
            Poke(player + kWindowAt + kContextAt, context);
            for (const auto &buffer : world.buffers) world.Note(buffer->Pixels());
            break;
        }
        default: {
            const bool start = Below(rng, 2) != 0;
            world.Log("> %s", start ? "Activate" : "Teardown");
            world.Log("%s", kAnswers[start ? stage.Window()->Activate() : stage.Window()->Teardown()]);
            break;
        }
        }
        stage.State();
    }
    // A sound that counts its source keeps the player until it is let go; the others leave that to the destructor.
    if (stage.sounds[0]->countsSource || stage.sounds[1]->countsSource || Below(rng, 2) != 0) {
        world.Log("> SetSound none, Shutdown");
        decoder->SetSound(nullptr);
        decoder->Shutdown();
        for (const auto &sound : stage.sounds)
            if (sound->countsSource && sound->source) sound->source->Release();
        stage.State();
    }
}

void RandomWorld(World &world, Rng &rng)
{
    world.screenBits = Below(rng, 2) != 0 ? 16 : 32;
    world.framework = Below(rng, 12) != 0;
    world.soundService = Below(rng, 6) != 0;
    if (Below(rng, 6) == 0) world.soundsLeft = 0;
    if (Below(rng, 6) == 0) world.buffersLeft = static_cast<int32_t>(Below(rng, 2));
    if (Below(rng, 6) == 0) world.initsLeft = static_cast<int32_t>(Below(rng, 2));
    world.refusals = Below(rng, 3) == 0 ? Below(rng, 5) : 0;
    gScreenWidth = 40 + static_cast<int32_t>(Below(rng, 30));
    gScreenHeight = 30 + static_cast<int32_t>(Below(rng, 30));
}

} // namespace

namespace {

// Something the random use has to have done: a line of the log that contains `text`.
struct Witness {
    const char *label, *text;
    uint32_t atLeast;
    uint32_t seen = 0;
};

void CompareUse(difftest::Context &ctx, const char *what, uint32_t rounds, uint32_t firstSeed, const Use &use, std::vector<Witness> witnesses)
{
    for (uint32_t seed : fuzz::Seeds(rounds, firstSeed)) {
        if (!Compare(ctx, what, seed, use.window, RandomWorld, [&](Stage &stage, Rng &rng) { UseAtRandom(stage, rng, use); })) return;
        for (Witness &witness : witnesses)
            for (const std::string &line : gLastLog) witness.seen += line.find(witness.text) != std::string::npos;
    }
    for (const Witness &witness : witnesses) fuzz::RequireOccurred(ctx, witness.label, witness.seen, witness.atLeast);
}

} // namespace

// The movies of a television channel, silent: pictures by the player's own clock.
DIFF_TEST(MadCowPlayer_Silent, 0xc5b570)
{
    CompareUse(ctx, "silent", 250, 1000, {}, {{"a frame", "true a frame", 100}, {"no frame", "false untouched", 20}});
}

DIFF_TEST(MadCowPlayer_Sound, 0xc5ad60)
{
    CompareUse(ctx, "sound", 350, 2000, {.sound = true}, {{"a frame", "true a frame", 100}, {"samples taken", "samples: yes", 100}});
}

DIFF_TEST(MadCowPlayer_LongSound, 0xc5c740)
{
    CompareUse(ctx, "long sound", 120, 3000, {.sound = true, .longSound = true},
               {{"a frame", "true a frame", 30}, {"samples taken", "samples: yes", 50}, {"a sound started", ": Play ", 30}});
}

DIFF_TEST(MadCowPlayer_Window, 0xc5b430)
{
    CompareUse(ctx, "window", 300, 4000, {.window = true, .sound = true},
               {{"a frame drawn in the window", "context: frame", 50}, {"a frame", "true a frame", 50}});
}

// ---- The objects ----

namespace {

void LogTables(const Stage &stage)
{
    const vtpair::Side side = stage.ours ? vtpair::Side::Ours : vtpair::Side::Original;
    const auto check = [&](size_t offset, uint32_t rva) {
        gWorld->Log("table at %u: %s", static_cast<uint32_t>(offset),
                    kAnswers[vtpair::IsTableOf(At<uint32_t>(gWorld->player, offset), side, rva)]);
    };
    check(0, stage.window ? 0xe9d228 : 0xe9d8d4);
    check(4, stage.window ? 0xe9d274 : 0xe9d920);
    if (stage.window) check(kWindowAt, 0xe9d2bc);
    check(0x44, cRZCriticalSection::kVTable);
    check(0x14c, cRZCriticalSection::kVTable);
}

// A new player, and one destroyed with its memory left (the deleting destructor's flag clear).
void BuildAndDestroy(difftest::Context &ctx, bool window)
{
    Compare(ctx, "build", window, window, kPlainWorld, [](Stage &stage, Rng &) {
        LogTables(stage);
        stage.State();
        stage.AddFile("movie", {1, 2, 3});
        auto *const second = stage.ours ? (stage.window ? cGZMadCowPlayerWin::Create() : cGZMadCowPlayer::Create())
                                        : stage.ctx.Original<cIGZVideoDecoder *(__cdecl *)()>(stage.window ? kCreateWindow : kCreatePlayer)();
        second->Open(stage.files[0].get(), 2);
        const uint32_t keep = 0;
        const uint32_t result = vtfaces::CallSlot(second, 16, 1, &keep);
        gWorld->Log("destroyed: %s, file %d", kAnswers[result == drawfx::P(second)], stage.files[0]->refs);
        ::operator delete(second);
    });
}

} // namespace

DIFF_TEST(MadCowPlayer_Build, 0xc5a150) { BuildAndDestroy(ctx, false); }
DIFF_TEST(MadCowPlayerWin_Build, 0xc5a170) { BuildAndDestroy(ctx, true); }

// Every face answers for the others and counts the one object; the last Release comes through each in turn.
DIFF_TEST(MadCowPlayer_Interfaces, 0xc5ca20)
{
    constexpr uint32_t kIids[] = {1, cIGZVideoDecoder::kIid, gzsnd::cIGZSndDataSource::kIid, kWindowIid, 0x452294aa, 0x12345678};
    for (uint32_t variant = 0; variant < 6; ++variant)
        Compare(ctx, "interfaces", variant, variant >= 3, kPlainWorld, [variant, &kIids](Stage &stage, Rng &) {
            std::vector<cIGZUnknown *> faces = {stage.decoder, stage.Sound()};
            if (stage.window) faces.push_back(stage.Window());
            for (cIGZUnknown *face : faces)
                for (uint32_t iid : kIids) {
                    void *out = &stage;
                    const bool found = face->QueryInterface(iid, &out);
                    gWorld->Log("%08x: %s %d", iid, kAnswers[found], out == &stage ? -1 : static_cast<int>(static_cast<uint8_t *>(out) - gWorld->player));
                    if (found) gWorld->Log("counted: %u", static_cast<cIGZUnknown *>(out)->Release());
                }
            for (cIGZUnknown *face : faces) gWorld->Log("AddRef %u", face->AddRef());
            for (cIGZUnknown *face : faces) gWorld->Log("Release %u", face->Release());
            stage.State();
            if (variant % 3 < faces.size()) { // the end through this face, then a new player for the stage
                const uint32_t references = faces[variant % 3]->Release();
                gWorld->player = nullptr;
                gWorld->Log("last: %u", references);
                Stage another(stage.ctx, stage.ours, stage.window);
                stage.decoder = another.decoder;
            }
        });
}

// The sound face's slots that answer the same whatever the player does.
DIFF_TEST(MadCowPlayer_SoundFace, 0xc5a260)
{
    for (uint32_t window = 0; window < 2; ++window)
        Compare(ctx, "sound face", window, window != 0, kPlainWorld, [](Stage &stage, Rng &) {
            gzsnd::cIGZSndDataSource *const sound = stage.Sound();
            sound->SetStream(nullptr);
            gWorld->Log("%u %u %u", sound->SetFileName("a"), sound->GetFileName(nullptr), sound->Open());
            gWorld->Log("%u %u %x", sound->Close(), sound->IsOpen(), sound->GetDataSize());
            gWorld->Log("%u %u %u", sound->Rewind(), sound->IsSupported(), sound->SetSupported(true));
            gWorld->Log("%u %u", sound->GetPosition(), sound->SetPosition(4));
            gWorld->Log("format at %d", static_cast<int>(reinterpret_cast<const uint8_t *>(sound->GetFormat()) - gWorld->player));
            uint32_t out = 5;
            gWorld->Log("Read %u, %u", sound->Read(&out, 4), out);
            gWorld->Log("SetFrameRate %u", stage.decoder->SetFrameRate(15));
            stage.State();
        });
}

// ---- Edges the random use does not reach ----

// Displays the scaled picture does not fit by a float's rounding: the area shown is computed from the display. The last two
// pictures have no height or no width.
DIFF_TEST(MadCowPlayer_HugeDisplay, 0xc5beb0)
{
    struct Sizes {
        uint32_t displayWidth, displayHeight, width = 48, height = 32;
    };
    constexpr Sizes kSizes[] = {{0x7fffffff, 0x7fffffff}, {16777217, 0x7fffffff}, {16777217, 16777217}, {16777219, 12582913},
                                {4000000000u, 4000000000u}, {31, 3000}, {3000, 31}, {64, 48, 16, 0}, {64, 48, 0, 16}};
    for (uint32_t i = 0; i < std::size(kSizes); ++i)
        Compare(ctx, "display", i, false, kPlainWorld, [i, &kSizes](Stage &stage, Rng &rng) {
            MovieWriter writer(stage.ctx, rng);
            stage.AddFile("movie", writer.Movie({.width = kSizes[i].width, .height = kSizes[i].height}));
            stage.decoder->SetDisplaySize(kSizes[i].displayWidth, kSizes[i].displayHeight);
            stage.decoder->Open(stage.files[0].get(), 2);
            for (uint32_t time = 0; time < 2; ++time) { // a size with a 0 in it is looked for again
                uint32_t width = 1, height = 2;
                const bool known = stage.decoder->GetSize(&width, &height);
                gWorld->Log("%s %u %u", kAnswers[known], width, height);
                stage.State();
            }
        });
}

// The size is looked for in the first hundred chunks only.
DIFF_TEST(MadCowPlayer_SizeFarIn, 0xc5b800)
{
    for (uint32_t before : {0u, 1u, 98u, 99u, 100u, 101u, 150u})
        Compare(ctx, "size", before, false, kPlainWorld, [before](Stage &stage, Rng &rng) {
            MovieWriter writer(stage.ctx, rng);
            for (uint32_t i = 0; i < before; ++i) writer.Unknown();
            std::vector<uint8_t> bytes = writer.mBytes;
            const std::vector<uint8_t> movie = writer.Movie({.pictures = 2});
            bytes.insert(bytes.end(), movie.begin(), movie.end());
            stage.AddFile("movie", bytes);
            stage.decoder->Open(stage.files[0].get(), 2);
            uint32_t width = 1, height = 2;
            const bool known = stage.decoder->GetSize(&width, &height);
            gWorld->Log("%s %u %u", kAnswers[known], width, height);
            stage.State();
        });
}

// A sound that would not play at first is asked again once more than 133770 samples wait for it. The second read leaves
// 133770, and one more or less.
DIFF_TEST(MadCowPlayer_SoundWaits, 0xc5ad60)
{
    constexpr uint32_t kBlocks = 2389; // half of 133784 samples
    for (uint32_t first : {24u, 26u, 28u, 30u, 32u})
        Compare(ctx, "waiting", first, false, kPlainWorld, [first](Stage &stage, Rng &rng) {
            FakeSound &sound = *stage.sounds.emplace_back(std::make_unique<FakeSound>("sound"));
            sound.refusals = 1;
            MovieWriter writer(stage.ctx, rng);
            stage.AddFile("movie", writer.Movie({.pictures = 4, .channels = 1, .blocks = kBlocks}));
            stage.decoder->SetSound(&sound);
            stage.decoder->Open(stage.files[0].get(), 2);
            stage.decoder->Play();
            std::vector<uint8_t> samples(200000);
            for (uint32_t bytes : {first, kBlocks * madcow::SampleRing::kSamplesPerBlock, 40000u, 100000u}) {
                gWorld->Log("> Read %u", bytes);
                const uint32_t read = stage.Sound()->Read(samples.data(), bytes);
                gWorld->Log("%u %08x, playing %u", read, Hash(samples.data(), read), sound.playing);
                stage.State();
            }
        });
}

// Silent movies of different sizes: each opened once the one before has ended, then two read to their end by the sound
// system while their pictures wait, which a third movie's time then shows. At last two with sound, read on after a picture
// of the first was shown.
DIFF_TEST(MadCowPlayer_SizeChange, 0xc5af90)
{
    constexpr uint32_t kSizes[][2] = {{32, 32}, {48, 32}, {16, 48}, {16, 16}, {64, 48}, {64, 64}};
    const auto movie = [&kSizes](Stage &stage, Rng &rng, uint32_t size) {
        MovieWriter writer(stage.ctx, rng);
        stage.AddFile("movie " + std::to_string(stage.files.size()),
                      writer.Movie({.width = kSizes[size][0], .height = kSizes[size][1], .pictures = 3 + Below(rng, 3)}));
        stage.decoder->Open(stage.files.back().get(), 2);
    };
    const auto show = [](Stage &stage) {
        gWorld->Log("> Play %u", stage.decoder->Play());
        for (uint32_t step = 0; step < 40; ++step) {
            gWorld->now += 33000;
            cIGZBuffer *frame = nullptr;
            const bool there = stage.decoder->GetFrame(&frame);
            gWorld->Log("%s", kAnswers[there]);
            if (frame) frame->Release();
            for (const auto &buffer : gWorld->buffers) gWorld->Note(buffer->Pixels());
            stage.State();
        }
    };
    for (uint32_t seed : fuzz::Seeds(8, 6000)) {
        Compare(ctx, "sizes in turn", seed, false, kPlainWorld, [&](Stage &stage, Rng &rng) {
            stage.decoder->SetSoundEnabled(false);
            stage.decoder->SetDisplaySize(64, 64);
            for (uint32_t size = 0; size < std::size(kSizes); ++size) {
                movie(stage, rng, size);
                show(stage);
            }
        });
        Compare(ctx, "sizes waiting", seed, false, kPlainWorld, [&](Stage &stage, Rng &rng) {
            stage.decoder->SetSoundEnabled(false);
            stage.decoder->SetDisplaySize(64, 64);
            movie(stage, rng, seed % 4);
            movie(stage, rng, 4);
            gWorld->Log("> Play %u", stage.decoder->Play());
            uint32_t sample;
            gWorld->Log("read %u", stage.Sound()->Read(&sample, sizeof sample));
            stage.State();
            movie(stage, rng, 5);
            show(stage);
        });
        Compare(ctx, "sizes with sound", seed, false, kPlainWorld, [&](Stage &stage, Rng &rng) {
            stage.decoder->SetDisplaySize(64, 64);
            MovieWriter writer(stage.ctx, rng);
            stage.AddFile("small", writer.Movie({.width = 32, .height = 32, .pictures = 3, .channels = 1}));
            stage.AddFile("large", writer.Movie({.width = 64, .height = 48, .pictures = 12, .channels = 1}));
            for (const auto &file : stage.files) stage.decoder->Open(file.get(), 2);
            gWorld->Log("> Play %u", stage.decoder->Play());
            std::vector<uint8_t> samples(2000); // more than the first movie's: the first reading goes on into the second's
            for (uint32_t step = 0; step < 6; ++step) {
                gWorld->Log("> Read %u", stage.Sound()->Read(samples.data(), static_cast<uint32_t>(samples.size())));
                stage.State();
                cIGZBuffer *frame = nullptr;
                gWorld->Log("> GetFrame %u", stage.decoder->GetFrame(&frame));
                if (frame) frame->Release();
                for (const auto &buffer : gWorld->buffers) gWorld->Note(buffer->Pixels());
                stage.State();
                gWorld->now += 33000;
            }
        });
    }
}

// Movies that end inside a chunk, wherever that is. What there is of the last picture is not compared.
DIFF_TEST(MadCowPlayer_CutShort, 0xc5c740)
{
    uint32_t length = 0;
    const auto run = [&](uint32_t seed, uint32_t cut) {
        return Compare(ctx, "cut", cut, false, kPlainWorld, [&](Stage &stage, Rng &) {
            Rng rng(seed);
            MovieWriter writer(stage.ctx, rng);
            std::vector<uint8_t> movie = writer.Movie({.width = 16, .height = 16, .pictures = 2, .channels = 1 + seed % 2, .blocks = 2});
            length = static_cast<uint32_t>(movie.size());
            if (writer.ReadsForever(cut)) return;
            if (cut < length) movie.resize(cut);
            stage.AddFile("movie", movie);
            stage.AddFile("next movie", writer.Movie({.width = 16, .height = 16, .pictures = 2}));
            for (const auto &file : stage.files) stage.decoder->Open(file.get(), 2);
            gWorld->Log("%s", kAnswers[stage.decoder->Play()]);
            uint8_t samples[4000];
            gWorld->Log("%u", stage.Sound()->Read(samples, sizeof samples));
            stage.State(false);
        });
    };
    for (uint32_t seed = 0; seed < 4; ++seed) {
        run(seed, 0xffffffff);
        for (uint32_t cut = 0; cut < length; ++cut)
            if (!run(seed, cut)) return;
    }
}

// Movies one read of which is refused, whichever it is, by a player that plays (`play`) or one asked for the size. The file
// stays where it was, short of its end, so that only the chunk's reader can tell the player to go on to the next movie. A
// sound count stands first: a player asked for the size stops at the first picture.
DIFF_TEST(MadCowPlayer_ReadRefused, 0xc5c740)
{
    std::vector<uint32_t> countRefused[2] = {std::vector<uint32_t>(2), std::vector<uint32_t>(2)}; // by `play`: its size, its count
    for (const bool play : {false, true})
        for (uint32_t seed = 0; seed < 4; ++seed) {
            bool refused = true;
            for (int32_t read = 0; refused; ++read) {
                if (!Compare(ctx, play ? "refused, played" : "refused, size", seed * 1000 + read, false, kPlainWorld, [&](Stage &stage, Rng &) {
                        Rng rng(seed);
                        MovieWriter writer(stage.ctx, rng);
                        writer.Tagged("SCCl", {5});
                        std::vector<uint8_t> movie = writer.mBytes;
                        const std::vector<uint8_t> rest =
                            writer.Movie({.width = 16, .height = 16, .pictures = 2, .channels = 1 + seed % 2, .blocks = 2});
                        movie.insert(movie.end(), rest.begin(), rest.end());
                        stage.AddFile("movie", movie);
                        stage.AddFile("next movie", writer.Movie({.width = 32, .height = 16, .pictures = 2}));
                        stage.files[0]->readsUntilRefusal = read;
                        for (const auto &file : stage.files) stage.decoder->Open(file.get(), 2);
                        if (play) {
                            gWorld->Log("Play %u", stage.decoder->Play());
                            uint8_t samples[4000];
                            gWorld->Log("Read %u", stage.Sound()->Read(samples, sizeof samples));
                        } else {
                            uint32_t width = 1, height = 2;
                            const bool known = stage.decoder->GetSize(&width, &height);
                            gWorld->Log("%s %u %u", kAnswers[known], width, height);
                        }
                        stage.State(false);
                    }))
                    return;
                refused = false;
                for (const std::string &line : gLastLog) {
                    refused |= line.find(" refused") != std::string::npos;
                    countRefused[play][0] += line.find("movie: 4 at 4 refused") == 0;
                    countRefused[play][1] += line.find("movie: 4 at 8 refused") == 0;
                }
            }
        }
    for (const auto &counts : countRefused)
        for (uint32_t count : counts) fuzz::RequireOccurred(ctx, "a sound count's read refused", count, 4);
}

DIFF_TEST(MadCowPlayer_ConvertBuffer, 0x9cdde0)
{
    using Convert = bool(__thiscall *)(const gzpixel::PixelFormatConverter *, cIGZBuffer *, cIGZBuffer *);
    const cGZColorType kTypes[] = {{9, 32}, {8, 32}, {5, 16}, {6, 16}, {4, 16}, {7, 16}};
    for (uint32_t seed : fuzz::Seeds(200, 5000)) {
        ++ctx.cases;
        World worlds[2];
        for (const bool ours : {false, true}) {
            Rng rng(seed);
            gWorld = &worlds[ours];
            FrameBuffer source("source"), target("target");
            for (FrameBuffer *buffer : {&source, &target}) {
                buffer->type = kTypes[Below(rng, std::size(kTypes))];
                const int32_t left = static_cast<int32_t>(Below(rng, 9)), top = static_cast<int32_t>(Below(rng, 9));
                buffer->bounds = {left, top, left + static_cast<int32_t>(Below(rng, 60)), top + static_cast<int32_t>(Below(rng, 60))};
                if (Below(rng, 6) == 0) buffer->locksLeft = 0;
                for (uint8_t &byte : buffer->pixels) byte = static_cast<uint8_t>(rng());
            }
            const gzpixel::PixelFormatDesc from = gzpixel::NativeFormatOf(&source), to = gzpixel::NativeFormatOf(&target);
            gzpixel::PixelFormatConverter converter;
            converter.Build(&to, &from);
            const bool done = ours ? gzpixel::ConvertBuffer(converter, &target, &source)
                                   : ctx.Original<Convert>(0x9cdde0)(&converter, &target, &source);
            gWorld->Note(kAnswers[done]);
            gWorld->Note(source.Pixels());
            gWorld->Note(target.Pixels());
        }
        gWorld = nullptr;
        if (!SameLogs(ctx, worlds[0].log, worlds[1].log, "convert", seed)) return;
    }
}
