// cFreshPlayer (lane 261223r): see audio/cFreshPlayer.h.
#include "audio/cFreshPlayer.h"

#include "gz/cGZDBSerialRecordAsIGZFile.h"
#include "gz/cGZSndSys.h"
#include "gz/cHitTrackPlayerServices.h" // the sound system
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "gz/cIGZPersistResourceManager.h"
#include "rz/ServiceGetters.h"
#include "rz/cRZCallbackTimer.h"
#include "rz/cRZFileName.h"
#include "rz/cRZStopwatch.h"

#include <algorithm>
#include <cstdlib>
#include <set>
#include <utility>
#include <vector>

// The thread-safe-statics helpers of our CRT, used on the game's guard variable (as in rz/cGZAllocatorService.cpp).
extern "C" __declspec(thread) int _Init_thread_epoch;

namespace {

constexpr uint32_t kSerialRecordIid = 0xc56b8f08; // cIGZPersistDBSerialRecord
constexpr uint32_t kOpenForReading = 1;
constexpr int32_t kMillisecondsPerMinute = 60000;
constexpr uint32_t kUpdatePeriod = 250;             // ms
constexpr uint32_t kClockRestart = 86400000;        // a day, in ms
constexpr int32_t kStatisticsPeriod = 10000;        // ms
constexpr int32_t kStopwatchMilliseconds = 4;       // cRZStopwatch's mode
constexpr int32_t kFadeSteps = 20;
constexpr int32_t kSliderRange = 1000;

// The chance values' thresholds for rand() (RAND_MAX is 32767) in a window with one cell (the image's table at 0x1074bb8).
constexpr int32_t kChanceThresholds[cFreshCell::kAlways + 1] = {0,     600,   1500,  3000,  7500,   12000,  15000,
                                                                18000, 21000, 25500, 32767, 36000,  45000,  58000,
                                                                67500, 90000, 120000, 210000, 300000, 40000000, 40000000};
constexpr int32_t kNearlyAlways = cFreshCell::kAlways - 1;

cRZCriticalSection &PlayersLock() { return ts2_rva_10fab88; }
FreshStatistics &Statistics() { return ts2_rva_10fab90; }

// Holds the players' lock for the scope.
class Locked {
public:
    Locked() { PlayersLock().Lock(); }
    ~Locked() { PlayersLock().Unlock(); }
    Locked(const Locked &) = delete;
    Locked &operator=(const Locked &) = delete;
};

// Update's static local: when the statistics were last cleared, first the time of the first update.
int32_t &StatisticsStart(const cRZStopwatch &clock)
{
    if (ts2_rva_10fabac > _Init_thread_epoch) {
        _Init_thread_header(&ts2_rva_10fabac);
        if (ts2_rva_10fabac == -1) {
            ts2_rva_10faba8 = static_cast<int32_t>(clock.Elapsed());
            _Init_thread_footer(&ts2_rva_10fabac);
        }
    }
    return ts2_rva_10faba8;
}

// The row or column a slider (in permille) puts the middle of the window at: the window stays on the grid where it fits.
// With `wholeWindows` it moves by its own size.
int32_t WindowMiddle(int32_t permille, int32_t count, int32_t radius, bool wholeWindows)
{
    int32_t middle = count * permille / kSliderRange;
    if (wholeWindows) middle += radius - middle % (2 * radius + 1);
    middle = std::max(std::min(middle, count - radius - 1), radius);
    return std::max(std::min(middle, count - 1), 0);
}

int32_t Clamped(int32_t value, int32_t count) { return std::min(std::max(value, 0), count - 1); }

} // namespace

// ---- construction ----

cFreshPlayer::cFreshPlayer()
{
    mRandom = new fresh::FreshRandom;
    mRandom->ConstructAt(UINT32_MAX, 0xb0fc6b); // the original's calls return to 0xb0fc6b, then seed it once more
    mRandom->Seed(UINT32_MAX);
}

cFreshPlayer::~cFreshPlayer()
{
    delete mRandom;
    mRandom = nullptr;
    cFreshPlayer::Unload();
}

cIGZUnknown *__cdecl cFreshPlayer::Create() { return static_cast<cIGZSndUpdateTarget *>(new cFreshPlayer); }

// ---- cIGZUnknown ----

