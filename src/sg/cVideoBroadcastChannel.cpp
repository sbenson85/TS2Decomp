// nTSSG::cVideoBroadcastChannel (lane 261124e): src/sg/cVideoBroadcastChannel.h.
#include "sg/cVideoBroadcastChannel.h"

#include "audio/cTSAudioEvent.h"        // cITSAudioEvent
#include "audio/cTSAudioSoundManager.h" // cITSAudioSoundManager
#include "game/original.h"
#include "game/vtable.h"
#include "ifaces/cIGZCOM.h"
#include "ifaces/cIGZDBSerialRecordAsIGZFile.h"
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cIGZPersistDBRecord.h"
#include "ifaces/cIGZPersistDBSegment.h"
#include "ifaces/cIGZPersistDBSegmentDirectoryFiles.h"
#include "ifaces/cIGZPersistResourceManager.h"
#include "ifaces/cITSPersistSystem.h"
#include "misc/UtilitiesE.h"     // GetCachedQueriedObject (the material manager)
#include "rz/ServiceGetters.h"   // CachedServiceGetter (the persist system)
#include "rz/Singleton_20ddfb.h" // RZFramework, TSGlobals, ScopedRef
#include "rz/StaticGetters.h"    // GZCOM
#include "rz/cRZRandom.h"
#include "sg/cMaterialManager.h"
#include "sg/cProceduralTexture.h"
#include "sg/cTextureManager.h"
#include "sg/cTextureUpdateStrategyVideo.h"
#include "ts/cTSGlobals.h" // cITSGlobals

#include <algorithm>
#include <new>

