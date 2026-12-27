// Differential tests for cFreshCell and cFreshScore (lane 261223r; src/audio/cFreshCell.h, src/audio/cFreshScore.h): the
// factories, constructors and destructors, every slot, and the reader of a score's text. The fixture: tests/audio_fresh_fx.h.
//
// RVAs: cFreshCell 0xb0e0e3 (factory) 0xb0e1d5 0xb0e33d 0xb0efe1 0xb0f062 0xb0e616 0xb0f1ef 0xb0f121 0xb0f21c 0xb0f265
// 0xb0f186 0xb0f195 0xb0f256 0xb0f177 0xb0f103 0xb0f112 0xb0f1fe 0xb0f1a4 0xb0f0d8 0xb0f153 0xb0f1b3 0xb0f1e0 0xb0f1d1
// 0xb0f1c2 0xb0f135 0xb0f20d; cFreshScore 0xb0e157 (factory) 0xb0e2d8 0xb0e375 0xb0e3bc 0xb0f045 0x72c480 0xb0e602 0xb0e63e
// 0xb0e6c0 0xb0e787.
//
// Narrowings:
// - 0xb0e0e3, 0xb0e1d5: the chance (+0x4c) starts as cleared memory on both sides: the constructor leaves it (0xb0e1d5 to
//   0xb0e23a), and reading a score stores it (0xb0e9d8, 0xb0edbe) before the players read it (0xb10e2d).
// - 0xb0e787: every cell line has all its numbers, else the flags come from stack words that sscanf leaves unset (0xb0e9e6,
//   0xb0edcc); a name has fewer than 260 characters, as "%s" has no limit (0xb0e9d8, 0xb0edbe); at most 64 rows and columns,
//   the size of the grid that the numbers read at 0xb0eca4 are taken for.
#include "audio_fresh_dump.h"

#include "free_recorder.h"
#include "rz/cRZString.h"

#include <random>
#include <string>

// Our tables of the engine's five classes, by the compiler's names (for all the audio_fresh tests).
extern "C" const uint8_t ts2_fresh_cell_vt, ts2_fresh_score_vt, ts2_fresh_cell_player_vt, ts2_fresh_player_vt0,
    ts2_fresh_player_vt4, ts2_fresh_dimension_vt0, ts2_fresh_dimension_vt4, ts2_fresh_dimension_vt8;
#pragma comment(linker, "/alternatename:_ts2_fresh_cell_vt=??_7cFreshCell@@6B@")
#pragma comment(linker, "/alternatename:_ts2_fresh_score_vt=??_7cFreshScore@@6B@")
#pragma comment(linker, "/alternatename:_ts2_fresh_cell_player_vt=??_7cFreshCellPlayer@@6B@")
#pragma comment(linker, "/alternatename:_ts2_fresh_player_vt0=??_7cFreshPlayer@@6BcIFreshPlayer@fresh@@@")
#pragma comment(linker, "/alternatename:_ts2_fresh_player_vt4=??_7cFreshPlayer@@6BcIGZSndUpdateTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_fresh_dimension_vt0=??_7cFreshDimensionPlayer@@6BcIFreshDimensionPlayer@fresh@@@")
#pragma comment(linker, "/alternatename:_ts2_fresh_dimension_vt4=??_7cFreshDimensionPlayer@@6BcIFreshPlayer@fresh@@@")
#pragma comment(linker, "/alternatename:_ts2_fresh_dimension_vt8=??_7cFreshDimensionPlayer@@6BcIGZSndUpdateTarget@@@")

using namespace freshfx;