bool cFreshPlayer::QueryInterface(uint32_t riid, void **out)
{
    if (riid != fresh::cIFreshPlayer::kIid) return false;
    *out = static_cast<fresh::cIFreshPlayer *>(this);
    AddRef();
    return true;
}

uint32_t cFreshPlayer::Release()
{
    if (mRefCount != 1) return --mRefCount;
    delete this;
    return 0;
}

// ---- the score ----

bool cFreshPlayer::LoadResource(const cGZPersistResourceKey &key)
{
    SetResourceKey(key);
    cRZAutoRefCount<cIGZPersistResourceManager> manager;
    QueryServiceInto<kPersistResourceManagerService, kPersistResourceManagerIid>(manager.AsPPVoid());
    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    if (!manager || !manager->FindSegmentWithKey(key, segment.AsOut())) return false;

    bool loaded = false;
    cRZAutoRefCount<cIGZPersistDBRecord> record;
    if (segment->OpenRecord(key, record.AsOut(), kOpenForReading)) {
        cRZAutoRefCount<cIGZPersistDBSerialRecord> serialRecord;
        if (record->QueryInterface(kSerialRecordIid, serialRecord.AsPPVoid())) {
            cGZDBSerialRecordAsIGZFile file(serialRecord.Get());
            // ORIGINAL-BUG: 0xb107aa: Unload frees only a score that was prepared, so one that could not be read leaks.
            mScore = new cFreshScore;
            loaded = mScore->Load(&file);
            file.Close();
        }
    }
    return loaded && Prepare();
}

bool cFreshPlayer::LoadFile(const cIGZString &path, uint32_t)
{
    const cRZString text(path);
    return LoadPath(text);
}

bool cFreshPlayer::LoadPath(const cRZString &path)
{
    cRZFileName parts(path);
    const cRZString directory(*parts.GetDirectory());
    cRZString fileName;
    fileName.Destruct(); // GetFileName builds the string in place
    parts.GetFileName(&fileName);
    return LoadFromDirectory(directory, fileName);
}

bool cFreshPlayer::LoadFromDirectory(const cRZString &directory, const cRZString &fileName)
{
    mScore = new cFreshScore;
    mScore->LoadFile(cRZString(directory.mString + fileName.mString)); // a file that cannot be read leaves the empty score
    return UseScore(mScore, directory);
}

bool cFreshPlayer::UseScore(cFreshScore *score, const cRZString &directory)
{
    const Locked lock;
    mScore = score;
    mDirectory.mString = directory.mString;
    return Prepare();
}

bool cFreshPlayer::Prepare()
{
    const Locked lock;
    if (mLoaded) return true;
    mLastStoppedRow = mLastStoppedColumn = -1;
    mLastStartedRow = mLastStartedColumn = -1;
    mColumn = mRow = mUnidentified30 = 1;
    mVolume = mScore->mVolume;
    mIntensityVoices = mScore->mIntensityVoices;
    mMaxVoices = mScore->mMaxVoices;
    mColumnRadius = mScore->mColumnRadius;
    mRowRadius = mScore->mRowRadius;

    mCellsInWindow = 0;
    for (int32_t row = 0; row < mScore->mRows; ++row)
        for (int32_t column = 0; column < mScore->mColumns; ++column) {
            if (cFreshCell *const cell = mScore->GetCell(row, column, 0)) {
                mCells[row][column] = new cFreshCellPlayer(this);
                mCells[row][column]->SetCell(cell);
            }
            if (IsInWindow(row, column)) ++mCellsInWindow; // the empty places too, until the window moves (CountWindow)
        }
    mLoaded = true;
    return true;
}

bool cFreshPlayer::Unload()
{
    EndFade();
    const Locked lock;
    if (mLoaded) {
        Stop();
        delete mScore;
        mScore = nullptr;
        for (auto &row : mCells)
            for (cFreshCellPlayer *&cell : row) {
                delete cell;
                cell = nullptr;
            }
    }
    mPlaying = false;
    mLoaded = false;
    mExternalSystem = nullptr;
    mExternalOwner = nullptr;
    return true;
}

cFreshScore *cFreshPlayer::GetScore(uint32_t) { return mScore; }

cFreshCellPlayer *cFreshPlayer::GetCellPlayer(int32_t row, int32_t column, uint32_t) { return mCells[row][column]; }

