#include "gz/cGZMadCowPlayer.h"

#include "gz/BufferPixelFormat.h"
#include "gz/cGZDrawContext.h"
#include "gz/cHitTrackPlayerServices.h" // SoundSystemRef
#include "gz/cIGZCOM.h"
#include "gz/cIGZWin.h"
#include "gz/cRZCursor.h" // GetGraphicSystem
#include "ifaces/cIGZGraphicSystem.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/cRZLock.h"
#include "rz/cRZRefCount.h" // RZAtomicAdd

#include <algorithm>
#include <utility>

namespace {

constexpr uint32_t kUnknownIid = 1; // cIGZUnknown
constexpr uint32_t kBufferClass = 0xc470d325;
constexpr uint32_t kSoundClass = 0xa99b181a;

constexpr uint32_t Tag(const char (&name)[5])
{
    return static_cast<uint32_t>(name[0]) | static_cast<uint32_t>(name[1]) << 8 | static_cast<uint32_t>(name[2]) << 16 |
           static_cast<uint32_t>(name[3]) << 24;
}
constexpr uint32_t kKeyPicture = Tag("MADk");
constexpr uint32_t kPredictedPicture = Tag("MADm");
constexpr uint32_t kUnreferredPicture = Tag("MADe"); // the next picture is predicted from the one before it
constexpr uint32_t kSoundHeader = Tag("SCHl");
constexpr uint32_t kSoundCount = Tag("SCCl");
constexpr uint32_t kSoundData = Tag("SCDl");
constexpr uint32_t kSoundEnd = Tag("SCEl");

constexpr uint32_t kFullVolume = 0x400;
constexpr uint32_t kSamplesBeforePlaying = 133770; // about three seconds of stereo
constexpr uint32_t kReadLock = 0x8010, kDrawLock = 0x8040; // cIGZBuffer::Lock's flags

// As the original, which keeps both in statics, every player shares these: there is one screen, and one picture is decoded
// at a time.
madcow::ColourTables sColours;
madcow::PictureDecoder sDecoder;

// The sound system's lock, for a player that has it. Its thread holds it while it asks a player for samples.
class SoundSystemLock {
public:
    explicit SoundSystemLock(cIGZCriticalSection *lock) : mLock(lock)
    {
        if (mLock) mLock->Lock();
    }
    ~SoundSystemLock() { Unlock(); }
    SoundSystemLock(const SoundSystemLock &) = delete;
    SoundSystemLock &operator=(const SoundSystemLock &) = delete;

    void Unlock()
    {
        if (mLock) mLock->Unlock();
        mLock = nullptr;
    }

private:
    cIGZCriticalSection *mLock;
};

} // namespace

// ---- cGZMadCowPlayer ----

cIGZVideoDecoder *__cdecl cGZMadCowPlayer::Create() { return new cGZMadCowPlayer; }

cGZMadCowPlayer::cGZMadCowPlayer()
{
    constexpr int32_t kMicroseconds = 3;
    mClock.Construct(kMicroseconds);
}

cGZMadCowPlayer::~cGZMadCowPlayer() noexcept { cGZMadCowPlayer::Shutdown(); }

bool cGZMadCowPlayer::QueryInterface(uint32_t riid, void **out)
{
    switch (riid) {
    case kUnknownIid:
    case cIGZVideoDecoder::kIid: *out = static_cast<cIGZVideoDecoder *>(this); break;
    case gzsnd::cIGZSndDataSource::kIid: *out = static_cast<gzsnd::cIGZSndDataSource *>(this); break;
    default: return false;
    }
    AddRef();
    return true;
}

uint32_t cGZMadCowPlayer::AddRef() { return RZAtomicAdd(&mRefCount, 1); }

uint32_t cGZMadCowPlayer::Release()
{
    const int32_t count = RZAtomicAdd(&mRefCount, -1);
    if (count == 0) delete this;
    return count;
}

