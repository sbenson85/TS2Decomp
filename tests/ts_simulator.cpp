// Differential tests of cTSSimulator (lane 261218p; src/ts/cTSSimulator.h).
//
// Both sides build the simulator through their factory (the image's 0x480870, our cTSSimulator::Create) against the
// same fakes, then call it through its vtables: everything it asks of the services, every message it sends, every
// delete, and the whole object after each call are compared. The expense reports are each side's own objects
// (0x499870 vs cTSExpenseReport::Create, vtable word checked by pair; cheat factories stood in). Narrowing (what the
// game never does, so the test does not either; see notes/feedback/261218p.md): the settings service, route manager, object table, sim service, current lot and the
// neighbourhood sub-info always exist; categories are below 10; global indices are 0..59; GetPastExpenses asks for at
// most six days ago; the random seed is never 0xffffffff; bool and int16 results compare their low byte / half;
// nothing but Release follows Shutdown; the animation timer's rate is never 0; the frame stopwatch moves on per
// ended tick, not per read; deleted sizes and the report vector's capacity are not compared.
#include "code_patch.h"
#include "difftest.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "rz/cRZMessage2Standard.h"
#include "rz/cRZRandom.h"
#include "rz/cRZStopwatch.h"
#include "sg/cICustomAnimTimer2.h"
#include "gz/cIGZPropertySet.h"
#include "ts/PersistKey.h"
#include "ts/cAgeSimsCheat.h"
#include "ts/cFBACheat.h"
#include "ts/cTSObject.h"
#include "ts/cTSSimulator.h"

#include "hook/hooks.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <random>
#include <string>
#include <utility>
#include <vector>

extern "C" const uint8_t ts2_cTSSimulator_target_vftable;
extern "C" const uint8_t ts2_cTSSimulator_sim_vftable;
extern "C" const uint8_t ts2_cTSSimulator_overlay_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSSimulator_target_vftable=??_7cTSSimulator@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSSimulator_sim_vftable=??_7cTSSimulator@@6BcITSSimulator@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSSimulator_overlay_vftable=??_7OverlayCallback@cTSSimulator@@6B@")

namespace {

using namespace svcfx;

const vtpair::Entry kSimulatorPairs[] = {
    {"cTSSimulator(cIGZMessageTarget2)", 0xdca984u, []() -> const void * { return &ts2_cTSSimulator_target_vftable; }},
    {"cTSSimulator(cITSSimulator)", 0xdca99cu, []() -> const void * { return &ts2_cTSSimulator_sim_vftable; }},
    {"cTSSimulator::OverlayCallback", 0xdca970u, []() -> const void * { return &ts2_cTSSimulator_overlay_vftable; }},
};
REGISTER_VT_PAIRS(kSimulatorPairs);

enum : uint32_t {
    evOp = 0x70,
    evDelete = 0x71,
    evWatch = 0x72,  // the frame stopwatch's stand-ins
    evClock = 0x73,  // the animation timer
    evObject = 0x74, // a sim object's slot
    evSteam = 0x75,  // the overlay callback's register / unregister imports
    evCheat = 0x76,  // a cheat factory
    evSim = 0x77,    // the simulator's dump
};

// The fakes (svcfx::F(i)).
enum : unsigned {
    kFwk,
    kApp,
    kGsc,
    kLot,
    kNhood, // also the lot's persist resource
    kContext,
    kBiz,
    kObjects,
    kRoute,
    kFamily,
    kWants,
    kCatalog,
    kSim,
    kTuning,
    kState,
    kLang,
    kCommon,
    kStream,
    kSpare, // the cheat system, an out report, the business day's report, a non-message
    kCmd,
    kServer2,
    kOldServer,
    kTree, // an object's tree sim and edith object
    kSettings,
};

int gSide;
std::mt19937 gRng;
uint32_t R(uint32_t n) { return gRng() % n; }
template <class T, size_t N> const T &Pick(const T (&a)[N]) { return a[R(N)]; }
bool Coin() { return R(2) != 0; }
shape::DeleteRecorder *gDeletes;

template <class Fn> Fn Image(uint32_t rva) { return reinterpret_cast<Fn>(GameAddress<void>(rva)); }
inline void *__cdecl GameNew(size_t n) { return ::operator new(n); }
template <class> using U = uint32_t;
template <class... A> uint32_t Call(const void *obj, unsigned slot, A... a)
{
    void *const *vt = *static_cast<void *const *const *>(obj);
    return reinterpret_cast<uint32_t(__thiscall *)(const void *, U<A>...)>(vt[slot])(obj, uint32_t(a)...);
}

uint32_t Hash(const char *text)
{
    uint32_t h = 0x811c9dc5;
    for (; text && *text; ++text) h = (h ^ uint8_t(*text)) * 0x01000193;
    return h;
}
uint32_t KeyHash(uint32_t key) { return Hash(reinterpret_cast<const GZServiceString *>(uintptr_t(key))->c_str()); }
uint32_t Bits(float f)
{
    uint32_t w;
    std::memcpy(&w, &f, 4);
    return w;
}

// ---- per-run state -------------------------------------------------------------------------------------------------

void *gGlobalSim;      // the app's GetSimulator answer
void *gTickSim;        // a simulator an object may set the game speed of mid-tick (the frame loop only)
bool gTimerOn;         // the state service has an animation timer
bool gSteamFlag;       // the register import marks the callback registered
uint32_t gObjectCount; // the object table's highest index
uint32_t gSwitches;    // the command-line switches present (bit per kSwitchNames entry)
uint32_t gElapsedStep; // what each ended tick adds to the frame stopwatch
uint32_t gElapsed;
void DrawServices();
bool gHasWants, gHasNhood, gHasContext, gHasTuning; // the services that may be missing (asked more than once a call)
bool gReading; // the stream fake reads (Read) rather than writes
uint32_t gU32Reads;
uint32_t gVersion;

const char *const kSwitchNames[] = {"demo",       "noVisitors",      "noStrays",      "noNPCs",
                                    "edithDebug", "personalitydemo", "nolottutorial", "nofreewill",
                                    "fullObjectErrors"};

cRZRandom gRandom;
BusinessDay gDay;
uint8_t gCheatA[16], gCheatB[16];
uint8_t gOverlayParam[4];

// ---- the animation timer -------------------------------------------------------------------------------------------

class FakeClock : public virtual nTSSG::cICustomAnimTimer2 {
public:
    bool running = false;
    float rate = 1.0f;
    int32_t ticks = 0;
    int32_t maxDelta = 0;

