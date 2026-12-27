// Differential tests for cFreshPlayer (lane 261223r; src/audio/cFreshPlayer.h): the factory, the constructor and the
// destructor, every slot of both faces, and the helpers behind them. The fixture: tests/audio_fresh_fx.h.
//
// A run makes a player, loads a random score one of the five ways, and then draws operations: the slots, the clock going on
// with an update, the fade's timer, sounds that end. After each, the result, the calls that reached the fakes and the whole
// state (the player, its score and cells, its cell players, the statics) are compared.
//
// RVAs: 0xb0e133 (factory) 0xb0fb52 0xb0fd2a 0xb0fd7c 0xb10f4a 0xb10f72 0xb1070f 0xb1096e 0xb10aab 0xb106f0 0xb113b0 0xb10c27
// 0xb1145d 0xb111d5 0xb0ff72 0xb112f8 0xb1127f 0xb11372 0xb11131 0xb1116e 0xb110bb 0xb10626 0xb1064f 0xb10619 0xb1063a
// 0xb1006d 0xb10f94 0xb11091 0xb110d0 0xb110eb 0xb11106 0xb11042 0xb10fec 0xb110a3 0xb10633 0xb1106f 0xb1089e 0xb107fe
// 0xb10922 0xb10c0d 0xb1148e 0xb1120f 0xb105fe 0xb11149 0xb106f6 0xb1115e 0xb11121 0xb11a26 0xb0ff3e 0xb114e5 0xb10081
// 0xb102e1 0xb115b9 0xb115fb 0xb10d06 0xb10ae7 0xb10b55 0xb10b9f 0xb11387 0xb10678 0xb10664 0xb11657; helpers 0xb10061
// 0xb10ea4 0xb0fda1 0xb106db 0xb11a39 0xb0fdc3. The adjustor thunks, called on the second face: QueryInterface
// 0xb10f6a, Release 0xb10f8c.
//
// Narrowings:
// - 0xb0e133, 0xb0fb52: +0x50 and +0x40ac start as cleared memory on both sides, which the constructor leaves: CountWindow
//   and FadeVolume store them (0xb11a4f, 0xb0ffb9) before they are read.
// - 0xb11657: updated only with a score: the voices are worked out through it (0xb11669, 0xb11676) before mLoaded is looked
//   at (0xb11681). Play registers a player for updates only when it is loaded (0xb10c37).
// - 0xb1064f, 0xb1063a, 0xb10664, 0xb10678, 0xb10ae7, 0xb10b55, 0xb10b9f, 0xb10f94, 0xb10081, 0xb102e1, 0xb10d06, 0xb11a39:
//   only with a score, which they read without a check (0xb1064f, 0xb1063a, 0xb10664, 0xb10680; the others through them and
//   at 0xb10d8c, 0xb11a91).
// - 0xb1070f, 0xb10aab, 0xb1089e, 0xb107fe, 0xb10922: a loaded player is loaded again only after Unload, as the new score is
//   written over the old one (0xb107aa) and Prepare keeps the old cell players.
// - 0xb102e1: scores with empty places are left out: the player of each place is called at 0xb10348 without a check, so a
//   score with both crashes the original. The row and column are compared only when the answer is true: the original counts
//   its loops in them (0xb1031e, 0xb1032f).
// - 0xb10d06: a score with empty places has no conflicts: the player of the other place is called at 0xb10e16 without a
//   check, so a score with both crashes the original.
// - 0xb11a39: groups 0 to 31 only: 0xb11aa9 marks a group in 32 bytes of stack, so a higher one damages the original's own
//   frame.
#include "audio_fresh_dump.h"

#include "free_recorder.h"

#include <random>
#include <string>

using namespace freshfx;

namespace {

enum Op {
    opPlay, opPlayAt, opStop, opStopNow, opVolume, opFade, opEndFade, opTimer, opRow, opColumn, opThird, opIntensity, opTempo,
    opHold, opSeed, opRelative, opDistances, opGridColumn, opGridRow, opGridOn, opGridPlace, opKey, opExternal, opRadii,
    opSuspend, op4098, op6c, opInWindow, opToStart, opToStop, opStopCell, opToggle, opRate, opBlock, opCellChance, opQuery,
    opAddRef, opReleaseRef, opSoundsEnd, opFails, opBeats, opLongTime, opUnload, opLock, opPrepare,
    opBlockIdle, opSystem, opUpdate, opCount
};

int32_t Signed(uint32_t v, int32_t low, int32_t high) { return low + int32_t(v % uint32_t(high - low + 1)); }

struct Case {
    std::mt19937 rng;
    cFreshPlayer *player = nullptr;
    bool hasGaps = false; // some places of the score have no cell
    std::string path;     // the score's file