bool cGZMadCowPlayer::Init()
{
    if (mInitialized) return true;
    cGZColorType screen;
    GetGraphicSystem()->GetScreenColorType(&screen);
    sColours.Fill(screen.bits);
    SoundSystemRef soundSystem;
    if (soundSystem.Get()) mSoundSystemLock = soundSystem->GetLock();
    mInitialized = true;
    return true;
}

// The files opened and not played go with their queue (0xc5d970).
bool cGZMadCowPlayer::Shutdown()
{
    if (!mInitialized) return true;
    {
        SoundSystemLock soundLock(mSoundSystemLock);
        mFile = nullptr;
        mFiles.clear();
        SetSound(nullptr);
    }
    mSoundSystemLock = nullptr;
    mFrame = nullptr;
    mInitialized = false;
    return true;
}

void cGZMadCowPlayer::Open(cIGZFile *file, uint32_t mode)
{
    if (!mInitialized) cGZMadCowPlayer::Init();
    if (file) file->SeekToBegin();
    mFiles.push_back({mode, cRZAutoRefCount<cIGZFile>(file)});
}

bool cGZMadCowPlayer::SetSound(cIGZSnd *sound)
{
    SoundSystemLock soundLock(mSoundSystemLock);
    if (!sound && mSound) {
        cRZAutoRefCount<cIGZSndDataSourceHolder> holder;
        if (mSound->QueryInterface(cIGZSndDataSourceHolder::kIid, holder.AsPPVoid())) {
            holder->SetDataSource(nullptr, 2);
            mSound->Shutdown();
        }
    }
    mSound = sound;
    if (!mSound) {
        mSoundClock = nullptr;
        return true;
    }
    cRZAutoRefCount<cIGZSndDataSourceHolder> holder;
    if (mSound->QueryInterface(cIGZSndDataSourceHolder::kIid, holder.AsPPVoid())) {
        holder->SetDataSource(static_cast<gzsnd::cIGZSndDataSource *>(this), 1);
        mSound->Init();
    }
    mSound->QueryInterface(cIGZSndGetElapsedTime::kIid, mSoundClock.AsPPVoid());
    return true;
}

bool cGZMadCowPlayer::Play()
{
    cRZLock lock(&mLock);
    if (mFile) return false;
    mPicturesDecoded = 0;
    return NextFile();
}

bool cGZMadCowPlayer::NextFile()
{
    SoundSystemLock soundLock(mSoundSystemLock);
    cRZLock lock(&mLock);
    if (mSoundEnabled && !SoundSystemRef().Get()) mSoundEnabled = false;
    if (!mFiles.empty()) {
        mStoppable = (mFiles.front().mode & kModeKeepPlaying) == 0;
        mFile = mFiles.front().file;
        mFiles.pop_front();
        if (!mFile->IsOpen()) return false;
        mFile->SeekToPosition(0);
        mFileLength = mFile->Length();
        mNeedsHeader = true;
        mClock.Restart();
        if (mSoundEnabled && mSound && !mSound->IsPlaying()) mSound->Play(kFullVolume, 0, 1);
    }
    mTotalSamples = mSamplesRead = 0;
    mSoundChunks = mSoundChunksRead = 0;
    return true;
}

bool cGZMadCowPlayer::Stop()
{
    SoundSystemLock soundLock(mSoundSystemLock);
    cRZLock lock(&mLock);
    if (mStoppable && mFile) {
        mFile = nullptr;
        if (mSound) {
            mSound->Stop();
            mSound = nullptr;
        }
        mOrderedWords = {};
    }
    return true;
}

bool cGZMadCowPlayer::IsPlaying()
{
    SoundSystemLock soundLock(mSoundSystemLock);
    cRZLock lock(&mLock);
    if (mSoundEnabled) return mSound && mSound->IsPlaying();
    return mFile && static_cast<uint32_t>(mFile->Position()) < mFileLength;
}

