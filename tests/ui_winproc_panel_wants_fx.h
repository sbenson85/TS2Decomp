#pragma once
// What the tests of the wants and fears panel and of its thumbnails share (tests/ui_winproc_panel_wants_and_fears.cpp,
// ui_winproc_panel_want_thumbnail.cpp), on top of tests/ui_winproc_panels_fx.h.
//
// fakes: cITSWantInstance, cITSWantDefinition, cITSObjectSelector, cITSWinAnimatedBMP
#include "ui_winproc_panels_fx.h"

#include "gz/cGZPersistResourceManager.h"
#include "ts/cTSWantInstance.h"
#include "ui/cITSWinAnimatedBMP.h"

#include <cstdint>
#include <cstring>
#include <string>

namespace ucpfx {

constexpr uint32_t kWantIid = 0xcd806eca;

struct FakeWant : Obj {
    Obj definition, target;
    Obj *targetObj = nullptr;
    bool isFear = false, isLocked = false, isFulfilled = false, isPortal = false;
    uint32_t level = 1, influence = 0, guid = 0x7001;
    WantInstanceParam param{};
    cRZString simArray;

    explicit FakeWant(const std::string &label) : Obj(label), definition(label + ".definition"), target(label + ".target")
    {
        faces[kWantIid] = this;
        // Only al is a predicate's answer.
        const auto answer = [](bool &value) { return [&value](const uint32_t *) { return 0xabcdef00u | (value ? 1u : 0u); }; };
        On<6, 4>([this](const uint32_t *a) {
            const std::string text = name + " with " + N(a[1] & 0xff) + "," + N(a[2] & 0xff) + "," + N(a[3] & 0xff);
            reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString(text));
            return 0u;
        });
        On<8, 1>([](const uint32_t *a) { return Key(a[0], 1); });
        On<9, 1>([](const uint32_t *a) { return Key(a[0], 2); });
        On<10, 0>([this](const uint32_t *) { return level + 10; });
        On<12, 0>([this](const uint32_t *) { return U(&definition); });
        Get<13>(guid);
        On<14, 0>([this](const uint32_t *) { return U(&param); });
        GetObj<17>(targetObj);
        On<22, 0>(answer(isLocked));
        On<23, 0>(answer(isFulfilled));
        On<29, 1>([this](const uint32_t *a) {
            isLocked = (a[0] & 0xff) != 0;
            Log(name + ".SetLocked(" + N(isLocked) + ")");
            return 0u;
        });
        definition.Get<7>(influence);
        definition.On<8, 0>(answer(isFear));
        definition.Get<9>(level);
        definition.On<15, 0>([this](const uint32_t *) { return U(&simArray); });
        target.On<38, 0>(answer(isPortal));
    }

private:
    // A structure is returned through a hidden first argument.
    static uint32_t Key(uint32_t out, uint32_t kind)
    {
        const cGZPersistResourceKey key{kind, kind + 1, kind + 2, kind + 3};
        std::memcpy(reinterpret_cast<void *>(out), &key, sizeof key);
        return out;
    }
};

struct Animation : Control {
    bool isRunning = false;
    uint32_t duration = 0;
    Animation(PanelsWorld &world, const std::string &label, uint32_t id, uint32_t time = 0)
        : Control(label, id, cITSWinAnimatedBMP::kIid), duration(time)
    {
        world.Shown(window);
        world.watched.push_back(this);
        On<5, 2>([this](const uint32_t *a) {
            Log(name + ".SetFaceFlag(" + N(a[0]) + "," + N(a[1] & 0xff) + ")");
            return 0u;
        });
        On<16, 0>([this](const uint32_t *) { return Log(name + ".Start"), 0u; });
        On<17, 0>([this](const uint32_t *) { return Log(name + ".Stop"), 0u; });
        On<18, 1>([this](const uint32_t *a) {
            Log(name + ".SetAnimationFilename(" + reinterpret_cast<const char *>(a[0]) + ")");
            return 0u;
        });
        On<21, 0>([this](const uint32_t *) { return 0xabcdef00u | (isRunning ? 1u : 0u); }); // only al
        Get<24>(duration);
    }
};

// The messages a window is sent.
inline void LogsMessages(Win &window)
{
    window.On<3, 1>([&window](const uint32_t *a) {
        const auto *const message = reinterpret_cast<const uint32_t *>(a[0]);
        Log(window.name + ".DoMessage(" + X(message[0]) + "," + NameOf(message[1]) + "," + X(message[2]) + "," +
            X(message[3]) + ")");
        return 1u;
    });
}

} // namespace ucpfx
