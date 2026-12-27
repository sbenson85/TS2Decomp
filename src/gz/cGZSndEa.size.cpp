// cGZSndEa and the packets it plays (gz/cGZSndEa.h).
#include "gz/cGZSndEa.h"

#include "audio/EaSoundMixerTypes.h" // isnd::Codec, MixNode, the mixer's own node orders
#include "audio/cTSAudioSoundManager.h" // cIGZSndCompletionFunctionObject
#include "gz/cGZWinGrid.h" // wingrid::Pool
#include "gz/cIGZCOM.h"
#include "ifaces/cIGZFrameWork.h"
#include "rz/RZMemory.h"
#include "rz/Singleton_20ddfb.h" // RZFramework
#include "rz/StaticGetters.h"    // GZCOM
#include "rz/StringKeyParser.h"  // rzstring::UpperCase
#include "rz/cRZFileName.h"
#include "rz/cRZLock.h"
#include "rz/cRZRefCount.h" // RZAtomicAdd

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstring>
#include <ctime>
#include <new>

struct cGZSndEaLayout {
    static_assert(offsetof(cGZSndEa, mControls) == 0x1c && offsetof(cGZSndEa, mPacketFormat) == 0x34);
    static_assert(offsetof(cGZSndEa, mPacketSound) == 0x38 && offsetof(cGZSndEa, mPlayer) == 0xa0);
    static_assert(offsetof(cGZSndEa, mSourceFormat) == 0xac && offsetof(cGZSndEa, mFramesPlayed) == 0xc4);
    static_assert(offsetof(cGZSndEa, mPacketLock) == 0xc8 && offsetof(cGZSndEa, mPlayerMemory) == 0xd0);
    static_assert(offsetof(cGZSndEa, mLoadedPackets) == 0xdc && offsetof(cGZSndEa, mSubmittedCount) == 0xf0);
    static_assert(offsetof(cGZSndEa, mMaxLoaded) == 0xfc && offsetof(cGZSndEa, mSource) == 0x100);
    static_assert(offsetof(cGZSndEa, mRefCount) == 0x10c && offsetof(cGZSndEa, mName) == 0x114);
    static_assert(offsetof(cGZSndEa, mFlags) == 0x134 && offsetof(cGZSndEa, mStreamPacketSize) == 0x138);
    static_assert(offsetof(cGZSndEa, mPitch) == 0x140 && offsetof(cGZSndEa, mCompletionFunction) == 0x154);
    static_assert(offsetof(cGZSndEa, mSinceProgress) == 0x158 && offsetof(cGZSndEa, mFilters) == 0x170);
    static_assert(offsetof(cGZSndEa, mFilterLock) == 0x190 && offsetof(cGZSndEa, mTempo) == 0x1a8);
};

namespace {

constexpr uint32_t kUpdatePeriod = 20;          // ms
constexpr uint32_t kLargestWholeSound = 70000;  // bytes; a longer one is streamed
constexpr int kPlayerQueue = 8;                 // packets the mixer's queue is made for, and a streamed sound submits
constexpr int kMaxMixerVolume = 127;
constexpr int kNormalPitch = 0x1000;            // the mixer's "as recorded"
constexpr int32_t kLowestPitch = 1000, kHighestPitch = 100000; // Hz
constexpr int32_t kStopwatchMicroseconds = 3;
constexpr uint32_t kMostGuessedProgress = 100;  // ms

// The mixer's lock, held around each call on a voice or a player.
class MixerLock {
public:
    MixerLock() { isnd::EnterCritical(); }
    ~MixerLock() { isnd::LeaveCritical(); }
    MixerLock(const MixerLock &) = delete;
    MixerLock &operator=(const MixerLock &) = delete;
};

int32_t ClampVolume(int32_t volume) { return std::clamp<int32_t>(volume, 0, cGZSndEa::kFullVolume); }
int ToMixerVolume(int32_t volume) { return ClampVolume(volume) * kMaxMixerVolume / int(cGZSndEa::kFullVolume); }

// ---- the packets' memory: a pool for each of the usual sizes, under one lock ----
// The original's are the statics 0x1074dec, 0x1074dfc and 0x10fac80, which only the packets use. None of ours is destroyed
// at exit: a sound may still be alive then.

constexpr uint32_t kLargeBlock = 0x8000, kSmallBlock = 0x2000;
constexpr uint32_t kBlocksPerChunk = 16; // what the pools' constructor (0x945bd6) gives blocks of these sizes

// The pool for blocks of so many bytes, null for a size without one.
wingrid::Pool *PoolFor(uint32_t size)
{
    static wingrid::Pool largeBlocks{{kLargeBlock, kLargeBlock * kBlocksPerChunk, nullptr}, nullptr};
    static wingrid::Pool smallBlocks{{kSmallBlock, kSmallBlock * kBlocksPerChunk, nullptr}, nullptr};
    return size == kLargeBlock ? &largeBlocks : size == kSmallBlock ? &smallBlocks : nullptr;
}

cRZCriticalSection *PoolLock()
{
    static cRZCriticalSection *const lock = new cRZCriticalSection;
    return lock;
}

// ---- the samples as the mixer wants them ----

// 0xb151ea: unsigned 8-bit samples made signed.
void MakeSigned(uint8_t *samples, uint32_t size)
{
    for (uint32_t i = 0; i < size; ++i) samples[i] -= 0x80;
}

// 0xb14f77: 16-bit stereo taken apart, the left channel to the front of the samples and the right one to `right`.
// DEVIATION(ub-fix): 0xb14f77 copies half the bytes, one more than it has when the size is not a whole number of frames.
void Deinterleave(int16_t *samples, int16_t *right, uint32_t size)
{
    const uint32_t frames = size / (2 * sizeof(int16_t));
    std::vector<int16_t> rightSamples(frames); // `right` may lie within the samples not read yet
    for (uint32_t i = 0; i < frames; ++i) {
        samples[i] = samples[2 * i];
        rightSamples[i] = samples[2 * i + 1];
    }
    std::copy(rightSamples.begin(), rightSamples.end(), right);
}

} // namespace

