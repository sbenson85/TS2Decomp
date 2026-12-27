#pragma once
// What the tests of the Freshness engine (tests/audio_fresh_*.cpp; src/audio/cIFresh.h) share: fakes of everything the
// engine reaches, and the settings around both sides. The objects as words: tests/audio_fresh_dump.h.
//
// The original side's objects come from the image's factories and constructors, with the game's tables; ours from ours. Both
// have the same layout (the static_asserts) and the same slots, so the tests hold both by our classes and call the virtual
// functions through the objects' own tables: a slot in the wrong place calls another function on one side.
//
// Faked: the framework (cell 0x10c9378), the sound system and the sound manager (their cells, or through the framework),
// sounds (four faces over one count), the resource manager with one segment and one record, the timer thread, the COM object
// behind GZCOM. The stopwatch reads a counter the test moves (0x1c95c4 stood in for), one unit a millisecond. rand() is ours
// on both sides (0x83c90a), and a seed from the clock is a constant (0x1b8ecb). The players' lock is stood in for where both
// sides call it, and logged. Run for real: the callback timer, strings, files (in the sandbox), containers, the random
// generators.
#include "code_patch.h"
#include "difftest.h"
#include "impfx.h"
#include "shape.h"
#include "vt_pairs.h"

#include "audio/cFreshCell.h"
#include "audio/cFreshCellPlayer.h"
#include "audio/cFreshDimensionPlayer.h"
#include "audio/cFreshPlayer.h"
#include "audio/cFreshScore.h"
#include "game/game.h"
#include "gz/cGZSndMgr.h"
#include "gz/cGZSndSys.h"
#include "gz/cIGZFile.h"
#include "gz/cIGZSnd.h"
#include "gz/cIGZSndFaces.h"
#include "rz/cRZCallbackTimer.h"
#include "rz/cRZCriticalSection.h"
#include "rz/cRZStopwatch.h"

#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <fstream>
#include <initializer_list>
#include <memory>
#include <new>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace freshfx {

using shape::P;

// ---- words ----

struct Entry {
    uint32_t tag, value;
    bool operator==(const Entry &other) const { return tag == other.tag && value == other.value; }
};
using Words = std::vector<Entry>;

inline Words gLog; // the calls that reach the fakes
inline void Log(uint32_t event, std::initializer_list<uint32_t> values)
{
    uint32_t i = 0;
    gLog.push_back({event, 0xca11});
    for (uint32_t v : values) gLog.push_back({event + ++i, v});
}
inline uint32_t Hash(const char *text, size_t length)
{
    uint32_t h = 0x811c9dc5;
    for (size_t i = 0; i < length; ++i) h = (h ^ uint8_t(text[i])) * 0x01000193;
    return h;
}
inline uint32_t Hash(const std::string &text) { return Hash(text.data(), text.size()); }
inline uint32_t Bits(float value)
{
    uint32_t bits;
    std::memcpy(&bits, &value, 4);
    return bits;
}

// ---- the world the fakes answer from ----

struct World {
    std::mt19937 rng;        // what a fake draws: both sides ask the same questions in the same order
    uint32_t now = 0;        // ms
    bool soundsFail = false; // the manager may refuse, or hand out nothing
    bool systemBusy = false; // the sound system's slot 50
    bool hasSystem = true;   // SetSoundSystem
    bool hasResources = true, hasSegment = true, hasRecord = true, hasSerial = true;
    std::string resource; // the record's data
    uint32_t position = 0;
    int lockDepth = 0;
    bool lockHeld = false;           // as if another thread held the players' lock (IsLocked)
    const uint8_t *object = nullptr; // the player under test: its faces are logged by their offset
    bool ours = false;
};
inline World gWorld;
inline difftest::Context *gContext;
inline bool Chance(uint32_t oneIn) { return gWorld.rng() % oneIn == 0; }

constexpr uint32_t kDirty = 0x5a5a5a00; // the upper bytes of the fakes' bool results
inline uint32_t Bool(bool value) { return kDirty | uint32_t(value); }

struct Fake {
    int32_t refs;
};
struct Face {
    void *const *vtable;
    Fake *owner;
};
[[noreturn]] inline void Unexpected(const char *what)
{
    std::fprintf(stderr, "audio_fresh: %s\n", what);
    std::fflush(stderr);
    std::abort();
}
inline uint32_t __fastcall Undefined(Face *, void *) { Unexpected("a fake's undefined slot was called"); }
inline uint32_t __fastcall FakeAddRef(Face *face, void *) { return uint32_t(++face->owner->refs); }
inline uint32_t __fastcall FakeRelease(Face *face, void *) { return uint32_t(--face->owner->refs); }

