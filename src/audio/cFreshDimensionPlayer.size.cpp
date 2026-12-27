// cFreshDimensionPlayer (lane 261223r): see audio/cFreshDimensionPlayer.h.
#include "audio/cFreshDimensionPlayer.h"

#include "audio/cFreshCell.h"
#include "audio/cFreshScore.h"
#include "gz/cGZSndSys.h"
#include "gz/cHitTrackPlayerServices.h" // the sound system
#include "gz/cIGZCOM.h"
#include "rz/StaticGetters.h"

#include <algorithm>

namespace {

constexpr uint32_t kFreshPlayerClass = 0x3c1cf59e; // cFreshPlayer
constexpr int32_t kStopwatchMilliseconds = 4;      // cRZStopwatch's mode
constexpr uint32_t kUpdatePeriod = 250;            // ms
constexpr size_t kMaxStarted = 4;

// Calls `visit` with the player of every cell in the player's window that has one.
template <class Visitor> void ForEachCellInWindow(fresh::cIFreshPlayer &player, Visitor visit)
{
    const int32_t firstRow = player.GetFirstRow(), lastRow = player.GetLastRow();
    const int32_t firstColumn = player.GetFirstColumn(), lastColumn = player.GetLastColumn();
    for (int32_t row = firstRow; row <= lastRow; ++row)
        for (int32_t column = firstColumn; column <= lastColumn; ++column)
            if (fresh::cIFreshCellPlayer *const cell = player.GetCellPlayer(row, column, 0)) visit(*cell);
}

} // namespace

// ---- construction ----

cFreshDimensionPlayer::cFreshDimensionPlayer()
{
    mStopwatch.Construct(kStopwatchMilliseconds);
    mRandom.ConstructAt(UINT32_MAX, 0xb11f4d); // the original's call returns there
}

cFreshDimensionPlayer::~cFreshDimensionPlayer() {}

cIGZUnknown *__cdecl cFreshDimensionPlayer::Create()
{
    return static_cast<fresh::cIFreshPlayer *>(new cFreshDimensionPlayer);
}

// ---- cIGZUnknown ----

bool cFreshDimensionPlayer::QueryInterface(uint32_t riid, void **out)
{
    if (riid == 1 || riid == fresh::cIFreshDimensionPlayer::kIid)
        *out = static_cast<fresh::cIFreshDimensionPlayer *>(this);
    else if (riid == fresh::cIFreshPlayer::kIid)
        *out = static_cast<fresh::cIFreshPlayer *>(this);
    else
        return false;
    AddRef();
    return true;
}

uint32_t cFreshDimensionPlayer::Release()
{
    if (mRefCount > 1) return static_cast<uint32_t>(--mRefCount);
    delete this;
    return 0;
}

// ---- the players ----

bool cFreshDimensionPlayer::Prepare()
{
    mSystem = GetCachedSoundSystem();
    return static_cast<bool>(mSystem);
}

bool cFreshDimensionPlayer::LoadFile(const cIGZString &path, uint32_t id)
{
    cRZAutoRefCount<fresh::cIFreshPlayer> player;
    GZCOM()->GetClassObject(kFreshPlayerClass, fresh::cIFreshPlayer::kIid, player.AsPPVoid());
    if (!player || !player->LoadFile(path, 0)) return false;
    mPlayers[id] = player;
    mScores[id] = player->GetScore(0);
    SetPlayerEnabled(id, false);
    player->SetVolume(mVolume);
    player->SetColumnSlider(mColumnSlider);
    player->SetRowSlider(mRowSlider);
    player->SetUnidentifiedThirdSlider(mUnidentified13c);
    return true;
}

fresh::cIFreshScore *cFreshDimensionPlayer::GetScore(uint32_t id)
{
    const auto score = mScores.find(id);
    return score != mScores.end() ? score->second : nullptr;
}

bool cFreshDimensionPlayer::SetPlayerEnabled(uint32_t id, bool enabled)
{
    mEnabled[id] = enabled;
    if (!enabled) {
        const auto found = mPlayers.find(id);
        if (found != mPlayers.end() && found->second)
            ForEachCellInWindow(*found->second.Get(), [](fresh::cIFreshCellPlayer &cell) { cell.Stop(); });
    }
    CollectCells();
    return true;
}

// Not while the sound system says slot 50: the cells stay as they are. (0xb12b42 calls it and answers true.)
void cFreshDimensionPlayer::CollectCells()
{
    if (mSystem && mSystem->IsFreshnessSuspended()) return;
    mCellPlayers.clear();
    mCellCount = 0;
    mTotalChance = 0;
    mEnabledPlayers = 0;
    for (const auto &[id, player] : mPlayers) {
        if (id == 0) continue;
        const auto enabled = mEnabled.find(id);
        if (enabled == mEnabled.end() || !enabled->second) continue;
        ++mEnabledPlayers;
        if (!player) continue;
        ForEachCellInWindow(*player.Get(), [this](fresh::cIFreshCellPlayer &cellPlayer) {
            mCellPlayers[mCellCount] = &cellPlayer;
            if (fresh::cIFreshCell *const cell = cellPlayer.GetCell()) {
                mCells[mCellCount] = cell;
                mTotalChance += static_cast<uint32_t>(cell->GetChance());
            }
            ++mCellCount;
        });
    }
}

// ---- playing ----

