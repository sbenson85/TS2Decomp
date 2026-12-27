// Differential test for cTSAudioMusicManager's work (lane 261224b, src/audio/cTSAudioMusicManagerWorkers.size.cpp).
//
// AudioMusicWorkers_Run: a manager made by the original's constructor against one made by ours, with real states and real
// music (tests/audio_music_instance.cpp's world of fakes under them), through the same random calls of: AddState (0x2159c2),
// FindState (0x215e74), ClearStates (0x21753e), DoSetState (0x2175cb), DoStopAllStates (0x217c55), IsPlaying (0x217365),
// DoQueueState (0x217490), DoQueueMusic (0x21745e), StartQueued (0x21738b), DoStart (0x217845), DoStop (0x217be2),
// StartStream (0x2163d2), StopStream (0x2166ba), FindWallSourceType (0x215f00), OnLotLoad (0x216270), OnNeighborhoodLoad
// (0x2162fd), OnLotChange (0x21670f), OnModeEnter (0x215ff8), NameToWord (0x21737b), WordToName (0x2168f9), SetupStations
// (0x216d55), SetupCustomStations (0x216a18), ClearStationNames (0x215a59), AddDirectory (0x215b2d), FindDirectory
// (0x215c91), FindStationDirectory (0x215c55), FindPlaylist (0x215dd5), ClearDirectories (0x2174a7). The manager's own slots
// they call run for real, on the sound system's thread or off it (then the events they send are logged by content).
//
// Stood in on both sides: the directories' files (0x2383aa, 0x23877d; tests/audio_music_directory.cpp), the title lookup
// (0x233d0a), the game state controller (0x20dde0), the COM object (0x1ae18d: fake playlists), the audio resource manager
// (0x213f5c: a real property set of ours for the ini file's stations), the place of a tile on the terrain (0x7dcc00), the
// thread id. Compared after every call: the result,
// the manager's fields, the states with all their music, the stations, directories and playlists by content, the event log,
// the fakes' counts.
//
// 0x215f00 narrowed twice. It releases the music it found, which the state handed out uncounted (0x215fe2; 0x239d8d counts
// nothing), so in the original the music would be destroyed while it plays: the test gives every piece an extra count on
// the original's side and expects exactly the found one's gone. And the event always has a place: without one the original
// compares with the frame's garbage (0x215f22 ignores the result). In StartStream's "wall" both sides' are stood in.
// AudioMusicWorkers_Wall has what ours does in both cases (DEVIATION in the source).
// 0x215e74, 0x215c91, 0x215c55 and 0x215dd5 narrowed: the reference handed in is empty, as every caller clears it; the original
// stores over what it held without a release (0x215ee8, 0x215e4e).
// 0x238d24 leaves the place of a new piece of music unwritten (tests/audio_music_instance.cpp): zeros here (gZeroedSize).
#include "audio_music_world.h"
#include "difftest.h"
#include "vt_pairs.h"

#include "audio/cTSAudioMusicManager.h"
#include "audio/cTSAudioSoundInstanceServices.h" // AcquireAudioResourceManager
#include "gz/cGZPropertySet.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/nGZLog.h"
#include "world/WorldTileMath.h"

#include <cstdint>
#include <cstring>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace musicworkers_test {

using namespace musicworld;
using Mgr = cTSAudioMusicManager;
using State = cTSAudioMusicManagerState;
using Instance = cTSAudioMusicPlayingInstance;
using Directory = cTSAudioMusicDirectory;

enum : unsigned { kController = kOthers, kPersist, kAudioResources, kCom, kIntro, kCustoms, kMulti0, kMultis = 3 };
constexpr uint32_t kThread = 0x7777;

bool gOnThread, gHasController, gBuildModeOnly, gHasPersist;
uint32_t gMessageType;
const char *gLotName;
cGZPropertySetString *gStations, *gIniStations; // this side's
std::vector<CustomPlaylist *> *gCustoms;

