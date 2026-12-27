#pragma once
// The Freshness engine's objects as words, and the comparison of two runs (tests/audio_fresh_fx.h). Every member is written
// but the padding; a pointer is written as what it points at (a sound's number, a cell's name), a table word as whether it
// is the right one for its side.
#include "audio_fresh_fx.h"

namespace freshfx {

class Dump {
public:
    Words words;
    void Add(uint32_t tag, uint32_t value) { words.push_back({tag, value}); }
    void Add(uint32_t tag, int32_t value) { Add(tag, uint32_t(value)); }
    void Add(uint32_t tag, bool value) { Add(tag, uint32_t(value)); }

    // The game's table at `rva` on the original side; on ours, ours of the pair.
    void Table(const void *object, uint32_t offset, uint32_t rva)
    {
        const uint32_t word = shape::Word(object, offset), game = P(GameAddress<void>(rva));
        Add(0xf000 + offset, gWorld.ours ? word != game && vtpair::ToGame(word) == game : word == game);
    }
    void Cell(const cFreshCell &c)
    {
        Table(&c, 0, cFreshCell::kVTable);
        Add(0x1004, c.mRefCount), Add(0x1008, c.mSoundId), Add(0x100c, Hash(c.mName.mString)), Add(0x102c, c.mUnidentified2c);
        Add(0x1030, c.mVolume), Add(0x1034, c.mPositionX), Add(0x1038, c.mPositionZ), Add(0x103c, c.mRandomVolume);
        Add(0x103d, c.mRandomPosition), Add(0x1040, c.mFadeInTime), Add(0x1044, c.mFadeOutTime), Add(0x1048, c.mUnidentified48);
        Add(0x104c, c.mChance), Add(0x1050, c.mUnidentified50), Add(0x1054, c.mLoopBeats), Add(0x1058, c.mUnidentified58);
        Add(0x105c, c.mLooping), Add(0x1060, c.mMinSemitones), Add(0x1064, c.mMaxSemitones), Add(0x1068, c.mGroup);
        Add(0x106c, c.mUnidentified6c);
        for (const auto &[column, row] : c.mConflicts) Add(0x1070, column), Add(0x1074, row);
    }
    void Score(const cFreshScore &s)
    {
        Table(&s, 0, cFreshScore::kVTable);
        uint32_t fields[17];
        std::memcpy(fields, &s.mRefCount, sizeof fields); // +4 .. +0x44
        for (uint32_t i = 0; i < 17; ++i) Add(0x2004 + 4 * i, fields[i]);
        for (int32_t row = 0; row < cFreshScore::kMaxRows; ++row)
            for (int32_t column = 0; column < cFreshScore::kMaxColumns; ++column)
                if (const cFreshCell *const cell = s.mCells[row][column]) {
                    Add(0x2100, row * 64 + column);
                    Cell(*cell);
                }
    }
    void CellPlayer(const cFreshCellPlayer &p)
    {
        Table(&p, 0, cFreshCellPlayer::kVTable);
        Add(0x3004, p.mRefCount), Add(0x3008, P(p.mPlayer) == P(gWorld.object)), Add(0x300c, SoundId(p.mSound));
        Add(0x3010, p.mState), Add(0x3014, CellId(p.mCell)), Add(0x3018, p.mLoopBeatsLeft), Add(0x301c, p.mUnidentified1c);
        Add(0x301d, p.mStopRequested), Add(0x3020, p.mRandomVolume), Add(0x3024, p.mVolume), Add(0x3028, p.mSoundVolume);
        Add(0x302c, p.mHasPosition), Add(0x302d, p.mRelative), Add(0x3030, p.mX), Add(0x3034, p.mY), Add(0x3038, p.mZ);
        Add(0x303c, p.mMinDistance), Add(0x3040, p.mMaxDistance), Add(0x3044, ExternalId(p.mExternalSystem.Get()));
        Add(0x3048, P(p.mExternalOwner)), Add(0x304c, p.mBlocked);
    }
    void Random(const cRZRandom &r) { Add(0x3100, r.mIntegerSeed), Add(0x3104, r.mRealSeed), Add(0x3108, r.mUnknown); }
    void Stopwatch(const cRZStopwatch &w)
    {
        Add(0x3200, w.mMode), Add(0x3204, uint32_t(w.mStart)), Add(0x3208, uint32_t(w.mStart >> 32));
        Add(0x320c, uint32_t(w.mAccumulated)), Add(0x3210, uint32_t(w.mAccumulated >> 32));
    }
    void Range(const fresh::CellRange &r)
    {
        Add(0x3300, r.mMinDistance), Add(0x3304, r.mMaxDistance), Add(0x3308, r.mLastPlacedColumn), Add(0x330c, r.mLastPlacedRow);
    }
    void Grid(const fresh::PlacementGrid &g)
    {
        Add(0x3400, g.mLastColumn), Add(0x3404, g.mLastRow), Add(0x3408, g.mRelative);
        for (uint32_t i = 0; i < 9; ++i) {
            Add(0x3409 + i, g.mEnabled[i / 3][i % 3]);
            Add(0x3414 + 4 * i, g.mX[i / 3][i % 3]), Add(0x3438 + 4 * i, g.mY[i / 3][i % 3]), Add(0x345c + 4 * i, g.mZ[i / 3][i % 3]);
        }
    }
    void Key(const cGZPersistResourceKey &key)
    {
        Add(0x3500, key.type), Add(0x3504, key.group), Add(0x3508, key.instance), Add(0x350c, key.resource);
    }
    void Player(const cFreshPlayer &p)
    {
        Table(&p, 0, cFreshPlayer::kVTable);
        Table(&p, 4, cFreshPlayer::kUpdateVTable);
        Add(0x4008, p.mLoaded), Add(0x400c, p.mRefCount), Random(*p.mRandom), Add(0x4014, p.mVolume);
        Add(0x4018, p.mStopwatch != nullptr);
        if (p.mStopwatch) Stopwatch(*p.mStopwatch);
        Add(0x401c, p.mScore != nullptr);
        if (p.mScore) Score(*p.mScore);
        Add(0x4020, p.mPlaying), Add(0x4021, p.mHold);
        uint32_t fields[20];
        std::memcpy(fields, &p.mTempo, sizeof fields); // +0x24 .. +0x70
        for (uint32_t i = 0; i < 20; ++i) Add(0x4024 + 4 * i, fields[i]);
        for (int32_t row = 0; row < cFreshScore::kMaxRows; ++row)
            for (int32_t column = 0; column < cFreshScore::kMaxColumns; ++column)
                if (const cFreshCellPlayer *const cell = p.mCells[row][column]) {
                    Add(0x4100, row * 64 + column);
                    CellPlayer(*cell);
                }
        Add(0x4200, Hash(p.mDirectory.mString)), Add(0x4094, p.mIntensity), Add(0x4098, p.mUnidentified4098);
        Add(0x409c, p.mSuspended), Add(0x409d, p.mFading), Add(0x40a0, p.mFadeTimer != nullptr);
        if (const cRZCallbackTimer *const t = p.mFadeTimer) {
            Add(0x4210, P(t->mData) == P(gWorld.object)), Add(0x4214, t->mUnidentified10), Add(0x4218, t->mPeriod);
            Add(0x421c, uint32_t(t->mActive)), Add(0x4220, uint32_t(t->mOnce)), Add(0x4224, t->mId);
        }
        Add(0x40a4, p.mFadeStep), Add(0x40a8, p.mFadeVolume), Add(0x40ac, p.mStopAfterFade);
        Range(p.mRange), Grid(p.mGrid), Key(p.mResourceKey);
        Add(0x4150, ExternalId(p.mExternalSystem.Get())), Add(0x4154, P(p.mExternalOwner));
    }
    // A cell player of the players the COM object made: which player, row and column.
    static uint32_t PlayerCellId(const void *cellPlayer)
    {
        if (!cellPlayer) return 0;
        for (size_t i = 0; i < gMadePlayers.size(); ++i)
            for (int32_t row = 0; row < cFreshScore::kMaxRows; ++row)
                for (int32_t column = 0; column < cFreshScore::kMaxColumns; ++column)
                    if (gMadePlayers[i]->mCells[row][column] == cellPlayer) return uint32_t((i + 1) << 16 | row << 8 | column);
        return 0xbadce11;
    }
    static uint32_t MadePlayerId(const void *player)
    {
        for (size_t i = 0; i < gMadePlayers.size(); ++i)
            if (player == gMadePlayers[i]) return uint32_t(i + 1);
        return 0xbadb1a;
    }
    void DimensionPlayer(const cFreshDimensionPlayer &d)
    {
        Table(&d, 0, cFreshDimensionPlayer::kVTable);
        Table(&d, 4, cFreshDimensionPlayer::kPlayerVTable);
        Table(&d, 8, cFreshDimensionPlayer::kUpdateVTable);
        Add(0x800c, d.mUnidentified0c), Add(0x8010, d.mRefCount), Add(0x8014, d.mSystem.Get() != nullptr);
        for (const auto &[id, player] : d.mPlayers) Add(0x8018, id), Add(0x8019, MadePlayerId(player.Get()));
        for (const auto &[id, score] : d.mScores) {
            uint32_t whose = 0xbad5c0;
            for (size_t i = 0; i < gMadePlayers.size(); ++i)
                if (score == gMadePlayers[i]->mScore) whose = uint32_t(i + 1);
            Add(0x8020, id), Add(0x8021, whose);
        }
        for (const auto &[id, enabled] : d.mEnabled) Add(0x8028, id), Add(0x8029, enabled);
        for (const auto &[number, cell] : d.mCellPlayers) Add(0x8030, number), Add(0x8031, PlayerCellId(cell));
        for (const auto &[number, cell] : d.mCells)
            Add(0x8038, number), Add(0x8039, CellId(static_cast<const cFreshCell *>(cell)));
        for (const auto *cell : d.mStarted) Add(0x8040, PlayerCellId(cell));
        Grid(d.mGrid), Range(d.mRange), Stopwatch(d.mStopwatch);
        Add(0x80f0, d.mStartTime), Add(0x80f4, d.mLastCellTime), Add(0x80f8, d.mCellCount), Add(0x80fc, d.mTotalChance);
        Add(0x8100, d.mEnabledPlayers), Random(d.mRandom);
        uint32_t fields[20];
        std::memcpy(fields, &d.mUnidentified120, sizeof fields); // +0x120 .. +0x16f
        for (uint32_t i = 0; i < 20; ++i) {
            // The padding after the bools at +0x124, +0x15c and +0x16c: ours has whatever the block held.
            const uint32_t offset = 0x120 + 4 * i;
            const uint32_t mask = offset == 0x124 || offset == 0x15c ? 0xffff : offset == 0x16c ? 0xff : 0xffffffff;
            Add(0x8000 + offset, fields[i] & mask);
        }
        Key(d.mResourceKey);
    }
    // The references both sides hold on the fakes, the sounds, and the statics.
    void Fakes()
    {
        for (const auto &[object, table] : kObjects) Add(0x9000, object->refs);
        for (const External &e : gExternal) Add(0x9001, e.refs);
        for (const Sound &s : gSounds) Add(0x9010, s.refs), Add(0x9011, s.volume);
        Add(0x9020, int32_t(gWorld.lockDepth));
        Add(0x9030, *GameAddress<uint32_t>(0x10fab80)), Add(0x9031, *GameAddress<uint32_t>(0x10faba8));
        for (uint32_t i = 0; i < 6; ++i) Add(0x9040 + i, GameAddress<uint32_t>(0x10fab90)[i]);
    }
};

// One record for each step of a run: what the fakes were asked, the results, the state.
struct Run {
    std::vector<Words> steps;
    std::vector<int> kinds;
    void Step(int kind, const Dump &dump)
    {
        Words words;
        words.swap(gLog);
        words.insert(words.end(), dump.words.begin(), dump.words.end());
        steps.push_back(std::move(words));
        kinds.push_back(kind);
    }
};
inline bool Same(difftest::Context &ctx, const Run &original, const Run &ours, uint32_t seed)
{
    for (size_t i = 0; i < original.steps.size() && i < ours.steps.size(); ++i) {
        const Words &a = original.steps[i], &b = ours.steps[i];
        if (a == b) continue;
        size_t w = 0;
        while (w < a.size() && w < b.size() && a[w] == b[w]) ++w;
        const Entry none{0, 0};
        const Entry &x = w < a.size() ? a[w] : none, &y = w < b.size() ? b[w] : none;
        ctx.Fail("seed %u, step %u (kind %d), word %u: original %x = %08x, ours %x = %08x", seed, unsigned(i), original.kinds[i],
                 unsigned(w), x.tag, x.value, y.tag, y.value);
        return false;
    }
    if (original.steps.size() == ours.steps.size()) return true;
    ctx.Fail("seed %u: %u steps against %u", seed, unsigned(original.steps.size()), unsigned(ours.steps.size()));
    return false;
}

} // namespace freshfx
