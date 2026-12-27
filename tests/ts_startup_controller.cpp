// cTSStartupController (0xe99bb4): the constructor 0xc3d078 and the destructors 0xc3d1d9 / 0xc3d2f4, the folded slots
// (QueryInterface 0xc3e271, AddRef 0x148fb0, Release 0x2c1150, Init 0xc3de9a, Shutdown 0xc3fcfc), DoMessage 0xc3db7c,
// Start 0xc4218a and Step 0xc3d316. Three sides: the original, our class, and the hook's adapter. The virtual members are
// called through each object's own vtable, so the slot order is under test too.
//
// Narrowings:
//   - The original constructor leaves mState (+0x10) and mRequestAnswered (+0x1c) unset; ours clears them. The storage is
//     zero-filled first on every side. Nothing reads either before Start / the first request set them.
//   - Step and Start use the message server without a null check; the game always has one, and so do the fakes.
// The state machine 0xc3fd0a is stood in for on every side: tests/ts_startup_steps.cpp.
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "rz/RZMessageServer.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "ts/cTSStartupController.h"

#include <cstring>
#include <iterator>
#include <new>

namespace startup_test {

using Ctrl = cTSStartupController;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using svcfx::P;

enum : unsigned {
    kMessageServer = 0,
    kGlobals,
    kOtherGlobals,
    kEdithModule,
    kLogWriter,
    kFramework,
    kConfigManager,
    kRegistration,
    kGameState,
    kIncoming,
    kText,
};

constexpr int kSides = 3;
constexpr const char *kSideNames[kSides] = {"original", "class", "adapter"};

struct Incoming {
    bool answersStandard;
    uint32_t type;
    bool hasData1, hasData2, hasString, givesString;
    uint32_t data1, data2;
} gIncoming;
bool gMoreSteps;
int32_t gStateAfterStep;
bool gDeferSteps;
bool gHasGameState;
bool gHasConfigManager;

void WriteOut(uint32_t where, Obj &object)
{
    ++object.refs;
    void *pointer = &object;
    std::memcpy(reinterpret_cast<void *>(uintptr_t(where)), &pointer, sizeof pointer);
}

// Which fake, so that the order of the releases shows.
uint32_t LoggedRelease(Obj *self, uint32_t *)
{
    Ev(0x52454c00);
    Ev(uint32_t(self - &F(0)));
    --self->refs;
    return uint32_t(self->refs);
}

void LogMessage(uint32_t pointer)
{
    auto *message = reinterpret_cast<cRZMessage2Standard *>(uintptr_t(pointer));
    Ev(message->GetType());
    Ev(message->mFlags);
    for (uint32_t word : message->mData) Ev(word);
    Ev(message->mString == nullptr ? 0u : message->mString == reinterpret_cast<cIGZString *>(&F(kText)) ? 1u : 2u);
    Ev(message->mObject != nullptr);
    if (message->mObject != nullptr) LogMessage(P(message->mObject));
}

uint32_t ServerSend(Obj *, uint32_t *a)
{
    Ev(0x53454e44);
    LogMessage(a[0]);
    return 1;
}
uint32_t ServerPost(Obj *, uint32_t *a)
{
    Ev(0x504f5354);
    LogMessage(a[0]);
    Ev(a[1] & 0xff);
    return 1;
}

uint32_t FrameworkGetClassObject(Obj *, uint32_t *a)
{
    Ev(a[0]);
    Ev(a[1]);
    if (!gHasConfigManager) return 0;
    WriteOut(a[2], F(kConfigManager));
    return 1;
}

uint32_t IncomingQuery(Obj *, uint32_t *a)
{
    Ev(a[0]);
    if (!gIncoming.answersStandard) return 0;
    WriteOut(a[1], F(kIncoming));
    return 1;
}
uint32_t IncomingType(Obj *, uint32_t *) { return gIncoming.type; }
uint32_t IncomingHasData1(Obj *, uint32_t *) { return gIncoming.hasData1; }
uint32_t IncomingData1(Obj *, uint32_t *) { return gIncoming.data1; }
uint32_t IncomingHasData2(Obj *, uint32_t *) { return gIncoming.hasData2; }
uint32_t IncomingData2(Obj *, uint32_t *) { return gIncoming.data2; }
uint32_t IncomingHasString(Obj *, uint32_t *) { return gIncoming.hasString; }
uint32_t IncomingString(Obj *, uint32_t *a)
{
    Ev(a[0]);
    if (!gIncoming.givesString) return 0;
    WriteOut(a[1], F(kText));
    return 1;
}
uint32_t DeferStep(Obj *, uint32_t *) { return gDeferSteps; }

void ConfigureFakes()
{
    svcfx::ResetAll();
    svcfx::gEv.clear();
    F(kMessageServer).Set(3, "x", 0, &ServerSend);
    F(kMessageServer).Set(4, "xd", 0, &ServerPost);
    F(kFramework).Set(5, "ddx", 0, &FrameworkGetClassObject);
    F(kConfigManager).Set(9, "dxd", 0u);
    F(kGameState).Set(22, "", 0, &DeferStep);
    for (unsigned held : {kGlobals, kOtherGlobals, kEdithModule, kLogWriter, kRegistration, kText})
        F(held).Set(2, "", 0, &LoggedRelease);

    Obj &incoming = F(kIncoming);
    incoming.Set(0, "dx", 0, &IncomingQuery);
    incoming.Set(4, "", 0, &IncomingType);
    incoming.Set(8, "", 0, &IncomingHasData1);
    incoming.Set(9, "", 0, &IncomingData1);
    incoming.Set(13, "", 0, &IncomingHasData2);
    incoming.Set(14, "", 0, &IncomingData2);
    incoming.Set(28, "", 0, &IncomingHasString);
    incoming.Set(29, "dx", 0, &IncomingString);
}

void *__cdecl StandMessageServer() { return &F(kMessageServer); }
void *__cdecl StandGameState() { return gHasGameState ? &F(kGameState) : nullptr; }

void LogStepArguments(uint32_t what, uint32_t startupFlags, uint32_t finishedMessage, const cIGZString *text)
{
    Ev(what);
    Ev(startupFlags);
    Ev(finishedMessage);
    Ev(text == nullptr ? 0u : text == reinterpret_cast<cIGZString *>(&F(kText)) ? 1u : 2u);
}
Ctrl *gExpectedSelf;
void __fastcall StandStart(Ctrl *self, void *, uint32_t flags, uint32_t finished, const cIGZString *text)
{
    Ev(self == gExpectedSelf);
    LogStepArguments(0x53544152, flags, finished, text);
}
void __fastcall StandStep(Ctrl *self, void *, uint32_t flags, uint32_t finished, const cIGZString *text)
{
    Ev(self == gExpectedSelf);
    LogStepArguments(0x53544550, flags, finished, text);
}
bool __fastcall StandStateMachine(Ctrl *self, void *, uint32_t flags)
{
    Ev(self == gExpectedSelf);
    Ev(0x53544154);
    Ev(flags);
    self->mState = gStateAfterStep;
    return gMoreSteps;
}

template <uint32_t Rva> void __fastcall StandNotifications(MessageIdSet *set, void *, cIGZMessageTarget2 *target, cIGZMessageServer2 *server)
{
    Ev(Rva);
    for (uint32_t id : *set) Ev(id);
    Ev(target == gExpectedSelf);
    Ev(server != nullptr);
}

void *__cdecl GameNew(size_t size) { return ::operator new(size); }
void __cdecl GameDelete(void *block, size_t) { ::operator delete(block); }

// What every test stands in for: the image's heap and the services behind the constructor's and destructor's members.
struct Image {
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    shape::CodePatch gameNew{0x824632, reinterpret_cast<const void *>(&GameNew)};
    shape::CodePatch gameDelete{0x824624, reinterpret_cast<const void *>(&GameDelete)};
    Image()
    {
        globals.Set(svcfx::kAppCell, &F(kGlobals));
        svcfx::gFrameworkIndex = kFramework;
    }
};

__declspec(noinline) Ctrl *ConstructAt(difftest::Context &ctx, void *storage, int side)
{
    std::memset(storage, 0, sizeof(Ctrl));
    if (side == 0) ctx.Original<void *(__thiscall *)(void *)>(0xc3d078)(storage);
    else if (side == 1) ::new (storage) Ctrl;
    else cTSStartupControllerAdapters::Construct(storage, nullptr);
    gExpectedSelf = static_cast<Ctrl *>(storage);
    return gExpectedSelf;
}

void CaptureState(Blob &b, const Ctrl &c)
{
    b.push_back(c.mRefCount);
    for (uint32_t id : c.mMessageIds) b.push_back(id);
    b.push_back(uint32_t(c.mState));
    b.push_back(P(c.mGlobals.Get()));
    b.push_back(P(c.mEdithObjectModule.Get()));
    b.push_back(c.mRequestAnswered);
    for (uint32_t offset = 0; offset < sizeof(cTSConfigDevice); offset += 4)
        b.push_back(vtpair::WordAt(&c.mConfigDevice, offset));
    b.push_back(uint32_t(c.mLogPath.mString.size()));
    b.push_back(c.mLogFile.IsOpen());
    b.push_back(P(c.mLogWriter.Get()));
    b.push_back(uint32_t(c.mUnidentifiedfc.size()));
    b.push_back(uint32_t(c.mInstalledVersions.size()));
}

void CaptureEffects(Blob &b)
{
    b.push_back(uint32_t(svcfx::gEv.size()));
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    svcfx::gEv.clear();
    svcfx::CaptureFakes(b);
}

void Compare(difftest::Context &ctx, const Blob (&sides)[kSides], const char *what, uint32_t seed)
{
    for (int side = 1; side < kSides; ++side) {
        ++ctx.cases;
        if (sides[side] != sides[0]) svcfx::Same(ctx, sides[0], sides[side], what, seed * 10 + uint32_t(side));
    }
}

// Everything the destructor has to give back.
void Populate(Ctrl &c)
{
    c.mGlobals = reinterpret_cast<cITSGlobals *>(&F(kGlobals));
    c.mEdithObjectModule = reinterpret_cast<cIGZUnknown *>(&F(kEdithModule));
    c.mLogWriter = reinterpret_cast<cIGZXmlWriter *>(&F(kLogWriter));
    c.mLogPath.mString = "a log path that is too long for the string's own buffer";
    c.mUnidentifiedfc.assign(5, 7u);
    for (const char *name : {"b.package", "a.package", "a package with a name on the heap.package"})
        c.mInstalledVersions[cRZString(name)] = "a text that is too long for the string's own buffer";
    void *registration = &F(kRegistration);
    std::memcpy(reinterpret_cast<char *>(&c.mConfigDevice) + 8, &registration, sizeof registration);
    ++F(kRegistration).refs;
}

} // namespace startup_test

