// Differential tests for what the main toolbar makes for itself: cTSUserToolHandler (src/ui/cTSUserToolHandler.size.cpp) and
// cTSMainToolbarEventSink (src/ui/cTSMainToolbarEventSink.size.cpp), each made by the code under test and driven through its
// own vtable; and the pairs of their vtables.
//
// UserToolHandler_Run: random calls on one handler: 0x76b963 (the constructor), 0x76c707 (QueryInterface; +0xc thunk 0x76c73f), 0x76c5eb (Start),
// 0x76cabe (Stop), 0x76bc91 (RegisterTool), 0x76bb96 (SetToolView), 0x76c8fe (UnregisterTool), 0x76cb76 (UpdateCurrentTool),
// 0x76c6a8 (DispatchQueued), 0x76bde1 (DoWinMessage), 0x76c00c (DoMessage), 0x76bade / 0x76bb77 (the destructor), and through
// them 0x76c03e, 0x76c07d, 0x76c0b8, 0x76c117, 0x76c179, 0x76c1d7, 0x76c1f7, 0x76c31d, 0x76c453, 0x76c589, 0x76c65c,
// 0x76c747, 0x76c804, 0x76c85a, 0x76c9ab, 0x76ccb8. Its tools, window, messages and services are fakes; the tools answer at
// random and now and then take themselves off their key. After each call the handler's maps and queues are compared.
// ToolbarEventSink_Run: 0x619413 (the constructor, over the base's 0x618e37), 0x61e3c4 (OnEvent), 0x61e4a1 (OnQuery), 0x61a260 /
// 0x61aa89 (the destructor, over the base's 0x61a05d).
// ToolbarEventSink_EventIds: 0x61af58 (GetEventIds), over our registry on both sides (0x61fea4 has a test of its own).
//
// Not compared: 0x619413: the sink's toolbar before SetToolbar: its last store is the vtable (0x619420), +8 stays unwritten.
#include "ui_main_toolbar_fixture.h"

#include "gz/cCanvasEvents.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZWin.h"
#include "gz/cGZMessageServer2.h"
#include "rz/StaticGetters.h"
#include "ui/cTSMainToolbarEventSink.h"
#include "ui/cTSUserToolHandler.h"

#include <memory>

