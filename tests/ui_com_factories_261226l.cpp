// Differential tests for the COM class factories of the storytelling album's entry (nTSUI::cAlbumEntry), the screen
// grabber (nTSUI::cScreenGrabber) and the clothing dialog (cTSWinProcClothingDialog): the object's tables, its blocks, and
// that its last release destroys it. The classes' own tests are in tests/ui_album_thumbnails.cpp, ui_screen_grabber.cpp and
// ui_winproc_clothing_dialogs.cpp; how the sides are run: tests/ui_required_controls_fx.h. And of cTSWinTextLabel (vtables
// 0xde40a4 and 0xde417c; its hit test is in tests/ui_win_overrides.cpp), run by tests/factory_fixture.h.
#include "drawfx.h"
#include "factory_fixture.h"
#include "ui_album_widgets_fx.h"
#include "ui_required_controls_fx.h"
#include "vtable_faces.h"

#include "ui/cAlbumEntry.h"
#include "ui/cScreenGrabber.h"
#include "ui/cTSWinProcClothingDialog.h"
#include "ui/cTSWinTextLabel.h"

// Named, not taken from an object: a button's constructor makes a timer.
#define LABEL_TABLES(X)                                                                                                     \
    X(TextLabelVt, "??_7cTSWinTextLabel@@6BcIGZWinBtn@@@", 0xde40a4)                                                        \
    X(TextLabelWinVt, "??_7cTSWinTextLabel@@6BcGZWin@@@", 0xde417c)
VTFACES_TABLES(LABEL_TABLES);

namespace clothing_test {

DIFF_TEST(AlbumEntry_Create, 0x60a5ed)
{
    AlbumStands stands; // an entry is made at the time it is
    CheckFactory(ctx, 0x60a5ed, &nTSUI::cAlbumEntry::Create, 0, {{0, nTSUI::cAlbumEntry::kOriginalVTable}});
}
DIFF_TEST(ScreenGrabber_Create, 0x60de08)
{
    Stands stands;
    CheckFactory(ctx, 0x60de08, &nTSUI::cScreenGrabber::Create, 0, {{0, nTSUI::cScreenGrabber::kVTable}});
}
DIFF_TEST(ClothingDialog_Create, 0x6cdba6)
{
    using Dialog = cTSWinProcClothingDialog;
    Stands stands;
    CheckFactory(ctx, 0x6cdba6, &Dialog::Create, 0x160,
                 {{0, Dialog::kOriginalVTable},
                  {8, Dialog::kOriginalGridVTable},
                  {0xc, Dialog::kOriginalMsgTargetVTable},
                  {0x160, Dialog::kOriginalFaceVTable},
                  {0x164, Dialog::kOriginalObjectDialogVTable}});
}

} // namespace clothing_test

namespace {

#define LABEL_PAIR(n, sym, rva) {#n, rva, []() -> const void * { return &VTF_##n; }},
const vtpair::Entry kPairs[] = {LABEL_TABLES(LABEL_PAIR)};
REGISTER_VT_PAIRS(kPairs);

constexpr uint32_t kFrameworkCell = 0x10c9378;
constexpr uint32_t kWinMgrCell = 0x10f51ac;

drawfx::Fake gWinMgr, gKeyboard;

// The window manager a window finds when it is made: absent, or one that registers it and has a keyboard.
struct LabelServices {
    drawfx::Cells cells;

    LabelServices() { cells.Set(kFrameworkCell, 0u); }
    void operator()(uint32_t seed)
    {
        gWinMgr.Reset<fx_slots::cIGZWinMgr>(14);
        gKeyboard.Reset<fx_slots::cIGZWin>(15); // only its address is kept
        gWinMgr.Returns(3, &gKeyboard);
        for (unsigned slot = 4; slot < fx_slots::cIGZWinMgr.count; ++slot) {
            if (slot >= 29 && slot <= 31) gWinMgr.Returns(slot, 0u);
            else gWinMgr.AllowDefault(slot, "the manager knows no window and holds nothing");
        }
        cells.Set(kWinMgrCell, seed % 2 ? drawfx::P(&gWinMgr) : 0u);
    }
};

// From the factory, which runs the constructor, to the last release.
void CompareLabel(difftest::Context &ctx)
{
    const factoryfx::Factory factory{
        .label = "cTSWinTextLabel",
        .rva = 0x62a689,
        .ours = []() -> void * { return cTSWinTextLabel::Create(); },
        .size = sizeof(cTSWinTextLabel),
        .face = 0,
        .tables = {{0, cTSWinTextLabel::kVTable}, {4, cTSWinTextLabel::kWinVTable}},
        .pointers = {0x08, 0x0c, 0x58, 0x9c, 0xa4, 0xac}, // the manager, the keyboard, the children and three containers
        .ids = {cIGZWinBtn::kIID, 0x22ba0121, 1}};
    LabelServices services;
    factoryfx::Run(ctx, factory, 8, services);
}

} // namespace

DIFF_TEST(WinTextLabel_Constructor, 0x62a640) { CompareLabel(ctx); }
DIFF_TEST(WinTextLabel_Create, 0x62a689) { CompareLabel(ctx); }
