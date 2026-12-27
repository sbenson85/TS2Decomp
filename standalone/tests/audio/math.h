#pragma once
// Audio arithmetic and the Freshness score: the sound environment models' registers, the volume ramp, the skill level
// ranges of the event modifiers, the score's text format and the placement grid.
#include "hit_world.h"

#include "audio/cEventModifiers.h"
#include "audio/cFreshPlacementGrid.h"
#include "audio/cFreshScore.h"
#include "audio/cHitSemDefaults.h"
#include "audio/cTSAudioSoundManager.h" // AudioRamp
#include "gz/HitRegisters.h"
#include "rz/cRZString.h"

#include <windows.h>
#include <memory>

#include <map>

namespace golden::math {

class Registers final : public cIGZSndRegisterSet {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool SetRegister(uint32_t id, uint32_t value, bool quiet) override
    {
        mValues[id] = value;
        mLoud += !quiet;
        return true;
    }
    uint32_t GetRegister(uint32_t id) override
    {
        const auto found = mValues.find(id);
        return found != mValues.end() ? found->second : 0;
    }
    void NotifyRegisterChanged(uint32_t, bool) override {}
    bool HasRegister(uint32_t id) override { return mValues.count(id) != 0; }
    bool SetRegisterFloat(uint32_t, float, bool) override { return false; }
    float GetRegisterFloat(uint32_t) override { return 0; }