namespace toolbar_tools_test {

using namespace toolbar_fx;
using Handler = cTSUserToolHandler;
using Layout = cTSUserToolHandlerLayout;

enum : unsigned { kFramework, kCommandLine, kWindows, kWindow, kServer, kCom, kArgument, kMessage, kTool = kMessage + 3, kFakeCount = kTool + 5 };
Wide gFakes[kFakeCount];
Wide &W(unsigned i) { return gFakes[i]; }

constexpr uint32_t kWinMgrCell = 0x10cc2e4, kDroppingCell = 0x10de924;
constexpr uint32_t kWindowManagerId = 0x5a4; // ServiceQueryHolder::QueryWithIdsA

std::mt19937 gRng;
uint32_t Draw(uint32_t n) { return static_cast<uint32_t>(gRng() % n); }

// An import slot of the image pointed at a fake for the scope.
struct ImportFake {
    void **slot;
    void *saved;
    ImportFake(uint32_t rva, void *fake) : slot(GameAddress<void *>(rva)), saved(*slot) { *slot = fake; }
    ~ImportFake() { *slot = saved; }
    ImportFake(const ImportFake &) = delete;
};
uint32_t gHeld; // the keys held: bits 0 to 2 the buttons, 4 to 6 Shift, Control and Alt
int16_t __stdcall FakeKeyState(int key)
{
    static constexpr struct { int key; uint32_t bit; } kKeys[] = {{1, 1}, {2, 2}, {4, 4}, {0x10, 0x10}, {0x11, 0x20}, {0x12, 0x40}};
    for (const auto &k : kKeys)
        if (k.key == key) return static_cast<int16_t>((gHeld & k.bit) != 0 ? 0x8001 : 1);
    return 1;
}
int __stdcall FakeSystemMetrics(int) { return 0; }
void *__cdecl GameNew(size_t size) { return ::operator new(size); }
void __cdecl GameDelete(void *block, size_t) { ::operator delete(block); }
void *__cdecl StandCom() { return &W(kCom); }

uint32_t PickKey()
{
    static constexpr uint32_t kModifiers[] = {0, 0, 0, Handler::kShiftKey, Handler::kControlKey, Handler::kAltKey,
                                              Handler::kShiftKey | Handler::kControlKey};
    static constexpr uint32_t kButtons[] = {0, 1, 1, 2, 4};
    return kModifiers[Draw(7)] | kButtons[Draw(5)] | (Draw(4) == 0 ? Handler::kAlwaysKey : 0u);
}

Handler *gHandler;

void BuildHandlerWorld()
{
    svcfx::ResetAll();
    for (unsigned i = 0; i < kFakeCount; ++i) {
        W(i).Reset(i);
        svcfx::AddRange(&W(i), sizeof(Wide), 0x70000000u | i << 16);
    }
    UseAsFramework(W(kFramework), W(kCommandLine), {{kWindowManagerId, Draw(8) ? &W(kWindows) : nullptr}, {cIGZMessageServer2::kIid, &W(kServer)}});
    W(kWindows).On<35>("pxx", [](uint32_t *a) { return *At<uint32_t>(a[1]) = Draw(0x20000), *At<uint32_t>(a[2]) = Draw(800), 1u; });
    W(kWindows).On<50>("xx", [](uint32_t *a) { return *At<uint32_t>(a[0]) *= 2, *At<uint32_t>(a[1]) += 3, 1u; });
    W(kServer).On<5>("pd", 1);
    W(kServer).On<6>("pd", 1);
    W(kCom).On<3>("ddx", [](uint32_t *a) { return Wide::Hand(Draw(8) ? &W(kTool + Draw(5)) : nullptr, a[2]); });
    for (unsigned i = 0; i < 5; ++i) {
        Wide &tool = W(kTool + i);
        tool.On<4>("p", [](uint32_t *) { return 0x100u | (Draw(8) != 0); });
        // A tool that shuts down may take another with it.
        tool.On<5>("", [](uint32_t *) {
            if (reinterpret_cast<const uint8_t *>(gHandler)[0x20] != 0 && Draw(6) == 0) // mStarted
                Ev(static_cast<cITSUserToolHandler *>(gHandler)->UnregisterTool(PickKey(), 0) & 0xff);
            return 1u;
        });
        tool.On<6>("p", [](uint32_t *) { return 0x100u | (Draw(12) != 0); });
        // Which tools and view the handler has by then: a tool may ask it.
        const auto logActive = [](uint32_t *) {
            uint32_t active[3];
            std::memcpy(active, reinterpret_cast<const uint8_t *>(gHandler) + 0x28, sizeof(active));
            Ev(Norm(active[0])), Ev(Norm(active[1])), Ev(active[2]);
            return 1u;
        };
        tool.On<7>("b", logActive);
        // What a tool does with an event: takes it or not, and may ask for its own end.
        const auto takeEvent = [i](uint32_t *) {
            if (Draw(8) == 0) Ev(static_cast<cITSUserToolHandler *>(gHandler)->UnregisterTool(PickKey(), Draw(2) ? 0x900 + i : 0) & 0xff);
            return 0x100u | Draw(2);
        };
        tool.On<8>("ddxb", [takeEvent](uint32_t *a) {
            Ev(At<const uint32_t>(a[2])[0]), Ev(At<const uint32_t>(a[2])[1]);
            return takeEvent(a);
        });
        tool.On<9>("dddb", takeEvent);
        tool.On<10>("pb", [](uint32_t *) { return 0x100u | Draw(2); });
        tool.On<11>("d", logActive);
        tool.On<12>("");
        tool.On<13>("");
        tool.On<14>("", [](uint32_t *) { return 0x100u | (Draw(12) == 0); });
        tool.On<15>("", 0x900 + i);
    }
    *GameAddress<void *>(kFrameworkCell) = &W(kFramework);
    *GameAddress<void *>(kWinMgrCell) = &W(kWindows);
    *GameAddress<uint8_t>(kDroppingCell) = 0;
    gHeld = 0;
}

void LogHandler(Blob &b, Handler &handler)
{
    const auto *const bytes = reinterpret_cast<const uint8_t *>(&handler);
    const auto word = [bytes](uint32_t offset) {
        uint32_t value;
        std::memcpy(&value, bytes + offset, 4);
        return value;
    };
    b.push_back(word(4));
    b.push_back(static_cast<uint32_t>(Layout::Tools(handler).size()));
    for (const auto &[key, entry] : Layout::Tools(handler)) {
        b.push_back(key);
        b.push_back(Norm(P(entry.mTool.Get())));
        b.push_back(entry.mView);
    }
    b.push_back(static_cast<uint32_t>(Layout::RemovedTools(handler).size()));
    for (const cITSUserTool *const tool : Layout::RemovedTools(handler)) b.push_back(Norm(P(tool)));
    b.push_back(bytes[0x20]);
    for (const uint32_t pointer : {0x24u, 0x28u, 0x2cu}) b.push_back(Norm(word(pointer)));
    b.push_back(word(0x30));
    b.push_back(word(0x34));
    b.push_back(bytes[0x38]);
    b.push_back(static_cast<uint32_t>(Layout::MouseEvents(handler).size()));
    for (const auto &event : Layout::MouseEvents(handler))
        for (const uint32_t w : {event.mType, event.mKey, static_cast<uint32_t>(event.mPosition[0]), static_cast<uint32_t>(event.mPosition[1])})
            b.push_back(w);
    for (const uint32_t id : Layout::MessageIds(handler)) b.push_back(id);
    b.push_back(static_cast<uint32_t>(Layout::Messages(handler).size()));
    for (const auto &queued : Layout::Messages(handler)) b.push_back(queued.mKey), b.push_back(Norm(P(queued.mMessage)));
}

WindowMessage DrawWindowMessage()
{
    static constexpr uint32_t kIds[] = {WindowMessage::kKeyDown,    WindowMessage::kKeyUp,      WindowMessage::kMouseDown,
                                        WindowMessage::kMouseDownR, WindowMessage::kMouseDownM, WindowMessage::kMouseUp,
                                        WindowMessage::kMouseUpR,   0xc,                        WindowMessage::kMouseMove,
                                        WindowMessage::kMouseMove,  WindowMessage::kMouseEnter, WindowMessage::kMouseExit,
                                        0x16,                       0x4d116b43};
    WindowMessage message{};
    message.id = Draw(20) ? kIds[Draw(14)] : Draw(0x30);
    message.param1 = static_cast<int32_t>(Draw(3) ? 0x10 + Draw(4) : gRng());
    message.param2 = static_cast<int32_t>(gRng());
    return message;
}

// One random call through the handler's faces.
void RunHandlerOp(Blob &b, Handler &handler)
{
    cITSUserToolHandler &face = handler;
    if (Draw(3) == 0) gHeld = gRng() & 0x77;
    switch (Draw(26)) {
    case 0: b.push_back(face.Start(Draw(8) ? As<cIGZUnknown>(&W(kWindow)) : nullptr)); break;
    case 1: if (Draw(3) == 0) b.push_back(face.Stop()); break;
    case 2: case 3: case 4: case 5: case 6: {
        const uint32_t key = PickKey(), toolClass = gRng();
        cIGZUnknown *const argument = Draw(2) ? As<cIGZUnknown>(&W(kArgument)) : nullptr;
        b.push_back(face.RegisterTool(key, toolClass, argument, Draw(3)));
        break;
    }
    case 7: case 8: {
        const uint32_t key = PickKey(), other = PickKey();
        b.push_back(face.SetToolView(key, other, Draw(3)));
        break;
    }
    case 9: {
        const uint32_t key = PickKey();
        b.push_back(face.UnregisterTool(key, Draw(2) ? 0x900 + Draw(5) : 0));
        break;
    }
    case 10: face.UpdateCurrentTool(); break;
    case 11: case 12: face.DispatchQueued(); break;
    case 13: case 14: {
        cIGZMessageTarget2 &target = handler;
        b.push_back(target.DoMessage(&W(kMessage + Draw(3))));
        break;
    }
    case 15: b.push_back(Norm(P(face.GetCurrentTool()))); break;
    case 16: {
        static constexpr uint32_t kIids[] = {1, cITSUserToolHandler::kIid, 0x452294aa, 0};
        cIGZUnknown *const from = Draw(2) ? static_cast<cIGZUnknown *>(static_cast<cITSUserToolHandler *>(&handler))
                                          : static_cast<cIGZUnknown *>(static_cast<cIGZMessageTarget2 *>(&handler));
        void *out = &out;
        b.push_back(from->QueryInterface(kIids[Draw(4)], &out));
        b.push_back(out ? P(out) - P(&handler) : 0);
        if (out) b.push_back(static_cast<cIGZUnknown *>(out)->Release());
        break;
    }
    case 24: { // a message for the key's tool, then for the one that is always asked
        gHeld &= 7;
        for (const uint32_t key : {0u, static_cast<uint32_t>(Handler::kAlwaysKey)}) b.push_back(face.RegisterTool(key, gRng(), nullptr, 0));
        b.push_back(static_cast<cIGZMessageTarget2 &>(handler).DoMessage(&W(kMessage)));
        face.DispatchQueued();
        break;
    }
    case 25: // removed tools stay while others are being dropped
        *GameAddress<uint8_t>(kDroppingCell) = 1;
        b.push_back(face.Start(Draw(2) ? As<cIGZUnknown>(&W(kWindow)) : nullptr));
        *GameAddress<uint8_t>(kDroppingCell) = 0;
        break;
    default: {
        const WindowMessage message = DrawWindowMessage();
        b.push_back(face.DoWinMessage(&message));
        break;
    }
    }
}


} // namespace toolbar_tools_test