// ---- cGZSndEaPacket ----

cGZSndEaPacket::cGZSndEaPacket() = default;
cGZSndEaPacket::~cGZSndEaPacket() { Free(); }

bool cGZSndEaPacket::QueryInterface(uint32_t iid, void **out)
{
    if (iid != 1) return false; // cIGZUnknown
    *out = this;
    AddRef();
    return true;
}

uint32_t cGZSndEaPacket::AddRef() { return uint32_t(RZAtomicAdd(&mRefCount, 1)); }

uint32_t cGZSndEaPacket::Release()
{
    const int32_t count = RZAtomicAdd(&mRefCount, -1);
    if (count == 0) delete this;
    return uint32_t(count);
}

bool cGZSndEaPacket::SetSize(uint32_t size)
{
    if (mData && size > mSize) Free();
    mSize = size;
    if (!mData) Allocate();
    return mData != nullptr;
}

void cGZSndEaPacket::Allocate()
{
    if (mData) return;
    const cRZLock lock(PoolLock());
    wingrid::Pool *const pool = PoolFor(mSize);
    mData = static_cast<uint8_t *>(pool ? pool->Take() : RZMemory::Malloc(mSize));
    mCapacity = mSize;
    mRightChannel = mData ? mData + mSize / 2 : nullptr;
}

void cGZSndEaPacket::Free()
{
    if (!mData) return;
    const cRZLock lock(PoolLock());
    if (wingrid::Pool *const pool = PoolFor(mCapacity)) pool->Return(mData);
    else RZMemory::Free(mData);
    mData = nullptr;
    mRightChannel = nullptr;
    mCapacity = 0;
}

// ---- the shared services ----

cGZSndEa::SharedServices &cGZSndEa::Services()
{
    static SharedServices *const services = new SharedServices; // not destroyed at exit, as the packets' pools
    return *services;
}

bool cGZSndEa::SharedServices::Acquire()
{
    cIGZFrameWork *const framework = RZFramework();
    cRZAutoRefCount<cIGZSndSys> found;
    if (framework) framework->GetSystemService(cGZSndSys::kServiceId, cIGZSndSys::kIid, found.AsPPVoid());
    if (!found) return false;
    system = found;
    return framework->GetSystemService(cGZSndEaRenderer::kServiceId, cIGZSndRenderer::kIid, renderer.AsPPVoid());
}

void cGZSndEa::SharedServices::Release()
{
    system = nullptr;
    renderer = nullptr;
}

// ---- construction ----

cIGZSnd *__cdecl cGZSndEa::Create() { return new cGZSndEa; }

cGZSndEa::cGZSndEa() { mSinceProgress.Construct(kStopwatchMicroseconds); }

cGZSndEa::~cGZSndEa()
{
    if (mFlags.test(kInitialized)) cGZSndEa::Shutdown();
}

// ---- cIGZUnknown ----

