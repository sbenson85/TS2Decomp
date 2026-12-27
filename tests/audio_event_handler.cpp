// Differential tests for cTSAudioEventHandler (src/audio/cTSAudioEventHandler.h).
//
// Each side's handler is built by its own factory (or constructor) and driven through its own vtables by the same steps, in
// the world of tests/audio_event_world.h: Init and Shutdown with the services there or not, the "EventHandler" property set
// loaded or not, sound events of every kind, the game's speed told, the references given back. The events are real ones,
// ours on both sides. Compared: the answers, every member, every request to the sound manager in order, the report lines,
// the references left, the blocks left behind.
//
// Covered RVAs: the factory 0x2136d9, the constructor 0x212eb1, the destructor 0x212f56 / 0x212fe8, QueryInterface 0x2137aa
// (+4 0x2137fd, +8 0x213805), HandleEvent 0x213007, DoMessage 0x213600, Init 0x213711, Shutdown 0x213aaa, LoadTuning 0x21380d.
//
// Narrowings:
// - 0x213aaa uses the sound system without a check (0x213acc): Shutdown follows an Init that found it.
// - 0x212eb1 leaves the two flags at +0x28 as the memory was (no store to them up to 0x212f4d); Init sets both. Ours start
//   false (DEVIATION(init) in the source), and the test gives the original's the same.
// - 0x213007 places a sound whose event has no position at what its stack held (0x2134e1 ignores GetVector3's answer): every
//   starting event has one, as those the game sends do.
// testselect: src/audio/cTSAudioAmbienceProperties
#include "audio_event_world.h"

#include "audio/cTSAudioEventHandler.h"
#include "free_recorder.h"

#include <iterator>
#include <memory>

namespace {

using namespace eventworld;
using Handler = cTSAudioEventHandler;

constexpr uint32_t kTables[] = {0xda8750, 0xda8768, 0xda877c}; // the faces at +0, +4, +8

template <uint32_t Offset> const void *OurTable() { return musicfx::OurTable<Handler, Offset>(); }
const vtpair::Entry kPairs[] = {
    {"cTSAudioEventHandler", kTables[0], &OurTable<0>},
    {"cTSAudioEventHandler+4", kTables[1], &OurTable<4>},
    {"cTSAudioEventHandler+8", kTables[2], &OurTable<8>},
};
REGISTER_VT_PAIRS(kPairs);

constexpr uint32_t kSpeedMessage = 0x86;

void SayHandler(const Handler *handler)
{
    Say("refs %u system %u library %u others %u %u speed %u %u", handler->mRefs,
        handler->mSoundSystem.Get() == static_cast<void *>(&F(kSoundSystem)),
        handler->mSoundLibrary.Get() == static_cast<void *>(&F(kSoundLibrary)), !!handler->mUnidentified18, !!handler->mUnidentified1C,
        handler->mNormalSpeed, handler->mFootstepsEnabled);
    const float *const tuning = &handler->mVoiceDippingVolume;
    Say("tuning %s %s", Vector(tuning).c_str(), Vector(tuning + 2).c_str());
    for (const uint32_t id : handler->mMessageIds) Say(" listens to %08x", id);
}

const char *const kSounds[] = {
    "door_open", "Vox_Hello", "vox", "cine_intro", "stereo_radio", "foot_walk", "FOOT_wood", "stop_door_open", "Stop_vox_hello",
    "stop_stopallsounds", "stopallsounds", "StopAllSounds", "startmusicdipping", "stopmusicdipping", "stop_", "", "stop_stereo", "vo", "stop",
    "a sound with quite a long name",
};

uint32_t gStarted, gStopped;

cTSAudioEvent *DrawEvent(std::mt19937 &rng)
{
    static const uint32_t kEventIds[] = {soundevent::kStart, soundevent::kStart, soundevent::kStart, soundevent::kStart,
                                         soundevent::kStop,  soundevent::kStop,  0x2cbf1a2b,         0x8dcc55e7, 0x1234};
    auto *const event = new cTSAudioEvent(kEventIds[rng() % std::size(kEventIds)]);
    event->AddRef();
    const cRZString name(kSounds[rng() % std::size(kSounds)]);
    if (rng() % 20) event->SetText(soundevent::kName, &name);
    if (rng() % 8) event->SetUint32(soundevent::kInstance, rng() % 3 ? rng() : 0);
    if (rng() % 2) event->SetUint32(soundevent::kObjectId, rng() % 3 ? kObjectId : 0);
    if (rng() % 4 == 0) event->AsMessage()->SetIGZUnknown(static_cast<cIGZUnknown *>(static_cast<void *>(&F(rng() % 3 ? kObject : kSim))));
    const float position[3] = {float(rng() % 100), float(rng() % 100) / 7.0f, 1.0f};
    event->SetVector3(soundevent::kPosition, position);
    if (rng() % 3 == 0) event->SetUint32(soundevent::kLowFilter, rng());
    if (rng() % 3 == 0) event->SetUint32(soundevent::kHighFilter, rng());
    if (rng() % 2) event->SetUint32(soundevent::kRoom, rng());
    if (rng() % 2) event->SetSint32(soundevent::kLevel, int32_t(rng()));
    if (rng() % 4) event->SetUint32(0xacbf1a9f, rng() % 5);
    if (rng() % 4) event->SetUint32(0xadcc5609, rng() % 3);
    return event;
}

} // namespace

