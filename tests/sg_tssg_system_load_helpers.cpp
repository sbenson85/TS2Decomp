// Differential tests for the after-load helpers of nTSSG::cTSSGSystem (src/sg/cTSSGSystemLoad.cpp): ResetScenePartition
// 0x248cd0, RefreshWorldSize 0x254eb0, SendStandardMessage 0x254bd0 and ExecuteCheatCommand 0x24a1e0.
//
// The system object is a zeroed image with only the fields the helpers read set (its managers, the overlays, mScenePartition),
// registered as a range so the out pointer handed to the framework logs as an offset in it. Its managers, the app, its
// view, the world service, the scene and the partitions are wide recording fakes (tests/sg_tssg_wide.h: float slots in
// st0); the framework is an svcfx fake. Cached cells: the app 0x10cc288, the world service 0x10cc298.
// Compared after each run: the event log, the object's references, every fake's reference count and value words.
#include "code_patch.h"
#include "difftest.h"
#include "sg_tssg_wide.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "game/vtable.h"
#include "gz/CommandParser.h"
#include "sg/cTSSGSystem.h"

#include <bit>
#include <cstdint>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace {

using namespace svcfx;
using sgwide::W;
using nTSSG::cTSSGSystem;

constexpr uint32_t kObjectSize = 0x3b8;
constexpr uint32_t kObjectTag = 0x5e000000;
constexpr uint32_t kWorldCell = 0x10cc298;
constexpr uint32_t kCells[] = {kWorldCell, kAppCell};
constexpr char kCellKinds[] = "pp";
enum : uint32_t { evStand = 0x81, evCentre = 0x82 };

constexpr uint32_t kServiceCell = 0x10c9378; // the service object the world getter asks when its cell is empty
enum : unsigned { fFramework = 0, fService };
enum : unsigned {
    wApp = 0,
    wView,
    wWorld,
    wSceneManager,
    wScene,
    wOld,     // the partition there before (mScenePartition)
    wNew,     // the one the framework makes
    wFloor,
    wTerrain,
    wFence,
    wRoof,
    wOverlay0,
    wOverlay1,
    wOverlay2, // the third overlay (not refreshed)
};

alignas(16) uint8_t gObject[kObjectSize];
cTSSGSystem *Ours() { return reinterpret_cast<cTSSGSystem *>(gObject); }
void Put(uint32_t offset, const void *p) { std::memcpy(gObject + offset, &p, 4); }

// ---- the draw ----
struct Draw {
    bool fromApp;
    uint32_t tilesX, tilesY;
    float scale;
    uint32_t sizeX, sizeY, low, high; // the world service's 85, 86, 88, 89
    bool old, made;
    uint32_t answer;                  // the framework's answer (independent of what it writes)
    float overlayHeight;
    bool overlay0, overlay1, overlay2;
    bool noWorld; // the world cell empty at the start (from the app only: the world case reads through it)
};
Draw gD;

uint32_t FrameworkMake(Obj *, uint32_t *args) // framework slot 3 (class, iid, &out)
{
    sgwide::Out(args, 2, gD.made ? P(&W(wNew)) : 0u);
    return gD.answer;
}
uint32_t ServiceGive(Obj *, uint32_t *args) // the service object's slot 5 (id, id, &out): hands out the world fake
{
    sgwide::Out(args, 2, P(&W(wWorld)));
    return 0;
}
uint32_t SetCentre(sgwide::Wide *, uint32_t *args) // the partition's slot 64 (const float *centre)
{
    const auto *centre = reinterpret_cast<const uint32_t *>(uintptr_t(args[0]));
    Ev(evCentre), Ev(centre[0]), Ev(centre[1]), Ev(centre[2]);
    return 0;
}

void Wire()
{
    F(fFramework).Set(3, "ddp", 0u, &FrameworkMake);
    F(fService).Set(5, "ddp", 0u, &ServiceGive);
    W(wApp).Set(6, 0, &W(wView));
    W(wView).SetFloat(50, 0, gD.scale);
    W(wView).Set(52, 0, gD.tilesX);
    W(wView).Set(53, 0, gD.tilesY);
    W(wWorld).Set(85, 0, gD.sizeX);
    W(wWorld).Set(86, 0, gD.sizeY);
    W(wWorld).Set(88, 0, gD.low);
    W(wWorld).Set(89, 0, gD.high);
    W(wWorld).SetFloat(87, 0, gD.overlayHeight);
    W(wSceneManager).Set(17, 0, &W(wScene));
    W(wSceneManager).Set(5, "dd");
    W(wScene).Set(45, "p");
    W(wScene).Set(46, "p");
    W(wOld).Set(77, 0);
    W(wNew).Set(64, "p", 0u, &SetCentre);
    W(wNew).Set(88, "d"); // a float by value: its bits
    W(wFloor).Set(5, "dd");
    W(wTerrain).Set(5, "dd");
    W(wFence).Set(13, "dd");
    W(wRoof).Set(8, "dd");
    for (unsigned w : {wOverlay0, wOverlay1, wOverlay2}) W(w).Set(13, "ddd"); // the height (a float by value: its bits), the size
}