bool cFreshDimensionPlayer::Play()
{
    if (mPlaying) return true;
    mSystem->AddUpdateTarget(this, kUpdatePeriod);
    mStopwatch.Restart();
    mStartTime = mLastCellTime = mStopwatch.Elapsed();
    mPlaying = true;
    return true;
}

bool cFreshDimensionPlayer::Stop()
{
    if (!mPlaying) return true;
    mSystem->RemoveUpdateTarget(this);
    mPlaying = false;
    return true;
}

void cFreshDimensionPlayer::Update(uint32_t)
{
    if (mSystem && mSystem->IsFreshnessSuspended()) return;
    ForgetEndedCell();
    // The more players are switched on, the sooner the next cell.
    const int32_t secondsBetween = std::max(7 - mEnabledPlayers, 2);
    if (mVolume != 0 && mStopwatch.Elapsed() - mLastCellTime > static_cast<uint32_t>(secondsBetween * 1000)) {
        if (mStarted.size() < kMaxStarted) StartCell();
        mStopwatch.Restart();
        mLastCellTime = 0;
    }
    for (fresh::cIFreshCellPlayer *const cell : mStarted)
        if (cell) cell->Update();
}

// At most one an update.
void cFreshDimensionPlayer::ForgetEndedCell()
{
    const auto ended =
        std::find_if(mStarted.begin(), mStarted.end(), [](fresh::cIFreshCellPlayer *cell) { return !cell->IsPlaying(); });
    if (ended != mStarted.end()) mStarted.erase(ended);
}

// Starts one of the cells, each as likely as its share of all the chances.
void cFreshDimensionPlayer::StartCell()
{
    const uint32_t draw = mRandom.RandomUint32Uniform(mTotalChance);
    uint32_t chances = 0;
    for (const auto &[number, cellPlayer] : mCellPlayers) {
        fresh::cIFreshCell *const cell = cellPlayer ? cellPlayer->GetCell() : nullptr;
        if (!cell) continue;
        chances += static_cast<uint32_t>(cell->GetChance());
        if (draw > chances) continue;
        mStarted.push_back(cellPlayer);
        cellPlayer->SetVolume(mVolume);
        PlaceCell(cellPlayer);
        cellPlayer->Play();
        return;
    }
}

void cFreshDimensionPlayer::PlaceCell(fresh::cIFreshCellPlayer *cell) { mGrid.PlaceCell(*cell, mRange, mRandom); }

// ---- settings ----

bool cFreshDimensionPlayer::SetVolume(int32_t volume)
{
    mVolume = volume;
    for (fresh::cIFreshCellPlayer *const cell : mStarted)
        if (cell) cell->SetVolume(mVolume);
    return true;
}

bool cFreshDimensionPlayer::FadeVolume(int32_t, int32_t, bool stopAfter)
{
    mFadeWanted = true;
    mStopAfterFade = stopAfter;
    return true;
}

bool cFreshDimensionPlayer::SetRowSlider(int32_t permille)
{
    mRowSlider = permille;
    for (const auto &[id, player] : mPlayers) player->SetRowSlider(permille);
    CollectCells();
    return true;
}

bool cFreshDimensionPlayer::SetColumnSlider(int32_t permille)
{
    mColumnSlider = permille;
    for (const auto &[id, player] : mPlayers) player->SetColumnSlider(permille);
    CollectCells();
    return true;
}

bool cFreshDimensionPlayer::SetUnidentifiedThirdSlider(int32_t value)
{
    mUnidentified13c = value;
    for (const auto &[id, player] : mPlayers) player->SetUnidentifiedThirdSlider(value);
    CollectCells();
    return true;
}

bool cFreshDimensionPlayer::SetIntensity(int32_t percent)
{
    mIntensity = percent;
    CollectCells();
    return true;
}

bool cFreshDimensionPlayer::SetHold(bool hold)
{
    mHold = hold;
    return true;
}

bool cFreshDimensionPlayer::SetSeed(uint32_t seed)
{
    for (const auto &[id, player] : mPlayers) {
        player->SetSeed(seed);
        mRandom.Seed(seed); // so without a player it keeps its own
    }
    CollectCells();
    return true;
}

bool cFreshDimensionPlayer::SetRelative(bool relative)
{
    mGrid.mRelative = relative;
    return true;
}

bool cFreshDimensionPlayer::SetDistances(uint32_t minimum, uint32_t maximum)
{
    mRange.mMinDistance = minimum;
    mRange.mMaxDistance = maximum;
    return true;
}

bool cFreshDimensionPlayer::SetGridLastColumn(uint32_t column) { return mGrid.SetLastColumn(column); }
bool cFreshDimensionPlayer::SetGridLastRow(uint32_t row) { return mGrid.SetLastRow(row); }
bool cFreshDimensionPlayer::SetGridPointEnabled(uint32_t column, uint32_t row, bool enabled)
{
    return mGrid.SetPointEnabled(column, row, enabled);
}
bool cFreshDimensionPlayer::SetGridPointPosition(uint32_t column, uint32_t row, int32_t x, int32_t y, int32_t z)
{
    return mGrid.SetPointPosition(column, row, x, y, z);
}

void cFreshDimensionPlayer::SetResourceKey(const cGZPersistResourceKey &key) { mResourceKey = key; }
cGZPersistResourceKey *cFreshDimensionPlayer::GetResourceKey() { return &mResourceKey; }

bool cFreshDimensionPlayer::SetUnidentified134(int32_t value)
{
    mUnidentified134 = value;
    return true;
}

void cFreshDimensionPlayer::SetUnidentified15c(bool value) { mUnidentified15c = value; }