void cGZMadCowPlayer::SetDisplaySize(uint32_t width, uint32_t height)
{
    mDisplayWidth = width;
    mDisplayHeight = height;
}

void cGZMadCowPlayer::UnidentifiedSlot17(uint32_t order, uint32_t b, uint32_t c) { mOrderedWords.push({order, b, c}); }

// ---- Reading ----

// Before a movie has begun its size is looked up in the first file's first chunks, which stay read. As in the original there
// must be a file opened by then: 0xc5b828 takes the queue's front without asking whether there is one.
bool cGZMadCowPlayer::GetSize(uint32_t *width, uint32_t *height)
{
    constexpr int32_t kChunksToTry = 100;
    if (mWidth == 0 || mHeight == 0) {
        cRZLock lock(&mLock);
        mFile = mFiles.front().file;
        if (!mFile || !mFile->IsOpen()) return false;
        mFile->SeekToPosition(0);
        mFileLength = mFile->Length();
        mNeedsHeader = true;
        for (int32_t i = 0; i < kChunksToTry; ++i) {
            ReadNextChunk();
            if (mWidth != 0 || mHeight != 0) break;
        }
        mFile = nullptr;
    }
    if (mWidth == 0 && mHeight == 0) return false;
    *width = mWidth;
    *height = mHeight;
    return true;
}

// The next chunk of the file. After its last one, or one that cannot be read, the next file begins.
// ORIGINAL-BUG: a file that is not open, is empty or has one to three bytes left stays the current one; Read and
// GetFrame then never return (0xc5c740).
bool cGZMadCowPlayer::ReadNextChunk()
{
    cRZLock lock(&mLock);
    uint32_t type = 0;
    if (!mFile || !mFile->Read(&type, sizeof(type))) return false;
    bool read = true;
    switch (type) {
    case kKeyPicture:
    case kPredictedPicture:
    case kUnreferredPicture: read = ReadPicture(type); break;
    case kSoundHeader: read = ReadSoundHeader(); break;
    case kSoundCount: read = ReadSoundChunkCount(); break;
    case kSoundData: read = ReadSoundChunk(); break;
    case kSoundEnd: {
        uint32_t size;
        mFile->Read(&size, sizeof(size));
        break;
    }
    default: SkipChunk(); break;
    }
    if (!read || static_cast<uint32_t>(mFile->Position()) >= mFileLength) {
        mFile = nullptr;
        NextFile();
    }
    return read;
}

bool cGZMadCowPlayer::ReadPicture(uint32_t type)
{
    constexpr uint32_t kReadAhead = 4; // the decoder looks past the picture's end

    // DEVIATION(ub-fix): 0xc5c740 enters the picture before it is read, and goes on to decode what there is of one cut short.
    Picture picture;
    picture.header.type = type;
    if (!mFile->Read(&picture.header.size, sizeof(PictureHeader) - offsetof(PictureHeader, size))) return false;
    mWidth = picture.header.width;
    mHeight = picture.header.height;
    if (mNeedsHeader) TakePictureHeader(picture.header);
    const uint32_t size = picture.header.size - sizeof(PictureHeader);
    picture.data.resize(size + kReadAhead);
    if (!mFile->Read(picture.data.data(), size)) return false;
    mPictures[mPicturesRead++] = std::move(picture);
    return true;
}

