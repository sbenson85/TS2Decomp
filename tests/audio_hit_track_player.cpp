// Differential tests for cHitTrackPlayer (lane 261223c, src/gz/cHitTrackPlayer.h): the whole class in the standalone shape,
// its script interpreter 0xb33a1b, its helpers and the service getters it uses.
//
// The original side is a player the original constructor (0xb334ef) built, with the game's eight tables; ours one our
// constructor built, with the compiler's. Both are made in the same buffer, one after the other, so a pointer to the player
// or one of its faces is the same word on both sides. Virtual functions are called through the object's own tables (by the
// interface types), the others at their RVA or through the hook's adapter. Everything else a player reaches is a fake at a
// fixed address: the framework (RZFramework's cell 0x10c9378), the HIT manager, the sound system, the sound manager, an
// environment model, hit lists, a property cache, a control group, a completion function, a data source, and "sounds" (the
// channel and the children: a cIGZSnd, a cIGZSndRegisterSet and a cIHitTrackPlayer face over one reference count, each
// found by the others' QueryInterface). A slot a fake does not define fails the test. The property sets are real ones: a
// player's own is what its side creates (0x1bec.. on the original side), the definitions are ours on both sides.
//
// Compared after every call: the result, the log of every call that changes something outside (with its arguments), the
// reports' texts, every fake's reference count, and the player: every field, the vtable words as pairs (kPairs), the lists
// by their nodes, the property sets by their contents, the name.
//
// Our side's player has the compiler's tables for the even seeds, and for the odd ones the game's with our hooks in them, as an
// object of the derived cHitResource<cHitTrackPlayer> has: those go through the hooks' adapters.
//
// RVAs: slots of cIHitTrackPlayer 0xb2f12b 0xb36c69 0xb35af9 0xb36933 0xb359a2 0xb33932 0xb36857 0xb37232 0xb3649c 0xb368f4
// 0xb3700c 0xb339f8 0xb337c5 0xb35e2a 0xb35aec 0xb36c08 0xb33861 0xb308fb 0xb308e8 0xb30932 0xb35b0f; cIGZSndRegisterSet
// 0xb36ad0 0xb35a81 0xb338b0 0xb36050 0xb3699d 0xb35a2a; cIGZSnd3D 0xb359d1 0xb36947; cIGZSnd 0xb36e75 0xb362d0 0xb3648b
// 0xb3609b 0xb37037 0xb360c8 0xb361d4 0xb37165 0xb2f914 0xb3625e 0xb37182 0xb2f91c 0xb2f458 0xb30958 0xb2f904 0xb2f42f
// 0xb3091f 0xb2f419 0xb368fc 0xb2f424 0xb2f44d 0xb30945 0xb3090e; the others 0xb30991 0xb3096b 0xb33827 0xb36825 0xb3680f
// 0xb375ae 0xb368c9 0xb37148; construction 0xb334ef 0xb33672 0xb2a39e 0xb2d56f; helpers 0xb33a1b 0xb373b0 0xb37237 0xb36ea5
// 0xb35921 0xb3620b 0xb3688d 0xb36867 0xb3388b 0xb334b6 0xb361f4 0xb375b9 0xb2d9a8 0xb35823 0xb358a2; services 0x9c5a31
// 0x9c5b52 0x22b0b2 0x212e8c. (QueryInterface 0xb366e2, AddRef 0xb337e7, Release 0xb367c0: tests/audio_refcount.cpp, and
// every test here.)
//
// Narrowings (each also in the function's status row):
// - Bool results are compared as al (function, then the instruction that leaves its result). These write al only, over
//   whatever the upper bytes were: 0xb35823 (0xb3589d), 0xb358a2 (0xb3591c), 0xb35b0f (0xb35e21), 0xb3609b (0xb360bf,
//   0xb360c3), 0xb3620b (0xb36257), 0xb362d0 (0xb36483), 0xb3649c (0xb366d9), 0xb3699d (0xb36ac7), 0xb36ad0 (0xb36bff),
//   0xb36c69 (0xb36e6d), 0xb36ea5 (0xb37003), 0xb37237 (0xb373a7), 0xb373b0 (0xb375a6), 0xb375b9 (0xb375e0), 0xb33a1b
//   (0xb35697).
// - Bool results compared as al because a callee's whole eax goes on, whose upper bytes differ (the fakes return them
//   dirty): 0xb2d56f (0xb2d58d), 0xb308e8 (0xb308f5), 0xb308fb (0xb30908), 0xb3091f (0xb3092c), 0xb30932 (0xb3093f),
//   0xb30958 (0xb30965), 0xb30991 (0xb30994), 0xb35af9 (0xb35b08), 0xb359a2 (0xb359b0), 0xb361f4 (0xb36205), 0xb3648b
//   (0xb36496), 0xb368fc (0xb36927), 0xb36947 (0xb36995), 0xb3700c (0xb37032).
// - 0xb334ef leaves +0x6c, +0x78 and +0x80 (and the padding) as they were (0xb33606 writes +0x7c, nothing writes those);
//   ours clears them. The constructor test skips those words; the others build both players in a zeroed buffer.
// - 0xb359a2 with neither a current nor a default list calls through null (0xb359bb); not run.
// - 0xb36c69 with more than eight parents writes past the ten property sets (0xb36db8 stores each parent, with no check of
//   the number); chains stop at eight parents (the ninth may be named, but is not found).
// - 0xb36947: coordinates fit an int. The original converts with cvttss2si (0xb36962), and others are undefined in C++.
// - 0xb33a1b, SmartAdd / SmartRemove of register 0: the original passes a stack word as the high word (0xb3517d,
//   0xb351e9); the fake list logs only the low one then. SmartIndex of a negative index stores stack words when the list
//   writes nothing (0xb3538c); the fake always writes.
// - 0xb33a1b, instruction 0x45 with a group track that is no track player calls through null (0xb34f53); not run. So are
//   the instructions that need a hit list, a channel or a non-zero divisor, without one (both sides fault alike).
// - 0xb3620b loads the patch and then uses the channel unchecked (0xb36233): both sides fault when that takes the channel
//   away (a patch that was changed quietly to one that is not found). The registers name the channel's patch in the tests
//   that play a note.
// - 0xb33a1b, instructions 7 and 13 ask for the HIT manager (0xb340d5, 0xb340ba) and drop it; ours does not ask. The fakes
//   don't log service queries, only the references that stay.
// - 0xb35921 also formats a text about a register without a high word (0xb3597d) into a string nobody reads; ours does
//   not.
// - 0xb35e2a: the scripts reach a wait or their end; both sides would go on for ever otherwise (0xb36022).
// - 0xb35e2a: the random scripts' tracks start at an instruction, as the game's do. From the middle of one both sides jump
//   out of the script and run whatever memory is there (0xb35fc8 runs each instruction, with no check of the address).
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "vt_pairs.h"

#include "audio/cTSAudioSoundManager.h"
#include "game/game.h"
#include "gz/HitRegisters.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertySet.h"
#include "gz/cHitTrackPlayer.h"
#include "gz/cHitTrackPlayerAdapters.h"
#include "gz/cHitTrackPlayerServices.h"
#include "hook/hooks.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <list>
#include <map>
#include <new>
#include <random>
#include <string>
#include <vector>

// Our eight tables, by the compiler's names.
extern "C" const uint8_t ts2_hit_player_vt0, ts2_hit_player_vt4, ts2_hit_player_vt8, ts2_hit_player_vtc, ts2_hit_player_vt10,
    ts2_hit_player_vt14, ts2_hit_player_vt18, ts2_hit_player_vt1c;
#pragma comment(linker, "/alternatename:_ts2_hit_player_vt0=??_7cHitTrackPlayer@@6BcIHitTrackPlayer@@@")
#pragma comment(linker, "/alternatename:_ts2_hit_player_vt4=??_7cHitTrackPlayer@@6BcIGZSndRegisterSet@@@")
#pragma comment(linker, "/alternatename:_ts2_hit_player_vt8=??_7cHitTrackPlayer@@6BcIGZSnd3D@gzsnd@@@")
#pragma comment(linker, "/alternatename:_ts2_hit_player_vtc=??_7cHitTrackPlayer@@6BcIGZSnd@@@")
#pragma comment(linker, "/alternatename:_ts2_hit_player_vt10=??_7cHitTrackPlayer@@6BcIGZSndViewUpdateTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_hit_player_vt14=??_7cHitTrackPlayer@@6BcIGZSndUpdateTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_hit_player_vt18=??_7cHitTrackPlayer@@6BcIGZSndMultipleSources@@@")
#pragma comment(linker, "/alternatename:_ts2_hit_player_vt1c=??_7cHitTrackPlayer@@6BcIGZSndCompletionNotification@gzsnd@@@")

