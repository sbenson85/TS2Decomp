// Differential tests for the turn-ons page of the simology panel (docs/subsystems/ui-game/live-mode-panels.md):
//   - cTSWinProcPanelChemistry      (0x38 bytes, vtables 0xdfd750, +8 0xdfd7b8, +0x14 0xdfd7fc)
//   - cTSWinProcChemistryThumbnail  (0x1c bytes, vtable 0xdfd80c)
//
// How a scenario runs: tests/ui_winproc_live_panels_finish_fx.h. The panel makes real thumbnails. Only calls with an effect
// are logged.
//
// Slots of the panel: 0 0x789a11, 3 0x78977d, 5 0x78975e, 6 0x789df0, 7 0x789f76; at +8 4 0x7897b3 (a jump at 0x789a7d), 5
// 0x789a6d (at 0x789c57), 7 0x789c20, 10 0x789bb9; folded 8 0x77a218, 15 0x149cf0. Slots of the thumbnail: 5 0x78973f, 6
// 0x789c5f, 7 0x789f45, 13 0x789efa, 25 0x789a85; folded 26 0x75dcbd, 27 0x14a260, 28 0x46390, 29 0x145770.
//
// Narrowings:
//   - 0x7895ec: the head of the set of message ids (made at 0x789634, +0x20) is a node of its own on each side.
//   - 0x7895b3: the index (+0x08) is 0 in ours; the original sets only what follows it (from 0x7895d1 on), and nothing in
//     the panel sets it.
//   - 0x789c5f: a thumbnail's picture has an image: 0x789d4c uses it unchecked, as ours.
//   - 0x7897b3: with nobody selected the panel has a window: without its thumbnails, 0x7899cf reads from null. Ours shows
//     nothing then.
//   - 0x789bb9: asked with 0 or 1 in its low byte only; the original flips bit 0 alone (0x789bdd).
#include "ui_winproc_live_panels_b_fx.h"

#include "gz/cGZBuffer.h"
#include "ts/cTSAttractionManager.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSWinProcChemistryThumbnail.h"
#include "ui/cTSWinProcPanelChemistry.h"

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

using namespace livepb;
using Panel = cTSWinProcPanelChemistry;
using Thumbnail = cTSWinProcChemistryThumbnail;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcPanelChemistry+0", Panel::kOriginalVTable, &Panel::OwnVTable},
    {"cTSWinProcPanelChemistry+8", Panel::kOriginalFaceVTable, &Panel::OwnFaceVTable},
    {"cTSWinProcPanelChemistry+20", Panel::kOriginalPanelVTable, &Panel::OwnPanelVTable},
    {"cTSWinProcChemistryThumbnail+0", Thumbnail::kOriginalVTable, &Thumbnail::OwnVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const ClassFacts kPanelFacts{Panel::kSize,
                             0x7895ec,
                             0x7896ea,
                             {{0, Panel::kOriginalVTable, 25},
                              {8, Panel::kOriginalFaceVTable, 16},
                              {0x14, Panel::kOriginalPanelVTable, 3}}};
const ClassFacts kThumbnailFacts{Thumbnail::kSize, 0x7895b3, 0x78966d, {{0, Thumbnail::kOriginalVTable, 30}}};

} // namespace

namespace vacdlg {
template <> const ClassFacts &FactsOf<Panel>() { return kPanelFacts; }
template <> const ClassFacts &FactsOf<Thumbnail>() { return kThumbnailFacts; }
} // namespace vacdlg

namespace {

constexpr uint32_t kChemistryChanged = 0xfabce39a;
constexpr uint32_t kNoImage = 0x7003; // the icon that does not load

bool __cdecl StandResample(cIGZBuffer *target, cIGZBuffer *source, uint8_t zeroTransparent)
{
    return Log("ResampleBuffer(" + NameOf(U(target)) + "," + NameOf(U(source)) + "," + N(zeroTransparent) + ")"), true;
}

struct ChemistryStands {
    panelfx::PanelStands panel;
    shape::StandIn resample{0x74437e, &ui_image::ResampleBuffer, &StandResample};
};

struct ChemistryWorld : LivePanelWorld {
    Obj attractionManager{"attractionManager"};
    Obj *attractionManagerObj = &attractionManager;
    std::vector<cTSAttraction> attractions;
    std::map<int32_t, std::vector<uint32_t>> flagged; // what a person data word has, by its number
    std::set<uint32_t> missing;                       // thumbnails the panel's window does not have
    uint32_t cellCount = Panel::kThumbnailCount;      // the children from kFirstThumbnail on
    bool cellHasButton = true, cellHasPicture = true;