// Makes ready for pictures of the header's size: a sound to play if nobody gave one, the planes, the picture's time, and how
// much of a picture is shown.
void cGZMadCowPlayer::TakePictureHeader(const PictureHeader &header)
{
    SoundSystemLock soundLock(mSoundSystemLock);
    if (!mSound) {
        cRZAutoRefCount<cIGZSnd> sound;
        if (GZCOM()->GetClassObject(kSoundClass, cIGZSnd::kIid, sound.AsPPVoid())) SetSound(sound.Get());
    }

    mWidth = header.width;
    mHeight = header.height;
    if (mDisplayWidth == 0) {
        mDisplayWidth = mWidth;
        mDisplayHeight = mHeight;
    }
    // The picture scaled to fit the display.
    uint32_t fittedWidth = mWidth, fittedHeight = mHeight;
    if (mWidth != 0 || mHeight != 0) {
        const float scale = std::min(static_cast<float>(mDisplayWidth) / static_cast<float>(mWidth),
                                     static_cast<float>(mDisplayHeight) / static_cast<float>(mHeight));
        fittedWidth = static_cast<uint32_t>(static_cast<float>(mWidth) * scale);
        fittedHeight = static_cast<uint32_t>(static_cast<float>(mHeight) * scale);
    }
    if (fittedWidth > mDisplayWidth || fittedHeight > mDisplayHeight) {
        const float scale = std::max(static_cast<float>(mWidth) / static_cast<float>(mDisplayWidth),
                                     static_cast<float>(mHeight) / static_cast<float>(mDisplayHeight));
        mSourceArea = {0, 0, static_cast<int32_t>(static_cast<float>(mDisplayWidth) * scale),
                       static_cast<int32_t>(static_cast<float>(mDisplayHeight) * scale)};
    } else {
        mSourceArea = {0, 0, static_cast<int32_t>(fittedWidth), static_cast<int32_t>(fittedHeight)};
    }

    for (std::vector<uint8_t> &plane : mPlanes) plane.resize(mWidth * mHeight * 2);
    mCurrentPlane = 1;
    mPreviousPlane = 0;
    // Pictures are not scaled when they are shown: a display smaller than they are cuts them off.
    mShownPairs = std::min(mWidth, fittedWidth) / 2;
    mShownRows = std::min(mHeight, fittedHeight);
    mNeedsHeader = false;
    mPictureTime = uint64_t{header.duration} * 1000 >> 16;
}

bool cGZMadCowPlayer::ReadSoundHeader()
{
    // The values by tag. Each has its length in a byte, then its bytes, the highest first.
    enum : uint8_t { kChannels = 0x82, kSampleRate = 0x84, kTotalSamples = 0x85, kCodec = 0xa0, kEnd = 0xff };
    enum : uint8_t { kInfoBegins = 0xfc, kDataBegins = 0xfd }; // tags with no value
    constexpr uint32_t kAdpcm = 10;
    constexpr size_t kPlatform = 4; // the header's own tag and the platform it is for

    cRZLock lock(&mLock);
    uint32_t size = 0;
    if (!mFile->Read(&size, sizeof(size))) return false;
    std::vector<uint8_t> values(size - 2 * sizeof(uint32_t));
    if (!mFile->Read(values.data(), static_cast<uint32_t>(values.size()))) return false;

    mTotalSamples = mSamplesRead = 0;
    mSoundChunks = mSoundChunksRead = 0;
    bool known = true;
    const uint8_t *next = values.data() + kPlatform;
    const uint8_t *const end = values.data() + values.size();
    const auto readValue = [&next] {
        uint32_t value = 0;
        for (uint8_t length = *next++; length != 0; --length) value = value << 8 | *next++;
        return value;
    };
    while (next != end) {
        const uint8_t tag = *next++;
        if (tag == kEnd) break;
        switch (tag) {
        case kInfoBegins:
        case kDataBegins: break;
        case kChannels: mFormat.mChannels = static_cast<uint16_t>(readValue()); break;
        case kSampleRate: mFormat.mSamplesPerSecond = readValue(); break;
        case kTotalSamples: mTotalSamples = readValue(); break;
        case kCodec: known = readValue() == kAdpcm && known; break;
        default: readValue(); break;
        }
    }
    mFormat.mBlockAlign = static_cast<uint16_t>(mFormat.mBitsPerSample * mFormat.mChannels / 8);
    mFormat.mBytesPerSecond = mFormat.mBlockAlign * mFormat.mSamplesPerSecond;
    mSamples.Reset();
    return known;
}

