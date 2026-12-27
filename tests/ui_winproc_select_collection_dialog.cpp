// Differential tests for the dialog in which the player picks a collection for an item:
//   - cTSWinProcSelectCollectionDialog (0x1c bytes, vtable 0xe002f0, +8 0xe0035c)
//
// The world is tests/ui_winproc_collection_dialogs_fx.h. The catalog of the collections has tests of its own
// (tests/ui_winproc_collections_catalog.cpp): a small class of this file stands in for it on both sides.
// testselect: src/ui/CollectionDialogParts.size.cpp
#include "ui_winproc_collection_dialogs_fx.h"
#include "vt_pairs.h"

#include "ui/cTSWinProcCollectionsCatalog.h"
#include "ui/cTSWinProcSelectCollectionDialog.h"

#include <cstdint>
#include <functional>
#include <new>
#include <string>

using Dialog = cTSWinProcSelectCollectionDialog;

namespace invfx {

template <> const Facts &FactsFor<Dialog>()
{
    static const Facts facts{Dialog::kSize, 0x7bb687, 0x7bb6d3, false, &cTSWinProcSelectCollectionDialog_Constructor,
                             {{0, Dialog::kOriginalVTable, 26}, {8, Dialog::kOriginalFaceVTable, 8}}};
    return facts;
}

} // namespace invfx

using namespace colldlg;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcSelectCollectionDialog+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcSelectCollectionDialog+8", Dialog::kOriginalFaceVTable, &Dialog::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kFace = 8;
constexpr uint32_t kIn = 0xa4, kElsewhere = 0xa5; // the two parts of the window
constexpr int32_t kCASPanelMode = 1;

// ---- the catalog -----------------------------------------------------------------------------------------------------

Bin *gSelected = nullptr; // the collection that the player has picked

// The catalog as the dialog knows it, with its face where the real one's is.
class FakeCatalog : public cTSWinProcGrid, public cITSWinProcCollectionsCatalog {
public:
    FakeCatalog() { Log("catalog made"); }
    ~FakeCatalog() noexcept override { Log("catalog gone"); }
    bool QueryInterface(uint32_t riid, void **ppv) override { return cTSWinProcGrid::QueryInterface(riid, ppv); }
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *) override
    {
        return Log("catalog attached to " + NameOf(U(window))), true;
    }
    uint32_t GetItemCount() override { return Unused(), 0; }
    bool PopulateCell(GridCell *, uint32_t) override { return Unused(), false; }
    bool CreateCell(ifaces::cIGZWin *, GridCell *) override { return Unused(), false; }

    ifaces::cIGZWin *GetWindow() override { return Unused(), nullptr; }
    void Refresh() override { Log("catalog.Refresh"); }
    void SetGridSize(uint32_t rows, uint32_t columns) override { Log("catalog.SetGridSize(" + X(rows) + "," + X(columns) + ")"); }
    void SetTypeMask(uint32_t types) override { Log("catalog.SetTypeMask(" + X(types) + ")"); }
    void SetItem(const CollectionItemId *item) override { Log("catalog.SetItem(" + KeyText(item) + ")"); }
    void SetShowsHidden(bool shows) override { Log("catalog.SetShowsHidden(" + N(shows) + ")"); }
    void SelectFirstWithoutItem(bool notify) override { Log("catalog.SelectFirstWithoutItem(" + N(notify) + ")"); }
    void Deselect(bool) override { Unused(); }
    void SetResizable(bool) override { Unused(); }
    void SetThumbnailMargins(int32_t, int32_t) override { Unused(); }
    void SetThumbnailScript(uint32_t) override { Unused(); }
    uint32_t GetSelectedTypeMask() override { return Unused(), 0; }
    uint32_t GetTypeMask() override { return Unused(), 0; }
    nTSCASCore::cITSBinInfo *GetSelectedBin() override { return Selected(); }
    nTSCASCore::cITSBinInfo *GetSelectedCollection() override { return Selected(); }
    uint32_t GetCollectionCount() override { return Unused(), 0; }

private:
    static void Unused() { Log("a slot of the catalog that the dialog does not use"); }
    static nTSCASCore::cITSBinInfo *Selected() { return reinterpret_cast<nTSCASCore::cITSBinInfo *>(gSelected); }
};
static_assert(sizeof(FakeCatalog) <= cTSWinProcCollectionsCatalog::kSize);
void *__fastcall StandNewCatalog(void *memory, void *) { return ::new (memory) FakeCatalog; }