    explicit ChemistryWorld(difftest::Context &ctx) : LivePanelWorld(ctx)
    {
        for (uint16_t i = 0; i < 5; ++i) {
            attractions.push_back({i, static_cast<uint16_t>(i + 1), 0, 0, static_cast<uint16_t>(0x90 + i),
                                   static_cast<uint16_t>(i + 3), kTextGroup + i, 0x7000u + i, 1, "attraction"});
            Text_(kTextGroup + i, static_cast<uint16_t>(0x90 + i), static_cast<uint16_t>(i + 3), "attraction " + N(i));
        }
        globals.GetObj<19>(attractionManagerObj);
        attractionManager.On<7, 3>([this](const uint32_t *a) {
            const auto word = static_cast<int32_t>(a[0]);
            Log("flagged in " + X(a[0]) + ", " + X(a[1] & 0xffff));
            for (const uint32_t index : flagged[word])
                reinterpret_cast<cTSAttractionPtrVector *>(a[2])->push_back(&attractions[index]);
            return 0u;
        });
        for (const int32_t word : {kTurnOns1, kTurnOns2, kTurnOns3, kTurnOffs1, kTurnOffs2, kTurnOffs3}) {
            flagged[word];
            sim.data[word] = static_cast<uint16_t>(0x8100 + word);
        }
        flagged[kTurnOns1] = {0}, flagged[kTurnOns3] = {1}, flagged[kTurnOffs2] = {2};
        makeOther = [this](uint32_t classId, uint32_t iid) -> Obj * {
            return classId == cGZBuffer::kClassId && iid == cIGZBuffer::kIid ? &NewCanvas("copy") : nullptr;
        };
        watched.push_back(&attractionManager);
    }
    Canvas &NewCanvas(const std::string &label)
    {
        difftest::NotCounted quiet;
        Canvas &canvas = Make<Canvas>(label, 40, 30);
        canvas.bounds[0] = 3, canvas.bounds[1] = 4;
        canvas.On<11, 1>([&canvas](const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(a[0]), canvas.bounds, sizeof canvas.bounds);
            return a[0];
        });
        return canvas;
    }
    // A thumbnail's window with its parts.
    Win &AddCell(Win &parent, const std::string &label, uint32_t id)
    {
        difftest::NotCounted quiet;
        Win &cell = AddWin(parent, label, id);
        if (cellHasButton) AddControl<Button>(cell, label + ".button", Thumbnail::kButton);
        if (cellHasPicture) AddControl<Bitmap>(cell, label + ".picture", Thumbnail::kPicture).image = &NewCanvas(label + ".image");
        return cell;
    }
    void AddCells()
    {
        difftest::NotCounted quiet;
        AddLooks(window);
        for (uint32_t i = 0; i < cellCount; ++i)
            if (missing.count(i) == 0) AddCell(window, "cell" + N(static_cast<int32_t>(i)), Panel::kFirstThumbnail + i);
    }
};

using ThumbnailCalls = Calls<Thumbnail, ChemistryWorld>;
using PanelCalls = Calls<Panel, ChemistryWorld>;
using Tweak = std::function<void(ChemistryWorld &)>;
const Tweak kAsItIs = [](ChemistryWorld &) {};

void LogThumbnail(ThumbnailCalls &call)
{
    Log("window " + NameOf(U(call->mWindow.Get())) + " " + NameOf(call.Slot<uint32_t>(29)) + ", button " +
        NameOf(U(call->mButton.Get())) + ", picture " + NameOf(U(call->mPicture.Get())) + ", image " +
        NameOf(U(call->mImage.Get())));
}

} // namespace

// ---- the thumbnail ---------------------------------------------------------------------------------------------------

DIFF_TEST(TSChemistryThumbnail_Lifetime, 0x7895b3) // and 0x78966d, 0x78973f
{
    ChemistryStands stands;
    livefin::CheckConstructed<Thumbnail>(ctx, {0x08});
    livefin::CheckDeleted<Thumbnail>(ctx, 5, nullptr);
    Play<Thumbnail, ChemistryWorld>(ctx, "the destructor lets go", "copy released", kAsItIs, [](ThumbnailCalls &call) {
        call.Attach(&call.world.AddCell(call.world.window, "cell", 1));
        gLogReleases = true;
    });
}

