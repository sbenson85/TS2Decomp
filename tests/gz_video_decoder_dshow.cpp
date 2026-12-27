// Differential tests for the DirectShow players (src/gz/cGZVideoDecoderDshow.h): cGZVideoDecoderDshow (0xe9da04, 0xe9da50)
// and cGZVideoDecoderDshowWin (0xe9d574, 0xe9d5c0, 0xe9d608), made by their factories 0xc5a1d0 and 0xc5a1f0 on either side and
// used only through their interfaces, and the helpers of src/gz/cGZVideoDecoderDshowGraph.h. Both sides get the same stand-in
// for DirectShow (tests/gz_video_decoder_dshow_world.h) and the same random calls and samples; the text of every call they
// make and of their whole state after each step is compared.
//
// What each test is about (the functions its DIFF_TEST line doesn't name):
// - Silent, Sound, Whims, Window: Init 0xc5ed90, Shutdown 0xc5f6e0, Open 0xc5f120, SetSound 0xc5f380, Play 0xc5f8f0, Stop
//   0xc60300, IsPlaying 0xc5ef80, SetSoundEnabled 0xc5a370, GetSize 0xc5ec80, SetFrameRate 0xc5f330, GetFrame 0xc5e970, Read
//   0xc5f1f0, and behind them the graph's building 0xc5f920 and stopping 0xc5f7a0, its sound branch 0xc5f460, the branches'
//   running 0xc60270 and pausing 0xc60320, the size's lookup 0xc5dfe0 and the file name's string 0xc5e460.
// - Window: Init 0xc5eee0, Shutdown 0xc5f790, Activate 0xc5a272, Teardown 0xc5a388, SetArea 0xc5a330.
// - Build: the constructor 0xc5da30, the destructor 0xc5dbf0, the deleting ones 0xc5ddb0 and 0xc5a0c0.
// - Interfaces: QueryInterface 0xc5f050, AddRef 0xc5a130, Release 0xc5f300, 0xc5a2d0, and through the other faces 0xc5f326,
//   0xc5a290, 0xc5a298, 0xc5a13b, 0xc5a143, 0xc5a2db, 0xc5a2e3, 0xc5a049.
// - Callback: QueryInterface 0xc5f0a0, AddRef 0xc5dde0.
// - Pins: 0xc5ea80, 0xc5eac0, 0xc5eb00. MediaTypes: 0xc61c80, 0xc61cc0, 0xc61d10, 0xc61d50.
//
// Narrowings:
// - 0xc5da30: the original's constructor leaves the sound format and the drained flag as they were in memory (0xc5db82 and
//   0xc5db89 set the flags beside them); every player starts with zeros in them here, as ours does.
// - 0xc5f6e0: the original leaves the pictures in its list with the shown one freed (0xc5f76d). A player that has any is not
//   used again after its Shutdown. The list is compared while the player is initialised.
// - 0xc60270: Read is not called while there is no sound renderer to run (0xc602b8 calls it unchecked): SoundAfterGraph is
//   ours alone. The same for a buffer (0xc5ea4c), a detector (0xc5e1b7) and a splitter (0xc5fd64) that cannot be made: Missing.
// - 0xc5ec80: the size is asked for only when a file was opened: the original takes the empty queue's front (0xc5ecd2).
// - 0xc5e670: a sound the player is given has a clock, which the original asks unchecked (0xc5e6b4), as cGZMadCowPlayer's
//   does.
// - 0xc5e670: all movies of one player have pictures of one size: a picture that waits from the movie before is drawn with the
//   new one's size (0xc5e7cb). A television channel makes a player for each movie.
// - 0xc5f920: the graph always has its seeking, event and filter interfaces, which the original uses unchecked (0xc5ff4c,
//   0xc5ff85, 0xc6007d). A sound's format shorter than an SndDataFormat ends in zeros: the original copies what follows it
//   (0xc60027).
// - 0xc5e460, 0xc5dfe0: how often the file name is copied and its slashes looked for (0xc5e0f2) is not compared, the names
//   given are.
// - 0xc5ea80, 0xc5eac0, 0xc5eb00: the original lets go of the pin it returns (0xc5eaac), ours hands its count over; the
//   counts at the end are compared.
#include "difftest.h"
#include "drawfx.h"
#include "fuzz_helpers.h"
#include "gz_video_decoder_dshow_world.h"
#include "vtable_faces.h"

#include "gz/cGZDrawContext.h"

#include <iterator>
#include <thread>

namespace {

using namespace dshowworld;
using madworld::gWorld;
using madworld::SameLogs;

#define DSHOW_TABLES(X)                                                                                                  \
    X(DshowPlayer, "??_7cGZVideoDecoderDshow@@6BcIGZVideoDecoder@@@", 0xe9da04)                                          \
    X(DshowPlayerSound, "??_7cGZVideoDecoderDshow@@6BcIGZSndDataSource@gzsnd@@@", 0xe9da50)                              \
    X(DshowPlayerWin, "??_7cGZVideoDecoderDshowWin@@6BcIGZVideoDecoder@@@", 0xe9d574)                                    \
    X(DshowPlayerWinSound, "??_7cGZVideoDecoderDshowWin@@6BcIGZSndDataSource@gzsnd@@@", 0xe9d5c0)                        \
    X(DshowPlayerWinWindow, "??_7cGZVideoDecoderDshowWin@@6B@", 0xe9d608)                                                \
    X(DshowCallback, "??_7cSampleGrabberCallback@@6B@", 0xe9da98)
VTFACES_TABLES(DSHOW_TABLES);
constexpr vtpair::Entry kPairs[] = {
    {"cGZVideoDecoderDshow", 0xe9da04, [] { return static_cast<const void *>(&VTF_DshowPlayer); }},
    {"cGZVideoDecoderDshow (sound)", 0xe9da50, [] { return static_cast<const void *>(&VTF_DshowPlayerSound); }},
    {"cGZVideoDecoderDshowWin", 0xe9d574, [] { return static_cast<const void *>(&VTF_DshowPlayerWin); }},
    {"cGZVideoDecoderDshowWin (sound)", 0xe9d5c0, [] { return static_cast<const void *>(&VTF_DshowPlayerWinSound); }},
    {"cGZVideoDecoderDshowWin (window)", 0xe9d608, [] { return static_cast<const void *>(&VTF_DshowPlayerWinWindow); }},
    {"cSampleGrabberCallback", 0xe9da98, [] { return static_cast<const void *>(&VTF_DshowCallback); }},
};
REGISTER_VT_PAIRS(kPairs);

constexpr uint32_t kCreatePlayer = 0xc5a1d0, kCreateWindow = 0xc5a1f0;
constexpr uint32_t kWinMgrCell = 0x10f51ac;
constexpr uint32_t kWindowIid = 0x22ba0121;
constexpr size_t kWindowAt = 0x100;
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
    const auto *const frame = static_cast<const Buffer *>(static_cast<cIGZBuffer *>(texture));
    gShow->Log("context: %s %d %d %d %d to %d %d %d %d", frame->name.c_str(), source->left, source->top, source->right, source->bottom,
               target->left, target->top, target->right, target->bottom);
}
ServiceTable<64> gContextTable{{39, shape::CodeOf(&DrawTextureStretched)}};
Service gContext{gContextTable.slots};

