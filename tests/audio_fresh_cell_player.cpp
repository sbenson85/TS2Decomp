// Differential tests for cFreshCellPlayer (lane 261223r; src/audio/cFreshCellPlayer.h): the factory, the constructors and the
// destructor, every slot and the helpers behind them, with the game's sounds and with an external sound system. The fixture:
// tests/audio_fresh_fx.h. The cell players are a loaded cFreshPlayer's (tests/audio_fresh_player.cpp has the player).
//
// RVAs: 0xb0e0f9 (factory) 0xb0e28e 0xb0e23b 0xb0e358 0xb0f013 0xb0f086 0xb0f0c9 0xb0f274 0xb0fa4d 0xb0f947 0xb0e625 0xb0f22b
// 0xb0e3e1 0xb0f144 0xb0f0aa 0xb0f162 0xb0f0e7; helpers 0xb0e587 0xb0e61a 0xb0f63c 0xb0f9f9 0xb0fb0d. SetBlocked is the folded body
// 0x9784e9, called through the vtable.
//
// Narrowings:
// - 0xb0e0f9, 0xb0e28e: a cell player without a player is only made, asked, given settings and released: its volume and its
//   draws go through the player (0xb0fb26, 0xb0e61d). Nothing in the image asks for the class.
// - 0xb0e23b: +0x18, +0x20 and +0x28 start as cleared memory on both sides, which the constructor leaves: Play and SetVolume
//   store them (0xb0f592, 0xb0f53c, 0xb0fb23). The first Play starts the sound at the +0x28 it finds (0xb0f4ff) and sets the
//   volume at once.
// - 0xb0f274: the pitch range stays inside the table of 13 ratios, which 0xb0f5d7 and 0xb0f5e8 index without a check; a
//   sound always answers the 3D face, called at 0xb0f43f without a check.
// - 0xb0f63c: the pitch range stays inside the table of 13 ratios, which 0xb0f6e7 and 0xb0f6f8 index without a check.
// - 0xb0e3e1: called only with a sound or without a cell: the sound is asked at 0xb0e547 without a check. No caller in the
//   image.
#include "audio_fresh_dump.h"

#include <random>
#include <string>

using namespace freshfx;