struct Table {
    void *slot[64];
    Table(std::initializer_list<std::pair<unsigned, void *>> defined)
    {
        for (void *&s : slot) s = reinterpret_cast<void *>(&Undefined);
        slot[1] = reinterpret_cast<void *>(&FakeAddRef);
        slot[2] = reinterpret_cast<void *>(&FakeRelease);
        for (const auto &d : defined) slot[d.first] = d.second;
    }
};
template <class F> std::pair<unsigned, void *> S(unsigned slot, F function)
{
    return {slot, reinterpret_cast<void *>(function)};
}

struct Object : Fake {
    Face face;
};

// ---- sounds ----

struct Sound : Fake {
    Face snd, registers, place, target;
    uint32_t index, volume, pitch;
    bool playing, hasRegisters, hasTarget;
};
inline std::deque<Sound> gSounds; // every sound made on this side; none is freed
inline Sound &SoundOf(Face *face) { return *static_cast<Sound *>(face->owner); }
inline uint32_t SoundId(const void *snd)
{
    if (!snd) return 0;
    for (const Sound &s : gSounds)
        if (snd == &s.snd) return 0x100 + s.index;
    return 0xbad50;
}

inline uint32_t __fastcall SoundQuery(Face *face, void *, uint32_t iid, void **out)
{
    Sound &s = SoundOf(face);
    Face *found = nullptr;
    if (iid == cIGZSndRegisterSet::kIid && s.hasRegisters) found = &s.registers;
    else if (iid == gzsnd::cIGZSnd3D::kIid) found = &s.place;
    else if (iid == cIGZSndUpdateTarget::kIid && s.hasTarget) found = &s.target;
    Log(0x5000, {s.index, iid});
    if (!found) return Bool(false);
    ++s.refs;
    *out = found;
    return Bool(true);
}
inline uint32_t __fastcall SoundRelease(Face *face, void *)
{
    Sound &s = SoundOf(face);
    if (s.refs <= 0) Unexpected("a sound was released too often");
    Log(0x5010, {s.index, uint32_t(s.refs)});
    return uint32_t(--s.refs);
}
inline uint32_t __fastcall SoundPlay(Face *face, void *, uint32_t volume, uint32_t mode, uint32_t c)
{
    Sound &s = SoundOf(face);
    s.playing = true;
    s.volume = volume;
    Log(0x5020, {s.index, volume, mode, c});
    return Bool(true);
}
inline uint32_t __fastcall SoundIsPlaying(Face *face, void *) { return Bool(SoundOf(face).playing); }
inline uint32_t __fastcall SoundGetVolume(Face *face, void *) { return SoundOf(face).volume; }
inline uint32_t __fastcall SoundSetVolume(Face *face, void *, uint32_t volume)
{
    SoundOf(face).volume = volume;
    Log(0x5030, {SoundOf(face).index, volume});
    return Bool(volume & 1);
}
inline uint32_t __fastcall SoundFade(Face *face, void *, uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    Log(0x5040, {SoundOf(face).index, a, b, c, d});
    return Bool(true);
}
inline uint32_t __fastcall SoundGetPitch(Face *face, void *) { return SoundOf(face).pitch; }
inline uint32_t __fastcall SoundSetPitch(Face *face, void *, uint32_t pitch)
{
    Log(0x5050, {SoundOf(face).index, pitch});
    return Bool(true);
}
inline uint32_t __fastcall SoundSetRegister(Face *face, void *, uint32_t id, uint32_t value, uint32_t quiet)
{
    Log(0x5060, {SoundOf(face).index, id, value, quiet & 0xff});
    return Bool(true);
}
inline uint32_t __fastcall SoundSetPosition(Face *face, void *, float x, float y, float z)
{
    Log(0x5070, {SoundOf(face).index, Bits(x), Bits(y), Bits(z)});
    return Bool(true);
}
template <uint32_t Event> uint32_t __fastcall SoundSetDistance(Face *face, void *, float distance)
{
    Log(Event, {SoundOf(face).index, Bits(distance)});
    return Bool(true);
}
inline uint32_t __fastcall SoundSetRelative(Face *face, void *, uint32_t relative)
{
    Log(0x50a0, {SoundOf(face).index, relative});
    return Bool(true);
}
inline const Table kSndTable{S(0, &SoundQuery),      S(2, &SoundRelease),    S(6, &SoundPlay),
                             S(7, &SoundIsPlaying),  S(20, &SoundGetVolume), S(21, &SoundSetVolume),
                             S(22, &SoundFade),      S(26, &SoundGetPitch),  S(27, &SoundSetPitch)};