DIFF_TEST(TSChemistryThumbnail_Attach, 0x789c5f) // and 0x789f45
{
    ChemistryStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"no button", [](ChemistryWorld &w) { w.cellHasButton = false; }},
        {"no picture", [](ChemistryWorld &w) { w.cellHasPicture = false; }},
    };
    for (const auto &[what, tweak] : variants) {
        Play<Thumbnail, ChemistryWorld>(ctx, what, "attached true", tweak, [](ThumbnailCalls &call) {
            Log("attached " + B(call.Attach(nullptr)));
            LogThumbnail(call);
            Win &cell = call.world.AddCell(call.world.window, "cell", 1);
            Log("attached " + B(call.Attach(&cell)));
            LogThumbnail(call);
            gLogReleases = true;
            Log("detached " + B(call.Detach(&cell)));
            gLogReleases = false;
            LogThumbnail(call);
        });
    }
}

DIFF_TEST(TSChemistryThumbnail_Attraction, 0x789a85)
{
    ChemistryStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", [](ChemistryWorld &w) { w.missingImages.insert(kNoImage); }},
        {"no button", [](ChemistryWorld &w) { w.cellHasButton = false; }},
        {"no picture", [](ChemistryWorld &w) { w.cellHasPicture = false; }},
    };
    for (const auto &[what, tweak] : variants) {
        Play<Thumbnail, ChemistryWorld>(ctx, what, "cell.SetFlag(0x1,1)", tweak, [](ThumbnailCalls &call) {
            const auto show = [&call](const cTSAttraction *attraction) {
                Log("attraction " + (attraction ? N(static_cast<int32_t>(attraction->mIndex)) : std::string("none")));
                call.Slot<void>(25, attraction);
            };
            show(&call.world.attractions[0]); // without a window
            call.Attach(&call.world.AddCell(call.world.window, "cell", 1));
            show(&call.world.attractions[1]);
            show(&call.world.attractions[3]); // its icon may be missing
            show(nullptr);
        });
    }
}

DIFF_TEST(TSChemistryThumbnail_Command, 0x789efa)
{
    ChemistryStands stands;
    for (const bool hasButton : kBools) {
        Play<Thumbnail, ChemistryWorld>(ctx, hasButton ? "as it is" : "no button", "post to panel 0x3,0x8fa2f113,0x7,0x55",
                                       [hasButton](ChemistryWorld &w) { w.cellHasButton = hasButton; }, [](ThumbnailCalls &call) {
            Win &cell = call.world.AddCell(call.world.window, "cell", 0x55);
            call.Slot<void>(26, 1u); // without a button
            call.Attach(&cell);
            call.Slot<void>(27, 7u);
            Log("index " + N(call.Slot<int32_t>(28)));
            for (const uint32_t selected : {0u, 1u, 0x100u}) call.Slot<void>(26, selected);
            for (const uint32_t command : {kClicked, kClicked + 1})
                Log("answer " + B(call.Send(13, &cell, WindowMessage::kCommand, command, Thumbnail::kButton)));
        });
    }
}

// ---- the panel -------------------------------------------------------------------------------------------------------

namespace {

void LogPanel(PanelCalls &call)
{
    std::string line = "window " + NameOf(U(call->mWindow.Get())) + ", thumbnails";
    for (const auto &thumbnail : call->mThumbnails)
        line += " " + (thumbnail ? NameOf(U(thumbnail->mWindow.Get())) : std::string("none"));
    Log(line);
}

} // namespace

DIFF_TEST(TSPanelChemistry_Lifetime, 0x7895ec) // and 0x7896ea, 0x78975e, 0x789a11
{
    ChemistryStands stands;
    livefin::CheckConstructed<Panel>(ctx, {0x20});
    livefin::CheckDeleted<Panel>(ctx, 5, [](Panel &panel) { panel.mWindowMessages.mIds.insert(5); });
    livefin::CheckInterfaces<Panel, ChemistryWorld>(
        ctx, {cITSWinProcPanelChemistry::kIid, livefin::kSubPanelIid, 1u, livefin::kWinProcIid, livefin::kMessageTarget2Iid, 0u});
    Play<Panel, ChemistryWorld>(ctx, "message ids", "window id 0xfabce39a", kAsItIs, [](PanelCalls &call) {
        for (const uint32_t id : call->mWindowMessages.mIds) Log("window id " + X(id));
        Log("+0x34 " + N(call->mUnidentified34));
    });
    Play<Panel, ChemistryWorld>(ctx, "the destructor lets go", "cell2.picture released", kAsItIs, [](PanelCalls &call) {
        call.world.AddCells();
        call.Attach(&call.world.window);
        gLogReleases = true;
    });
}