namespace {

enum Op { opPlay, opUpdate, opStop, opRelease, opVolume, opBlocked, opPlace, opRelative, opPosition, opDistances, opExternal, opCell,
          opQuery, opAddRef, opReleaseRef, opStopRequest, opSoundEnds, opSilent, opSettings, opCellFields, opPlayerVolume, opFails,
          opSystem, opCount };

void Getters(Dump &d, cFreshCellPlayer &p)
{
    d.Add(0x10, CellId(p.GetCell())), d.Add(0x11, p.IsPlaying()), d.Add(0x12, p.IsActive()), d.Add(0x13, p.IsBlocked());
    d.Add(0x14, p.IsRelative()), d.Add(0x15, p.GetPositionX()), d.Add(0x16, p.GetPositionY()), d.Add(0x17, p.GetPositionZ());
}

// One operation; its result.
uint32_t Do(Op op, uint32_t v, cFreshPlayer &player, cFreshCellPlayer &p, const std::vector<cFreshCell *> &cells)
{
    switch (op) {
    case opPlay: return p.Play();
    case opUpdate: p.Update(); return 0;
    case opStop: return p.Stop();
    case opRelease: return p.ReleaseSound();
    case opVolume: {
        // Without a sound the original answers true, else what the sound answers.
        return p.SetVolume(v % 3 ? int32_t(v % 0x500) : int32_t(v));
    }
    case opBlocked: p.SetBlocked(v % 4 == 0); return 0;
    case opPlace:
        if (p.mSound || !p.mCell) p.PlaceByCell(); // without a sound both sides call through null
        return 0;
    case opRelative: return p.SetRelative(v & 1);
    case opPosition: return p.SetPosition(int32_t(v % 2001) - 1000, int32_t(v >> 8) % 501, -int32_t(v >> 4) % 777);
    case opDistances: return p.SetDistances(v, v * 7);
    case opExternal:
        p.SetExternalSoundSystem(v % 3 ? &gExternal[v % 3 - 1] : nullptr, reinterpret_cast<void *>(uintptr_t(v)));
        return 0;
    case opCell: return p.SetCell(cells[v % cells.size()]);
    case opQuery: {
        static const uint32_t kIids[] = {1, fresh::cIFreshCellPlayer::kIid, fresh::cIFreshCell::kIid, 0};
        void *out = nullptr;
        const uint32_t result = p.QueryInterface(kIids[v % 4], &out);
        return result | (out == &p ? 2 : out ? 4 : 8);
    }
    case opAddRef: return p.AddRef();
    case opReleaseRef: return p.mRefCount > 1 ? p.Release() : 0;
    case opStopRequest: p.mStopRequested = v & 1; return 0;
    case opSoundEnds:
        if (!gSounds.empty()) gSounds.back().playing = false;
        return 0;
    case opSilent:
        if (!gSounds.empty()) gSounds.back().volume = 0;
        return 0;
    case opSettings: // the debug settings PlaceByCell reads
        *GameAddress<bool>(0x10fab78) = v & 1;
        *GameAddress<bool>(0x10fab79) = v & 2;
        *GameAddress<uint32_t>(0x10fab7c) = v / 4 % 6;
        return 0;
    case opCellFields: {
        cFreshCell &c = *p.mCell;
        c.mRandomPosition = v & 1;
        c.mPositionX = v & 2 ? cFreshCell::kCentre : int32_t(v >> 8) % 0x401;
        c.mPositionZ = v & 4 ? cFreshCell::kCentre : int32_t(v >> 12) % 0x401;
        c.mLooping = v & 8;
        c.mFadeOutTime = v & 16 ? 0 : v & 0x40 ? 700 : 1;
        c.mFadeInTime = v & 32 ? 0 : v & 0x80 ? 300 : 1;
        return 0;
    }
    case opPlayerVolume: player.mVolume = int32_t(v % 0x401); return 0;
    case opFails: gWorld.soundsFail = v % 4 == 0; gExternal[0].starts = v % 5 != 0; return 0;
    case opSystem: SetSoundSystem(v % 4 != 0); return 0;
    default: return 0;
    }
}

Run RunCellPlayer(uint32_t seed)
{
    std::mt19937 rng(seed);
    Run run;
    cFreshPlayer *const player = NewPlayer();
    gWorld.object = reinterpret_cast<const uint8_t *>(player);
    ScoreText text = RandomScore(rng, true, true);
    while (text.cells.find("tune") == std::string::npos) text = RandomScore(rng, true, true); // at least one cell
    player->UseScore(LoadedScore(text.Text()), cRZString(""));

    std::vector<cFreshCell *> cells;
    std::vector<cFreshCellPlayer *> players;
    for (auto &row : player->mCells)
        for (cFreshCellPlayer *cell : row)
            if (cell) players.push_back(cell), cells.push_back(cell->mCell);
    if (cells.empty()) std::abort();
    cFreshCellPlayer *p = players[rng() % players.size()];

    const auto step = [&](int kind, uint32_t result) {
        Dump d;
        d.Add(1, result);
        Getters(d, *p);
        d.CellPlayer(*p);
        d.Cell(*p->mCell);
        d.Random(*player->mRandom);
        d.Fakes();
        run.Step(kind, d);
    };
    step(-1, 0);
    // Playing, updating and stopping are drawn more often than the rest.
    static const Op kOften[] = {opPlay, opPlay, opUpdate, opUpdate, opUpdate, opStop, opSoundEnds, opSilent};
    const bool withExternal = seed % 2;
    for (int i = 0; i < 60; ++i) {
        Op op = rng() % 2 ? kOften[rng() % 8] : Op(rng() % opCount);
        const uint32_t value = rng();
        if (op == opExternal && !withExternal) op = opPlay;
        step(op, Do(op, value, *player, *p, cells));
    }
    player->Unload();
    Dump end;
    end.Fakes();
    run.Step(100, end);
    delete player;
    return run;
}

// The factory's cell player: without a player it is only made, asked and released.
Run RunLone(uint32_t seed)
{
    Run run;
    auto *const p = static_cast<cFreshCellPlayer *>(Make(0xb0e0f9, &cFreshCellPlayer::Create));
    Dump made;
    Getters(made, *p);
    made.CellPlayer(*p);
    run.Step(0, made);
    p->SetExternalSoundSystem(&gExternal[seed % 2], &gWorld);
    p->SetPosition(1, 2, 3);
    if (seed % 3 == 0) {
        void *sound;
        MakeSound(&sound);
        p->mSound = static_cast<cIGZSnd *>(sound);
    }
    Dump last;
    last.Add(1, p->AddRef());
    if (seed % 2) last.Add(2, p->AddRef()), last.Add(3, p->Release());
    last.CellPlayer(*p);
    last.Add(4, p->Release()); // deletes it: the external system and the sound are released
    last.Fakes();
    run.Step(1, last);
    return run;
}

} // namespace

DIFF_TEST(FreshCellPlayer_Run, 0xb0f274)
{
    Environment environment(ctx);
    for (uint32_t seed = 1; seed <= 4000 && ctx.failures.empty(); ++seed) {
        ++ctx.cases;
        environment.Begin(false, seed);
        const Run original = RunCellPlayer(seed);
        environment.Begin(true, seed);
        Same(ctx, original, RunCellPlayer(seed), seed);
    }
}

DIFF_TEST(FreshCellPlayer_Factory, 0xb0e28e)
{
    Environment environment(ctx);
    for (uint32_t seed = 1; seed <= 12 && ctx.failures.empty(); ++seed) {
        ++ctx.cases;
        environment.Begin(false, seed);
        const Run original = RunLone(seed);
        environment.Begin(true, seed);
        Same(ctx, original, RunLone(seed), seed);
    }
}
