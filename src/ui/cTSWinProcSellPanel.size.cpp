// cTSWinProcSellPanel (src/ui/cTSWinProcSellPanel.h). Built /O1 as the game's.
#include "ui/cTSWinProcSellPanel.h"

#include "game/vtable.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZWin.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWinText.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/RZMessageServer.h"
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h" // SetWindowEnabled
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ui/ObjectRewards.h"
#include "ui/PanelJobParts.h" // AsImage
#include "ui/RewardProducts.h"
#include "ui/VacationDialogParts.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUICommandManager.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSWinProcInventory.h"
#include "ui/cTSWinSceneGraph.h" // UIMakeMoneyString

#pragma comment(linker, "/alternatename:_cTSWinProcSellPanel_Constructor=??0cTSWinProcSellPanel@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcSellPanel_Destructor=??1cTSWinProcSellPanel@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSellPanel_vftable=??_7cTSWinProcSellPanel@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSellPanel_face_vftable=??_7cTSWinProcSellPanel@@6BcITSWinProcUCPSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSellPanel_panel_vftable=??_7cTSWinProcSellPanel@@6B@")

namespace {

constexpr uint32_t kButtonClicked = 0x287259f6; // a command (param1); param2 is the button's id

// The game's text for a price ("sells for ...").
constexpr uint16_t kPriceTable = 0x88;
constexpr uint16_t kPriceEntry = 5;
constexpr uint32_t kPriceGroup = 0x7fa7dc7c;

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cTSWinProcSellPanel::cTSWinProcSellPanel() {}

cTSWinProcSellPanel::~cTSWinProcSellPanel() noexcept {}

cITSWinProcSellPanel *__cdecl cTSWinProcSellPanel::Create() { return new cTSWinProcSellPanel; }

bool cTSWinProcSellPanel::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcSellPanel::kIid) return cTSWinProcUCPSubPanel::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcSellPanel *>(this);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcSellPanel::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    return message->param1 == kButtonClicked && OnButtonClicked(window, message);
}

// The buy tool holds the object, and sells it.
bool cTSWinProcSellPanel::OnButtonClicked(ifaces::cIGZWin *, WindowMessage *message)
{
    if (message->param2 != kSellButton) return false;
    const cRZAutoRefCount<cRZMessage2Standard> sell(new cRZMessage2Standard);
    sell->SetType(cTSWinProcInventory::kMsgUseSelectedItem);
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(sell.Get(), false);
    return true;
}

// ---- the object ------------------------------------------------------------------------------------------------------

bool cTSWinProcSellPanel::ShowObject(cITSObject *object, const cIGZString *refusal)
{
    if (!object || !object->GetObjectInfo() || !object->GetObjectInfo()->GetMaster()) return false;
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (!toolbar) return false;
    const int32_t mode = toolbar->PanelMode();
    SetChildFlagNotify(PanelWindowArg(), kBuyModeView, mode == cITSMainToolbar::kBuyMode, 0);
    SetChildFlagNotify(PanelWindowArg(), kBuildModeView, mode == cITSMainToolbar::kBuildMode, 0);
    const uint32_t viewId = mode == cITSMainToolbar::kBuyMode ? kBuyModeView : kBuildModeView;
    cIGZWin *const view = As<cIGZWin>(PanelWindow()->GetChildWindowFromID(viewId));
    if (!view) return false;
    ShowPicture(view, object);
    ShowText(view, object, refusal);
    SetWindowEnabled(As<ifaces::cIGZWin>(view), kSellButton, refusal == nullptr);
    return true;
}

// The object's picture, as wide and as high as its window is wide.
void cTSWinProcSellPanel::ShowPicture(cIGZWin *view, cITSObject *object)
{
    cRZAutoRefCount<cIGZWinBitmap> bitmap;
    if (!view->GetChildInterfaceRecursive(kPicture, cIGZWinBitmap::kIID, bitmap.AsPPVoid())) return;
    cIGZWin *const window = panel_job::WindowOf(bitmap.Get());
    const uint32_t size = window->GetWidth();
    if (!GetUIServiceManager()) return;
    auto *const thumbnails = static_cast<cITSUIThumbnailService *>(GetUIServiceManager()->GetService3());
    if (!thumbnails) return;
    cRZAutoRefCount<cIGZBuffer> picture;
    if (thumbnails->GetScaledSceneThumbnail(object, size, size, cIGZBuffer::kIid, picture.AsPPVoid())) {
        window->SetVisible(1);
        bitmap->SetImage(panel_job::AsImage(picture.Get()));
    } else {
        window->Hide();
    }
}

// The object's name, and below it the refusal or the price. A reward has none.
void cTSWinProcSellPanel::ShowText(cIGZWin *view, cITSObject *object, const cIGZString *refusal)
{
    cRZAutoRefCount<cIGZWinText> label;
    if (!view->GetChildInterfaceRecursive(kText, cIGZWinText::kIID, label.AsPPVoid())) return;
    cRZString text;
    object->GetNameInto(&text, false);
    text += "\n\n";
    if (refusal) {
        text += refusal->ToChar();
    } else {
        const auto price = static_cast<int16_t>(object->GetScaledAttribute29Or69());
        const bool isReward = IsAspirationReward(object) || IsCareerReward(object);
        cRZString priceText;
        priceText.Sprintf(vacation_ui::TableText(kPriceTable, kPriceEntry, kPriceGroup).ToChar(),
                          UIMakeMoneyString(isReward ? 0 : price)->ToChar());
        text += priceText.ToChar();
    }
    label->SetCaption(&text);
}