const char *const kTypes[] = {"rock", "Rock", "pop", "NHood", "Build", "Buy", "CAS", "jazz", "", "my station"};
const char *const kQualities[] = {"exp", "cheap", "CHEAP", ""};
const char *const kStreams[] = {"stereo_rock", "stereo_Rock_cheap", "stereo_off", "stereo_VOLUME", "stereo_lopass_x", "stereo_hipass",
                                "stereo_wall", "stereo", "stereo_pop_exp_x", "stereo__", "stereo_jazz_cheap", "stereo_wall_cheap",
                                "", "stereo_NHood"};
const char *const kCategories[] = {"Rock", "rock,pop", "Pop,JAZZ,pop", "", ",rock", "NHood", "jazz,", "build,buy,cas,nhood"};
const uint32_t kStates[] = {Mgr::kNeighborhoodState, Mgr::kCreateASimState, Mgr::kLiveState, Mgr::kBuildState, Mgr::kBuyState, 0, 0x1234};
template <class T, size_t N> T Pick(T const (&list)[N], uint32_t r) { return list[r % N]; }

// ---- stand-ins ----
void __cdecl StandThread(uint32_t *out) { *out = kThread; }
uint32_t __fastcall StandLoad(Directory *directory, void *)
{
    Ev(0x2383aa);
    Text(svcfx::gEv, &directory->mType);
    const uint32_t r = gRng();
    if (r % 7) directory->mHitList.Assign(reinterpret_cast<cITSAudioSoundPlaylist *>(&F(r % 2 ? kPlaylistA : kPlaylistB)));
    return r % 6 != 0;
}
uint32_t __fastcall StandUnload(Directory *directory, void *)
{
    Ev(0x23877d);
    Text(svcfx::gEv, &directory->mType);
    return 1;
}
uint32_t __cdecl StandTitle(cRZString *title, uint32_t low, uint32_t high)
{
    Ev(0x233d0a);
    Text(svcfx::gEv, title);
    Ev(low);
    Ev(high);
    if (high % 3 == 0) return 0;
    title->mString = high % 3 == 1 ? "One title for several" : "Title " + std::to_string(high % 100);
    return 1;
}
float *__cdecl StandPosition(float *out, const int32_t *fixed, int32_t level)
{
    for (uint32_t w : {0x7dcc00u, uint32_t(fixed[0]), uint32_t(fixed[1]), uint32_t(level)}) Ev(w);
    out[0] = float(fixed[1]) / 16.0f;
    out[1] = float(fixed[0]) / 16.0f;
    out[2] = float(level) * 3.0f;
    return out;
}
void *__cdecl StandController() { return gHasController ? &F(kController) : nullptr; }
void *__cdecl StandCom() { return &F(kCom); }
void **__fastcall StandAudioResources(void **holder)
{
    HandOut(P(holder), F(kAudioResources));
    return holder;
}
uint32_t __fastcall StandWall(Mgr *, void *, cITSAudioEvent *event, cRZString *type)
{
    Ev(0x215f00);
    musicfx::DumpEvent(svcfx::gEv, event);
    Text(svcfx::gEv, type);
    if (gRng() % 3 == 0) return 0;
    type->mString = Pick(kTypes, gRng());
    return 1;
}