namespace {

using Adapters = cHitTrackPlayerAdapters;
using shape::P;

const vtpair::Entry kPairs[] = {
    {"cHitTrackPlayer +0", 0xe82330, [] { return static_cast<const void *>(&ts2_hit_player_vt0); }},
    {"cHitTrackPlayer +4", 0xe823bc, [] { return static_cast<const void *>(&ts2_hit_player_vt4); }},
    {"cHitTrackPlayer +8", 0xe823e4, [] { return static_cast<const void *>(&ts2_hit_player_vt8); }},
    {"cHitTrackPlayer +c", 0xe8242c, [] { return static_cast<const void *>(&ts2_hit_player_vtc); }},
    {"cHitTrackPlayer +10", 0xe824c4, [] { return static_cast<const void *>(&ts2_hit_player_vt10); }},
    {"cHitTrackPlayer +14", 0xe824d8, [] { return static_cast<const void *>(&ts2_hit_player_vt14); }},
    {"cHitTrackPlayer +18", 0xe824ec, [] { return static_cast<const void *>(&ts2_hit_player_vt18); }},
    {"cHitTrackPlayer +1c", 0xe82510, [] { return static_cast<const void *>(&ts2_hit_player_vt1c); }},
};
REGISTER_VT_PAIRS(kPairs);
constexpr unsigned kFaces = 8;
constexpr uint32_t kSize = 0xd8;

using Words = std::vector<uint32_t>;
Words gLog;
void Log(std::initializer_list<uint32_t> words) { gLog.insert(gLog.end(), words); }
uint32_t Hash(const char *text)
{
    uint32_t h = 0x811c9dc5;
    for (; *text; ++text) h = (h ^ uint8_t(*text)) * 0x01000193;
    return h;
}
constexpr uint32_t kDirty = 0x5a5a00; // the upper bytes of the fakes' bool results
uint32_t Bool(bool value) { return kDirty | uint32_t(value); }
template <class T> T *Ptr(uint32_t word) { return reinterpret_cast<T *>(uintptr_t(word)); }

// ---- fakes: objects with hand-built tables (the interfaces' slot orders are part of what is tested) ----

constexpr unsigned kMaxSlots = 48;
struct Face {
    void **vtable;
    struct Fake *owner;
};
struct Fake {
    int refs;
    bool query[4]; // which of its faces QueryInterface answers (see SoundQuery)
};
int gUndefined; // calls of a slot no fake defines

uint32_t __fastcall Undefined(Face *, void *)
{
    ++gUndefined;
    std::fprintf(stderr, "audio_hit_track_player: a fake's undefined slot was called\n");
    std::abort(); // the slot's arguments are unknown: going on would lose the stack
}
uint32_t __fastcall FakeAddRef(Face *face, void *) { return ++face->owner->refs; }
uint32_t __fastcall FakeRelease(Face *face, void *) { return --face->owner->refs; }
uint32_t __fastcall NoInterface(Face *, void *, uint32_t, void **) { return Bool(false); }

struct Table {
    void *slot[kMaxSlots];
    Table(std::initializer_list<std::pair<unsigned, void *>> defined)
    {
        for (void *&s : slot) s = reinterpret_cast<void *>(&Undefined);
        slot[0] = reinterpret_cast<void *>(&NoInterface);
        slot[1] = reinterpret_cast<void *>(&FakeAddRef);
        slot[2] = reinterpret_cast<void *>(&FakeRelease);
        for (const auto &d : defined) slot[d.first] = d.second;
    }
};
template <class F> std::pair<unsigned, void *> S(unsigned slot, F function) { return {slot, reinterpret_cast<void *>(function)}; }

// ---- the sounds: 0 the channel, 1.. the children ----

constexpr unsigned kSounds = 6;
struct Sound : Fake {
    Face snd, registers, player, holder, resource;
    uint32_t id, resourceId, volume, basePitch;
    bool playing, paused, loaded, stopResult, setResult;
    std::map<uint32_t, uint32_t> values;
    cGZPropertySetUint32 *definition; // null: the player has none
};
Sound gSounds[kSounds];
Sound &SoundOf(Face *face) { return *static_cast<Sound *>(face->owner); }
uint32_t IndexOf(const Sound &sound) { return uint32_t(&sound - gSounds); }

struct Object : Fake {
    Face face;
};
Object gFramework, gHitMan, gSoundSystem, gSoundManager, gCompletion, gCache, gGroup, gSource, gModels[2], gLists[3], gBlock;
gzsnd::SndDataFormat gFormat;
uint8_t gScript[0x400];
uint8_t *gPlayer; // the player under test

// What the services answer.
struct Answers {
    uint32_t sampleCount;
    bool hasSource, hasFormat;
    int32_t listCount;
    bool cacheAnswers, cacheStores;
    uint32_t sequenceTrack; // 0 none, 1 the player itself, 2.. a sound
    bool sequenceFound;
    unsigned parents; // how many parents a definition has
    unsigned reports; // "infinite loop" reports so far
    bool throwInCallback;
};
Answers gAnswers;
bool gLogHighWord = true;

uint32_t __fastcall SoundQuery(Face *face, void *, uint32_t iid, void **out)
{
    Sound &sound = SoundOf(face);
    Face *found = nullptr;
    if (iid == 0x206077d2) found = &sound.snd;
    else if (iid == 0xfd584467 && sound.query[0]) found = &sound.registers;
    else if (iid == 0xbb1be367 && sound.query[1]) found = &sound.player;
    else if (iid == 0x09d002d2 && sound.query[2]) found = &sound.holder;
    else if (iid == 0xebb10cdd && sound.query[3]) found = &sound.registers; // what a player asks a target for
    if (!found) return Bool(false);
    ++sound.refs;
    *out = found;
    return Bool(true);
}
template <uint32_t Code> uint32_t __fastcall SoundEvent(Face *face, void *)
{
    Log({Code, IndexOf(SoundOf(face))});
    return Bool(true);
}
uint32_t __fastcall SoundPlayArguments(Face *face, void *, uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    Log({0x5d05, IndexOf(SoundOf(face)), a, b, c, d});
    return Bool(SoundOf(face).stopResult);
}
uint32_t __fastcall SoundPlay(Face *face, void *, uint32_t a, uint32_t b, uint32_t c)
{
    Log({0x5d06, IndexOf(SoundOf(face)), a, b, c});
    return Bool(SoundOf(face).stopResult);
}
uint32_t __fastcall SoundIsPlaying(Face *face, void *) { return Bool(SoundOf(face).playing); }
uint32_t __fastcall SoundStop(Face *face, void *)
{
    Log({0x5d08, IndexOf(SoundOf(face))});
    return Bool(SoundOf(face).stopResult);
}
uint32_t __fastcall SoundFinish(Face *face, void *)
{
    SoundOf(face).playing = false;
    Log({0x5d09, IndexOf(SoundOf(face))});
    return Bool(true);
}
uint32_t __fastcall SoundGetId(Face *face, void *) { return SoundOf(face).id; }
uint32_t __fastcall SoundIsLoaded(Face *face, void *) { return Bool(SoundOf(face).loaded); }
uint32_t __fastcall SoundPause(Face *face, void *, uint32_t a)
{
    Log({0x5d17, IndexOf(SoundOf(face)), a});
    return Bool(true);
}
uint32_t __fastcall SoundIsPaused(Face *face, void *) { return Bool(SoundOf(face).paused); }
uint32_t __fastcall SoundGetVolume(Face *face, void *) { return SoundOf(face).volume; }
uint32_t __fastcall SoundBasePitch(Face *face, void *) { return SoundOf(face).basePitch; }

uint32_t __fastcall RegistersSet(Face *face, void *, uint32_t id, uint32_t value, uint32_t quiet)
{
    Log({0x5e03, IndexOf(SoundOf(face)), id, value, quiet & 0xff});
    SoundOf(face).values[id] = value;
    return Bool(SoundOf(face).setResult);
}
uint32_t __fastcall RegistersGet(Face *face, void *, uint32_t id)
{
    const auto it = SoundOf(face).values.find(id);
    return it == SoundOf(face).values.end() ? 0 : it->second;
}
uint32_t __fastcall RegistersNotify(Face *face, void *, uint32_t id, uint32_t quiet)
{
    Log({0x5e05, IndexOf(SoundOf(face)), id, quiet & 0xff});
    return kDirty;
}
uint32_t __fastcall RegistersHas(Face *face, void *, uint32_t id) { return Bool(SoundOf(face).values.count(id) != 0); }
uint32_t __fastcall RegistersSetFloat(Face *face, void *, uint32_t id, uint32_t value, uint32_t quiet)
{
    Log({0x5e07, IndexOf(SoundOf(face)), id, value, quiet & 0xff});
    return Bool(SoundOf(face).setResult);
}

Face *__fastcall PlayerAsSnd(Face *face, void *) { return &SoundOf(face).snd; }
Face *__fastcall PlayerGetRegisterSet(Face *face, void *) { return &SoundOf(face).registers; }
uint32_t __fastcall PlayerQueryPropertySet(Face *face, void *, uint32_t iid, void **out)
{
    Sound &sound = SoundOf(face);
    if (iid == 0x456b8f1d && sound.resourceId) {
        ++sound.refs;
        *out = &sound.resource;
        return Bool(true);
    }
    if (iid != 0xebb10cdd || !sound.definition) return Bool(false);
    sound.definition->AddRef();
    *out = static_cast<cIGZPropertySetUint32 *>(sound.definition);
    return Bool(true);
}
uint32_t __fastcall ResourceGetInstance(Face *face, void *) { return SoundOf(face).resourceId; }
Face *__fastcall HolderGetSource(Face *, void *) { return gAnswers.hasSource ? &gSource.face : nullptr; }
uint32_t __fastcall SourceGetCount(Face *, void *) { return gAnswers.sampleCount; }
const void *__fastcall SourceGetFormat(Face *, void *) { return gAnswers.hasFormat ? &gFormat : nullptr; }

Table gSndTable{S(0, &SoundQuery), S(4, &SoundEvent<0x5d04>), S(5, &SoundPlayArguments), S(6, &SoundPlay), S(7, &SoundIsPlaying),
                S(8, &SoundStop), S(9, &SoundFinish), S(12, &SoundGetId), S(14, &SoundEvent<0x5d14>),
                S(15, &SoundEvent<0x5d15>), S(16, &SoundIsLoaded), S(17, &SoundPause), S(18, &SoundEvent<0x5d18>),
                S(19, &SoundIsPaused), S(20, &SoundGetVolume), S(28, &SoundBasePitch)};
Table gRegistersTable{S(0, &SoundQuery), S(3, &RegistersSet), S(4, &RegistersGet), S(5, &RegistersNotify), S(6, &RegistersHas),
                      S(7, &RegistersSetFloat)};
Table gPlayerTable{S(0, &SoundQuery), S(3, &PlayerAsSnd), S(6, &PlayerGetRegisterSet), S(8, &PlayerQueryPropertySet)};
Table gHolderTable{S(4, &HolderGetSource)};
Table gResourceTable{S(7, &ResourceGetInstance)};
Table gSourceTable{S(9, &SourceGetCount), S(12, &SourceGetFormat)};

// ---- the services ----

uint32_t __fastcall GetSystemService(Face *, void *, uint32_t id, uint32_t iid, void **out)
{
    Object *service = nullptr;
    if (id == 0x1b2ce671 && iid == 0xbb1bd9a8) service = &gHitMan;
    else if (id == 0x1af85bfb && iid == 0x3af85bb7) service = &gSoundManager;
    else if (id == 0x23cecba0) service = &gSoundSystem;
    if (!service) {
        Log({0xbad5e41c, id, iid});
        return Bool(false);
    }
    ++service->refs;
    *out = &service->face;
    return Bool(true);
}

std::vector<int32_t> gTrackStarts; // where the tracks start in the script; empty: anywhere in its first 64 bytes
uint32_t __fastcall FindTrack(Face *, void *, uint32_t id, Face **block, int32_t *offset)
{
    Log({0x414, id});
    if (id % 5 == 0) return Bool(false);
    *block = &gBlock.face;
    *offset = gTrackStarts.empty() ? int32_t(id % 64) : gTrackStarts[id % gTrackStarts.size()];
    return Bool(true);
}
const uint8_t *__fastcall BlockGetBase(Face *, void *) { return gScript + 0x100; }
const uint8_t *__fastcall GetTrackAddress(Face *, void *, uint32_t id)
{
    Log({0x415, id});
    return gScript + 0x180 + id % 64;
}
uint32_t __fastcall GetHitList(Face *, void *, uint32_t low, uint32_t high, uint32_t iid, void **out)
{
    Log({0x417, low, high, iid});
    if (low % 4 == 0) return Bool(false);
    Object &list = gLists[1 + low % 2];
    ++list.refs;
    *out = &list.face;
    return Bool(true);
}
Face *__fastcall GetEnvironmentModel(Face *, void *, uint32_t id)
{
    Log({0x423, id});
    return id % 3 == 0 ? nullptr : &gModels[id % 2].face;
}
uint32_t __fastcall Random(Face *, void *, int32_t high, int32_t low)
{
    Log({0x427, uint32_t(high), uint32_t(low)});
    return uint32_t(high) * 3 + uint32_t(low);
}
uint32_t __fastcall Callback(Face *, void *, uint32_t a, uint32_t b)
{
    Log({0x428, a, b});
    if (gAnswers.throwInCallback) throw int(a);
    return kDirty;
}
uint32_t __fastcall ReportError(Face *, void *, uint8_t *player, const char *text)
{
    Log({0x430, uint32_t(player - gPlayer), Hash(text)});
    // Lets a player out of the loop its original does not leave (0xb36010): paused after a few of these.
    if (std::strstr(text, "infinite loop") && ++gAnswers.reports == 3) player[0x68] = 1;
    return kDirty;
}
uint32_t __fastcall GetSourceParameter(Face *, void *, uint32_t object, uint32_t parameter, uint32_t *out)
{
    Log({0x433, object, parameter});
    if (parameter % 3 == 0) return Bool(false);
    *out = object ^ parameter;
    return Bool(true);
}
Face *__fastcall GetControlGroup(Face *, void *, uint32_t id)
{
    Log({0x436, id});
    return id % 3 == 0 ? nullptr : &gGroup.face;
}
Face *__fastcall GroupAsSnd(Face *, void *) { return &gSounds[5].snd; }
void *SequenceTrack()
{
    if (gAnswers.sequenceTrack == 0) return nullptr;
    if (gAnswers.sequenceTrack == 1) return gPlayer + 0xc;
    return &gSounds[gAnswers.sequenceTrack - 1].snd;
}
uint32_t __fastcall SetSequenceGroupTrack(Face *, void *, uint32_t group, uint8_t *track)
{
    Log({0x438, group, uint32_t(track - gPlayer)});
    return kDirty;
}
uint32_t __fastcall GetSequenceGroupTrack(Face *, void *, uint32_t group, void **track)
{
    Log({0x439, group});
    *track = SequenceTrack();
    return Bool(gAnswers.sequenceFound);
}
uint32_t __fastcall Duck(Face *, void *, uint8_t *track, uint32_t priority)
{
    Log({0x440, uint32_t(track - gPlayer), priority});
    return kDirty;
}

uint32_t __fastcall AddUpdateTarget(Face *, void *, uint8_t *target, uint32_t period)
{
    Log({0x530, uint32_t(target - gPlayer), period});
    return Bool(true);
}
uint32_t __fastcall RemoveUpdateTarget(Face *, void *, uint8_t *target)
{
    Log({0x531, uint32_t(target - gPlayer)});
    return Bool(true);
}
// Runs the callback on the children, as the sound system does on its targets: until it answers false.
uint32_t __fastcall ForEachUpdateTarget(Face *, void *, bool(__cdecl *fn)(Face *, uint32_t, void *), uint32_t value, void *context)
{
    Log({0x532, value, P(context)});
    for (unsigned i = 1; i < 5; ++i) {
        const bool goOn = fn(&gSounds[i].snd, value, context);
        Log({0x533, i, goOn});
        if (!goOn) return Bool(false);
    }
    return Bool(true);
}
uint32_t __fastcall GetPropertyCacheRef(Face *, void *, void **out)
{
    if (!gAnswers.cacheAnswers) return Bool(false);
    ++gCache.refs;
    *out = &gCache.face;
    return Bool(true);
}
uint32_t __fastcall SetObjectValue(Face *, void *, uint32_t object, uint32_t key, uint32_t value)
{
    Log({0x606, object, key, value});
    return Bool(gAnswers.cacheStores);
}
uint32_t __fastcall SetGlobalValue(Face *, void *, uint32_t key, uint32_t value)
{
    Log({0x611, key, value});
    return Bool(gAnswers.cacheStores);
}
uint32_t __fastcall GetGlobalValue(Face *, void *, uint32_t key, uint32_t *any)
{
    Log({0x613, key, any[1]});
    if (!gAnswers.cacheStores) return Bool(false);
    any[1] = key * 7 + 1;
    return Bool(true);
}

constexpr unsigned kDefinitions = 10;
cGZPropertySetUint32 *gDefinitions[kDefinitions]; // a definition, then its parents

uint32_t __fastcall OpenThroughResources(Face *, void *, const uint32_t *key, uint32_t iid, void **out)
{
    Log({0x703, key[0], key[1], key[2], key[3], iid});
    const uint32_t parent = key[2] & 0xff;
    if (parent == 0 || parent > gAnswers.parents) return Bool(false);
    gDefinitions[parent]->AddRef();
    *out = static_cast<cIGZPropertySetUint32 *>(gDefinitions[parent]);
    return Bool(true);
}
uint32_t __fastcall CreateObject(Face *, void *, uint32_t low, uint32_t high, uint32_t a, uint32_t b, uint32_t iid, void **out)
{
    Log({0x718, low, high, a, b, iid});
    if (low % 4 == 0) return Bool(false);
    Sound &made = iid == 0xfd584467 ? gSounds[0] : gSounds[1 + low % 4];
    ++made.refs;
    *out = iid == 0xfd584467 ? &made.registers : &made.snd;
    return Bool(true);
}

template <uint32_t Code> uint32_t __fastcall ModelRun(Face *face, void *, uint8_t *track, Face *channel)
{
    Log({Code, uint32_t(face == &gModels[1].face), uint32_t(track - gPlayer), uint32_t(channel == &gSounds[0].registers)});
    return kDirty;
}

uint32_t ListIndex(Face *face) { return uint32_t(static_cast<Object *>(face->owner) - gLists); }
template <uint32_t Code> uint32_t __fastcall ListEdit(Face *face, void *, uint32_t low, uint32_t high)
{
    Log({Code, ListIndex(face), low, gLogHighWord ? high : 0});
    return kDirty;
}
uint32_t __fastcall ListClear(Face *face, void *)
{
    Log({0x806, ListIndex(face)});
    return kDirty;
}
uint32_t __fastcall ListSetCriterion(Face *face, void *, uint32_t criterion)
{
    Log({0x807, ListIndex(face), criterion});
    return kDirty;
}
uint64_t __fastcall ListChoose(Face *face, void *) { return 0x1234567800000011ull + ListIndex(face); }
int32_t __fastcall ListGetCount(Face *, void *) { return gAnswers.listCount; }
uint32_t __fastcall ListGetAt(Face *face, void *, int32_t index, uint32_t *low, uint32_t *high)
{
    Log({0x811, ListIndex(face), uint32_t(index)});
    *low = uint32_t(index) * 5 + 2;
    *high = uint32_t(index) + 0x9000;
    return Bool(true);
}
uint32_t __fastcall SoundComplete(Face *, void *, uint8_t *sound)
{
    Log({0x903, uint32_t(sound - gPlayer), *reinterpret_cast<uint32_t *>(gPlayer + 0x5c)});
    return kDirty;
}

Table gFrameworkTable{S(5, &GetSystemService)};
Table gHitManTable{S(14, &FindTrack), S(15, &GetTrackAddress), S(17, &GetHitList), S(23, &GetEnvironmentModel), S(27, &Random),
                   S(28, &Callback), S(30, &ReportError), S(33, &GetSourceParameter), S(36, &GetControlGroup),
                   S(38, &SetSequenceGroupTrack), S(39, &GetSequenceGroupTrack), S(40, &Duck)};
Table gSoundSystemTable{S(30, &AddUpdateTarget), S(31, &RemoveUpdateTarget), S(32, &ForEachUpdateTarget), S(44, &GetPropertyCacheRef)};
Table gSoundManagerTable{S(3, &OpenThroughResources), S(18, &CreateObject)};
Table gModelTable{S(5, &ModelRun<0xa05>), S(6, &ModelRun<0xa06>)};
uint32_t __fastcall ListQuery(Face *face, void *, uint32_t iid, void **out)
{
    if (iid != 0xdb1acfb2) return Bool(false);
    *out = face;
    ++face->owner->refs;
    return Bool(true);
}
Table gListTable{S(0, &ListQuery), S(4, &ListEdit<0x804>), S(5, &ListEdit<0x805>), S(6, &ListClear), S(7, &ListSetCriterion), S(8, &ListChoose),
                 S(9, &ListGetCount), S(11, &ListGetAt)};
Table gCompletionTable{S(3, &SoundComplete)};
Table gCacheTable{S(6, &SetObjectValue), S(11, &SetGlobalValue), S(13, &GetGlobalValue)};
Table gGroupTable{S(4, &GroupAsSnd)};
Table gBlockTable{S(3, &BlockGetBase)};

const std::pair<Object *, Table *> kObjects[] = {
    {&gFramework, &gFrameworkTable}, {&gHitMan, &gHitManTable}, {&gSoundSystem, &gSoundSystemTable},
    {&gSoundManager, &gSoundManagerTable}, {&gCompletion, &gCompletionTable}, {&gCache, &gCacheTable},
    {&gGroup, &gGroupTable}, {&gSource, &gSourceTable}, {&gModels[0], &gModelTable}, {&gModels[1], &gModelTable},
    {&gLists[0], &gListTable}, {&gLists[1], &gListTable}, {&gLists[2], &gListTable}, {&gBlock, &gBlockTable}};

// ---- memory ----

void *__cdecl GameNew(size_t size)
{
    void *block = ::operator new(size);
    std::memset(block, 0, size);
    return block;
}
void __cdecl GameDelete(void *block, size_t) { ::operator delete(block); }

// Stands for the allocator service: its blocks, counted, so a container that asked operator new instead shows.
int gServiceBlocks;
uint32_t __fastcall ServiceAllocate(Face *, void *, uint32_t size)
{
    ++gServiceBlocks;
    return P(::operator new(size));
}
uint32_t __fastcall ServiceFree(Face *, void *, void *block)
{
    if (block) --gServiceBlocks;
    ::operator delete(block);
    return 0;
}
Table gServiceTable{S(3, &ServiceAllocate), S(4, &ServiceFree)};

template <class T> struct Cell {
    T *at;
    T saved;
    explicit Cell(uint32_t rva) : at(GameAddress<T>(rva)), saved(*at) {}
    ~Cell() { *at = saved; }
    Cell(const Cell &) = delete;
    Cell &operator=(const Cell &) = delete;
};

// Everything a test needs around both sides.
struct Environment {
    Cell<void *> framework{0x10c9378}, hitMan{0x10f51bc}, soundManager{0x10f51b8}, soundSystem{0x10f51b4}, service{0x10c95d4};
    Cell<int> guard{0x10c95d8}, players{0x10faec4};
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&GameNew)}, gameDelete{0x824624, shape::CodeOf(&GameDelete)};
    Object allocator{};
    Environment()
    {
        allocator.face = {gServiceTable.slot, &allocator};
        *service.at = &allocator.face;
        *guard.at = INT32_MIN;
        gServiceBlocks = 0;
        for (auto &definition : gDefinitions) {
            definition = new cGZPropertySetUint32;
            definition->AddRef();
        }
    }
    ~Environment()
    {
        for (auto &definition : gDefinitions) definition->Release();
        for (Sound &sound : gSounds) sound.values.clear();
    }
};

