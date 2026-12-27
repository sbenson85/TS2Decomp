// Differential tests for cFreshDimensionPlayer (lane 261223r; src/audio/cFreshDimensionPlayer.h): the factory, the
// constructor and the destructor, and every slot of the three faces. The fixture: tests/audio_fresh_fx.h. The COM object
// answers the class of the players it loads (0x3c1cf59e) with the side's own cFreshPlayer.
//
// RVAs: 0xb0e10f (factory) 0xb11e9a 0xb12091 0xb1211f 0xb1245e 0xb124bf 0xb12649 0xb127f4 0xb122e3 0xb1261f 0xb122ea 0xb12303
// 0xb122ad 0xb12405 0xb1284b 0xb12730 0xb1228d 0xb127af 0xb1276a 0xb12806 0xb1262f 0xb125c2 0xb124e6 0xb1259b 0xb125d4
// 0xb125ef 0xb12607 0xb12571 0xb12533 0xb125aa 0xb122a6 0xb12878; helpers 0xb129ca 0xb12b42 0xb12144. The adjustor thunks,
// called on the second and third faces: QueryInterface 0xb124af 0xb124b7, Release 0xb124d6 0xb124de. Folded bodies, called
// through the vtables: GetCellPlayer 0x18a5c0, GetUnidentifiedThirdSlider 0x1dff80, GetColumn 0x5ccb00, GetRow 0x6f6dd0.
//
// Narrowings:
// - 0xb0e10f, 0xb11e9a: +0xf0 and +0xf4 start as cleared memory on both sides, which the constructor leaves: Play stores
//   them (0xb12446, 0xb1244c).
// - 0xb12405, 0xb1284b: only after Prepare found the sound system, which is called at 0xb12428 and 0xb12869 without a check.
// - 0xb12303, 0xb12091, 0xb1211f: every score gets the same reference count after a load, and an id is loaded once: the
//   original counts the score (0xb123a2), so the release at the end (0xb120da) deletes it a second time, after its player
//   did.
#include "audio_fresh_dump.h"

#include <random>
#include <string>

using namespace freshfx;

namespace {

enum Op {
    opEnable, opPlay, opStop, opVolume, opFade, opRow, opColumn, opThird, opIntensity, opHold, opSeed, opRelative, opDistances,
    opGridColumn, opGridRow, opGridOn, opGridPlace, opKey, op134, op15c, opQuery, opAddRef, opReleaseRef, opSoundsEnd, opBusy,
    opLoad, opFixed, opPrepare, opChance, opManyLoops, opUpdate, opCount
};

struct Case {
    std::mt19937 rng;
    cFreshDimensionPlayer *player = nullptr;
    size_t loads = 0, mostLoads = 4;

    explicit Case(uint32_t seed) : rng(seed) {}

    // Loads a score under the next id (0 is one of them); sometimes there is no player, or one that cannot read the file.
    uint32_t Load()
    {
        static const uint32_t kIds[] = {3, 0, 0xfffffffb, 8, 20, 21, 22, 23};
        if (loads == mostLoads) return 0;
        const std::string path = SandboxFile("score.txt", RandomScore(rng, rng() % 2, false).Text());
        gClassAnswer = rng() % 8 == 0 ? kNoPlayer : rng() % 8 == 0 ? kBadPlayer : kPlayer;
        const size_t made = gMadePlayers.size();
        const uint32_t result = player->LoadFile(cRZString(path.c_str()), kIds[loads]);
        if (made != gMadePlayers.size()) {
            ++loads;
            // The original's map counts the score (0xb123a2), ours does not. Both get the same count here, high enough that
            // the original's map does not delete the score its player deletes.
            uint32_t &references = gMadePlayers.back()->mScore->mRefCount;
            if (references != (gWorld.ours ? 0u : 1u)) gContext->Fail("the score has %u references", references);
            references = 2;
        }
        return result;
    }