    std::string Dump() const
    {
        std::string out;
        for (const auto &[id, value] : mValues) out += std::to_string(id) + '=' + std::to_string(value) + ' ';
        return out;
    }
    std::map<uint32_t, uint32_t> mValues;
    int mLoud = 0;
};

inline void Environment2d()
{
    hit::World();
    cHitSem2dDefault model;
    Equal("id", model.GetId(), 0x7dcded2du);
    Registers track, channel;
    for (const auto &[id, value] : std::initializer_list<std::pair<uint32_t, uint32_t>>{
             {::hit::kRegPriority, 32}, {::hit::kRegFxType, 1}, {::hit::kRegFxLevel, 2}, {::hit::kRegLooped, 1},
             {::hit::kRegVolume, 0x200}, {::hit::kRegExternalVolume, 0x300}, {::hit::kRegExternalPan, 0x123}})
        track.mValues[id] = value;
    Check(model.Initialize(&track, &channel) && model.Update(&track, &channel), "runs");
    Text("channel", channel.Dump().c_str(), "19=32 21=384 22=291 25=1 26=2 27=0 35=0 36=0 37=0 38=0 51=1 ");
    Equal("loud writes", channel.mLoud, 1);
}

inline void Environment3d()
{
    hit::World();
    cHitSem3dDefault model;
    Registers track, shortRange, longRange, same;
    track.mValues = {{::hit::kRegVolume, 0x400}, {::hit::kRegExternalVolume, 0x100}, {::hit::kRegPositionX, 10},
                     {::hit::kRegPositionY, 20}, {::hit::kRegPositionZ, 30}, {::hit::kRegVelocityX, 1},
                     {::hit::kRegReferenceDistance, 6}};
    Check(model.Update(&track, &shortRange), "reference distance");
    Equal("min", shortRange.GetRegister(::hit::kRegMinDistance), 6u);
    Equal("max", shortRange.GetRegister(::hit::kRegMaxDistance), 3000u);
    Equal("volume", shortRange.GetRegister(::hit::kRegExternalVolume), 0x100u);
    Equal("x", shortRange.GetRegister(::hit::kRegPositionX), 10u);
    track.mValues[::hit::kRegReferenceDistance] = 0;
    Check(model.Update(&track, &longRange), "default distance");
    Equal("min", longRange.GetRegister(::hit::kRegMinDistance), 4u);
    Equal("max", longRange.GetRegister(::hit::kRegMaxDistance), 2000u);
    // ORIGINAL-BUG: only the greater distance is asked for, so a missing nearer one stays 0.
    track.mValues[::hit::kRegMaxDistance] = 900;
    Registers one;
    Check(model.Update(&track, &one), "one distance");
    Equal("min", one.GetRegister(::hit::kRegMinDistance), 0u);
    Equal("max", one.GetRegister(::hit::kRegMaxDistance), 900u);
    Check(!model.Update(&track, &track), "one set as both");
    Check(model.Initialize(&track, &same), "initialize");
    Equal("3D", same.GetRegister(::hit::kRegPlayIn3D), 1u);
}

inline void Ramp()
{
    std::string up, down;
    AudioRamp ramp{0.0f, 1.0f, 0.003f};
    for (int i = 0; i < 6; ++i) {
        const bool moved = ramp.Step(100.0f);
        up += std::to_string(Bits(ramp.value)) + (moved ? "+ " : "- ");
    }
    ramp = {1.0f, 0.25f, -0.002f};
    for (int i = 0; i < 5; ++i) {
        ramp.Step(150.0f);
        down += std::to_string(Bits(ramp.value)) + ' ';
    }
    Text("rising", up.c_str(), "1050253722+ 1058642330+ 1063675495+ 1065353216+ 1065353216- 1065353216- ");
    Text("falling", down.c_str(), "1060320051 1053609164 1048576000 1048576000 1048576000 ");
    Equal("falling ends on the target", Bits(ramp.value), Bits(0.25f));
    Check(!ramp.Step(150.0f), "a ramp at its target does not move");
}

inline void SkillRanges()
{
    SkillLevelRanges ranges;
    ranges.Add(0, "low");
    ranges.Add(300, "middle");
    ranges.Add(700, "high");
    // Add pushes a label with each threshold, and Find wants one label fewer: the last is the ranges' upper end.
    Equal("thresholds", ranges.mThresholds.size(), 3u);
    ranges.mLabels.pop_back();
    cRZString label;
    const auto find = [&](uint32_t value, bool clamp) {
        label = "-";
        const bool found = ranges.Find(value, &label, clamp);
        return (found ? std::string("+") : std::string("-")) + label.mString;
    };
    std::string all;
    for (const uint32_t value : {0u, 299u, 300u, 699u, 700u, 5000u}) all += find(value, false) + ' ' + find(value, true) + ' ';
    Text("labels", all.c_str(), "+low +low +low +low +middle +middle +middle +middle -- +middle -- +middle ");
}

// A score's text of version 7 and of 5, from a file made and removed here.
inline bool LoadScore(cFreshScore &score, const std::string &text)
{
    char directory[MAX_PATH], path[MAX_PATH];
    GetTempPathA(MAX_PATH, directory);
    GetTempFileNameA(directory, "gas", 0, path);
    FILE *file = nullptr;
    fopen_s(&file, path, "wb");
    if (!file) return false;
    std::fwrite(text.data(), 1, text.size(), file);
    std::fclose(file);
    const bool loaded = score.LoadFile(cRZString(path));
    DeleteFileA(path);
    return loaded;
}

inline void Score()
{
    const std::string settings = "comment\n\t800\t1\t2\t6\t2\t2\t90\t4\t3\t1\t0\t0\t5\t7\ncomment\n";
    const std::string cell = "\t500\t1\t100\t200\t0\t30\t40\t0\t0\t16\t1\t0\t15\t-2\t3\t0\t9\t";
    auto *const score = new cFreshScore;
    score->AddRef();
    Check(LoadScore(*score, "version 7\n" + settings + cell + "1\tfirst_0x1234.wav (1,2)(3,4)\n" + cell + "0\tnone\n" + cell +
                                "0\tthird\n" + cell + "0\tfourth\n"),
          "loads");
    Equal("volume", score->mVolume, 800);
    Equal("rows and columns", score->mRows * 100 + score->mColumns, 202);
    Equal("tempo", score->mTempo, 90);
    Equal("radii", score->mColumnRadius * 10 + score->mRowRadius, 31);
    Equal("voices", score->mMaxVoices * 1000 + score->mColumnVoices * 10 + score->mRowVoices, 6057);
    cFreshCell *const first = score->GetCell(0, 0, 0);
    Check(first && !score->GetCell(0, 1, 0), "the empty place");
    if (first) {
        Text("name", first->mName.ToChar(), "first_0x1234.wav");
        Equal("cell", first->mVolume * 1000000 + first->mFadeInTime * 1000 + first->mFadeOutTime, 500030040);
        Equal("semitones", first->mMinSemitones * 100 + first->mMaxSemitones, -197);
        Equal("chance, group, beats", first->mChance * 10000 + first->mGroup * 100 + first->mLoopBeats, 150916);
        Check(first->mRandomVolume && !first->mRandomPosition && first->mLooping && first->mUnidentified6c, "flags");
        // ORIGINAL-BUG (0xb0ea48): of "(1,2)(3,4)" only the first place is read.
        Equal("conflicts", first->mConflicts.size(), 1u);
        if (!first->mConflicts.empty())
            Equal("conflict", first->mConflicts.front().first * 10 + first->mConflicts.front().second, 12);
    }
    score->Release();

    auto *const old = new cFreshScore;
    old->AddRef();
    Check(LoadScore(*old, "version 5\n" + settings + cell + "old\n" + cell + "a\n" + cell + "b\n" + cell + "c\n"), "version 5");
    Check(old->GetCell(0, 0, 0) && !old->GetCell(0, 0, 0)->mUnidentified6c, "no last flag before 7");
    old->Release();

    auto *const other = new cFreshScore;
    other->AddRef();
    Check(LoadScore(*other, "version 8\n"), "another version is read as nothing");
    Equal("defaults", other->mVolume * 1000 + other->mTempo, 1024120);
    Check(!LoadScore(*other, ""), "an empty file fails");
    other->Release();
}

// Where the grid puts cells, over a player that only records it.
class CellPlayer final : public fresh::cIFreshCellPlayer {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    cFreshCell *GetCell() override { return nullptr; }
    bool SetCell(cFreshCell *) override { return false; }
    bool Play() override { return false; }
    void Update() override {}
    bool Stop() override { return false; }
    bool ReleaseSound() override { return false; }
    bool SetVolume(int32_t) override { return false; }
    bool IsPlaying() override { return false; }
    bool IsActive() override { return false; }
    bool IsBlocked() override { return false; }
    void SetBlocked(bool) override {}
    void PlaceByCell() override {}
    bool SetRelative(bool relative) override
    {
        mLog += relative ? 'r' : 'a';
        return true;
    }
    bool SetPosition(int32_t x, int32_t y, int32_t z) override
    {
        mLog += std::to_string(x) + ',' + std::to_string(y) + ',' + std::to_string(z) + ' ';
        return true;
    }
    bool SetDistances(uint32_t minimum, uint32_t maximum) override
    {
        mLog += '[' + std::to_string(minimum) + ':' + std::to_string(maximum) + ']';
        return true;
    }
    void SetExternalSoundSystem(fresh::cIExternalSoundSystem *, void *) override {}
    bool IsRelative() override { return false; }
    int32_t GetPositionX() override { return 0; }
    int32_t GetPositionY() override { return 0; }
    int32_t GetPositionZ() override { return 0; }
    std::string mLog;
};

inline void Grid()
{
    fresh::PlacementGrid grid(50);
    fresh::CellRange range;
    cRZRandom random;
    random.Construct(12345);
    CellPlayer player;
    for (int i = 0; i < 8; ++i) Check(grid.PlaceCell(player, range, random), "places");
    Text("placements", player.mLog.c_str(), "r[100:1000]-50,0,0 r[100:1000]-50,0,0 r[100:1000]0,0,-50 r[100:1000]0,0,-50 r[100:1000]0,0,-50 r[100:1000]0,0,50 r[100:1000]50,0,0 r[100:1000]0,0,50 ");
    Check(!grid.SetLastColumn(3) && !grid.SetLastRow(3) && !grid.SetPointEnabled(3, 0, true) &&
              !grid.SetPointPosition(0, 3, 0, 0, 0),
          "outside the grid");
    for (uint32_t column = 0; column < 3; ++column)
        for (uint32_t row = 0; row < 3; ++row) grid.SetPointEnabled(column, row, false);
    Check(!grid.PlaceCell(player, range, random), "no point on");
}

inline void RunAll()
{
    Run("math.environment_2d", Environment2d);
    Run("math.environment_3d_distances", Environment3d);
    Run("math.volume_ramp", Ramp);
    Run("math.skill_level_ranges", SkillRanges);
    Run("fresh.score_text", Score);
    Run("fresh.placement_grid", Grid);
}

} // namespace golden::math
