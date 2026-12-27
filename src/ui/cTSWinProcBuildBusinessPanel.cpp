// The page of a business's window that prices its stock (src/ui/cTSWinProcBuildBusinessPanel.h).
#include "ui/cTSWinProcBuildBusinessPanel.h"

#include "game/vtable.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZWin.h"
#include "ifaces/cIGZWin.h"
#include "ui/cIGZWinGen.h"
#include "misc/UtilitiesD.h"
#include "rz/RZMessageServer.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "ts/UserTools.h"
#include "ui/BusinessUIHelpers.h"
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUserToolHandler.h"
#include "ui/cTSWinProcSimlessLotValueUI.h"
#include "ui/cTSWinProcTutorialProgressDialog.h"

#include <cstdlib>

#pragma comment(linker, "/alternatename:_cTSWinProcBuildBusinessPanel_Constructor=??0cTSWinProcBuildBusinessPanel@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcBuildBusinessPanel_Destructor=??1cTSWinProcBuildBusinessPanel@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcBuildBusinessPanel_vftable=??_7cTSWinProcBuildBusinessPanel@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcBuildBusinessPanel_target_vftable=??_7cTSWinProcBuildBusinessPanel@@6BcIGZMessageTarget2@@@")

namespace {

constexpr uint32_t kMessageTarget2Iid = 0x452294aa;
constexpr int32_t kCommandButtonClick = 0x287259f6;

// The keyboard's messages for the tools; the buy and the build panel take them.
constexpr uint32_t kMsgSelectObjectKey = 0x2cede590;
constexpr uint32_t kMsgObjectForSaleKey = 0x109a8d0e;

constexpr uint32_t kForSaleTool = 0xf07476b1; // the class of the tool that puts objects up for sale

// What the lot shows of the prices: cITSMainToolbar's slot 63 (SetSeasonView there).
enum PriceView : int32_t {
    kNoPrices = 0,
    kStockMarks = 1,
    kPriceTags = 2,
};

cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

bool IsBuyOrBuildMode(int32_t mode) { return mode == cITSMainToolbar::kBuyMode || mode == cITSMainToolbar::kBuildMode; }

void PostToolKey(uint32_t message)
{
    const cRZAutoRefCount<cRZMessage2Standard> key(new cRZMessage2Standard);
    key->SetType(message);
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(key.Get(), false);
}

} // namespace

cTSWinProcBuildBusinessPanel::cTSWinProcBuildBusinessPanel() {}

cTSWinProcBuildBusinessPanel::~cTSWinProcBuildBusinessPanel() noexcept {}

bool cTSWinProcBuildBusinessPanel::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kMessageTarget2Iid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cIGZMessageTarget2 *>(this);
    AddRef();
    return true;
}

void cTSWinProcBuildBusinessPanel::Attach(cIGZWinGen *window, int32_t lotNumber)
{
    mLotNumber = lotNumber;
    window->SetWinProc(static_cast<cIGZWinProc *>(this));
}

bool cTSWinProcBuildBusinessPanel::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    mWindow = window;
    mWindow->SetFlag(cGZWin::kFlagTimerWindow, true);
    nhood_preview::GetChildCaption(mWindow.Get(), kProfitText, &mProfitFormat);
    nhood_preview::GetChildCaption(mWindow.Get(), kLossText, &mLossFormat);
    mMessageIds.AddNotifications(this, nullptr);
    return cRZWinProc4::OnGenMessage5(window, message);
}

bool cTSWinProcBuildBusinessPanel::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mWindow = nullptr;
    mMessageIds.RemoveNotifications(this, nullptr);
    return cRZWinProc4::OnGenMessage6(window, message);
}

bool cTSWinProcBuildBusinessPanel::DoMessage(void *) { return false; }

// ---- the page comes and goes -----------------------------------------------------------------------------------------

bool cTSWinProcBuildBusinessPanel::Enter()
{
    mModeBefore = Toolbar()->PanelMode();
    if (!IsBuyOrBuildMode(mModeBefore)) Toolbar()->SetPanelMode(cITSMainToolbar::kBuyMode, true);
    Toolbar()->SetSeasonView(kStockMarks);
    UpdatePriceLevel();
    UseForSaleTool(true);
    return true;
}