bool cFreshPlayer::GetDirectory(cRZString &out)
{
    out.mString = mDirectory.mString;
    return true;
}

template <class Visitor> void cFreshPlayer::ForEachCell(Visitor visit)
{
    for (int32_t row = 0; row < mScore->mRows; ++row)
        for (int32_t column = 0; column < mScore->mColumns; ++column)
            if (cFreshCellPlayer *const cell = mCells[row][column]) visit(*cell);
}

// ---- playing ----

bool cFreshPlayer::Play()
{
    const Locked lock;
    if (!mLoaded) return true;
    if (mFading) EndFade();
    if (mPlaying) return true;

    mHold = false;
    mTempo = mScore->mTempo;
    mFirstTick = mScore->mBeatsPerBar > 2 ? mScore->mBeatsPerBar - 1 : mScore->mBeatsPerBar;
    mBeat = mFirstTick;
    mTick = mFirstTick;
    CountWindow();
    mStopwatch = new cRZStopwatch;
    mStopwatch->Construct(kStopwatchMilliseconds);
    mStopwatch->Start();
    SetColumnSlider(mScore->mStartColumnSlider);
    SetRowSlider(mScore->mStartRowSlider);
    mPlaying = true;
    if (cIGZSndSys *const system = GetCachedSoundSystem()) system->AddUpdateTarget(this, kUpdatePeriod);
    return true;
}

bool cFreshPlayer::PlayAtVolume(int32_t volume)
{
    SetVolume(volume);
    return Play();
}

bool cFreshPlayer::Stop()
{
    const Locked lock;
    return StopNow();
}

bool cFreshPlayer::StopNow()
{
    if (!mLoaded || !mPlaying) return true;
    if (cIGZSndSys *const system = GetCachedSoundSystem()) system->RemoveUpdateTarget(this);
    EndFade();
    delete mStopwatch;
    mStopwatch = nullptr;
    ForEachCell([](cFreshCellPlayer &cell) {
        if (cell.IsActive()) cell.Stop();
    });
    mPlaying = false;
    return true;
}

void cFreshPlayer::SetSuspended(bool suspended) { mSuspended = suspended; }

bool cFreshPlayer::SetHold(bool hold)
{
    if (mLoaded) mHold = hold;
    return true;
}

bool cFreshPlayer::SetTempo(int32_t beatsPerMinute)
{
    const Locked lock;
    if (IsPlaying() && mTempo != beatsPerMinute) {
        mTempo = beatsPerMinute;
        mStopwatch->Restart();
        mTick = mFirstTick + mBeat;
    }
    return true;
}

bool cFreshPlayer::SetSeed(uint32_t seed)
{
    mRandom->Seed(seed);
    mTick = 1;
    mBeat = 0;
    mFirstTick = 0;
    mIntensityVoices = 0;
    mMaxVoices = 4;
    mLastStoppedRow = mLastStoppedColumn = 0;
    mLastStartedRow = mLastStartedColumn = 0;
    CountWindow();
    if (mPlaying) {
        Stop();
        Play();
    }
    return true;
}

// ---- the volume ----

bool cFreshPlayer::SetVolume(int32_t volume)
{
    const Locked lock;
    return ApplyVolume(volume);
}

bool cFreshPlayer::ApplyVolume(int32_t volume)
{
    if (!mLoaded) return true;
    mVolume = volume;
    ForEachCell([volume](cFreshCellPlayer &cell) { cell.SetVolume(volume); });
    return true;
}

bool cFreshPlayer::FadeVolume(int32_t duration, int32_t volume, bool stopAfter)
{
    const Locked lock;
    if (!mLoaded || !mPlaying) return true;
    mStopAfterFade = stopAfter;
    mFadeVolume = volume;
    mFadeStep = (volume - mVolume) / kFadeSteps;
    if (mFadeStep == 0) {
        SetVolume(volume);
        if (stopAfter) Stop();
    } else if (!mFading) {
        mFadeTimer = new cRZCallbackTimer;
        mFadeTimer->SetCallbackData(&cFreshPlayer::OnFadeTimer, this);
        mFadeTimer->SetUnidentified10(100);
        mFadeTimer->StartRepeating(static_cast<uint32_t>(duration / kFadeSteps), nullptr);
        mFading = true;
    }
    return true;
}