inline const Table kRegistersTable{S(2, &SoundRelease), S(3, &SoundSetRegister)};
inline const Table kPlaceTable{S(2, &SoundRelease), S(5, &SoundSetPosition), S(12, &SoundSetDistance<0x5080>),
                               S(14, &SoundSetDistance<0x5090>), S(15, &SoundSetRelative)};
inline const Table kTargetTable{S(2, &SoundRelease)};

// ---- the services ----

inline Object gFramework, gSystem, gManager, gResources, gSegment, gRecord, gSerial, gTimers, gCom, gDirector;

inline uint32_t TargetId(const void *target)
{
    for (const Sound &s : gSounds)
        if (target == &s.target) return 0x200 + s.index;
    const auto offset = static_cast<const uint8_t *>(target) - gWorld.object;
    return offset >= 0 && offset < 0x20 ? 0x300 + uint32_t(offset) : 0xbad7a;
}
inline uint32_t __fastcall SystemAdd(Face *, void *, void *target, uint32_t period)
{
    Log(0x6000, {TargetId(target), period});
    return Bool(true);
}
inline uint32_t __fastcall SystemRemove(Face *, void *, void *target)
{
    Log(0x6010, {TargetId(target)});
    return Bool(true);
}
inline uint32_t __fastcall SystemIsBusy(Face *, void *) { return Bool(gWorld.systemBusy); }

inline uint32_t MakeSound(void **out)
{
    if (gWorld.soundsFail && Chance(3)) {
        if (Chance(2)) return Bool(false);
        *out = nullptr;
        return Bool(true);
    }
    const uint32_t index = uint32_t(gSounds.size());
    gSounds.push_back({});
    Sound &s = gSounds.back();
    s.refs = 1;
    s.snd = {kSndTable.slot, &s};
    s.registers = {kRegistersTable.slot, &s};
    s.place = {kPlaceTable.slot, &s};
    s.target = {kTargetTable.slot, &s};
    s.index = index;
    s.volume = gWorld.rng() % 0x401;
    s.pitch = 0x100 + gWorld.rng() % 0x2000;
    s.hasRegisters = !Chance(5);
    s.hasTarget = !Chance(5);
    *out = &s.snd;
    return Bool(true);
}
inline uint32_t __fastcall ManagerCreateByName(Face *, void *, cIGZString *name, uint32_t a, uint32_t b, uint32_t iid, void **out)
{
    Log(0x6100, {Hash(name->ToChar()), a, b, iid});
    return MakeSound(out);
}
inline uint32_t __fastcall ManagerCreate(Face *, void *, uint32_t low, uint32_t high, uint32_t a, uint32_t b, uint32_t iid,
                                         void **out)
{
    Log(0x6110, {low, high, a, b, iid});
    return MakeSound(out);
}

inline void LogKey(uint32_t event, const cGZPersistResourceKey &key)
{
    Log(event, {key.type, key.group, key.instance, key.resource});
}
inline uint32_t __fastcall ResourcesFind(Face *, void *, const cGZPersistResourceKey *key, void **out)
{
    LogKey(0x6200, *key);
    if (!gWorld.hasSegment) return Bool(false);
    ++gSegment.refs;
    *out = &gSegment.face;
    return Bool(true);
}
inline uint32_t __fastcall SegmentOpen(Face *, void *, const cGZPersistResourceKey *key, void **out, uint32_t mode)
{
    LogKey(0x6210, *key);
    Log(0x6220, {mode});
    if (!gWorld.hasRecord) return Bool(false);
    ++gRecord.refs;
    *out = &gRecord.face;
    return Bool(true);
}
inline uint32_t __fastcall RecordQuery(Face *, void *, uint32_t iid, void **out)
{
    Log(0x6230, {iid});
    if (iid != 0xc56b8f08 || !gWorld.hasSerial) return Bool(false);
    ++gSerial.refs;
    *out = &gSerial.face;
    return Bool(true);
}
inline uint32_t __fastcall RecordClose(Face *, void *)
{
    Log(0x6240, {uint32_t(gSerial.refs)});
    return Bool(true);
}
inline uint32_t __fastcall SerialRecord(Face *, void *) { return P(&gRecord.face); }
inline uint32_t __fastcall SerialSize(Face *, void *) { return uint32_t(gWorld.resource.size()); }
inline uint32_t __fastcall SerialPosition(Face *, void *) { return gWorld.position; }
inline uint32_t __fastcall SerialRead(Face *, void *, void *out, uint32_t size)
{
    Log(0x6250, {size});
    std::memcpy(out, gWorld.resource.data() + gWorld.position, size);
    gWorld.position += size;
    return Bool(true);
}

