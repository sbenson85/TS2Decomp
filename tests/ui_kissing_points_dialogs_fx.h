#pragma once
// The world of the kissing points' dialogs (tests/ui_kissing_points_dialogs.cpp): the dialogs' world
// (tests/ui_winproc_collection_dialogs_fx.h) with the service that keeps the rewards, the rewards, and the windows of the
// three scripts.
#include "ui_winproc_collection_dialogs_fx.h"

#include "gz/cGZScriptableControlSet.h"
#include "ts/cTSTradeableRewardsService.h"
#include "ui/cTSKissingPointsCodesDialog.h"
#include "ui/cTSKissingPointsCodesGrid.h"
#include "ui/cTSKissingPointsEnterCodeDialog.h"
#include "ui/cTSKissingPointsParts.h"
#include "ui/cTSKissingPointsPersonalStringDialog.h"
#include "ui/cTSUIWinHandler.h" // cTSUIWaitCursor

#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace kissfx {

using namespace colldlg;

using CodesDialog = cTSKissingPointsCodesDialog;
using EnterDialog = cTSKissingPointsEnterCodeDialog;
using TextDialog = cTSKissingPointsPersonalStringDialog;
using CodesGrid = cTSKissingPointsCodesGrid;
using CodeCell = cTSKissingPointsCodeThumbnail;

constexpr uint32_t kDialogFace = 0x14;
constexpr uint32_t kRewardsCell = 0x10faf90;
constexpr uint32_t kSignal = 0x287259f6; // a button's command (param1); param2 is its id
constexpr uint32_t kAccept = 0x11111111, kCancel = 0x22222222;

inline void CopyText(uint32_t out, const std::string &text) { reinterpret_cast<cIGZString *>(out)->Copy(cRZString(text)); }

// A window with a text of its own.
struct Label : Win {
    cRZString text;
    Label(const std::string &label, uint32_t windowId, const std::string &itsText) : Win(label, windowId), text(itsText)
    {
        On<89, 0>([this](const uint32_t *) { return U(&text); });
    }
};

// A reward as the service hands it out (cTSTradeableRewardInfo).
struct Reward : Obj {
    uint32_t id, picture;
    cRZString title, code;
    Reward(uint32_t itsId, const std::string &itsTitle, const std::string &itsCode)
        : Obj("reward" + N(static_cast<int32_t>(itsId))), id(itsId), picture(0x9000 + itsId), title(itsTitle), code(itsCode)
    {
        Get<3>(id);
        Get<4>(picture);
        On<5, 0>([this](const uint32_t *) { return U(&title); });
        On<6, 0>([this](const uint32_t *) { return U(&code); });
        On<7, 1>([this](const uint32_t *a) {
            Log(name + ".SetCode(" + Text(a[0]) + ")");
            difftest::NotCounted quiet;
            code.Copy(cRZString(Text(a[0])));
            return U(&code);
        });
    }
};

// The service (cTSTradeableRewardsService).
struct RewardsService : Obj {
    std::vector<Reward *> list;
    bool redeems = true, makesCodes = true, isValid = true, saves = true;
    RewardsService() : Obj("rewards")
    {
        // The real one appends to the list it is given as well.
        On<3, 2>([this](const uint32_t *a) {
            auto &out = *reinterpret_cast<TradeableRewardList *>(a[0]);
            Log("rewards.GetRewards(" + X(a[1]) + ") over " + Count(out.size()));
            for (Reward *reward : list) out.push_back(TradeableRewardRef(reinterpret_cast<cITSTradeableRewardInfo *>(reward)));
            return static_cast<uint32_t>(out.size());
        });
        On<4, 2>([this](const uint32_t *a) {
            Log("rewards.SetRewardCode(" + N(a[0]) + "," + Text(a[1]) + ")");
            return saves;
        });
        On<5, 1>([this](const uint32_t *a) {
            Log("rewards.RedeemCode(" + std::string(Text(a[0])) + ")");
            return redeems;
        });
        On<7, 3>([this](const uint32_t *a) {
            Log("rewards.MakeCode(" + N(a[1]) + "," + Text(a[2]) + ")");
            if (makesCodes) CopyText(a[0], "c-" + N(a[1]));
            return makesCodes;
        });
        On<10, 1>([this](const uint32_t *a) {
            Log("rewards.IsValidCodeText(" + std::string(Text(a[0])) + ")");
            return isValid;
        });
        On<14, 2>([](const uint32_t *a) {
            Log("rewards.GetRewardCode(" + N(a[0]) + ")");
            CopyText(a[1], "kept " + N(a[0]));
            return true;
        });
    }
};

struct KissingParts {
    static inline uint32_t sGridHost = 0; // what a list's constructor is given