    static void Log(uint32_t what)
    {
        Ev(evClock);
        Ev(what);
    }
    bool QueryInterface(uint32_t, void **) override { return Log(0x100), false; }
    uint32_t AddRef() override { return Log(0x101), 1; }
    uint32_t Release() override { return Log(0x102), 1; }
    void Start() override { Log(0), running = true; }
    void Stop() override { Log(1), running = false; }
    void Reset(int32_t t) override { Log(2), Ev(uint32_t(t)); }
    void SetRate(float r) override
    {
        Log(3);
        Ev(Bits(r));
        rate = r;
    }
    int32_t Update() override
    {
        Log(4);
        static const int32_t kSteps[] = {0, 10, 42, 100, 500, 30000}; // 30000: past the 125-tick cap
        ticks += R(4) ? Pick(kSteps) : int32_t(20500 + R(1500)); // now and then about 126 ticks owed (one past the cap)
        return ticks;
    }
    void AddListener(void *) override { Log(5); }
    void RemoveListenerAt(int32_t) override { Log(6); }
    void AddCallback(void *) override { Log(7); }
    void RemoveCallbackAt(int32_t) override { Log(8); }
    bool IsRunning() override { return Log(9), running; }
    float GetRate() override { return Log(10), rate; }
    int32_t GetTicks() override { return Log(11), ticks; }
    uint32_t GetTime() override { return Log(12), 0u; }
    void *GetListener(int32_t) override { return Log(13), nullptr; }
    int32_t FindListener(void *) override { return Log(14), -1; }
    int32_t ListenerCount() override { return Log(15), 0; }
    void *GetCallback(uint32_t) override { return Log(16), nullptr; }
    int32_t FindCallback(void *) override { return Log(17), -1; }
    uint32_t CallbackCount() override { return Log(18), 0u; }
    void SetMaxStep(int32_t step) override { Log(0x20), Ev(uint32_t(step)); }
    void SetMaxDelta(int32_t delta) override { Log(0x21), Ev(uint32_t(delta)); }
    void SetClamp(uint8_t clamp) override { Log(0x22), Ev(clamp); }
    void SetOverrideTime(uint32_t time) override { Log(0x23), Ev(time); }
    int32_t GetTotal() override { return Log(0x24), 0; }
    int32_t GetCarry() override { return Log(0x25), 0; }
    int32_t GetMaxStep() override { return Log(0x26), 0; }
    int32_t GetMaxDelta() override { return Log(0x27), maxDelta; }
};
FakeClock gClock;

// ---- the sim objects (cTSObject: slots past the fakes' 96) ---------------------------------------------------------

// The object's tree sim face sits at +4, as in cTSObject, so our real slot 236 body can run on it (the composed test).
struct SimObject {
    void **vt;
    void **treeFace;
    uint32_t index;
};
constexpr unsigned kObjectSlots = 320;
void *gObjectVt[kObjectSlots];
SimObject gObjects[6];

template <unsigned S> void __fastcall ObjectTrap(SimObject *, void *)
{
    std::fprintf(stderr, "ts_simulator: sim object slot %u is not stubbed\n", S);
    std::abort();
}
template <size_t... S> void FillObjectVt(std::index_sequence<S...>)
{
    ((gObjectVt[S] = reinterpret_cast<void *>(&ObjectTrap<unsigned(S)>)), ...);
}
bool gComposed = false; // slot 236 is our real cTSObject body (the composed test, below)
void WatchObject(const SimObject *o);
void ObjectEv(const SimObject *o, uint32_t slot)
{
    if (gComposed) WatchObject(o);
    Ev(evObject);
    Ev(o->index);
    Ev(slot);
}
void *__fastcall ObjectTree(SimObject *o, void *) { return ObjectEv(o, 6), &F(kTree); }
void *__fastcall ObjectEdith(SimObject *o, void *) { return ObjectEv(o, 7), &F(kTree); }
int32_t __fastcall ObjectAttribute(SimObject *o, void *, uint32_t index)
{
    ObjectEv(o, 13);
    Ev(index);
    if (index == 0x38) return R(3) == 0 ? int32_t(1 + R(7)) : int32_t(8 * R(3)); // asleep when & 7
    return int32_t(R(5));
}
uint32_t __fastcall ObjectTestFlags(SimObject *o, void *, uint32_t mask)
{
    ObjectEv(o, 25);
    Ev(mask);
    return R(6) == 0;
}
uint32_t __fastcall ObjectWalkPending(SimObject *o, void *) { return ObjectEv(o, 235), uint32_t(Coin()); }
uint32_t __fastcall ObjectRunTick(SimObject *o, void *, uint32_t ticks, uint32_t simulate, uint32_t animate)
{
    ObjectEv(o, 236);
    Ev(ticks);
    Ev(simulate & 0xff);
    Ev(animate & 0xff);
    return R(10) != 0;
}
// The composed test: the objects' slot 236 is our cTSObject::RunToCompletion, which asks the tree face's slot 36. Its
// answer is recorded exactly as ObjectRunTick records, with a random high part and a low byte that is zero (not done) on
// about one call in four, and the pass is watched: after a false answer the simulator must ask no other object anything
// until the call ends, and after a true one it may move on.
void *gTreeFaceVt[37];
int32_t gStoppedAt = -1;      // the object whose run answered false in this call, or -1
int32_t gLastAnswered = -1;   // the object whose run answered true last in this call, or -1
uint32_t gOverruns = 0;       // other objects asked after a false answer
uint32_t gFalseAnswers = 0, gMovedOn = 0;
uint32_t __fastcall TreeFaceRunToCompletion(void **face, void *, uint32_t ticks, uint32_t simulate, uint32_t animate)
{
    auto *o = reinterpret_cast<SimObject *>(reinterpret_cast<uint8_t *>(face) - 4);
    ObjectEv(o, 236);
    Ev(ticks);
    Ev(simulate & 0xff);
    Ev(animate & 0xff);
    const bool done = R(4) != 0;
    if (done) gLastAnswered = int32_t(o->index);
    else gStoppedAt = int32_t(o->index), ++gFalseAnswers;
    return (uint32_t(gRng()) & 0xffffff00u) | (done ? 1u + R(255) : 0u);
}
void WatchObject(const SimObject *o)
{
    const auto index = int32_t(o->index);
    if (gStoppedAt >= 0 && index != gStoppedAt) ++gOverruns;
    if (gLastAnswered >= 0 && index != gLastAnswered) ++gMovedOn, gLastAnswered = -1;
}
void __fastcall ObjectCancel(SimObject *o, void *, uint32_t flag)
{
    ObjectEv(o, 237);
    Ev(flag & 0xff);
}
void __fastcall Object283(SimObject *o, void *) { ObjectEv(o, 283); }
void __fastcall Object304(SimObject *o, void *) { ObjectEv(o, 304); }

void SetupObjects()
{
    FillObjectVt(std::make_index_sequence<kObjectSlots>());
    gObjectVt[6] = reinterpret_cast<void *>(&ObjectTree);
    gObjectVt[7] = reinterpret_cast<void *>(&ObjectEdith);
    gObjectVt[13] = reinterpret_cast<void *>(&ObjectAttribute);
    gObjectVt[25] = reinterpret_cast<void *>(&ObjectTestFlags);
    gObjectVt[235] = reinterpret_cast<void *>(&ObjectWalkPending);
    gObjectVt[236] = gComposed ? reinterpret_cast<void *>(&cTSObjectAdapters::RunObjectToCompletion) : reinterpret_cast<void *>(&ObjectRunTick);
    gTreeFaceVt[36] = reinterpret_cast<void *>(&TreeFaceRunToCompletion);
    gObjectVt[237] = reinterpret_cast<void *>(&ObjectCancel);
    gObjectVt[283] = reinterpret_cast<void *>(&Object283);
    gObjectVt[304] = reinterpret_cast<void *>(&Object304);
    for (uint32_t i = 0; i < 6; ++i) gObjects[i] = {gObjectVt, gTreeFaceVt, i};
}

// ---- stand-ins ------------------------------------------------------------------------------------------------------

void __fastcall StandRestart(cRZStopwatch *, void *)
{
    Ev(evWatch);
    Ev(1);
    gElapsed = 0;
}
uint32_t __fastcall StandElapsed(const cRZStopwatch *, void *)
{
    return gElapsed; // time moves on per tick (TickEnded), not per read
}
void *__cdecl CheatA()
{
    Ev(evCheat);
    Ev(1);
    return gCheatA;
}
void *__cdecl CheatB()
{
    Ev(evCheat);
    Ev(2);
    return gCheatB;
}
void __cdecl SteamRegister(void *callback, int32_t id)
{
    Ev(evSteam);
    Ev(1);
    Ev(uint32_t(id));
    auto *words = static_cast<uint32_t *>(callback);
    if (gSteamFlag) words[1] |= 1;
    words[2] = uint32_t(id);
}
void __cdecl SteamUnregister(void *)
{
    Ev(evSteam);
    Ev(2);
}

// ---- fake customs ---------------------------------------------------------------------------------------------------

uint32_t GetSystemService(Obj *, uint32_t *a) // framework slot 5: (clsid, iid, void **out)
{
    auto *out = static_cast<void **>(reinterpret_cast<void *>(uintptr_t(a[2])));
    Obj *answer = nullptr;
    if (a[0] == 0xac1887e && a[1] == 0x4bb0d269)
        answer = &F(kSettings);
    else if (a[0] == 0x04fa845b)
        answer = &F(kServer2);
    else if (a[0] == 0x2a4915ea && Coin())
        answer = &F(kSpare);
    *out = answer;
    if (answer) ++answer->refs;
    return answer != nullptr;
}
uint32_t LowByte(Obj *, uint32_t *a) { return Ev(a[0] & 0xff), 0; }
uint32_t GlobalSim(Obj *, uint32_t *) { return P(gGlobalSim); }
uint32_t MaybeWants(Obj *, uint32_t *) { return gHasWants ? P(&F(kWants)) : 0; }
uint32_t TestingCheats(Obj *, uint32_t *) { return R(3) != 0; }
uint32_t MaybeNhood(Obj *, uint32_t *) { return gHasNhood ? P(&F(kNhood)) : 0; }
uint32_t Transition(Obj *, uint32_t *a) // GSC slot 28: the 0x14-byte transition info
{
    auto *bytes = reinterpret_cast<uint8_t *>(uintptr_t(a[0]));
    for (int i = 0; i < 0x14; ++i) bytes[i] = uint8_t(R(256));
    bytes[1] = uint8_t(R(3) == 0);
    return 0;
}
uint32_t MaybeContext(Obj *, uint32_t *) { return gHasContext ? P(&F(kContext)) : 0; }
uint32_t LotNumber(Obj *, uint32_t *) { return Coin() ? 3u : 7u; }
uint32_t LotType(Obj *, uint32_t *) { return R(4); }
uint32_t NhoodKind(Obj *, uint32_t *) { return R(3) ? 2u : 1u; }
uint32_t GetResource(Obj *, uint32_t *a) // context slot 3: (const PersistKey *, iid, void **out)
{
    const auto *key = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    for (int i = 0; i < 4; ++i) Ev(key[i]);
    auto *out = static_cast<void **>(reinterpret_cast<void *>(uintptr_t(a[2])));
    Ev(*out != nullptr);
    Obj *answer = R(4) ? &F(kBiz) : nullptr;
    *out = answer;
    if (answer) ++answer->refs;
    return answer != nullptr;
}
uint32_t CurrentDay(Obj *, uint32_t *)
{
    if (R(5) == 0) return 0;
    gDay.mReport = R(4) ? reinterpret_cast<cITSExpenseReport *>(&F(kSpare)) : nullptr;
    return P(&gDay);
}
uint32_t NoInterface(Obj *, uint32_t *) { return 0; } // spare slot 0: QueryInterface (the out pointer not logged)
uint32_t FindObject(Obj *, uint32_t *a) { return a[0] < 6 && R(8) ? P(&gObjects[a[0]]) : 0; }
uint32_t TickEnded(Obj *, uint32_t *a)
{
    gElapsed += gElapsedStep;
    Ev(a[0] & 0xff);
    // Now and then the object sets the game speed (as a speed-setting object or cheat does), mid-frame.
    if (gTickSim && R(16) == 0) Call(gTickSim, 20, uint32_t(1 + R(4)), 0u);
    return uint32_t(R(4) == 0);
}
uint32_t AnyoneAwake(Obj *, uint32_t *) { return R(4) != 0; }
uint32_t ObjectCount(Obj *, uint32_t *) { return gObjectCount; }
uint32_t PendingResets(Obj *, uint32_t *) { return R(3) ? 0u : 1 + R(2); }
uint32_t TestFlag(Obj *, uint32_t *a) { return a[1] == 4 ? R(5) == 0 : R(4) != 0; }
uint32_t SimRandom(Obj *, uint32_t *) { return P(&gRandom); }
uint32_t MaybeTuning(Obj *, uint32_t *) { return gHasTuning ? P(&F(kTuning)) : 0; }
uint32_t TuningFloat(Obj *, uint32_t *a) // tuning slot 5: (id, float *inOut)
{
    auto *value = reinterpret_cast<float *>(uintptr_t(a[1]));
    Ev(Bits(*value));
    static const float kScales[] = {1.0f, 1.5f, 0.75f};
    *value = Pick(kScales);
    return 1;
}
uint32_t Timer(Obj *, uint32_t *)
{
    return gTimerOn ? P(static_cast<nTSSG::cICustomAnimTimer2 *>(&gClock)) : 0;
}
uint32_t SmallNumber(Obj *, uint32_t *) { return R(5); }
uint32_t ErrorCode(Obj *, uint32_t *) { return R(6) == 0 ? 1 + R(3) : 0; }
const char *StringText(uint32_t string)
{
    return reinterpret_cast<const char *>(uintptr_t(Call(reinterpret_cast<void *>(uintptr_t(string)), 5)));
}
uint32_t SwitchPresent(const char *name)
{
    for (uint32_t i = 0; i < std::size(kSwitchNames); ++i)
        if (std::strcmp(name, kSwitchNames[i]) == 0) return gSwitches >> i & 1;
    return 0;
}
uint32_t IsSwitch(Obj *, uint32_t *a) // command line slot 9: (const cIGZString &)
{
    const char *name = StringText(a[0]);
    Ev(Hash(name));
    return SwitchPresent(name);
}
uint32_t IsSwitchValue(Obj *, uint32_t *a) // command line slot 8: (const cIGZString &, cIGZString &value, bool)
{
    const char *name = StringText(a[0]);
    Ev(Hash(name));
    Ev(a[2] & 0xff);
    const uint32_t present = SwitchPresent(name);
    if (present) {
        static const char *const kValues[] = {"off", "OFF", "on", ""};
        const char *value = Pick(kValues);
        Call(reinterpret_cast<void *>(uintptr_t(a[1])), 4, P(value), uint32_t(std::strlen(value)));
    }
    return present;
}
uint32_t SetProperty(Obj *, uint32_t *a) // settings slot 3: (key, cIGZAny *)
{
    const uint32_t key = KeyHash(a[0]);
    Ev(key);
    const auto *value = reinterpret_cast<const uint8_t *>(uintptr_t(a[1]));
    uint32_t word;
    std::memcpy(&word, value + 4, 4);
    Ev(key == Hash("animationBackgroundLoad") ? value[4] : word);
    return 1;
}
uint32_t GetPropertyValue(Obj *, uint32_t *a) // settings slot 9: (key, cIGZAny *out)
{
    Ev(KeyHash(a[0]));
    auto *value = reinterpret_cast<uint8_t *>(uintptr_t(a[1]));
    uint32_t word;
    std::memcpy(&word, value + 4, 4);
    Ev(word);
    if (R(4) == 0) return 0;
    static const uint32_t kValues[] = {0, 1, 3, 0x10, 0xffff, 0x12345};
    word = Pick(kValues);
    std::memcpy(value + 4, &word, 4);
    return 1;
}
uint32_t PostOld(Obj *, uint32_t *a) // the old message server's slot 4: (cGZMessage *, bool)
{
    const auto *words = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    Ev(words[0]);
    Ev(words[1]);
    Ev(a[1] & 0xff);
    return 1;
}
float __fastcall ValueScale(Obj *self, void *) // catalog slot 79
{
    Ev(evCall);
    Ev(self->id);
    Ev(79);
    static const float kScales[] = {0.5f, 1.0f, 1.25f};
    return Pick(kScales);
}
float __fastcall RateForSpeed(Obj *self, void *, int32_t speed) // state service slot 73
{
    Ev(evCall);
    Ev(self->id);
    Ev(73);
    Ev(uint32_t(speed));
    static const float kRates[] = {0.5f, 1.0f, 2.0f, 3.0f};
    return kRates[uint32_t(speed) % 4];
}

// The stream (Write logs, Read reads a drawn tape).
uint32_t StreamU32(Obj *, uint32_t *a)
{
    if (!gReading) return Ev(a[0]), 1;
    static const uint32_t kWords[] = {0, 1, 0x53494d49, 0x12345678, 0x7fffffff, 0xfffffffe};
    const uint32_t v = gU32Reads++ == 1 ? gVersion : Pick(kWords);
    *reinterpret_cast<uint32_t *>(uintptr_t(a[0])) = v;
    return 1;
}
uint32_t StreamS16(Obj *, uint32_t *a)
{
    if (!gReading) return Ev(a[0] & 0xffff), 1;
    static const int16_t kValues[] = {0, 1, 2, 3, 4, 5, 6, 23, 30, 59, -1, 1997, 0x7fff};
    *reinterpret_cast<int16_t *>(uintptr_t(a[0])) = Pick(kValues);
    return 1;
}
uint32_t StreamS32(Obj *, uint32_t *a)
{
    if (!gReading) return Ev(a[0]), 1;
    static const int32_t kValues[] = {0, 1, 2, -1, 7, 1000, 123456, -5000};
    *reinterpret_cast<int32_t *>(uintptr_t(a[0])) = Pick(kValues);
    return 1;
}
uint32_t StreamMetadata(Obj *, uint32_t *a) // slot 19: (cRZVariant *)
{
    const auto *v = reinterpret_cast<const uint8_t *>(uintptr_t(a[0]));
    uint32_t value, count;
    uint16_t refs, type;
    std::memcpy(&value, v + 4, 4);
    std::memcpy(&refs, v + 0xc, 2);
    std::memcpy(&type, v + 0xe, 2);
    std::memcpy(&count, v + 0x10, 4);
    for (uint32_t w : {value, uint32_t(refs), uint32_t(type), count}) Ev(w);
    return 1;
}
uint32_t StreamError(Obj *, uint32_t *) { return R(5) == 0; }

void SetupFakes()
{
    F(kFwk).Set(5, "ddx", 0, &GetSystemService);
    F(kFwk).Set(21, "", &F(kCmd));
    F(kApp).Set(3, "", 0, &GlobalSim);
    F(kApp).Set(4, "", 0, &MaybeWants);
    F(kApp).Set(7, "");
    F(kApp).Set(9, "", &F(kFamily));
    F(kApp).Set(16, "", &F(kCatalog));
    F(kApp).Set(18, "", &F(kRoute));
    F(kApp).Set(23, "", &F(kGsc));
    F(kApp).Set(26, "", &F(kObjects));
    F(kApp).Set(31, "", 0, &TestingCheats);
    F(kGsc).Set(6, "", 0, &MaybeNhood);
    F(kGsc).Set(9, "", &F(kLot));
    F(kGsc).Set(10, "", &F(kLot));
    F(kGsc).Set(28, "x", 0, &Transition);
    F(kGsc).Set(34, "d", 0, &MaybeContext);
    F(kLot).Set(18, "", 0, &LotNumber);
    F(kLot).Set(25, "", &F(kNhood));
    F(kLot).Set(32, "", 0, &LotType);
    F(kNhood).Set(6, "", 0x777);
    F(kNhood).Set(18, "", 0, &NhoodKind);
    F(kContext).Set(3, "xdx", 0, &GetResource);
    F(kBiz).Set(18, "", 0, &CurrentDay);
    F(kBiz).Set(22, "");
    F(kObjects).Set(25, "x", 0, &TickEnded);
    F(kObjects).Set(26, "");
    F(kObjects).Set(27, "");
    F(kObjects).Set(28, "");
    F(kObjects).Set(29, "d", 0, &FindObject);
    F(kObjects).Set(35, "");
    F(kObjects).Set(36, "", 0, &AnyoneAwake);
    F(kObjects).Set(44, "", 0, &ObjectCount);
    F(kObjects).Set(71, "dd");
    F(kObjects).Set(73, "d", 0, &PendingResets);
    F(kObjects).Set(74, "ddd");
    F(kObjects).Set(75, "dd", 0, &TestFlag);
    F(kRoute).Set(5, "");
    F(kRoute).Set(6, "");
    F(kFamily).Set(9, "");
    F(kWants).Set(38, "");
    F(kCatalog).Set(79, "");
    F(kCatalog).table[79] = reinterpret_cast<void *>(&ValueScale);
    F(kSim).Set(9, "x", 0, &LowByte);
    F(kSim).Set(11, "x", 0, &LowByte);
    F(kSim).Set(19, "x", 0, &LowByte);
    F(kSim).Set(55, "", 0, &SimRandom);
    F(kSim).Set(64, "", 0, &MaybeTuning);
    F(kSim).Set(77, "x", 0, &LowByte);
    F(kTuning).Set(5, "dx", 0, &TuningFloat);
    F(kState).Set(52, "", 0, &Timer);
    F(kState).Set(73, "d");
    F(kState).table[73] = reinterpret_cast<void *>(&RateForSpeed);
    F(kLang).Set(7, "", 0, &SmallNumber);
    F(kCommon).Set(18, "", 0, &SmallNumber);
    F(kStream).Set(6, "x", 0, &StreamS16);
    F(kStream).Set(8, "x", 0, &StreamS32);
    F(kStream).Set(9, "x", 0, &StreamU32);
    F(kStream).Set(18, "", 0, &StreamError);
    F(kStream).Set(19, "x", 0, &StreamMetadata);
    F(kSpare).Set(0, "dx", 0, &NoInterface);
    F(kSpare).Set(3, "dd");
    F(kSpare).Set(4, "p");
    F(kSpare).Set(5, "dd");
    F(kSpare).Set(7, "p");
    F(kCmd).Set(8, "xxx", 0, &IsSwitchValue);
    F(kCmd).Set(9, "x", 0, &IsSwitch);
    UseAsMessageServer(F(kServer2));
    F(kServer2).Set(5, "pd", 1);
    F(kServer2).Set(6, "pd", 1);
    F(kOldServer).Set(4, "xx", 0, &PostOld);
    F(kTree).Set(11, "d");
    F(kTree).Set(17, "", 0, &ErrorCode);
    F(kSettings).Set(3, "xx", 0, &SetProperty);
    F(kSettings).Set(9, "xx", 0, &GetPropertyValue);
}

// The game's cells the simulator and its helpers read.
void Setup(Globals &g)
{
    SetupObjects();
    for (uint32_t id : {0x86u, 0x88u, 0x89u, 0x8du, 0xe2u, 0xd08962d0u}) DeclareMessage(id, "d---");
    gFrameworkIndex = kFwk;
    g.Set(0x10c9378, &F(kFwk));
    g.Set(kAppCell, &F(kApp));
    g.Set(kSlot23Cache, &F(kGsc));
    g.Set(0x10cc2d4, &F(kCatalog));
    g.Set(0x10cc290, &F(kSim));
    g.Set(0x10cc458, &F(kState));
    g.Set(0x10faf64, &F(kCommon));
    g.Set(0x10f51c8, &F(kLang));
    g.Set(kSecondLanguageCache, &F(kLang));
    g.SetWord(0x10faf94, 0x1008);
    g.Set(kMessageServerCell, &F(kServer2));
    g.Set(0x10f5198, &F(kOldServer));
    g.Set(0xd9a6fc, reinterpret_cast<const void *>(&SteamRegister));
    g.Set(0xd9a710, reinterpret_cast<const void *>(&SteamUnregister));
}

// A run's fakes and draws (both sides draw alike from the seed).
void StartRun(uint32_t seed, int side)
{
    gSide = side;
    gTickSim = nullptr;
    ResetAll();
    gRng.seed(seed * 7919u + 17u);
    SetupFakes();
    AddRange(gCheatA, sizeof(gCheatA), 0x170000);
    AddRange(gCheatB, sizeof(gCheatB), 0x171000);
    AddRange(gObjects, sizeof(gObjects), 0x120000);
    AddRange(&gDay, sizeof(gDay), 0x130000);
    AddRange(&gRandom, sizeof(gRandom), 0x140000);
    AddRange(&gClock, sizeof(gClock), 0x150000);
    AddRange(gOverlayParam, sizeof(gOverlayParam), 0x160000);
    gTimerOn = R(6) != 0;
    gSteamFlag = Coin();
    gObjectCount = R(5);
    static const uint32_t kSteps[] = {0, 10, 60, 300};
    gElapsedStep = Pick(kSteps);
    gElapsed = 0;
    gSwitches = R(512);
    gReading = false;
    gClock.running = Coin();
    gClock.rate = 1.0f;
    gClock.ticks = int32_t(R(1000));
    static const int32_t kDeltas[] = {0, 42, 250};
    gClock.maxDelta = Pick(kDeltas);
    gRandom.mIntegerSeed = R(0x7fffffff);
    gRandom.mRealSeed = int32_t(R(0x7fffffff));
    gRandom.mUnknown = 0;
    gDay = {};
    DrawServices();
    static const uint32_t kMasks[] = {0x1000, 0x1008, 0x20008};
    *GameAddress<uint32_t>(0x10faf94) = Pick(kMasks);
    *GameAddress<const void *>(0x10faf64) = R(4) ? &F(kCommon) : nullptr;
}

// Which of the optional services exist, drawn again between calls.
void DrawServices()
{
    gHasWants = R(4) != 0;
    gHasNhood = R(5) != 0;
    gHasContext = R(4) != 0;
    gHasTuning = R(4) != 0;
}

// ---- logging --------------------------------------------------------------------------------------------------------

bool IsTable(uint32_t word, uint32_t rva)
{
    return vtpair::IsTableOf(word, gSide == 0 ? vtpair::Side::Original : vtpair::Side::Ours, rva);
}

void DumpReport(Blob &b, uint32_t report)
{
    b.push_back(Norm(report));
    if (report) {
        const auto *words = reinterpret_cast<const uint32_t *>(uintptr_t(report));
        b.push_back(IsTable(words[0], 0xdcb674u));
        DumpWords(b, words + 1, 44, "ddddddddddd");
    }
}

// The simulator, field by field (fresh: right after the factory, without the fields its constructor leaves alone).
void DumpSim(Blob &b, const void *face4, bool fresh = false)
{
    const auto *s = static_cast<const uint8_t *>(face4) - 4;
    auto w = [&](uint32_t off) {
        uint32_t v;
        std::memcpy(&v, s + off, 4);
        return v;
    };
    b.push_back(evSim);
    b.push_back(IsTable(w(0), 0xdca984));
    b.push_back(IsTable(w(4), 0xdca99c));
    b.push_back(IsTable(w(8), 0xdca970));
    b.push_back(w(0xc) & 0xff);
    b.push_back(w(0x10));
    b.push_back(w(0x14));
    b.push_back(w(0x1c)); // the message id set's size
    if (!fresh)
        for (uint32_t off = 0x20; off < 0xa4; off += 4) b.push_back(w(off)); // globals, funds, pending funds, ticks
    for (uint32_t off = 0xa4; off < 0xb4; off += 4) b.push_back(w(off));
    if (!fresh) b.push_back(w(0xb4));
    b.push_back(w(0xb8));
    b.push_back(Norm(w(0xbc)));
    for (uint32_t off = 0xc0; off < 0xe0; off += 4)
        if (off != 0xcc) b.push_back(w(off));
    b.push_back(fresh ? (w(0xe0) & 0x00ffff00) : w(0xe0));
    for (uint32_t off = 0xe4; off < 0x110; off += 4) b.push_back(w(off));
    const uint32_t first = w(0x110), last = w(0x114);
    b.push_back((last - first) / 4);
    for (uint32_t p = first; p != last; p += 4) DumpReport(b, *reinterpret_cast<const uint32_t *>(uintptr_t(p)));
    DumpReport(b, w(0x11c));
    if (!fresh) b.push_back(w(0x120));
    b.push_back(fresh ? w(0x124) & 0xff : w(0x124));
    b.push_back(Norm(w(0x128)));
    if (!fresh) b.push_back(w(0x12c));
}

// The fields the constructor leaves alone, filled alike on both sides.
void FillUnset(void *face4)
{
    auto *s = static_cast<uint8_t *>(face4) - 4;
    for (uint32_t off = 0x20; off < 0x98; off += 2) {
        const auto v = int16_t(int32_t(R(7)) - 1);
        std::memcpy(s + off, &v, 2);
    }
    auto put = [&](uint32_t off, uint32_t v) { std::memcpy(s + off, &v, 4); };
    put(0x98, 1000 * R(5));
    put(0x9c, R(3) * 50);
    put(0xa0, R(100));
    put(0xb4, R(0x7fffffff));
    s[0xe0] = uint8_t(R(2));
    s[0xe3] = 0x5a;
    put(0x120, R(4));
    s[0x125] = s[0x126] = s[0x127] = 0;
    put(0x12c, 0x5a5a5a5a);
}

void LogDeletes(Blob &b)
{
    shape::DeleteRecorder &d = *gDeletes;
    if (d.Overflowed()) b.push_back(0xdead0f10);
    for (int i = 0; i < d.Count(); ++i) {
        b.push_back(evDelete);
        b.push_back(Norm(P(d.At(i).block)));
    }
    d.Release();
}

void DumpState(Blob &b)
{
    b.push_back(gClock.running);
    b.push_back(Bits(gClock.rate));
    b.push_back(uint32_t(gClock.ticks));
    b.push_back(gRandom.mIntegerSeed);
    b.push_back(uint32_t(gRandom.mRealSeed));
    b.push_back(gRandom.mUnknown);
    b.push_back(P(gDay.mReport) != 0);
    b.push_back(uint32_t(gDay.mHours));
}

// One call: its result, every event, the simulator (when it still lives), the deletes, the timer and the fakes.
template <class Fn> void Op(Blob &b, uint32_t id, const void *sim, Fn &&fn)
{
    gStoppedAt = gLastAnswered = -1;
    gDeletes->Begin();
    const uint32_t r = fn();
    gDeletes->End();
    b.push_back(evOp);
    b.push_back(id);
    b.push_back(r);
    b.insert(b.end(), gEv.begin(), gEv.end());
    gEv.clear();
    if (sim) DumpSim(b, sim);
    LogDeletes(b);
    DumpState(b);
    CaptureFakes(b);
}

// ---- the simulator's life -------------------------------------------------------------------------------------------

void *CreateSim(Blob &b)
{
    void *s = nullptr;
    gDeletes->Begin();
    s = gSide == 0 ? Image<void *(__cdecl *)()>(0x480870)() : static_cast<void *>(cTSSimulator::Create());
    gDeletes->End();
    b.push_back(evOp);
    b.push_back(1);
    b.insert(b.end(), gEv.begin(), gEv.end());
    gEv.clear();
    DumpSim(b, s, true);
    LogDeletes(b);
    FillUnset(s);
    gGlobalSim = R(4) ? s : static_cast<void *>(&F(kSpare));
    Op(b, 2, s, [&] { return Call(s, 1); }); // AddRef
    return s;
}

// Shutdown (unless left out), then Release until the simulator is gone.
void EndSim(Blob &b, void *s, bool shutdown = true)
{
    if (shutdown) Op(b, 3, s, [&] { return Call(s, 7), 0u; });
    for (int i = 0; i < 64; ++i) {
        uint32_t r = 0;
        Op(b, 4, nullptr, [&] { return r = Call(s, 2); });
        if (r == 0) return;
    }
    b.push_back(0xbad0bad0); // never let go
}

void *Face0(void *s) { return static_cast<uint8_t *>(s) - 4; }

// Sets one of the globals the clock and the frame loop read, near its edge.
void NudgeGlobal(Blob &b, void *s)
{
    struct Nudge {
        int16_t index;
        int16_t values[3];
    };
    static const Nudge kNudges[] = {
        {cTSSimulator::kSubMinute, {0, 56, 58}},  {cTSSimulator::kMinute, {0, 58, 59}},
        {cTSSimulator::kHour, {5, 17, 23}},       {cTSSimulator::kDayOfMonth, {1, 29, 30}},
        {cTSSimulator::kMonth, {1, 11, 12}},      {cTSSimulator::kClockMode, {0, 2, 3}},
        {cTSSimulator::kBreakTicks, {0, 0, 1}},   {cTSSimulator::kSavedSpeed, {-1, 2, 3}},
        {cTSSimulator::kPaused, {0, 0, 1}},       {cTSSimulator::kGlobal37, {0, 0, 1}},
        {cTSSimulator::kGlobal52, {0, 1, 3}},     {cTSSimulator::kGameSpeed, {1, 3, 4}},
        {cTSSimulator::kEdithConfigFlags, {0, 4, -1}}, {cTSSimulator::kNextLinkId, {0, 5, -1}},
    };
    const Nudge &n = Pick(kNudges);
    const int16_t value = n.values[R(3)];
    Op(b, 0x40, s, [&] { return Call(s, 16, uint32_t(uint16_t(n.index)), uint32_t(uint16_t(value))), 0u; });
}

// One random call of the cITSSimulator face (and the target face's IUnknown).
void RandomOp(Blob &b, void *s, int &refs)
{
    static const int32_t kAmounts[] = {0, 1, -1, 999, 1000, 12345, -20000, 1000000};
    void *f0 = Face0(s);
    DrawServices();
    const uint32_t op = R(56);
    switch (op) {
    case 0:
    case 1: {
        static const uint32_t kIids[] = {1, 0x7a3e555d, 0xe4fda3d4, 0x1234};
        const uint32_t iid = Pick(kIids);
        void *out = nullptr;
        Op(b, 0x100 + op, s, [&] { return Call(op ? f0 : s, 0, iid, P(&out)) & 0xff; });
        b.push_back(Norm(P(out)));
        if (out) ++refs;
        break;
    }
    case 2: {
        void *face = Coin() ? f0 : s;
        Op(b, 0x102, s, [&] { return Call(face, 1); });
        ++refs;
        break;
    }
    case 3:
        if (refs > 1) {
            void *face = Coin() ? f0 : s;
            Op(b, 0x103, s, [&] { return Call(face, 2); });
            --refs;
        }
        break;
    case 4: Op(b, 0x104, s, [&] { return Call(s, 5); }); break;
    case 5: Op(b, 0x105, s, [&] { return Call(s, 8), 0u; }); break;
    case 6: Op(b, 0x106, s, [&] { return Call(s, 9) & 0xff; }); break;
    case 7:
        if (gTimerOn) Op(b, 0x107, s, [&] { return Call(s, 10); });
        break;
    case 8: Op(b, 0x108, s, [&] { return Call(s, 11) & 0xff; }); break;
    case 9: Op(b, 0x109, s, [&] { return Call(s, 12) & 0xff; }); break;
    case 10: {
        const uint32_t quiet = Coin();
        Op(b, 0x10a, s, [&] { return Call(s, 13, quiet), 0u; });
        break;
    }
    case 11: Op(b, 0x10b, s, [&] { return Call(s, 14) & 0xff; }); break;
    case 12: {
        const uint32_t index = R(60);
        Op(b, 0x10c, s, [&] { return Call(s, 15, index) & 0xffff; });
        break;
    }
    case 13: {
        const uint32_t index = R(60);
        const uint32_t value = uint16_t(Pick(kAmounts));
        Op(b, 0x10d, s, [&] { return Call(s, 16, index, value), 0u; });
        break;
    }
    case 14: {
        const uint32_t index = R(60);
        Op(b, 0x10e, s, [&] { return Call(s, 17, index) - P(f0); });
        break;
    }
    case 15: Op(b, 0x10f, s, [&] { return Call(s, 18); }); break;
    case 16: Op(b, 0x110, s, [&] { return Call(s, 19), 0u; }); break;
    case 17: {
        static const int16_t kSpeeds[] = {-1, 0, 1, 2, 3, 4, 5};
        const uint32_t speed = uint16_t(Pick(kSpeeds));
        const uint32_t notify = Coin();
        Op(b, 0x111, s, [&] { return Call(s, 20, speed, notify), 0u; });
        break;
    }
    case 18: Op(b, 0x112, s, [&] { return Call(s, 21) & 0xffff; }); break;
    case 19: Op(b, 0x113, s, [&] { return Call(s, 22); }); break;
    case 20: {
        const uint32_t value = uint32_t(Pick(kAmounts));
        Op(b, 0x114, s, [&] { return Call(s, 23, value), 0u; });
        break;
    }
    case 21:
    case 22: {
        const uint32_t notify = Coin();
        Op(b, 0x115 + op - 21, s, [&] { return Call(s, op == 21 ? 24 : 25, notify), 0u; });
        break;
    }
    case 23: Op(b, 0x117, s, [&] { return Call(s, 26) & 0xff; }); break;
    case 24: Op(b, 0x118, s, [&] { return Call(s, 27) & 0xffff; }); break;
    case 25: {
        const uint32_t a = uint16_t(Pick(kAmounts)), c = uint16_t(Pick(kAmounts));
        Op(b, 0x119, s, [&] { return Call(s, 28, a, c), 0u; });
        break;
    }
    case 26: Op(b, 0x11a, s, [&] { return Call(s, 29); }); break;
    case 27:
    case 28:
    case 29:
    case 34:
    case 36: {
        static const unsigned kSlotOf[] = {30, 31, 32, 0, 0, 0, 0, 37, 0, 39};
        const unsigned slot = kSlotOf[op - 27];
        const uint32_t value = uint32_t(Pick(kAmounts));
        Op(b, 0x100 + op, s, [&] { return Call(s, slot, value), 0u; });
        break;
    }
    case 30: Op(b, 0x11e, s, [&] { return Call(s, 33); }); break;
    case 31: Op(b, 0x11f, s, [&] { return Call(s, 34); }); break;
    case 32: Op(b, 0x120, s, [&] { return Call(s, 35); }); break;
    case 33: Op(b, 0x121, s, [&] { return Call(s, 36); }); break;
    case 35: Op(b, 0x123, s, [&] { return Call(s, 38); }); break;
    case 37: {
        const uint32_t owner = Coin();
        Op(b, 0x125, s, [&] { return Call(s, 40, owner); });
        break;
    }
    case 38: {
        static const int16_t kHours[] = {-1, 0, 5, 6, 7, 17, 18, 19, 23, 24};
        static const int16_t kMinutes[] = {-1, 0, 30, 59, 60};
        static const int16_t kWeekDays[] = {-1, 0, 3, 6, 7};
        static const int16_t kDays[] = {-1, 0, 1, 15, 29, 30, 31};
        static const int16_t kMonths[] = {0, 1, 6, 12, 13};
        static const int16_t kYears[] = {-1, 0, 1, 1997, 2004};
        uint32_t a[6];
        a[0] = uint16_t(Pick(kHours));
        a[1] = uint16_t(Pick(kMinutes));
        a[2] = uint16_t(Pick(kWeekDays));
        a[3] = uint16_t(Pick(kDays));
        a[4] = uint16_t(Pick(kMonths));
        a[5] = uint16_t(Pick(kYears));
        Op(b, 0x126, s, [&] { return Call(s, 41, a[0], a[1], a[2], a[3], a[4], a[5]), 0u; });
        break;
    }
    case 39: Op(b, 0x127, s, [&] { return Call(s, 42), 0u; }); break;
    case 40: Op(b, 0x128, s, [&] { return Call(s, 43) & 0xffff; }); break;
    case 41: {
        const uint32_t category = R(10);
        const uint32_t amount = uint32_t(Pick(kAmounts));
        Op(b, 0x129, s, [&] { return Call(s, 44, category, amount), 0u; });
        break;
    }
    case 42: {
        const uint32_t out = P(&F(kSpare));
        Op(b, 0x12a, s, [&] { return Call(s, 45, out), 0u; });
        break;
    }
    case 43: {
        const uint32_t days = R(7);
        const uint32_t out = R(5) ? P(&F(kSpare)) : 0;
        Op(b, 0x12b, s, [&] { return Call(s, 46, days, out), 0u; });
        break;
    }
    case 44: Op(b, 0x12c, s, [&] { return Call(s, 47, P(&F(kSpare))), 0u; }); break;
    case 45: Op(b, 0x12d, s, [&] { return Call(s, 48); }); break;
    case 46: {
        const uint32_t state = R(4);
        Op(b, 0x12e, s, [&] { return Call(s, 49, state), 0u; });
        break;
    }
    case 47: Op(b, 0x12f, s, [&] { return Call(s, 50); }); break;
    case 48: {
        static const uint32_t kYears[] = {1899, 1900, 1997, 1998};
        static const uint32_t kMonths[] = {0, 1, 2, 6, 12, 13};
        const uint32_t y = Pick(kYears), m = Pick(kMonths), d = R(31);
        Op(b, 0x130, s, [&] { return Call(s, 51, y, m, d); });
        break;
    }
    case 49: {
        const uint32_t delta = uint32_t(Pick(kAmounts));
        Op(b, 0x131, s, [&] { return Call(s, 52, delta), 0u; });
        break;
    }
    case 50: Op(b, 0x132, s, [&] { return Norm(Call(s, 53)); }); break;
    case 51: {
        const uint32_t pick = R(3);
        const uint32_t object = pick == 0 ? 0 : P(&F(pick == 1 ? kSpare : kTree));
        Op(b, 0x133, s, [&] { return Call(s, 54, object), 0u; });
        break;
    }
    default: NudgeGlobal(b, s); break;
    }
}

Blob RunLife(uint32_t seed, int side)
{
    StartRun(seed, side);
    Blob b;
    void *s = CreateSim(b);
    int refs = 1;
    if (R(8)) Op(b, 5, s, [&] { return Call(s, 6), 0u; }); // Init
    for (int i = 0; i < 40; ++i) RandomOp(b, s, refs);
    EndSim(b, s, R(4) != 0); // sometimes released without Shutdown
    return b;
}

// The frame loop: speeds, sleeping households, clock edges, objects that stop or fail.
Blob RunFrames(uint32_t seed, int side)
{
    StartRun(seed, side);
    gTimerOn = true;
    Blob b;
    void *s = CreateSim(b);
    Op(b, 5, s, [&] { return Call(s, 6), 0u; });
    gTickSim = s;
    if (R(4) == 0) // the clock stopped: a message every sixty ticks instead
        Op(b, 0x41, s, [&] { return Call(s, 16, uint32_t(cTSSimulator::kClockMode), 2u), 0u; });
    if (R(3)) {
        // The clock a tick or two before midnight (and the month and year ends), so the day rolls over.
        static const int16_t kDays[] = {1, 29, 30};
        static const int16_t kMonths[] = {1, 11, 12};
        // Day counts whose next day falls where modulo 7 and modulo 6 differ (the day-of-week recompute).
        static const int16_t kDayCounts[] = {0, 5, 6, 40};
        const int16_t edge[][2] = {{cTSSimulator::kDayCount, Pick(kDayCounts)},
                                   {cTSSimulator::kDayOfMonth, Pick(kDays)}, {cTSSimulator::kMonth, Pick(kMonths)},
                                   {cTSSimulator::kHour, 23}, {cTSSimulator::kMinute, 59},
                                   {cTSSimulator::kSubMinute, int16_t(Coin() ? 58 : 56)}};
        for (auto &g : edge)
            Op(b, 0x40, s, [&] { return Call(s, 16, uint32_t(uint16_t(g[0])), uint32_t(uint16_t(g[1]))), 0u; });
    }
    for (int i = 0; i < 24; ++i) {
        switch (R(8)) {
        case 0: NudgeGlobal(b, s); break;
        case 1: {
            const unsigned slot = Coin() ? 24 : 25;
            const uint32_t notify = Coin();
            Op(b, 0x200, s, [&] { return Call(s, slot, notify), 0u; });
            break;
        }
        case 2: Op(b, 0x201, s, [&] { return Call(s, 11) & 0xff; }); break;
        case 3: Op(b, 0x202, s, [&] { return Call(s, 12) & 0xff; }); break;
        case 4: {
            const uint32_t category = R(10);
            Op(b, 0x203, s, [&] { return Call(s, 44, category, 100u), 0u; });
            break;
        }
        default: Op(b, 0x204, s, [&] { return Call(s, 10); }); break;
        }
    }
    EndSim(b, s);
    return b;
}

// Write, then Read a drawn tape of a drawn version, then Write again.
Blob RunStreams(uint32_t seed, int side)
{
    StartRun(seed, side);
    Blob b;
    void *s = CreateSim(b);
    int refs = 1;
    Op(b, 5, s, [&] { return Call(s, 6), 0u; });
    for (int i = 0; i < 6; ++i) RandomOp(b, s, refs);
    Op(b, 0x300, s, [&] { return Call(s, 3, P(&F(kStream))) & 0xff; });
    // Every version threshold the reader tests, and the version just below it.
    static const uint32_t kVersions[] = {1,    2,    5,    6,    0xd,  0xe,  0xf,  0x10, 0x11, 0x12, 0x13, 0x14,
                                         0x15, 0x23, 0x24, 0x25, 0x26, 0x30, 0x32, 0x33, 0x34, 0x3f, 0x40, 0x6f,
                                         0x70, 0x74, 0x75, 0x78, 0x79, 0x7b, 0x7c, 0x7d, 0x80, 0x8b, 0x8c, 0x8d,
                                         0x8e, 0x91, 0x92, 0xa0, 0xa1, 0xa2, 0xa3, 0xa6, 0xa7, 0xa9, 0xaa, 0xab,
                                         0xac, 0xad, 0xae, 0xaf, 0xc4, 0xc5, 0xc9, 0xca, 0xcb, 0xd3, 0xd4, 0xd8};
    gVersion = Pick(kVersions);
    gReading = true;
    gU32Reads = 0;
    Op(b, 0x301, s, [&] { return Call(s, 4, P(&F(kStream))) & 0xff; });
    gReading = false;
    Op(b, 0x303, s, [&] { return Call(s, 47, P(&F(kSpare))), 0u; }); // the three days just read
    Op(b, 0x302, s, [&] { return Call(s, 3, P(&F(kStream))) & 0xff; });
    EndSim(b, s);
    return b;
}

// DoMessage, with each message the simulator listens for (and others, a null one, a non-message).
Blob RunMessages(uint32_t seed, int side)
{
    StartRun(seed, side);
    Blob b;
    void *s = CreateSim(b);
    if (R(4)) Op(b, 5, s, [&] { return Call(s, 6), 0u; });
    void *f0 = Face0(s);
    for (int i = 0; i < 16; ++i) {
        const uint32_t kind = R(10);
        if (kind == 0) {
            Op(b, 0x400, s, [&] { return Call(f0, 3, 0u) & 0xff; });
            continue;
        }
        if (kind == 1) {
            Op(b, 0x401, s, [&] { return Call(f0, 3, P(&F(kSpare))) & 0xff; });
            continue;
        }
        static const uint32_t kTypes[] = {0x82, 0x93, 0x9b, 0x4b46aebf, 0xcbccdece, 0xf0597bec, 0xf0597bf3, 0x1234};
        static const uint32_t kData[] = {0, 1, 2, 3, 4, 7, 0xffff, 0x10002};
        auto *message = new cRZMessage2Standard;
        message->AddRef();
        message->SetType(Pick(kTypes));
        if (R(5)) message->SetData1(Pick(kData));
        AddRange(message, sizeof(*message), 0x180000 + i * 0x100);
        Op(b, 0x402, s, [&] { return Call(f0, 3, P(message)) & 0xff; });
        b.push_back(message->Release());
    }
    EndSim(b, s);
    return b;
}

// The overlay callback: an overlay opening pauses, closing sets the normal speed; and its destructor.
Blob RunOverlay(uint32_t seed, int side)
{
    StartRun(seed, side);
    Blob b;
    void *s = CreateSim(b);
    Op(b, 5, s, [&] { return Call(s, 6), 0u; });
    void *callback = static_cast<uint8_t *>(s) + 4;
    for (int i = 0; i < 8; ++i) {
        gOverlayParam[0] = uint8_t(R(3) ? R(2) : 0x80);
        if (Coin()) {
            Op(b, 0x500, s, [&] { return Call(callback, 1, P(gOverlayParam)), 0u; });
        } else {
            const uint32_t flag = Coin();
            Op(b, 0x501, s, [&] { return Call(callback, 0, P(gOverlayParam), flag, 0x1234u, 0u), 0u; });
        }
        if (R(3) == 0) {
            const uint32_t notify = Coin();
            Op(b, 0x502, s, [&] { return Call(s, 25, notify), 0u; });
        }
    }
    EndSim(b, s);
    return b;
}

// The key the business info is filed under.
Blob RunKey(uint32_t seed, int side)
{
    StartRun(seed, side);
    F(kNhood).Set(6, "", 0x100 + seed);
    Blob b;
    PersistKey key{};
    auto *lot = reinterpret_cast<ifaces::cITSLotInfo *>(&F(kLot));
    Op(b, 0x600, nullptr, [&] {
        key = side == 0 ? Image<PersistKey(__cdecl *)(ifaces::cITSLotInfo *)>(0x54c9e0)(lot) : MakeBusinessInfoKey(lot);
        return 0u;
    });
    DumpWords(b, &key, sizeof(key), "dddd");
    return b;
}

// The patches every test of the simulator needs.
struct Patches {
    shape::CodePatch news{0x824632, shape::CodeOf(&GameNew)};
    // Both sides' cheat factories are stood in identically (cheatA/cheatB for game, cheatAOurs/cheatBOurs for ours).
    shape::CodePatch cheatA{0x518dd0, shape::CodeOf(&CheatA)};
    shape::CodePatch cheatB{0x517b60, shape::CodeOf(&CheatB)};
    shape::CodePatch cheatAOurs{reinterpret_cast<void *>(&cFBACheat::Create), shape::CodeOf(&CheatA)};
    shape::CodePatch cheatBOurs{reinterpret_cast<void *>(&cAgeSimsCheat::Create), shape::CodeOf(&CheatB)};
    shape::StandIn restart{0x1c95ec, &cRZStopwatch::Restart, &StandRestart};
    shape::StandIn elapsed{0x1c9256, &cRZStopwatch::Elapsed, &StandElapsed};
};

template <class Run> void Sweep(difftest::Context &ctx, const char *what, uint32_t seeds, Run &&run)
{
    AllocatorScope allocator;
    Globals g;
    Setup(g);
    Patches patches;
    gEv.reserve(1u << 20); // no growth (and so no delete of the old buffer) inside a recorded call
    shape::DeleteRecorder deletes;
    gDeletes = &deletes;
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        const Blob orig = run(seed, 0);
        const Blob ours = run(seed, 1);
        if (!Same(ctx, orig, ours, what, seed)) break;
    }
    gDeletes = nullptr;
}

} // namespace