// The timer thread: one callback at a time, run when the test says so.
struct Pending {
    void(__cdecl *callback)(void *) = nullptr;
    void *data = nullptr;
    uint32_t id = 0;
};
inline Pending gPending;
inline uint32_t gTimerId;
inline uint32_t __fastcall TimerAdd(Face *, void *, void(__cdecl *callback)(void *), void *data, uint32_t delay, uint32_t once,
                                    uint32_t fixedRate)
{
    if (gPending.callback) Unexpected("a second timer");
    gPending = {callback, data, ++gTimerId};
    Log(0x6300, {delay, once & 0xff, fixedRate & 0xff});
    return gTimerId;
}
inline uint32_t __fastcall TimerRemove(Face *, void *, uint32_t id)
{
    Log(0x6310, {id, uint32_t(id == gPending.id)});
    if (id == gPending.id) gPending = {};
    return Bool(true);
}

inline uint32_t __fastcall FrameworkQuery(Face *, void *, uint32_t id, uint32_t iid, void **out)
{
    Object *found = nullptr;
    if (iid == cIGZSndSys::kIid && gWorld.hasSystem) found = &gSystem;
    else if (iid == cIGZSndMgr::kIid) found = &gManager;
    else if (iid == 0x656b8efc && id == 0x056b906e && gWorld.hasResources) found = &gResources;
    if (!found) return Bool(false);
    ++found->refs;
    *out = &found->face;
    return Bool(true);
}

// Whether there is a sound system; the pointer the game keeps to it (0x10f51b4) is asked for again.
inline void SetSoundSystem(bool present)
{
    gWorld.hasSystem = present;
    *GameAddress<void *>(0x10f51b4) = nullptr;
}

// ---- the side's objects ----

inline cIGZUnknown *Make(uint32_t factory, cIGZUnknown *(__cdecl *ours)())
{
    return gWorld.ours ? ours() : gContext->Original<cIGZUnknown *(__cdecl *)()>(factory)();
}
// The players' factories answer the +4 face.
inline cFreshPlayer *NewPlayer()
{
    return static_cast<cFreshPlayer *>(static_cast<cIGZSndUpdateTarget *>(Make(0xb0e133, &cFreshPlayer::Create)));
}
inline cFreshDimensionPlayer *NewDimensionPlayer()
{
    return static_cast<cFreshDimensionPlayer *>(
        static_cast<fresh::cIFreshPlayer *>(Make(0xb0e10f, &cFreshDimensionPlayer::Create)));
}
inline cFreshScore *NewScore() { return static_cast<cFreshScore *>(Make(0xb0e157, &cFreshScore::Create)); }
inline cFreshCell *NewCell() { return static_cast<cFreshCell *>(Make(0xb0e0e3, &cFreshCell::Create)); }

enum ClassAnswer { kPlayer, kNoPlayer, kBadPlayer }; // a player, none, one that cannot read a file
inline ClassAnswer gClassAnswer;
inline Object gBadPlayer;
inline uint32_t __fastcall BadLoadFile(Face *, void *, cIGZString *, int32_t id)
{
    Log(0x6410, {uint32_t(id), uint32_t(gBadPlayer.refs)});
    return Bool(false);
}
inline const Table kBadPlayerTable{S(5, &BadLoadFile)};
inline uint32_t gPlayerSeed;
inline std::vector<cFreshPlayer *> gMadePlayers; // by the COM object, on this side
inline uint32_t __fastcall ComGetClassObject(Face *, void *, uint32_t classId, uint32_t iid, void **out)
{
    Log(0x6400, {classId, iid});
    if (gClassAnswer == kNoPlayer) return 0;
    if (gClassAnswer == kBadPlayer) {
        ++gBadPlayer.refs;
        *out = &gBadPlayer.face;
        return 1;
    }
    cFreshPlayer *const player = NewPlayer();
    player->mRandom->Seed(++gPlayerSeed);
    gMadePlayers.push_back(player);
    return player->QueryInterface(iid, out);
}
inline uint32_t __fastcall DirectorCom(Face *, void *) { return P(&gCom.face); }