const char *const kAnswers[] = {"false", "true"};

// One side's player, and everything around it.
struct Stage {
    Stage(const difftest::Context &context, bool isOurs, bool isWindow) : ctx(context), ours(isOurs), window(isWindow)
    {
        Adopt(New());
        for (const char *path : {"C:/movies/one.avi", "two.avi", "//server\\share/a b/thr\xc3\xa9" "e.avi"})
            files.push_back(std::make_unique<AviFile>(path));
    }

    cIGZVideoDecoder *New() const
    {
        using Create = cIGZVideoDecoder *(__cdecl *)();
        const Create create = ours ? (window ? &cGZVideoDecoderDshowWin::Create : &cGZVideoDecoderDshow::Create)
                                   : ctx.Original<Create>(window ? kCreateWindow : kCreatePlayer);
        return create();
    }
    void Adopt(cIGZVideoDecoder *player)
    {
        decoder = player;
        decoder->AddRef();
        gShow->decoder = reinterpret_cast<const uint8_t *>(decoder);
        gShow->player = gShow->decoder + 0x44; // so that madworld::World::Log finds the data lock
        Poke(gShow->decoder + 0xc0, gzsnd::SndDataFormat{});
        Poke(gShow->decoder + 0xd5, uint8_t{0});
    }
    void Forget() { gShow->decoder = gShow->player = nullptr; }

    gzsnd::cIGZSndDataSource *Sound() const { return reinterpret_cast<gzsnd::cIGZSndDataSource *>(reinterpret_cast<uint8_t *>(decoder) + 4); }
    cIGZWin *Window() const { return reinterpret_cast<cIGZWin *>(reinterpret_cast<uint8_t *>(decoder) + kWindowAt); }

    // The callback a running graph has for its pictures or its sound.
    ISampleGrabberCB *Callback(bool sound) const
    {
        for (const auto &object : gShow->objects)
            if (const auto *const filter = dynamic_cast<const Filter *>(object.get()); filter && filter->callback && filter->wantsSound == sound)
                return filter->callback;
        return nullptr;
    }
    size_t Pictures() const { return At<std::list<PictureRecord>>(gShow->decoder, 0x90).size(); }

    void State() const
    {
        std::vector<const AviFile *> all;
        for (const auto &file : files) all.push_back(file.get());
        DescribePlayer(decoder, all, At<bool>(gShow->decoder, 0xc));
        if (!window) return;
        std::string text = "  window";
        const uint8_t *const at = gShow->decoder + kWindowAt;
        for (size_t offset = 0x0c; offset < 0xf8; offset += 4) {
            const bool known =
                offset < 0x44 || offset == 0x5c || offset == 0x84 || offset == 0x88 || (offset >= 0xb4 && offset < 0xd8) || offset >= 0xe8;
            if (known) text += " " + std::to_string(At<uint32_t>(at, offset));
        }
        gShow->Note(text + " redraw " + std::to_string(At<uint8_t>(at, kNeedsRedrawAt)));
    }

    bool Play()
    {
        gShow->Log("> Play");
        Poke(gShow->decoder + 0x28, 7u); // Play clears it; nothing else sets it
        const bool plays = decoder->Play();
        gShow->Log("%s", kAnswers[plays]);
        return plays;
    }
    void Deliver(bool sound, double time, std::vector<uint8_t> bytes)
    {
        ISampleGrabberCB *const callback = Callback(sound);
        if (!callback) return;
        gShow->Log("> a %s of %u at %f", sound ? "sound" : "picture", static_cast<uint32_t>(bytes.size()), time);
        const HRESULT result = callback->BufferCB(time, bytes.data(), static_cast<long>(bytes.size()));
        gShow->Log("%lx, samples %u bytes %u", result, At<uint32_t>(callback, 8), At<uint32_t>(callback, 0xc));
    }

    // The last reference goes; every object given or made must be back where it was.
    void End()
    {
        const uint32_t references = decoder->Release();
        Forget();
        gShow->Log("> last Release: %u", references);
        for (const auto &file : files) gShow->Note(file->name + " " + std::to_string(file->refs));
        for (const auto &sound : sounds) gShow->Note(sound->name + " " + std::to_string(sound->refs));
        for (const auto &sound : gShow->madeSounds) gShow->Note(sound->name + " " + std::to_string(sound->refs));
        for (const auto &buffer : gShow->frames) gShow->Note(buffer->Pixels());
        for (const auto &object : gShow->objects)
            if (object->refs != 0) gShow->Note(object->name + " is still held: " + std::to_string(object->refs));
        gShow->Log("%d blocks and %d strings left", gShow->blocks, gShow->strings);
    }

    const difftest::Context &ctx;
    bool ours, window;
    cIGZVideoDecoder *decoder;
    std::vector<std::unique_ptr<AviFile>> files;
    std::vector<std::unique_ptr<dshowworld::Sound>> sounds;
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
        gWorld = gShow = &world;
        world.chance.seed(seed);
        world.movie.streams = {{MEDIATYPE_Video, FORMAT_VideoInfo, world.movie.width, world.movie.height}};
        world.movie.soundFormat = {1, 0, 2, 0, 0x22, 0x56, 0, 0, 0x88, 0x58, 1, 0, 4, 0, 16, 0, 0, 0};
        setup(world, rng);
        Environment environment(ctx);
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
        gWorld = gShow = nullptr;
    }
    gLastLog = std::move(text[0]);
    return SameLogs(ctx, gLastLog, text[1], what, seed) && drawfx::Same(ctx, calls[0], calls[1], what, seed, errors);
}
constexpr auto kPlainWorld = [](World &, Rng &) {};

