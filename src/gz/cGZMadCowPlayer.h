#pragma once
// The players of MadCow movies ("MAD" files: the intro, the television channels), alone and as a window. RVAs 1.18.0.187.
// The codecs are in gz/MadCowCodec.h.
//
// A movie is a run of chunks, each a tag and its size in bytes (the tag and size included), then:
//   MADk, MADm, MADe  a picture (PictureHeader): complete, predicted from the one before, predicted and never referred to
//   SCHl              the sound's header, tagged values
//   SCCl              how many sound chunks follow
//   SCDl              a stretch of EA ADPCM sound
//   SCEl              the sound's end
// Pictures are kept as they are read and decoded when they are due: by the sound's clock, or by the player's own when it
// plays without sound.
//
// Who makes them: the loading screen's movie starter 0x5c089b (cGZMadCowPlayerWin) and a television channel
// (nTSSG::cVideoBroadcastChannel::Open) through cGZMadCowCOMDirector.
#include "gz/MadCowCodec.h"
#include "gz/PixelFormatConverter.h"
#include "gz/cGZWin.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZFile.h"
#include "gz/cIGZSnd.h"
#include "gz/cIGZSndFaces.h"
#include "gz/cIGZVideoDecoder.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZCriticalSection.h"
#include "rz/cRZStopwatch.h"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <queue>
#include <vector>

class cGZMadCowPlayer : public cIGZVideoDecoder, public gzsnd::cIGZSndDataSource {
public:
    static constexpr uint32_t kModeKeepPlaying = 1;                        // an Open mode: Stop leaves the movie playing

    static cIGZVideoDecoder *__cdecl Create(); // 0xc5a150: class 0x8c361fd8

    cGZMadCowPlayer();                    // 0xc5a680
    ~cGZMadCowPlayer() noexcept override; // 0xc5a9e0; the deleting destructor 0xc5ad10
    cGZMadCowPlayer(const cGZMadCowPlayer &) = delete;
    cGZMadCowPlayer &operator=(const cGZMadCowPlayer &) = delete;

    // cIGZUnknown, shared by both faces. The count is interlocked: the sound system holds the +4 face.
    bool QueryInterface(uint32_t riid, void **out) override; // 0xc5ca20
    uint32_t AddRef() override;                              // 0xc5ad40
    uint32_t Release() override;                             // 0xc5cc30

    // cIGZVideoDecoder (+0)
    bool Init() override;                                          // 0xc5c290
    bool Shutdown() override;                                      // 0xc5ce70
    void Open(cIGZFile *file, uint32_t mode) override;             // 0xc5cad0
    bool SetSound(cIGZSnd *sound) override;                        // 0xc5cd10
    bool Play() override;                                          // 0xc5cf60
    bool Stop() override;                                          // 0xc5d1c0
    bool IsPlaying() override;                                     // 0xc5c6d0
    void SetSoundEnabled(bool enabled) override { mSoundEnabled = enabled; } // 0xc5cc60
    void SetDisplaySize(uint32_t width, uint32_t height) override;  // 0xc5ce50
    bool GetSize(uint32_t *width, uint32_t *height) override;      // 0xc5b800
    bool SetFrameRate(uint32_t) override { return true; }          // the movie has its own
    bool GetFrame(cIGZBuffer **frame) override;                    // 0xc5b570
    bool DrawFrame(cIGZBuffer *target) override;                   // 0xc5b350
    void UnidentifiedSlot17(uint32_t order, uint32_t b, uint32_t c) override; // 0xc5cc70

