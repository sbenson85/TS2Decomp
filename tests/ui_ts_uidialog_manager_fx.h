#pragma once
// What the tests of the UI's dialog manager (tests/ui_ts_uidialog_manager.cpp) and of the welcome dialog
// (tests/ui_winproc_sims2_intro_dialog.cpp) share, on top of the inventory's world (tests/ui_inventory_fx.h).
#include "code_patch.h"
#include "ui_inventory_routes.h"

#include "gz/cGZAny.h"
#include "gz/cGZPropertySet.h"
#include "gz/cGZScriptableControlSet.h"
#include "ui/cTSWinProcSims2IntroDialog.h"

#include <cstdint>
#include <cstring>
#include <string>

namespace dlgmgrfx {

using namespace invfx;

// The game's settings with the welcome dialog's one.
struct Settings {
    bool value = true, isSet = true;
    explicit Settings(InventoryWorld &world)
    {
        // Slots 9 and 3 of the string-keyed property set. A property that is not there leaves the value as it was.
        world.settings.On<9, 2>([this](const uint32_t *a) {
            auto &out = *reinterpret_cast<gz::AnyBoolean *>(a[1]);
            Log("setting " + Key(a[0]) + ", " + N(out.mValue) + " without");
            if (isSet) out.mValue = value;
            return isSet;
        });
        world.settings.On<3, 2>([](const uint32_t *a) {
            Log("setting " + Key(a[0]) + " = " + N(reinterpret_cast<const gz::AnyBoolean *>(a[1])->mValue));
            return true;
        });
    }
    static std::string Key(uint32_t key) { return reinterpret_cast<const GZServiceString *>(key)->c_str(); }
};

// The slots of a window about its place that the shared one has not.
inline void AddAreaSlots(Win &window)
{
    window.On<55, 1>([&window](const uint32_t *a) {
        const int32_t area[] = {window.left, window.top, window.left + window.width, window.top + window.height};
        std::memcpy(reinterpret_cast<void *>(a[0]), area, sizeof area);
        return 0u;
    });
    window.On<62, 2>([&window](const uint32_t *a) {
        window.width = static_cast<int32_t>(a[0]);
        window.height = static_cast<int32_t>(a[1]);
        Log(window.name + ".SetSize(" + N(window.width) + "," + N(window.height) + ")");
        return 0u;
    });
    window.On<63, 1>([&window](const uint32_t *a) {
        const auto *const area = reinterpret_cast<const int32_t *>(a[0]);
        window.left = area[0], window.top = area[1];
        window.width = area[2] - area[0], window.height = area[3] - area[1];
        Log(window.name + ".SetAreaRect(" + N(area[0]) + "," + N(area[1]) + "," + N(area[2]) + "," + N(area[3]) + ")");
        return 0u;
    });
}

// A window with a text of its own.
struct Label : Win {
    cRZString text;
    Label(const std::string &label, uint32_t windowId, const std::string &itsText) : Win(label, windowId), text(itsText)
    {
        On<89, 0>([this](const uint32_t *) { return U(&text); });
    }
};

} // namespace dlgmgrfx
