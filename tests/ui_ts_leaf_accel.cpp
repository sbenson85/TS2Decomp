// Differential tests for cTSUIAcceleratorManager (src/ui/cTSUIAcceleratorManager.*, standalone shape): the factory
// 0x724342 (the hooked entry; its constructor 0x72428d inside), QueryInterface 0x724562 (and the +8 thunk 0x72459f), the
// service slots, Shutdown 0x7245d8, the interface's slots (0x724385 LoadAcceleratorResource, 0x72452c AddAccelerator,
// 0x724397 RemoveAccelerator, 0x724311 AddNotifications, 0x7245a7 RemoveNotifications, 0x7243cc TranslateWindowMessage)
// and the destructor 0x7242d2 behind the deleting slot 0x7242f2.
//
// The original side is the original factory, ours the hooked adapter's object; both are driven by one script through
// their own vtables (our interface declarations, whose slots are the game's). The world is a set of fakes: three
// accelerator tables (each answering a window message with a game message, or not), a message server (the cell 0x10f519c:
// every message sent is logged by its words, and the window message wrapped in it), a message target for the
// notifications. LoadAcceleratorResource (0x74376f, the free function behind slot 3) is stood in on both sides.
#include "difftest.h"
#include "drawfx_core.h"
#include "free_recorder.h"
#include "gz/cIGZWin.h"
#include "rz/cRZMessage2Standard.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "ui/cTSUIAcceleratorManager.h"
#include "ui/cTSWinSceneGraph.h"
#include "vt_pairs.h"

#include <cstdint>
#include <cstring>
#include <new>
#include <random>