    // cIGZSndDataSource (+4): the movie's sound track, decoded as it is read
    void SetStream(cIGZPersistDBSerialRecord *) override {}
    bool SetFileName(const char *) override { return false; }
    bool GetFileName(cIGZString *) override { return false; }
    bool Open() override { return true; }
    bool Close() override { return true; }
    bool IsOpen() override { return true; }
    uint32_t GetDataSize() override { return 0xffffffff; } // not known
    uint32_t Read(void *out, uint32_t size) override;      // 0xc5cba0
    bool Rewind() override { return true; }
    const gzsnd::SndDataFormat *GetFormat() override { return &mFormat; } // 0xc5a260
    bool IsSupported() override { return false; }
    bool SetSupported(bool) override { return false; }
    uint32_t GetPosition() override { return 0; }
    bool SetPosition(uint32_t) override { return false; }

protected:
    cRZAutoRefCount<cIGZSnd> &Sound() { return mSound; }
    cRZAutoRefCount<cIGZSndGetElapsedTime> &SoundClock() { return mSoundClock; }

private:
    struct QueuedFile {
        uint32_t mode;
        cRZAutoRefCount<cIGZFile> file;
    };
    // What UnidentifiedSlot17 was given, the lowest order first.
    struct OrderedWords {
        uint32_t order, b, c;
    };
    struct LaterOrder {
        bool operator()(const OrderedWords &a, const OrderedWords &b) const { return a.order > b.order; }
    };
    struct PictureHeader {
        uint32_t type; // the chunk's tag
        uint32_t size;
        uint32_t unidentified8; // UNKNOWN: read with the header; 0xc5beb0 and 0xc5af90, which use the header, pass over it
        uint32_t duration; // milliseconds, 16.16 fixed point
        uint16_t width;
        uint16_t height;
        uint8_t unidentified14; // UNKNOWN: as unidentified8; 0xc5afc2 takes only the byte after it
        uint8_t quantiser;
        uint16_t unidentified16; // UNKNOWN: 0xc5beb0 and 0xc5af90 pass over it too
    };
    static_assert(sizeof(PictureHeader) == 0x18);
    // A picture that has been read but not decoded.
    struct Picture {
        PictureHeader header;
        std::vector<uint8_t> data;
    };

    bool NextFile();                                    // 0xc5cfb0: goes on to the next file opened
    bool ReadNextChunk();                               // 0xc5c740
    bool ReadPicture(uint32_t type);
    void TakePictureHeader(const PictureHeader &header); // 0xc5beb0: a file's first picture
    bool ReadSoundHeader();                             // 0xc5bc30
    bool ReadSoundChunkCount();
    bool ReadSoundChunk();                              // 0xc5ad60
    void SkipChunk();
    bool DecodePicture(const Picture &picture, bool show); // 0xc5af90
    bool PrepareFrame();
    void ShowPicture();

    std::deque<QueuedFile> mFiles; // opened and not yet played
    volatile int32_t mRefCount = 0;
    bool mInitialized = false;
    alignas(8) cRZStopwatch mClock; // in microseconds, from the file's start
    cRZAutoRefCount<cIGZFile> mFile; // the one playing
    cRZCriticalSection mLock;
    cIGZCriticalSection *mSoundSystemLock = nullptr; // the sound system's, taken before mLock when there is one
    uint32_t mFileLength = 0;
    bool mStoppable = false;
    uint32_t mUnidentified58[2] = {}; // UNKNOWN: only 0xc5a680 touches them
    std::priority_queue<OrderedWords, std::vector<OrderedWords>, LaterOrder> mOrderedWords;
    std::vector<uint8_t> mUnidentified70; // UNKNOWN: only made and freed (0xc5a680, 0xc5a9e0)
    std::vector<uint8_t> mPlanes[2];      // the picture being decoded and the one before
    uint32_t mCurrentPlane = 0;
    uint32_t mPreviousPlane = 1;
    bool mNeedsHeader = false; // the file's first picture is still to come
    uint32_t mShownPairs = 0;  // pairs of pixels in a row of the frame
    uint32_t mShownRows = 0;
    uint64_t mPictureTime = 50000; // microseconds
    uint32_t mPicturesDecoded = 0;
    bool mSilenced = false; // UNKNOWN: nothing after 0xc5a680 sets it; Read 0xc5cba0 gives no samples when it is
    cGZRect mSourceArea = {}; // the part of the picture the display size shows; nothing reads it
    uint32_t mPicturesRead = 0;
    uint32_t mPicturesSkipped = 0;
    uint32_t mMostSkipped = 0; // for one frame
    uint32_t mWidth = 0;
    uint32_t mHeight = 0;
    uint32_t mDisplayWidth = 0;
    uint32_t mDisplayHeight = 0;
    cRZAutoRefCount<cIGZBuffer> mFrame;
    std::map<uint32_t, Picture> mPictures; // by their place in the movie
    cRZAutoRefCount<cIGZSnd> mSound;
    cRZAutoRefCount<cIGZSndGetElapsedTime> mSoundClock; // mSound's
    bool mSoundEnabled = true;
    uint32_t mTotalSamples = 0;
    uint32_t mSamplesRead = 0;
    uint32_t mSoundChunks = 0;
    uint32_t mSoundChunksRead = 0;
    std::vector<uint8_t> mChannelData[2]; // a sound chunk before it is decoded
    gzsnd::SndDataFormat mFormat{.mFormatTag = 1, .mChannels = 2, .mSamplesPerSecond = 22050, .mBitsPerSample = 16};
    madcow::SampleRing mSamples;