struct SelectStands : DialogStands {
    shape::StandIn catalog{0x776d7e, const_cast<uint8_t *>(&cTSWinProcCollectionsCatalog_Constructor), &StandNewCatalog};
};

// ---- driving the dialog ----------------------------------------------------------------------------------------------

void AddControls(DialogParts &parts)
{
    gSelected = nullptr;
    parts.AddChild("catalogWindow", Dialog::kCatalogWindow);
    parts.AddChild("accept", 0xa2);
    parts.AddChild("cas", kIn);
    parts.AddChild("elsewhere", kElsewhere).flags = 1;
    parts.AddBin("chairs", 0x100);
    parts.world.scripts[Dialog::kScript] = &parts.window;
}
void LogDialog(Tested<Dialog> &dialog)
{
    const Dialog &d = *dialog.get();
    Log("running " + N(d.mIsRunning) + ", hidden " + N(d.mShowsHidden) + ", types " + X(d.mTypeMask) + ", window " +
        NameOf(U(d.mWindow.Get())) + (d.mCatalog ? ", catalog" : ", no catalog") + ", picked " +
        NameOf(dialog.CallFace<uint32_t>(kFace, 7)));
}
void SetUp(Tested<Dialog> &dialog)
{
    for (const uint32_t types : {0x500u, 0u, 0x100u}) {
        dialog.CallFace<void>(kFace, 5, types);
        LogDialog(dialog);
    }
    for (const bool shows : {true, false, true}) {
        dialog.CallFace<void>(kFace, 6, fuzz::DirtyBool(shows));
        LogDialog(dialog);
    }
}
bool Run(Tested<Dialog> &dialog)
{
    KeyWords item{{0x69da3f9f, 1, 0x700, 0}};
    return dialog.CallFace<bool>(kFace, 4, &item);
}

DIFF_TEST(cTSWinProcSelectCollectionDialog_Object, 0x7bb687) // and 0x7bb6d3, 0x7bb729, 0x7bb819
{
    SelectStands stands;
    CheckInterfaces<Dialog>(ctx, "select dialog", {cITSWinProcSelectCollectionDialog::kIid});
    const std::function<void(Dialog &, World &)> fill = [](Dialog &dialog, World &world) {
        Fill(world, dialog.mCatalog, "catalog"), Fill(world, dialog.mWindow, "window");
    };
    CheckDeleting<Dialog>(ctx, "select dialog", fill);
    CheckLifetime<Dialog>(ctx, "select dialog", fill, [](const Dialog &dialog) {
        Log("new:" + Names({dialog.mCatalog.Get(), dialog.mWindow.Get()}) + " " + N(dialog.mIsRunning) + N(dialog.mShowsHidden) +
            " " + X(dialog.mTypeMask));
    });
}

// 0x7bb9f5, 0x6eef25, 0x7bb85e, 0x7bb875, 0x7bb748 too
DIFF_TEST(cTSWinProcSelectCollectionDialog_LoadWindow, 0x7bb757)
{
    SelectStands stands;
    const auto load = [](Tested<Dialog> &dialog, DialogParts &parts) {
        SetUp(dialog);
        Log("load without controls " + N(dialog.CallFace<bool>(kFace, 3, static_cast<void *>(nullptr))));
        for (int i = 0; i < 2; ++i) { // the second catalog takes the first one's place
            Obj *controls = nullptr;
            Log("load " + N(dialog.CallFace<bool>(kFace, 3, &controls)));
            LogDialog(dialog);
            gSelected = parts.bins[0];
            SetUp(dialog);
            Detach(dialog, &parts.window);
            LogDialog(dialog);
            if (controls) --controls->refs;
        }
    };
    const auto with = [&](const std::string &what, const std::string &expected, const Build &change) {
        CompareDialogs<Dialog>(ctx, what, expected, [&](DialogParts &parts) { AddControls(parts), change(parts); }, load);
    };
    with("load", "catalog attached to catalogWindow", kPlain);
    with("load without an owner", "load 1", [](DialogParts &parts) { parts.window.parent = nullptr; });
    with("no script", "load 0", [](DialogParts &parts) { parts.world.scriptsLoad = false; });
    with("a script that fails", "load 0", [](DialogParts &parts) { parts.world.scriptsReport = false; });
    with("a script without a window", "load 0", [](DialogParts &parts) {
        parts.world.scripts.clear();
        parts.world.makePanel = [] { return nullptr; };
    });
    with("a window that takes no procedure", "load 0", [](DialogParts &parts) { parts.window.faces.erase(kIidWinGen); });
    with("no window for the catalog", "load 1", [](DialogParts &parts) { parts.RemoveChild(Dialog::kCatalogWindow); });
    CompareDialogs<Dialog>(ctx, "attached to nothing", "attached 0", &AddControls, [](Tested<Dialog> &dialog, DialogParts &) {
        Attach(dialog, nullptr);
        LogDialog(dialog);
    });
}