    DialogParts dialogs;
    InventoryWorld &world;
    RewardsService rewards;
    Win enterWindow{"enterWindow", 0x910}, textWindow{"textWindow", 0x911};
    Win enterPanel{"enterPanel", 0x55}, textPanel{"textPanel", 0x55}; // one level down, so a shallow search finds nothing
    Label enterEdit{"enterEdit", kissing_points::kCodeEdit, "abC-12"}, textEdit{"textEdit", kissing_points::kCodeEdit, "my Text"};
    Win noRewards{"noRewards", CodesGrid::kNoRewardsText};
    bool cellHasName = true, cellHasCode = true, cellHasIcon = true;
    std::string codeFormat = "Code: <%s>";

    explicit KissingParts(InventoryWorld &itsWorld) : dialogs(itsWorld), world(itsWorld)
    {
        world.watched.push_back(&rewards);
        world.cells.Set(kRewardsCell, &rewards);
        world.services[{cTSTradeableRewardsService::kServiceId, cTSTradeableRewardsService::kIid}] = &rewards;
        for (Win *window : {&enterWindow, &textWindow, &enterPanel, &textPanel, static_cast<Win *>(&enterEdit),
                            static_cast<Win *>(&textEdit), &noRewards})
            world.AddWindow(*window);
        for (Win *window : {&enterWindow, &textWindow}) {
            DialogParts::AddPlacement(*window);
            window->parent = &dialogs.owner;
        }
        enterWindow.children = {&enterPanel};
        enterPanel.children = {&enterEdit};
        textWindow.children = {&textPanel};
        textPanel.children = {&textEdit};
        world.scripts[CodesDialog::kScriptInstance] = &dialogs.window;
        world.scripts[EnterDialog::kScriptInstance] = &enterWindow;
        world.scripts[TextDialog::kScriptInstance] = &textWindow;

        world.grid.id = CodesDialog::kGridWindow;
        world.grid.parent = &dialogs.window;
        world.collapsed.children.push_back(&noRewards);
        dialogs.AddChild("panel", 0x55).children.push_back(&world.grid);
        world.watched.push_back(&world.grid.gen);
        world.tweakPanel = [this](CellPanel &panel) { AddCellControls(panel.window); };
        for (uint16_t entry : {0xc, 0xe}) world.Text_(kissing_points::kTexts, 0xe6, entry, "message " + N(entry));
        world.Text_(0x7f3a262a, 0xd7, 0xe, "bad text");
    }
    ~KissingParts() { sGridHost = 0; }

    // A cell's controls, one level down.
    void AddCellControls(Win &cell)
    {
        Win &panel = world.Make<Win>(cell.name + ".panel", 0x56u);
        world.AddWindow(panel);
        cell.children.push_back(&panel);
        const auto put = [&](const char *what, uint32_t id, const std::string &text) {
            Label &label = world.Make<Label>(cell.name + what, id, text);
            world.AddWindow(label);
            panel.children.push_back(&label);
        };
        if (cellHasName) put(".name", CodeCell::kNameText, "name");
        if (cellHasCode) put(".code", CodeCell::kCodeText, codeFormat);
        if (cellHasIcon) {
            const uint32_t id = CodeCell::kIcon;
            Bitmap &icon = world.Make<Bitmap>(cell.name + ".icon", id);
            world.AddControl(icon);
            panel.children.push_back(&icon);
        }
    }
    void AddReward(const std::string &title, const std::string &code)
    {
        difftest::NotCounted quiet;
        rewards.list.push_back(&world.Make<Reward>(static_cast<uint32_t>(rewards.list.size()) + 5, title, code));
    }
    void AddThree()
    {
        AddReward("Lamp", "Red");
        AddReward("Chair ", "");
        AddReward("Bed", " Big");
    }
    void AddLate() { AddReward("Late", "x"); }

    // No service: none cached, and the framework has none.
    void TakeServiceAway()
    {
        world.cells.Set(kRewardsCell, nullptr);
        world.services.erase({cTSTradeableRewardsService::kServiceId, cTSTradeableRewardsService::kIid});
    }
    // The dialogs' windows and the list's are torn down, as the window manager does.
    void CloseWindows()
    {
        for (Win *window : {&world.grid, &enterWindow, &textWindow, &dialogs.window})
            if (window->proc) CallSlot<bool>(window, 5);
    }
};

// What a button of the window does: its command goes to the window's procedure.
inline void Press(Win &window, uint32_t button)
{
    WindowMessage message = Message(3, kSignal, button);
    Log("press " + X(button) + " in " + window.name);
    Log("answer " + N(CallSlot<bool>(window.proc, 13, &window, &message)));
}

inline void __fastcall StandWaitBegins(void *, void *) { Log("wait cursor"); }
inline void __fastcall StandWaitEnds(void *, void *) { Log("no wait cursor"); }