void __cdecl cFreshPlayer::OnFadeTimer(void *player) { static_cast<cFreshPlayer *>(player)->StepFade(); }

void cFreshPlayer::StepFade()
{
    if (PlayersLock().IsLocked()) return; // this step is left out
    const Locked lock;
    if (!mFading) return;
    const int32_t volume = std::min(std::max(mVolume + mFadeStep, 0), kFullVolume);
    ApplyVolume(volume);
    if (mFadeStep < 0 && volume <= mFadeVolume) {
        EndFade();
        if (mStopAfterFade) StopNow();
    } else if (mFadeStep > 0 && volume >= mFadeVolume) {
        EndFade();
    }
}

void cFreshPlayer::EndFade()
{
    if (!mFading) return;
    mFadeTimer->Stop();
    {
        const Locked lock;
        mFading = false;
    }
    mFadeTimer->Stop();
    delete mFadeTimer;
    mFadeTimer = nullptr;
}

// ---- the window ----

bool cFreshPlayer::SetRowSlider(int32_t permille)
{
    if (!mLoaded) return true;
    mRow = WindowMiddle(permille, mScore->mRows, mRowRadius, mScore->mWholeWindows != 0);
    CountWindow();
    return true;
}

bool cFreshPlayer::SetColumnSlider(int32_t permille)
{
    if (!mLoaded) return true;
    mColumn = WindowMiddle(permille, mScore->mColumns, mColumnRadius, mScore->mWholeWindows != 0);
    CountWindow();
    return true;
}

int32_t cFreshPlayer::GetFirstRow() { return std::max(mRow - mRowRadius, 0); }
int32_t cFreshPlayer::GetLastRow() { return std::min(mRow + mRowRadius, mScore->mRows - 1); }
int32_t cFreshPlayer::GetFirstColumn() { return std::max(mColumn - mColumnRadius, 0); }
int32_t cFreshPlayer::GetLastColumn() { return std::min(mColumn + mColumnRadius, mScore->mColumns - 1); }

bool cFreshPlayer::IsInWindow(int32_t row, int32_t column)
{
    return std::abs(row - mRow) <= mRowRadius && std::abs(column - mColumn) <= mColumnRadius;
}

bool cFreshPlayer::SetRadii(int32_t rowRadius, int32_t columnRadius)
{
    mRowRadius = rowRadius;
    mColumnRadius = columnRadius;
    return true;
}

bool cFreshPlayer::GetRadii(int32_t *rowRadius, int32_t *columnRadius)
{
    *rowRadius = mRowRadius;
    *columnRadius = mColumnRadius;
    return true;
}

// The cells in the window, and how many of them can play together: a group counts as one.
void cFreshPlayer::CountWindow()
{
    mCellsInWindow = 0;
    mWindowVoices = 0;
    // DEVIATION(ub-fix): 0xb11aa9 marks a group in an array of 32 on the stack, whatever its number.
    std::set<int32_t> groups;
    const int32_t lastRow = GetLastRow(), firstColumn = GetFirstColumn(), lastColumn = GetLastColumn();
    for (int32_t row = GetFirstRow(); row <= lastRow; ++row)
        for (int32_t column = firstColumn; column <= lastColumn; ++column) {
            const cFreshCell *const cell = mScore->mCells[row][column];
            if (!cell) continue;
            ++mCellsInWindow;
            if (cell->mGroup == 0 || groups.insert(cell->mGroup).second) ++mWindowVoices;
        }
}

// ---- choosing cells ----

bool cFreshPlayer::ChooseCellToStart(int32_t *row, int32_t *column, int32_t group)
{
    const int32_t firstRow = GetFirstRow(), lastRow = GetLastRow();
    const int32_t firstColumn = GetFirstColumn(), lastColumn = GetLastColumn();
    const uint32_t draw = mRandom->RandomUint32Uniform();
    const int32_t startRow =
        Clamped(mRow - mRowRadius + static_cast<int32_t>(draw >> 8 & 0xff) % (2 * mRowRadius + 1), mScore->mRows);
    const int32_t startColumn =
        Clamped(mColumn - mColumnRadius + static_cast<int32_t>(draw & 0xff) % (2 * mColumnRadius + 1), mScore->mColumns);

    int32_t best = 0;
    const auto consider = [&](int32_t r, int32_t c) {
        const int32_t rating = RateCell(r, c, group);
        if (rating <= best) return;
        best = rating;
        *row = r;
        *column = c;
    };
    const auto considerRow = [&](int32_t r) {
        for (int32_t c = startColumn; c <= lastColumn; ++c) consider(r, c);
        for (int32_t c = firstColumn; c < startColumn; ++c) consider(r, c);
    };
    for (int32_t r = startRow; r <= lastRow; ++r) considerRow(r);
    for (int32_t r = firstRow; r < startRow; ++r) considerRow(r);
    return best != 0;
}