    explicit Case(uint32_t seed) : rng(seed) {}

    std::string Text()
    {
        hasGaps = rng() % 3 == 0;
        ScoreText text = RandomScore(rng, hasGaps, !hasGaps);
        if (hasGaps) text.wholeWindows = 0;
        return text.Text();
    }
    // One of the five ways; the result.
    uint32_t Load(int way)
    {
        const std::string text = Text();
        switch (way) {
        case 0: {
            gWorld.resource = rng() % 9 ? text : "";
            gWorld.position = 0;
            gWorld.hasResources = rng() % 9 != 0;
            gWorld.hasSegment = rng() % 9 != 0;
            gWorld.hasRecord = rng() % 9 != 0;
            gWorld.hasSerial = rng() % 9 != 0;
            const uint32_t group = rng();
            return player->LoadResource({0x2026960b, group, group * 3, group * 5});
        }
        case 1: path = SandboxFile("score.txt", text); return player->LoadFile(cRZString(path.c_str()), 17);
        case 2: path = SandboxFile("score.txt", text); return player->LoadPath(cRZString(path.c_str()));
        case 3: {
            path = SandboxFile("score.txt", text);
            const size_t name = path.size() - 9;
            return player->LoadFromDirectory(cRZString(path.substr(0, name).c_str()), cRZString(path.substr(name).c_str()));
        }
        default: return player->UseScore(LoadedScore(text), cRZString(rng() % 2 ? "some/directory/" : ""));
        }
    }
    // A place whose cell player there is; false when the score has none.
    bool FindCell(int32_t &row, int32_t &column)
    {
        for (int i = 0; i < 30; ++i) {
            row = int32_t(rng() % uint32_t(player->mScore->mRows));
            column = int32_t(rng() % uint32_t(player->mScore->mColumns));
            if (player->mCells[row][column]) return true;
        }
        return false;
    }

