#include "ui/cTSWinReiaPlayer.h"

#include "game/vtable.h"
#include "gz/cGZBuffer.h"
#include "gz/cGZDrawContext.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cRZCursor.h" // ColorFormatBits
#include "ifaces/cIGZWin.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h" // GZCOM

#include <algorithm>
#include <cstring>

#pragma comment(linker, "/alternatename:_ts2_cTSWinReiaPlayer_vftable=??_7cTSWinReiaPlayer@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinReiaPlayer_player_vftable=??_7cTSWinReiaPlayer@@6BcITSWinReiaPlayer@@@")

namespace {

constexpr int32_t kStopwatchMicroseconds = 3;
constexpr uint32_t kMicrosecondsPerSecond = 1000000;
constexpr uint32_t kMostFramesBehind = 4; // a tick decodes no more than this many

constexpr uint32_t kTileSize = 32;
constexpr uint32_t kPixelFormat = 9; // 32 bits
constexpr uint32_t kLockToClear = 0x8001;
constexpr uint32_t kLockToDecode = 0x8040;

constexpr uint32_t kOpaqueBlack = 0xff000000;

// A chunk of the movie: its tag, its size, then that many bytes, padded to an even number.
struct Chunk {
    static constexpr uint32_t kFrame = 0x656d7266; // "frme"

    uint32_t mTag;
    uint32_t mSize;

    const uint8_t *Data() const { return reinterpret_cast<const uint8_t *>(this + 1); }
    const uint8_t *End() const { return Data() + ((mSize + 1) & ~1u); }
};

uint32_t TilesAcross(uint32_t pixels) { return (pixels + kTileSize - 1) / kTileSize; }
uint32_t RoundUpToTiles(uint32_t pixels) { return TilesAcross(pixels) * kTileSize; }

uint32_t PixelAt(const uint8_t *bytes) { return bytes[0] | bytes[1] << 8 | bytes[2] << 16; }

// Adds the three colour bytes of the two pixels, each byte on its own, and makes the result opaque.
uint32_t AddPixels(uint32_t pixel, uint32_t difference)
{
    const uint32_t low = (difference & 0x7f7f7f) + (pixel & 0x7f7f7f);
    return (low ^ ((difference ^ pixel) & 0x808080)) | kOpaqueBlack;
}

bool IsPlayableMovie(const ReiaMovieHeader &header)
{
    return header.mRiff == ReiaMovieHeader::kRiff && header.mFormat == ReiaMovieHeader::kReia &&
           header.mHead == ReiaMovieHeader::kHead && header.mHeadSize >= ReiaMovieHeader::kLeastHeadSize &&
           header.mVersion == ReiaMovieHeader::kVersion;
}

} // namespace

// ---- life cycle ----

// 0x74107c
cITSWinReiaPlayer *__cdecl cTSWinReiaPlayer::Create() { return new cTSWinReiaPlayer; }

// 0x740d7e
cTSWinReiaPlayer::cTSWinReiaPlayer() { mWatch.Construct(kStopwatchMicroseconds); }

// 0x740ded
cTSWinReiaPlayer::~cTSWinReiaPlayer() noexcept {}

// 0x741357
bool cTSWinReiaPlayer::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cITSWinReiaPlayer::kIID) return cGZWin::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinReiaPlayer *>(this);
    AddRef();
    return true;
}

// 0x7412d2
bool cTSWinReiaPlayer::Activate()
{
    if (!cGZWin::Activate()) return false;
    SetFlag(kFlagTimerWindow, 1);
    return true;
}

// 0x741597
bool cTSWinReiaPlayer::Teardown()
{
    mFrameBuffer = nullptr;
    return cGZWin::Teardown();
}

// ---- playing ----

ifaces::cIGZWin *cTSWinReiaPlayer::GetWindow() { return As<ifaces::cIGZWin>(static_cast<cIGZWin *>(this)); }

// 0x7414cb: true once the movie was found, whether or not it could be read.
bool cTSWinReiaPlayer::Play(const cGZPersistResourceKey *key)
{
    cRZAutoRefCount<cIGZPersistResourceManager> resources;
    QueryServiceInto<kPersistResourceManagerService, kPersistResourceManagerIid>(resources.AsPPVoid());
    if (!resources) return false;

    cRZAutoRefCount<cIGZPersistDBRecord> record;
    if (!resources->OpenRecord(*key, record.AsOut(), 0)) return false;
    const uint32_t size = record->GetSize();
    mMovie.resize(size);
    const bool isRead = static_cast<uint8_t>(record->ReadBytes(mMovie.data(), size)) != 0;
    record->Close();
    record = nullptr;
    if (isRead) PlayData(mMovie.data(), size);
    return true;
}