int32_t cFreshPlayer::RateCell(int32_t row, int32_t column, int32_t group)
{
    cFreshCell *const cell = mScore->mCells[row][column];
    cFreshCellPlayer *const player = mCells[row][column];
    if (!cell || player->IsBlocked() || player->IsActive() || !IsInWindow(row, column)) return 0;
    if (row == mLastStoppedRow && column == mLastStoppedColumn) return 0;
    if (cell->mGroup != 0 && IsGroupBusy(cell->mGroup)) return 0;
    if (HasPlayingConflict(*cell)) return 0;

    const bool isWanted = group != 0 && cell->mGroup == group;
    cell->mChance = std::min(std::max(cell->mChance, cFreshCell::kNever), cFreshCell::kAlways);
    if (cell->mChance == cFreshCell::kAlways) return isWanted ? 101 : 100;
    if (cell->mChance == cFreshCell::kNever) return 0;
    if (mCellsInWindow == 0) mCellsInWindow = 10;
    if (isWanted) return 2;
    return std::rand() < ChanceThreshold(cell->mChance, mCellsInWindow) ? 1 : 0;
}

int32_t cFreshPlayer::ChanceThreshold(int32_t chance, int32_t cells) const { return kChanceThresholds[chance] / cells; }

bool cFreshPlayer::IsGroupBusy(int32_t group)
{
    bool busy = false;
    ForEachCell([&](cFreshCellPlayer &cell) {
        if (cell.mCell && cell.mCell->mGroup == group && cell.IsActive() && !cell.mStopRequested) busy = true;
    });
    return busy;
}

bool cFreshPlayer::HasPlayingConflict(const cFreshCell &cell)
{
    for (const auto &[column, row] : cell.mConflicts) {
        if (row >= mScore->mRows || column >= mScore->mColumns) continue;
        cFreshCellPlayer *const other = mCells[row][column];
        // DEVIATION(ub-fix): 0xb10e14 asks the player of an empty place too, through null.
        if (other && other->IsActive() && !other->mStopRequested) return true;
    }
    return false;
}

bool cFreshPlayer::IsLeftOutside(int32_t row, int32_t column)
{
    cFreshCellPlayer *const cell = mCells[row][column];
    // DEVIATION(ub-fix): 0xb10346 asks the player of an empty place too, through null.
    return cell && cell->IsPlaying() && !IsInWindow(row, column) && !cell->mStopRequested;
}

bool cFreshPlayer::ChooseCellToStop(int32_t *row, int32_t *column)
{
    const int32_t rows = mScore->mRows, columns = mScore->mColumns;
    const uint32_t draw = mRandom->RandomUint32Uniform();
    const int32_t startRow = static_cast<int32_t>(draw >> 8 & 0xff) % rows;
    const int32_t startColumn = static_cast<int32_t>(draw & 0xff) % columns;

    // First one that the window left behind, from the drawn place on.
    for (int32_t i = 0; i < rows; ++i)
        for (int32_t j = 0; j < columns; ++j) {
            const int32_t r = (startRow + i) % rows, c = (startColumn + j) % columns;
            if (!IsLeftOutside(r, c)) continue;
            *row = r;
            *column = c;
            return true;
        }

    // Else any inside, but those that always play. DEVIATION(leak-fix): 0xb10514 / 0xb1052a never free their two lists.
    std::vector<std::pair<int32_t, int32_t>> candidates;
    const int32_t lastRow = GetLastRow(), lastColumn = GetLastColumn();
    for (int32_t r = GetFirstRow(); r <= lastRow; ++r)
        for (int32_t c = GetFirstColumn(); c <= lastColumn; ++c) {
            cFreshCellPlayer *const cell = mCells[r][c];
            if (cell && cell->IsPlaying() && cell->mCell->mChance != cFreshCell::kAlways && !cell->mStopRequested)
                candidates.emplace_back(r, c);
        }
    if (candidates.empty()) return false;
    const auto &chosen = candidates[mRandom->RandomUint32Uniform() % candidates.size()];
    *row = chosen.first;
    *column = chosen.second;
    return true;
}