std::vector<uint8_t> RandomBytes(Rng &rng, size_t size)
{
    std::vector<uint8_t> bytes(size);
    for (uint8_t &byte : bytes) byte = static_cast<uint8_t>(rng());
    return bytes;
}
uint32_t PictureSize(const Movie &movie) { return ((movie.width * 2 + 3) & ~3u) * movie.height; }

// ---- Random use ----

struct Use {
    bool window = false;
    bool sound = false; // movies with sound
    bool whims = false;
};

void UseAtRandom(Stage &stage, Rng &rng, const Use &use)
{
    World &world = *gShow;
    cIGZVideoDecoder *const decoder = stage.decoder;
    const uint8_t *const player = world.decoder;
    for (uint32_t i = 0; i < 2; ++i) {
        dshowworld::Sound &sound = *stage.sounds.emplace_back(std::make_unique<dshowworld::Sound>("sound " + std::to_string(i)));
        sound.hasHolder = Below(rng, 6) != 0;
        sound.refusals = Below(rng, 4) == 0 ? 1 : 0;
    }
    const cGZColorType kTargets[] = {{9, 32}, {8, 32}, {5, 16}, {6, 16}, {4, 16}, {7, 16}};
    Buffer target("target");
    target.type = kTargets[Below(rng, std::size(kTargets))];
    target.bounds = {0, 0, static_cast<int32_t>(8 + Below(rng, 57)), static_cast<int32_t>(8 + Below(rng, 57))};
    const uint32_t pictureSize = PictureSize(world.movie);
    const uint32_t soundStep = 200 + Below(rng, 60000); // the largest sample
    double pictureTime = 0, soundTime = 0;

    if (Below(rng, 4) != 0) decoder->Init();
    std::vector<uint8_t> samples(0x48000); // more than the player ever has
    for (uint32_t step = 0; step < 110; ++step) {
        const bool hasQueue = At<uint32_t>(player, 0x78) != 0, hasFile = At<void *>(player, 0x44) != nullptr;
        world.now += Below(rng, 3) == 0 ? Below(rng, 200000) : Below(rng, 30000);
        if (Below(rng, 25) == 0) world.ended = !world.ended;
        const uint32_t kind = Below(rng, 100);
        if (kind < 26) { // samples, one or several
            const bool sound = use.sound && Below(rng, 2) != 0;
            for (uint32_t i = Below(rng, 4); i < 4; ++i) {
                if (sound) {
                    stage.Deliver(true, soundTime += 0.05, RandomBytes(rng, Below(rng, soundStep)));
                } else {
                    const uint32_t size = Below(rng, 8) == 0 ? pictureSize - 1 - Below(rng, 9) : pictureSize + Below(rng, 3) * 5;
                    stage.Deliver(false, pictureTime += Below(rng, 6) * 0.017, RandomBytes(rng, size));
                }
            }
        } else if (kind < 36) {
            const bool canRun = At<void *>(player, 0xf4) != nullptr || At<bool>(player, 0x39);
            if (!canRun || !world.decoder) continue;
            const uint32_t bytes = Below(rng, Below(rng, 3) == 0 ? static_cast<uint32_t>(samples.size()) : 3000);
            if (bytes > samples.size()) continue;
            std::fill(samples.begin(), samples.end(), uint8_t{0x5a});
            world.Log("> Read %u", bytes);
            const uint32_t read = stage.Sound()->Read(samples.data(), bytes);
            world.Log("samples: %s, %u %08x", read != 0 ? "yes" : "none", read, Hash(samples.data(), samples.size()));
        } else if (kind < 50) {
            if (Below(rng, 2) == 0) {
                world.Log("> DrawFrame");
                world.Log("%s", kAnswers[decoder->DrawFrame(&target)]);
                world.Note(target.Pixels());
            } else {
                auto *const untouched = static_cast<cIGZBuffer *>(&target);
                cIGZBuffer *frame = untouched;
                world.Log("> GetFrame");
                const bool there = decoder->GetFrame(&frame);
                world.Log("%s %s", kAnswers[there], frame == untouched ? "untouched" : frame ? "a frame" : "none");
                if (!world.frames.empty()) world.Note(world.frames.back()->Pixels());
                if (frame && frame != untouched) frame->Release();
            }
        } else if (kind < 57) {
            world.Log("> IsPlaying");
            world.Log("%s", kAnswers[decoder->IsPlaying()]);
        } else if (kind < 65) {
            const uint32_t file = Below(rng, 3), mode = Below(rng, 4);
            stage.files[file]->open = Below(rng, 2) != 0;
            world.Log("> Open %u %u", file, mode);
            decoder->Open(stage.files[file].get(), mode);
        } else if (kind < 75) {
            stage.Play();
        } else if (kind < 77) {
            world.Log("> Stop");
            world.Log("%s", kAnswers[decoder->Stop()]);
        } else if (kind < 79) {
            const uint32_t which = Below(rng, 3);
            world.Log("> SetSound %u", which);
            world.Log("%s", kAnswers[decoder->SetSound(which == 2 ? nullptr : stage.sounds[which].get())]);
        } else if (kind < 81) {
            const bool enable = Below(rng, 3) != 0;
            world.Log("> SetSoundEnabled %u", enable);
            decoder->SetSoundEnabled(enable);
        } else if (kind < 83) {
            const uint32_t width = Below(rng, 90), height = Below(rng, 90);
            world.Log("> SetDisplaySize %u %u", width, height);
            decoder->SetDisplaySize(width, height);
        } else if (kind < 86) {
            if (At<uint32_t>(player, 0x18) == 0 && !hasQueue && !hasFile) continue;
            uint32_t w = 77, h = 88;
            world.Log("> GetSize");
            const bool known = decoder->GetSize(&w, &h);
            world.Log("%s %u %u", kAnswers[known], w, h);
        } else if (kind < 88) {
            const uint32_t rate = Below(rng, 3) == 0 ? 0 : 1 + Below(rng, 60);
            world.Log("> SetFrameRate %u", rate);
            world.Log("%s", kAnswers[decoder->SetFrameRate(rate)]);
        } else if (kind < 89) {
            if (stage.Pictures() != 0) continue;
            world.Log("> Shutdown");
            world.Log("%s", kAnswers[decoder->Shutdown()]);
        } else if (kind < 90) {
            world.Log("> Init");
            world.Log("%s", kAnswers[decoder->Init()]);
        } else if (use.window && kind < 93) {
            const int32_t left = static_cast<int32_t>(Below(rng, 50)), top = static_cast<int32_t>(Below(rng, 50));
            const int32_t right = left + (Below(rng, 4) == 0 ? 0 : 16 + static_cast<int32_t>(Below(rng, 90)));
            const int32_t bottom = top + (Below(rng, 4) == 0 ? 0 : 16 + static_cast<int32_t>(Below(rng, 90)));
            world.Log("> SetArea %d %d %d %d", left, top, right, bottom);
            stage.Window()->SetArea(left, top, right, bottom);
        } else if (use.window && kind < 98) {
            world.Log("> Draw");
            const Service *context = &gContext;
            Poke(player + kWindowAt + kContextAt, context);
            Poke(player + kWindowAt + kNeedsRedrawAt, uint8_t{0});
            world.Log("%s", kAnswers[stage.Window()->Draw()]);
            context = nullptr;
            Poke(player + kWindowAt + kContextAt, context);
        } else if (use.window) {
            const bool start = Below(rng, 2) != 0;
            if (start && (At<uint32_t>(player, kWindowAt + kFlagsAt) & cGZWin::kFlagActivated) == 0 && Below(rng, 2) != 0)
                Poke(player + kWindowAt + kFlagsAt, (At<uint32_t>(player, kWindowAt + kFlagsAt) | cGZWin::kFlagOwnBuffer) &
                                                        ~(cGZWin::kFlagIgnoresMouse | cGZWin::kFlagCanFocus));
            world.Log("> %s", start ? "Activate" : "Teardown");
            world.Log("%s", kAnswers[start ? stage.Window()->Activate() : stage.Window()->Teardown()]);
        } else {
            continue;
        }
        stage.State();
    }
    if (!use.window && Below(rng, 2) != 0) {
        world.Log("> the end's Shutdown");
        decoder->Shutdown();
        stage.State();
    }
}