bool cGZSndEa::QueryInterface(uint32_t iid, void **out)
{
    switch (iid) {
    case 1: // cIGZUnknown
    case cIGZSnd::kIid: *out = static_cast<cIGZSnd *>(this); break;
    case cIGZSndUpdateTarget::kIid: *out = static_cast<cIGZSndUpdateTarget *>(this); break;
    case cIGZSndDataSourceHolder::kIid: *out = static_cast<cIGZSndDataSourceHolder *>(this); break;
    case cIGZSndEaEffects::kIid: *out = static_cast<cIGZSndEaEffects *>(this); break;
    case cIGZSndGetElapsedTime::kIid: *out = static_cast<cIGZSndGetElapsedTime *>(this); break;
    case cIGZSndStreamed::kIid: *out = static_cast<cIGZSndStreamed *>(this); break;
    case gzsnd::cIGZSndCompletionNotification::kIid:
        *out = static_cast<gzsnd::cIGZSndCompletionNotification *>(this);
        break;
    default: return false;
    }
    AddRef();
    return true;
}

uint32_t cGZSndEa::AddRef() { return uint32_t(RZAtomicAdd(&mRefCount, 1)); }

uint32_t cGZSndEa::Release()
{
    const int32_t count = RZAtomicAdd(&mRefCount, -1);
    if (count == 0) delete this;
    return uint32_t(count);
}

// ---- start and stop ----

bool cGZSndEa::Init()
{
    if (mFlags.test(kInitialized)) return true;
    SharedServices &services = Services();
    // DEVIATION(ub-fix): 0xb142c5 counts a user although the services could not be had, so a second try succeeds without
    // them and Play (0xb14697) calls the null sound system.
    if (services.users == 0 && !services.Acquire()) {
        services.Release();
        return false;
    }
    ++services.users;
    isnd::DefaultPacketControls(&mControls);
    isnd::DefaultPacketSound(&mPacketSound);
    mPlayerMemory.resize(isnd::PacketPlayerSize(kPlayerQueue));
    mFlags.set(kInitialized);
    return true;
}

// ORIGINAL-BUG: 0xb14a8d asks IsPlaying, which is false once the voice has ended, although only the next Update would
// finish the sound: shut down in between, it stays an update target with Play's reference, and Finish refuses it until it
// is initialised again.
bool cGZSndEa::Shutdown()
{
    if (!mFlags.test(kInitialized)) return true;
    if (IsPlaying()) Finish();
    if (IsLoaded()) Unload();
    if (mSource) mSource->Close();
    mSource = nullptr;
    SharedServices &services = Services();
    if (--services.users == 0) services.Release();
    mFlags.reset(kInitialized);
    return true;
}

bool cGZSndEa::Play(uint32_t volume, uint32_t looping, uint32_t mode)
{
    if (!mFlags.test(kInitialized) && !Init()) return false;
    SetVolume(volume);
    mFlags.set(kLooping, (looping & 0xff) != 0);
    mPlayMode = mode;
    switch (mode) {
    case 0:
    case 2:
        if (IsPlaying()) return true;
        break;
    case 1:
        if (IsPlaying()) Stop();
        break;
    }
    if (!IsLoaded() && !Load()) return false;

    if (!CreatePlayer()) {
        Stop();
        return false;
    }
    ApplySettings();
    if (!SubmitNextPacket()) { // a looping sound without data
        // DEVIATION(ub-fix): 0xb14677 only calls Stop, which does nothing yet: the mixer keeps the player, and goes on using
        // its memory and calling the sound after the sound is gone.
        ReleasePlayer();
        Stop();
        return false;
    }
    mFlags.set(kPlaying);
    mSinceProgress.Restart();
    Services().system->AddUpdateTarget(this, kUpdatePeriod);
    AddRef(); // until Finish
    return true;
}

bool cGZSndEa::IsPlaying()
{
    if (!mFlags.test(kPlaying)) return false;
    const MixerLock lock;
    return !isnd::IsVoiceOver(mVoice);
}

bool cGZSndEa::Stop() { return Finish(); }

bool cGZSndEa::UnidentifiedSlot10() { return Stop(); }

bool cGZSndEa::Finish()
{
    if (!mFlags.test(kInitialized)) return false;
    if (!mFlags.test(kPlaying)) return true;
    if (const auto &system = Services().system) system->RemoveUpdateTarget(this);
    ReleasePlayer();
    mFlags.reset(kPlaying);
    mFlags.reset(kStopAfterFade);
    if (IsStreamed()) Unload();
    if (mCompletionFunction) mCompletionFunction->OnSoundComplete(static_cast<cIGZSnd *>(this));
    Release(); // Play's; it may be the last
    return true;
}

// ---- the data ----

bool cGZSndEa::Load()
{
    if (IsLoaded()) return true;
    if (!mSource || !mSource->Open()) return false;
    if (mSourceKind != kStreamed && mSource->GetDataSize() > kLargestWholeSound) mSourceKind = kStreamed;
    mFlags.reset(kEndOfData);
    mSourceFormat = *mSource->GetFormat();
    SetFormat(mSourceFormat);
    SetPitch(mSourceFormat.mSamplesPerSecond);
    if (LoadPacket()) {
        mFlags.set(kLoaded);
        return true;
    }
    if (mSource) {
        try {
            mSource->Close();
        } catch (...) {
            mSource = nullptr;
        }
    }
    return false;
}