// ---- the fakes' answers ----
uint32_t SystemService(Obj *self, uint32_t *a)
{
    if (a[1] == 0x9af5e924) return gHasPersist ? HandOut(a[2], F(kPersist)) : 0x100u;
    return GetSystemService(self, a);
}
uint32_t LoadStationSet(Obj *, uint32_t *a)
{
    for (int i = 0; i < 4; ++i) Ev(reinterpret_cast<const uint32_t *>(uintptr_t(a[0]))[i]);
    if (gRng() % 9 == 0) return 0x100;
    gStations->AddRef();
    *static_cast<void **>(reinterpret_cast<void *>(uintptr_t(a[2]))) = static_cast<cIGZPropertySetString *>(gStations);
    return 1;
}
uint32_t IniStations(Obj *, uint32_t *) { return P(static_cast<cIGZPropertySetString *>(gIniStations)); }
uint32_t NewPlaylist(Obj *, uint32_t *a)
{
    const uint32_t r = gRng();
    return r % 15 ? HandOut(a[2], F(kMulti0 + r % kMultis)) : 0;
}
uint32_t BuildModeOnly(Obj *, uint32_t *) { return 0x700u | uint32_t(gBuildModeOnly); }
uint32_t MessageType(Obj *, uint32_t *) { return gMessageType; }
uint32_t LotName(Obj *, uint32_t *a)
{
    if (!gLotName) return 0;
    auto *const name = new cRZString(gLotName);
    name->AddRef();
    *static_cast<cIGZString **>(reinterpret_cast<void *>(uintptr_t(a[1]))) = name;
    return 1;
}
uint32_t RendererThread(Obj *, uint32_t *) { return gOnThread ? kThread : kThread + 1; }
uint32_t TakeEvent(Obj *, uint32_t *a)
{
    musicfx::DumpEvent(svcfx::gEv, reinterpret_cast<cITSAudioEvent *>(uintptr_t(a[0])));
    return 1;
}
uint32_t LogHandler(Obj *, uint32_t *a) // a piece of music, by its +8 face
{
    Ev(shape::Word(reinterpret_cast<const uint8_t *>(uintptr_t(a[0])) - 8, 0x34));
    return 1;
}
uint32_t AnyObjects(Obj *, uint32_t *) { return P(&F(kObjects)); }
int32_t gPlace[2];
uint32_t FixedPosition(Obj *, uint32_t *) { return P(gPlace); }
uint32_t PlaylistsOf(Obj *, uint32_t *) { return P(gCustoms); }

void SetOwnWorld(uint32_t r)
{
    gOnThread = r % 4 != 0 || !gHasRenderer; // off it, the events go to the renderer (0x21554f reads it unchecked)
    gHasPersist = r / 4 % 8 != 0;
    gBuildModeOnly = r / 32 % 4 == 0;
    gHasController = true;
    gPlace[0] = int32_t(r / 128 % 4000);
    gPlace[1] = int32_t(r / 1024 % 7000);
}

void BuildOwnFakes(uint32_t seed)
{
    BuildFakes(seed);
    SetOwnWorld(seed * 2654435761u >> 4);
    F(kFramework).Set(5, "ddx", 0, &SystemService); // the holder is a local
    F(kRenderer).Set(15, "x", 0, &LogHandler);      // the music, by its object
    F(kRenderer).Set(16, "x", 0, &LogHandler);
    F(kRenderer).Set(51, 0, 0, &RendererThread);
    F(kRenderer).Set(8, "x", 0, &TakeEvent);        // the event by its content
    F(kRenderer).Set(12, "x", 0, &TakeEvent);
    F(kSoundManager).Set(17, "x", 0, &TakeEvent);
    F(kGlobals).Set(26, 0, 0, &AnyObjects);
    F(kObject).Set(36, 0, 0xabcd0000u | (seed % 5 ? seed % 5 : 0xfffeu)); // a short
    F(kObject).Set(33, 0, 0, &FixedPosition);
    F(kObject).Set(43, 0, seed / 7 % 8);
    F(kController).Set(19, 0, 0, &BuildModeOnly);
    F(kPersist).Set(5, "xdxdd", 0, &LoadStationSet); // the key by its words
    F(kAudioResources).Set(12, 0, 0, &IniStations);
    F(kCom).Set(3, "ddx", 0, &NewPlaylist);
    F(kIntro).Set(20, 0, 0x234);
    F(kIntro).Set(22, "dddd", 0, &Watch);
    F(kCustoms).Set(5, 0, 0, &PlaylistsOf);
    F(kMessage).Set(4, 0, 0, &MessageType);
    F(kMessage).Set(29, "dx", 0, &LotName);
    for (unsigned i = 0; i < kMultis; ++i) {
        F(kMulti0 + i).Set(3, 0);
        F(kMulti0 + i).Set(6, "d");
        F(kMulti0 + i).Set(10, 0, 0, &SoundCount);
        F(kMulti0 + i).Set(15, "p");
    }
    *GameAddress<void *>(0x10faf6c) = seed % 4 ? &F(kPersist) : nullptr;
}