    uint32_t Do(Op op, Dump &d)
    {
        cFreshPlayer &p = *player;
        const uint32_t v = rng();
        int32_t row = -7, column = -7;
        switch (op) {
        case opPlay: return p.Play();
        case opPlayAt: return p.PlayAtVolume(Signed(v, 0, 0x400));
        case opStop: return p.Stop();
        case opStopNow: return p.StopNow();
        case opVolume: return p.SetVolume(Signed(v, 0, 0x400));
        case opFade: {
            // Half of the time the last step ends exactly at the volume asked for.
            const int32_t volume = v & 2 ? p.mVolume + 20 * Signed(v >> 8, -40, 40) : Signed(v >> 8, -200, 0x480);
            return p.FadeVolume(Signed(v, 0, 9000), volume, v & 1);
        }
        case opEndFade: p.EndFade(); return 0;
        case opTimer:
            for (uint32_t i = v % 30; i > 0 && gPending.callback; --i) gPending.callback(gPending.data);
            return 0;
        case opRow: return p.SetRowSlider(Signed(v, -100, 1100));
        case opColumn: return p.SetColumnSlider(Signed(v, -100, 1100));
        case opThird: return p.SetUnidentifiedThirdSlider(int32_t(v));
        case opIntensity: return p.SetIntensity(v % 5 ? Signed(v, 1, 200) : 0);
        case opTempo: return p.SetTempo(v % 5 ? Signed(v, 30, 400) : v % 2 ? p.mTempo : 0);
        case opHold: return p.SetHold(v % 4 == 0);
        case opSeed: return p.SetSeed(v % 1000);
        case opRelative: return p.SetRelative(v & 1);
        case opDistances: return p.SetDistances(v, v * 3);
        case opGridColumn: return p.SetGridLastColumn(v % 5);
        case opGridRow: return p.SetGridLastRow(v % 5);
        case opGridOn: return p.SetGridPointEnabled(v % 4, v / 4 % 4, v & 0x100);
        case opGridPlace: return p.SetGridPointPosition(v % 4, v / 4 % 4, int32_t(v % 777), int32_t(v % 333), -int32_t(v % 555));
        case opKey: {
            p.SetResourceKey({v, v + 1, v + 2, v + 3});
            d.Key(*p.GetResourceKey());
            return P(p.GetResourceKey()) - P(&p);
        }
        case opExternal:
            p.SetExternalSoundSystem(v % 3 ? &gExternal[v % 3 - 1] : nullptr, reinterpret_cast<void *>(uintptr_t(v)));
            return 0;
        case opRadii: return p.SetRadii(Signed(v, 0, 3), Signed(v >> 8, 0, 3));
        case opSuspend: p.SetSuspended(v % 4 == 0); return 0;
        case op4098: p.SetUnidentified4098(int32_t(v)); return p.UnidentifiedSlot44(v);
        case op6c: p.SetUnidentified6c(int32_t(v), int32_t(v * 3)); return 0;
        case opInWindow: return p.IsInWindow(Signed(v, 0, 6), Signed(v >> 8, 0, 6));
        case opToStart: {
            const bool found = p.ChooseCellToStart(&row, &column, int32_t(v % 4));
            d.Add(2, row), d.Add(3, column);
            return found;
        }
        case opToStop: {
            if (hasGaps) return 0;
            const bool found = p.ChooseCellToStop(&row, &column);
            if (found) d.Add(2, row), d.Add(3, column);
            return found;
        }
        case opStopCell:
            if (FindCell(row, column)) p.StopCell(row, column);
            return 0;
        case opToggle: return FindCell(row, column) ? p.ToggleCell(row, column) : 0;
        case opRate: {
            if (!FindCell(row, column)) return 0;
            if (v / 8 % 4 == 0) p.mCellsInWindow = 0; // SetRadii leaves the count of the old window
            return uint32_t(p.RateCell(row, column, v & 4 ? p.mScore->mCells[row][column]->mGroup : int32_t(v % 4)));
        }
        case opBlock:
            if (FindCell(row, column)) p.GetCellPlayer(row, column, v)->SetBlocked(v % 3 == 0);
            return 0;
        case opCellChance:
            if (FindCell(row, column)) p.mScore->mCells[row][column]->mChance = v & 0x100 ? cFreshCell::kAlways : Signed(v, -1, 21);
            return 0;
        case opQuery: {
            static const uint32_t kIids[] = {1, fresh::cIFreshPlayer::kIid, cIGZSndUpdateTarget::kIid};
            void *out = nullptr;
            const uint32_t iid = kIids[v % 3];
            const uint32_t result = v % 2 ? p.QueryInterface(iid, &out)
                                          : static_cast<cIGZSndUpdateTarget *>(&p)->QueryInterface(iid, &out);
            return result | (out ? P(out) - P(&p) + 0x10 : 0);
        }
        case opAddRef: return v % 2 ? p.AddRef() : static_cast<cIGZSndUpdateTarget *>(&p)->AddRef();
        case opReleaseRef:
            if (p.mRefCount < 2) return 0;
            return v % 2 ? p.Release() : static_cast<cIGZSndUpdateTarget *>(&p)->Release();
        case opSoundsEnd:
            for (Sound &sound : gSounds) {
                if (rng() % 3 == 0) sound.playing = false;
                if (rng() % 3 == 0) sound.volume = 0;
            }
            return 0;
        case opFails: gWorld.soundsFail = v % 3 == 0; return 0;
        case opBeats: gWorld.now += v % 9000; p.Update(v); return 0;
        case opLongTime: gWorld.now += 86400000u - 3 + v % 8; p.Update(v); return 0;
        case opUnload: {
            const uint32_t result = p.Unload();
            d.Player(p);
            return result * 16 + Load(int(rng() % 5));
        }
        case opLock: gWorld.lockHeld = v % 3 == 0; return 0;
        case opPrepare: return p.Prepare(); // a second time: nothing happens
        case opBlockIdle:
            for (auto &cells : p.mCells)
                for (cFreshCellPlayer *cell : cells)
                    if (cell && !cell->IsActive()) cell->SetBlocked(v % 3 != 0);
            return 0;
        case opSystem: SetSoundSystem(v % 4 != 0); return 0;
        default: gWorld.now += v % 600; p.Update(v); return 0;
        }
    }
    void Getters(Dump &d)
    {
        cFreshPlayer &p = *player;
        d.Add(0x10, p.IsPlaying()), d.Add(0x11, p.GetRow()), d.Add(0x12, p.GetColumn());
        d.Add(0x13, p.GetUnidentifiedThirdSlider()), d.Add(0x14, p.GetFirstRow()), d.Add(0x15, p.GetFirstColumn());
        d.Add(0x16, p.GetUnidentified30()), d.Add(0x17, p.UnidentifiedSlot62());
        int32_t rowRadius = 0, columnRadius = 0;
        d.Add(0x18, p.GetRadii(&rowRadius, &columnRadius)), d.Add(0x19, rowRadius), d.Add(0x1a, columnRadius);
        cRZString directory("before");
        d.Add(0x1b, p.GetDirectory(directory)), d.Add(0x1c, Hash(directory.mString));
        d.Add(0x1d, P(p.GetScore(3)) == P(p.mScore));
        if (!p.mScore) return;
        d.Add(0x20, p.GetLastRow()), d.Add(0x21, p.GetLastColumn()), d.Add(0x22, p.GetTargetVoices()), d.Add(0x23, p.GetMaxVoices());
        d.Add(0x24, p.CountActiveCells()), d.Add(0x25, p.CountStoppingCells()), d.Add(0x26, p.CountPlayingCells());
    }
};

// Loading and playing for a while with everything at rest, for the runs that are to reach a state.
Run RunPlayer(uint32_t seed)
{
    Case c(seed);
    Run run;
    c.player = NewPlayer();
    gWorld.object = reinterpret_cast<const uint8_t *>(c.player);
    const auto step = [&](int kind, uint32_t result, Dump &&d) {
        d.Add(1, result);
        c.Getters(d);
        d.Player(*c.player);
        d.Fakes();
        run.Step(kind, d);
    };
    step(-1, 0, Dump{});
    c.player->AddRef();
    const uint32_t loaded = c.Load(int(seed % 5));
    step(-2, loaded, Dump{});
    // Cells that nearly always start, in groups: one that is stopped has its successor looked for up to three times.
    if (c.player->mLoaded && seed % 6 == 1 && !c.hasGaps) {
        c.player->mScore->mWholeWindows = 1;
        for (auto &row : c.player->mScore->mCells)
            for (cFreshCell *cell : row)
                if (cell) cell->mChance = 19, cell->mGroup = 1 + int32_t(c.rng() % 3);
    }

    static const Op kOften[] = {opUpdate, opUpdate, opBeats, opBeats, opSoundsEnd, opTimer, opPlay, opRow, opColumn};
    for (int i = 0; i < 70; ++i) {
        const Op op = c.rng() % 3 ? kOften[c.rng() % 9] : Op(c.rng() % opCount);
        // A score is needed by the slots that work the window out, and by an update.
        if (!c.player->mLoaded && op != opUnload && op != opQuery && op != opPlay && op != opStop && op != opVolume
            && op != opFade && op != opEndFade && op != opRow && op != opColumn && op != opHold && op != opTempo
            && op != opIntensity && op != opThird && op != opStopNow && op != opPlayAt)
            continue;
        Dump d;
        const uint32_t result = c.Do(op, d);
        step(int(op), result, std::move(d));
    }
    // The last reference: everything is stopped, released and freed.
    while (c.player->mRefCount > 1) c.player->Release();
    gWorld.lockHeld = false;
    Dump end;
    end.Add(1, c.player->Release());
    end.Fakes();
    run.Step(100, end);
    return run;
}

// What a player leaves allocated: a score that was read, played without whole windows (choosing a cell to stop leaks two
// lists in the original), and freed with the player.
long long PlayerLeftOver(uint32_t seed)
{
    const difftest::AllocationCounter blocks;
    {
        Case c(seed);
        c.player = NewPlayer();
        gWorld.object = reinterpret_cast<const uint8_t *>(c.player);
        c.player->AddRef();
        c.player->UseScore(LoadedScore(c.Text()), cRZString("a directory that is longer than the string's own buffer"));
        c.player->mScore->mWholeWindows = 0;
        c.player->Play();
        for (int i = 0; i < 12; ++i) {
            gWorld.now += 700;
            c.player->Update(0);
        }
        c.player->FadeVolume(500, 0, true);
        c.player->Release();
    }
    gLog = Words();
    gSounds.clear();
    gSounds.shrink_to_fit();
    return blocks.Blocks();
}

} // namespace

DIFF_TEST(FreshPlayer_Run, 0xb11657)
{
    Environment environment(ctx);
    const WideFileFunctions files;
    for (uint32_t seed = 1; seed <= 700 && ctx.failures.empty(); ++seed) {
        ++ctx.cases;
        environment.Begin(false, seed);
        const Run original = RunPlayer(seed);
        environment.Begin(true, seed);
        Same(ctx, original, RunPlayer(seed), seed);
    }
}

DIFF_TEST(FreshPlayer_Frees, 0xb113b0)
{
    Environment environment(ctx);
    for (uint32_t seed = 1; seed <= 40 && ctx.failures.empty(); ++seed) {
        ++ctx.cases;
        long long left[2];
        for (int side = 0; side < 2; ++side) {
            environment.Begin(side == 1, seed);
            left[side] = PlayerLeftOver(seed);
        }
        if (left[0] != left[1]) ctx.Fail("seed %u: left over %lld, ours %lld", seed, left[0], left[1]);
    }
}