inline const Table kFrameworkTable{S(5, &FrameworkQuery)};
inline const Table kSystemTable{S(30, &SystemAdd), S(31, &SystemRemove), S(50, &SystemIsBusy)};
inline const Table kManagerTable{S(17, &ManagerCreateByName), S(18, &ManagerCreate)};
inline const Table kResourcesTable{S(34, &ResourcesFind)};
inline const Table kSegmentTable{S(22, &SegmentOpen)};
inline const Table kRecordTable{S(0, &RecordQuery), S(6, &RecordClose)};
inline const Table kSerialTable{S(3, &SerialRecord), S(27, &SerialRead), S(52, &SerialSize), S(54, &SerialPosition)};
inline const Table kTimersTable{S(3, &TimerAdd), S(4, &TimerRemove)};
inline const Table kComTable{S(3, &ComGetClassObject)};
inline const Table kDirectorTable{S(12, &DirectorCom)};
inline const std::pair<Object *, const Table *> kObjects[] = {
    {&gFramework, &kFrameworkTable}, {&gSystem, &kSystemTable}, {&gManager, &kManagerTable}, {&gResources, &kResourcesTable},
    {&gSegment, &kSegmentTable},     {&gRecord, &kRecordTable}, {&gSerial, &kSerialTable},   {&gTimers, &kTimersTable},
    {&gCom, &kComTable},             {&gDirector, &kDirectorTable}, {&gBadPlayer, &kBadPlayerTable}};

// ---- somebody else's sound system ----

inline uint32_t CellId(const cFreshCell *cell)
{
    return cell ? Hash(cell->mName.mString) + uint32_t(cell->mVolume) * 31 + uint32_t(cell->mGroup) : 0;
}
class External : public fresh::cIExternalSoundSystem {
public:
    bool QueryInterface(uint32_t, void **) override { Unexpected("QueryInterface of the external system"); }
    uint32_t AddRef() override { return uint32_t(++refs); }
    uint32_t Release() override { return uint32_t(--refs); }
    bool StartSound(void *owner, const char *name, uint64_t id, cFreshCell *cell, bool relative, bool looping, float fadeIn) override
    {
        Log(0x7000, {P(owner), Hash(name), uint32_t(id), uint32_t(id >> 32), CellId(cell), relative, looping, Bits(fadeIn)});
        return starts;
    }
    bool StopSound(void *owner, cFreshCell *cell, float fadeOut) override
    {
        Log(0x7010, {P(owner), CellId(cell), Bits(fadeOut)});
        return true;
    }
    bool SetSoundPosition(void *owner, cFreshCell *cell, float x, float y, float z) override
    {
        Log(0x7020, {P(owner), CellId(cell), Bits(x), Bits(y), Bits(z)});
        return true;
    }
    bool SetSoundVolume(void *owner, cFreshCell *cell, float volume) override
    {
        Log(0x7030, {P(owner), CellId(cell), Bits(volume)});
        return true;
    }
    bool SetSoundPitch(void *owner, cFreshCell *cell, float ratio) override
    {
        Log(0x7040, {P(owner), CellId(cell), Bits(ratio)});
        return true;
    }
    bool SetSoundDistances(void *owner, cFreshCell *cell, float minimum, float maximum) override
    {
        Log(0x7050, {P(owner), CellId(cell), Bits(minimum), Bits(maximum)});
        return true;
    }
    bool IsSoundPlaying(void *owner, cFreshCell *cell) override
    {
        Log(0x7060, {P(owner), CellId(cell)});
        return !Chance(3);
    }
    int32_t refs = 100;
    bool starts = true;
};
inline External gExternal[2];
inline uint32_t ExternalId(const void *system)
{
    return !system ? 0 : system == &gExternal[0] ? 1 : system == &gExternal[1] ? 2 : 0xbade;
}

// ---- the settings around both sides ----

inline void *__cdecl GameNew(size_t size)
{
    void *const block = ::operator new(size);
    std::memset(block, 0, size); // the words the constructors leave: ours clear them
    return block;
}
inline void __cdecl GameDelete(void *block) { ::operator delete(block); }
inline void __cdecl GameDeleteSized(void *block, size_t) { ::operator delete(block); }
inline int __cdecl StandRand() { return std::rand(); }
inline int32_t __cdecl StandCounter(uint64_t *out)
{
    *out = gWorld.now;
    return 1;
}
inline void StandCounterOurs(uint64_t *out) { *out = gWorld.now; }
constexpr uint32_t kClockSeed = 0x5eed1234; // what "seed from the clock" gives
inline void __fastcall StandSeed(cRZRandom *random, void *, uint32_t seed)
{
    if (seed == UINT32_MAX) seed = kClockSeed;
    random->mIntegerSeed = seed;
    random->mRealSeed = int32_t(seed);
}
inline uint32_t StandClockSeed(int, uint32_t) { return kClockSeed; }