void Start()
{
    std::memset(gObject, 0, sizeof(gObject));
    Put(0x68, &W(wSceneManager));
    Put(0x7c, &W(wFloor));
    Put(0x80, &W(wTerrain));
    Put(0x70, &W(wFence));
    Put(0xb8, &W(wRoof));
    Put(0xc4, gD.overlay0 ? &W(wOverlay0) : nullptr);
    Put(0xc8, gD.overlay1 ? &W(wOverlay1) : nullptr);
    Put(0xcc, gD.overlay2 ? &W(wOverlay2) : nullptr);
    Put(0x104, gD.old ? &W(wOld) : nullptr);
}

Blob Outcome()
{
    Blob b = gEv;
    b.push_back(0xeeee);
    uint32_t ref;
    std::memcpy(&ref, gObject + 0x104, 4);
    b.push_back(Norm(ref));
    for (uint32_t offset = 0; offset < kObjectSize; offset += 4) // nothing else written
        if (offset != 0x104) {
            uint32_t word;
            std::memcpy(&word, gObject + offset, 4);
            b.push_back(word != 0 ? Norm(word) : 0);
        }
    CaptureFakes(b);
    sgwide::CaptureWide(b);
    svcfx::DumpCells(b, kCells, kCellKinds);
    return b;
}

// The cells Compare writes (the world and app caches, the service object), restored when the test's Globals goes.
void RememberCells(Globals &globals)
{
    for (uint32_t cell : {kWorldCell, kAppCell, kServiceCell}) globals.SetWord(cell, 0);
}

template <class Run> void Compare(difftest::Context &ctx, const char *what, uint32_t seed, Run run)
{
    Blob outcome[2];
    for (int side = 0; side < 2; ++side) {
        ResetAll();
        sgwide::ResetWide();
        Wire();
        *GameAddress<void *>(kWorldCell) = gD.noWorld ? nullptr : &W(wWorld);
        *GameAddress<void *>(kServiceCell) = &F(fService);
        *GameAddress<void *>(kAppCell) = &W(wApp);
        Start();
        AddRange(gObject, kObjectSize, kObjectTag);
        ctx.Mark(side ? "ours" : "original");
        run(side == 0);
        outcome[side] = Outcome();
    }
    Same(ctx, outcome[0], outcome[1], what, seed);
}

// Tile counts and scales with rounding boundaries: products at x.5 (1 x 2.5, 3 x 0.5, 5 x 0.5), exact integers (64 x 1,
// 4 x 0.25 x 4), just under / over (0.49999997, 0.50000006), zero, and counts with the high bit set (the unsigned
// conversion's fix-up).
constexpr uint32_t kTiles[] = {0, 1, 3, 5, 4, 64, 100, 255, 0x7fffffffu, 0x80000000u, 0xffffffffu};
const float kScales[] = {0.5f, 2.5f, 1.0f, 0.25f, 12.5f, 10.0f, 0.1f, -1.5f, 0.0f, 0.49999997f, 0.50000006f, 3.0f};
// World sizes and levels: small, zero, negative, wrapping when doubled or quadrupled, beyond float precision.
constexpr uint32_t kSizes[] = {0, 1, 64, 128, 0xffffffffu, 0xfffffff0u, 0x20000000u, 0x40000000u, 0x7fffffffu,
                               0x80000000u, 0x01000001u, 0x00ffffffu};
constexpr uint32_t kLevels[] = {0, 1, 4, 0xffffffffu, 0xfffffffeu, 0x7fffffffu, 0x00555555u};

void DrawCase(std::mt19937 &gen)
{
    gD = Draw{};
    gD.fromApp = gen() % 2;
    gD.tilesX = gen() % 4 ? kTiles[gen() % std::size(kTiles)] : gen();
    gD.tilesY = gen() % 4 ? kTiles[gen() % std::size(kTiles)] : gen();
    gD.scale = kScales[gen() % std::size(kScales)];
    gD.sizeX = gen() % 4 ? kSizes[gen() % std::size(kSizes)] : gen();
    gD.sizeY = gen() % 4 ? kSizes[gen() % std::size(kSizes)] : gen();
    gD.low = kLevels[gen() % std::size(kLevels)];
    gD.high = kLevels[gen() % std::size(kLevels)];
    gD.old = gen() % 2;
    gD.made = gen() % 4 != 0;
    const uint32_t answers[] = {0, 1, 0x100};
    gD.answer = answers[gen() % 3];
    gD.overlayHeight = std::bit_cast<float>(uint32_t(gen()));
    gD.overlay0 = gen() % 3 != 0, gD.overlay1 = gen() % 3 != 0;
    gD.overlay2 = gen() % 2 != 0;
    gD.noWorld = gD.fromApp && gen() % 3 == 0;
}