// ---- a side's player ----

alignas(8) uint8_t gBuffer[kSize + 16];
uint32_t &W(uint32_t offset) { return *reinterpret_cast<uint32_t *>(gPlayer + offset); }
cIHitTrackPlayer *Player() { return reinterpret_cast<cIHitTrackPlayer *>(gPlayer); }
cIGZSndRegisterSet *Registers() { return reinterpret_cast<cIGZSndRegisterSet *>(gPlayer + 4); }
gzsnd::cIGZSnd3D *Snd3D() { return reinterpret_cast<gzsnd::cIGZSnd3D *>(gPlayer + 8); }
cIGZSnd *Snd() { return reinterpret_cast<cIGZSnd *>(gPlayer + 0xc); }
cIGZSndMultipleSources *Sources() { return reinterpret_cast<cIGZSndMultipleSources *>(gPlayer + 0x18); }
cHitTrackPlayer *Whole() { return reinterpret_cast<cHitTrackPlayer *>(gPlayer); }
// The containers, by their layout (the same library's on both sides).
std::list<cRZAutoRefCount<cIGZSnd>> &Children() { return *reinterpret_cast<std::list<cRZAutoRefCount<cIGZSnd>> *>(gPlayer + 0xa8); }
std::list<const uint8_t *> &ReturnStack() { return *reinterpret_cast<std::list<const uint8_t *> *>(gPlayer + 0x84); }
std::vector<cRZAutoRefCount<cIGZPropertySetUint32>> &Sets()
{
    return *reinterpret_cast<std::vector<cRZAutoRefCount<cIGZPropertySetUint32>> *>(gPlayer + 0xb4);
}
cIGZSndMultipleSources::SourceIdSet &SourceIds() { return *reinterpret_cast<cIGZSndMultipleSources::SourceIdSet *>(gPlayer + 0xc8); }

bool gOurs;
difftest::Context *gContext;
// A function that isn't virtual: the image's at `rva`, or the hook's adapter.
template <class F> F Pick(uint32_t rva, F ours) { return gOurs ? ours : gContext->Original<F>(rva); }

