#pragma once
#include "game/owned.h"
#include "gz/cGZWin.h"
#include "gz/cIGZBuffer.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZStopwatch.h"
#include "ui/cITSWinReiaPlayer.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// The start of a Reia movie, a RIFF file: the file's header, then the "head" chunk. The frames follow it.
struct ReiaMovieHeader {
    static constexpr uint32_t kRiff = 0x46464952; // "RIFF"
    static constexpr uint32_t kReia = 0x61696552; // "Reia"
    static constexpr uint32_t kHead = 0x64616568; // "head"
    static constexpr uint32_t kVersion = 1;
    static constexpr uint32_t kLeastHeadSize = 0x18;

    uint32_t mRiff;
    uint32_t mFileSize;
    uint32_t mFormat;
    uint32_t mHead;
    uint32_t mHeadSize; // of what follows, from the version on
    uint32_t mVersion;
    uint32_t mWidth;
    uint32_t mHeight;
    uint32_t mRate; // a frame lasts mScale / mRate seconds
    uint32_t mScale;
    uint32_t mFrameCount;
};
static_assert(sizeof(ReiaMovieHeader) == 0x2c, "layout");

// Reads a tile's pixels, which are packed in runs: a signed count n, then either n + 1 pixels (three bytes each, blue
// first) or, when n is negative, one pixel that is repeated -n times after the first.
class ReiaRunReader {
public:
    explicit ReiaRunReader(const uint8_t *data) : mNext(data) {}

    uint32_t ReadPixel() { return mRemaining == 0 ? StartRun() : ReadFromRun(); }
    const uint8_t *GetNext() const { return mNext; } // what follows the runs started so far

    uint32_t StartRun(); // 0x741309: the first pixel of the next run

private:
    uint32_t ReadFromRun();

    const uint8_t *mPixel = nullptr; // +0x00: the run's next one
    const uint8_t *mNext;            // +0x04
    int32_t mRemaining = 0;          // +0x08: in the run
    uint32_t mStep = 0;              // +0x0c: from one pixel to the next: 0 while one is repeated
};
static_assert(sizeof(ReiaRunReader) == 0x10, "layout");

#pragma warning(push)
#pragma warning(disable : 4324) // padded for the stopwatch, which the game keeps on 8 bytes

// cTSWinReiaPlayer (COM class 0x8da279cb, 0x168 bytes; RVAs 1.18.0.187): a window that plays a Reia movie, the UI's own
// format for small animations. A frame holds the 32 by 32 tiles that changed, each as differences from what is on the
// screen, so the frames can only be played forward and the frame buffer is all the state there is.
//   +0x00 cGZWin (the game's vtable 0xdf6074)
//   +0xf8 cITSWinReiaPlayer (0xdf632c)
//
// A real class. The game makes one only through the COM factory, which is hooked, so every slot is in effect.
class cTSWinReiaPlayer : public cGZWin, public cITSWinReiaPlayer {
public:
    static constexpr uint32_t kSize = 0x168;
    static constexpr uint32_t kOriginalVTable = 0xdf6074;
    static constexpr uint32_t kOriginalPlayerVTable = 0xdf632c;
    static const void *OwnVTable();
    static const void *OwnPlayerVTable();

    static cITSWinReiaPlayer *__cdecl Create(); // 0x74107c: the COM factory

    cTSWinReiaPlayer();                    // 0x740d7e
    ~cTSWinReiaPlayer() noexcept override; // 0x740ded (deleting: slot 170, 0x740e5a)
    cTSWinReiaPlayer(const cTSWinReiaPlayer &) = delete;
    cTSWinReiaPlayer &operator=(const cTSWinReiaPlayer &) = delete;

    // cIGZUnknown, shared by the two faces.
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x741357
    uint32_t AddRef() override { return cGZWin::AddRef(); }
    uint32_t Release() override { return cGZWin::Release(); }

    // cGZWin
    bool Activate() override;            // slot 4, 0x7412d2
    bool Teardown() override;            // slot 5, 0x741597
    bool Draw() override;                // slot 101, 0x741173
    bool OnTick(uint32_t param1) override; // slot 164, 0x7410c5

    // cITSWinReiaPlayer
    ifaces::cIGZWin *GetWindow() override;                              // slot 3, folded 0x5b8509
    bool Play(const cGZPersistResourceKey *key) override;               // slot 4, 0x7414cb
    void PlayData(const void *movie, uint32_t size) override;           // slot 5, 0x7413af
    bool GetFrameSize(uint32_t *size) override;                         // slot 6, 0x7412be
    uint32_t GetFrameCount() override { return mHeader.mFrameCount; }   // slot 7, folded
    uint32_t GetFrame() override { return mFrame; }                     // slot 8, folded
    void PlayUntil(uint32_t frame) override;                            // slot 9, 0x741390
    uint32_t GetPlayUntil() override { return mPlayUntil; }             // slot 10, folded
    bool IsPlaying() override;                                          // slot 11, 0x7412f5

    void DecodeFrame(); // 0x740e7c: draws the next frame into the frame buffer

    // DEVIATION(init): 0x740d7e leaves everything but the buffer, the stopwatch and the movie's data as the memory was.
    const uint8_t *mPosition = nullptr;           // +0xfc: the next frame in the movie; null when it was no movie
    cRZAutoRefCount<cIGZBuffer> mFrameBuffer;     // +0x100: a whole number of tiles each way
    alignas(8) cRZStopwatch mWatch;               // +0x108: in microseconds, since the last tick
    uint32_t mFrameTime = 0;                      // +0x120: microseconds
    uint32_t mTimeSinceFrame = 0;                 // +0x124
    uint32_t mFrame = 0;                          // +0x128: how many have been decoded
    uint32_t mPlayUntil = 0;                      // +0x12c
    ReiaMovieHeader mHeader{};                    // +0x130
    std::vector<char> mMovie;                     // +0x15c: the one Play loaded

private:
    bool HasFramesToPlay() { return IsPlaying() && mHeader.mFrameCount != 0; }
};
#pragma warning(pop)
static_assert(sizeof(cTSWinReiaPlayer) == cTSWinReiaPlayer::kSize, "size");
static_assert(offsetof(cTSWinReiaPlayer, mPosition) == 0xfc, "layout");
static_assert(offsetof(cTSWinReiaPlayer, mFrameBuffer) == 0x100, "layout");
static_assert(offsetof(cTSWinReiaPlayer, mWatch) == 0x108, "layout");
static_assert(offsetof(cTSWinReiaPlayer, mFrameTime) == 0x120, "layout");
static_assert(offsetof(cTSWinReiaPlayer, mPlayUntil) == 0x12c, "layout");
static_assert(offsetof(cTSWinReiaPlayer, mHeader) == 0x130, "layout");
static_assert(offsetof(cTSWinReiaPlayer, mMovie) == 0x15c, "layout");

extern "C" const OwnedVTable ts2_cTSWinReiaPlayer_vftable;
extern "C" const OwnedVTable ts2_cTSWinReiaPlayer_player_vftable;
inline const void *cTSWinReiaPlayer::OwnVTable() { return &ts2_cTSWinReiaPlayer_vftable; }
inline const void *cTSWinReiaPlayer::OwnPlayerVTable() { return &ts2_cTSWinReiaPlayer_player_vftable; }