    uint32_t Do(Op op, Dump &d)
    {
        cFreshDimensionPlayer &p = *player;
        fresh::cIFreshPlayer &face = p;
        const uint32_t v = rng();
        static const uint32_t kIds[] = {3, 0, 0xfffffffb, 8, 3, 8, 0xfffffffb, 77};
        const uint32_t id = kIds[v % 8];
        switch (op) {
        case opEnable: return p.SetPlayerEnabled(id, v / 8 % 4 != 0);
        case opPlay: return face.Play();
        case opStop: return face.Stop();
        case opVolume: return face.SetVolume(v % 5 ? int32_t(v % 0x401) : 0);
        case opFade: return face.FadeVolume(int32_t(v), int32_t(v), v & 1);
        case opRow: return face.SetRowSlider(int32_t(v % 1001));
        case opColumn: return face.SetColumnSlider(int32_t(v % 1001));
        case opThird: return face.SetUnidentifiedThirdSlider(int32_t(v));
        case opIntensity: return face.SetIntensity(int32_t(v));
        case opHold: return face.SetHold(v & 1);
        case opSeed: return face.SetSeed(v);
        case opRelative: return face.SetRelative(v & 1);
        case opDistances: return face.SetDistances(v, v * 3);
        case opGridColumn: return face.SetGridLastColumn(v % 5);
        case opGridRow: return face.SetGridLastRow(v % 5);
        case opGridOn: return face.SetGridPointEnabled(v % 4, v / 4 % 4, v & 0x100);
        case opGridPlace: return face.SetGridPointPosition(v % 4, v / 4 % 4, int32_t(v % 777), int32_t(v % 333), -int32_t(v % 555));
        case opKey:
            face.SetResourceKey({v, v + 1, v + 2, v + 3});
            return P(face.GetResourceKey()) - P(&p);
        case op134: return p.SetUnidentified134(int32_t(v));
        case op15c: p.SetUnidentified15c(v & 1); return 0;
        case opQuery: {
            static const uint32_t kIids[] = {1, fresh::cIFreshDimensionPlayer::kIid, fresh::cIFreshPlayer::kIid, 0};
            void *out = nullptr;
            const uint32_t iid = kIids[v % 4];
            const uint32_t result = v / 4 % 3 == 0 ? p.QueryInterface(iid, &out)
                                    : v / 4 % 3 == 1 ? face.QueryInterface(iid, &out)
                                                     : static_cast<cIGZSndUpdateTarget &>(p).QueryInterface(iid, &out);
            return result | (out ? P(out) - P(&p) + 0x10 : 0);
        }
        case opAddRef:
            return v % 3 == 0 ? p.AddRef() : v % 3 == 1 ? face.AddRef() : static_cast<cIGZSndUpdateTarget &>(p).AddRef();
        case opReleaseRef:
            if (p.mRefCount < 2) return 0;
            return v % 3 == 0 ? p.Release() : v % 3 == 1 ? face.Release() : static_cast<cIGZSndUpdateTarget &>(p).Release();
        case opSoundsEnd:
            for (Sound &sound : gSounds) {
                if (rng() % 2) sound.playing = false;
                if (rng() % 2) sound.volume = 0;
            }
            return 0;
        case opBusy: gWorld.systemBusy = v % 3 == 0; return 0;
        case opLoad: return Load();
        case opFixed: // the slots with a constant answer
            d.Add(2, face.LoadResource({v, v, v, v})), d.Add(3, face.Unload()), d.Add(4, face.SetTempo(int32_t(v)));
            d.Add(5, face.GetFirstRow()), d.Add(6, face.GetLastRow()), d.Add(7, face.GetFirstColumn());
            d.Add(8, face.GetLastColumn()), d.Add(9, P(face.GetCellPlayer(1, 2, 3)));
            face.SetExternalSoundSystem(&gExternal[0], &rng);
            return P(p.AsPlayer()) - P(&p);
        case opPrepare: return face.Prepare();
        case opChance: // what the player collected before is then out of date
            for (cFreshPlayer *made : gMadePlayers)
                for (auto &cells : made->mScore->mCells)
                    for (cFreshCell *cell : cells)
                        if (cell) cell->mChance = int32_t(rng() % 21);
            return 0;
        case opManyLoops: { // cells that go on, until no more are started
            for (cFreshPlayer *made : gMadePlayers)
                for (auto &cells : made->mScore->mCells)
                    for (cFreshCell *cell : cells)
                        if (cell) cell->mLooping = true, cell->mLoopBeats = 40;
            face.SetVolume(0x300);
            p.SetPlayerEnabled(id, true);
            face.Play();
            for (int i = 0; i < 7; ++i) {
                gWorld.now += 7001;
                p.Update(v);
            }
            return uint32_t(p.mStarted.size());
        }
        default:
            gWorld.now += v % 5 ? v % 900 : 2000 + v / 5 % 5 * 1000 + v / 25 % 2; // both sides of the seconds between two cells
            p.Update(v);
            return 0;
        }
    }
    void Getters(Dump &d)
    {
        fresh::cIFreshPlayer &face = *player;
        d.Add(0x10, face.IsPlaying()), d.Add(0x11, face.GetRow()), d.Add(0x12, face.GetColumn());
        d.Add(0x13, face.GetUnidentifiedThirdSlider()), d.Add(0x14, player->GetUnidentified134());
        for (uint32_t id : {3u, 0u, 0xfffffffbu, 8u, 77u}) {
            const fresh::cIFreshScore *const score = face.GetScore(id);
            uint32_t whose = score ? 0xbad5c0 : 0;
            for (size_t i = 0; i < gMadePlayers.size(); ++i)
                if (score && score == gMadePlayers[i]->mScore) whose = uint32_t(i + 1);
            d.Add(0x15, whose);
        }
    }
};

Run RunDimension(uint32_t seed)
{
    Case c(seed);
    Run run;
    c.player = NewDimensionPlayer();
    gWorld.object = reinterpret_cast<const uint8_t *>(c.player);
    const auto step = [&](int kind, uint32_t result, Dump &&d) {
        d.Add(1, result);
        c.Getters(d);
        d.DimensionPlayer(*c.player);
        for (const cFreshPlayer *made : gMadePlayers) d.Player(*made);
        d.Fakes();
        run.Step(kind, d);
    };
    step(-1, 0, Dump{});
    c.player->AddRef();
    if (seed % 3 == 0) {
        SetSoundSystem(false);
        step(-4, static_cast<fresh::cIFreshPlayer *>(c.player)->Prepare(), Dump{});
        SetSoundSystem(true);
    }
    // Without the sound system neither side can play (0xb12412 calls through it); updates work without it.
    if (seed % 4 == 0) {
        Dump d;
        const uint32_t result = c.Do(opEnable, d);
        step(-3, result, std::move(d));
        for (int i = 0; i < 3; ++i) c.player->Update(0);
    }
    step(-2, static_cast<fresh::cIFreshPlayer *>(c.player)->Prepare(), Dump{});

    // Six players and more: the time between two cells is at its shortest.
    if (seed % 8 == 1) {
        c.mostLoads = 8;
        while (c.loads < 8) c.Load();
        for (uint32_t id : {3u, 0xfffffffbu, 8u, 20u, 21u, 22u, 23u}) c.player->SetPlayerEnabled(id, true);
        step(-5, 0, Dump{});
    }

    static const Op kOften[] = {opUpdate, opUpdate, opUpdate, opUpdate, opEnable, opEnable, opSoundsEnd, opPlay, opVolume, opLoad};
    for (int i = 0; i < 70; ++i) {
        const Op op = c.rng() % 3 ? kOften[c.rng() % 10] : Op(c.rng() % opCount);
        Dump d;
        const uint32_t result = c.Do(op, d);
        step(int(op), result, std::move(d));
    }
    while (c.player->mRefCount > 1) c.player->Release();
    Dump end;
    end.Add(1, c.player->Release()); // the last one: the players go with it, and their sounds
    end.Fakes();
    run.Step(100, end);
    return run;
}

} // namespace

DIFF_TEST(FreshDimensionPlayer_Run, 0xb12878)
{
    Environment environment(ctx);
    const WideFileFunctions files;
    for (uint32_t seed = 1; seed <= 500 && ctx.failures.empty(); ++seed) {
        ++ctx.cases;
        environment.Begin(false, seed);
        const Run original = RunDimension(seed);
        environment.Begin(true, seed);
        Same(ctx, original, RunDimension(seed), seed);
    }
}