bool cGZMadCowPlayer::ReadSoundChunkCount()
{
    uint32_t size;
    return mFile->Read(&size, sizeof(size)) && mFile->Read(&mSoundChunks, sizeof(mSoundChunks));
}

// A stretch of sound: its size and number of samples, where each channel begins, then the channels. The sound starts to play
// once enough is waiting.
bool cGZMadCowPlayer::ReadSoundChunk()
{
    SoundSystemLock soundLock(mSoundSystemLock);
    cRZLock lock(&mLock);
    uint32_t size = 0, samples = 0;
    if (!mFile || !mFile->Read(&size, sizeof(size)) || !mFile->Read(&samples, sizeof(samples))) return false;
    const uint32_t channels = mFormat.mChannels;
    mSamplesRead += samples;
    ++mSoundChunksRead;

    uint32_t offsets[3] = {}; // one more than there are channels: the end
    for (uint32_t i = 0; i < channels; ++i)
        if (!mFile->Read(&offsets[i], sizeof(offsets[i]))) return false;
    offsets[channels] = size - (3 + channels) * sizeof(uint32_t);
    uint32_t bytes = 0; // of one channel: they are all as long
    if (offsets[1] > offsets[0])
        bytes = offsets[1] - offsets[0] - sizeof(uint32_t);
    else if (channels == 2 && offsets[2] > offsets[1])
        bytes = offsets[2] - offsets[1] - sizeof(uint32_t);
    for (uint32_t i = 0; i < channels; ++i) {
        uint32_t history; // the channel's last two samples, which the decoder has already
        mChannelData[i].resize(bytes);
        if (!mFile->Read(&history, sizeof(history)) || !mFile->Read(mChannelData[i].data(), bytes)) return false;
    }
    if (!mSoundEnabled) return true;

    const uint32_t blocks = bytes / madcow::SampleRing::kBytesPerBlock;
    const bool room = channels == 2 ? mSamples.DecodeStereo(mChannelData[0].data(), mChannelData[1].data(), blocks)
                                    : mSamples.DecodeMono(mChannelData[0].data(), blocks);
    if (room && !mSound->IsPlaying() && mSamples.Held() > kSamplesBeforePlaying) mSound->Play(kFullVolume, 0, 1);
    return true;
}

// A chunk of another kind. Unlike the others' sizes, its size is taken to be in words.
void cGZMadCowPlayer::SkipChunk()
{
    uint32_t words = 0;
    if (mFile->Read(&words, sizeof(words)))
        mFile->SeekToRelativePosition(static_cast<int32_t>(words * sizeof(uint32_t) - 2 * sizeof(uint32_t)));
}

// Called on the sound system's thread.
uint32_t cGZMadCowPlayer::Read(void *out, uint32_t size)
{
    cRZLock lock(&mLock);
    if (!mFile || mSilenced) return 0;
    while (mFile && mSamples.Held() < size) ReadNextChunk();
    return mSamples.Take(out, size);
}

// ---- Showing ----

// The picture that is due. It and those before it are let go (0xc5a940).
bool cGZMadCowPlayer::GetFrame(cIGZBuffer **frame)
{
    SoundSystemLock soundLock(mSoundSystemLock);
    cRZLock lock(&mLock);
    if (!IsPlaying()) {
        soundLock.Unlock();
        return false;
    }
    uint32_t elapsed = 0; // microseconds
    if (mSoundEnabled) {
        mSoundClock->GetElapsedTime(&elapsed);
        elapsed *= 1000;
    } else {
        elapsed = mClock.Elapsed();
    }
    const uint32_t due = static_cast<uint32_t>(elapsed / mPictureTime);
    while (mFile && mPicturesRead <= due) ReadNextChunk();
    soundLock.Unlock();

    constexpr uint32_t kNone = 0xffffffff;
    uint32_t lastComplete = kNone, skipped = 0;
    for (const auto &[number, picture] : mPictures) {
        if (mSoundEnabled && number > due) return false; // the due picture has been shown
        if (picture.header.type == kKeyPicture) lastComplete = number;
        if (number == due) break;
        ++mPicturesSkipped;
        ++skipped;
    }
    mMostSkipped = std::max(mMostSkipped, skipped);
    // What comes before a complete picture need not be decoded.
    if (lastComplete != kNone) mPictures.erase(mPictures.begin(), mPictures.find(lastComplete));
    while (!mPictures.empty() && mPictures.begin()->first <= due) {
        const auto next = mPictures.begin();
        DecodePicture(next->second, next->first == due);
        mPictures.erase(next);
    }
    *frame = mFrame.Get();
    if (mFrame) mFrame->AddRef();
    return static_cast<bool>(mFrame);
}