struct KissingStands : DialogStands {
    shape::CodePatch wait{0x741842, shape::CodeOf(&StandWaitBegins)}, noWait{0x7418a8, shape::CodeOf(&StandWaitEnds)};
    shape::CodePatch waitOurs{const_cast<uint8_t *>(&cTSUIWaitCursor_Constructor), shape::CodeOf(&StandWaitBegins)},
        noWaitOurs{const_cast<uint8_t *>(&cTSUIWaitCursor_Destructor), shape::CodeOf(&StandWaitEnds)};
};

using KissingBuild = std::function<void(KissingParts &)>;
inline const KissingBuild kNothing = [](KissingParts &) {};

template <class T, class Scenario>
void CompareKissing(difftest::Context &ctx, const std::string &what, const std::string &expected, const KissingBuild &build,
                    Scenario scenario)
{
    std::unique_ptr<KissingParts> parts;
    CompareRoutes<T>(
        ctx, what, expected,
        [&](InventoryWorld &world) {
            difftest::NotCounted quiet;
            parts.reset();
            parts = std::make_unique<KissingParts>(world);
            build(*parts);
        },
        [&](Tested<T> &subject, InventoryWorld &) { scenario(subject, *parts); });
}

} // namespace kissfx

namespace invfx {

template <> inline const Facts &FactsFor<kissfx::CodesDialog>()
{
    using Dialog = kissfx::CodesDialog;
    static const Facts facts{Dialog::kSize, 0, 0x6c9421, false, &cTSKissingPointsCodesDialog_Constructor,
                             {{0, Dialog::kOriginalVTable, 31}, {0x14, Dialog::kOriginalFaceVTable, 4}}};
    return facts;
}
// The game has its constructor inline in 0x6c9c0b only, which clears the memory, runs the base's constructor (0x7baa07) and
// sets the two tables. The manager's test runs that code itself.
template <> inline void Make<kissfx::CodesDialog>(difftest::Context &ctx, bool isOriginal, void *memory, uint32_t)
{
    using Dialog = kissfx::CodesDialog;
    if (!isOriginal) {
        reinterpret_cast<PlainFn>(const_cast<uint8_t *>(&cTSKissingPointsCodesDialog_Constructor))(memory);
        return;
    }
    std::memset(memory, 0, Dialog::kSize);
    ctx.Original<PlainFn>(0x7baa07)(memory);
    const uint32_t tables[] = {U(ctx.image.At<void>(Dialog::kOriginalVTable)),
                               U(ctx.image.At<void>(Dialog::kOriginalFaceVTable))};
    std::memcpy(memory, &tables[0], sizeof tables[0]);
    std::memcpy(static_cast<uint8_t *>(memory) + kissfx::kDialogFace, &tables[1], sizeof tables[1]);
}
template <> inline const Facts &FactsFor<kissfx::EnterDialog>()
{
    using Dialog = kissfx::EnterDialog;
    static const Facts facts{Dialog::kSize, 0x7bfec6, 0x6c969d, false, &cTSKissingPointsEnterCodeDialog_Constructor,
                             {{0, Dialog::kOriginalVTable, 31}, {0x14, Dialog::kOriginalFaceVTable, 4}}};
    return facts;
}
template <> inline const Facts &FactsFor<kissfx::TextDialog>()
{
    using Dialog = kissfx::TextDialog;
    static const Facts facts{Dialog::kSize, 0x7dc929, 0x7dc966, false, &cTSKissingPointsPersonalStringDialog_Constructor,
                             {{0, Dialog::kOriginalVTable, 31}, {0x14, Dialog::kOriginalFaceVTable, 5}}};
    return facts;
}
template <> inline const Facts &FactsFor<kissfx::CodeCell>()
{
    using Cell = kissfx::CodeCell;
    static const Facts facts{
        Cell::kSize, 0x7d9792, 0x7d9845, false, &cTSKissingPointsCodeThumbnail_Constructor, {{0, Cell::kOriginalVTable, 30}}};
    return facts;
}
template <> inline const Facts &FactsFor<kissfx::CodesGrid>()
{
    using Grid = kissfx::CodesGrid;
    static const Facts facts{Grid::kSize, 0x7d97d9, 0x7d98d1, true, &cTSKissingPointsCodesGrid_Constructor,
                             {{0, Grid::kOriginalVTable, 47},
                              {8, Grid::kOriginalGridVTable, 4},
                              {0xc, Grid::kOriginalMsgTargetVTable, 4}}};
    return facts;
}
// The window is one of the world's, so the scenario says which.
template <> inline void Make<kissfx::CodesGrid>(difftest::Context &ctx, bool isOriginal, void *memory, uint32_t)
{
    const Facts &facts = FactsFor<kissfx::CodesGrid>();
    void *const code = isOriginal ? ctx.image.At<void>(facts.constructor) : const_cast<uint8_t *>(facts.ourMake);
    CallConstructor(code, facts, memory, kissfx::KissingParts::sGridHost);
}

} // namespace invfx