namespace {

template <class T, size_t Off> const void *OwnVTable()
{
    static const T probe{};
    const void *vt = nullptr;
    std::memcpy(&vt, reinterpret_cast<const uint8_t *>(&probe) + Off, sizeof(vt));
    return vt;
}

const vtpair::Entry kVtPairs[] = {
    {"cTSUIAcceleratorManager", cTSUIAcceleratorManager::kPrimaryVTable, &OwnVTable<cTSUIAcceleratorManager, 0>},
    {"cTSUIAcceleratorManager+8", cTSUIAcceleratorManager::kInterfaceVTable, &OwnVTable<cTSUIAcceleratorManager, 8>},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kTag = 0x7e300000;
constexpr uint32_t kMessageServerCell = 0x10f519c;
constexpr unsigned kTables = 3;

using Factory = cITSUIAcceleratorManager *(__cdecl *)();

constexpr drawfx::Slot Unsettled() { return {0, drawfx::Ret::Int, false, "", ""}; }
inline constexpr drawfx::Slot kServerSlots[] = {
    {2, drawfx::Ret::Int, true, "QueryInterface", "ui"},
    {0, drawfx::Ret::Int, true, "AddRef", ""},
    {0, drawfx::Ret::Int, true, "Release", ""},
    {1, drawfx::Ret::Int, true, "MessageSend", "W0"},
    Unsettled(),
    {2, drawfx::Ret::Int, true, "AddNotification", "au"},
    {2, drawfx::Ret::Int, true, "RemoveNotification", "au"},
};
inline constexpr drawfx::Iface kServer{"cIGZMessageServer2", 7, kServerSlots};

inline constexpr drawfx::Slot kTableSlots[] = {
    {2, drawfx::Ret::Int, true, "QueryInterface", "ui"},
    {0, drawfx::Ret::Int, true, "AddRef", ""},
    {0, drawfx::Ret::Int, true, "Release", ""},
    Unsettled(), Unsettled(), Unsettled(), Unsettled(), Unsettled(), Unsettled(), Unsettled(), Unsettled(),
    {2, drawfx::Ret::Int, true, "TranslateMessageToMessage", "W4W0"},
};
inline constexpr drawfx::Iface kTable{"cIGZWinKeyAccelerator", 12, kTableSlots};

inline constexpr drawfx::Slot kTargetSlots[] = {
    {2, drawfx::Ret::Int, true, "QueryInterface", "ui"},
    {0, drawfx::Ret::Int, true, "AddRef", ""},
    {0, drawfx::Ret::Int, true, "Release", ""},
};
inline constexpr drawfx::Iface kTarget{"cIGZMessageTarget2", 3, kTargetSlots};

drawfx::Fake gServer;
drawfx::Fake gTables[kTables];
drawfx::Fake gTarget;
uint32_t gAnswer[kTables];
uint32_t gOut[kTables][4];

// A message the server was handed: its counted words, flag byte, type and data, and the message it wraps (counted).
void NoteMessageAt(const char *label, const uint8_t *m)
{
    auto word = [&](unsigned at) { return *reinterpret_cast<const uint32_t *>(m + at); };
    drawfx::Note(label, {word(4), m[8], word(0xc), word(0x10), word(0x14), word(0x18), word(0x1c), word(0x20),
                         drawfx::Norm(word(0x24)), word(0x28)});
}
uint32_t OnSend(drawfx::Fake &, const uint32_t *args)
{
    const auto *m = reinterpret_cast<const uint8_t *>(uintptr_t(args[0]));
    NoteMessageAt("sent", m);
    const uint32_t inner = *reinterpret_cast<const uint32_t *>(m + 0x24);
    if (inner) NoteMessageAt("wrapped", reinterpret_cast<const uint8_t *>(uintptr_t(inner)));
    return 1;
}
uint32_t OnTranslate(drawfx::Fake &self, const uint32_t *args)
{
    const unsigned i = self.value[0];
    if (!gAnswer[i]) return 0;
    uint32_t *const out = reinterpret_cast<uint32_t *>(uintptr_t(args[1]));
    std::memcpy(out, gOut[i], sizeof(gOut[i]));
    return 1;
}

uint32_t gResources;
bool __cdecl StandLoadAccelerator(uint32_t resourceId, void **out)
{
    drawfx::Note("load resource", resourceId);
    *out = reinterpret_cast<void *>(uintptr_t(0xc9000000 + (++gResources << 4)));
    return (resourceId & 1) == 0;
}

void BuildWorld(drawfx::Cells &cells)
{
    gServer.Reset<kServer>(0x960);
    gServer.On(3, OnSend);
    gTarget.Reset<kTarget>(0x970);
    for (unsigned i = 0; i < kTables; ++i) {
        gTables[i].Reset<kTable>(0x980 + i);
        gTables[i].value[0] = i;
        gTables[i].On(11, OnTranslate);
    }
    gResources = 0;
    cells.Set(kMessageServerCell, &gServer);
}

void NoteRefs()
{
    drawfx::Note("refs", {uint32_t(gServer.refs), uint32_t(gTarget.refs), uint32_t(gTables[0].refs),
                          uint32_t(gTables[1].refs), uint32_t(gTables[2].refs)});
}

} // namespace

DIFF_TEST(TSUIAcceleratorManager, 0x724342)
{
    svcfx::AllocatorScope allocator;
    shape::StandIn load{0x74376f, &LoadAcceleratorResource, &StandLoadAccelerator};
    const uint32_t ids[] = {WindowMessage::kKeyDown, WindowMessage::kKeyUp, WindowMessage::kCommand, 0x16, 0};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        auto side = [&](bool ours) {
            std::mt19937 rng(seed);
            drawfx::Cells cells;
            return drawfx::Side([&] { BuildWorld(cells); }, [&] {
                // Both factories answer the +8 interface face (null stays null).
                cITSUIAcceleratorManager *const api = ours ? cTSUIAcceleratorManagerAdapters::Create()
                                                           : ctx.Original<Factory>(0x724342)();
                if (!api) return;
                auto *const manager = reinterpret_cast<cTSUIAcceleratorManager *>(reinterpret_cast<uint8_t *>(api) - 8);
                drawfx::AddRange(manager, cTSUIAcceleratorManager::kObjectSize, kTag);
                cITSUIService *const service = static_cast<cITSUIService *>(manager);
                drawfx::Note("hold", service->AddRef());
                const int steps = 3 + int(rng() % 24);
                for (int step = 0; step < steps; ++step) {
                    const unsigned op = rng() % 12;
                    switch (op) {
                    case 0:
                    case 1:
                    case 2: {
                        const unsigned pick = rng() % (kTables + 1);
                        api->AddAccelerator(pick == kTables ? nullptr : reinterpret_cast<cIGZWinKeyAccelerator *>(&gTables[pick]),
                                            rng() % 2 != 0);
                        break;
                    }
                    case 3:
                        api->RemoveAccelerator(reinterpret_cast<cIGZWinKeyAccelerator *>(&gTables[rng() % kTables]));
                        break;
                    case 4:
                    case 5:
                    case 6:
                    case 7: {
                        for (unsigned i = 0; i < kTables; ++i) {
                            gAnswer[i] = rng() % 2;
                            for (uint32_t &w : gOut[i]) w = rng() % 4 ? rng() % 0x400 : rng();
                        }
                        WindowMessage message;
                        message.id = ids[rng() % 5];
                        message.param1 = int32_t(rng() % 3 ? rng() % 0x200 : rng());
                        message.param2 = int32_t(rng() % 3 ? rng() % 0x80 : rng());
                        message.param3 = rng() % 5;
                        drawfx::Note("translate", api->TranslateWindowMessage(&message) ? 1u : 0u);
                        break;
                    }
                    case 8: {
                        const uint32_t types[3] = {uint32_t(rng() % 0x100), uint32_t(rng()), uint32_t(rng() % 4)};
                        const int32_t count = int32_t(rng() % 4);
                        api->AddNotifications(reinterpret_cast<cIGZMessageTarget2 *>(&gTarget), types, count);
                        break;
                    }
                    case 9: {
                        const uint32_t types[3] = {uint32_t(rng() % 0x100), uint32_t(rng()), uint32_t(rng() % 4)};
                        const int32_t count = int32_t(rng() % 4);
                        api->RemoveNotifications(reinterpret_cast<cIGZMessageTarget2 *>(&gTarget), types, count);
                        break;
                    }
                    case 10: {
                        void *table = reinterpret_cast<void *>(uintptr_t(0xc7000000));
                        const bool yes = api->LoadAcceleratorResource(uint32_t(rng() % 6), &table);
                        drawfx::Note("load", {yes ? 1u : 0u, drawfx::Norm(drawfx::P(table))});
                        break;
                    }
                    default: {
                        const unsigned pick = rng() % 6;
                        if (pick == 0) {
                            drawfx::Note("init", service->Init() ? 1u : 0u);
                            drawfx::Note("tick", service->OnTick(uint32_t(rng())) ? 1u : 0u);
                        } else if (pick == 1) {
                            drawfx::Note("shutdown", service->Shutdown() ? 1u : 0u);
                        } else {
                            const uint32_t iids[] = {1, cITSUIAcceleratorManager::kIid, cITSUIService::kIid, 0, 0x834c471e,
                                                     0xeca00998};
                            void *out = reinterpret_cast<void *>(uintptr_t(0xc7000000));
                            const bool yes = (rng() % 2 ? static_cast<cIGZUnknown *>(service)
                                                        : static_cast<cIGZUnknown *>(api))
                                                 ->QueryInterface(iids[rng() % 6], &out);
                            drawfx::Note("qi", {yes ? 1u : 0u, drawfx::Norm(drawfx::P(out))});
                            if (yes) service->Release();
                        }
                        break;
                    }
                    }
                    NoteRefs();
                }
                // The tables held now (counted) let go with the last Release (the destructor does not shut down: the held
                // tables are released by the list's destructor or not at all, as the original does).
                drawfx::Note("add ref", service->AddRef());
                drawfx::Note("release", service->Release());
                difftest::FreeRecorder rec;
                drawfx::Note("last", service->Release());
                rec.Stop();
                size_t sizes[16];
                const size_t n = rec.SortedSizes(sizes, 16);
                drawfx::Note("frees", uint32_t(n));
                for (size_t i = 0; i < n; ++i) drawfx::Note("freed", uint32_t(sizes[i]));
                NoteRefs();
            });
        };
        auto a = side(false);
        auto b = side(true);
        if (!drawfx::Same(ctx, a.first, b.first, "accelerator manager", seed, a.second.empty() ? b.second : a.second)) return;
    }
}