bool cGZMadCowPlayer::DecodePicture(const Picture &picture, bool show)
{
    constexpr uint32_t kMacroblock = madcow::PictureDecoder::kMacroblock;
    constexpr uint32_t kBytesPerPixel = 2;

    mWidth = picture.header.width;
    mHeight = picture.header.height;
    sDecoder.StartPicture(reinterpret_cast<const uint16_t *>(picture.data.data()), picture.header.type != kKeyPicture,
                          picture.header.quantiser);
    const uint8_t *previous = mPlanes[mPreviousPlane].data();
    uint8_t *current = mPlanes[mCurrentPlane].data();
    for (uint32_t y = 0; y < mHeight; y += kMacroblock) {
        for (uint32_t x = 0; x < mWidth; x += kMacroblock)
            sDecoder.DecodeMacroblock(previous + x * kBytesPerPixel, current + x * kBytesPerPixel, mWidth);
        previous += mWidth * kBytesPerPixel * kMacroblock;
        current += mWidth * kBytesPerPixel * kMacroblock;
    }
    if (show) {
        if (!PrepareFrame()) return false;
        ShowPicture();
    }
    if (picture.header.type != kUnreferredPicture) std::swap(mCurrentPlane, mPreviousPlane);
    ++mPicturesDecoded;
    return true;
}

// Makes a new frame buffer unless there is one of the picture's size.
bool cGZMadCowPlayer::PrepareFrame()
{
    if (mFrame && (mFrame->GetWidth() != mWidth || mFrame->GetHeight() != mHeight)) {
        mFrame->Shutdown();
        mFrame = nullptr;
    }
    if (mFrame) return true;
    constexpr uint32_t kScreenFormat = 1;
    cRZAutoRefCount<cIGZBuffer> frame;
    if (!GZCOM()->GetClassObject(kBufferClass, cIGZBuffer::kIid, frame.AsPPVoid())) return false;
    if (!frame->Init(mWidth, mHeight, kScreenFormat, 0)) return false;
    mFrame = frame;
    return true;
}

// The current plane's pixels into the frame buffer.
void cGZMadCowPlayer::ShowPicture()
{
    const uint32_t stride = mFrame->GetColorSurfaceStride();
    mFrame->Lock(kDrawLock);
    auto *out = static_cast<uint8_t *>(mFrame->GetColorSurfaceBits());
    const uint8_t *source = mPlanes[mCurrentPlane].data();
    const bool words = mFrame->GetBitsPerPixel() == 32;
    const int32_t pairs = static_cast<int32_t>(mShownPairs);
    for (uint32_t row = 0; row < mShownRows; ++row, source += mWidth * 2, out += stride) {
        if (words)
            sColours.ConvertRow32(source, reinterpret_cast<uint32_t *>(out), pairs);
        else
            sColours.ConvertRow16(source, reinterpret_cast<uint16_t *>(out), pairs, row);
    }
    mFrame->Unlock(kDrawLock);
}