DIFF_TEST(StartupController_Lifecycle, 0xc3d078)
{
    using namespace startup_test;
    Image image;
    enum { kReleaseToZero, kDelete, kDestroyOnly, kModes };
    for (uint32_t seed = 0; seed < kModes * 4; ++seed) {
        Blob blobs[kSides];
        for (int side = 0; side < kSides; ++side) {
            ConfigureFakes();
            Blob &b = blobs[side];
            b.reserve(512);
            gHasConfigManager = seed / kModes % 2 != 0;
            const bool populated = seed / kModes / 2 != 0;
            difftest::AllocationCounter allocations;
            void *storage = ::operator new(sizeof(Ctrl));
            Ctrl *c = ConstructAt(ctx, storage, side);
            if (!vtpair::IsTableOf(vtpair::WordAt(c, 0), side == 0 ? vtpair::Side::Original : vtpair::Side::Ours, Ctrl::kVTable))
                ctx.Fail("StartupController_Lifecycle: %s constructor's vtable", kSideNames[side]);
            CaptureState(b, *c);

            for (uint32_t iid : {1u, 0x452294aau, 0u, 0xdeadbeefu}) {
                void *const untouched = &F(kText);
                void *out = untouched;
                b.push_back(c->QueryInterface(iid, &out));
                b.push_back(out == c ? 1u : out == untouched ? 2u : 3u);
                b.push_back(c->mRefCount);
            }
            b.push_back(c->AddRef());

            if (populated) Populate(*c);
            switch (seed % kModes) {
            case kReleaseToZero:
                for (uint32_t left = 1; left != 0;) b.push_back(left = c->Release());
                break;
            case kDelete: delete c; break;
            case kDestroyOnly:
                c->~Ctrl();
                ::operator delete(storage);
                break;
            }
            allocations.Stop();
            b.push_back(uint32_t(allocations.Blocks()));
            CaptureEffects(b);
        }
        Compare(ctx, blobs, "Lifecycle", seed);
    }
}