cGZPropertySetString *MakeSet(uint32_t seed, unsigned most)
{
    std::mt19937 rng(seed);
    auto *const set = new cGZPropertySetString;
    set->AddRef();
    const char *const names[] = {"Rock Station", "pop", "NHood", "Build", "jazz radio", "Rock"};
    for (unsigned n = rng() % (most + 1); n-- > 0;) {
        const GZServiceString key(Pick(names, rng()));
        gz::AnyString text(Pick(kCategories, rng()));
        set->SetProperty(&key, &text);
    }
    return set;
}

// ---- the manager's content ----
void DumpMusic(Blob &b, const Instance *music)
{
    b.push_back(music->mRefCount);
    b.push_back(svcfx::Norm(P(music->mPlaylist.Get())));
    for (const Instance::Vec3 *v : {&music->mPosition, &music->mDirection})
        for (float f : {v->x, v->y, v->z}) b.push_back(Bits(f));
    for (uint32_t offset : {0x30u, 0x34u, 0x38u, 0x3cu, 0x40u, 0x44u, 0x48u, 0x50u, 0x54u, 0x7cu, 0x80u, 0x84u, 0x88u, 0x8cu, 0x90u,
                            0x94u, 0x98u, 0x9cu, 0xa0u, 0xa4u, 0xa8u})
        b.push_back(shape::Word(music, offset));
    b.push_back(music->mPlaying | music->mRestarted << 1 | music->mPlaced << 2 | music->mPaused << 3);
    Text(b, &music->mName);
}
void DumpState(Blob &b, const State *state)
{
    if (!state) return b.push_back(0xdead0005);
    b.push_back(state->mId);
    b.push_back(state->mRefCount);
    b.push_back(state->mLock.mBlock->lockCount);
    b.push_back(uint32_t(state->mInstances.size()));
    for (const auto &music : state->mInstances) DumpMusic(b, music.Get());
}
void DumpNames(Blob &b, const music::NameList &names)
{
    b.push_back(uint32_t(names.size()));
    for (const auto &name : names) Text(b, static_cast<const cRZString *>(name.Get()));
}
void DumpMap(Blob &b, const MusicPlaylistMap &map)
{
    b.push_back(uint32_t(map.size()));
    for (const auto &[word, playlist] : map) b.push_back(word), b.push_back(svcfx::Norm(P(playlist.Get())));
}
void DumpDirectory(Blob &b, const Directory *directory)
{
    if (!directory) return b.push_back(0xdead0006);
    b.push_back(directory->mRefCount);
    Text(b, &directory->mType);
}
void Dump(Blob &b, const Mgr *mgr)
{
    b.push_back(uint32_t(mgr->mStates.size()));
    for (const auto &state : mgr->mStates) DumpState(b, state.Get());
    for (const auto *state : {mgr->mCurrentState.Get(), mgr->mPlayingState.Get()}) b.push_back(state ? state->mId : 0xdead0005);
    for (uint32_t w : {mgr->mPlayingStateId, mgr->mPreviousStateId, mgr->mQueuedState, mgr->mQueuedObjectId,
                       uint32_t(mgr->mLoadingLot), uint32_t(mgr->mQueuedStopFirst), uint32_t(mgr->mStartQueued)})
        b.push_back(w);
    Text(b, &mgr->mQueuedType);
    b.push_back(svcfx::Norm(P(mgr->mIntroSound.Get())));
    b.push_back(mgr->mLock.mBlock->lockCount);
    b.push_back(uint32_t(mgr->mDirectories.size()));
    for (const auto &directory : mgr->mDirectories) DumpDirectory(b, directory.Get());
    DumpNames(b, mgr->mNoTracks);
    DumpNames(b, mgr->mStationTitles);
    DumpNames(b, mgr->mCustomStationNames);
    b.push_back(uint32_t(mgr->mStations.size()));
    for (const MusicStation &station : mgr->mStations) {
        b.push_back(music::LowWord(station.id));
        b.push_back(music::HighWord(station.id));
        Text(b, &station.name);
        Text(b, &station.title);
    }
    DumpMap(b, mgr->mStationPlaylists);
    DumpMap(b, mgr->mCustomPlaylists);
}
void DumpSet(Blob &b, cGZPropertySetString *set)
{
    GZServiceString name;
    void *value;
    for (bool more = set->GetFirst(&name, &value); more; more = set->GetNext(&name, &value)) {
        Text(b, name.c_str());
        Text(b, static_cast<const cRZString *>(static_cast<const gz::AnyString *>(value)->mString));
    }
}

