// Differential test for the sound stitchers (lane 261225zq): cTSAudioSoundStitcherManager, cTSAudioSoundStitcher and
// cTSAudioSoundStitcherInstance, all in src/audio/.
//
// Each side's manager is built by its own factory and driven through its own vtables by the same steps, in the world of
// tests/ts_audio_stitcher_fx.h: Init and Shutdown with the property set and the sound system there or not, sounds of several bands
// started and stopped by the events of the game, the messages of the bands' objects, the clock, the engine reading each player's
// sound. Some steps call a player's or a stitcher's function itself, the image's by its RVA. The players and stitchers are the
// side's own. Compared after every step: the answers, every member of the manager, its stitchers and their players, the events
// that wait, the samples read, the two statics; every request in order, the report lines; at the end the references left and
// the blocks left behind.
//
// Covered RVAs. The manager: 0x2332ee 0x232f11 0x232fc3 0x233044 0x233698 0x233326 0x233728 0x233111 0x233820 0x2331be 0x233098
// 0x233784 0x2338ca 0x23392b 0x233840. The stitcher: 0x24315e 0x2431ae 0x243200 0x24321f 0x243231 0x243649 0x243716 0x2437a1 0x243831
// 0x2437fa 0x2437d2. The player: 0x2440ac 0x244140 0x2441b7 0x24479d 0x2441e4 0x244a2f 0x244a5b 0x244baf 0x2447c7 0x244c9b 0x244564
// 0x24490c 0x244a23.
//
// Narrowings:
// - 0x233326 (Init): a prefix in the property set has three characters or more. The original keeps the first four bytes of its
//   buffer, those behind the end too, and 0x243231 (StartSound) compares them with a name's (0x243284); ours takes zeros for the
//   missing ones (DEVIATION(init) in the source). With such prefixes a shorter name matches none either way.
// - 0x233326 (Init): a property set that was loaded is given out (0x233417 uses it unasked), as the resource manager does.
// - 0x233326 and 0x233728 run with a message server: 0x1c0458 (AddNotifications) and its opposite call it unasked (0x1c0485). The
//   one who posts a message may find none.
// - 0x24490c (Read) never ends for a phrase of no bytes (0x244a12 goes round while bytes are left), on both sides: the first sound of a band here lasts a millisecond or more.
#include "ts_audio_stitcher_fx.h"

#include "difftest.h"
#include "fuzz_helpers.h"

#include "audio/cEventModifiers.h"