void ResetFakes(std::mt19937 &rng)
{
    gLog.clear();
    gTrackStarts.clear();
    gLogHighWord = true;
    for (const auto &[object, table] : kObjects) {
        object->refs = 100;
        object->face = {table->slot, object};
    }
    for (Sound &sound : gSounds) {
        const unsigned index = IndexOf(sound);
        sound.refs = 100;
        sound.snd = {gSndTable.slot, &sound};
        sound.registers = {gRegistersTable.slot, &sound};
        sound.player = {gPlayerTable.slot, &sound};
        sound.holder = {gHolderTable.slot, &sound};
        sound.resource = {gResourceTable.slot, &sound};
        sound.query[0] = index == 0 || rng() % 4 != 0;
        sound.query[1] = rng() % 3 != 0;
        sound.query[2] = rng() % 4 != 0;
        sound.query[3] = rng() % 2 != 0;
        sound.id = 0x100 + rng() % 4;
        sound.resourceId = rng() % 4;
        sound.volume = rng() % 3 * 0x80;
        sound.basePitch = 0x300 + rng() % 5;
        sound.playing = rng() % 3 != 0;
        sound.paused = rng() % 3 == 0;
        sound.loaded = rng() % 5 != 0;
        sound.stopResult = rng() % 2 != 0;
        sound.setResult = rng() % 4 != 0;
        sound.values.clear();
        if (rng() % 2) sound.values[hit::kVolume] = rng() % 3 * 100;
        if (rng() % 2) sound.values[hit::kFadeOn] = rng() % 2;
        if (rng() % 2) sound.values[hit::kFadeRegister] = rng() % 2 ? hit::kVolume : hit::kExternalPan;
        sound.definition = rng() % 3 ? gDefinitions[9] : nullptr;
    }
    gFormat = {1, 2, 22050, rng() % 5 ? 88200u + rng() % 3 : 0u};
    gAnswers = {};
    gAnswers.sampleCount = rng() % 2 ? rng() : rng() % 100000;
    gAnswers.hasSource = rng() % 5 != 0;
    gAnswers.hasFormat = rng() % 5 != 0;
    gAnswers.listCount = int32_t(rng() % 5);
    gAnswers.cacheAnswers = rng() % 4 != 0;
    gAnswers.cacheStores = rng() % 4 != 0;
    gAnswers.sequenceTrack = rng() % 6;
    gAnswers.sequenceFound = rng() % 4 != 0;
    gAnswers.parents = rng() % 9;
}

// A register's likely values: small ones, ids the fakes know, extremes.
uint32_t RandomValue(std::mt19937 &rng)
{
    switch (rng() % 10) {
    case 0: return 0;
    case 1: return 1;
    case 2: return 0u - rng() % 5;
    case 3: return 0x100 + rng() % 4; // a sound's id
    case 4: return rng();
    case 5: return hit::kVariable1 + 0; // a property id
    default: return rng() % 2000;
    }
}
constexpr uint32_t kProperties[] = {
    hit::kArgument0, hit::kArgument1, hit::kArgument2, hit::kArgument3, hit::kArgument4, hit::kVariable1, hit::kVariable2,
    hit::kArgumentsType, hit::kTrackDataSource, hit::kPatch, hit::kPriority, hit::kVolume, hit::kExternalVolume,
    hit::kExternalPan, hit::kPitch, hit::kPaused, hit::kFxType, hit::kFxLevel, hit::kDuckPriority, hit::kPlayIn3D,
    hit::kMinDistance, hit::kMaxDistance, hit::kPositionX, hit::kPositionY, hit::kPositionZ, hit::kUnidentified26,
    hit::kFadeDestination, hit::kFadeSpeed, hit::kFadeOn, hit::kIsPlaying, hit::kTarget, hit::kControlGroup,
    hit::kInterruptible, hit::kLooped, hit::kSourceObject, hit::kSemitonesDown, hit::kSemitonesUp, hit::kReferenceDistance,
    hit::kEnvironmentModel, hit::kSubtrack, hit::kStartDelay, hit::kFadeInTime, hit::kFadeOutTime, hit::kHitList,
    hit::kVelocityX, hit::kVelocityY, hit::kVelocityZ, hit::kUnidentified43, hit::kUnidentified44,
    hit::kUnidentified45, hit::kDryLevel, hit::kWetLevel, hit::kLowPass, hit::kHighPass,
    hit::kPlaybackRate, hit::kExtent, hit::kPatchHigh, hit::kHitListHigh, hit::kVariable1High, hit::kVariable2High,
    hit::kOwnSound, hit::kOwnSoundHigh, hit::kExtentWidth, hit::kExtentHeight, hit::kExtentScaled,
    hit::kPitchScale, 0x12345678};

uint32_t RandomProperty(std::mt19937 &rng) { return kProperties[rng() % std::size(kProperties)]; }
uint32_t PropertyValue(uint32_t property, std::mt19937 &rng)
{
    switch (property) {
    case hit::kArgumentsType: return rng() % 7;
    case hit::kSemitonesDown: return 0u - rng() % 13; // the pitch stays an int's
    case hit::kSemitonesUp: return rng() % 13;
    case hit::kPitch: return 0x100 + rng() % 0x400;
    case hit::kFadeInTime:
    case hit::kFadeOutTime: return rng() % 3 * (1 + rng() % 700);
    case hit::kFadeOn:
    case hit::kInterruptible:
    case hit::kPaused: return rng() % 2;
    case hit::kTarget: return rng() % 8 ? 0x100 + rng() % 4 : RandomValue(rng); // mostly a child's id
    case hit::kStartDelay: return rng() % 3 * 10;
    case hit::kFadeSpeed: return uint32_t(int32_t(rng() % 4001) - 2000);
    default: return RandomValue(rng);
    }
}

// The game's own tables with our hooks in them, as an object of the derived cHitResource<cHitTrackPlayer> has them: every
// hooked slot goes through its adapter. The folded bodies are the image's.
using HookedTable = std::array<uint32_t, 40>;
bool gHooked; // our side's player has these tables instead of the compiler's
constexpr unsigned kSlots[kFaces] = {34, 9, 17, 37, 4, 4, 8, 6};
const std::array<HookedTable, kFaces> &HookedTables()
{
    static const std::array<HookedTable, kFaces> tables = [] {
        std::map<uint32_t, uint32_t> replacements;
        for (const HookSpec *hook : RegisteredHooks()) replacements[P(GameAddress<void>(hook->rva))] = P(hook->replacement);
        std::array<HookedTable, kFaces> made{};
        for (unsigned face = 0; face < kFaces; ++face) {
            const uint32_t *const game = GameAddress<uint32_t>(kPairs[face].gameRva);
            for (unsigned slot = 0; slot < kSlots[face]; ++slot) {
                const auto hooked = replacements.find(game[slot]);
                made[face][slot] = hooked == replacements.end() ? game[slot] : hooked->second;
            }
        }
        return made;
    }();
    return tables;
}
void UseHookedTables()
{
    for (unsigned face = 0; face < kFaces; ++face) W(face * 4) = P(HookedTables()[face].data());
}

// The original's constructor on one side, ours on the other, and the owner's reference; then a definition with parents, some
// registers and children: the same random ones on both sides.
void BuildPlayer(std::mt19937 &rng)
{
    gPlayer = gBuffer;
    std::memset(gBuffer, 0, sizeof(gBuffer));
    Pick(0xb334ef, &Adapters::Construct)(gPlayer, nullptr);
    if (gOurs && gHooked) UseHookedTables();
    Player()->AddRef();
}
void SetValue(cIGZPropertySetUint32 *set, uint32_t property, uint32_t value)
{
    gz::AnyUint32 any(value);
    set->SetProperty(&property, &any);
}
void FillDefinitions(std::mt19937 &rng)
{
    for (unsigned i = 0; i < kDefinitions; ++i) {
        gDefinitions[i]->Clear();
        for (unsigned n = rng() % 12; n; --n) {
            const uint32_t property = RandomProperty(rng);
            SetValue(gDefinitions[i], property, PropertyValue(property, rng));
        }
        if (i < gAnswers.parents) {
            SetValue(gDefinitions[i], 0xff4c97be, i + 1);
            if (rng() % 2) SetValue(gDefinitions[i], 0xffff3067, rng());
        } else if (i == gAnswers.parents && rng() % 2) {
            SetValue(gDefinitions[i], 0xff4c97be, rng() % 2 ? 0 : 0xee); // none, or one that is not found
        }
    }
}
// Random values in the player's own set, without the reactions to a change.
void FillRegisters(std::mt19937 &rng, unsigned count)
{
    for (; count; --count) {
        const uint32_t property = RandomProperty(rng);
        Registers()->SetRegister(property, PropertyValue(property, rng), true);
    }
    Registers()->SetRegister(hit::kFadeRegister, rng() % 2 ? hit::kVolume : hit::kExternalPan, true);
}
void AddChildren(std::mt19937 &rng)
{
    for (unsigned i = 1; i < 5; ++i)
        if (rng() % 3 == 0) {
            ++gSounds[i].refs;
            *Children().emplace_back().AsPPVoid() = &gSounds[i].snd;
        }
}
void AddChannel(std::mt19937 &rng)
{
    gSounds[0].refs += 2;
    W(0x8c) = P(&gSounds[0].registers);
    W(0x90) = P(&gSounds[0].snd);
    W(0x70) = rng() % 4;
    if (rng() % 4) {
        ++gModels[0].refs;
        W(0x98) = P(&gModels[0].face);
    }
}
void AddList(uint32_t offset, unsigned index)
{
    ++gLists[index].refs;
    W(offset) = P(&gLists[index].face);
}
void AddState(std::mt19937 &rng)
{
    W(0x54) = rng() % 3;
    W(0x4c) = rng() % 3;
    W(0x50) = rng() % 3 * 15;
    gPlayer[0x64] = rng() % 3 != 0;
    if (gPlayer[0x64]) Player()->AddRef(); // a running script's
    W(0x68) = rng() % 4 == 0;
    W(0x74) = P(gScript + 0x100);
    W(0x78) = P(gScript + 0x110);
    W(0x7c) = P(gScript + 0x120);
    W(0x80) = P(gScript + 0x130);
    gPlayer[0xd5] = rng() % 4 == 0;
    for (uint32_t flag : {0xb0, 0xb1, 0xb2}) gPlayer[flag] = rng() % 2; // test-range leaves any of them together
    for (unsigned n = rng() % 3; n; --n) ReturnStack().push_back(gScript + rng() % 64);
    if (rng() % 2) {
        ++gCompletion.refs;
        W(0xd0) = P(&gCompletion.face);
    }
    if (rng() % 2) {
        ++gSounds[4].refs;
        W(0x94) = P(&gSounds[4].registers);
    }
    if (rng() % 2) AddList(0xc0, 0);
    if (rng() % 2) AddList(0xc4, 1);
}
void BuildFull(std::mt19937 &rng)
{
    FillDefinitions(rng);
    BuildPlayer(rng);
    Player()->SetPropertySet(static_cast<cIGZPropertySetUint32 *>(gDefinitions[0]));
    FillRegisters(rng, rng() % 40);
    if (rng() % 4) AddChildren(rng);
    if (rng() % 4) AddChannel(rng);
    AddState(rng);
}

void DumpSet(Words &out, cIGZPropertySetUint32 *set)
{
    std::map<uint32_t, std::pair<uint32_t, uint32_t>> values;
    uint32_t key;
    void *value;
    for (bool more = set->GetFirst(&key, &value); more; more = set->GetNext(&key, &value))
        values[key] = {static_cast<cIGZAny *>(value)->GetType(), static_cast<uint32_t *>(value)[1]};
    out.push_back(uint32_t(values.size()));
    for (const auto &[k, v] : values) out.insert(out.end(), {k, v.first, v.second});
}