// Covers 0x480870 0x480210 0x480510 0x481330 0x481369 0x192140 0x4805dd 0x4819b0 0x4819c7 0x4808d0 0x480d30 0x4826e0
// 0x480e10 0x480df0 0x480ff0 0x483430 0x480b30 0x482340 0x480b40 0x24b400 0x4819d0 0x482530 0x480ce0 0x247f70 0x482520
// 0x481250 0x481f40 0x480fe0 0x480b50 0x4824c0 0x480b20 0x4822d0 0x482420 0x482280 0x155e40 0x254fd0 0x480d20 0x24ad60
// 0x4820e0 0x24b3f0 0x482470 0x480b60 0x4820f0 0x480620 0x480c90 0x483100 0x480d00 0x480cb0 0x480ac0 0x480cf0 0x482620
// 0x480650 0x480a20 0x4805f0 0x254680 0x4824e0 0x481040 0x4808e0 0x480a00
DIFF_TEST(TS_Simulator_Life, 0x480870)
{
    Sweep(ctx, "TS_Simulator_Life", 400, RunLife);
}

// The frame loop with every sim object's slot 236 our real cTSObject::RunToCompletion (0x53de20) over a tree face: both
// simulators run on its answer, and on both sides a false answer ends the object pass (no other object is asked
// anything until the call returns) while true answers let it move on to the next object.
DIFF_TEST(TS_Simulator_ComposedRunToCompletion, 0x53de20)
{
    gComposed = true;
    gOverruns = gFalseAnswers = gMovedOn = 0;
    Sweep(ctx, "TS_Simulator_ComposedRunToCompletion", 200, RunFrames);
    gComposed = false;
    ++ctx.cases;
    if (gOverruns || !gFalseAnswers || !gMovedOn)
        ctx.Fail("ComposedRunToCompletion: %u objects asked after a false answer; %u false answers, %u moves on", gOverruns,
                 gFalseAnswers, gMovedOn);
}

// Covers 0x4827b0 0x483190 0x482d90 0x481040 0x480a00 0x4808e0
DIFF_TEST(TS_Simulator_Frames, 0x4827b0)
{
    Sweep(ctx, "TS_Simulator_Frames", 300, RunFrames);
}

// Covers 0x483440 0x481380
DIFF_TEST(TS_Simulator_Streams, 0x481380)
{
    Sweep(ctx, "TS_Simulator_Streams", 300, RunStreams);
}

// Covers 0x480680
DIFF_TEST(TS_Simulator_Messages, 0x480680)
{
    Sweep(ctx, "TS_Simulator_Messages", 300, RunMessages);
}

// Covers 0x4820b0 0x4820a0 0x4804d0
DIFF_TEST(TS_Simulator_Overlay, 0x4820b0)
{
    Sweep(ctx, "TS_Simulator_Overlay", 200, RunOverlay);
}

// Covers 0x54c9e0
DIFF_TEST(TS_Simulator_BusinessKey, 0x54c9e0)
{
    Sweep(ctx, "TS_Simulator_BusinessKey", 20, RunKey);
}