void RandomWorld(World &world, Rng &rng, const Use &use)
{
    world.screenBits = Below(rng, 2) != 0 ? 16 : 32;
    world.framework = Below(rng, 12) != 0;
    world.soundService = Below(rng, 6) != 0;
    world.drawService = Below(rng, 8) != 0;
    world.bufferReady = Below(rng, 2) != 0;
    if (Below(rng, 6) == 0) world.soundsLeft = 0;
    world.whims = use.whims;
    world.movie.width = 8 + Below(rng, 50);
    world.movie.height = 8 + Below(rng, 50);
    world.movie.bits = static_cast<uint16_t>(8 * (1 + Below(rng, 4)));
    world.movie.sound = use.sound;
    world.movie.strangePins = Below(rng, 2) != 0;
    if (Below(rng, 2) != 0) world.movie.soundFormat = RandomBytes(rng, 18 + Below(rng, 12));
    if (world.movie.soundFormat.size() < 20) world.movie.soundFormat.resize(18);
    const Stream picture = {MEDIATYPE_Video, Below(rng, 2) != 0 ? FORMAT_VideoInfo : FORMAT_VideoInfo2, world.movie.width, world.movie.height};
    world.movie.streams.clear();
    if (Below(rng, 3) == 0) world.movie.streams.push_back({MEDIATYPE_Text, FORMAT_VideoInfo, 3, 3});
    if (Below(rng, 2) == 0) world.movie.streams.push_back({MEDIATYPE_Audio, FORMAT_VideoInfo, 5, 5});
    world.movie.streams.push_back(picture);
    if (Below(rng, 3) == 0) world.movie.streams.push_back({MEDIATYPE_Video, MEDIATYPE_Text, 7, 7});
    gScreenWidth = 40 + static_cast<int32_t>(Below(rng, 30));
    gScreenHeight = 30 + static_cast<int32_t>(Below(rng, 30));
}

// Something the random use has to have done: a line of the log that contains `text`.
struct Witness {
    const char *label, *text;
    uint32_t atLeast;
    uint32_t seen = 0;
};

void CompareUse(difftest::Context &ctx, const char *what, uint32_t rounds, uint32_t firstSeed, const Use &use, std::vector<Witness> witnesses)
{
    for (uint32_t seed : fuzz::Seeds(rounds, firstSeed)) {
        if (!Compare(ctx, what, seed, use.window, [&](World &world, Rng &rng) { RandomWorld(world, rng, use); },
                     [&](Stage &stage, Rng &rng) { UseAtRandom(stage, rng, use); }))
            return;
        for (Witness &witness : witnesses)
            for (const std::string &line : gLastLog) witness.seen += line.find(witness.text) != std::string::npos;
    }
    for (const Witness &witness : witnesses) fuzz::RequireOccurred(ctx, witness.label, witness.seen, witness.atLeast);
}

} // namespace

// The movies of a television channel, silent: pictures by the player's own clock.
DIFF_TEST(DshowPlayer_Silent, 0xc5e670)
{
    CompareUse(ctx, "silent", 200, 1000, {}, {{"a frame", "true a frame", 100}, {"no frame", "false untouched", 20}, {"a pause", ": Pause", 20}});
}

DIFF_TEST(DshowPlayer_Sound, 0xc5ddf0)
{
    CompareUse(ctx, "sound", 250, 2000, {.sound = true},
               {{"a frame", "true a frame", 100}, {"samples taken", "samples: yes", 100}, {"a pause", ": Pause", 50}, {"a sound started", ": Play ", 50}});
}

// A graph that fails, is not ready or has stopped by itself.
DIFF_TEST(DshowPlayer_Whims, 0xc5ef80)
{
    CompareUse(ctx, "whims", 250, 3000, {.sound = true, .whims = true},
               {{"a frame", "true a frame", 50}, {"a branch run again", ": Run 0", 50}, {"the end waited for", "WaitForCompletion", 50}});
}

DIFF_TEST(DshowPlayer_Window, 0xc5e890)
{
    CompareUse(ctx, "window", 200, 4000, {.window = true, .sound = true},
               {{"a frame drawn in the window", "context: frame", 50}, {"a frame", "true a frame", 50}});
}

// ---- The objects ----