namespace {

const vtpair::Entry kPairs[] = {
    {"cFreshCell", cFreshCell::kVTable, [] { return static_cast<const void *>(&ts2_fresh_cell_vt); }},
    {"cFreshScore", cFreshScore::kVTable, [] { return static_cast<const void *>(&ts2_fresh_score_vt); }},
    {"cFreshCellPlayer", cFreshCellPlayer::kVTable, [] { return static_cast<const void *>(&ts2_fresh_cell_player_vt); }},
    {"cFreshPlayer +0", cFreshPlayer::kVTable, [] { return static_cast<const void *>(&ts2_fresh_player_vt0); }},
    {"cFreshPlayer +4", cFreshPlayer::kUpdateVTable, [] { return static_cast<const void *>(&ts2_fresh_player_vt4); }},
    {"cFreshDimensionPlayer +0", cFreshDimensionPlayer::kVTable,
     [] { return static_cast<const void *>(&ts2_fresh_dimension_vt0); }},
    {"cFreshDimensionPlayer +4", cFreshDimensionPlayer::kPlayerVTable,
     [] { return static_cast<const void *>(&ts2_fresh_dimension_vt4); }},
    {"cFreshDimensionPlayer +8", cFreshDimensionPlayer::kUpdateVTable,
     [] { return static_cast<const void *>(&ts2_fresh_dimension_vt8); }},
};
REGISTER_VT_PAIRS(kPairs);

// ---- cFreshCell ----

void CellGetters(Dump &d, cFreshCell &c)
{
    d.Add(0x3, c.GetSoundId()), d.Add(0x4, P(c.GetName()) - P(&c)), d.Add(0x5, c.GetUnidentified2c()), d.Add(0x6, c.GetVolume());
    d.Add(0x7, c.GetPositionX()), d.Add(0x8, c.GetPositionZ()), d.Add(0x9, c.HasRandomVolume());
    d.Add(0xa, c.HasRandomPosition()), d.Add(0xb, c.GetFadeInTime()), d.Add(0xc, c.GetFadeOutTime());
    d.Add(0xd, c.GetUnidentified48()), d.Add(0xe, c.GetChance()), d.Add(0xf, c.GetUnidentified50());
    d.Add(0x10, c.GetLoopBeats()), d.Add(0x11, c.GetUnidentified58()), d.Add(0x12, c.IsLooping());
    d.Add(0x13, c.GetMinSemitones()), d.Add(0x14, c.GetMaxSemitones()), d.Add(0x15, c.GetGroup());
    d.Add(0x16, c.GetUnidentified6c());
}
bool CallCellSetter(cFreshCell &c, uint32_t setter, uint32_t v, const cRZString &name)
{
    const bool b = v & 1;
    switch (setter) {
    case 0: return c.SetSoundId(v);
    case 1: return c.SetName(name);
    case 2: return c.SetUnidentified2c(b);
    case 3: return c.SetVolume(int32_t(v));
    case 4: return c.SetPositionX(int32_t(v));
    case 5: return c.SetPositionZ(int32_t(v));
    case 6: return c.SetRandomVolume(b);
    case 7: return c.SetRandomPosition(b);
    case 8: return c.SetFadeInTime(int32_t(v));
    case 9: return c.SetFadeOutTime(int32_t(v));
    case 10: return c.SetUnidentified48(int32_t(v));
    case 11: return c.SetChance(int32_t(v));
    case 12: return c.SetUnidentified50(b);
    case 13: return c.SetLoopBeats(int32_t(v));
    case 14: return c.SetUnidentified58(int32_t(v));
    case 15: return c.SetLooping(b);
    case 16: return c.SetMinSemitones(int32_t(v));
    case 17: return c.SetMaxSemitones(int32_t(v));
    case 18: return c.SetGroup(int32_t(v));
    default: return c.SetUnidentified6c(b);
    }
}
Run RunCell(uint32_t seed)
{
    std::mt19937 rng(seed);
    Run run;
    cFreshCell *const cell = NewCell();
    const auto step = [&](int kind, uint32_t result) {
        Dump d;
        d.Add(1, result);
        CellGetters(d, *cell);
        d.Cell(*cell);
        run.Step(kind, d);
    };
    step(-1, 0);
    for (int i = 0; i < 40; ++i) {
        const uint32_t kind = rng() % 23, value = rng();
        const cRZString name(("name " + std::string(value % 30, 'x')).c_str());
        uint32_t result = 0;
        if (kind < 20) {
            result = CallCellSetter(*cell, kind, value, name);
        } else if (kind == 20) {
            static const uint32_t kIids[] = {1, fresh::cIFreshCell::kIid, fresh::cIFreshCellPlayer::kIid, 0};
            void *out = &rng;
            result = cell->QueryInterface(kIids[value % 4], &out);
            result |= out == cell ? 2 : out == &rng ? 4 : 8;
        } else if (kind == 21) {
            result = cell->AddRef();
        } else if (cell->mRefCount > 1) {
            result = cell->Release();
        }
        step(int(kind), result);
    }
    return run;
}
// The last release, from a count of 0 or 1: the cell, its name and its conflicts are freed.
long long CellLeftOver(uint32_t seed)
{
    const difftest::AllocationCounter blocks;
    cFreshCell *const cell = NewCell();
    cell->SetName(cRZString("a name that is longer than the string's own buffer"));
    if (seed % 2) cell->AddRef();
    const uint32_t result = cell->Release();
    return blocks.Blocks() * 16 + result;
}

// ---- cFreshScore ----

std::string TextFor(uint32_t seed)
{
    std::mt19937 rng(seed);
    ScoreText score = RandomScore(rng, true, true);
    switch (seed % 16) {
    case 0: return "";
    case 1: return "Version" + score.Text().substr(7); // the case of the tag
    case 2: return "versio " + score.Text().substr(7);
    case 3: score.version = seed % 32 < 16 ? 4 : 8; return score.Text(); // versions nobody reads
    case 4: return "x" + score.Text();
    case 5: score.rows = 0; return score.Text();
    case 6: return "version 7"; // no line end: no version
    default: return score.Text();
    }
}
Run RunScore(uint32_t seed)
{
    Run run;
    cFreshScore *const score = NewScore();
    Dump made;
    made.Score(*score);
    run.Step(0, made);

    Dump loaded;
    loaded.Add(1, LoadText(score, TextFor(seed)));
    loaded.Score(*score);
    run.Step(1, loaded);

    std::mt19937 rng(seed);
    for (int i = 0; i < 8; ++i) {
        Dump d;
        const int32_t row = int32_t(rng() % 64), column = int32_t(rng() % 64);
        d.Add(2, CellId(score->GetCell(row % (i < 4 ? 6 : 64), column % (i < 4 ? 6 : 64), rng())));
        void *out = &rng;
        const uint32_t iid = i % 2 ? 1 : i == 2 ? 0 : fresh::cIFreshCell::kIid;
        d.Add(3, score->QueryInterface(iid, &out));
        d.Add(4, out == score ? 1 : out == &rng ? 2 : 3);
        d.Add(5, score->mRefCount);
        run.Step(2, d);
    }
    Dump references;
    references.Add(6, score->AddRef());
    while (score->mRefCount > 1) references.Add(7, score->Release());
    references.Add(8, score->Release()); // deletes it with its cells
    run.Step(3, references);
    return run;
}
long long ScoreLeftOver(uint32_t seed)
{
    const std::string text = TextFor(seed);
    const difftest::AllocationCounter blocks;
    cFreshScore *const score = NewScore();
    LoadText(score, text);
    score->Release();
    gLog = Words(); // the log's own block
    return blocks.Blocks();
}

} // namespace