// The player and the fakes around it.
Words Dump()
{
    Words out;
    for (unsigned f = 0; f < kFaces; ++f)
        out.push_back((gOurs && gHooked && W(f * 4) == P(HookedTables()[f].data())) ||
                      vtpair::IsTableOf(W(f * 4), gOurs ? vtpair::Side::Ours : vtpair::Side::Original, kPairs[f].gameRva));
    const char *const name = reinterpret_cast<cIGZString *>(gPlayer + 0x20)->ToChar();
    out.push_back(Hash(name));
    for (uint32_t at = 0x40; at < 0x84; at += 4) out.push_back(at == 0x64 ? gPlayer[at] : W(at));
    out.push_back(uint32_t(ReturnStack().size()));
    for (const uint8_t *address : ReturnStack()) out.push_back(P(address));
    for (uint32_t at = 0x8c; at < 0xa8; at += 4) out.push_back(W(at));
    out.push_back(uint32_t(Children().size()));
    for (const auto &child : Children()) out.push_back(P(child.Get()));
    for (uint32_t at = 0xb0; at < 0xb3; ++at) out.push_back(gPlayer[at]);
    out.push_back(uint32_t(Sets().size()));
    for (size_t i = 0; i < Sets().size(); ++i) {
        out.push_back(i == 0 ? Sets()[i].Get() != nullptr : P(Sets()[i].Get()));
        if (i == 0 && Sets()[i]) DumpSet(out, Sets()[i].Get());
    }
    out.push_back(W(0xc0));
    out.push_back(W(0xc4));
    out.push_back(uint32_t(SourceIds().size()));
    for (uint32_t id : SourceIds()) out.push_back(id);
    out.push_back(W(0xd0));
    out.push_back(gPlayer[0xd4]);
    out.push_back(gPlayer[0xd5]);
    return out;
}
Words DumpFakes()
{
    Words out;
    for (const auto &[object, table] : kObjects) out.push_back(uint32_t(object->refs));
    for (const Sound &sound : gSounds) {
        out.push_back(uint32_t(sound.refs));
        out.push_back(uint32_t(sound.values.size()));
        for (const auto &[k, v] : sound.values) out.insert(out.end(), {k, v});
    }
    out.push_back(uint32_t(gServiceBlocks));
    out.push_back(uint32_t(*GameAddress<int>(0x10faec4)));
    return out;
}

// What a side of a test case leaves.
struct Outcome {
    Words results, log, player, fakes;
};
bool Differs(difftest::Context &ctx, const char *what, const Words &original, const Words &ours, uint32_t seed)
{
    if (original == ours) return false;
    size_t i = 0;
    while (i < original.size() && i < ours.size() && original[i] == ours[i]) ++i;
    ctx.Fail("seed %u: %s differ at word %u of %u / %u: original %08x %08x, ours %08x %08x", seed, what, unsigned(i),
             unsigned(original.size()), unsigned(ours.size()), i < original.size() ? original[i] : 0,
             i + 1 < original.size() ? original[i + 1] : 0, i < ours.size() ? ours[i] : 0, i + 1 < ours.size() ? ours[i + 1] : 0);
    return true;
}

// Runs `body` on both sides from the same random state; what it returns is compared, then the state it leaves, and the
// state the player's end leaves.
using Body = std::function<Words(std::mt19937 &rng)>;
void RunBoth(difftest::Context &ctx, uint32_t seed, const Body &body, bool cachedServices = true)
{
    Outcome outcome[2];
    ++ctx.cases;
    for (int side = 0; side < 2; ++side) {
        gOurs = side == 1;
        gHooked = seed % 2 != 0;
        gContext = &ctx;
        std::mt19937 rng(seed * 2654435761u + 17);
        char mark[64];
        std::snprintf(mark, sizeof(mark), "%s: seed %u", gOurs ? "ours" : "original", seed);
        ctx.Mark(mark);
        *GameAddress<int>(0x10faec4) = 5;
        *GameAddress<void *>(0x10c9378) = &gFramework.face;
        *GameAddress<void *>(0x10f51bc) = cachedServices ? &gHitMan.face : nullptr;
        *GameAddress<void *>(0x10f51b8) = cachedServices ? &gSoundManager.face : nullptr;
        *GameAddress<void *>(0x10f51b4) = cachedServices ? &gSoundSystem.face : nullptr;
        ResetFakes(rng);
        BuildFull(rng);
        gLog.clear();
        outcome[side].results = body(rng);
        outcome[side].player = Dump();
        outcome[side].fakes = DumpFakes();
        Pick(0xb33672, &Adapters::Destruct)(Whole(), nullptr);
        outcome[side].log = gLog;
        const Words after = DumpFakes();
        outcome[side].fakes.insert(outcome[side].fakes.end(), after.begin(), after.end());
        for (unsigned i = 0; i < kDefinitions; ++i) { // nobody kept a definition
            gDefinitions[i]->AddRef();
            outcome[side].fakes.push_back(gDefinitions[i]->Release());
        }
    }
    Differs(ctx, "results", outcome[0].results, outcome[1].results, seed) || Differs(ctx, "calls", outcome[0].log, outcome[1].log, seed) ||
        Differs(ctx, "player", outcome[0].player, outcome[1].player, seed) || Differs(ctx, "fakes", outcome[0].fakes, outcome[1].fakes, seed);
}
void RunSeeds(difftest::Context &ctx, unsigned seeds, const Body &body)
{
    const Environment environment;
    for (uint32_t seed = 1; seed <= seeds && ctx.failures.empty(); ++seed) RunBoth(ctx, seed, body);
}

uint32_t Bits(float value)
{
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}
uint32_t RegisterOrProperty(std::mt19937 &rng)
{
    return rng() % 2 ? RandomProperty(rng) : rng() % 8 ? rng() % 0x5c : rng() % 0x140;
}

// ---- the interpreter ----

// The operands of each instruction: r a register number, b a byte, w a word, j a jump offset.
const char *const kOperands[0x62] = {
    "", "rr", "b", "b", "rb", "rw", "rr", "j", "", "r", "w", "", "", "j", "r", "",       // 0x00
    "rr", "rr", "rr", "rr", "rr", "rr", "rr", "r", "rrr", "r", "", "", "r", "", "", "rr", // 0x10
    "", "", "rr", "r", "r", "", "r", "r", "rr", "rr", "rr", "rr", "rr", "rw", "rw", "r",  // 0x20
    "r", "r", "r", "r", "", "", "", "", "", "", "", "", "", "", "j", "j",                 // 0x30
    "j", "j", "j", "j", "r", "r", "r", "r", "rrr", "rr", "rr", "rr", "rr", "rr", "rr", "rr", // 0x40
    "rr", "rr", "rr", "", "", "rrr", "rr", "rw", "rr", "rrr", "r", "rr", "", "", "", "rr", // 0x50
    "ww", "ww",                                                                            // 0x60
};
void PutWord(uint8_t *&at, uint32_t word)
{
    std::memcpy(at, &word, 4);
    at += 4;
}
// The registers of the script's variables, the ones that hold 64 bits, now and then any other or one that isn't.
uint8_t RandomRegister(std::mt19937 &rng)
{
    switch (rng() % 12) {
    case 0: return uint8_t(rng());
    case 1:
    case 2: return uint8_t(rng() % 0x5b);
    case 3: return hit::kRegPatch;
    case 4: return hit::kRegHitList;
    case 5: return 0;
    default: return uint8_t(rng() % 13);
    }
}
uint8_t *PutInstruction(uint8_t *at, uint8_t opcode, std::mt19937 &rng)
{
    *at++ = opcode;
    if (opcode >= std::size(kOperands)) return at;
    for (const char *o = kOperands[opcode]; *o; ++o) {
        if (*o == 'r') *at++ = RandomRegister(rng);
        else if (*o == 'b') *at++ = uint8_t(rng());
        else if (*o == 'j') PutWord(at, rng() % 0x80 - 0x40);
        else PutWord(at, rng() % 2 ? RandomValue(rng) : opcode >= 0x60 ? RandomProperty(rng) : rng());
    }
    return at;
}
uint32_t RegisterValue(uint8_t number) { return Registers()->GetRegister(number > 0x5a ? 1 : number); }

// A note is played on the channel LoadPatch leaves, unchecked: the registers name the patch the channel is for.
void KeepPatch()
{
    W(0x70) = Registers()->GetRegister(hit::kPatch);
}
// Makes the instruction at `at` one that both sides can run (see "Narrowings").
void MakeRunnable(uint8_t *at)
{
    switch (at[0]) {
    case 0x01:
    case 0x02: KeepPatch(); break;
    case 0x12: // a divisor, and no INT_MIN / -1
        if (RegisterValue(at[2]) == 0 || RegisterValue(at[2]) == 0xffffffff) {
            at[1] = 6;
            at[2] = 7;
            Registers()->SetRegister(6, 0xfffffc18, true);
            Registers()->SetRegister(7, 7, true);
        }
        break;
    case 0x23:
    case 0x24: gLogHighWord = at[1] != 0; [[fallthrough]];
    case 0x25:
    case 0x26:
        if (W(0xc4) == 0) AddList(0xc4, 2);
        break;
    case 0x45:
        if (gAnswers.sequenceTrack > 1) gSounds[gAnswers.sequenceTrack - 1].query[1] = true;
        break;
    case 0x58:
    case 0x5b:
    case 0x5c:
        if (W(0x8c) == 0) {
            gSounds[0].refs += 2;
            W(0x8c) = P(&gSounds[0].registers);
            W(0x90) = P(&gSounds[0].snd);
        }
        break;
    }
}
// A script that left its buffer would run whatever lies there: the results would depend on the memory layout.
void CheckInScript(difftest::Context &ctx)
{
    if (W(0x78) - P(gScript) > sizeof(gScript)) ctx.Fail("%s: the script left its buffer", gOurs ? "ours" : "original");
}
bool Execute()
{
    return Pick(0xb33a1b, &Adapters::ExecuteInstruction)(Whole(), nullptr);
}

} // namespace

// Every opcode, from random states: one instruction at a time.
DIFF_TEST(HitTrackPlayer_VM_Instructions, 0xb33a1b)
{
    const Environment environment;
    for (uint32_t seed = 1; seed <= 64 * 256 && ctx.failures.empty(); ++seed) {
        // Mostly the instructions there are; each byte above them a few times.
        const uint8_t opcode = seed % 256 < 0x62 || seed < 1024 ? uint8_t(seed) : uint8_t(seed / 256 * 7 + seed) % 0x62;
        RunBoth(ctx, seed, [opcode](std::mt19937 &rng) {
            uint8_t *const at = gScript + 0x40;
            std::memset(gScript, 0, sizeof(gScript));
            PutInstruction(at, opcode, rng);
            // Now and then into the track's own register: a store that fails when there is no such track.
            if (rng() % 4 == 0 && opcode < std::size(kOperands) && kOperands[opcode][0] == 'r') at[1] = 0x11;
            MakeRunnable(at);
            gLog.clear();
            W(0x78) = P(at);
            return Words{Execute(), opcode};
        });
        if (!ctx.failures.empty()) ctx.Fail("opcode 0x%02x", opcode);
    }
}