// ---- the calls ----
// What is already done when the sound manager or the intro's sound is asked.
Mgr *gMgr;
void WatchManager()
{
    Ev(uint32_t(gMgr->mStates.size()));
    Ev(gMgr->mLoadingLot);
}

struct Op {
    unsigned kind;
    uint32_t arg, arg2;
};
constexpr unsigned kKinds = 40;

State *NewState(uint32_t id)
{
    void *const memory = ::operator new(sizeof(State));
    if (gOurs) return ::new (memory) State(id);
    gCtx->Original<void *(__thiscall *)(void *, uint32_t)>(0x239c97)(memory, id);
    return static_cast<State *>(memory);
}

template <class Visit> void EachMusic(const Mgr *mgr, Visit visit)
{
    for (const auto &state : mgr->mStates)
        for (const auto &music : state->mInstances) visit(music.Get());
}

cITSAudioEvent *NewSoundEvent(uint32_t r, bool place)
{
    cITSAudioEvent *const event = new cTSAudioEvent(0x2bc250e7);
    event->AddRef();
    const float at[3] = {float(r % 100), float(r / 100 % 100), float(r / 10000 % 7)};
    if (place) event->SetVector3(0xabcb73f3, at);
    if (r / 3 % 4) event->SetUint32(0x0c683d79, r / 12 % 4);
    if (r / 5 % 4) event->SetSint32(0x0c683d7d, int32_t(r / 20 % 4) - 1);
    return event;
}

// 0x215f00, the found music's count put right after the original (see the file comment).
bool FindWall(difftest::Context &ctx, Mgr *mgr, cITSAudioEvent *event, cRZString *type)
{
    if (gOurs) return mgr->FindWallSourceType(event, type);
    std::vector<std::pair<Instance *, uint32_t>> counts;
    EachMusic(mgr, [&](Instance *music) { counts.push_back({music, music->mRefCount++}); });
    const bool found = ctx.Original<bool(__thiscall *)(void *, cITSAudioEvent *, cRZString *)>(0x215f00)(mgr, event, type);
    unsigned released = 0;
    for (const auto &[music, count] : counts) {
        if (music->mRefCount == count) ++released;
        music->mRefCount = count;
    }
    if (released != unsigned(found)) ctx.Fail("0x215f00 released %u pieces of music, found %d", released, found);
    return found;
}