inline cRZCriticalSection *PlayersLock() { return GameAddress<cRZCriticalSection>(0x10fab88); }
inline int32_t gOtherLocks; // the timers' lock: nobody else holds it
inline int32_t __fastcall StandLock(cRZCriticalSection *lock, void *)
{
    if (lock != PlayersLock()) return ++gOtherLocks;
    Log(0xa000, {uint32_t(gWorld.lockDepth)});
    return ++gWorld.lockDepth;
}
inline int32_t __fastcall StandUnlock(cRZCriticalSection *lock, void *)
{
    if (lock != PlayersLock()) return --gOtherLocks;
    Log(0xa010, {uint32_t(gWorld.lockDepth)});
    return --gWorld.lockDepth;
}
inline int32_t __fastcall StandIsLocked(cRZCriticalSection *lock, void *)
{
    if (lock != PlayersLock()) return gOtherLocks;
    return gWorld.lockHeld ? 1 : gWorld.lockDepth;
}

template <class T> struct Cell {
    T *at;
    T saved;
    explicit Cell(uint32_t rva) : at(GameAddress<T>(rva)), saved(*at) {}
    ~Cell() { *at = saved; }
    Cell(const Cell &) = delete;
    Cell &operator=(const Cell &) = delete;
};
template <unsigned N> struct WordBlock {
    uint32_t word[N];
};

struct Environment {
    Cell<void *> framework{0x10c9378}, system{0x10f51b4}, manager{0x10f51b8};
    Cell<void *const *> director{0x10c9390};
    Cell<int> directorGuard{0x10c93f4};
    Cell<WordBlock<14>> statics{0x10fab78}; // the engine's: 0x10fab78 .. 0x10fabaf
    Cell<WordBlock<4>> timerStatics{cRZCallbackTimer::kLiveSetRva};
    Cell<Face> timerThread{cRZCallbackTimer::kDefaultServiceRva}; // the timers' own thread, as the framework has none
    Cell<WordBlock<7>> scales{cRZStopwatch::kOverheadRva};
    // cRZFileName completes a name with the current directory: the real, read-only functions.
    Cell<void *> currentDirectory{impfx::FindImport("GetCurrentDirectoryW")}, driveType{impfx::FindImport("GetDriveTypeW")},
        fullPath{impfx::FindImport("GetFullPathNameW")};
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&GameNew)}, gameDelete{0x82540f, shape::CodeOf(&GameDelete)},
        gameDeleteSized{0x824624, shape::CodeOf(&GameDeleteSized)}, gameRand{0x83c90a, shape::CodeOf(&StandRand)},
        counter{0x1c95c4, shape::CodeOf(&StandCounter)}, gameSeed{0x1b8ecb, shape::CodeOf(&StandSeed)},
        ourSeed{shape::MemberCode(&cRZRandom::Seed), shape::CodeOf(&StandSeed)};
    shape::CodePatch lock{shape::OurVirtualBody<cRZCriticalSection>(&cRZCriticalSection::Lock), shape::CodeOf(&StandLock)},
        unlock{shape::OurVirtualBody<cRZCriticalSection>(&cRZCriticalSection::Unlock), shape::CodeOf(&StandUnlock)},
        isLocked{shape::OurVirtualBody<cRZCriticalSection>(&cRZCriticalSection::IsLocked), shape::CodeOf(&StandIsLocked)},
        // The image's, which it also calls directly (0xb114ad, 0xb114bb, 0xb10eaf).
        gameLock{0x1af6ce, shape::CodeOf(&StandLock)}, gameUnlock{0x1af715, shape::CodeOf(&StandUnlock)},
        gameIsLocked{0x1af6c7, shape::CodeOf(&StandIsLocked)};
    cRZStopwatch::CounterFn savedCounter = cRZStopwatch::sPerformanceCounterOverride;
    uint32_t (*savedClockSeed)(int, uint32_t) = gRZRandomClockSeedOverride;

    explicit Environment(difftest::Context &ctx)
    {
        gContext = &ctx;
        for (const auto &[object, table] : kObjects) object->face = {table->slot, object};
        *director.at = kDirectorTable.slot;
        *directorGuard.at = INT_MIN;
        *timerThread.at = gTimers.face;
        *currentDirectory.at = reinterpret_cast<void *>(&::GetCurrentDirectoryW);
        *driveType.at = reinterpret_cast<void *>(&::GetDriveTypeW);
        *fullPath.at = reinterpret_cast<void *>(&::GetFullPathNameW);
        *scales.at = {0, 0, 0x3f800000, 0x3f800000, 0x3f800000, 0x3f800000, 0x3f800000};
        cRZStopwatch::sPerformanceCounterOverride = &StandCounterOurs;
        gRZRandomClockSeedOverride = &StandClockSeed;
        new (GameAddress<void>(cRZCallbackTimer::kLiveSetRva)) std::set<const cRZCallbackTimer *>();
        new (GameAddress<void>(cRZCallbackTimer::kLiveLockRva)) cRZCriticalSection();
        new (PlayersLock()) cRZCriticalSection();
    }
    ~Environment()
    {
        PlayersLock()->cRZCriticalSection::~cRZCriticalSection();
        GameAddress<cRZCriticalSection>(cRZCallbackTimer::kLiveLockRva)->cRZCriticalSection::~cRZCriticalSection();
        std::destroy_at(GameAddress<std::set<const cRZCallbackTimer *>>(cRZCallbackTimer::kLiveSetRva));
        cRZStopwatch::sPerformanceCounterOverride = savedCounter;
        gRZRandomClockSeedOverride = savedClockSeed;
        gSounds.clear();
    }
    Environment(const Environment &) = delete;
    Environment &operator=(const Environment &) = delete;

    // The same start for each side of a case.
    void Begin(bool ours, uint32_t seed)
    {
        gWorld = World{};
        gWorld.ours = ours;
        gWorld.rng.seed(seed * 2654435761u + 7);
        gWorld.now = 1000 + seed;
        std::srand(seed);
        for (const auto &[object, table] : kObjects) object->refs = 100;
        for (External &e : gExternal) e.refs = 100, e.starts = true;
        gSounds.clear();
        gLog.clear();
        gPending = {};
        gTimerId = 0;
        gOtherLocks = 0;
        gMadePlayers.clear();
        gPlayerSeed = seed;
        gClassAnswer = kPlayer;
        *framework.at = &gFramework.face;
        *system.at = seed % 3 ? &gSystem.face : nullptr;
        *manager.at = seed % 3 ? &gManager.face : nullptr;
        std::memset(GameAddress<void>(0x10fab78), 0, 0x10); // all but the lock, which stays built
        std::memset(GameAddress<void>(0x10fab90), 0, 0x1c);
        *GameAddress<int>(0x10fabac) = INT_MIN; // the static local 0x10faba8 is built already
    }
};