// Scripts: a loop over a few instructions with waits and calls between them, run by the updates.
DIFF_TEST(HitTrackPlayer_VM_Scripts, 0xb35e2a)
{
    RunSeeds(ctx, 1500, [&ctx](std::mt19937 &rng) {
        std::memset(gScript, 0, sizeof(gScript));
        // Only instructions that need nothing and stay in the script.
        static const uint8_t kOps[] = {0x01, 0x04, 0x05, 0x06, 0x09, 0x0b, 0x0e, 0x10, 0x11, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19,
                                       0x1f, 0x22, 0x27, 0x28, 0x29, 0x2a, 0x2b, 0x2c, 0x2d, 0x2e, 0x2f, 0x30, 0x32, 0x33, 0x44, 0x48,
                                       0x49, 0x4b, 0x4c, 0x4d, 0x50, 0x53, 0x54, 0x55, 0x56, 0x57, 0x5a, 0x5f, 0x60, 0x61, 0x63};
        uint8_t *const code = gScript + 0x100;
        uint8_t *at = code;
        gTrackStarts.clear();
        for (unsigned i = 0; i < 12; ++i) {
            gTrackStarts.push_back(int32_t(at - code)); // a script that changes its track goes on at an instruction
            at = PutInstruction(at, kOps[rng() % std::size(kOps)], rng);
            if (i == 5) *at++ = 0x21; // the loop starts here
            if (i == 7) {
                *at++ = 0x07; // calls the instruction before the return
                PutWord(at, 0x90);
            }
        }
        *at++ = 0x04, *at++ = 0x05, *at++ = uint8_t(1 + rng() % 9); // variable 1 = the wait
        *at++ = 0x09, *at++ = 0x05;
        *at++ = rng() % 4 ? 0x20 : 0x0c; // again, or the end
        at = PutInstruction(code + 0x90, 0x2f, rng);
        *at++ = 0x08;
        W(0x74) = W(0x7c) = W(0x80) = W(0x78) = P(code);
        ReturnStack().clear();
        KeepPatch();
        Words out;
        for (unsigned i = 0; i < 6; ++i) {
            Player()->Update(rng() % 20);
            CheckInScript(ctx);
            const Words state = Dump();
            out.insert(out.end(), state.begin(), state.end());
            out.push_back(gAnswers.reports);
        }
        return out;
    });
}

DIFF_TEST(HitTrackPlayer_VM_Helpers, 0xb3388b)
{
    RunSeeds(ctx, 400, [](std::mt19937 &rng) {
        Words out;
        const auto valid = Pick(0xb3388b, &Adapters::ValidRegister);
        const auto high = Pick(0xb35921, &Adapters::HighWordRegister);
        const auto property = Pick(0xb2d9a8, &HitRegisterProperty);
        const auto power = Pick(0xb334b6, &Adapters::Power);
        const auto compareValues = Pick(0xb36867, &Adapters::CompareValues);
        const auto compareFloats = Pick(0xb3688d, &Adapters::CompareFloats);
        for (int32_t number = -2; number < 0x104; ++number) {
            out.push_back(valid(Whole(), nullptr, number));
            out.push_back(uint32_t(high(Whole(), nullptr, number)));
            out.push_back(property(uint32_t(number)));
        }
        const int exponent = int(rng() % 60) - 30;
        const double result = power(rng() % 2 ? 1.0594630943592953 : 0.25 + rng() % 7, exponent);
        out.insert(out.end(), reinterpret_cast<const uint32_t *>(&result), reinterpret_cast<const uint32_t *>(&result) + 2);
        static const uint32_t kInts[] = {0, 1, 0xffffffff, 0x7fffffff, 0x80000000, 5};
        static const float kFloats[] = {0.0f, -0.0f, 1.0f, -1.0f, 1e30f, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity()};
        const auto flags = [&out] { out.insert(out.end(), {gPlayer[0xb0], gPlayer[0xb1], gPlayer[0xb2]}); };
        for (uint32_t a : kInts)
            for (uint32_t b : kInts) compareValues(Whole(), nullptr, int32_t(a), int32_t(b)), flags();
        for (float a : kFloats)
            for (float b : kFloats) compareFloats(Whole(), nullptr, a, b), flags();
        return out;
    });
}

// ---- the registers ----

DIFF_TEST(HitTrackPlayer_Registers, 0xb36ad0)
{
    RunSeeds(ctx, 6000, [](std::mt19937 &rng) {
        Words out;
        for (unsigned n = 0; n < 4; ++n) {
            const uint32_t id = RegisterOrProperty(rng);
            const bool quiet = rng() % 3 == 0;
            const float real = float(int32_t(rng() % 4000) - 2000) / 16.0f;
            switch (rng() % 7) {
            case 0:
            case 1: out.push_back(Registers()->SetRegister(id, PropertyValue(id, rng), quiet)); break;
            case 2: out.push_back(Registers()->SetRegisterFloat(id, real, quiet)); break;
            case 3: out.push_back(Bits(Registers()->GetRegisterFloat(id))); break;
            case 4: Registers()->NotifyRegisterChanged(id, quiet); break;
            case 5: out.push_back(Player()->OnRegisterChanged(RandomProperty(rng))); break;
            case 6: { // a value kept as a float in a set further on
                gz::AnyFloat32 any(real);
                const uint32_t property = RandomProperty(rng);
                Sets()[1 + rng() % 9 % (gAnswers.parents + 1)]->SetProperty(&property, &any);
                out.push_back(Bits(Registers()->GetRegisterFloat(property)));
                break;
            }
            }
            out.push_back(Registers()->GetRegister(id));
            out.push_back(Registers()->HasRegister(id));
            out.push_back(Player()->QueryRegister(id));
        }
        return out;
    });
}

DIFF_TEST(HitTrackPlayer_OnRegisterChanged, 0xb35b0f)
{
    const Environment environment;
    for (uint32_t seed = 1; seed <= 70 * std::size(kProperties) && ctx.failures.empty(); ++seed)
        RunBoth(ctx, seed, [seed](std::mt19937 &rng) {
            const uint32_t property = kProperties[seed % std::size(kProperties)];
            if (rng() % 4) Registers()->SetRegister(property, PropertyValue(property, rng), true);
            gLog.clear();
            return Words{Player()->OnRegisterChanged(property)};
        });
}

// ---- the slots ----

DIFF_TEST(HitTrackPlayer_SetPropertySet, 0xb36c69)
{
    RunSeeds(ctx, 1500, [](std::mt19937 &rng) {
        // The first call was BuildFull's (no own set yet); this one clears the own set and leaves the old parents.
        FillDefinitions(rng);
        gLog.clear();
        void *found = nullptr;
        const bool set = Player()->SetPropertySet(static_cast<cIGZPropertySetUint32 *>(gDefinitions[rng() % 2]));
        const bool query = Player()->QueryPropertySet(rng() % 3 ? 0xebb10cdd : 0x11111111, &found);
        Words out{set, query, P(found)};
        if (found) static_cast<cIGZUnknown *>(found)->Release();
        if (rng() % 8 == 0) {
            Sets()[1] = nullptr;
            out.push_back(Player()->QueryPropertySet(0xebb10cdd, &found));
        }
        return out;
    });
}

// A definition with an id of its own, which the player takes: a fake one, empty.
namespace {
Object gResource;
uint32_t gResourceInstance;
uint32_t __fastcall DefinitionQuery(Face *face, void *, uint32_t iid, void **out)
{
    Log({0xb00, iid});
    if (iid != 0x3b93c5e7) return Bool(false);
    ++face->owner->refs;
    *out = face;
    return Bool(true);
}
uint32_t __fastcall DefinitionInstance(Face *, void *) { return gResourceInstance; }
uint32_t __fastcall DefinitionValue(Face *, void *, const uint32_t *, void *) { return Bool(false); }
uint32_t __fastcall DefinitionHas(Face *, void *, const uint32_t *) { return Bool(false); }
Table gResourceDefinitionTable{S(0, &DefinitionQuery), S(7, &DefinitionInstance), S(9, &DefinitionValue), S(10, &DefinitionHas)};
} // namespace

DIFF_TEST(HitTrackPlayer_SetPropertySet_Id, 0xb36c69)
{
    RunSeeds(ctx, 20, [](std::mt19937 &rng) {
        gResourceInstance = rng();
        gResource.refs = 100;
        gResource.face = {gResourceDefinitionTable.slot, &gResource};
        const bool result = Player()->SetPropertySet(reinterpret_cast<cIGZUnknown *>(&gResource.face));
        Words out{result, Snd()->GetId(), gResourceInstance, uint32_t(gResource.refs)};
        Sets()[1] = nullptr;
        return out;
    });
}

DIFF_TEST(HitTrackPlayer_SmallSlots, 0xb36857)
{
    RunSeeds(ctx, 3000, [](std::mt19937 &rng) {
        Words out;
        cRZString name("a name"), copy;
        void *found = nullptr;
        const uint8_t *address = nullptr;
        float x = 0, y = 0, z = 0;
        const uint32_t value = PropertyValue(hit::kPitch, rng);
        switch (rng() % 34) {
        case 0: out.push_back(P(Player()->GetMultipleSourcesInterface()) - P(gPlayer)); break;
        case 1: out.push_back(Player()->SetHitList(rng() % 3 ? reinterpret_cast<cIHitList *>(&gLists[2].face) : nullptr)); break;
        case 2:
            if (W(0xc4) || W(0xc0)) out.push_back(Player()->QueryHitList(0xdb1acfb2, &found));
            out.push_back(P(found));
            break;
        case 3: out.push_back(Bits(Player()->GetLength())); break;
        case 4: out.push_back(Player()->ClearRuntimeRegisters()); break;
        case 5:
            Player()->SetFailed();
            out.push_back(Player()->HasFailed());
            break;
        case 6:
            out.push_back(Player()->GetProgramCounter(&address));
            out.push_back(P(address));
            break;
        case 7: out.push_back(Player()->UnidentifiedSlot25(1, 2)); break;
        case 8: out.push_back(Player()->SetTrack(rng() % 500)); break;
        case 9: out.push_back(Player()->FinishChannel()); break;
        case 10: out.push_back(Player()->SetFxType(value)); break;
        case 11: out.push_back(Player()->SetFxLevel(value)); break;
        case 12: out.push_back(Player()->SetPitchRegister(value)); break;
        case 13:
            for (uint32_t property : {hit::kPositionX, hit::kPositionY, hit::kPositionZ})
                Registers()->SetRegister(property, rng(), true);
            Snd3D()->GetPosition(&x, &y, &z);
            out.insert(out.end(), {Bits(x), Bits(y), Bits(z)});
            break;
        case 14: out.push_back(Snd3D()->SetPosition(1.75f, -2.5f, float(rng() % 9999))); break;
        case 15: out.push_back(Snd()->Shutdown()); break;
        case 16: out.push_back(Snd()->Load()); break;
        case 17: out.push_back(Snd()->Unload()); break;
        case 18: out.push_back(Snd()->IsLoaded()); break;
        case 19: out.push_back(Snd()->IsPaused()); break;
        case 20: out.push_back(Snd()->IsPlaying()); break;
        case 21: out.insert(out.end(), {Snd()->GetVolume(), Snd()->GetPan(), Snd()->UnidentifiedSlot26()}); break;
        case 22: out.insert(out.end(), {Snd()->UnidentifiedSlot28(), Snd()->UnidentifiedSlot31(), Snd()->IsFading()}); break;
        case 23: out.push_back(Snd()->SetVolume(value)); break;
        case 24: out.push_back(Snd()->SetPan(value)); break;
        case 25: out.push_back(Snd()->SetPitch(value)); break;
        case 26: Snd()->UnidentifiedSlot32(value); break;
        case 27:
            out.push_back(Snd()->UnidentifiedSlot33(P(static_cast<cIGZString *>(&name))));
            out.push_back(Snd()->UnidentifiedSlot34(reinterpret_cast<int32_t *>(static_cast<cIGZString *>(&copy))));
            out.push_back(Hash(copy.ToChar()));
            break;
        case 28: out.push_back(reinterpret_cast<cIGZSndViewUpdateTarget *>(gPlayer + 0x10)->UpdateForView()); break;
        case 29: {
            auto *const face = reinterpret_cast<gzsnd::cIGZSndCompletionNotification *>(gPlayer + 0x1c);
            out.push_back(rng() % 2 ? face->ClearCompletionFunction()
                                    : face->SetCompletionFunction(rng() % 3 ? reinterpret_cast<cIGZSndCompletionFunctionObject *>(&gCompletion.face) : nullptr));
            out.push_back(face->UnidentifiedSlot5());
            break;
        }
        case 30: out.push_back(Snd()->Pause(rng() % 4 * 0x80)); break; // the low byte 0 or not
        case 31: out.push_back(Snd()->Finish()); break;
        case 32: out.push_back(Snd()->Stop()); break;
        case 33: // the folded constant bodies, through each side's table
            out.insert(out.end(), {Player()->GetRefCount(), P(Player()->AsSnd()) - P(gPlayer), P(Player()->AsSnd3D()) - P(gPlayer),
                                   P(Player()->GetRegisterSet()) - P(gPlayer), P(Snd3D()->AsSnd()) - P(gPlayer), Snd()->Init(),
                                   Player()->UnidentifiedSlot14(1, 2, 3, 4), Player()->UnidentifiedSlot21(1, 2, 3),
                                   Player()->UnidentifiedSlot22(1, 2, 3), Player()->UnidentifiedSlot27(1, 2)});
            Snd()->SetId(value);
            out.insert(out.end(), {Snd()->GetId(), Snd()->UnidentifiedSlot10(), Snd()->UnidentifiedSlot11(), Snd()->FadeTo(1, 2, 3, 4),
                                   Snd()->UnidentifiedSlot29(1, 2), Snd()->UnidentifiedSlot30(1, 2),
                                   Snd()->UnidentifiedSlot35("", 1, 2), Snd()->UnidentifiedSlot36(&name, 1)});
            Snd3D()->UnidentifiedSlot6(&x, &y, &z);
            Snd3D()->UnidentifiedSlot8(&x, &y, &z, &x, &y, &z);
            Snd3D()->UnidentifiedSlot10(&x);
            Snd3D()->GetMinDistance(&y);
            Snd3D()->GetMaxDistance(&z);
            out.insert(out.end(), {Snd3D()->UnidentifiedSlot7(1, 2, 3), Snd3D()->UnidentifiedSlot9(1, 2, 3, 4, 5, 6), Snd3D()->SetMinDistance(1),
                                   Snd3D()->SetMaxDistance(1), Snd3D()->UnidentifiedSlot15(1), Snd3D()->UnidentifiedSlot16(), Bits(x), Bits(y), Bits(z)});
            break;
        }
        if (found) static_cast<cIGZUnknown *>(found)->Release();
        return out;
    });
}