void RunOp(difftest::Context &ctx, Blob &b, Mgr *mgr, const Op &op, uint32_t seed)
{
    const uint32_t a = op.arg, c = op.arg2;
    const cRZString type(Pick(kTypes, a)), quality(Pick(kQualities, a / 16));
    const uint32_t object = c % 5;
    switch (op.kind) {
    case 0:
    case 1: {
        const cRZAutoRefCount<State> state(a % 9 ? NewState(Pick(kStates, c % 5)) : nullptr);
        Call<0x2159c2>(mgr, &Mgr::AddState, state.Get());
        break;
    }
    case 2: {
        Mgr::StateRef out;
        b.push_back(Call<0x215e74>(mgr, &Mgr::FindState, Pick(kStates, a), &out));
        b.push_back(out ? out->mId : 0);
        break;
    }
    case 3:
        if (a % 4 == 0) Call<0x21753e>(mgr, &Mgr::ClearStates);
        break;
    case 4:
    case 5:
    case 6: Call<0x2175cb>(mgr, &Mgr::DoSetState, Pick(kStates, a), c % 2 != 0); break;
    case 7: Call<0x217c55>(mgr, &Mgr::DoStopAllStates); break;
    case 8: b.push_back(Call<0x217365>(mgr, &Mgr::IsPlaying)); break;
    case 9: Call<0x217490>(mgr, &Mgr::DoQueueState, Pick(kStates, a), c % 2 != 0); break;
    case 10: Call<0x21745e>(mgr, &Mgr::DoQueueMusic, object, Pick(kTypes, a)); break;
    case 11: Call<0x21738b>(mgr, &Mgr::StartQueued); break;
    case 12:
    case 13:
    case 14:
    case 15:
    case 16: b.push_back(Call<0x217845>(mgr, &Mgr::DoStart, object, c / 5 % 3, int32_t(c / 15 % 3) - 1, type, quality)); break;
    case 17: b.push_back(Call<0x217be2>(mgr, &Mgr::DoStop, object)); break;
    case 18:
    case 19:
    case 20: {
        shape::StandIn wall(0x215f00, &Mgr::FindWallSourceType, &StandWall);
        cITSAudioEvent *const event = NewSoundEvent(c, true);
        b.push_back(Call<0x2163d2>(mgr, &Mgr::StartStream, event, cRZString(Pick(kStreams, a)), c));
        b.push_back(event->Release());
        break;
    }
    case 21: {
        cITSAudioEvent *const event = NewSoundEvent(c, true);
        b.push_back(Call<0x2166ba>(mgr, &Mgr::StopStream, event, cRZString(Pick(kStreams, a)), object));
        b.push_back(event->Release());
        break;
    }
    case 22:
    case 23:
    case 24: {
        if (!mgr->mCurrentState) break; // StartStream, the only caller, has checked it (0x2163ea)
        cITSAudioEvent *const event = a % 13 ? NewSoundEvent(c, true) : nullptr;
        cRZString out("before");
        b.push_back(FindWall(ctx, mgr, event, &out));
        Text(b, &out);
        if (event) b.push_back(event->Release());
        break;
    }
    case 25:
    case 26: {
        const uint32_t types[] = {0xb3, 0x4c8e7905, 0xb4, 0x4c8e7904};
        gMessageType = Pick(types, a);
        if (c % 2) mgr->mLoadingLot = true;
        if (c / 2 % 3) mgr->mIntroSound.Assign(reinterpret_cast<cIGZSnd *>(&F(kIntro)));
        b.push_back(Call<0x216270>(mgr, &Mgr::OnLotLoad, reinterpret_cast<cIGZMessage2Standard *>(&F(kMessage))));
        break;
    }
    case 27:
        gMessageType = a % 4 ? 0xb6 : 0xb5;
        if (c % 3) mgr->mIntroSound.Assign(reinterpret_cast<cIGZSnd *>(&F(kIntro)));
        b.push_back(Call<0x2162fd>(mgr, &Mgr::OnNeighborhoodLoad, reinterpret_cast<cIGZMessage2Standard *>(&F(kMessage))));
        break;
    case 28:
    case 29: {
        const uint32_t types[] = {0xb4, 0x2bea2063, 0x2bea2063, 0xb5};
        const char *const lots[] = {"CAS!", "cas!", "YACAS!", "N001_Lot1", nullptr, "CAS"};
        gMessageType = Pick(types, a);
        gLotName = Pick(lots, a / 4);
        gHasController = c % 4 != 0;
        b.push_back(Call<0x21670f>(mgr, &Mgr::OnLotChange, reinterpret_cast<cIGZMessage2Standard *>(&F(kMessage))));
        break;
    }
    case 30:
    case 31:
        gEventSound = a % 12; // the message's first word: the mode
        if (c % 3 == 0) mgr->mPlayingStateId = Mgr::kLiveState;
        b.push_back(Call<0x215ff8>(mgr, &Mgr::OnModeEnter, reinterpret_cast<cIGZMessage2Standard *>(&F(kMessage))));
        break;
    case 32: {
        cRZString out("before");
        const uint32_t word = Call<0x21737b>(mgr, &Mgr::NameToWord, Pick(kTypes, a));
        b.push_back(word);
        b.push_back(Call<0x2168f9>(mgr, &Mgr::WordToName, word, &out));
        Text(b, &out);
        break;
    }
    case 33: {
        gStations = MakeSet(seed + a, 4);
        gIniStations = MakeSet(seed + c, 2);
        b.push_back(Call<0x216d55>(mgr, &Mgr::SetupStations));
        DumpSet(b, gStations);
        DumpSet(b, gIniStations);
        b.push_back(gStations->Release());
        b.push_back(gIniStations->Release());
        break;
    }
    case 34:
        if (a % 4) b.push_back(Call<0x216a18>(mgr, &Mgr::SetupCustomStations));
        else Call<0x215a59>(mgr, &Mgr::ClearStationNames);
        break;
    case 35: b.push_back(Call<0x215b2d>(mgr, &Mgr::AddDirectory, type)); break;
    case 36: {
        Mgr::DirectoryRef out;
        b.push_back(Call<0x215c91>(mgr, &Mgr::FindDirectory, type, &out));
        DumpDirectory(b, out.Get());
        break;
    }
    case 37: { // a known station, one that differs in a word, none
        uint64_t id = uint64_t(a) << 32 | c;
        if (!mgr->mStations.empty()) id = (a % 2 ? mgr->mStations.front() : mgr->mStations.back()).id;
        if (a / 2 % 4 == 0) id ^= a / 8 % 2 ? 1ull : 1ull << 32;
        Mgr::DirectoryRef out;
        b.push_back(Call<0x215c55>(mgr, &Mgr::FindStationDirectory, id, &out));
        DumpDirectory(b, out.Get());
        break;
    }
    case 38: {
        Mgr::PlaylistRef out;
        b.push_back(Call<0x215dd5>(mgr, &Mgr::FindPlaylist, type, a / 16 % 5 ? &out : nullptr));
        b.push_back(svcfx::Norm(P(out.Get())));
        break;
    }
    default:
        if (c % 3 == 0) Call<0x2174a7>(mgr, &Mgr::ClearDirectories);
        else if (c % 3 == 1 && mgr->mCurrentState) Call<0x23a6a7>(mgr->mCurrentState.Get(), &State::UpdateAll, a % 9000);
        break;
    }
}