// ---- files ----

// The game fills these cells with its wide file functions when it starts; the sandbox's do the same here.
struct WideFileFunctions {
    static constexpr const char *kNames[] = {"CreateFileW",    "CopyFileW",   "MoveFileExW",
                                             "FindFirstFileW", "DeleteFileW", "GetFileAttributesW"};
    Cell<WordBlock<6>> cells{0x10cb5e0};
    WideFileFunctions()
    {
        for (int i = 0; i < 6; ++i) cells.at->word[i] = P(difftest::SandboxFunction(kNames[i]));
    }
};
// Writes a file in the sandbox and answers its path.
inline std::string SandboxFile(const char *name, const std::string &text)
{
    const std::wstring wide = difftest::SandboxPath(std::wstring(name, name + std::strlen(name)));
    std::ofstream(wide, std::ios::binary) << text;
    std::string path;
    for (wchar_t c : wide) path += char(c);
    return path;
}

// ---- scores ----

// A score's text. The cells' names are all different.
struct ScoreText {
    int version = 7, rows = 3, columns = 3;
    int volume = 0x400, wholeWindows = 1, intensityVoices = 2, maxVoices = 4, tempo = 120, beatsPerBar = 8, columnRadius = 1,
        rowRadius = 1, columnVoices = 1, rowVoices = 1;
    std::string cells;
    std::string Text() const
    {
        const int settings[] = {volume,      wholeWindows, intensityVoices, maxVoices, rows, columns,      tempo,
                                beatsPerBar, columnRadius, rowRadius,       5,         6,    columnVoices, rowVoices};
        std::string text = "version " + std::to_string(version) + "\nsettings\n";
        for (int value : settings) text += "\t" + std::to_string(value);
        return text + "\ncells\n" + cells;
    }
};
inline int Draw(std::mt19937 &rng, int low, int high) { return low + int(rng() % uint32_t(high - low + 1)); }