bool cTSWinProcBuildBusinessPanel::Leave()
{
    Toolbar()->SetSeasonView(kNoPrices);
    if (IsBuyOrBuildMode(Toolbar()->PanelMode())) Toolbar()->SetPanelMode(mModeBefore, true);
    if (IsBuyOrBuildMode(Toolbar()->PanelMode())) PostToolKey(kMsgSelectObjectKey);
    FindChildAndSetEnabled(mWindow.Get(), kForSaleButton, false);
    FindChildAndSetEnabled(mWindow.Get(), kPriceTagsButton, false);
    return true;
}

bool cTSWinProcBuildBusinessPanel::OnTick(ifaces::cIGZWin *window)
{
    if (mWindow->IsVisible()) {
        cITSUserToolHandler *const tools = Toolbar()->GetToolHandler();
        cITSUserTool *const tool = tools ? tools->GetCurrentTool() : nullptr;
        // cITSUserTool's slot 15 is the tool's class.
        FindChildAndSetEnabled(mWindow.Get(), kForSaleButton, tool && tool->UnidentifiedSlot15() == kForSaleTool);
    }
    return cRZWinProc4::OnTick(window);
}

// ---- the buttons -----------------------------------------------------------------------------------------------------

bool cTSWinProcBuildBusinessPanel::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    return message->param1 == kCommandButtonClick && OnButtonClick(window, message);
}

bool cTSWinProcBuildBusinessPanel::OnButtonClick(ifaces::cIGZWin *, WindowMessage *message)
{
    const auto button = static_cast<uint32_t>(message->param2);
    if (button == kForSaleButton) {
        UseForSaleTool(true);
        return true;
    }
    if (button == kPriceTagsButton) {
        OnPriceTagsButton();
        return true;
    }
    if (button > kLevelButton && button <= kLevelButton + business_ui::kPriceLevels) {
        Toolbar()->SetZoom(static_cast<int32_t>(button - kLevelButton)); // the price level, whatever its name there
        UpdatePriceLevel();
        return true;
    }
    return false;
}

void cTSWinProcBuildBusinessPanel::UseForSaleTool(bool use)
{
    if (use && IsBuyOrBuildMode(Toolbar()->PanelMode())) PostToolKey(kMsgObjectForSaleKey);
    FindChildAndSetEnabled(mWindow.Get(), kForSaleButton, use);
}

void cTSWinProcBuildBusinessPanel::OnPriceTagsButton()
{
    Toolbar()->SetSeasonView(FindChildIsOn(mWindow.Get(), kPriceTagsButton) ? kPriceTags : kStockMarks);
    const int32_t mode = Toolbar()->PanelMode();
    if (!IsBuyOrBuildMode(mode)) return;
    Toolbar()->SetPanelMode(static_cast<uint32_t>(mode), true); // the same mode once more: its tool starts over
    UseForSaleTool(FindChildIsOn(mWindow.Get(), kForSaleButton));
}

void cTSWinProcBuildBusinessPanel::UpdatePriceLevel()
{
    const auto level = static_cast<uint32_t>(Toolbar()->Zoom()); // the price level, whatever its name there
    for (uint32_t each = 1; each <= business_ui::kPriceLevels; ++each) // a row that is down up to the level
        FindChildAndSetEnabled(mWindow.Get(), kLevelButton + each, each <= level);
    for (uint32_t each = 1; each <= business_ui::kPriceLevels; ++each)
        SetChildFlagNotify(mWindow.Get(), kLevelName + each, each == level, 0);
    for (uint32_t each = 1; each <= business_ui::kPriceLevels; ++each)
        SetChildFlagNotify(mWindow.Get(), kLevelPicture + each, each == level, 0);

    const int32_t markup = business_ui::MarkupOfPriceLevel(static_cast<uint32_t>(mLotNumber), level);
    const bool loss = markup < 0;
    cRZString text;
    text.Sprintf((loss ? mLossFormat : mProfitFormat).ToChar(), FormatIntegerLocalized(std::abs(markup))->ToChar());
    const uint32_t shown = loss ? kLossText : kProfitText;
    ui_text::SetChildCaption(mWindow.Get(), shown, &text);
    SetChildFlagNotify(mWindow.Get(), shown, 1, 0);
    SetChildFlagNotify(mWindow.Get(), loss ? kProfitText : kLossText, 0, 0);
}