uint32_t MusicByObject(const void *music) { return shape::Word(music, 0x34) << 16 ^ shape::Word(music, 0x40); }

} // namespace musicworkers_test

using namespace musicworkers_test;

DIFF_TEST(AudioMusicWorkers_Run, 0x217845)
{
    Scope scope(ctx);
    scope.globals.SetWord(0x10faf6c, 0);
    // The words of "musicCategories", which the original's start-up code computes.
    scope.globals.SetWord(0x10cc4a0, music::GroupOf("musicCategories"));
    scope.globals.SetWord(0x10cc4a4, music::WordOf("musicCategories"));
    musicfx::gZeroedSize = sizeof(Instance);
    musicfx::gObjectName = &MusicByObject;
    shape::StandIn thread(0x1b9cad, &nGZLog::StoreCurrentThreadId, &StandThread);
    shape::StandIn load(0x2383aa, &Directory::Load, &StandLoad);
    shape::StandIn unload(0x23877d, &Directory::Shutdown, &StandUnload);
    shape::StandIn title(0x233d0a, &FindTrackTitle, &StandTitle);
    shape::StandIn position(0x7dcc00, &worldmath::FixedToPosition, &StandPosition);
    shape::StandIn controller(0x20dde0, &GetGameStateController, &StandController);
    shape::StandIn com(0x1ae18d, &GZCOM, &StandCom);
    shape::StandIn audioResources(0x213f5c, &AcquireAudioResourceManager, &StandAudioResources);

    for (uint32_t seed = 1; seed <= 3000; ++seed) {
        std::mt19937 rng(seed);
        std::vector<Op> ops;
        for (unsigned i = rng() % 5; i-- > 0;) ops.push_back({0, rng(), rng()});
        if (rng() % 3) ops.push_back({33, rng(), rng()});
        for (unsigned n = 5 + rng() % 50; n-- > 0;) ops.push_back({rng() % kKinds, rng(), rng()});
        const uint32_t customs = rng();
        std::vector<Blob> results[2];
        for (int side = 0; side < 2; ++side) {
            gOurs = side == 1;
            BuildOwnFakes(seed);
            musicfx::BuildPool();
            gNextSound = 0;
            gCustoms = new std::vector<CustomPlaylist *>;
            for (unsigned i = 0; i < customs % 4; ++i) {
                auto *const custom = new CustomPlaylist;
                custom->playlist.Assign(reinterpret_cast<cITSAudioSoundPlaylist *>(&F(i % 2 ? kPlaylistA : kPlaylistB)));
                custom->name.Assign(new cRZString(Pick(kTypes, customs >> (4 * i + 4) & 15)));
                gCustoms->push_back(custom);
            }
            void *const memory = ::operator new(sizeof(Mgr));
            std::memset(memory, 0xc5, sizeof(Mgr));
            if (gOurs) cTSAudioMusicManagerAdapters::Construct(memory, nullptr);
            else ctx.Original<void *(__thiscall *)(void *)>(0x214020)(memory);
            auto *const mgr = static_cast<Mgr *>(memory);
            mgr->mSoundSystem.Assign(reinterpret_cast<cIGZSndSys *>(&F(kRenderer)));
            if (customs / 4 % 6) mgr->mPlaylistManager.Assign(reinterpret_cast<cITSAudioCustomPlaylistManager *>(&F(kCustoms)));
            gMgr = mgr;
            gWatch = &WatchManager;
            for (size_t i = 0; i <= ops.size(); ++i) {
                gRng.seed(seed * 1000 + uint32_t(i));
                if (gRng() % 8 == 0) SetWorld(gRng());
                SetOwnWorld(gRng());
                Blob b;
                if (i < ops.size()) {
                    RunOp(ctx, b, mgr, ops[i], seed);
                    Dump(b, mgr);
                } else { // destroyed with all it holds
                    gWatch = nullptr;
                    Slot<void *>(reinterpret_cast<uint8_t *>(mgr) + 0x14, 3, 0u);
                    ::operator delete(memory);
                }
                b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
                svcfx::gEv.clear();
                svcfx::CaptureFakes(b);
                results[side].push_back(std::move(b));
            }
            for (CustomPlaylist *custom : *gCustoms) delete custom;
            delete gCustoms;
            svcfx::gRanges.clear();
        }
        for (size_t i = 0; i < results[0].size(); ++i)
            if (!svcfx::Same(ctx, results[0][i], results[1][i], "AudioMusicWorkers_Run", seed)) {
                ctx.Fail("  at op %u of %u (kind %u)", unsigned(i), unsigned(ops.size()), i < ops.size() ? ops[i].kind : 99u);
                musicfx::gObjectName = nullptr;
                return;
            }
    }
    musicfx::gObjectName = nullptr;
}