// With `gaps` some places have no cell; else the cells may name each other as conflicts.
inline std::string CellLine(std::mt19937 &rng, int version, int number, int rows, int columns, bool gaps, bool conflicts)
{
    static const char *const kNone[] = {"NONE", "none", "None"}; // a place without a cell keeps its line
    static const int kGroups[] = {0, 0, 1, 2, 31};
    static const int kFades[] = {0, 0, 1, 500, 2000};
    const bool none = rng() % 6 == 0 && gaps, centre = rng() % 2 == 0;
    int lowest = 0, highest = 0;
    if (rng() % 2) // the draw reaches from 2 * lowest - highest to highest: an octave at most
        do lowest = Draw(rng, -12, 12), highest = Draw(rng, -12, 12);
        while (lowest <= highest && 2 * lowest - highest < -12);
    std::string line;
    const auto add = [&line](int value) { line += "\t" + std::to_string(value); };
    add(Draw(rng, 0, 0x400));
    add(int(rng() % 3));
    add(centre ? 0x200 : Draw(rng, 0, 0x400));
    add(rng() % 2 ? 0x200 : Draw(rng, 0, 0x400));
    add(int(rng() % 3));
    add(kFades[rng() % 5]);
    add(kFades[rng() % 5]);
    add(Draw(rng, 0, 9));
    add(int(rng() % 3));
    add(Draw(rng, 1, 5));
    add(int(rng() % 3));
    add(Draw(rng, 0, 9));
    add(rng() % 3 ? Draw(rng, 1, 18) : Draw(rng, -1, 21));
    add(lowest);
    add(highest);
    add(int(rng() % 3));
    add(kGroups[rng() % 5]);
    if (version == 7) add(int(rng() % 3));
    char name[64];
    switch (rng() % 5) {
    case 0: std::snprintf(name, sizeof name, "sound_%08X.wav", unsigned(rng())); break;
    case 1: std::snprintf(name, sizeof name, "%08x", unsigned(rng())); break;
    case 2: std::snprintf(name, sizeof name, "dir/part_%d.xa", number); break;
    case 3: std::snprintf(name, sizeof name, "x%08X.wav", unsigned(rng())); break;
    default: std::snprintf(name, sizeof name, "tune_%d", number); break;
    }
    line += "\t";
    line += none ? kNone[rng() % 3] : name;
    if (conflicts && rng() % 3 == 0)
        for (int i = Draw(rng, 1, 3); i > 0; --i) {
            line += rng() % 4 ? "\t" : "";
            line += "(" + std::to_string(Draw(rng, 0, columns)) + "," + std::to_string(Draw(rng, 0, rows)) + ")";
        }
    return line;
}
inline ScoreText RandomScore(std::mt19937 &rng, bool gaps, bool conflicts)
{
    ScoreText s;
    s.version = Draw(rng, 5, 7);
    s.rows = Draw(rng, 1, 6);
    s.columns = Draw(rng, 1, 6);
    s.volume = rng() % 3 ? 0x400 : Draw(rng, 0, 0x400);
    s.wholeWindows = rng() % 3 != 0;
    s.intensityVoices = Draw(rng, 0, 6);
    s.maxVoices = Draw(rng, 0, 9);
    s.tempo = rng() % 12 ? Draw(rng, 40, 400) : 0;
    s.beatsPerBar = rng() % 4 ? 8 : Draw(rng, 1, 9);
    s.columnRadius = Draw(rng, 0, 3);
    s.rowRadius = Draw(rng, 0, 3);
    s.columnVoices = Draw(rng, 0, 4);
    s.rowVoices = Draw(rng, 0, 4);
    for (int i = 0; i < s.rows * s.columns; ++i)
        s.cells += CellLine(rng, s.version, i, s.rows, s.columns, gaps, conflicts) + (rng() % 3 ? "\n" : "\r\n");
    return s;
}

// An open file with a text.
struct FileFake : Object {
    std::string text;
};
inline uint32_t __fastcall FileLength(Face *face, void *) { return uint32_t(static_cast<FileFake *>(face->owner)->text.size()); }
inline uint32_t __fastcall FileRead(Face *face, void *, char *out, uint32_t length)
{
    Log(0xb000, {length});
    std::memcpy(out, static_cast<FileFake *>(face->owner)->text.data(), length);
    return Bool(true);
}
inline uint32_t __fastcall FileClose(Face *, void *)
{
    Log(0xb010, {});
    return Bool(true);
}
inline const Table kFileTable{S(5, &FileClose), S(7, &FileLength), S(14, &FileRead)};

inline bool LoadText(cFreshScore *score, const std::string &text)
{
    FileFake file;
    file.refs = 1;
    file.text = text;
    file.face = {kFileTable.slot, &file};
    auto *const face = reinterpret_cast<cIGZFile *>(&file.face);
    return gWorld.ours ? score->Load(face) : gContext->Original<bool(__thiscall *)(cFreshScore *, cIGZFile *)>(0xb0e63e)(score, face);
}

// A score with the text loaded into it.
inline cFreshScore *LoadedScore(const std::string &text)
{
    cFreshScore *const score = NewScore();
    LoadText(score, text);
    gLog.clear();
    return score;
}

} // namespace freshfx