// 0x7413af
void cTSWinReiaPlayer::PlayData(const void *movie, uint32_t)
{
    const auto &header = *static_cast<const ReiaMovieHeader *>(movie);
    if (!IsPlayableMovie(header)) {
        mPosition = nullptr;
        return;
    }
    mHeader = header;
    mPosition = reinterpret_cast<const uint8_t *>(&header.mVersion) + header.mHeadSize;

    const uint32_t width = RoundUpToTiles(mHeader.mWidth);
    const uint32_t height = RoundUpToTiles(mHeader.mHeight);
    GZCOM()->GetClassObject(cGZBuffer::kClassId, cIGZBuffer::kIid, mFrameBuffer.AsPPVoid());
    mFrameBuffer->Init(width, height, kPixelFormat, ColorFormatBits(kPixelFormat));
    if (mFrameBuffer->Lock(kLockToClear)) {
        mFrameBuffer->Fill(0, nullptr);
        mFrameBuffer->Unlock(kLockToClear);
    }

    mFrameTime = static_cast<uint32_t>(uint64_t{mHeader.mScale} * kMicrosecondsPerSecond / mHeader.mRate);
    mTimeSinceFrame = 0;
    mWatch.Restart();
    mPlayUntil = UINT32_MAX;
    mFrame = 0;
}

// 0x7412be
bool cTSWinReiaPlayer::GetFrameSize(uint32_t *size)
{
    size[0] = mHeader.mWidth;
    size[1] = mHeader.mHeight;
    return true;
}

// 0x741390
void cTSWinReiaPlayer::PlayUntil(uint32_t frame)
{
    mPlayUntil = frame;
    if (IsPlaying()) mWatch.Start();
}

// 0x7412f5
bool cTSWinReiaPlayer::IsPlaying() { return mFrame <= std::min(mHeader.mFrameCount - 1, mPlayUntil); }

// 0x7410c5: decodes the frames that have become due.
bool cTSWinReiaPlayer::OnTick(uint32_t)
{
    if (!IsPlaying() || !mWatch.IsRunning() || mHeader.mFrameCount == 0) return false;

    const uint32_t elapsed = mWatch.Elapsed();
    mWatch.Restart();
    mTimeSinceFrame = std::min(mTimeSinceFrame + elapsed, kMostFramesBehind * mFrameTime);
    while (mTimeSinceFrame >= mFrameTime) {
        mTimeSinceFrame -= mFrameTime;
        DecodeFrame();
        if (!IsPlaying()) {
            mWatch.Stop();
            break;
        }
    }
    return true;
}

// 0x741173: the frame buffer stretched over the window.
bool cTSWinReiaPlayer::Draw()
{
    if (mFrame == 0 && HasFramesToPlay()) DecodeFrame();

    mDrawContext->ResetState();
    if (IsFlagSet(kFlagTinted)) {
        uint32_t tint = kOpaqueBlack;
        GetTag(&tint);
        mDrawContext->SetColor(tint);
    }

    const int32_t *const area = GetAreaPtr();
    const cGZRect target{0, 0, area[2] - area[0], area[3] - area[1]};
    mDrawContext->SetTexture(mFrameBuffer.Get(), 0.0f, 0.0f,
                             static_cast<float>(target.right) / static_cast<float>(mHeader.mWidth),
                             static_cast<float>(target.bottom) / static_cast<float>(mHeader.mHeight));
    mDrawContext->FillRect(&target);
    mDrawContext->ClearTexture();
    return true;
}

// ---- decoding ----

// 0x741309
uint32_t ReiaRunReader::StartRun()
{
    const int32_t count = static_cast<int8_t>(*mNext);
    mPixel = mNext + 1;
    if (count < 0) {
        mNext = mPixel + 3;
        mRemaining = -count;
        mStep = 0;
    } else {
        mNext = mPixel + 3 * count + 3;
        mRemaining = count;
        mStep = 3;
    }
    const uint32_t pixel = PixelAt(mPixel);
    mPixel += mStep;
    return pixel;
}

__forceinline uint32_t ReiaRunReader::ReadFromRun()
{
    const uint32_t pixel = PixelAt(mPixel);
    mPixel += mStep;
    --mRemaining;
    return pixel;
}

// 0x740e7c: anything but a frame where the next one should be ends the movie.
void cTSWinReiaPlayer::DecodeFrame()
{
    const auto *const chunk = reinterpret_cast<const Chunk *>(mPosition);
    if (chunk->mTag != Chunk::kFrame) {
        mWatch.Stop();
        return;
    }
    mPosition = chunk->End();

    if (!mFrameBuffer->Lock(kLockToDecode)) return;
    auto *tileRow = static_cast<uint8_t *>(mFrameBuffer->GetColorSurfaceBits());
    const uint32_t stride = mFrameBuffer->GetColorSurfaceStride();
    const uint32_t columns = TilesAcross(mHeader.mWidth);
    const uint32_t rows = TilesAcross(mHeader.mHeight);
    const uint8_t *data = chunk->Data();
    bool hasChanged = false;
    for (uint32_t row = 0; row < rows; ++row, tileRow += kTileSize * stride) {
        for (uint32_t column = 0; column < columns; ++column) {
            const bool isTileChanged = *data++ != 0;
            if (!isTileChanged) continue;
            hasChanged = true;
            ReiaRunReader runs(data);
            uint8_t *line = tileRow + column * kTileSize * sizeof(uint32_t);
            for (uint32_t y = 0; y < kTileSize; ++y, line += stride) {
                auto *const pixels = reinterpret_cast<uint32_t *>(line);
                for (uint32_t x = 0; x < kTileSize; ++x) pixels[x] = AddPixels(pixels[x], runs.ReadPixel());
            }
            data = runs.GetNext();
        }
    }
    mFrameBuffer->Unlock(kLockToDecode);
    ++mFrame;
    if (hasChanged) Invalidate();
}
