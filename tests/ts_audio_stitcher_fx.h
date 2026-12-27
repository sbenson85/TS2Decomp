#pragma once
// The world of the sound stitchers' tests (tests/ts_audio_stitcher.cpp): that of audio_event_world.h, with the resources of the
// audio system, the sound engine's clock and the COM object that makes events added to it. The fakes log what is asked for, and
// what they answer is a value of the Band drawn from the seed or of the sound's id, never of the order of the calls.
//
// The sound manager holds the events it is given until the end of the step, as the game's holds them on its queue: a new player is
// only kept by the event that hands it over as the data source of its sound (0x2434ba runs Init before the first reference).
#include "audio_event_world.h"

#include "audio/cTSAudioResourceManager.h"
#include "audio/cTSAudioSoundManagerEvents.h"
#include "audio/cTSAudioSoundPlaylist.h"
#include "audio/cTSAudioSoundStitcherManager.h"
#include "gz/cIGZSnd.h"
#include "rz/StaticGetters.h"
#include "rz/cRZMessage2Standard.h"

#include <iterator>
#include <string>
#include <vector>

namespace stitcherfx {

using namespace eventworld;
using Manager = cTSAudioSoundStitcherManager;
using Stitcher = cTSAudioSoundStitcher;
using Player = cTSAudioSoundStitcherInstance;

// What the world is like for a seed.
struct Band {
    const char *tuning;       // "Stitchers"; null: the set has none
    bool makesEvents;         // the COM object
    bool hasServer;           // the message server, for the one who posts
    bool onSoundThread;       // the sound system runs on this thread
    bool hasEmitter, hasClock;
    uint32_t milliseconds;    // of the sound's time
    uint32_t phraseBytes;     // of the first sound
    bool formatless;          // decoders without a format
};
inline Band gBand;

inline void Refer(int &refs, const char *what, int by)
{
    refs += by;
    if (refs < 0) Say("%s: released too often", what);
}

// One of the sounds: how long it is and what it is made of come from its id.
class FakeSource : public gzsnd::cIGZSndDataSource {
public:
    int refs = 0;
    uint64_t id = 0;
    uint32_t at = 0;
    gzsnd::SndDataFormat format{};