    friend struct cGZMadCowPlayerLayout;
};

struct cGZMadCowPlayerLayout {
    using T = cGZMadCowPlayer;
    static_assert(sizeof(T) == 0x168);
    static_assert(offsetof(T, mFiles) == 0x08 && offsetof(T, mRefCount) == 0x1c && offsetof(T, mClock) == 0x28);
    static_assert(offsetof(T, mFile) == 0x40 && offsetof(T, mLock) == 0x44 && offsetof(T, mSoundSystemLock) == 0x4c);
    static_assert(offsetof(T, mStoppable) == 0x54 && offsetof(T, mOrderedWords) == 0x60 && offsetof(T, mPlanes) == 0x7c);
    static_assert(offsetof(T, mCurrentPlane) == 0x94 && offsetof(T, mShownPairs) == 0xa0 && offsetof(T, mPictureTime) == 0xa8);
    static_assert(offsetof(T, mSilenced) == 0xb4 && offsetof(T, mSourceArea) == 0xb8 && offsetof(T, mPicturesRead) == 0xc8);
    static_assert(offsetof(T, mWidth) == 0xd4 && offsetof(T, mFrame) == 0xe4 && offsetof(T, mPictures) == 0xe8);
    static_assert(offsetof(T, mSound) == 0xf0 && offsetof(T, mSoundEnabled) == 0xf8 && offsetof(T, mTotalSamples) == 0xfc);
    static_assert(offsetof(T, mChannelData) == 0x10c && offsetof(T, mFormat) == 0x124 && offsetof(T, mSamples) == 0x138);
};

// A player that is also a window, which shows the movie over its whole area. Counted as a window.
class cGZMadCowPlayerWin : public cGZMadCowPlayer, public cGZWin {
public:
    static cIGZVideoDecoder *__cdecl Create(); // 0xc5a170: class 0x8c466cf9

    ~cGZMadCowPlayerWin() noexcept override = default; // the deleting destructor 0xc5a060

    bool QueryInterface(uint32_t riid, void **out) override;  // 0xc5ca80
    uint32_t AddRef() override { return cGZWin::AddRef(); }   // 0x15e520, the window's
    uint32_t Release() override { return cGZWin::Release(); } // 0x932619, the window's

    // The decoder's Init and Shutdown are the window's Activate and Teardown, which its parent calls.
    bool Init() override;     // 0xc5c310
    bool Shutdown() override; // 0xc5cf10
    bool Activate() override { return Init(); }
    bool Teardown() override { return Shutdown(); }
    void SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom) override; // 0xc5a2f0
    bool Draw() override;                                                            // 0xc5b430

private:
    cRZAutoRefCount<cIGZBuffer> mPicture; // the last frame drawn

    friend struct cGZMadCowPlayerWinLayout;
};

struct cGZMadCowPlayerWinLayout {
    static_assert(sizeof(cGZMadCowPlayerWin) == 0x268);
    static_assert(offsetof(cGZMadCowPlayerWin, mPicture) == 0x260);
};

namespace gzpixel {

// 0x9cdde0 (__thiscall on the converter, ret 8): the pixels of `source` into the same place in `target`, as many as both
// have. False when either cannot be locked.
bool ConvertBuffer(const PixelFormatConverter &converter, cIGZBuffer *target, cIGZBuffer *source);

} // namespace gzpixel