using namespace toolbar_tools_test;

DIFF_TEST(UserToolHandler_Run, 0x76bde1)
{
    char flag[4];
    svcfx::gTrace = GetEnvironmentVariableA("TS2_TEST_TRACE", flag, sizeof(flag)) != 0;
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    for (const uint32_t cell : {kFrameworkCell, kWinMgrCell, kDroppingCell}) globals.SetWord(cell, *GameAddress<uint32_t>(cell));
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    shape::StandIn com(0x1ae18d, &GZCOM, &StandCom);
    ImportFake metrics(0xd9a4a4, reinterpret_cast<void *>(&FakeSystemMetrics));
    ImportFake async(0xd9a548, reinterpret_cast<void *>(&FakeKeyState));
    ImportFake state(0xd9a5a4, reinterpret_cast<void *>(&FakeKeyState));
    for (uint32_t seed = 1; seed <= 1500; ++seed) {
        Blob results[2];
        for (int side = 0; side < 2; ++side) {
            if (svcfx::gTrace) std::fprintf(stderr, "seed %u side %d\n", seed, side);
            gRng.seed(seed * 2654435761u + 3);
            BuildHandlerWorld();
            if (side == 1) {
                gHandler = new Handler;
            } else {
                void *const block = ::operator new(Handler::kSize);
                std::memset(block, 0xcd, Handler::kSize);
                gHandler = static_cast<Handler *>(ctx.Original<void *(__thiscall *)(void *)>(0x76b963)(block));
            }
            svcfx::AddRange(gHandler, Handler::kSize, 0x6c000000);
            Blob &b = results[side];
            static_cast<cITSUserToolHandler *>(gHandler)->AddRef();
            LogHandler(b, *gHandler);
            if (Draw(8)) b.push_back(static_cast<cITSUserToolHandler *>(gHandler)->Start(As<cIGZUnknown>(&W(kWindow))));
            for (uint32_t op = 0; op < 40; ++op) {
                if (svcfx::gTrace) std::fprintf(stderr, "op %u\n", op);
                Ev(0xbe900000u + op);
                RunHandlerOp(b, *gHandler);
                LogHandler(b, *gHandler);
            }
            if (Draw(2)) static_cast<cITSUserToolHandler *>(gHandler)->Stop();
            b.push_back(static_cast<cITSUserToolHandler *>(gHandler)->Release());
            for (const Wide &fake : gFakes) b.push_back(static_cast<uint32_t>(fake.refs));
            Finish(b);
        }
        if (!svcfx::Same(ctx, results[0], results[1], "handler", seed)) break;
    }
}