    uint32_t Size() const { return gBand.phraseBytes * (1 + uint32_t(id) % 3) / 2; } // half a phrase to one and a half
    bool QueryInterface(uint32_t, void **) override { Say("a source asked"); return false; }
    uint32_t AddRef() override { return Refer(refs, "source", 1), uint32_t(refs); }
    uint32_t Release() override { return Refer(refs, "source", -1), uint32_t(refs); }
    void SetStream(cIGZPersistDBSerialRecord *) override { Say("SetStream"); }
    bool SetFileName(const char *) override { return Say("source slot 4"), false; }
    bool GetFileName(cIGZString *) override { return Say("source slot 5"), false; }
    bool Open() override { return Say("open"), true; }
    bool Close() override { return Say("close %08x", uint32_t(id)), true; }
    bool IsOpen() override { return Say("is open"), true; }
    uint32_t GetDataSize() override { return gBand.phraseBytes; }
    uint32_t Read(void *out, uint32_t size) override
    {
        const uint32_t read = (std::min)({size, Size() - at, 700u}); // no more than its buffer at once
        Say("read %08x: %u of %u", uint32_t(id), read, size);
        for (uint32_t i = 0; i < read; ++i) static_cast<uint8_t *>(out)[i] = uint8_t(id + at + i) | 1;
        at += read;
        return read;
    }
    bool Rewind() override { return Say("rewind"), false; }
    const gzsnd::SndDataFormat *GetFormat() override { return gBand.formatless ? nullptr : &format; }
    bool IsSupported() override { return Say("is supported"), true; }
    bool SetSupported(bool) override { return Say("set supported"), true; }
    uint32_t GetPosition() override { return Say("get position"), 0; }
    bool SetPosition(uint32_t) override { return Say("set position"), false; }
};
inline FakeSource gSources[256];
inline uint32_t gNextSource;

class FakeHitList : public cITSAudioSoundPlaylist {
public:
    int refs = 0;
    uint64_t id = 0;
    bool QueryInterface(uint32_t, void **) override { Say("a playlist asked"); return false; }
    uint32_t AddRef() override { return Refer(refs, "playlist", 1), uint32_t(refs); }
    uint32_t Release() override { return Refer(refs, "playlist", -1), uint32_t(refs); }
    bool Init() override { return Say("playlist Init"), true; }
    bool Shutdown() override { return Say("playlist Shutdown"), true; }
    void SetFlags(uint32_t) override { Say("playlist SetFlags"); }
    void ClearFlags(uint32_t) override { Say("playlist ClearFlags"); }
    bool Add(uint64_t) override { return Say("playlist Add"), true; }
    bool Remove(uint64_t) override { return Say("playlist Remove"), true; }
    bool Clear() override { return Say("playlist Clear"), true; }
    uint32_t GetCount() override { return Say("playlist GetCount"), 1; }
    void Shuffle() override { Say("playlist Shuffle"); }
    uint64_t PickSoundId() override { return Say("pick from %08x", uint32_t(id)), id ^ 0x500000005ull; }
    const SoundIdList *GetSoundIds() override { return Say("playlist GetSoundIds"), nullptr; }
    void Reset() override { Say("playlist Reset"); }
};
inline FakeHitList gHitList;

class FakeResources : public cITSAudioResourceManager {
public:
    cTSAudioEvent *definition = nullptr; // the answer for a sound with one
    bool QueryInterface(uint32_t, void **) override { return Say("the resources asked"), false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool Init() override { return Say("resources Init"), true; }
    bool Shutdown() override { return Say("resources Shutdown"), true; }
    bool StartPreloading() override { return Say("StartPreloading"), true; }
    bool ClearInitialized() override { return Say("ClearInitialized"), true; }
    void PostSegmentAdded(cIGZUnknown *) override { Say("PostSegmentAdded"); }
    bool GetSoundDefinition(uint64_t id, uint32_t iid, void **out) override
    {
        Say("definition %08x %08x as %08x", uint32_t(id >> 32), uint32_t(id), iid);
        if (!definition) return false;
        definition->AddRef();
        *out = static_cast<cITSAudioEvent *>(definition);
        return true;
    }
    bool GetHitList(uint64_t id, uint32_t iid, void **out) override
    {
        Say("hit list %08x %08x as %08x", uint32_t(id >> 32), uint32_t(id), iid);
        if (id % 3) return false;
        gHitList.id = id;
        gHitList.AddRef();
        *out = static_cast<cITSAudioSoundPlaylist *>(&gHitList);
        return true;
    }
    bool OpenDecoder(uint64_t id, void **out) override
    {
        Say("decoder %08x %08x", uint32_t(id >> 32), uint32_t(id));
        if (id % 8 == 7) return false;
        FakeSource &source = gSources[gNextSource++ % std::size(gSources)];
        if (source.refs) Say("no more sources");
        source.id = id, source.at = 0;
        source.format = {1, uint16_t(1 + id % 2), id % 5 ? 11025u : 22050u, 0, 4, uint16_t(id % 4 ? 16 : 8), 0};
        source.format.mBytesPerSecond = source.format.mSamplesPerSecond * source.format.mChannels * source.format.mBitsPerSample / 8;
        source.AddRef();
        *out = static_cast<gzsnd::cIGZSndDataSource *>(&source);
        return true;
    }
    bool CreateDecoder(cIGZPersistDBSerialRecord *, void **) override { return Say("CreateDecoder"), false; }
    cIGZPropertySetString *GetPropertySet() override { return Say("GetPropertySet"), nullptr; }
};
inline FakeResources gResources;

// The engine's sound, and its clock.
class FakeEmitter : public cIGZSndGetElapsedTime {
public:
    int refs = 0;
    bool QueryInterface(uint32_t iid, void **out) override
    {
        if (iid != cIGZSndGetElapsedTime::kIid) Say("the emitter asked for %08x", iid);
        if (!gBand.hasClock) return false;
        AddRef();
        *out = static_cast<cIGZSndGetElapsedTime *>(this);
        return true;
    }
    uint32_t AddRef() override { return Refer(refs, "emitter", 1), uint32_t(refs); }
    uint32_t Release() override { return Refer(refs, "emitter", -1), uint32_t(refs); }
    bool GetElapsedTime(uint32_t *elapsed) override { return *elapsed = gBand.milliseconds, true; }
};
inline FakeEmitter gEmitter;

class FakeCOM : public cIGZCOM {
public:
    bool QueryInterface(uint32_t, void **) override { return Say("COM asked"), false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t GetClassObject(uint32_t classId, uint32_t iid, void **out) override
    {
        if (classId != 0xcbc79579 || iid != cITSAudioEvent::kIid) Say("class %08x %08x", classId, iid);
        if (!gBand.makesEvents) return 0x5a00;
        auto *const event = new cTSAudioEvent(0);
        event->AddRef();
        *out = static_cast<cITSAudioEvent *>(event);
        return 0x5a01;
    }
    cIGZFrameWork *FrameWork() override { return Say("FrameWork"), nullptr; }
    bool AddLibrary(const cIGZString &) override { return Say("AddLibrary"), false; }
    void FreeUnusedLibraries() override { Say("FreeUnusedLibraries"); }
    bool CreateGuid(uint32_t *) override { return Say("CreateGuid"), false; }
    bool CreateGuids(uint32_t *, uint32_t) override { return Say("CreateGuids"), false; }
    bool RealInit() override { return Say("RealInit"), false; }
    void RealShutdown() override { Say("RealShutdown"); }
    void SetServiceRunning(bool) override { Say("SetServiceRunning"); }
    uint32_t EnumerateLibraries(LibraryCallback, void *) override { return Say("EnumerateLibraries"), 0; }
    uint32_t EnumerateLibrariesToArray(void **, uint32_t *) override { return Say("EnumerateLibrariesToArray"), 0; }
};
inline FakeCOM gCOM;
inline cIGZCOM *__cdecl StandCOM() { return &gCOM; }

// ---- the sound manager ----

inline std::vector<cITSAudioEvent *> gPosted; // held until the end of the step
inline uint32_t gNextInstance;
inline uint32_t gPosts;

void SayMoment();
inline void PostToSoundManager(cITSAudioEvent *event)
{
    ++gPosts;
    SayMoment();
    Say("post %s", DumpEvent(event).c_str());
    if (cIGZUnknown *const object = event->AsMessage()->GetIGZUnknown()) {
        void *face = nullptr;
        if (object->QueryInterface(cITSAudioEvent::kIid, &face)) {
            Say(" with %s", DumpEvent(static_cast<cITSAudioEvent *>(face)).c_str());
            static_cast<cITSAudioEvent *>(face)->Release();
        } else if (object->QueryInterface(gzsnd::cIGZSndDataSource::kIid, &face)) {
            Say(" with the source %u", static_cast<Player *>(static_cast<gzsnd::cIGZSndDataSource *>(face))->mSoundInstance);
            object->Release();
        } else {
            Say(" with something else");
        }
    }
    event->AddRef();
    const difftest::NotCounted bookkeeping;
    gPosted.push_back(event);
}
inline void LetEventsGo()
{
    for (cITSAudioEvent *const event : gPosted) event->Release();
    gPosted.clear();
}

inline void *gFrameworkService; // slot 5 of the framework as audio_event_world.h answers it

inline void SetUp(const Band &band)
{
    gBand = band;
    gNextSource = 0;
    gNextInstance = 0x700;
    for (FakeSource &source : gSources) source.refs = 0;
    gHitList.refs = gEmitter.refs = 0;
    *GameAddress<void *>(0x10cc654) = &gResources;
    *GameAddress<void *>(0x10f519c) = nullptr;
    *GameAddress<uint8_t>(0x10cc780) = 0;
    *GameAddress<uint32_t>(0x10cc784) = 0;

    gFrameworkService = F(kFramework).table[5];
    On<uint32_t(uint32_t, uint32_t, void **)>(kFramework, 5, [](Fake *self, void *, uint32_t service, uint32_t iid, void **out) {
        if (service == cGZMessageServer2::kServiceId && !gBand.hasServer) return Bool(false);
        return reinterpret_cast<uint32_t(__fastcall *)(Fake *, void *, uint32_t, uint32_t, void **)>(gFrameworkService)(self, nullptr, service, iid, out);
    });
    On<uint32_t(cIGZMessage2 *, uint32_t)>(kMessageServer, 4, [](Fake *, void *, cIGZMessage2 *message, uint32_t urgent) {
        auto *const data = static_cast<cIGZMessage2Standard *>(message);
        Say("message %08x: %u %u %u %u%u, urgent %u", data->GetType(), data->GetData1(), data->GetData2(), data->GetData3(), data->HasData4(),
            data->HasIGZUnknown(), urgent & 0xff);
        SayMoment();
        return Bool(true);
    });

    On<uint32_t(cIGZUnknown *)>(kSoundSystem, 8, [](Fake *, void *, cIGZUnknown *event) {
        void *face = nullptr;
        event->QueryInterface(cITSAudioEvent::kIid, &face);
        auto *const data = static_cast<cITSAudioEvent *>(face);
        Say("dispatch %s", DumpEvent(data).c_str());
        data->Release();
        // To the handlers in turn: the manager is one.
        return Bool(Ask(At(const_cast<void *>(gSubject), 4), 3, static_cast<void *>(event)));
    });
    On<uint32_t(void *)>(kSoundSystem, 15, [](Fake *, void *, void *handler) { return Say("add handler +%x", FaceOffset(handler)), Bool(true); });
    On<uint32_t(void *, uint32_t)>(kSoundSystem, 30, [](Fake *, void *, void *target, uint32_t period) {
        return Say("add target +%x every %u", FaceOffset(target), period), Bool(true);
    });
    On<uint32_t(void *)>(kSoundSystem, 31, [](Fake *, void *, void *target) { return Say("remove target +%x", FaceOffset(target)), Bool(true); });
    On<uint32_t()>(kSoundSystem, 51, [](Fake *, void *) { return uint32_t(GetCurrentThreadId()) + !gBand.onSoundThread; });

    On<void(cITSAudioEvent *)>(kSoundManager, 17, [](Fake *, void *, cITSAudioEvent *event) { PostToSoundManager(event); });
    On<uint32_t()>(kSoundManager, 38, [](Fake *, void *) { return Say("new instance"), ++gNextInstance; });
    On<uint32_t(uint32_t, uint32_t, void **)>(kSoundManager, 40, [](Fake *, void *, uint32_t instance, uint32_t master, void **out) {
        Say("emitter of %x, master %u", instance, master & 0xff);
        if (!gBand.hasEmitter) return Bool(false);
        gEmitter.AddRef();
        *out = static_cast<cIGZUnknown *>(&gEmitter);
        return Bool(true);
    });
    // 0x244682 asks for a name it does not look at; ours does not ask, so it is not logged.
    On<const char *(uint32_t, uint32_t)>(kSoundManager, 60, [](Fake *, void *, uint32_t, uint32_t) { return "a name"; });

    On<uint32_t()>(kObject, 21, [](Fake *, void *) { return Half(uint32_t(gScene.category * 9)); }); // the number of owner words
    On<void(uint32_t, uint32_t)>(kObject, 16, [](Fake *, void *, uint32_t index, uint32_t value) { Say("owner word %x = %x", index, value); });
}

// ---- the state ----

inline uint32_t Bits(float f) { return musicfx::Bits(f); }

inline void SayPlayer(const Player *player)
{
    Say("  player %x: object %u, refs %u, %u ms, %u bytes, %u left, source %x, %u%u%u, %u read, heard %08x to %08x, emitter %u",
        player->mSoundInstance, player->mObject, player->mRefCount, player->mPhraseMilliseconds, player->mPhraseBytes, player->mPhraseBytesLeft,
        player->mSource ? uint32_t(static_cast<FakeSource *>(player->mSource.Get())->id) : 0, player->mInitialized, player->mPlaying,
        player->mAudible, player->mPhrasesRead, Bits(player->mAudibleFrom), Bits(player->mAudibleTo), bool(player->mEmitter));
    const gzsnd::SndDataFormat &format = player->mFormat;
    Say("   format %u %u %u %u %u %u %u", format.mFormatTag, format.mChannels, format.mSamplesPerSecond, format.mBytesPerSecond, format.mBlockAlign,
        format.mBitsPerSample, format.mExtraSize);
    for (const auto &event : player->mEvents) Say("   waits: %s", DumpEvent(event.Get()).c_str());
}

// What the one who gets an event or a message finds: the leader, and what the players say of themselves.
inline void SayMoment()
{
    Say("  now: leader %u", *GameAddress<uint32_t>(0x10cc784));
    for (const auto &stitcher : static_cast<const Manager *>(gSubject)->mStitchers)
        for (const auto &player : stitcher->mPlayers)
            Say("  now %x: %u%u%u, object %u, %u wait", player->mSoundInstance, player->mInitialized, player->mPlaying, player->mAudible,
                player->mObject, uint32_t(player->mEvents.size()));
}

inline void SayManager(const Manager *manager)
{
    Say("refs %u, system %u, leader %x of %u", manager->mRefCount, bool(manager->mSoundSystem), *GameAddress<uint8_t>(0x10cc780),
        *GameAddress<uint32_t>(0x10cc784));
    for (const auto &held : manager->mStitchers) {
        const Stitcher &stitcher = *held.Get();
        Say(" stitcher %08x: %u players, started %u, refs %u, other %u", stitcher.mPrefix, stitcher.mPlayerCount, stitcher.mStarted,
            stitcher.mRefCount, bool(stitcher.mUnused08));
        for (const auto &player : stitcher.mPlayers) SayPlayer(player.Get());
    }
}

} // namespace stitcherfx