bool cGZSndEa::Unload()
{
    if (!mFlags.test(kInitialized) || !IsLoaded()) return false;
    if (IsPlaying()) Stop();
    if (mSource) mSource->Close();
    ClearPackets();
    mFlags.reset(kLoaded);
    return true;
}

bool cGZSndEa::IsLoaded() { return mFlags.test(kLoaded); }

// A source with a sample size the mixer has no codec for keeps the codec of the one before.
bool cGZSndEa::SetFormat(const gzsnd::SndDataFormat &format)
{
    mPacketFormat.channelCount = uint8_t(format.mChannels);
    mPacketFormat.sampleRate = uint16_t(format.mSamplesPerSecond);
    if (format.mBitsPerSample == 8) mPacketFormat.codec = isnd::kCodecSigned8;
    else if (format.mBitsPerSample == 16) mPacketFormat.codec = isnd::kCodecSigned16;
    mBytesPerFrame = (format.mBitsPerSample >> 3) * mPacketFormat.channelCount;
    return true;
}

// Reads the next packet from the source, the whole sound unless it is streamed. At the end of a looping stream it only
// rewinds, and the next Update reads on. (0xb1507e also adds the frames up in a static, 0x10fac5c, that nothing reads.)
bool cGZSndEa::LoadPacket()
{
    // DEVIATION(ub-fix): 0xb150fa divides by the size of a frame, 0 for a source without channels or with samples of less
    // than 8 bits.
    if (mBytesPerFrame == 0) return false;

    const PacketRef packet(new cGZSndEaPacket);
    if (!packet->SetSize(IsStreamed() ? mStreamPacketSize : mSource->GetDataSize())) return false;
    const uint32_t size = mSource->Read(packet->Data(), packet->Size());
    if (size == 0) {
        if (!IsLooping()) {
            mFlags.set(kEndOfData);
            return false;
        }
        if (IsStreamed()) {
            if (!mSource->Rewind()) return false;
            mFlags.reset(kEndOfData);
        }
        return true;
    }
    if (size != packet->Size()) packet->SetSize(size);
    if (!IsStreamed() && !IsLooping()) mFlags.set(kEndOfData);

    const cRZLock lock(&mPacketLock);
    mLoadedPackets.push_back(packet);
    ++mLoadedCount;
    return true;
}

bool cGZSndEa::ClearPackets()
{
    const cRZLock lock(&mPacketLock);
    mLoadedPackets.clear();
    mSubmittedPackets.clear();
    mSubmittedCount = 0;
    mLoadedCount = 0;
    return true;
}

// ---- the mixer's player ----

bool cGZSndEa::CreatePlayer()
{
    mFramesPlayed = 0;
    const MixerLock lock;
    if (mPlayer >= 0) return false;
    mPlayer = isnd::CreatePacketPlayer(&PacketReleased, &FramesPlayed, this, mPlayerMemory.data(),
                                       uint32_t(mPlayerMemory.size()));
    if (mPlayer < 0) {
        mPlayer = -1;
        return false;
    }
    if (mPacketFormat.channelCount == 2) { // a quarter turn to each side
        mPacketSound.azimuths[0] = -0x4000;
        mPacketSound.azimuths[1] = 0x4000;
    }
    mPacketSound.unidentified05 = 0x7f;
    mVoice = isnd::PlayPackets(mPlayer, &mPacketFormat, &mPacketSound, &mControls);
    if (mVoice < 0) {
        isnd::ReleasePacketPlayer(mPlayer);
        mPlayer = -1;
        return false;
    }
    return true;
}

bool cGZSndEa::ReleasePlayer()
{
    const MixerLock lock;
    if (mPlayer == -1) return true;
    if (mVoice != -1) isnd::StopPackets(mPlayer);
    isnd::ReleasePacketPlayer(mPlayer);
    mVoice = -1;
    mPlayer = -1;
    return true;
}