namespace nTSSG {

namespace {

using X = cVideoBroadcastChannel;

constexpr uint32_t kDirectoryFilesIid = 0x856c8cf7; // the segment's cIGZPersistDBSegmentDirectoryFiles face
constexpr uint32_t kFileClass = 0xeb0abb55;         // cRZFile
constexpr uint32_t kFileIid = 0xe0203645;
constexpr uint32_t kSerialRecordIid = 0xc56b8f08;   // cIGZPersistDBSerialRecord
constexpr uint32_t kRecordFileClass = 0x0a32c0da;   // cGZDBSerialRecordAsIGZFile
constexpr uint32_t kRecordFileIid = 0x8a32c0ac;
constexpr uint32_t kOpenRead = 1;                   // the segment's OpenRecord mode
constexpr uint32_t kStreamBuffer = 0x8000;          // the stream's read buffering
constexpr uint32_t kDecoderOpenMode = 2;
constexpr uint32_t kTextureAddFlags = 2;
constexpr uint32_t kRandomSite = 0x3bce97;          // PickNextKey's generator construction (seed control)
// Open's cheat event's keys.
constexpr uint32_t kChannelKeyKey = 0xbd63077, kZeroKey = 0xedd18e72, kNameKey = 0x2d41d97a;

// A counted slot as the void** a QueryInterface or factory fills.
template <class T> struct AdoptOut {
    fx::CountedRef<T> &ref;
    void *raw = nullptr;
    ~AdoptOut() { ref.Adopt(static_cast<T *>(raw)); }
    operator void **() { return &raw; }
};
template <class T> AdoptOut<T> Out(fx::CountedRef<T> &ref) { return {ref}; }

// A framework system service (the GetSystemService of the framework 0x14323f gives), counted; null without either.
void GetService(uint32_t id, uint32_t iid, void **out)
{
    if (cIGZFrameWork *const framework = RZFramework()) framework->GetSystemService(id, iid, out);
}

// The director framework's COM object for `cls` (its slot 3, the result's low byte as the image tests it).
bool NewObject(void *com, uint32_t cls, uint32_t iid, void **out)
{
    return static_cast<uint8_t>(As<ifaces::cIGZCOM>(com)->GetClassObject(cls, iid, out)) != 0;
}

// The video texture strategy (cTextureUpdateStrategyVideo, 0x404f50).
cIGZUnknown *NewStrategy()
{
    return static_cast<nRZSceneGraph::cTextureUpdateStrategy *>(new cTextureUpdateStrategyVideo);
}

} // namespace

const char *X::Name() const { return mName.mString.AsInterface()->ToChar(); }

void X::ResetMaterial() const
{
    void *const materials = GetCachedQueriedObject();
    if (materials) static_cast<nGZSceneGraph::cIMaterialManager *>(materials)->Reset(Name(), X::kMaterialReset);
}

X::cVideoBroadcastChannel() = default;
X::~cVideoBroadcastChannel() = default;

void X::SetName(const cIGZString &name) { mName.mString.AsInterface()->Copy(name); }

// ---- the settings ----

bool X::Prepare()
{
    if (mPrepared) return true;
    ScopedRef renderer{nullptr};
    GetService(kRendererId, kRendererIid, &renderer.mObject);
    mSoundRenderer.Assign(static_cast<cIGZSndSys *>(renderer.mObject));
    ScopedRef persist{nullptr};
    GetService(kPersistId, kPersistIid, &persist.mObject);
    bool result = false;
    if (persist.mObject) {
        mPersist.Assign(static_cast<cIGZUnknown *>(persist.mObject));
        BuildLists();
        mPrepared = 1;
        result = true;
    }
    persist.ReleaseObject();
    renderer.ReleaseObject();
    return result;
}

void X::BuildLists()
{
    auto *const persist = As<ifaces::cITSPersistSystem>(mPersist.Get());
    persist->ListKeysOfType(&mShows, mShowGroup);
    persist->ListKeysOfType(&mCommercials, mCommercialGroup);
    // Both alternative lists live to the end (freed commercials' first).
    DirKeyVector altShows;
    persist->ListKeysOfType(&altShows, mShowGroupAlt);
    // ORIGINAL-BUG: 0x3bd720 swaps the alternative keys over the whole show list, reading past the end of a shorter
    // alternative list (std::swap_ranges over mShows' length).
    if (!altShows.empty()) std::swap_ranges(mShows.begin(), mShows.end(), altShows.begin());
    DirKeyVector altCommercials;
    persist->ListKeysOfType(&altCommercials, mCommercialGroupAlt);
    // ORIGINAL-BUG: as above, over the commercial list.
    if (!altCommercials.empty()) std::swap_ranges(mCommercials.begin(), mCommercials.end(), altCommercials.begin());
}

// ---- the receivers ----

bool X::AddReceiver(uint32_t id)
{
    if (mReceivers.find(id) != mReceivers.end()) return true;
    fx::CountedRef<cVideoBroadcastReceiver> receiver(
        new cVideoBroadcastReceiver(id, static_cast<uint32_t>(mState), mKey, mPlayOnce, mDontRestart));
    bool result = false;
    if (receiver->CreateRenderer()) {
        mReceivers[id] = receiver;
        if (!IsPlaying()) Open();
        if (mMovie.Get()) {
            fx::CountedRef<cIGZUnknown> stream;
            mMovie->QueryInterface(kStreamIid, Out(stream));
            receiver->SetStream(stream.Get());
            if (receiver->Start()) {
                ApplyEmitter();
                result = true;
            }
        }
    }
    return result;
}

bool X::HasReceiver(uint32_t id) { return mReceivers.find(id) != mReceivers.end(); }

bool X::RemoveReceiver(uint32_t id)
{
    const auto found = mReceivers.find(id);
    if (found == mReceivers.end()) return false;
    fx::CountedRef<cVideoBroadcastReceiver> receiver(found->second);
    mReceivers.erase(found);
    receiver->Stop();
    receiver->ReleaseObjects();
    if (mReceivers.empty()) Stop();
    return true;
}

void X::StopReceivers()
{
    for (auto &entry : mReceivers) {
        fx::CountedRef<cVideoBroadcastReceiver> receiver(entry.second);
        receiver->Stop();
    }
}

// ---- playing ----

bool X::Open()
{
    if (mReceivers.empty()) return false;
    cGZPersistResourceKey key{};
    if (!PickNextKey(&key)) return false;
    uint32_t decoderClass = cIGZVideoDecoder::kDirectShowClass;
    mStream.Reset();
    if (!OpenStream(&key, Out(mStream))) return false;
    // The decoder by the file's first three bytes (the buffer is not cleared first: a short read leaves it as it was).
    char magic[3];
    mStream->Read(magic, sizeof(magic));
    mStream->SeekToBegin();
    if (magic[0] == 'M' && magic[1] == 'A' && magic[2] == 'D') decoderClass = cIGZVideoDecoder::kMadCowClass;
    cIGZCOM *const com = GZCOM();
    mMovie.Reset();
    if (!NewObject(com, decoderClass, cIGZVideoDecoder::kIid, Out(mMovie))) return false;
    if (!mMovie->Init()) return false;
    mStream->SetBuffering(kStreamBuffer, 0);
    mMovie->Open(mStream.Get(), kDecoderOpenMode);
    mEmitter.Assign(new cVideoBroadcastSoundEmitterProxy);
    mMovie->SetSound(static_cast<cIGZSnd *>(mEmitter.Get()));
    if (!CreateTexture(Name(), mMovie.Get())) return false;
    if (!mMovie->Play()) {
        RemoveKey(&key);
        return false;
    }
    if (mSoundRenderer.Get() && TSGlobals()->TestingCheatsEnabled()) {
        fx::CountedRef<cITSAudioEvent> event;
        cIGZCOM *const director = GZCOM();
        event.Reset();
        NewObject(director, kEventClass, cITSAudioEvent::kIid, Out(event));
        if (event.Get()) {
            event->SetEventId(kCheatEvent);
            event->SetUint32(kChannelKeyKey, mKey);
            event->SetUint32(kZeroKey, 0);
            event->SetText(kNameKey, mName.mString.AsInterface());
            mSoundRenderer->DispatchEvent(event.Get());
        }
    }
    mPlaying = 1;
    return true;
}

bool X::Start()
{
    StopReceivers();
    Stop();
    Open();
    if (mMovie.Get()) {
        fx::CountedRef<cIGZUnknown> stream;
        mMovie->QueryInterface(kStreamIid, Out(stream));
        for (auto &entry : mReceivers) {
            fx::CountedRef<cVideoBroadcastReceiver> receiver(entry.second);
            receiver->SetStream(stream.Get());
            receiver->Start();
        }
    }
    ApplyEmitter();
    return true;
}

bool X::Stop()
{
    if (mStrategy.Get()) {
        fx::CountedRef<cIVideoTextureUpdateStrategy> face;
        mStrategy->QueryInterface(cIVideoTextureUpdateStrategy::kIid, Out(face));
        face->SetDecoder(nullptr);
    }
    if (mMovie.Get()) {
        mMovie->Stop();
        mMovie->Shutdown();
        mMovie.Reset();
    }
    if (mEmitter.Get()) {
        mEmitter->Shutdown();
        mEmitter.Reset();
    }
    if (mStream.Get()) {
        mStream->Close();
        mStream.Reset();
    }
    mPlaying = 0;
    return true;
}

bool X::Close()
{
    ReleaseTexture();
    mPrepared = 0;
    mSoundRenderer.Reset();
    return true;
}

bool X::IsPlaying() { return mMovie.Get() ? mMovie->IsPlaying() : false; }

void X::Advance()
{
    if (mTexture.Get()) mTexture->Redraw();
}

// ---- the shared bodies ----

bool X::PickNextKey(cGZPersistResourceKey *out)
{
    const uint32_t shows = static_cast<uint32_t>(mShows.size());
    const uint32_t commercials = static_cast<uint32_t>(mCommercials.size());
    int32_t state;
    if (mPlayOnce) {
        mState = 1;
        state = 1;
    } else {
        state = mState;
        if (state == -1) {
            mState = 0;
            state = 0;
        }
        if (commercials == 0 && shows == 0) return false;
    }
    for (;;) {
        switch (state) {
        case 0: { // the next show, in order
            bool found = false;
            if (static_cast<int32_t>(shows) > 0) {
                uint32_t index = mShowIndex;
                if (index >= mShows.size()) {
                    mShowIndex = 0;
                    index = 0;
                }
                *out = mShows[index];
                ++mShowIndex;
                found = true;
            }
            mState = 2;
            state = 2;
            if (found) return true;
            break;
        }
        case 1: { // the games file: the alternative group's when a segment has it, else the main group's
            cGZPersistResourceKey key{kGamesType, mShowGroupAlt, mFileInstance, 0};
            fx::CountedRef<cIGZUnknown> segment;
            void *const resources =
                reinterpret_cast<void *>(As<ifaces::cITSPersistSystem>(mPersist.Get())->GetResourceManager());
            if (As<ifaces::cIGZPersistResourceManager>(resources)->FindSegmentWithKey(
                    reinterpret_cast<const ::cGZPersistResourceKey *>(&key), Out(segment)))
                *out = key;
            else
                *out = cGZPersistResourceKey{kGamesType, mShowGroup, mFileInstance, 0};
            return true;
        }
        case 2: // a commercial: the one, or one at random other than the last
            mState = 0;
            if (commercials == 0) {
                state = 0;
                break;
            }
            if (commercials == 1) {
                *out = mCommercials[0];
                return true;
            } else {
                cRZRandom random;
                random.ConstructAt(UINT32_MAX, kRandomSite);
                uint32_t index;
                do {
                    index = random.RandomUint32Uniform(static_cast<uint32_t>(mCommercials.size()));
                } while (index == mLastCommercial);
                *out = mCommercials[index];
                mLastCommercial = index;
                return true;
            }
        default: // any other state: the image loops here for ever
            break;
        }
    }
}

bool X::CreateTexture(const char *name, cIGZVideoDecoder *decoder)
{
    uint32_t width = 0;
    uint32_t height = 0;
    if (!name || !decoder || !decoder->GetSize(&width, &height)) return false;
    // The side: the power of two above 0.7 of the width, from 64 up to 4096.
    const uint32_t wanted = static_cast<uint32_t>(static_cast<int64_t>(static_cast<float>(width) * kTextureScale));
    uint32_t shift = 6;
    for (uint32_t bit = 1u << shift; bit <= wanted;) {
        ++shift;
        bit <<= 1;
        if (shift >= 12) break;
    }
    const uint32_t side = 1u << shift;
    nGZSceneGraph::cITextureManager *const textures = nGZSceneGraph::TextureManager();
    if (!textures) return false;
    ResetMaterial();
    cIGZCOM *const com = GZCOM();
    mTexture.Reset();
    NewObject(com, kTextureClass, nGZSceneGraph::cIProceduralTexture::kIid, Out(mTexture));
    if (!mTexture.Get()) return false;
    mStrategy.Assign(NewStrategy());
    mTexture->CreateClosest(reinterpret_cast<nRZSceneGraph::cITextureUpdateStrategy *>(mStrategy.Get()), side, side, 1,
                            0x10, 0, 1.0f);
    fx::CountedRef<cIVideoTextureUpdateStrategy> face;
    mStrategy->QueryInterface(cIVideoTextureUpdateStrategy::kIid, Out(face));
    face->SetDecoder(decoder);
    textures->Add(mTexture.Get(), name, kTextureAddFlags);
    return true;
}

void X::ReleaseTexture()
{
    ResetMaterial();
    mStrategy.Reset();
    mTexture.Reset();
}

bool X::SoundOfFirstReceiver(void **out)
{
    if (mReceivers.empty()) return false;
    cVideoBroadcastReceiver *const first = mReceivers.begin()->second.Get();
    ScopedRef sounds{nullptr};
    GetService(kSoundManagerId, kSoundManagerIid, &sounds.mObject);
    bool result = false;
    if (sounds.mObject)
        result = static_cast<cITSAudioSoundManager *>(sounds.mObject)->GetSoundEmitter(first->mInstance, 1, out);
    sounds.ReleaseObject();
    return result;
}

bool X::OpenStream(const cGZPersistResourceKey *key, void **out)
{
    void *const persist = CachedServiceGetter<ts2_rva_10faf6c, kPersistId, kPersistIid>();
    if (!persist) return false;
    void *const resources = reinterpret_cast<void *>(As<ifaces::cITSPersistSystem>(persist)->GetResourceManager());
    const auto *const resourceKey = reinterpret_cast<const ::cGZPersistResourceKey *>(key);
    fx::CountedRef<cIGZUnknown> segment;
    if (!As<ifaces::cIGZPersistResourceManager>(resources)->FindSegmentWithKey(resourceKey, Out(segment))) {
        segment.Reset();
        return false;
    }
    bool result = false;
    fx::CountedRef<cIGZUnknown> directory;
    if (segment->QueryInterface(kDirectoryFilesIid, Out(directory))) {
        // A directory segment: a file of the resource's path.
        fx::CountedRef<cIGZFile> file;
        cIGZCOM *const com = GZCOM();
        file.Reset();
        NewObject(com, kFileClass, kFileIid, Out(file));
        if (file.Get()) {
            file->AddRef();
            *out = file.Get();
            SGString path;
            As<ifaces::cIGZPersistDBSegmentDirectoryFiles>(directory.Get())
                ->GetFilePath(const_cast<cGZPersistResourceKey *>(key), path.mString.AsInterface());
            file->SetPath(*path.mString.AsInterface());
            result = file->Open(1, 2, 1);
        }
        return result;
    }
    // Else the record, opened for reading and wrapped as a file.
    fx::CountedRef<cIGZUnknown> record;
    if (As<ifaces::cIGZPersistDBSegment>(segment.Get())->OpenRecord(resourceKey, Out(record), kOpenRead)) {
        fx::CountedRef<cIGZUnknown> serial;
        record->QueryInterface(kSerialRecordIid, Out(serial));
        fx::CountedRef<cIGZUnknown> wrapper;
        cIGZCOM *const com = GZCOM();
        wrapper.Reset();
        NewObject(com, kRecordFileClass, kRecordFileIid, Out(wrapper));
        if (wrapper.Get()) {
            wrapper->AddRef();
            auto *const asFile = As<ifaces::cIGZDBSerialRecordAsIGZFile>(wrapper.Get());
            asFile->SetRecord(serial.Get());
            *out = asFile->AsFile();
            return true;
        }
        serial.Reset();
    }
    // ORIGINAL-BUG: 0x3bd558 closes the record also when OpenRecord failed and left it null (a null call).
    As<ifaces::cIGZPersistDBRecord>(record.Get())->Close();
    return false;
}

void X::RemoveKey(const cGZPersistResourceKey *key)
{
    const DirKeyEqual equal;
    for (auto it = mShows.begin(); it != mShows.end(); ++it) {
        if (equal(*it, *key)) {
            mShows.erase(it);
            return;
        }
    }
    for (auto it = mCommercials.begin(); it != mCommercials.end(); ++it) {
        if (equal(*it, *key)) {
            mCommercials.erase(it);
            return;
        }
    }
}

void X::ApplyEmitter()
{
    if (!mEmitter.Get()) return;
    fx::CountedRef<cIGZSnd> sound;
    SoundOfFirstReceiver(Out(sound));
    mEmitter->SetTarget(sound.Get());
}

// ---- the RVA hooks' entry points ----

using A = cVideoBroadcastChannelAdapters;

X *__fastcall A::Construct(Self *memory, void *) { return ::new (memory) Self; }

void __fastcall A::Destruct(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->Self::~Self();
}

X *__fastcall A::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

bool __fastcall A::AddReceiver(Self *self, void *, uint32_t id)
{
    [[msvc::forceinline_calls]] return self->Self::AddReceiver(id);
}
bool __fastcall A::PickNextKey(Self *self, void *, cGZPersistResourceKey *out)
{
    [[msvc::forceinline_calls]] return self->Self::PickNextKey(out);
}
bool __fastcall A::CreateTexture(Self *self, void *, const char *name, cIGZVideoDecoder *decoder)
{
    [[msvc::forceinline_calls]] return self->Self::CreateTexture(name, decoder);
}
void __fastcall A::ReleaseTexture(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->Self::ReleaseTexture();
}
bool __fastcall A::SoundOfFirstReceiver(Self *self, void *, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::SoundOfFirstReceiver(out);
}
bool __fastcall A::OpenStream(Self *self, void *, const cGZPersistResourceKey *key, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::OpenStream(key, out);
}
bool __fastcall A::HasReceiver(Self *self, void *, uint32_t id)
{
    [[msvc::forceinline_calls]] return self->Self::HasReceiver(id);
}
bool __fastcall A::Prepare(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Prepare();
}
void __fastcall A::BuildLists(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->Self::BuildLists();
}
bool __fastcall A::IsPlaying(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::IsPlaying();
}
void __fastcall A::RemoveKey(Self *self, void *, const cGZPersistResourceKey *key)
{
    [[msvc::forceinline_calls]] self->Self::RemoveKey(key);
}
bool __fastcall A::RemoveReceiver(Self *self, void *, uint32_t id)
{
    [[msvc::forceinline_calls]] return self->Self::RemoveReceiver(id);
}
bool __fastcall A::Start(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Start();
}
void __fastcall A::SetSequential(Self *self, void *, uint32_t playOnce)
{
    self->SetSequential(static_cast<uint8_t>(playOnce));
}
void __fastcall A::SetName(Self *self, void *, const cIGZString *name)
{
    [[msvc::forceinline_calls]] self->Self::SetName(*name);
}
void __fastcall A::ApplyEmitter(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->Self::ApplyEmitter();
}
bool __fastcall A::Close(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Close();
}
bool __fastcall A::Open(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Open();
}
bool __fastcall A::Stop(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Stop();
}
void __fastcall A::StopReceivers(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->Self::StopReceivers();
}
void __fastcall A::Advance(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->Self::Advance();
}

} // namespace nTSSG