namespace {

using namespace stitcherfx;

constexpr uint32_t kManagerTables[] = {0xdabaa8, 0xdabac0, 0xdabad4, 0xdabae8, 0xdabafc}; // the faces at +0, +4, ... +0x10
constexpr uint32_t kStitcherTable = 0xdadd54, kPlayerTable = 0xdadefc, kPlayerCountedTable = 0xdadf44;

template <class T, uint32_t Offset> const void *OurTable() { return musicfx::OurTable<T, Offset>(); }
const vtpair::Entry kPairs[] = {
    {"cTSAudioSoundStitcherManager", kManagerTables[0], &OurTable<Manager, 0>},
    {"cTSAudioSoundStitcherManager+4", kManagerTables[1], &OurTable<Manager, 4>},
    {"cTSAudioSoundStitcherManager+8", kManagerTables[2], &OurTable<Manager, 8>},
    {"cTSAudioSoundStitcherManager+0xc", kManagerTables[3], &OurTable<Manager, 0xc>},
    {"cTSAudioSoundStitcherManager+0x10", kManagerTables[4], &OurTable<Manager, 0x10>},
    {"cTSAudioSoundStitcher", kStitcherTable, [] { return musicfx::OurTable<Stitcher, 0>(1u, 1u); }},
    {"cTSAudioSoundStitcherInstance", kPlayerTable, [] { return musicfx::OurTable<Player, 0>(1u, 1u, uint16_t(1), uint16_t(8)); }},
    {"cTSAudioSoundStitcherInstance+4", kPlayerCountedTable, [] { return musicfx::OurTable<Player, 4>(1u, 1u, uint16_t(1), uint16_t(8)); }},
};
REGISTER_VT_PAIRS(kPairs);

const char *const kTunings[] = {
    "jazz,2,rock,1",      "jazz,1,rock,3,pop_,2", "jazz,0,rock,9,synth,1,pop_,8", ",,jazz,,3,,",  "jazz",         "jazz,2,rock",
    "",                   nullptr,                "jazz,x,rock,2",                "Jazz,2,abc,1", "jazz_and_more,1,rock,2", "rock,4294967295,jazz,3",
};
const char *const kSounds[] = {
    "jazz_melody_a_a", "jazz_melody_b_b", "jazz_melody_c_k", "JAZZ_Melody_B_C", "jazz_bass", "jazz_a_l", "jazz_d_a", "jazz_a-b", "rock_a_b",
    "rock_solo_c_a",   "rock_drums",      "pop_song_a_d",    "synth_a_b",       "synt_b_b",  "abc",      "a_a",      "b_k",      "other_sound_b_e", "ab",
};
const uint32_t kPlayingObjects[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10};

Band DrawBand(std::mt19937 &rng)
{
    Band band{};
    band.tuning = kTunings[rng() % std::size(kTunings)];
    band.makesEvents = rng() % 12 != 0;
    band.hasServer = rng() % 8 != 0;
    band.onSoundThread = rng() % 2;
    band.hasEmitter = band.hasClock = true;
    band.phraseBytes = 200 + rng() % 3000;
    band.formatless = rng() % 20 == 0;
    return band;
}

uint32_t gStarted, gVariants, gOwnerWords, gLongReads, gEdges;

// One of the players, and the stitcher it belongs to. Null without any.
struct Pick {
    Stitcher *stitcher = nullptr;
    Player *player = nullptr;
};
Pick PickPlayer(Manager *manager, std::mt19937 &rng)
{
    uint32_t count = 0;
    for (const auto &stitcher : manager->mStitchers) count += uint32_t(stitcher->mPlayers.size());
    if (!count) return {};
    uint32_t at = rng() % count;
    // Mostly one that plays.
    std::vector<Pick> playing;
    {
        const difftest::NotCounted bookkeeping;
        for (const auto &stitcher : manager->mStitchers)
            for (const auto &player : stitcher->mPlayers)
                if (player->mPlaying) playing.push_back({stitcher.Get(), player.Get()});
    }
    Pick pick;
    if (!playing.empty() && rng() % 4) pick = playing[rng() % playing.size()];
    else
        for (const auto &stitcher : manager->mStitchers)
            for (const auto &player : stitcher->mPlayers)
                if (at-- == 0) pick = {stitcher.Get(), player.Get()};
    const difftest::NotCounted bookkeeping;
    std::vector<Pick>().swap(playing);
    return pick;
}

void SayTables(const Manager *manager, bool ours)
{
    for (uint32_t face = 0; face < std::size(kManagerTables); ++face) SayTable("manager", manager, face * 4, ours, kManagerTables[face]);
    for (const auto &stitcher : manager->mStitchers) {
        SayTable("stitcher", stitcher.Get(), 0, ours, kStitcherTable);
        for (const auto &player : stitcher->mPlayers) {
            SayTable("player", player.Get(), 0, ours, kPlayerTable);
            SayTable("player", player.Get(), 4, ours, kPlayerCountedTable);
        }
    }
}

cTSAudioEvent *NewSound(std::mt19937 &rng)
{
    auto *const event = new cTSAudioEvent(cEMStitcherModifier::kStitcherStart);
    event->AddRef();
    const cRZString name(kSounds[rng() % std::size(kSounds)]);
    if (rng() % 20) event->SetText(soundevent::kName, &name);
    if (rng() % 10) event->SetUint32(soundevent::kObjectId, kPlayingObjects[rng() % (rng() % 4 ? 4 : std::size(kPlayingObjects))]);
    if (rng() % 4 == 0) event->SetFloat(0x1234, 0.5f);
    return event;
}

void Query(void *object, void *face, const uint32_t *iids, size_t count, std::mt19937 &rng)
{
    const uint32_t iid = iids[rng() % count];
    void *out = nullptr;
    Say("query %08x: %u", iid, Ask(face, 0, iid, &out));
    if (out) Say(" at +%x, release %u", P(out) - P(object), Slot<uint32_t>(face, 2));
}

} // namespace