// Hands the mixer the packet at the front. A streamed one leaves the list; the packet of a whole sound stays for the next
// time round.
bool cGZSndEa::SubmitNextPacket()
{
    PacketRef packet;
    {
        const cRZLock lock(&mPacketLock);
        if (mLoadedPackets.empty()) return false;
        packet = mLoadedPackets.front();
        if (!packet || !packet->Data()) return false;
        mSubmittedPackets.push_back(packet);
        if (IsStreamed()) {
            mLoadedPackets.pop_front();
            --mLoadedCount;
        }
    }
    PreparePacket(*packet.Get());

    // DEVIATION(init): 0xb1543b leaves `continues` and the channels past the second as the stack had them. The mixer reads
    // neither for the codecs and channels used here.
    isnd::Packet submitted{};
    static_assert(sizeof(submitted.unidentified00) == sizeof(mPacketFormat));
    std::memcpy(&submitted.unidentified00, &mPacketFormat, sizeof(mPacketFormat));
    submitted.frames = int(packet->Size() / mBytesPerFrame);
    submitted.samples[0] = packet->Data();
    submitted.samples[1] = mPacketFormat.channelCount == 2 ? packet->RightChannel() : nullptr;
    {
        const MixerLock lock;
        isnd::SubmitPacket(mPlayer, &submitted);
    }
    ++mSubmittedCount;
    return true;
}

// ORIGINAL-BUG: 0xb15204 converts in place each time a packet is submitted, so a looping sound that is not streamed is
// converted again on every round: 8-bit samples are right only every other time, 16-bit stereo only the first. And 8-bit
// stereo is never taken apart: the left channel plays both, the right one the second half of the block.
void cGZSndEa::PreparePacket(cGZSndEaPacket &packet)
{
    if (mSourceFormat.mBitsPerSample == 8) {
        MakeSigned(packet.Data(), packet.Size());
    } else if (mSourceFormat.mBitsPerSample == 16 && mSourceFormat.mChannels == 2) {
        Deinterleave(static_cast<int16_t *>(static_cast<void *>(packet.Data())),
                     static_cast<int16_t *>(static_cast<void *>(packet.RightChannel())), packet.Size());
    }
}

void __cdecl cGZSndEa::PacketReleased(const uint8_t *samples, void *sound)
{
    static_cast<cGZSndEa *>(sound)->OnPacketReleased(samples);
}

void __cdecl cGZSndEa::FramesPlayed(int, int frames, void *sound) { static_cast<cGZSndEa *>(sound)->OnFramesPlayed(frames); }

// The mixer is done with the packet of these samples, and so with all that were submitted before it.
void cGZSndEa::OnPacketReleased(const uint8_t *samples)
{
    const cRZLock lock(&mPacketLock);
    while (!mSubmittedPackets.empty()) {
        const PacketRef packet = mSubmittedPackets.front();
        mSubmittedPackets.pop_front();
        --mSubmittedCount;
        if (packet->Data() == samples) break;
    }
}

void cGZSndEa::OnFramesPlayed(int frames)
{
    mFramesPlayed += frames;
    mSinceProgress.Restart();
}

// ---- cIGZSndUpdateTarget ----

void cGZSndEa::Update(uint32_t)
{
    if (IsPlaying() && IsStreamed() && !mFlags.test(kEndOfData) && mLoadedCount < mMaxLoaded) LoadPacket();
    if ((IsLooping() || IsStreamed()) && mLoadedCount != 0 && mSubmittedCount < (IsStreamed() ? kPlayerQueue : 1))
        SubmitNextPacket();
    if ((mFlags.test(kEndOfData) && mSubmittedCount == 0) || (mFlags.test(kStopAfterFade) && !IsPlaying())) Stop();
}

// ---- settings: kept, and given to the voice while the sound plays ----

bool cGZSndEa::Pause(uint32_t)
{
    if (!mFlags.test(kInitialized)) return false;
    if (IsPaused()) return true;
    {
        const MixerLock lock;
        isnd::SetVoicePitch(mVoice, 0);
    }
    ++mPauseCount;
    return true;
}

bool cGZSndEa::Resume()
{
    if (!mFlags.test(kInitialized)) return false;
    if (!IsPaused()) return true;
    ApplyPitch(int32_t(mPitch));
    --mPauseCount;
    return true;
}

bool cGZSndEa::IsPaused() { return mPauseCount > 0; }

uint32_t cGZSndEa::GetVolume()
{
    if (!IsPlaying()) return mVolume;
    int volume;
    {
        const MixerLock lock;
        volume = isnd::GetVoiceVolume(mVoice);
    }
    return volume < 0 ? 0 : uint32_t(volume * int(kFullVolume) / kMaxMixerVolume);
}

bool cGZSndEa::SetVolume(uint32_t volume)
{
    mVolume = volume;
    return !IsPlaying() || ApplyVolume(int32_t(mVolume));
}

bool cGZSndEa::FadeTo(uint32_t from, uint32_t to, uint32_t ms, uint32_t)
{
    if (!mFlags.test(kInitialized)) return false;
    if (!IsPlaying()) return true;
    SetVolume(from);
    mFadeEnd = uint32_t(std::clock()) + ms;
    if (to == UINT_MAX) {
        mFlags.set(kStopAfterFade);
        to = 0;
    }
    return ApplyFade(int32_t(to), int32_t(ms));
}