bool cGZMadCowPlayer::DrawFrame(cIGZBuffer *target)
{
    cRZAutoRefCount<cIGZBuffer> frame;
    if (!GetFrame(frame.AsOut())) return true;
    frame->Lock(kReadLock);
    const gzpixel::PixelFormatDesc from = gzpixel::NativeFormatOf(frame.Get());
    const gzpixel::PixelFormatDesc to = gzpixel::NativeFormatOf(target);
    gzpixel::PixelFormatConverter converter;
    converter.Build(&to, &from);
    gzpixel::ConvertBuffer(converter, target, frame.Get());
    frame->Unlock(kReadLock);
    return true;
}

bool gzpixel::ConvertBuffer(const PixelFormatConverter &converter, cIGZBuffer *target, cIGZBuffer *source)
{
    if (!source->Lock(kDrawLock)) return false;
    const bool locked = target->Lock(kDrawLock);
    if (locked) {
        const cGZRect *const from = source->GetBoundsPtr();
        const int32_t sourceWidth = from->right - from->left, sourceHeight = from->bottom - from->top;
        const cGZRect *const to = target->GetBoundsPtr();
        const int32_t width = std::min(to->right - to->left, sourceWidth);
        const int32_t height = std::min(to->bottom - to->top, sourceHeight);
        converter.Convert(static_cast<uint8_t *>(target->GetColorSurfaceBits()),
                          static_cast<int32_t>(target->GetColorSurfaceStride()),
                          static_cast<const uint8_t *>(source->GetColorSurfaceBits()),
                          static_cast<int32_t>(source->GetColorSurfaceStride()), static_cast<uint32_t>(width),
                          static_cast<uint32_t>(height));
        target->Unlock(kDrawLock);
    }
    source->Unlock(kDrawLock);
    return locked;
}

// ---- cGZMadCowPlayerWin ----

cIGZVideoDecoder *__cdecl cGZMadCowPlayerWin::Create() { return new cGZMadCowPlayerWin; }

bool cGZMadCowPlayerWin::QueryInterface(uint32_t riid, void **out)
{
    if (riid == cIGZVideoDecoder::kIid || riid == gzsnd::cIGZSndDataSource::kIid)
        return cGZMadCowPlayer::QueryInterface(riid, out);
    return cGZWin::QueryInterface(riid, out);
}

// False for a window that is active already.
bool cGZMadCowPlayerWin::Init()
{
    if (IsActivated()) return false;
    SetFlag(kFlagIgnoresMouse, 0);
    SetFlag(kFlagOwnBuffer, 0);
    cGZWin::Activate();
    return cGZMadCowPlayer::Init();
}

// Only lets go of the sound; the files and the frame go with the player.
bool cGZMadCowPlayerWin::Shutdown()
{
    Sound() = nullptr;
    SoundClock() = nullptr;
    return cGZWin::Teardown();
}

void cGZMadCowPlayerWin::SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    SetDisplaySize(static_cast<uint32_t>(right - left), static_cast<uint32_t>(bottom - top));
    cGZWin::SetArea(left, top, right, bottom);
}

// The current frame, or the last one there was, over the window's whole area: the main window's when it has none.
bool cGZMadCowPlayerWin::Draw()
{
    if (mArea[2] == mArea[0] || mArea[3] == mArea[1]) {
        auto *const screen = static_cast<cIGZWin *>(mWinMgr->GetMainWindow());
        SetArea(0, 0, screen->GetWidth(), screen->GetHeight());
    }
    if (IsPlaying()) {
        cRZAutoRefCount<cIGZBuffer> frame;
        GetFrame(frame.AsOut());
        if (frame) mPicture = frame;
        SetNeedsRedraw(); // the next frame
    }
    if (mPicture) {
        const cGZRect whole = {0, 0, mArea[2] - mArea[0], mArea[3] - mArea[1]};
        mDrawContext->DrawTextureStretched(mPicture.Get(), mPicture->GetBoundsPtr(), &whole);
    }
    return true;
}