DIFF_TEST(ToolbarEventSink_Run, 0x61e3c4)
{
    using Sink = cTSMainToolbarEventSink;
    enum : unsigned { kToolbar, kManager, kSource, kListener, kCursor, kBegin, kEnd, kSinkFakeCount };
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    globals.SetWord(0x10dc5a8, P(&W(kManager)));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    for (uint32_t seed = 1; seed <= 4000; ++seed) {
        Blob results[2];
        for (int side = 0; side < 2; ++side) {
            gRng.seed(seed * 2654435761u + 7);
            svcfx::ResetAll();
            for (unsigned i = 0; i < kSinkFakeCount; ++i) {
                W(i).Reset(i);
                svcfx::AddRange(&W(i), sizeof(Wide), 0x70000000u | i << 16);
            }
            W(kToolbar).On<21>("b");
            W(kToolbar).On<22>("b");
            W(kToolbar).On<23>("", Draw(4) - 1);
            W(kToolbar).On<93>("b");
            const uint32_t listened = Draw(2);
            W(kManager).On<5>("p");
            W(kManager).On<6>("p", 0x100u | listened);
            // Up to two listeners.
            static uint32_t left;
            W(kManager).On<10>("xpd", [](uint32_t *a) {
                left = Draw(3);
                for (unsigned i = 0; i < 3; ++i) At<uint32_t>(a[0])[i] = P(&W(kCursor + i)), ++W(kCursor + i).refs;
                return a[0];
            });
            W(kCursor).On<4>("p", [](uint32_t *) { return 0x100u | (left == 0); });
            W(kCursor).On<5>("x", [](uint32_t *a) {
                At<uint32_t>(a[0])[0] = P(&W(kListener)), At<uint32_t>(a[0])[1] = 0x5150 + left;
                return a[0];
            });
            W(kCursor).On<6>("", [](uint32_t *) { return left--; });
            W(kListener).On<4>("ddp", [](uint32_t *) { return 0x100u | (Draw(3) != 0); });
            Sink *sink;
            if (side == 1) {
                sink = new Sink;
            } else {
                void *const block = ::operator new(Sink::kSize);
                std::memset(block, 0xcd, Sink::kSize);
                sink = static_cast<Sink *>(ctx.Original<void *(__thiscall *)(void *)>(0x619413)(block));
            }
            svcfx::AddRange(sink, Sink::kSize, 0x6c000000);
            cITSMainToolbarEventSink &face = *sink;
            const auto word = [sink](unsigned i) { return reinterpret_cast<const uint32_t *>(sink)[i]; };
            Blob &b = results[side];
            b.push_back(word(1));
            b.push_back(face.AddRef());
            const bool hasToolbar = Draw(8) != 0;
            face.SetToolbar(hasToolbar ? As<cITSMainToolbar>(&W(kToolbar)) : nullptr);
            for (uint32_t op = 0; op < 4; ++op) {
                const uint32_t argument = Draw(3);
                cIGZUnknown *const source = As<cIGZUnknown>(&W(kSource));
                switch (hasToolbar ? Draw(4) : 3) {
                case 0: {
                    nGZGraphic4::cCanvasEvent event(Draw(10));
                    face.OnEvent(Sink::kActivationEvent, argument, &event, source);
                    break;
                }
                case 1: {
                    nGZGraphic4::cCanvasSizeMoveEvent event({}, Draw(16));
                    face.OnEvent(Sink::kSizeMoveEvent, argument, &event, source);
                    break;
                }
                case 2: face.OnEvent(Draw(2) ? nGZEvent::cConnectionChangedEvent::kType : Draw(2) ? Sink::kCanvasEvent : gRng(), argument, nullptr, source); break;
                default: b.push_back(face.OnQuery(gRng(), argument, nullptr)); break;
                }
                b.push_back(word(1));
            }
            b.push_back(Norm(word(2)));
            b.push_back(face.Release());
            for (unsigned i = 0; i < kSinkFakeCount; ++i) b.push_back(static_cast<uint32_t>(W(i).refs));
            Finish(b);
        }
        if (!svcfx::Same(ctx, results[0], results[1], "sink", seed)) break;
    }
}