bool cGZSndEa::IsFading() { return mFlags.test(kInitialized) && IsPlaying() && mFadeEnd >= uint32_t(std::clock()); }

bool cGZSndEa::SetPan(uint32_t pan)
{
    mPan = pan;
    return !IsPlaying() || ApplyPan(int32_t(mPan));
}

bool cGZSndEa::SetPitch(uint32_t pitch)
{
    mPitch = pitch;
    return !IsPlaying() || ApplyPitch(int32_t(mPitch));
}

uint32_t cGZSndEa::UnidentifiedSlot28() { return mPacketFormat.sampleRate; }

// ---- the name and the file ----

// cIGZSnd declares the arguments of slots 33 and 34 as words until a lane types them for every sound class: they are the
// const cIGZString & and the cIGZString & the callers hand over.
bool cGZSndEa::UnidentifiedSlot33(uint32_t name)
{
    mName.Copy(*reinterpret_cast<const cIGZString *>(name));
    return true;
}

bool cGZSndEa::UnidentifiedSlot34(int32_t *name)
{
    reinterpret_cast<cIGZString *>(name)->Copy(mName);
    return true;
}

bool cGZSndEa::UnidentifiedSlot35(const char *file, uint32_t, uint32_t kind)
{
    cRZString name(file);
    return UnidentifiedSlot36(&name, kind);
}

bool cGZSndEa::UnidentifiedSlot36(cIGZString *file, uint32_t kind)
{
    if (!mFlags.test(kInitialized)) return false;
    cRZFileName path{cRZString(*file)};
    cRZString extension(*path.GetExtension());
    rzstring::UpperCase(extension);
    uint32_t classId;
    if (!Services().system->GetNamedValue(&extension, &classId)) return false;
    cRZAutoRefCount<gzsnd::cIGZSndDataSource> source;
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(classId, gzsnd::cIGZSndDataSource::kIid, source.AsPPVoid()))) return false;
    source->SetFileName(file->ToChar());
    return SetDataSource(source.Get(), kind);
}

// ---- cIGZSndDataSourceHolder ----

bool cGZSndEa::SetDataSource(cIGZUnknown *source, uint32_t kind)
{
    auto *const newSource = static_cast<gzsnd::cIGZSndDataSource *>(source);
    if (newSource == mSource.Get()) return true;
    mSourceKind = kind;
    mFlags.reset(kLooping);
    mFlags.reset(kEndOfData);
    mSource = newSource;
    // DEVIATION(ub-fix): 0xb14868 asks the source for its size although there may be none: cGZMadCowPlayer::SetSound takes
    // its sound's source away with a null one of kind 2.
    if (mSource && mSourceKind != kStreamed && mSource->GetDataSize() > kLargestWholeSound) mSourceKind = kStreamed;
    return true;
}

// ---- the voice ----

void cGZSndEa::ApplySettings()
{
    ApplyVolume(int32_t(mVolume));
    ApplyPan(int32_t(mPan));
    ApplyPitch(int32_t(mPitch));
    ApplyDryLevel(mDryLevel);
    ApplyWetLevel(mWetLevel);
    ApplyLowPass(mLowPass);
    ApplyHighPass(mHighPass);
    ApplyTempo(mTempo);
}

bool cGZSndEa::ApplyPitch(int32_t pitch)
{
    if (mPlayer == -1 || mPacketFormat.sampleRate == 0) return false;
    const int32_t rate = std::clamp(pitch, kLowestPitch, kHighestPitch);
    const int32_t mixerPitch = std::clamp(rate * kNormalPitch / mPacketFormat.sampleRate, 0, 0xffff);
    const MixerLock lock;
    return isnd::SetVoicePitch(mVoice, mixerPitch) >= 0;
}

// From a quarter turn to the left to a quarter turn to the right.
bool cGZSndEa::ApplyPan(int32_t pan)
{
    const int32_t offset = std::clamp<int32_t>(pan, 0, kFullVolume) - int32_t(kCentre);
    const MixerLock lock;
    return isnd::SetVoiceAzimuth(mVoice, uint16_t(offset * 32), 0) >= 0;
}

bool cGZSndEa::ApplyVolume(int32_t volume)
{
    if (mFlags.test(kStopAfterFade)) return true; // the fade has the volume
    const MixerLock lock;
    return isnd::SetVoiceVolume(mVoice, ToMixerVolume(volume)) >= 0;
}