DIFF_TEST(TSPanelChemistry_Attach, 0x789df0) // and 0x789f76
{
    ChemistryStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"a thumbnail is missing", [](ChemistryWorld &w) { w.missing = {1}; }},
        {"no thumbnails", [](ChemistryWorld &w) { w.missing = {0, 1, 2}; }},
        {"a child past the last thumbnail", [](ChemistryWorld &w) { w.cellCount = Panel::kThumbnailCount + 1; }},
    };
    for (const auto &[what, tweak] : variants) {
        Play<Panel, ChemistryWorld>(ctx, what, "add windowTarget 0xfabce39a", tweak, [](PanelCalls &call) {
            call.world.AddCells();
            Log("attached " + B(call.Attach(nullptr)));
            LogPanel(call);
            Log("attached " + B(call.Attach(&call.world.window)));
            LogPanel(call);
            Log("detached " + B(call.Detach(&call.world.window)));
            LogPanel(call);
        });
    }
}

DIFF_TEST(TSPanelChemistry_Attractions, 0x7897b3) // and 0x789a6d
{
    ChemistryStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"too many", [](ChemistryWorld &w) {
             w.flagged[kTurnOns1] = {4, 3}, w.flagged[kTurnOns2] = {2}, w.flagged[kTurnOffs1] = {1}, w.flagged[kTurnOffs3] = {0};
         }},
        {"one turn-on only", [](ChemistryWorld &w) { w.flagged[kTurnOns1].clear(), w.flagged[kTurnOffs2].clear(); }},
        {"none", [](ChemistryWorld &w) { w.flagged[kTurnOns1].clear(), w.flagged[kTurnOns3].clear(), w.flagged[kTurnOffs2].clear(); }},
        {"a thumbnail is missing", [](ChemistryWorld &w) { w.missing = {1}; }},
        {"nobody", [](ChemistryWorld &w) { w.selected = nullptr; }},
        {"no bridge", [](ChemistryWorld &w) { w.RemoveBridge(); }},
        {"no attractions", [](ChemistryWorld &w) { w.attractionManagerObj = nullptr; }},
        {"no globals", [](ChemistryWorld &w) { w.RemoveGlobals(); }},
    };
    for (const auto &[what, tweak] : variants) {
        Play<Panel, ChemistryWorld>(ctx, what, "panel.Invalidate", tweak, [](PanelCalls &call) {
            const auto show = [&call] {
                Log("attractions");
                call.Do<void>(0x7897b3, &Panel::ShowAttractions);
                Log("redraw");
                call.Do<void>(0x789a6d, &Panel::Redraw);
            };
            if (call.world.selected) show(); // without a window
            call.world.AddCells();
            call.Attach(&call.world.window);
            show();
        });
    }
}

DIFF_TEST(TSPanelChemistry_Messages, 0x78977d)
{
    ChemistryStands stands;
    for (const bool shown : kBools) {
        for (const bool outerShown : kBools) {
            Play<Panel, ChemistryWorld>(ctx, "messages", shown && outerShown ? "panel.Invalidate" : "answer", [=](ChemistryWorld &w) {
                w.window.flags = shown, w.outer.flags = outerShown;
            }, [](PanelCalls &call) {
                call.world.AddCells();
                call.Attach(&call.world.window);
                for (const uint32_t id : {3u, kChemistryChanged + 1, kChemistryChanged})
                    Log("answer " + X(id) + " " + B(call.Send(3, &call.world.window, id)));
            });
        }
    }
}

DIFF_TEST(TSPanelChemistry_SubPanel, 0x789c20) // and 0x789bb9
{
    ChemistryStands stands;
    Play<Panel, ChemistryWorld>(ctx, "sub-panel", "look0xb2", [](ChemistryWorld &) {}, [](PanelCalls &call) {
        call.world.AddCells();
        const auto all = [&call](const std::string &when) {
            Log(when);
            call.Face<void>(8, 6, static_cast<void *>(&call.world.outer));
            CallSubPanel(call, 8, [&call] { LogPanel(call); });
        };
        all("without a window");
        call.Attach(&call.world.window);
        all("with one");
    });
}