namespace {

void LogTables(const Stage &stage)
{
    const vtpair::Side side = stage.ours ? vtpair::Side::Ours : vtpair::Side::Original;
    const auto check = [&](const void *object, size_t offset, uint32_t rva) {
        gShow->Log("table at %u: %s", static_cast<uint32_t>(offset), kAnswers[vtpair::IsTableOf(At<uint32_t>(object, offset), side, rva)]);
    };
    const uint8_t *const player = gShow->decoder;
    check(player, 0, stage.window ? 0xe9d574 : 0xe9da04);
    check(player, 4, stage.window ? 0xe9d5c0 : 0xe9da50);
    if (stage.window) check(player, kWindowAt, 0xe9d608);
    check(player, 0x80, cRZCriticalSection::kVTable);
    check(player, 0x88, cRZCriticalSection::kVTable);
    stage.decoder->Init();
    for (size_t offset : {0x2c, 0x30}) check(At<const void *>(player, offset), 0, 0xe9da98);
}

// A new player, and one destroyed with its memory left (the deleting destructor's flag clear).
void BuildAndDestroy(difftest::Context &ctx, bool window)
{
    Compare(ctx, "build", window, window, kPlainWorld, [](Stage &stage, Rng &) {
        stage.State();

        LogTables(stage);
        stage.State();
        auto *const second = stage.New();
        gShow->decoder = reinterpret_cast<const uint8_t *>(second);
        second->Open(stage.files[0].get(), 2);
        const uint32_t keep = 0;
        const uint32_t result = vtfaces::CallSlot(second, 16, 1, &keep);
        gShow->decoder = reinterpret_cast<const uint8_t *>(stage.decoder);
        gShow->Log("destroyed: %s, file %d", kAnswers[result == drawfx::P(second)], stage.files[0]->refs);
        ::operator delete(second);
    });
}

} // namespace

DIFF_TEST(DshowPlayer_Build, 0xc5a1d0) { BuildAndDestroy(ctx, false); }
DIFF_TEST(DshowPlayerWin_Build, 0xc5a1f0) { BuildAndDestroy(ctx, true); }

// Every face answers for the others and counts the one object; the last Release comes through each in turn.
DIFF_TEST(DshowPlayer_Interfaces, 0xc5f300)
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
                    gShow->Log("%08x: %s %d", iid, kAnswers[found], out == &stage ? -1 : static_cast<int>(static_cast<uint8_t *>(out) - gShow->decoder));
                    if (found) gShow->Log("counted: %u", static_cast<cIGZUnknown *>(out)->Release());
                }
            for (cIGZUnknown *face : faces) gShow->Log("AddRef %u", face->AddRef());
            for (cIGZUnknown *face : faces) gShow->Log("Release %u", face->Release());
            stage.State();
            if (variant % 3 < faces.size()) { // the end through this face, then a new player for the stage
                const uint32_t references = faces[variant % 3]->Release();
                stage.Forget();
                gShow->Log("last: %u", references);
                stage.Adopt(stage.New());
            }
        });
}

// The sound face's slots that answer the same whatever the player does.
DIFF_TEST(DshowPlayer_SoundFace, 0xc5a370)
{
    for (uint32_t window = 0; window < 2; ++window)
        Compare(ctx, "sound face", window, window != 0, kPlainWorld, [](Stage &stage, Rng &) {
            gzsnd::cIGZSndDataSource *const sound = stage.Sound();
            sound->SetStream(nullptr);
            gShow->Log("%u %u %u", sound->SetFileName("a"), sound->GetFileName(nullptr), sound->Open());
            gShow->Log("%u %u %x", sound->Close(), sound->IsOpen(), sound->GetDataSize());
            gShow->Log("%u %u %u", sound->Rewind(), sound->IsSupported(), sound->SetSupported(true));
            gShow->Log("%u %u", sound->GetPosition(), sound->SetPosition(4));
            gShow->Log("format at %d", static_cast<int>(reinterpret_cast<const uint8_t *>(sound->GetFormat()) - gShow->decoder));
            uint32_t out = 5;
            gShow->Log("Read %u, %u, drained %u", sound->Read(&out, 4), out, At<uint8_t>(gShow->decoder, 0xd5));
            stage.decoder->UnidentifiedSlot17(1, 2, 3);
            stage.State();
            for (const bool enable : {false, true}) {
                stage.decoder->SetSoundEnabled(enable);
                stage.State();
            }
        });
}

// ---- Failures ----

// Every call that may fail fails once, whichever it is, for a player that is asked for the size, then plays.
DIFF_TEST(DshowPlayer_Refusals, 0xc5f920)
{
    uint32_t played = 0, unplayed = 0;
    for (uint32_t variant = 0; variant < 8; ++variant) { // whether there is sound, pins to pass over, a window
        bool refused = true;
        for (int32_t call = 0; refused; ++call) {
            const auto setup = [&](World &world, Rng &) {
                world.failAt = call;
                world.movie.sound = (variant & 1) != 0;
                world.movie.strangePins = (variant & 2) != 0;
                world.movie.streams.push_back({MEDIATYPE_Audio, FORMAT_VideoInfo, 5, 5});
            };
            const auto script = [&](Stage &stage, Rng &rng) {
                if (call % 2 == 0) stage.decoder->SetSoundEnabled(true);
                stage.decoder->Open(stage.files[2].get(), 3);
                stage.decoder->Open(stage.files[0].get(), 2);
                uint32_t width = 1, height = 2;
                const bool known = stage.decoder->GetSize(&width, &height);
                gShow->Log("size %s %u %u", kAnswers[known], width, height);
                stage.State();
                for (uint32_t time = 0; time < 3; ++time) { // the first file, the second, none
                    stage.Play();
                    stage.State();
                    stage.Deliver(false, 0.5 * time, RandomBytes(rng, PictureSize(gShow->movie)));
                    gShow->Log("playing %s", kAnswers[stage.decoder->IsPlaying()]);
                    stage.decoder->Stop();
                    stage.State();
                }
            };
            if (!Compare(ctx, "refused", variant * 1000 + call, (variant & 4) != 0, setup, script)) return;
            refused = false;
            for (const std::string &line : gLastLog) {
                refused |= line.find(" refused") != std::string::npos;
                played += line == "true", unplayed += line == "false";
            }
        }
    }
    fuzz::RequireOccurred(ctx, "a movie played", played, 100);
    fuzz::RequireOccurred(ctx, "a movie not played", unplayed, 100);
}