bool cGZSndEa::ApplyFade(int32_t volume, int32_t ms)
{
    const int ticks = ms / 10;
    const int mixerVolume = mFlags.test(kStopAfterFade) ? -1 : ToMixerVolume(volume);
    const MixerLock lock;
    return isnd::FadeVoice(mVoice, ticks, mixerVolume) >= 0;
}

bool cGZSndEa::ApplyDryLevel(float level)
{
    const MixerLock lock;
    return isnd::SetVoiceDryLevel(mVoice, int8_t(int(double(level) * kMaxMixerVolume))) >= 0;
}

bool cGZSndEa::ApplyWetLevel(float level)
{
    const MixerLock lock;
    return isnd::SetVoiceSend(mVoice, 0, int(double(level) * kMaxMixerVolume)) >= 0;
}

bool cGZSndEa::ApplyLowPass(uint32_t cutoff)
{
    const MixerLock lock;
    return isnd::SetVoiceLowpass(mVoice, uint16_t(cutoff)) >= 0;
}

bool cGZSndEa::ApplyHighPass(uint32_t cutoff)
{
    const MixerLock lock;
    return isnd::SetVoiceHighpass(mVoice, uint16_t(cutoff)) >= 0;
}

bool cGZSndEa::ApplyTempo(float tempo)
{
    const MixerLock lock;
    return isnd::SetVoiceTempo(mVoice, int(float(kNormalPitch) / tempo)) >= 0;
}

// ---- cIGZSndEaEffects ----

bool cGZSndEa::SetDryLevel(float level)
{
    mDryLevel = level;
    return !IsPlaying() || ApplyDryLevel(mDryLevel);
}

bool cGZSndEa::SetWetLevel(float level)
{
    mWetLevel = level;
    return !IsPlaying() || ApplyWetLevel(mWetLevel);
}

bool cGZSndEa::SetLowPass(uint32_t cutoff)
{
    mLowPass = cutoff;
    return !IsPlaying() || ApplyLowPass(mLowPass);
}

bool cGZSndEa::SetHighPass(uint32_t cutoff)
{
    mHighPass = cutoff;
    return !IsPlaying() || ApplyHighPass(mHighPass);
}

bool cGZSndEa::UnidentifiedSlot7(float tempo)
{
    mTempo = tempo;
    return !IsPlaying() || ApplyTempo(mTempo);
}

// ---- filters ----

namespace {

// What a filter sees of the voice while it runs (0xb1675d, 0xb16778): the filter's node, and where its output goes.
class cGZSndEaFilterInputStream : public cIGZSndEaFilterInputStream {
public:
    explicit cGZSndEaFilterInputStream(const isnd::MixNode &node) : mNode(node) {}
    uint32_t UnidentifiedSlot0(uint32_t, uint32_t) override { return 0; }

private:
    isnd::MixNode mNode; // +0x04
};
static_assert(sizeof(cGZSndEaFilterInputStream) == 0x20);

class cGZSndEaFilterOutputStream : public cIGZSndEaFilterOutputStream {
public:
    cGZSndEaFilterOutputStream(const isnd::MixNode &node, float *out, int frames) : mNode(node), mOut(out), mFrames(frames) {}
    uint32_t UnidentifiedSlot0(uint32_t, uint32_t) override { return 0; }

private:
    isnd::MixNode mNode; // +0x04
    float *mOut;         // +0x20
    int mFrames;         // +0x24
};
static_assert(sizeof(cGZSndEaFilterOutputStream) == 0x28);

} // namespace

// A filter in the path of one of the voice's channels. The mixer has the memory; the node is built and destroyed in it.
// DEVIATION(ub-fix): 0xb162aa assigns its counted pointers over what the mixer's memory held before.
struct cGZSndEa::FilterNode : isnd::MixNode {
    struct Context {
        cGZSndEa *sound;
        uint32_t order;
    };

    cRZAutoRefCount<cIGZSndEaFilter> filter; // +0x1c
    void *state = nullptr;                   // +0x20: the filter's
    uint32_t filterOrder = 0;                // +0x24
    int channel = 0;                         // +0x28
    cRZAutoRefCount<cGZSndEa> sound;         // +0x2c

    // 0xb1670c, 0xb162aa
    static int __cdecl Initialize(isnd::MixNode *memory, void *context, int channel)
    {
        const Context &added = *static_cast<const Context *>(context);
        const cRZLock lock(&added.sound->mFilterLock);
        auto *const node = ::new (static_cast<void *>(memory)) FilterNode;
        node->filterOrder = added.order;
        node->filter = added.sound->mFilters[added.order];
        node->channel = channel;
        node->sound = added.sound;
        node->filter->OpenChannel(&node->state);
        return 0;
    }

