// Differential tests for the free helpers of the main window procedure (cTSWinProcMain): 0x18b080, which switches the game
// between a window with a caption and one that covers the screen (src/gz/GraphicHelpers.h), and the three service getters
// 0x20dc22, 0x61380c and 0x613831 (QueryServiceInto, src/rz/ServiceGetters.h).
//
// fakes: cIGraphicSystemDX, cIDeviceDX, cICanvasW32Behavior, cIGZFrameWork
#include "ui_vacation_dialogs_fx.h"

#include "gz/GraphicHelpers.h"
#include "gz/cDeviceDX.h"
#include "rz/ServiceGetters.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <string>
#include <vector>

using namespace vacdlg;

namespace {

constexpr uint32_t kDesktopModeCell = 0x10ca868, kGraphicSystemCell = 0x10ca87c, kFrameworkCell = 0x10c9378;
constexpr uint32_t kSettingsWords = sizeof(nGZGraphic4::cDeviceSettings) / 4;

struct Device : Obj {
    uint32_t settings[kSettingsWords];
    bool isReady = true;
    std::vector<bool> answers; // to ApplySettings, one after another

    explicit Device(const std::string &label) : Obj(label)
    {
        On<22, 1>([this](const uint32_t *a) { return Log(name + ".SetCreationBlocked(" + N(a[0] & 0xff) + ")"), 0u; });
        On<23, 1>([this, next = size_t{0}](const uint32_t *a) mutable {
            const auto *const words = reinterpret_cast<const uint32_t *>(a[0]);
            std::string line = name + ".ApplySettings(";
            for (uint32_t i = 0; i < kSettingsWords; ++i) line += X(words[i]) + " ";
            Log(line + ")");
            return bool(answers.at(next++));
        });
        On<24, 0>([this](const uint32_t *) { return Log(name + ".OnDeviceLost"), 0u; });
        On<33, 1>([this](const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(a[0]), settings, sizeof settings);
            return a[0];
        });
        Get<35>(isReady);
    }
};

struct Graphics {
    uiworld::Cells cells;
    Obj framework{"framework"}, system{"system"}, canvas{"canvas"};
    Device devices[2] = {Device("device0"), Device("device1")};
    int32_t current = 0, windowDevice = 0;
    bool isCaptionless = false;

    explicit Graphics(difftest::Context &ctx) : cells(ctx)
    {
        framework.On<5, 3>([this](const uint32_t *a) {
            Obj *service = nullptr;
            if (a[0] == 0x85522803 && a[1] == 0xa55227bb) service = &system;
            if (a[0] == 0xfb6372ee && a[1] == 0x5b637209) service = &canvas;
            if (service) ++service->refs;
            Put(a[2], service);
            return service != nullptr;
        });
        system.Get<21>(current);
        system.Get<22>(windowDevice);
        system.On<24, 1>([this](const uint32_t *a) { return U(&devices[a[0]]); });
        system.On<15, 1>([this](const uint32_t *a) {
            current = static_cast<int32_t>(a[0]);
            return Log("SetCurrentDevice(" + N(current) + ")"), 0u;
        });
        canvas.Get<35>(isCaptionless);
        canvas.On<15, 2>([this](const uint32_t *a) {
            return Log("Show(" + X(a[0]) + "," + N(a[1] & 0xff) + ")"), 0u;
        });
        cells.Set(kFrameworkCell, &framework);
        cells.Set(kGraphicSystemCell, &system);
        gLog.clear();
    }
};

template <uint32_t Service, uint32_t Iid> void CheckQuery(difftest::Context &ctx, uint32_t rva)
{
    using Fn = void **(__fastcall *)(void **);
    for (int state = 0; state < 3; ++state) { // no framework, no such service, the service
        std::vector<std::string> original;
        for (const Fn query : {ctx.Original<Fn>(rva), static_cast<Fn>(&QueryServiceInto<Service, Iid>)}) {
            uiworld::Cells cells(ctx);
            Obj framework("framework"), service("service");
            framework.On<5, 3>([&](const uint32_t *a) {
                Log("asked for " + X(a[0]) + "," + X(a[1]) + ", there is " + X(*reinterpret_cast<uint32_t *>(a[2])));
                if (state == 2) Put(a[2], &service);
                return state == 2;
            });
            cells.Set(kFrameworkCell, state == 0 ? nullptr : &framework);
            gLog.clear();
            void *holder = reinterpret_cast<void *>(0x5a5a5a5a);
            const bool isHolder = query(&holder) == &holder; // before the holder is read
            Log(std::string(isHolder ? "the holder" : "another") + " with " + NameOf(U(holder)));
            if (original.empty()) original = gLog;
            else SameLogs(ctx, X(rva) + " state " + N(state), original, gLog);
        }
        ++ctx.cases;
        if (original.back() != (state == 2 ? "the holder with service" : "the holder with null"))
            ctx.Fail("%x: the original's %s", rva, original.back().c_str());
    }
}

} // namespace

DIFF_TEST(TSWinProcMain_ServiceGetters, 0x20dc22) // and 0x61380c, 0x613831
{
    CheckQuery<0x85522803, 0xa55227bb>(ctx, 0x20dc22);
    CheckQuery<0x67780399, 0x477803bc>(ctx, 0x61380c);
    CheckQuery<0x6778039a, 0x477803bd>(ctx, 0x613831);
}

DIFF_TEST(ToggleWindowCaption, 0x18b080)
{
    using Fn = bool(__cdecl *)();
    uint64_t moved = 0, restored = 0, lost = 0, notReady = 0;
    for (uint32_t seed : fuzz::Seeds(300)) {
        std::vector<std::string> original;
        for (const Fn toggle : {ctx.Original<Fn>(0x18b080), &nGZGraphic4::ToggleWindowCaption}) {
            Graphics graphics(ctx);
            std::mt19937 rng(seed);
            for (uint32_t word = 0; word < 5; ++word) graphics.cells.Set(kDesktopModeCell + 4 * word, uint32_t(rng()));
            for (Device &device : graphics.devices) {
                for (uint32_t &word : device.settings) word = rng();
                device.isReady = rng() % 8 != 0;
                for (int i = 0; i < 2; ++i) device.answers.push_back(rng() % 2 != 0);
            }
            graphics.current = static_cast<int32_t>(rng() % 9) / 4 - (rng() % 8 == 0); // mostly 0 or 1
            if (graphics.current > 1) graphics.current = -1;
            graphics.windowDevice = static_cast<int32_t>(rng() % 3) - 1;
            graphics.isCaptionless = rng() % 2 != 0;
            Log("answer " + N(toggle()));
            for (const Obj *object : {&graphics.system, &graphics.canvas}) Log(object->name + " has " + N(object->refs));
            if (!original.empty()) {
                SameLogs(ctx, "toggle, seed " + std::to_string(seed), original, gLog);
                continue;
            }
            original = gLog;
            int applied = 0;
            for (const std::string &line : original) {
                moved += line.find("SetCurrentDevice") == 0;
                applied += line.find("ApplySettings") != std::string::npos;
                lost += line.find("OnDeviceLost") != std::string::npos;
            }
            restored += applied == 2;
            notReady += applied == 0;
        }
    }
    fuzz::RequireOccurred(ctx, "the window was on another monitor", moved, 30);
    fuzz::RequireOccurred(ctx, "the old settings were put back", restored, 30);
    fuzz::RequireOccurred(ctx, "the device was lost", lost, 15);
    fuzz::RequireOccurred(ctx, "there was no device that is ready", notReady, 15);
}