void cFreshPlayer::StopCell(int32_t row, int32_t column)
{
    mLastStoppedRow = row;
    mLastStoppedColumn = column;
    cFreshCellPlayer *const cell = mCells[row][column];
    if (cell->IsActive()) cell->Stop();
}

bool cFreshPlayer::ToggleCell(int32_t row, int32_t column)
{
    cFreshCellPlayer *const cell = mCells[row][column];
    if (cell->IsActive()) {
        StopCell(row, column);
    } else if (PlaceCell(cell)) {
        cell->SetCell(mScore->mCells[row][column]);
        cell->Play();
    }
    return true;
}

bool cFreshPlayer::PlaceCell(cFreshCellPlayer *cell) { return mGrid.PlaceCell(*cell, mRange, *mRandom); }

int32_t cFreshPlayer::CountActiveCells()
{
    int32_t count = 0;
    ForEachCell([&count](cFreshCellPlayer &cell) { count += cell.IsActive(); });
    return count;
}

int32_t cFreshPlayer::CountStoppingCells()
{
    int32_t count = 0;
    ForEachCell([&count](cFreshCellPlayer &cell) { count += cell.mStopRequested; });
    return count;
}

int32_t cFreshPlayer::CountPlayingCells()
{
    int32_t count = 0;
    ForEachCell([&count](cFreshCellPlayer &cell) { count += cell.IsPlaying(); });
    return count;
}

// ---- voices ----

int32_t cFreshPlayer::GetMaxVoices() { return mScore->mMaxVoices * mIntensity / 100; }

int32_t cFreshPlayer::GetTargetVoices()
{
    const int32_t rowSteps = mScore->mRows != 1 ? mScore->mRows - 1 : 1;
    const int32_t columnSteps = mScore->mColumns != 1 ? mScore->mColumns - 1 : 1;
    const int32_t wanted = (mRow + 1) * mScore->mRowVoices / rowSteps + (mColumn + 1) * mScore->mColumnVoices / columnSteps
                           + mIntensity * mScore->mIntensityVoices / 100;
    return std::min(wanted, mWindowVoices);
}

bool cFreshPlayer::UnidentifiedSlot62()
{
    if (!mLoaded) return true;
    return mPlaying; // the original counts the active and the playing cells first, and drops both numbers
}

// ---- the clock ----

int32_t cFreshPlayer::TickTime(int32_t tick) const
{
    return mTempo == 0 ? -1 : (tick - mFirstTick) * kMillisecondsPerMinute / mTempo;
}

// The beats cells may be started and stopped on: the last of the bar, and five before it.
bool cFreshPlayer::IsChangeBeat() const { return mBeat == mScore->mBeatsPerBar - 1 || mBeat == mScore->mBeatsPerBar - 6; }

void cFreshPlayer::Update(uint32_t)
{
    // The original works the voices out before it looks at mLoaded (0xb11669).
    if (!mLoaded || !mPlaying || mSuspended) return;
    const int32_t targetVoices = GetTargetVoices(), maxVoices = GetMaxVoices();
    const Locked lock;

    ++Statistics().mUpdates;
    int32_t &statisticsStart = StatisticsStart(*mStopwatch);
    if (static_cast<int32_t>(mStopwatch->Elapsed()) - statisticsStart > kStatisticsPeriod) {
        const int32_t lastNow = Statistics().mNow;
        Statistics() = {};
        Statistics().mNow = lastNow;
        statisticsStart = static_cast<int32_t>(mStopwatch->Elapsed());
    }

    const uint32_t now = mStopwatch->Elapsed();
    Statistics().mNow = static_cast<int32_t>(now);
    int32_t wantedGroup = 0; // of the last cell this update stopped: its successor is taken from the same group
    while (static_cast<uint32_t>(TickTime(mTick)) <= now) {
        if (now > kClockRestart) {
            mFirstTick = mBeat = mTick = mScore->mBeatsPerBar;
            mStopwatch->Restart();
            break;
        }
        ++Statistics().mBeats;
        PlayBeat(targetVoices, maxVoices, wantedGroup);
        if (++mBeat > mScore->mBeatsPerBar) mBeat = 1;
        ++mTick;
    }
}