// ---- the cheat parser (ExecuteCheatCommand) ----
struct Parser {
    void **vtable;
};
void *gVtParser[32];
std::string gRun;
// What the parser throws: nothing, one of the game's exceptions (caught: false), or something else (goes on up).
enum Throw { tNone, tGame, tOther };
Throw gThrow;
struct GameError : cIGZExceptionBase {
    const char *GetText() const override { return "game error"; }
};
uint32_t __fastcall ParserExecute(Parser *, void *, const char *command)
{
    gRun += command;
    gRun += '\n';
    if (gThrow == tGame) throw GameError();
    if (gThrow == tOther) throw 15;
    return 1;
}
// One side's run: the answer, or 2 when an exception came out of it.
template <typename F> int RunCheat(F &&run)
{
    try {
        return run() ? 1 : 0;
    } catch (int) {
        return 2;
    }
}

// ---- the message server (SendStandardMessage) ----
uint32_t gHeld;  // the message the server kept (counted), released after the run
bool gSendThrows;
// Slot 3 (message): logged by content (svcfx::LogMessage), counted and kept, or thrown out of.
uint32_t __fastcall ServerSend(Obj *self, void *, uint32_t message)
{
    Ev(evCall), Ev(self->id), Ev(3), Ev(1);
    LogMessage(message);
    if (message) VirtualCall<uint32_t(__thiscall *)(void *), 1>(reinterpret_cast<void *>(uintptr_t(message)));
    gHeld = message;
    if (gSendThrows) throw 3;
    return 0;
}

} // namespace

// 0x248cd0 ResetScenePartition: from the app (tile counts x scale, rounded at the boundaries) or the world (sizes and
// levels that wrap or lose precision); an old partition or none; the framework making one or not, its answer apart.
DIFF_TEST(sg_tssg_system_reset_scene_partition, 0x248cd0)
{
    AllocatorScope allocator;
    Globals globals;
    RememberCells(globals);
    gFrameworkIndex = fFramework;
    auto original = ctx.Original<void(__thiscall *)(void *, uint32_t)>(0x248cd0);
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 gen(seed * 7919u + 0x248cd0u);
        DrawCase(gen);
        Compare(ctx, "reset_scene_partition", seed, [&](bool useOriginal) {
            if (useOriginal) original(gObject, gD.fromApp);
            else Ours()->cTSSGSystem::ResetScenePartition(gD.fromApp);
        });
    }
}

// 0x254eb0 RefreshWorldSize: the world's size handed on, the level range, the overlays present or not and their
// height (a float from the world service). The partition reset (tested above) is stood in on both sides.
void __fastcall StandPartition(void *self, void *, uint32_t fromApp) { Ev(evStand), Ev(0x248cd0), Ev(Norm(P(self))), Ev(fromApp & 0xff); }
DIFF_TEST(sg_tssg_system_refresh_world_size, 0x254eb0)
{
    AllocatorScope allocator;
    Globals globals;
    RememberCells(globals);
    gFrameworkIndex = fFramework;
    shape::StandIn partition{0x248cd0, &cTSSGSystem::ResetScenePartition, &StandPartition};
    auto original = ctx.Original<void(__thiscall *)(void *, uint32_t, uint32_t)>(0x254eb0);
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 gen(seed * 104729u + 0x254eb0u);
        DrawCase(gen);
        const uint32_t sx = gen(), sy = gen() % 2 ? gen() : 0;
        Compare(ctx, "refresh_world_size", seed, [&](bool useOriginal) {
            if (useOriginal) original(gObject, sx, sy);
            else Ours()->cTSSGSystem::RefreshWorldSize(sx, sy);
        });
    }
}