// Starting, playing, stopping, pausing and updating in turn. The script waits or ends.
DIFF_TEST(HitTrackPlayer_Playback, 0xb3649c)
{
    RunSeeds(ctx, 8000, [&ctx](std::mt19937 &rng) {
        std::memset(gScript, 0x0f, sizeof(gScript)); // nothing...
        for (unsigned at = 0x40; at < sizeof(gScript); at += 0x40) gScript[at + 0x3d] = 0x09, gScript[at + 0x3e] = 0x0a; // ... then a wait
        gScript[sizeof(gScript) - 1] = 0x0c; // the end; for some scripts sooner
        if (rng() % 3 == 0) gScript[0x17f] = 0x0c;
        Words out;
        for (unsigned n = 0; n < 5; ++n) {
            gAnswers.reports = 0;
            const unsigned operation = rng() % 11;
            out.push_back(0xcafe0000 | operation);
            switch (operation) {
            case 0:
            case 1: out.push_back(Player()->Start()); break;
            case 2:
            case 3: out.push_back(Snd()->UnidentifiedSlot5(RandomValue(rng), RandomValue(rng), RandomValue(rng), RandomValue(rng))); break;
            case 4: out.push_back(Snd()->Play(RandomValue(rng), 7, 8)); break;
            case 5: out.push_back(Snd()->Stop()); break;
            case 6: out.push_back(Snd()->Finish()); break;
            case 7: out.push_back(Snd()->Pause(rng() % 2)); break;
            case 8: out.push_back(Snd()->Resume()); break;
            case 9: Player()->Advance(rng() % 400); break;
            case 10:
                gScript[0] = 0x0f;
                W(0x78) = P(gScript + 0x300);
                out.push_back(Player()->SingleStep());
                break;
            }
            CheckInScript(ctx);
            const Words state = Dump();
            out.insert(out.end(), state.begin(), state.end());
            Registers()->SetRegister(5, 3, true);
        }
        return out;
    });
}

// An instruction that throws is reported, and the script goes on after it.
DIFF_TEST(HitTrackPlayer_InstructionThrows, 0xb35e2a)
{
    RunSeeds(ctx, 40, [](std::mt19937 &rng) {
        static const uint8_t kScript[] = {0x22, 0x05, 0x06, 0x2f, 0x05, 0x22, 0x05, 0x05, 0x09, 0x07};
        std::memcpy(gScript, kScript, sizeof(kScript));
        gAnswers.throwInCallback = true;
        W(0x78) = P(gScript);
        W(0x50) = 0;
        W(0x68) = 0;
        if (!gPlayer[0x64]) gPlayer[0x64] = 1, Player()->AddRef();
        gPlayer[0xd5] = 0;
        Registers()->SetRegister(7, 1000, true);
        Player()->Advance(0);
        return Words{gLog.empty(), W(0x78) - P(gScript), Registers()->GetRegister(5)};
    });
}

// The fade on its own: the register it moves, both signs of the speed, the end, the stop after it.
DIFF_TEST(HitTrackPlayer_Fade, 0xb35e2a)
{
    RunSeeds(ctx, 3000, [](std::mt19937 &rng) {
        gScript[0x200] = 0x0f;
        W(0x50) = 1000000;
        W(0x68) = 0;
        if (!gPlayer[0x64]) gPlayer[0x64] = 1, Player()->AddRef();
        Registers()->SetRegister(hit::kFadeOn, 1, true);
        Registers()->SetRegister(hit::kFadeRegister, rng() % 2 ? hit::kVolume : hit::kExternalVolume, true);
        Registers()->SetRegister(hit::kVolume, rng() % 1025, true);
        Registers()->SetRegister(hit::kExternalVolume, rng() % 1025, true);
        Registers()->SetRegister(hit::kFadeDestination, rng() % 3 * 512, true);
        Registers()->SetRegister(hit::kFadeSpeed, rng() % 6 ? uint32_t(int32_t(rng() % 20001) - 10000) : 0, true);
        Words out;
        for (unsigned n = 0; n < 4; ++n) {
            Player()->Advance(rng() % 100);
            out.insert(out.end(), {Registers()->GetRegister(hit::kVolume), Registers()->GetRegister(hit::kExternalVolume),
                                   Registers()->GetRegister(hit::kFadeOn), W(0x50), gPlayer[0xd5]});
        }
        return out;
    });
}

// ---- the channel ----

DIFF_TEST(HitTrackPlayer_Channel, 0xb37237)
{
    RunSeeds(ctx, 6000, [](std::mt19937 &rng) {
        const uint32_t patch = rng() % 9;
        if (rng() % 2) Registers()->SetRegister(hit::kPatch, patch, true);
        if (rng() % 2) Registers()->SetRegister(hit::kOwnSound, rng() % 2 ? patch : rng() % 9, true);
        if (rng() % 2) Registers()->SetRegister(hit::kPatchHigh, rng() % 2, true);
        if (rng() % 2) Registers()->SetRegister(hit::kOwnSoundHigh, rng() % 2, true);
        const unsigned helper = rng() % 6;
        if (helper == 2) KeepPatch();
        gLog.clear();
        switch (helper) {
        case 0: return Words{Pick(0xb37237, &Adapters::LoadPatch)(Whole(), nullptr)};
        case 1: return Words{Pick(0xb373b0, &Adapters::ApplyPitch)(Whole(), nullptr)};
        case 2: return Words{Pick(0xb3620b, &Adapters::PlayNote)(Whole(), nullptr, rng() % 128)};
        case 3: return Words{Pick(0xb361f4, &Adapters::StopChannel)(Whole(), nullptr)};
        case 4: return Words{Pick(0xb375b9, &Adapters::UpdateChannel)(Whole(), nullptr)};
        default: return Words{Pick(0xb36ea5, &Adapters::PlayTrack)(Whole(), nullptr, rng() % 9, rng() % 3)};
        }
    });
}

// ---- the sources: GetSources by value, AddSource (which adds nothing), RemoveSource, ClearSources, UpdateSources ----

DIFF_TEST(HitTrackPlayer_Sources, 0xb33827)
{
    RunSeeds(ctx, 600, [](std::mt19937 &rng) {
        for (unsigned n = rng() % 12; n; --n) SourceIds().insert(rng() % 16);
        Words out;
        for (unsigned n = 0; n < 6; ++n) {
            const uint32_t id = rng() % 16;
            switch (rng() % 5) {
            case 0: out.push_back(Sources()->AddSource(id)); break;
            case 1: out.push_back(Sources()->RemoveSource(id)); break;
            case 2: out.push_back(rng() % 4 ? true : Sources()->ClearSources()); break;
            case 3: out.push_back(Sources()->UpdateSources()); break;
            case 4: {
                const auto sources = Sources()->GetSources();
                out.push_back(uint32_t(sources.size()));
                out.insert(out.end(), sources.begin(), sources.end());
                break;
            }
            }
            out.push_back(uint32_t(SourceIds().size()));
            out.push_back(uint32_t(gServiceBlocks));
        }
        return out;
    });
}

// ---- construction ----

// Where each interface lies in the object (they are no constant expressions), and that the hook table fills the game's tables.
DIFF_TEST(HitTrackPlayer_Faces, 0xb334ef)
{
    const Environment environment;
    ++ctx.cases;
    cHitTrackPlayer *const player = new cHitTrackPlayer;
    const uint32_t faces[kFaces] = {
        P(static_cast<cIHitTrackPlayer *>(player)),        P(static_cast<cIGZSndRegisterSet *>(player)),
        P(static_cast<gzsnd::cIGZSnd3D *>(player)),        P(static_cast<cIGZSnd *>(player)),
        P(static_cast<cIGZSndViewUpdateTarget *>(player)), P(static_cast<cIGZSndUpdateTarget *>(player)),
        P(static_cast<cIGZSndMultipleSources *>(player)),  P(static_cast<gzsnd::cIGZSndCompletionNotification *>(player)),
    };
    unsigned hooked = 0;
    for (unsigned face = 0; face < kFaces; ++face) {
        if (faces[face] != P(player) + face * 4) ctx.Fail("face %u lies at +0x%x", face, faces[face] - P(player));
        for (unsigned slot = 0; slot < kSlots[face]; ++slot)
            hooked += HookedTables()[face][slot] != GameAddress<uint32_t>(kPairs[face].gameRva)[slot];
    }
    if (hooked != 63) ctx.Fail("%u slots of the game's tables are hooked", hooked);
    delete player;
}