    // 0xb166bc
    static int __cdecl Process(isnd::MixNode *memory, int frames, float *, float *out, int)
    {
        auto *const node = static_cast<FilterNode *>(memory);
        cGZSndEaFilterInputStream input(*node);
        cGZSndEaFilterOutputStream output(*node, out, frames);
        return node->filter->Process(&node->state, &output, &input, frames);
    }

    // 0xb16740
    static void __cdecl Destroy(isnd::MixNode *memory)
    {
        auto *const node = static_cast<FilterNode *>(memory);
        node->filter->CloseChannel(&node->state);
        node->~FilterNode();
    }
};

// The places of the mixer's own nodes.
bool cGZSndEa::IsReservedOrder(uint32_t order) const
{
    constexpr uint32_t kStep = isnd::kLowpassOrder;
    return order % kStep == 0 && order >= isnd::kLowpassOrder && order <= isnd::kDecoderOrder;
}

bool cGZSndEa::AddFilterOfClass(uint32_t classId, uint32_t order)
{
    if (IsReservedOrder(order)) return false;
    cRZAutoRefCount<cIGZSndEaFilter> filter;
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(classId, cIGZSndEaFilter::kIid, filter.AsPPVoid()))) return false;
    return AddFilter(filter.Get(), order);
}

// DEVIATION(ub-fix): 0xb16195 keeps the filter without counting it and 0xb163b0 releases it all the same; the reference is
// the one 0xb16740 forgets to release in the node, so it adds up only for a mono sound that plays. Here the table and each
// node count their own. (Nothing in the image adds a filter.)
bool cGZSndEa::AddFilter(cIGZUnknown *filter, uint32_t order)
{
    if (!filter) return false;
    cRZAutoRefCount<cIGZSndEaFilter> added;
    if (!filter->QueryInterface(cIGZSndEaFilter::kIid, added.AsPPVoid()) || IsReservedOrder(order)) return false;

    const cRZLock lock(&mFilterLock);
    if (!mFilters.try_emplace(order, added).second) return false;
    FilterNode::Context context{this, order};
    const isnd::VoiceNodeParams params{&context,
                                       sizeof(FilterNode),
                                       uint16_t(order),
                                       &FilterNode::Initialize,
                                       &FilterNode::Process,
                                       &FilterNode::Destroy};
    static_assert(sizeof(FilterNode) == 0x30);
    const MixerLock mixerLock;
    isnd::AddVoiceNode(mVoice, &params);
    return true;
}

bool cGZSndEa::RemoveFilter(uint32_t order)
{
    if (IsReservedOrder(order)) return false;
    const cRZLock lock(&mFilterLock);
    const auto found = mFilters.find(order);
    if (found == mFilters.end()) return false;
    {
        const MixerLock mixerLock;
        isnd::RemoveVoiceNode(mVoice, int(order));
    }
    mFilters.erase(found);
    return true;
}

bool cGZSndEa::GetFilter(uint32_t order, uint32_t iid, void **out)
{
    if (!out) return false;
    *out = nullptr;
    if (IsReservedOrder(order)) return false;
    const cRZLock lock(&mFilterLock);
    const auto found = mFilters.find(order);
    return found != mFilters.end() && found->second->QueryInterface(iid, out);
}

// ---- cIGZSndGetElapsedTime ----

// The mixer reports what it has mixed block by block; the time since the last report is added (up to a tenth of a second),
// and what is still on its way to the speakers taken off.
bool cGZSndEa::GetElapsedTime(uint32_t *elapsed)
{
    if (!mFlags.test(kInitialized) || mPacketFormat.sampleRate == 0) {
        *elapsed = 0;
        return false;
    }
    const uint32_t mixed = uint32_t(uint64_t(mFramesPlayed) * 1000 / mPacketFormat.sampleRate);
    const uint32_t since = std::min(mSinceProgress.Elapsed() / 1000, kMostGuessedProgress);
    *elapsed = uint32_t(std::max(int32_t(mixed + since - uint32_t(isnd::GetOutputDelay())), 0));
    return true;
}

// ---- cIGZSndStreamed ----

void cGZSndEa::UnidentifiedSlot4(float count) { mMaxLoaded = int32_t(count); }

// ---- cIGZSndCompletionNotification ----

bool cGZSndEa::SetCompletionFunction(cIGZSndCompletionFunctionObject *function)
{
    if (mCompletionFunction) mCompletionFunction->Release();
    mCompletionFunction = function;
    if (mCompletionFunction) mCompletionFunction->AddRef();
    return true;
}

bool cGZSndEa::ClearCompletionFunction()
{
    if (mCompletionFunction) mCompletionFunction->Release();
    mCompletionFunction = nullptr;
    return false;
}