// A file with no pictures, or whose picture's format is unknown, has no size.
DIFF_TEST(DshowPlayer_Size, 0xc5ec80)
{
    const std::vector<Stream> kStreams[] = {{},
                                            {{MEDIATYPE_Audio, FORMAT_VideoInfo, 4, 5}},
                                            {{MEDIATYPE_Video, MEDIATYPE_Text, 4, 5}},
                                            {{MEDIATYPE_Video, FORMAT_VideoInfo, 4, 0}},
                                            {{MEDIATYPE_Video, FORMAT_VideoInfo2, 0, 5}},
                                            {{MEDIATYPE_Video, FORMAT_VideoInfo, 4, 5}, {MEDIATYPE_Video, FORMAT_VideoInfo2, 6, 7}}};
    for (uint32_t i = 0; i < std::size(kStreams); ++i)
        for (const bool played : {false, true})
            Compare(ctx, "size", i * 2 + played, false, [&](World &world, Rng &) { world.movie.streams = kStreams[i]; },
                    [&](Stage &stage, Rng &) {
                        for (const auto &file : stage.files) stage.decoder->Open(file.get(), 2);
                        if (played) stage.Play();
                        for (uint32_t time = 0; time < 2; ++time) {
                            uint32_t width = 1, height = 2;
                            const bool known = stage.decoder->GetSize(&width, &height);
                            gShow->Log("%s %u %u", kAnswers[known], width, height);
                            stage.State();
                        }
                    });
}

// ---- Edges ----

// Pictures due just before, at and just after each other's times, and with a frame rate, which leaves pictures out.
DIFF_TEST(DshowPlayer_PictureTimes, 0xc5f330)
{
    for (uint32_t rate : {0u, 1u, 3u, 7u, 25u, 1000u, 0x80000001u, 0xffffffffu})
        Compare(ctx, "times", rate, false, kPlainWorld, [rate](Stage &stage, Rng &rng) {
            stage.decoder->SetFrameRate(rate);
            stage.State();
            stage.decoder->SetSoundEnabled(false);
            stage.decoder->Open(stage.files[0].get(), 2);
            stage.Play();
            const auto show = [&](uint32_t time) {
                gShow->now = 1000 + time;
                Buffer target("target");
                target.bounds = {0, 0, 40, 40};
                gShow->Log("> DrawFrame at %u: %u", time, stage.decoder->DrawFrame(&target));
                gShow->Note(target.Pixels());
                stage.State();
            };
            show(0);
            for (double time : {2.0, 2.125, 2.25, 1.0, 1.5, 3.0, 0.5, 4.0}) {
                stage.Deliver(false, time, RandomBytes(rng, PictureSize(gShow->movie)));
                stage.State();
            }
            for (uint32_t time : {1999000u, 2000000u, 2001000u, 2126000u, 2126000u, 5000000u}) show(time);
        });
}

// Sound up to, at and past the marks at which its branch waits or goes on and at which there is no room.
DIFF_TEST(DshowPlayer_SoundMarks, 0xc5f1f0)
{
    constexpr uint32_t kSizes[][3] = {{0x20000, 1, 0},           {0x1ffff, 1, 1},      {0x3ffff, 1, 1},          {0x40000, 0x10000, 0x40000},
                                      {0x30000, 0x10001, 0x100}, {0x40001, 0x8000, 0}, {0x8000, 0x8000, 0x8000}, {999, 1, 0},
                                      {0x30000, 0x10000, 0x7fff}};
    constexpr uint32_t kReads[] = {0x18000, 0x10000, 0x8000, 0x7fff, 1, 1, 0x50000, 1000, 1001, 10};
    for (uint32_t i = 0; i < std::size(kSizes); ++i)
        Compare(ctx, "marks", i, false, [](World &world, Rng &) { world.movie.sound = true; }, [&](Stage &stage, Rng &rng) {
            stage.decoder->Open(stage.files[0].get(), 2);
            stage.Play();
            std::vector<uint8_t> samples(0x50000);
            const auto read = [&](uint32_t size) {
                std::fill(samples.begin(), samples.end(), uint8_t{0x5a});
                const uint32_t count = stage.Sound()->Read(samples.data(), size);
                gShow->Log("> Read %u: %u %08x", size, count, Hash(samples.data(), samples.size()));
                stage.State();
            };
            for (uint32_t round = 0; round < 2; ++round) {
                for (uint32_t size : kSizes[i]) {
                    stage.Deliver(true, 0, RandomBytes(rng, size));
                    stage.State();
                }
                for (uint32_t size : kReads) read(size);
            }
            stage.Deliver(true, 0, RandomBytes(rng, 0x9000));
            stage.decoder->Stop();
            for (uint32_t size : {0x8000u, 0x2000u, 100u}) read(size); // what is left, then nothing
            gShow->Log("playing %s", kAnswers[stage.decoder->IsPlaying()]);
            stage.State();
        });
}

// The movie is over when the sound has been read to its end and has stopped.
DIFF_TEST(DshowPlayer_SoundDrained, 0xc5ef80)
{
    for (uint32_t playing = 0; playing < 4; ++playing)
        Compare(ctx, "drained", playing, false, [](World &world, Rng &) { world.movie.sound = true; }, [playing](Stage &stage, Rng &) {
            stage.decoder->Open(stage.files[0].get(), 2);
            stage.Play();
            Poke(gShow->decoder + 0xd5, static_cast<uint8_t>(playing & 1)); // Read sets it on another thread
            gShow->madeSounds[0]->playing = (playing & 2) != 0;
            for (uint32_t time = 0; time < 2; ++time) {
                gShow->Log("playing %s", kAnswers[stage.decoder->IsPlaying()]);
                stage.State();
            }
        });
}

// While another thread has the graph's lock no branch is run or paused, and nobody waits for it.
DIFF_TEST(DshowPlayer_GraphBusy, 0xc60270)
{
    Compare(ctx, "busy", 0, false, [](World &world, Rng &) { world.movie.sound = true; }, [](Stage &stage, Rng &rng) {
        const auto whileBusy = [&](auto &&act) {
            auto *const lock = reinterpret_cast<cIGZCriticalSection *>(const_cast<uint8_t *>(gShow->decoder + 0x80));
            HANDLE held = ::CreateEventW(nullptr, TRUE, FALSE, nullptr), done = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
            std::thread other([&] {
                lock->Lock();
                ::SetEvent(held);
                ::WaitForSingleObject(done, INFINITE);
                lock->Unlock();
            });
            ::WaitForSingleObject(held, INFINITE);
            act();
            ::SetEvent(done);
            other.join();
            ::CloseHandle(held);
            ::CloseHandle(done);
            stage.State();
        };
        std::vector<uint8_t> samples(0x20000);
        const auto fill = [&] { stage.Deliver(true, 0, RandomBytes(rng, 0x20001)); };
        const auto drain = [&] { gShow->Log("Read %u", stage.Sound()->Read(samples.data(), 0x1ffff)); };
        stage.decoder->Open(stage.files[0].get(), 2);
        stage.Play();
        whileBusy(fill); // stays running
        drain();
        fill(); // paused
        whileBusy(drain); // stays paused
        drain();
        stage.State();
    });
}