DIFF_TEST(FreshCell_Slots, 0xb0e1d5)
{
    Environment environment(ctx);
    for (uint32_t seed = 1; seed <= 200 && ctx.failures.empty(); ++seed) {
        ++ctx.cases;
        environment.Begin(false, seed);
        const Run original = RunCell(seed);
        const long long originalLeft = CellLeftOver(seed);
        environment.Begin(true, seed);
        const Run ours = RunCell(seed);
        Same(ctx, original, ours, seed);
        const long long left = CellLeftOver(seed);
        if (left != originalLeft || left != 0) ctx.Fail("seed %u: left over %lld, ours %lld", seed, originalLeft, left);
    }
}

DIFF_TEST(FreshScore_Parse, 0xb0e787)
{
    Environment environment(ctx);
    for (uint32_t seed = 1; seed <= 1500 && ctx.failures.empty(); ++seed) {
        ++ctx.cases;
        environment.Begin(false, seed);
        const Run original = RunScore(seed);
        const long long originalLeft = ScoreLeftOver(seed);
        environment.Begin(true, seed);
        const Run ours = RunScore(seed);
        Same(ctx, original, ours, seed);
        const long long left = ScoreLeftOver(seed);
        if (left != originalLeft || left != 0) ctx.Fail("seed %u: left over %lld, ours %lld", seed, originalLeft, left);
    }
}

DIFF_TEST(FreshScore_LoadFile, 0xb0e6c0)
{
    Environment environment(ctx);
    WideFileFunctions files;
    for (uint32_t seed = 1; seed <= 60 && ctx.failures.empty(); ++seed) {
        ++ctx.cases;
        const std::string path = SandboxFile("score.txt", TextFor(seed));
        const cRZString name(seed % 7 ? path.c_str() : (path + ".none").c_str());
        Run runs[2];
        for (int side = 0; side < 2; ++side) {
            environment.Begin(side == 1, seed);
            cFreshScore *const score = NewScore();
            Dump d;
            using LoadFile = bool(__thiscall *)(cFreshScore *, cRZString);
            d.Add(1, gWorld.ours ? score->LoadFile(name) : ctx.Original<LoadFile>(0xb0e6c0)(score, name));
            d.Score(*score);
            score->Release();
            runs[side].Step(0, d);
        }
        Same(ctx, runs[0], runs[1], seed);
    }
}
