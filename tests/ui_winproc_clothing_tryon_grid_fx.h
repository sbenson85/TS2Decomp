#pragma once
// What the tests of the try-on dialog, its grid and its thumbnails (lane 261226z: tests/ui_winproc_clothing_tryon_grid.cpp,
// tests/ui_winproc_clothing_tryon_dialog.cpp) add to the sewing and clothing dialogs' world (tests/ui_sewing_dialogs_fx.h):
// the testing option "debugTryOnClothing" and the service the original thumbnail holds without asking it anything.
#include "ui_sewing_dialogs_fx.h"

#include "gz/cGZAny.h"
#include "gz/cGZPropertyManager.h"

namespace clothing_test {

// These classes have no adapters (the game never makes one), so what is called directly on our side is the body in our
// vtable.
inline Entry InTable(uint32_t rva, int face, int slot, const void *ownTable)
{
    return {rva, face, slot, static_cast<const void *const *>(ownTable)[slot]};
}

// The testing options. fakes: cIGZPropertyManagerString, cIGZPropertySetString
struct TestingOptions {
    Thing manager{"testing"}, options{"options"}, unasked{"unaskedService"}, uiServices{"uiServices"};
    bool cheats = false, hasOption = false, value = false;

    explicit TestingOptions(World &world)
    {
        for (Thing *t : {&manager, &options, &unasked, &uiServices}) world.Know(*t);
        manager.Get(&cIGZPropertyManagerString::GetPropertySet, [this] { return U(options.get()); });
        const auto isIt = [](uint32_t key) {
            const auto &text = *reinterpret_cast<const GZServiceString *>(key);
            return std::string(text.c_str()) == "debugTryOnClothing";
        };
        options.Get(&cIGZPropertySetString::HasProperty,
                    [this, isIt](const uint32_t *a) { return uint32_t(hasOption && isIt(a[0])); });
        options.Get(&cIGZPropertySetString::GetPropertyValue, [this, isIt](const uint32_t *a) {
            const bool found = hasOption && isIt(a[0]);
            if (found) reinterpret_cast<gz::AnyBoolean *>(a[1])->mValue = value;
            return uint32_t(found);
        });
        uiServices.Do(4, 0, [this](const uint32_t *) { return U(unasked.get()); });
        world.globals.Get(&cITSGlobals::TestingCheatsEnabled, [this] { return cheats; });
        world.cells.Set(kCellUIServices, uiServices.get());
        world.framework.Do(5, 3, [this, &world](const uint32_t *a) { // GetSystemService: the world's, and the options'
            if (a[0] == 0x0ac1887e && a[1] == 0x6bb22f38) return manager.HandOut(a[2]), Answered<bool>(1);
            if (a[0] != 0x441e5070 || a[1] != 0x54b7d5) return Answered<bool>(0);
            world.languages.HandOut(a[2]);
            return Answered<bool>(1);
        });
    }
};

} // namespace clothing_test