DIFF_TEST(AudioStitcher_Run, 0x2332ee)
{
    World world;
    const musicfx::RealImport threads("GetCurrentThreadId");
    const shape::StandIn com{0x1ae18d, &GZCOM, &StandCOM};
    for (const uint32_t cell : {0x10cc654u, 0x10f519cu, 0x10cc780u, 0x10cc784u}) world.globals.SetWord(cell, 0);
    gStarted = gVariants = gOwnerWords = gLongReads = gEdges = 0;
    uint32_t initialised = 0;
    for (const uint32_t seed : fuzz::Seeds(3000)) {
        std::mt19937 draw(seed);
        Scene scene = DrawScene(draw);
        const Band band = DrawBand(draw);
        ResourceSet tuning;
        if (band.tuning) tuning.Set("Stitchers", band.tuning);
        const unsigned loading = draw() % 12;
        gSets["StitcherManager"] = {loading != 0, &tuning};
        const unsigned definition = draw() % 6;
        const bool same = Compare(ctx, world, "stitchers", seed, scene, [&](bool ours, std::mt19937 &rng) {
            SetUp(band);
            const auto call = [&]<class Fn>(Fn, uint32_t rva) { return ctx.Original<Fn>(rva); };
            using Plain = uint32_t(__thiscall *)(void *);
            using WithWord = uint32_t(__thiscall *)(void *, uint32_t);
            gResources.definition = nullptr;
            if (definition < 2) {
                gResources.definition = new cTSAudioEvent(0);
                gResources.definition->AddRef();
                if (definition) gResources.definition->SetUint32(0xff099db2, 8000);
            }
            difftest::AllocationCounter blocks;
            Manager *const manager = ours ? Manager::Create() : ctx.Original<Manager *(__cdecl *)()>(0x2332ee)();
            gSubject = manager;
            SayTables(manager, ours);
            Slot<uint32_t>(manager, 1);
            bool ready = false;
            const auto toggle = [&] {
                gBand.hasServer = true; // see the narrowing at 0x1c0458
                if (ready) {
                    Say("shut down %u", Ask(manager, 4));
                    ready = false;
                } else {
                    ready = Ask(manager, 3);
                    Say("init %u", ready);
                    initialised += ready;
                }
                gBand.hasServer = band.hasServer;
            };
            if (rng() % 10) toggle();
            for (uint32_t step = 0, steps = 4 + rng() % 24; step < steps; ++step) {
                const unsigned operation = rng() % 24;
                Say("-- %u", operation);
                switch (operation) {
                case 0:
                    if (rng() % 4 == 0) toggle();
                    break;
                case 1: {
                    static const uint32_t kIids[] = {1, cITSAudioSoundStitcherManager::kIid, Manager::kEventHandlerIid, 0x452294aa, 0, 0xef73718f};
                    Query(manager, At(manager, rng() % 5 * 4), kIids, std::size(kIids), rng);
                    break;
                }
                case 2: { // the stops
                    static const uint32_t kEvents[] = {0x2dcae8ef, 0x2dcae8ef, 0x6a451908, 0x6a451908, 0x0ef3afc9, 0x1234};
                    auto *const event = new cTSAudioEvent(kEvents[rng() % std::size(kEvents)]);
                    event->AddRef();
                    event->SetUint32(rng() % 2 ? sound_manager::kObjectKey : sound_manager::kInstanceKey, kPlayingObjects[rng() % 4]);
                    if (rng() % 3 == 0) event->SetUint32(sound_manager::kInstanceKey, kPlayingObjects[rng() % 4]);
                    Say("%s", DumpEvent(event).c_str());
                    const bool handled = Ask(At(manager, 4), 3, static_cast<void *>(static_cast<cITSAudioEvent *>(event)));
                    Say("handled %u, kept %u", handled, event->Release());
                    break;
                }
                case 3: {
                    if (rng() % 3 == 0) {
                        On<uint32_t(uint32_t, void **)>(kMessage, 0, [](Fake *, void *, uint32_t iid, void **) {
                            return Say("the event asked for %08x", iid), Bool(false);
                        });
                        Say("other event %u", Ask(At(manager, 4), 3, static_cast<void *>(&F(kMessage))));
                        break;
                    }
                    static const uint32_t kTypes[] = {0x8ef23da7, 0x8ef23da7, 0x8ef23da7, 0xb5, 0xb6, 0xb7};
                    const uint32_t type = kTypes[rng() % std::size(kTypes)];
                    if (rng() % 8 == 0) { // a message without values
                        On<uint32_t()>(kMessage, 4, [](Fake *, void *) { return 0x8ef23da7u; });
                        On<uint32_t(uint32_t, void **)>(kMessage, 0, [](Fake *, void *, uint32_t iid, void **) {
                            return Say("the message asked for %08x", iid), Bool(false);
                        });
                        Say("plain message %u", Ask(At(manager, 0xc), 3, static_cast<void *>(&F(kMessage))));
                        break;
                    }
                    cRZMessage2Standard message;
                    message.AddRef(), message.AddRef();
                    message.SetType(type);
                    message.SetData1(rng() % 6 ? kObjectId : 77);
                    message.SetData2(rng() % 5 ? rng() % 30 : 0xffff8000u + rng() % 0x8000);
                    message.SetData3(rng());
                    const bool without = rng() % 8 == 0; // the globals
                    void *const globals = *GameAddress<void *>(svcfx::kAppCell);
                    if (without) *GameAddress<void *>(svcfx::kAppCell) = nullptr;
                    Say("message %08x %x %x: %u", type, message.GetData1(), message.GetData2(),
                        Ask(At(manager, 0xc), 3, static_cast<void *>(static_cast<cIGZMessage2 *>(&message))));
                    *GameAddress<void *>(svcfx::kAppCell) = globals;
                    break;
                }
                case 4:
                case 5:
                    gBand.hasEmitter = rng() % 8 != 0, gBand.hasClock = rng() % 8 != 0;
                    gBand.milliseconds = rng() % 4 ? rng() % 600 : rng();
                    if (const Pick pick = PickPlayer(manager, rng); pick.player && rng() % 8) { // about when it begins or ends to be heard
                        const float edge = rng() % 2 ? pick.player->mAudibleFrom : pick.player->mAudibleTo;
                        if (edge > 0 && edge < 1000) gBand.milliseconds = uint32_t(edge * 1000) + rng() % 3, ++gEdges;
                    }
                    Slot<void>(At(manager, 8), 3, uint32_t(rng()));
                    break;
                case 6: { // a player's own functions
                    const Pick pick = PickPlayer(manager, rng);
                    if (!pick.player) break;
                    switch (rng() % 8) {
                    case 0:
                        if (!pick.player->mInitialized) pick.player->mFormat.mFormatTag = 7, pick.player->mFormat.mExtraSize = 9;
                        Say("Init %u", uint8_t(ours ? pick.player->Init() : call(Plain{}, 0x2441e4)(pick.player)));
                        break;
                    case 1: Say("Shutdown %u", uint8_t(ours ? pick.player->Shutdown() : call(Plain{}, 0x244a2f)(pick.player))); break;
                    case 2: Say("Start %u", uint8_t(ours ? pick.player->Start(3) : call(WithWord{}, 0x244a5b)(pick.player, 3))); break;
                    case 3: Say("Stop %u", uint8_t(ours ? pick.player->Stop() : call(Plain{}, 0x244baf)(pick.player))); break;
                    case 4: { // no event, or one without values
                        On<uint32_t(uint32_t, void **)>(kMessage, 0, [](Fake *, void *, uint32_t iid, void **) {
                            return Say("the event asked for %08x", iid), Bool(false);
                        });
                        auto *const event = rng() % 2 ? reinterpret_cast<cITSAudioEvent *>(&F(kMessage)) : nullptr;
                        ours ? pick.player->QueueEvent(event) : void(call(WithWord{}, 0x2447c7)(pick.player, uint32_t(P(event))));
                        break;
                    }
                    case 5: ours ? pick.player->Update(5) : void(call(WithWord{}, 0x244c9b)(pick.player, 5)); break;
                    case 6:
                        pick.stitcher->mUnused08.Assign(reinterpret_cast<cIGZUnknown *>(&F(kMessage)));
                        Say("Shutdown %u", uint8_t(ours ? pick.stitcher->Shutdown() : call(Plain{}, 0x24321f)(pick.stitcher)));
                        Say("%d references to what it held", F(kMessage).refs);
                        break;
                    default: {
                        static const uint32_t kIids[] = {1, gzsnd::cIGZSndDataSource::kIid, 0, 0xbc7957d};
                        Query(pick.player, At(pick.player, rng() % 2 * 4), kIids, std::size(kIids), rng);
                    }
                    }
                    break;
                }
                case 7: { // its slots that answer a constant
                    const Pick pick = PickPlayer(manager, rng);
                    if (!pick.player) break;
                    void *const face = pick.player;
                    const uint32_t word = rng();
                    Slot<void>(face, 3, 0u);
                    Say("slots %u%u%u%u%u %x %u%u%u %x %u", Ask(face, 4, word), Ask(face, 5, word), Ask(face, 6), Ask(face, 7), Ask(face, 8),
                        Slot<uint32_t>(face, 9), Ask(face, 11), Ask(face, 13), Ask(face, 14, word & 1), Slot<uint32_t>(face, 15),
                        Ask(face, 16, word));
                    Say("format at +%x", Slot<uint32_t>(face, 12) - P(face));
                    break;
                }
                case 8:
                    if (rng() % 3 == 0) gBand.makesEvents = !gBand.makesEvents;
                    break;
                case 9: // no event at all
                    Say("no event %u", ours ? manager->StartSound(nullptr) : uint8_t(call(WithWord{}, 0x233840)(manager, 0)));
                    break;
                case 10:
                case 11:
                case 12:
                case 13:
                case 14:
                case 15: { // the engine reads
                    static uint8_t samples[6000];
                    const Pick pick = PickPlayer(manager, rng);
                    if (!pick.player || !pick.player->mPhraseBytes) break;
                    const uint32_t size = rng() % 12 ? 1 + rng() % 5999 : 0;
                    std::memset(samples, 0xee, sizeof samples);
                    if (rng() % 6 == 0) pick.player->mPhrasesRead += 1000 + rng() % 5000; // a band that has played for a while
                    const uint32_t before = pick.player->mPhrasesRead;
                    const uint8_t variant = *GameAddress<uint8_t>(0x10cc780);
                    const uint32_t read = Slot<uint32_t>(pick.player, 10, static_cast<void *>(samples), size);
                    uint32_t sum = 0;
                    for (const uint8_t sample : samples) sum = sum * 31 + sample;
                    Say("read %u of %u: %08x", read, size, sum);
                    if (ours) {
                        gLongReads += pick.player->mPhrasesRead > before + 1;
                        gVariants += *GameAddress<uint8_t>(0x10cc780) != variant;
                    }
                    break;
                }
                default: {
                    cTSAudioEvent *const event = NewSound(rng);
                    Say("%s", DumpEvent(event).c_str());
                    const bool handled = Ask(At(manager, 4), 3, static_cast<void *>(static_cast<cITSAudioEvent *>(event)));
                    Say("handled %u, then %s", handled, DumpEvent(event).c_str());
                    Say("kept %u", event->Release());
                }
                }
                LetEventsGo();
                SayManager(manager);
            }
            SayTables(manager, ours);
            if (rng() % 4 == 0) {
                Slot<void *>(At(manager, 0x10), 3, 0u);
                ::operator delete(manager);
            } else {
                Say("add %u", Slot<uint32_t>(At(manager, 4), 1));
                for (uint32_t left = 1; left;) Say("release %u", left = Slot<uint32_t>(At(manager, rng() % 5 * 4), 2));
            }
            if (gResources.definition) Say("definition %u", gResources.definition->mRefCount);
            blocks.Stop();
            Say("%lld blocks left", blocks.Blocks());
            if (gResources.definition) gResources.definition->Release();
            for (const FakeSource &source : gSources)
                if (source.refs) Say("source %x: %d references", uint32_t(source.id), source.refs);
            if (gHitList.refs || gEmitter.refs) Say("references left %d %d", gHitList.refs, gEmitter.refs);
            if (!ours) return;
            gStarted += gLog.find("started 1") != std::string::npos;
            gOwnerWords += gLog.find("Setting band object") != std::string::npos;
        });
        gSets.clear();
        if (!same) break;
    }
    fuzz::RequireOccurred(ctx, "a manager initialised", initialised, 1000);
    fuzz::RequireOccurred(ctx, "a stitcher started", gStarted, 1000);
    fuzz::RequireOccurred(ctx, "a new variant of the leader's", gVariants, 100);
    fuzz::RequireOccurred(ctx, "a read over more than one phrase", gLongReads, 300);
    fuzz::RequireOccurred(ctx, "the clock at the edge of a sound", gEdges, 300);
    fuzz::RequireOccurred(ctx, "an object's word set", gOwnerWords, 100);
}