// ---- What the original does not survive: ours alone ----

namespace {

// Runs `script(stage)` on our side only.
template <class Setup, class Script> void OursAlone(difftest::Context &ctx, Setup setup, Script script)
{
    ++ctx.cases;
    World world;
    gWorld = gShow = &world;
    world.movie.streams = {{MEDIATYPE_Video, FORMAT_VideoInfo, world.movie.width, world.movie.height}};
    world.movie.soundFormat.assign(18, 1);
    world.movie.sound = true;
    setup(world);
    {
        Environment environment(ctx);
        Stage stage(ctx, true, false);
        script(stage);
        stage.End();
    }
    if (world.blocks != 0 || world.strings != 0) ctx.Fail("%d blocks, %d strings left", world.blocks, world.strings);
    for (const auto &object : world.objects)
        if (object->refs != 0) ctx.Fail("%s: %d references left", object->name.c_str(), object->refs);
    gWorld = gShow = nullptr;
}

} // namespace

// DEVIATION(ub-fix) 0xc5dfe0, 0xc5f920, 0xc5e970: DirectShow's detector or splitter, or a frame buffer, cannot be made.
DIFF_TEST(DshowPlayer_Missing, 0xc5dfe0)
{
    for (const CLSID &missing : {__uuidof(MediaDet), CLSID_AviSplitter})
        OursAlone(ctx, [&](World &world) { world.missing = missing; }, [&](Stage &stage) {
            stage.decoder->Open(stage.files[0].get(), 2);
            if (stage.decoder->Play()) ctx.Fail("plays without %08lx", missing.Data1);
            if (stage.decoder->IsPlaying()) ctx.Fail("is playing without %08lx", missing.Data1);
        });
    OursAlone(ctx, [](World &world) { world.buffersLeft = 0; }, [&](Stage &stage) {
        stage.decoder->Open(stage.files[0].get(), 2);
        if (!stage.decoder->Play()) ctx.Fail("does not play");
        stage.Deliver(false, 0, std::vector<uint8_t>(PictureSize(gShow->movie)));
        cIGZBuffer *frame = nullptr;
        if (stage.decoder->GetFrame(&frame) || frame) ctx.Fail("a frame out of nothing");
    });
}

// DEVIATION(ub-fix) 0xc60270: the sound still reads once the graph is gone, its branch paused at the time.
// DEVIATION(ub-fix) 0xc5f6e0: after a Shutdown with pictures waiting the player can be used again.
DIFF_TEST(DshowPlayer_SoundAfterGraph, 0xc5f6e0)
{
    OursAlone(ctx, [](World &) {}, [&](Stage &stage) {
        std::vector<uint8_t> samples(0x20001);
        for (uint32_t round = 0; round < 2; ++round) {
            stage.decoder->Open(stage.files[0].get(), 2);
            if (!stage.decoder->Play()) ctx.Fail("round %u: does not play", round);
            for (uint32_t i = 0; i < 3; ++i) stage.Deliver(false, i, std::vector<uint8_t>(PictureSize(gShow->movie)));
            stage.Deliver(true, 0, samples);
            Buffer target("target");
            target.bounds = {0, 0, 20, 20};
            if (!stage.decoder->DrawFrame(&target)) ctx.Fail("round %u: no picture", round);
            stage.decoder->Shutdown();
            if (stage.Pictures() != 0) ctx.Fail("round %u: pictures left", round);
            const uint32_t read = stage.Sound()->Read(samples.data(), 0x20001);
            if (read != 0x20001) ctx.Fail("round %u: %u bytes read", round, read);
        }
    });
}

// ---- The helpers ----

namespace {

// Runs `act(ours)` against the stand-ins on both sides and compares the logs, and what is left.
template <class Act> void CompareHelper(difftest::Context &ctx, const char *what, uint32_t seed, Act act)
{
    ++ctx.cases;
    std::vector<std::string> text[2];
    for (const bool ours : {false, true}) {
        World world;
        gWorld = gShow = &world;
        {
            Environment environment(ctx);
            act(ours);
        }
        for (const auto &object : world.objects) world.Note(object->name + " " + std::to_string(object->refs));
        world.Log("%d blocks left", world.blocks);
        text[ours] = std::move(world.log);
        gWorld = gShow = nullptr;
    }
    SameLogs(ctx, text[0], text[1], what, seed);
}

IBaseFilter *AsFilter(Filter *filter) { return filter ? reinterpret_cast<IBaseFilter *>(&filter->base) : nullptr; }
Filter *RandomFilter(Rng &rng)
{
    if (Below(rng, 12) == 0) return nullptr;
    auto *const filter = gShow->Make<Filter>("filter");
    filter->saysPins = Below(rng, 8) != 0;
    const GUID kTypes[] = {MEDIATYPE_Video, MEDIATYPE_Audio, MEDIATYPE_Text};
    for (uint32_t pins = Below(rng, 6); pins != 0; --pins) {
        std::vector<GUID> types;
        for (uint32_t count = Below(rng, 4); count != 0; --count) {
            GUID type = kTypes[Below(rng, 3)];
            if (Below(rng, 4) == 0) reinterpret_cast<uint8_t *>(&type)[Below(rng, 16)] ^= 1; // almost it
            types.push_back(type);
        }
        const uint32_t direction = Below(rng, 7);
        Pin *const pin = filter->AddPin(direction == 6 ? std::nullopt : std::optional(static_cast<PIN_DIRECTION>(direction % 2)), types);
        pin->saysTypes = Below(rng, 6) != 0;
    }
    return filter;
}
std::string PinName(IPin *pin) { return NameOf(reinterpret_cast<Face *>(pin)); }

} // namespace