void cFreshPlayer::PlayBeat(int32_t targetVoices, int32_t maxVoices, int32_t &wantedGroup)
{
    if (IsChangeBeat() && !mHold) {
        int32_t row = 0, column = 0;
        bool groupIsLikely = false;
        if (mScore->mWholeWindows && CountPlayingCells() >= targetVoices && ChooseCellToStop(&row, &column)) {
            cFreshCellPlayer &stopping = *mCells[row][column];
            stopping.mStopRequested = true;
            wantedGroup = stopping.mCell->mGroup;
            groupIsLikely = wantedGroup != 0 && stopping.mCell->mChance == kNearlyAlways;
        }

        const int32_t voices = CountActiveCells() - CountStoppingCells();
        if (mIntensity != 0 && !mFading && voices < maxVoices
            && FindCellToStart(&row, &column, wantedGroup, groupIsLikely, voices < targetVoices))
            StartCell(row, column);
    }
    ForEachCell([](cFreshCellPlayer &cell) { cell.Update(); });
}

bool cFreshPlayer::FindCellToStart(int32_t *row, int32_t *column, int32_t group, bool groupIsLikely, bool belowTarget)
{
    ++Statistics().mSearches;
    if (ChooseCellToStart(row, column, group)) return true;
    if (groupIsLikely && (ChooseCellToStart(row, column, group) || ChooseCellToStart(row, column, group))) return true;
    if (!belowTarget) return false;
    ++Statistics().mSearches;
    return ChooseCellToStart(row, column, group);
}

void cFreshPlayer::StartCell(int32_t row, int32_t column)
{
    cFreshCellPlayer *const cell = mCells[row][column];
    if (!PlaceCell(cell)) return;
    ++Statistics().mCellsStarted;
    cell->SetCell(mScore->mCells[row][column]);
    cell->SetExternalSoundSystem(mExternalSystem.Get(), mExternalOwner);
    cell->Play();
    mLastStartedRow = row;
    mLastStartedColumn = column;
}

// ---- settings ----

bool cFreshPlayer::SetUnidentifiedThirdSlider(int32_t value)
{
    if (mLoaded) mUnidentified34 = value;
    return true;
}

bool cFreshPlayer::SetIntensity(int32_t percent)
{
    if (mLoaded) mIntensity = percent;
    return true;
}

bool cFreshPlayer::SetRelative(bool relative)
{
    mGrid.mRelative = relative;
    return true;
}

bool cFreshPlayer::SetDistances(uint32_t minimum, uint32_t maximum)
{
    mRange.mMinDistance = minimum;
    mRange.mMaxDistance = maximum;
    return true;
}

bool cFreshPlayer::SetGridLastColumn(uint32_t column) { return mGrid.SetLastColumn(column); }
bool cFreshPlayer::SetGridLastRow(uint32_t row) { return mGrid.SetLastRow(row); }
bool cFreshPlayer::SetGridPointEnabled(uint32_t column, uint32_t row, bool enabled)
{
    return mGrid.SetPointEnabled(column, row, enabled);
}
bool cFreshPlayer::SetGridPointPosition(uint32_t column, uint32_t row, int32_t x, int32_t y, int32_t z)
{
    return mGrid.SetPointPosition(column, row, x, y, z);
}

void cFreshPlayer::SetResourceKey(const cGZPersistResourceKey &key) { mResourceKey = key; }
cGZPersistResourceKey *cFreshPlayer::GetResourceKey() { return &mResourceKey; }

void cFreshPlayer::SetExternalSoundSystem(fresh::cIExternalSoundSystem *system, void *owner)
{
    mExternalSystem = system;
    mExternalOwner = owner;
}

void cFreshPlayer::SetUnidentified4098(int32_t value) { mUnidentified4098 = value; }

void cFreshPlayer::SetUnidentified6c(int32_t a, int32_t b)
{
    mUnidentified6c = a;
    mUnidentified70 = b;
}