DIFF_TEST(AudioEventHandler_Run, 0x2136d9)
{
    World world;
    gStarted = gStopped = 0;
    uint32_t initialised = 0, speeds = 0;
    for (const uint32_t seed : fuzz::Seeds(6000)) {
        std::mt19937 draw(seed);
        const Scene scene = DrawScene(draw);
        ResourceSet tuning;
        tuning.saysReads = true;
        for (const char *name : {"sfxdippingvolume", "voxdippingvolume", "musicdippingvolume", "dippingstarttime", "dippingstoptime"})
            if (draw() % 4) tuning.Set(name, float(draw() % 100) / 16.0f);
        const unsigned loading = draw() % 8;
        gSets["EventHandler"] = {loading != 0, loading == 1 ? nullptr : &tuning};
        // Now and then only one word of the commands' hashes is right: the sounds are none then.
        const auto spoil = [&] {
            if (seed % 4) return;
            for (const uint32_t cell : {0x10cc470u, 0x10cc478u, 0x10cc480u}) *GameAddress<uint32_t>(cell + (seed / 4 % 2) * 4) ^= 0x100;
        };
        spoil();
        const bool same = Compare(ctx, world, "handler", seed, scene, [&](bool ours, std::mt19937 &rng) {
            difftest::AllocationCounter blocks;
            Handler *handler;
            if (rng() % 2) {
                handler = ours ? Handler::Create() : ctx.Original<Handler *(__cdecl *)()>(0x2136d9)();
            } else {
                void *const block = ::operator new(sizeof(Handler));
                std::memset(block, 0xcd, sizeof(Handler));
                handler = ours ? cTSAudioEventHandlerAdapters::Construct(block, nullptr)
                               : ctx.Original<Handler *(__thiscall *)(void *)>(0x212eb1)(block);
                Say("in place %u", handler == block);
            }
            gSubject = handler;
            if (!ours) handler->mNormalSpeed = handler->mFootstepsEnabled = false;
            for (uint32_t face = 0; face < 3; ++face) SayTable("handler", handler, face * 4, ours, kTables[face]);
            SayHandler(handler);
            Slot<uint32_t>(handler, 1);

            void *const starter = At(handler, 8);
            bool ready = false;
            for (uint32_t step = 0, steps = 2 + rng() % 10; step < steps; ++step) {
                void *const face = At(handler, rng() % 3 * 4);
                switch (rng() % 8) {
                case 0:
                    if (ready) {
                        Say("shut down %u", Ask(starter, 4));
                        ready = false;
                    } else {
                        ready = Ask(starter, 3);
                        Say("init %u", ready);
                        initialised += ready;
                    }
                    break;
                case 1: {
                    static const uint32_t kIids[] = {1, 0xbb523bb2, 0x452294aa, 0x89e51472, 0, 0x1c45c26d};
                    const uint32_t iid = kIids[rng() % std::size(kIids)];
                    void *out = nullptr;
                    Say("query %08x: %u", iid, Ask(face, 0, iid, &out));
                    if (out) Say(" at +%x, release %u", FaceOffset(out), Slot<uint32_t>(face, 2));
                    break;
                }
                case 2: {
                    static const uint32_t kTypes[] = {kSpeedMessage, kSpeedMessage, 0xac910b06, 0x87};
                    auto *const message = new cTSAudioEvent(1);
                    message->AddRef();
                    message->AsMessage()->SetType(kTypes[rng() % std::size(kTypes)]);
                    Say("message %x: %u", message->AsMessage()->GetType(),
                        Ask(At(handler, 4), 3, static_cast<void *>(message->AsMessage())));
                    speeds += message->AsMessage()->GetType() == kSpeedMessage;
                    message->Release();
                    break;
                }
                case 3:
                    if (rng() % 4 == 0) {
                        On<uint32_t(uint32_t, void **)>(kMessage, 0, [](Fake *, void *, uint32_t iid, void **) {
                            Say("the event asked for %08x", iid);
                            return Bool(false);
                        });
                        Say("other event %u", Ask(handler, 3, static_cast<void *>(&F(kMessage))));
                        break;
                    }
                    handler->mNormalSpeed = rng() % 4 != 0;
                    handler->mFootstepsEnabled = rng() % 4 != 0;
                    [[fallthrough]];
                default: {
                    cTSAudioEvent *const event = DrawEvent(rng);
                    Say("%s", DumpEvent(event).c_str());
                    const bool handled = Ask(handler, 3, static_cast<void *>(static_cast<cITSAudioEvent *>(event)));
                    Say("handled %u, event kept %u", handled, event->Release());
                }
                }
                SayHandler(handler);
            }
            if (rng() % 4 == 0) {
                Slot<void *>(handler, 4, 0u);
                ::operator delete(handler);
            } else {
                Say("add %u", Slot<uint32_t>(At(handler, 4), 1));
                for (uint32_t left = 1; left;) Say("release %u", left = Slot<uint32_t>(At(handler, rng() % 3 * 4), 2));
            }
            blocks.Stop();
            Say("%lld blocks left", blocks.Blocks());
            if (!ours) return;
            gStarted += gLog.find("\nstart ") != std::string::npos;
            gStopped += gLog.find("\nstop ") != std::string::npos;
        });
        spoil();
        gSets.clear();
        if (!same) break;
    }
    fuzz::RequireOccurred(ctx, "a handler initialised", initialised, 1000);
    fuzz::RequireOccurred(ctx, "the game's speed told", speeds, 1000);
    fuzz::RequireOccurred(ctx, "a sound started", gStarted, 500);
    fuzz::RequireOccurred(ctx, "a sound stopped", gStopped, 500);
}