// 0x254bd0 SendStandardMessage: the message's type and value (zero, all bits, random), its count and contents as the
// server sees them, and the count after the call (the server keeps one: released, the sender's reference is gone); the
// server throwing (the message still released while unwinding).
DIFF_TEST(sg_tssg_system_send_standard_message, 0x254bd0)
{
    AllocatorScope allocator;
    Globals globals;
    globals.SetWord(kMessageServerCell, 0);
    auto original = ctx.Original<void(__cdecl *)(uint32_t, uint32_t)>(0x254bd0);
    for (uint32_t seed = 0; seed < 64; ++seed) {
        std::mt19937 gen(seed * 31337u + 0x254bd0u);
        const uint32_t types[] = {0x122ced69u, 0x322ced70u, 0, 0xffffffffu};
        const uint32_t type = seed < 4 ? types[seed] : gen();
        const uint32_t data = seed % 3 == 0 ? 0 : seed % 3 == 1 ? 0xffffffffu : gen();
        const bool throws = seed % 5 == 4;
        DeclareMessage(type, "d---");
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            F(1).Set(3, 1);
            F(1).table[3] = reinterpret_cast<void *>(&ServerSend);
            *GameAddress<void *>(kMessageServerCell) = &F(1);
            gHeld = 0;
            gSendThrows = throws;
            ctx.Mark(side ? "ours" : "original");
            bool caught = false;
            try {
                side ? nTSSG::SendStandardMessage(type, data) : original(type, data);
            } catch (int) {
                caught = true;
            }
            Blob b = gEv;
            b.push_back(caught);
            if (gHeld) {
                b.push_back(reinterpret_cast<const uint32_t *>(uintptr_t(gHeld))[1]); // the count left: the server's
                VirtualCall<uint32_t(__thiscall *)(void *), 2>(reinterpret_cast<void *>(uintptr_t(gHeld)));
            }
            CaptureFakes(b);
            outcome[side] = b;
        }
        Same(ctx, outcome[0], outcome[1], "send_standard_message", seed);
    }
}

// 0x24a1e0 ExecuteCheatCommand: formats with strings and numbers, commands up to 0x7ff characters (one more would be
// left unterminated: not drawn, the parser would read the stack past it), the parser throwing one of the game's
// exceptions (false), something else (out of the call) or nothing (true).
DIFF_TEST(sg_tssg_system_execute_cheat_command, 0x24a1e0)
{
    auto original = ctx.Original<bool(__cdecl *)(void *, const char *, ...)>(0x24a1e0);
    std::memset(gVtParser, 0, sizeof(gVtParser));
    gVtParser[15] = reinterpret_cast<void *>(&ParserExecute);
    Parser parser{gVtParser};
    std::string longs[4];
    const size_t lengths[] = {0, 1, 0x7f0, 0x7fe};
    for (int i = 0; i < 4; ++i) longs[i].assign(lengths[i], char('a' + i));
    for (int i = 0; i < 4; ++i)
        for (Throw thrown : {tNone, tGame, tOther}) {
            int ran[2];
            std::string run[2];
            for (int side = 0; side < 2; ++side) {
                gRun.clear();
                gThrow = thrown;
                ran[side] = RunCheat([&] {
                    return side ? nTSSG::ExecuteCheatCommand(&parser, "%s", longs[i].c_str())
                                : original(&parser, "%s", longs[i].c_str());
                });
                run[side] = gRun;
            }
            ++ctx.cases;
            if (ran[0] != ran[1] || run[0] != run[1])
                ctx.Fail("ExecuteCheatCommand %%s length %zu throw=%d: original %d (%zu), ours %d (%zu)", lengths[i], int(thrown),
                         ran[0], run[0].size(), ran[1], run[1].size());
        }
    // A command one short of the buffer, through the format (0x7ff characters, the last byte the terminator).
    {
        std::string body(0x7fb, 'z');
        bool ran[2];
        std::string run[2];
        for (int side = 0; side < 2; ++side) {
            gRun.clear();
            gThrow = tNone;
            ran[side] = side ? nTSSG::ExecuteCheatCommand(&parser, "%s %03d", body.c_str(), 7)
                             : original(&parser, "%s %03d", body.c_str(), 7);
            run[side] = gRun;
        }
        ++ctx.cases;
        if (ran[0] != ran[1] || run[0] != run[1] || run[0].size() != 0x800)
            ctx.Fail("ExecuteCheatCommand 0x7ff characters: original %d (%zu), ours %d (%zu)", ran[0], run[0].size(), ran[1],
                     run[1].size());
    }
    // Numbers and several arguments, as the game's hooks format them.
    const char *const formats[] = {"lotLoaded %d", "%u %x %s", "no arguments", "%%literal %c"};
    for (const char *format : formats)
        for (uint32_t value : {0u, 1u, 0x80000000u, 0xffffffffu, 0x41u}) {
            int ran[2];
            std::string run[2];
            for (int side = 0; side < 2; ++side) {
                gRun.clear();
                gThrow = value == 1 ? tGame : value == 0x41u ? tOther : tNone;
                ran[side] = RunCheat([&] {
                    return side ? nTSSG::ExecuteCheatCommand(&parser, format, value, value, "neighborhood")
                                : original(&parser, format, value, value, "neighborhood");
                });
                run[side] = gRun;
            }
            ++ctx.cases;
            if (ran[0] != ran[1] || run[0] != run[1])
                ctx.Fail("ExecuteCheatCommand \"%s\" %08x: original %d \"%s\", ours %d \"%s\"", format, value, ran[0],
                         run[0].c_str(), ran[1], run[1].c_str());
        }
}