// Ours only: the found music stays as it was counted, and an event without a place is at the origin.
DIFF_TEST(AudioMusicWorkers_Wall, 0x215f00)
{
    Scope scope(ctx);
    scope.globals.SetWord(0x10faf6c, 0);
    BuildOwnFakes(1);
    musicfx::BuildPool();
    gOurs = true;
    alignas(8) static uint8_t memory[sizeof(Mgr)];
    Mgr *const mgr = cTSAudioMusicManagerAdapters::Construct(memory, nullptr);
    mgr->mCurrentState.Assign(new State(1));
    const char *const names[] = {"far", "near"};
    for (int i = 0; i < 2; ++i) {
        const State::InstanceRef music(new Instance(uint64_t(i), i + 1));
        music->SetName(cRZString(names[i]));
        music->SetPosition(i ? Instance::Vec3{1.0f, 0.0f, 0.0f} : Instance::Vec3{50.0f, 60.0f, 0.0f});
        mgr->mCurrentState->Add(i + 1, music.Get());
    }
    for (const bool place : {false, true}) {
        ++ctx.cases;
        cITSAudioEvent *const event = new cTSAudioEvent(0x2bc250e7);
        event->AddRef();
        const float at[3] = {49.0f, 60.0f, 0.0f};
        if (place) event->SetVector3(0xabcb73f3, at);
        cRZString type;
        if (!mgr->FindWallSourceType(event, &type) || type.mString != names[place ? 0 : 1]) ctx.Fail("the wrong music (place %d)", place);
        event->Release();
        for (const auto &music : mgr->mCurrentState->mInstances)
            if (music->mRefCount != 1) ctx.Fail("counted %u", music->mRefCount);
    }
    mgr->~Mgr();
}