DIFF_TEST(StartupController_InitShutdown, 0xc3fcfc)
{
    using namespace startup_test;
    Image image;
    shape::StandIn add(0x1c0458, &MessageIdSet::AddNotifications, &StandNotifications<0x1c0458>);
    shape::StandIn remove(0x1c081e, &MessageIdSet::RemoveNotifications, &StandNotifications<0x1c081e>);
    Blob blobs[kSides];
    for (int side = 0; side < kSides; ++side) {
        ConfigureFakes();
        alignas(Ctrl) unsigned char storage[sizeof(Ctrl)];
        Ctrl *c = ConstructAt(ctx, storage, side);
        blobs[side].push_back(c->Init());
        CaptureEffects(blobs[side]);
        blobs[side].push_back(c->Shutdown());
        CaptureState(blobs[side], *c);
        CaptureEffects(blobs[side]);
        c->~Ctrl();
    }
    Compare(ctx, blobs, "InitShutdown", 0);
}

DIFF_TEST(StartupController_DoMessage, 0xc3db7c)
{
    using namespace startup_test;
    Image image;
    shape::StandIn start(0xc4218a, &Ctrl::Start, &StandStart);
    shape::StandIn step(0xc3d316, &Ctrl::Step, &StandStep);

    static const uint32_t kTypes[] = {Ctrl::kMsgStart, Ctrl::kMsgStep, Ctrl::kMsgRequestAnswered, 0, 0x6ca3d06e,
                                      Ctrl::kMsgDeferredStep};
    // Bits 0-3: the message's fields; bit 4: it is no standard message; bit 5: there is no message.
    for (uint32_t seed = 0; seed < 64 * std::size(kTypes); ++seed) {
        Blob blobs[kSides];
        for (int side = 0; side < kSides; ++side) {
            ConfigureFakes();
            gIncoming = {(seed & 16) == 0, kTypes[seed / 64], (seed & 1) != 0, (seed & 2) != 0,
                         (seed & 4) != 0,  (seed & 8) != 0,   0x1000 + seed,   0x80002000 + seed};
            alignas(Ctrl) unsigned char storage[sizeof(Ctrl)];
            Ctrl *c = ConstructAt(ctx, storage, side);
            blobs[side].push_back(c->DoMessage((seed & 32) != 0 ? nullptr : &F(kIncoming)));
            CaptureState(blobs[side], *c);
            CaptureEffects(blobs[side]);
            c->~Ctrl();
        }
        Compare(ctx, blobs, "DoMessage", seed);
    }
}