DIFF_TEST(DirectShow_Pins, 0xc61d60)
{
    using GetPin = HRESULT(__cdecl *)(IBaseFilter *, PIN_DIRECTION, int32_t, IPin **);
    using PinAt = IPin *(__thiscall *)(void *, IBaseFilter *, int32_t);
    using PinOfType = IPin *(__thiscall *)(void *, IBaseFilter *, const GUID *);
    for (uint32_t seed : fuzz::Seeds(400, 7000))
        CompareHelper(ctx, "pins", seed, [&](bool ours) {
            Rng rng(seed);
            Filter *const filter = RandomFilter(rng);
            const auto index = static_cast<int32_t>(Below(rng, 4)) - (Below(rng, 10) == 0 ? 2 : 0);
            const auto direction = static_cast<PIN_DIRECTION>(Below(rng, 2));
            IPin *pin = reinterpret_cast<IPin *>(&rng);
            const HRESULT result = (ours ? &dshow::GetPin : ctx.Original<GetPin>(0xc61d60))(AsFilter(filter), direction, index, &pin);
            gShow->Log("%lx %s", result, PinName(pin).c_str());
            if (pin) pin->Release();
            if (ours) {
                gShow->Note(PinName(dshow::InputPin(AsFilter(filter), index).Get()));
                gShow->Note(PinName(dshow::OutputPin(AsFilter(filter), index).Get()));
            } else {
                gShow->Note(PinName(ctx.Original<PinAt>(0xc5ea80)(nullptr, AsFilter(filter), index)));
                gShow->Note(PinName(ctx.Original<PinAt>(0xc5eac0)(nullptr, AsFilter(filter), index)));
            }
            if (!filter) return; // the original asks it unchecked
            for (const GUID &type : {MEDIATYPE_Video, MEDIATYPE_Audio})
                gShow->Note(PinName(ours ? dshow::PinOfType(AsFilter(filter), type).Get()
                                         : ctx.Original<PinOfType>(0xc5eb00)(nullptr, AsFilter(filter), &type)));
        });
}

DIFF_TEST(DirectShow_MediaTypes, 0xc61c50)
{
    using dshow::CMediaType;
    using Construct = CMediaType *(__thiscall *)(void *);
    using Destroy = void(__thiscall *)(void *);
    using SetGuid = void(__thiscall *)(void *, const GUID *);
    using Free = void(__stdcall *)(AM_MEDIA_TYPE &);
    using Delete = void(__stdcall *)(AM_MEDIA_TYPE *);
    for (uint32_t held = 0; held < 4; ++held)
        CompareHelper(ctx, "media types", held, [&](bool ours) {
            const auto note = [](const char *what, const void *type) {
                std::string text = what;
                for (uint32_t i = 0; i < 0x48 / 4; ++i) {
                    const uint32_t word = At<uint32_t>(type, i * 4);
                    text += " " + (i == 0x3c / 4 || i == 0x44 / 4 ? (word ? std::string("some") : "none") : std::to_string(word));
                }
                gShow->Note(text);
            };
            const auto give = [held](AM_MEDIA_TYPE &type) {
                type.cbFormat = (held & 1) != 0 ? 12 : 0;
                type.pbFormat = (held & 1) != 0 ? static_cast<BYTE *>(gShow->Allocate(12)) : nullptr;
                type.pUnk = (held & 2) != 0 ? HeldByType() : nullptr;
            };
            alignas(CMediaType) uint8_t memory[sizeof(CMediaType) + 4];
            std::memset(memory, 0xcd, sizeof memory);
            CMediaType *const type = ours ? ::new (memory) CMediaType : ctx.Original<Construct>(0xc61c50)(memory);
            gShow->Log("%d", static_cast<int>(reinterpret_cast<uint8_t *>(type) - memory));
            note("made", type);
            const GUID guid = MEDIATYPE_Video;
            ours ? type->SetType(&guid) : ctx.Original<SetGuid>(0xc61d50)(type, &guid);
            note("typed", type);
            ours ? type->SetSubtype(&MEDIASUBTYPE_RGB555) : ctx.Original<SetGuid>(0x1f0e70)(type, &MEDIASUBTYPE_RGB555);
            note("subtyped", type);
            give(*type);
            (ours ? &dshow::FreeMediaType : ctx.Original<Free>(0xc61d10))(*type);
            note("freed", type);
            give(*type);
            ours ? type->~CMediaType() : ctx.Original<Destroy>(0xc61c80)(type);
            note("destroyed", type);
            gShow->Log("beyond %08x", At<uint32_t>(memory, sizeof(CMediaType)));

            auto *const allocated = static_cast<AM_MEDIA_TYPE *>(gShow->Allocate(sizeof(AM_MEDIA_TYPE)));
            give(*allocated);
            for (AM_MEDIA_TYPE *gone : {allocated, static_cast<AM_MEDIA_TYPE *>(nullptr)})
                (ours ? &dshow::DeleteMediaType : ctx.Original<Delete>(0xc61cc0))(gone);
        });
}

// The grabbers' callback, as COM sees it.
DIFF_TEST(DshowPlayer_Callback, 0xc5f0a0)
{
    Compare(ctx, "callback", 0, false, [](World &world, Rng &) { world.movie.sound = true; }, [](Stage &stage, Rng &) {
        stage.decoder->Open(stage.files[0].get(), 2);
        stage.Play();
        for (const bool sound : {false, true}) {
            ISampleGrabberCB *const callback = stage.Callback(sound);
            GUID almost = __uuidof(ISampleGrabberCB);
            almost.Data4[7] ^= 1;
            for (const IID &iid : {__uuidof(ISampleGrabberCB), IID(IID_IUnknown), IID(IID_IBaseFilter), almost}) {
                void *out = &stage;
                const HRESULT result = callback->QueryInterface(iid, &out);
                gShow->Log("%lx %s", result, out == callback ? "itself" : out ? "strange" : "none");
            }
            gShow->Log("%lu %lu %lu", callback->AddRef(), callback->Release(), callback->Release());
            gShow->Log("SampleCB %lx", callback->SampleCB(1.5, nullptr));
            gShow->Log("picture %u samples %u bytes %u player %s", At<uint8_t>(callback, 0x10), At<uint32_t>(callback, 8),
                       At<uint32_t>(callback, 0xc), kAnswers[At<const void *>(callback, 4) == gShow->decoder]);
        }
    });
}