// On memory that is not clear: every member the constructor sets, and nothing else (but see "Narrowings"); the counter; the
// services held; the containers empty, with the allocator each side's list, vector and set use. Then the destructor of a
// player with something in every container and member: every reference given back, every block freed.
DIFF_TEST(HitTrackPlayer_Construct, 0xb334ef)
{
    const Environment environment;
    for (uint32_t seed = 1; seed <= 200 && ctx.failures.empty(); ++seed) {
        Outcome outcome[2];
        ++ctx.cases;
        for (int side = 0; side < 2; ++side) {
            gOurs = side == 1;
            gContext = &ctx;
            std::mt19937 rng(seed);
            ResetFakes(rng);
            *GameAddress<int>(0x10faec4) = int(seed);
            *GameAddress<void *>(0x10c9378) = seed % 5 ? &gFramework.face : nullptr;
            gPlayer = gBuffer;
            std::memset(gBuffer, 0xc5, sizeof(gBuffer));
            const auto made = Pick(0xb334ef, &Adapters::Construct)(gPlayer, nullptr);
            outcome[side].results.push_back(P(made) - P(gPlayer));
            if (W(kSize) != 0xc5c5c5c5) ctx.Fail("%s constructor wrote past the object", gOurs ? "our" : "the original's");
            for (uint32_t untouched : {0x6cu, 0x78u, 0x80u}) {
                if (!gOurs && W(untouched) != 0xc5c5c5c5) ctx.Fail("the original constructor sets +0x%x", untouched);
                W(untouched) = 0;
            }
            outcome[side].player = Dump();
            outcome[side].fakes = DumpFakes();
            // Something in every member the destructor lets go of.
            for (uint32_t id = 0; id < 20; ++id) SourceIds().insert(id * 7 % 20);
            for (unsigned i = 0; i < 5; ++i) ReturnStack().push_back(gScript + i);
            for (unsigned i = 1; i < 5; ++i) {
                ++gSounds[i].refs;
                *Children().emplace_back().AsPPVoid() = &gSounds[i].snd;
            }
            for (unsigned i = 0; i < kDefinitions; ++i) Sets()[i] = static_cast<cIGZPropertySetUint32 *>(gDefinitions[i]);
            gSounds[0].refs += 3;
            W(0x8c) = P(&gSounds[0].registers);
            W(0x90) = P(&gSounds[0].snd);
            W(0x94) = P(&gSounds[0].registers);
            W(0x40) = P(&gGroup.face);
            W(0x98) = P(&gModels[1].face);
            AddList(0xc0, 0);
            AddList(0xc4, 1);
            W(0xd0) = P(&gCompletion.face);
            cRZString name("a name longer than the string's own buffer");
            Snd()->UnidentifiedSlot33(P(static_cast<cIGZString *>(&name)));
            const Words full = DumpFakes();
            outcome[side].fakes.insert(outcome[side].fakes.end(), full.begin(), full.end());
            Pick(0xb33672, &Adapters::Destruct)(Whole(), nullptr);
            const Words after = DumpFakes();
            outcome[side].fakes.insert(outcome[side].fakes.end(), after.begin(), after.end());
            for (unsigned i = 0; i < kDefinitions; ++i) {
                gDefinitions[i]->AddRef();
                outcome[side].fakes.push_back(gDefinitions[i]->Release());
            }
        }
        Differs(ctx, "results", outcome[0].results, outcome[1].results, seed) ||
            Differs(ctx, "player", outcome[0].player, outcome[1].player, seed) ||
            Differs(ctx, "fakes", outcome[0].fakes, outcome[1].fakes, seed);
    }
}

// The factories, the last Release, and the deleting destructor with and without the delete.
DIFF_TEST(HitTrackPlayer_CreateAndDelete, 0xb2a39e)
{
    const Environment environment;
    for (uint32_t seed = 0; seed < 24 && ctx.failures.empty(); ++seed) {
        Outcome outcome[2];
        ++ctx.cases;
        for (int side = 0; side < 2; ++side) {
            gOurs = side == 1;
            gContext = &ctx;
            std::mt19937 rng(seed + 1);
            ResetFakes(rng);
            *GameAddress<int>(0x10faec4) = 9;
            *GameAddress<void *>(0x10c9378) = &gFramework.face;
            Words &out = outcome[side].results;
            if (seed % 2) {
                static const uint32_t kIids[] = {0x206077d2, 0xbb1be367, 1};
                void *found = nullptr;
                const uint32_t iid = kIids[seed / 2 % 3];
                out.push_back(Pick(0xb2d56f, &Adapters::CreateTrackPlayer)(nullptr, nullptr, iid, &found));
                gPlayer = static_cast<uint8_t *>(found) - (iid == 0x206077d2 ? 0xc : 0);
            } else {
                gPlayer = reinterpret_cast<uint8_t *>(Pick(0xb2a39e, &cHitTrackPlayer::Create)()) - 0xc;
                Player()->AddRef();
            }
            for (uint32_t untouched : {0x6cu, 0x78u, 0x80u}) W(untouched) = 0;
            outcome[side].player = Dump();
            SourceIds().insert(4);
            uint8_t *const block = gPlayer;
            shape::DeleteRecorder deletes;
            deletes.Begin();
            if (seed % 3 == 0) {
                out.push_back(Player()->Release());
            } else {
                const uint32_t flags = seed % 3 == 1 ? 1 : 2;
                out.push_back(P(Pick(0xb337c5, &Adapters::DeletingDestructor)(Whole(), nullptr, flags)) - P(block));
            }
            deletes.End();
            out.push_back(uint32_t(deletes.Count()));
            for (int i = 0; i < deletes.Count(); ++i)
                if (deletes.At(i).block == block) out.insert(out.end(), {uint32_t(i), deletes.At(i).size});
            const bool deleted = deletes.Deleted(block);
            deletes.Release();
            if (!deleted) ::operator delete(block);
            outcome[side].fakes = DumpFakes();
        }
        Differs(ctx, "results", outcome[0].results, outcome[1].results, seed) ||
            Differs(ctx, "player", outcome[0].player, outcome[1].player, seed) ||
            Differs(ctx, "fakes", outcome[0].fakes, outcome[1].fakes, seed);
    }
}

// ---- the callbacks and the services ----

DIFF_TEST(HitTrackPlayer_Callbacks, 0xb35823)
{
    RunSeeds(ctx, 300, [](std::mt19937 &rng) {
        Words out;
        for (unsigned i = 0; i < 8; ++i) {
            auto *const target = reinterpret_cast<cIGZUnknown *>(&gSounds[rng() % 5].snd);
            const uint32_t id = rng() % 4;
            out.push_back(rng() % 2 ? Pick(0xb35823, &FinishTrackWithId)(target, id, nullptr) : Pick(0xb358a2, &StopTrackWithId)(target, id, nullptr));
        }
        return out;
    });
}

DIFF_TEST(HitTrackPlayer_Services, 0x9c5a31)
{
    const Environment environment;
    for (uint32_t seed = 0; seed < 8 && ctx.failures.empty(); ++seed) {
        Words results[2];
        ++ctx.cases;
        for (int side = 0; side < 2; ++side) {
            gOurs = side == 1;
            gContext = &ctx;
            std::mt19937 rng(seed);
            ResetFakes(rng);
            *GameAddress<void *>(0x10c9378) = seed % 2 ? &gFramework.face : nullptr;
            *GameAddress<void *>(0x10f51bc) = seed % 4 < 2 ? nullptr : &gHitMan.face;
            *GameAddress<void *>(0x10f51b8) = seed % 8 < 4 ? nullptr : &gSoundManager.face;
            Words &out = results[side];
            for (int again = 0; again < 2; ++again) {
                out.push_back(P(Pick(0x9c5a31, &GetCachedHitMan)()));
                out.push_back(P(Pick(0x9c5b52, &GetCachedSoundManager)()));
                out.push_back(P(*GameAddress<void *>(0x10f51bc)));
                out.push_back(P(*GameAddress<void *>(0x10f51b8)));
            }
            for (const auto getter : {Pick(0x22b0b2, &GetHitManService), Pick(0x212e8c, &GetSoundManagerService)}) {
                ScopedRef held{reinterpret_cast<void *>(uintptr_t(0x1234))};
                out.push_back(getter(&held) == &held);
                out.push_back(P(held.mObject));
            }
            out.insert(out.end(), gLog.begin(), gLog.end());
            const Words fakes = DumpFakes();
            out.insert(out.end(), fakes.begin(), fakes.end());
        }
        Differs(ctx, "results", results[0], results[1], seed);
    }
}

// The hooks' entry points on a player the original built (its own tables): each runs our body, whatever the table holds.
// A table of refusals stands at every slot whose hook that is; the ones a body legitimately calls go on to the game's.
DIFF_TEST(HitTrackPlayer_Adapters, 0xb337e7)
{
    const Environment environment;
    std::mt19937 rng(77);
    ResetFakes(rng);
    gContext = &ctx;
    gOurs = false;
    *GameAddress<void *>(0x10c9378) = &gFramework.face;
    BuildFull(rng);
    // Each of these bodies must not call its own slot again: that slot refuses.
    struct Entry {
        uint32_t face, slot;
        std::function<void()> call;
    };
    auto *const registers = Registers();
    const Entry kEntries[] = {
        {0, 1, [] { Adapters::AddRef(Whole(), nullptr); }},
        {0, 2, [] { Adapters::Release(Whole(), nullptr); }},
        {0, 5, [] { Adapters::GetMultipleSourcesInterface(Whole(), nullptr); }},
        {0, 9, [] { Adapters::SetHitList(Whole(), nullptr, nullptr); }},
        {0, 11, [] { Adapters::GetLength(Whole(), nullptr); }},
        {0, 16, [] { Adapters::SetFailed(Whole(), nullptr); }},
        {0, 28, [] { Adapters::FinishChannel(Whole(), nullptr); }},
        {4, 4, [registers] { Adapters::GetRegister(registers, nullptr, hit::kVolume); }},
        {4, 6, [registers] { Adapters::HasRegister(registers, nullptr, hit::kVolume); }},
        {4, 8, [registers] { Adapters::GetRegisterFloat(registers, nullptr, hit::kVolume); }},
        {4, 3, [registers] { Adapters::SetRegister(registers, nullptr, hit::kVolume, 3, true); }},
        {4, 7, [registers] { Adapters::SetRegisterFloat(registers, nullptr, hit::kVolume, 3.0f, true); }},
        {4, 5, [registers] { Adapters::NotifyRegisterChanged(registers, nullptr, hit::kVolume, true); }},
        {0xc, 4, [] { Adapters::Shutdown(Snd(), nullptr); }},
        {0xc, 14, [] { Adapters::Load(Snd(), nullptr); }},
        {0xc, 15, [] { Adapters::Unload(Snd(), nullptr); }},
        {0xc, 16, [] { Adapters::IsLoaded(Snd(), nullptr); }},
        {0xc, 19, [] { Adapters::IsPaused(Snd(), nullptr); }},
        {0xc, 7, [] { Adapters::IsPlaying(Snd(), nullptr); }},
        {0x18, 4, [] { Adapters::AddSource(Sources(), nullptr, 3); }},
        {0x18, 5, [] { Adapters::RemoveSource(Sources(), nullptr, 3); }},
        {0x18, 6, [] { Adapters::ClearSources(Sources(), nullptr); }},
        {0x18, 7, [] { Adapters::UpdateSources(Sources(), nullptr); }},
    };
    for (const Entry &entry : kEntries) {
        void **const game = shape::VTableAt(gPlayer, entry.face);
        void *copy[40];
        const unsigned slots = entry.face == 0 ? 34 : entry.face == 4 ? 9 : entry.face == 0xc ? 37 : 8;
        std::memcpy(copy, game, slots * sizeof(void *));
        copy[entry.slot] = reinterpret_cast<void *>(&Undefined); // aborts when it is reached
        shape::VTableAt(gPlayer, entry.face) = copy;
        ++ctx.cases;
        entry.call();
        shape::VTableAt(gPlayer, entry.face) = game;
    }
    if (gUndefined) ctx.Fail("%d undefined slots called", gUndefined);
    ctx.Original<void(__thiscall *)(void *)>(0xb33672)(gPlayer);
}