DIFF_TEST(ToolbarEventSink_EventIds, 0x61af58)
{
    using Sink = cTSMainToolbarEventSink;
    using nGZEvent::cAttributeIDRange;
    svcfx::AllocatorScope allocator;
    nTS::behavior_copies::ResetMainToolbarRegistryForTest();
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    shape::CodePatch registry(0x61fea4, shape::CodeOf(&nTS::behavior_copies::MainToolbarRegistry));
    Blob results[2];
    Sink *const sink = new Sink;
    for (int side = 0; side < 2; ++side) {
        cAttributeIDRange range{};
        if (side == 1)
            range = static_cast<cITSMainToolbarEventSink *>(sink)->GetEventIds();
        else
            ctx.Original<cAttributeIDRange *(__thiscall *)(void *, cAttributeIDRange *)>(0x61af58)(sink, &range);
        Blob &b = results[side];
        b.push_back(range.mCurrent->IsEqual(range.mBegin));
        b.push_back(range.mBegin->IsEqual(range.mEnd));
        for (; !range.mCurrent->IsEqual(range.mEnd) && b.size() < 100; range.mCurrent->Next()) b.push_back(range.mCurrent->Get());
        for (nGZEvent::cIAttributeIDIterator *iterator : {range.mEnd, range.mBegin, range.mCurrent}) b.push_back(iterator->Release());
    }
    if (results[0].size() != 2 + 11 + 3) ctx.Fail("%u words, not the base's two events and the sink's nine", static_cast<unsigned>(results[0].size()));
    svcfx::Same(ctx, results[0], results[1], "ids", 0);
    delete sink;
    nTS::behavior_copies::ResetMainToolbarRegistryForTest();
}