DIFF_TEST(StartupController_Start, 0xc4218a)
{
    using namespace startup_test;
    Image image;
    shape::StandIn server(0x9c5a89, &GetCachedMessageServer, &StandMessageServer);
    for (uint32_t seed = 0; seed < 8; ++seed) {
        Blob blobs[kSides];
        for (int side = 0; side < kSides; ++side) {
            ConfigureFakes();
            alignas(Ctrl) unsigned char storage[sizeof(Ctrl)];
            Ctrl *c = ConstructAt(ctx, storage, side);
            c->mState = 0x1f;
            c->mRequestAnswered = true;
            if ((seed & 1) != 0) c->mGlobals = reinterpret_cast<cITSGlobals *>(&F(kOtherGlobals));
            const auto *text = (seed & 2) != 0 ? reinterpret_cast<const cIGZString *>(&F(kText)) : nullptr;
            const uint32_t flags = 0x100 + seed;
            const uint32_t finished = (seed & 4) != 0 ? 0xc0dec0de : 0;
            if (side == 0)
                ctx.Original<void(__thiscall *)(void *, uint32_t, uint32_t, const cIGZString *)>(0xc4218a)(c, flags, finished, text);
            else
                c->Start(flags, finished, text);
            CaptureState(blobs[side], *c);
            CaptureEffects(blobs[side]);
            c->~Ctrl();
        }
        Compare(ctx, blobs, "Start", seed);
    }
}

DIFF_TEST(StartupController_Step, 0xc3d316)
{
    using namespace startup_test;
    Image image;
    shape::StandIn server(0x9c5a89, &GetCachedMessageServer, &StandMessageServer);
    shape::StandIn gameState(0x20dde0, &GetGameStateController, &StandGameState);
    shape::StandIn stateMachine(0xc3fd0a, &Ctrl::StepStateMachine, &StandStateMachine);

    static const int32_t kStates[] = {0, 0x1e, 0x1f, 0x20};
    enum { kNoController, kRunsNow, kDefers, kControllers };
    for (uint32_t seed = 0; seed < 2 * 2 * std::size(kStates) * kControllers; ++seed) {
        Blob blobs[kSides];
        for (int side = 0; side < kSides; ++side) {
            ConfigureFakes();
            gMoreSteps = (seed & 1) != 0;
            const bool hasText = (seed & 2) != 0;
            gStateAfterStep = kStates[seed / 4 % std::size(kStates)];
            const uint32_t controller = seed / (4 * std::size(kStates));
            gHasGameState = controller != kNoController;
            gDeferSteps = controller == kDefers;

            alignas(Ctrl) unsigned char storage[sizeof(Ctrl)];
            Ctrl *c = ConstructAt(ctx, storage, side);
            c->mGlobals = reinterpret_cast<cITSGlobals *>(&F(kGlobals));
            c->mEdithObjectModule = reinterpret_cast<cIGZUnknown *>(&F(kEdithModule));
            const auto *text = hasText ? reinterpret_cast<const cIGZString *>(&F(kText)) : nullptr;
            const uint32_t flags = 0x200 + seed;
            const uint32_t finished = 0xabcd0000 + seed;
            if (side == 0)
                ctx.Original<void(__thiscall *)(void *, uint32_t, uint32_t, const cIGZString *)>(0xc3d316)(c, flags, finished, text);
            else
                c->Step(flags, finished, text);
            CaptureState(blobs[side], *c);
            CaptureEffects(blobs[side]);
            c->~Ctrl();
        }
        Compare(ctx, blobs, "Step", seed);
    }
}