DIFF_TEST(cTSWinProcSelectCollectionDialog_Run, 0x7bb88c)
{
    SelectStands stands;
    const auto run = [](Tested<Dialog> &dialog, DialogParts &parts) {
        Log("not attached " + N(Run(dialog)));
        Attach(dialog, &parts.window);
        parts.world.modal = [&] {
            LogDialog(dialog);
            Log("again " + N(Run(dialog)));
            LogDialog(dialog);
        };
        for (Bin *selected : {static_cast<Bin *>(nullptr), parts.bins[0]}) {
            gSelected = selected;
            Log("ran " + N(Run(dialog)));
            LogDialog(dialog);
        }
        dialog->mCatalog = nullptr;
        Log("ran without the catalog " + N(Run(dialog)));
        Detach(dialog, &parts.window);
    };
    const auto with = [&](const std::string &what, const std::string &expected, const Build &change) {
        CompareDialogs<Dialog>(ctx, what, expected, [&](DialogParts &parts) { AddControls(parts), change(parts); }, run);
    };
    with("run", "window.MoveTo(362,283)", kPlain);
    for (const uint32_t answer : {0u, 0x100u, 0xffffffffu})
        with("run, answer " + X(answer), "ran ", [answer](DialogParts &parts) { parts.answer = answer; });
    with("run, wider than the screen", "window.MoveTo(-", [](DialogParts &parts) { // and rounded towards 0
        parts.window.width = 1027, parts.window.height = 770;
    });
    with("run in CAS", "cas.SetFlag(0x1,1)", [](DialogParts &parts) { parts.panelMode = kCASPanelMode; });
    with("run in another mode", "runs window", [](DialogParts &parts) { parts.panelMode = 2; });
    with("run without the toolbar", "runs window", [](DialogParts &parts) { parts.world.cells.Set(0x10cc28c, nullptr); });
    with("run without a main window", "runs window", [](DialogParts &parts) { parts.world.mainWindow = nullptr; });
    with("run without the window manager", "ran 0", [](DialogParts &parts) {
        parts.world.cells.Set(0x10f51ac, nullptr);
        parts.world.services.erase({0xa417445e, 0x5a4});
    });
}

DIFF_TEST(cTSWinProcSelectCollectionDialog_Commands, 0x7bbac3) // and 0x7bba91
{
    SelectStands stands;
    for (const bool attached : {true, false}) {
        CompareDialogs<Dialog>(ctx, "commands", "answer 1", &AddControls, [attached](Tested<Dialog> &dialog, DialogParts &parts) {
            if (attached) Attach(dialog, &parts.window);
            for (Win *window : {&parts.window, static_cast<Win *>(nullptr)}) {
                for (const uint32_t button : {0xa1u, 0xa2u, 0xa3u, 0u}) {
                    Tell(dialog, 13, window, WindowMessage::kCommand, kButtonClicked, button);
                    Tell(dialog, 13, window, WindowMessage::kCommand, 0x77, button);
                    Tell(dialog, 25, window, WindowMessage::kCommand, 0x77, button);
                }
            }
            for (Bin *selected : {parts.bins[0], static_cast<Bin *>(nullptr)}) {
                gSelected = selected;
                Tell(dialog, 13, &parts.window, WindowMessage::kCommand, cTSWinProcCollectionsCatalog::kSelectionChanged);
            }
            if (attached) Detach(dialog, &parts.window);
        });
    }
}

} // namespace
