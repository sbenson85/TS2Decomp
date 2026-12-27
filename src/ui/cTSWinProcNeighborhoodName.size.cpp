// The neighbourhood view's name bar (src/ui/cTSWinProcNeighborhoodName.h). Built /O1 as the game's.
#include "ui/cTSWinProcNeighborhoodName.h"

#include "app/AppInit.h" // HasOptionBits
#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ui/NeighborhoodDialogParts.h"
#include "ui/cITSWinProcNeighborhoodUCP.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSWinProcSeasonSequenceUIDialog.h"

#pragma comment(linker, "/alternatename:_cTSWinProcNeighborhoodName_Constructor=??0cTSWinProcNeighborhoodName@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcNeighborhoodName_Destructor=??1cTSWinProcNeighborhoodName@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodName_vftable=??_7cTSWinProcNeighborhoodName@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodName_face_vftable=??_7cTSWinProcNeighborhoodName@@6BcITSWinProcNeighborhoodName@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodName_msgtarget_vftable=??_7cTSWinProcNeighborhoodName@@6BcIGZMessageTarget2@@@")

using Window = ifaces::cIGZWin;

namespace {

constexpr int32_t kMarginAtRight = 40; // between the name and the right edge of the main window
constexpr int32_t kFrameMargin = 20;

constexpr uint32_t kUniversityPack = 0x2, kNightlifePack = 0x4, kBonVoyagePack = 0x400; // HasOptionBits

// The categories of the choosers (cTSWinProcNeighborhoodMainMenu), by the button.
constexpr uint32_t kMainCategory = 0, kUniversityCategory = 1, kDowntownCategory = 2, kVacationCategory = 10;

Window *WindowOf(cIGZWinText *text) { return As<Window>(text->GetWindow()); }
Window *Child(Window *window, uint32_t id) { return As<Window>(window->GetChildWindowFromID(id)); }

cITSNeighborhoodInfo *CurrentNeighborhood() { return nhood_ui::GameStateController()->GetNeighborhoodInfo(); }
// The main neighbourhood that `neighborhood` belongs to: the one with its file prefix.
cITSNeighborhoodInfo *MainNeighborhoodOf(cITSNeighborhoodInfo *neighborhood)
{
    return static_cast<cITSNeighborhoodInfo *>(
        nhood_ui::NeighborhoodManager()->GetByName(neighborhood->GetFilePrefix()->ToChar()));
}

uint64_t ChooserKey(uint32_t kind, uint32_t category) { return static_cast<uint64_t>(kind) << 32 | category; }

} // namespace

// ---- life ------------------------------------------------------------------------------------------------------------

cTSWinProcNeighborhoodName::cTSWinProcNeighborhoodName()
{
    mMessageIds.insert({kMsgNeighborhoodEntered, kMsgNameChanged, kMsgOpenMainChooser, kMsgScreenSizeChanged});
}

cTSWinProcNeighborhoodName::~cTSWinProcNeighborhoodName() noexcept {}

bool cTSWinProcNeighborhoodName::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != cITSWinProcNeighborhoodName::kIID) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcNeighborhoodName *>(this);
    AddRef();
    return true;
}

bool cTSWinProcNeighborhoodName::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mMessageIds.AddNotifications(this, nullptr);
    MeasureSpace();
    const struct {
        uint32_t mButton, mPack;
    } kPackButtons[] = {{kButtonUniversities, kUniversityPack},
                        {kButtonDowntowns, kNightlifePack},
                        {kButtonVacations, kBonVoyagePack}};
    for (const auto &[button, pack] : kPackButtons) {
        if (Window *const child = Child(mWindow.Get(), button))
            child->SetFlag(cGZWin::kFlagEnabled, (appinit::HasOptionBits(pack) & 0xff) != 0);
    }
    ShowGoToMainTooltip();
    return true;
}

void cTSWinProcNeighborhoodName::ShowGoToMainTooltip()
{
    cRZAutoRefCount<cIGZWinBtn> button;
    if (!mWindow->GetChildInterface(kButtonGoToMain, cIGZWinBtn::kIID, button.AsPPVoid())) return;
    cITSNeighborhoodInfo *const current = CurrentNeighborhood();
    if (current == nullptr) return;
    cITSNeighborhoodInfo *const main = MainNeighborhoodOf(current);
    if (main == nullptr) return;
    cRZString format, tooltip;
    button->GetTooltip(&format); // the script's has a place for the name
    tooltip.Sprintf(format.ToChar(), main->GetName()->ToChar());
    button->SetTooltip(&tooltip);
}

bool cTSWinProcNeighborhoodName::OnGenMessage6(Window *window, WindowMessage *)
{
    for (const auto &[key, chooser] : mChoosers) {
        if (chooser.mMenu) window->DestroyWindow(chooser.mMenu->GetWindow());
    }
    mChoosers.clear();
    mMessageIds.RemoveNotifications(this, nullptr);
    mWindow = nullptr;
    return true;
}

// ---- buttons ---------------------------------------------------------------------------------------------------------

bool cTSWinProcNeighborhoodName::OnCommand(Window *window, WindowMessage *message)
{
    return message->param1 == static_cast<int32_t>(kCommandButtonClick) && OnButtonClick(window, message);
}

bool cTSWinProcNeighborhoodName::OnButtonClick(Window *, WindowMessage *message)
{
    const uint32_t button = static_cast<uint32_t>(message->param2);
    const bool openLearn = message->param3 == 3;
    switch (button) {
    case kButtonMain: OpenChooser(openLearn, nhood_ui::kMainNeighborhood, kMainCategory); return true;
    case kButtonUniversities: OpenChooser(openLearn, nhood_ui::kUniversity, kUniversityCategory); return true;
    case kButtonDowntowns: OpenChooser(openLearn, nhood_ui::kDowntown, kDowntownCategory); return true;
    case kButtonVacations: OpenChooser(openLearn, nhood_ui::kFirstVacation, kVacationCategory); return true;
    case kButtonGoToMain: GoToMainNeighborhood(); return true;
    default:
        if ((button & kButtonTemplateFlag) == 0) return false;
        OpenChooser(openLearn, nhood_ui::kTemplate, button & ~kButtonTemplateFlag);
        return true;
    }
}

void cTSWinProcNeighborhoodName::GoToMainNeighborhood()
{
    cITSNeighborhoodInfo *const current = CurrentNeighborhood();
    if (current == nullptr || nhood_ui::NeighborhoodManager() == nullptr) return;
    cITSNeighborhoodInfo *const main = MainNeighborhoodOf(current);
    if (main == nullptr) return;
    const auto message = nhood_ui::NewMessage(kMsgGoToNeighborhood);
    message->SetData1(0);
    message->SetIGZUnknown(main);
    nhood_ui::PostMessage(message);
}

cITSWinProcNeighborhoodMainMenu *cTSWinProcNeighborhoodName::FindOrMakeChooser(uint32_t kind, uint32_t category)
{
    const auto found = mChoosers.find(ChooserKey(kind, category));
    if (found != mChoosers.end()) return found->second.mMenu.Get();
    Chooser made;
    if (category == kSeasonCategory) made.mMenu = new cTSWinProcSeasonSequenceUIDialog;
    else made.mMenu = new cTSWinProcNeighborhoodMainMenu;
    made.mMenu->Init(made.mControls.AsOut(), kind, category);
    mChoosers[ChooserKey(kind, category)] = made;
    return made.mMenu.Get();
}

void cTSWinProcNeighborhoodName::OpenChooser(bool openLearn, uint32_t kind, uint32_t category)
{
    cITSWinProcNeighborhoodMainMenu *const chooser = FindOrMakeChooser(kind, category);
    if (chooser == nullptr) return;
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    auto *const panel = static_cast<cITSWinProcNeighborhoodUCP *>(toolbar->GetNeighborhoodPanel());
    if (panel == nullptr) return;
    panel->Hide();
    panel->SetMode(0);
    panel->SetMode(0); // twice, as 0x78cfe1 and 0x78cfea
    mWindow->Hide();
    chooser->Show(true, openLearn);
    mWindow->SetVisible(true);
    panel->Show();
}

// ---- the name --------------------------------------------------------------------------------------------------------

void cTSWinProcNeighborhoodName::MeasureSpace()
{
    if (!mWindow) return;
    cRZAutoRefCount<cIGZWinText> text;
    if (!mWindow->GetChildInterface(kNameTexts[0], cIGZWinText::kIID, text.AsPPVoid())) return;
    mMinHeight = WindowOf(text.Get())->GetHeight();
    if (auto *const main = As<Window>(mWindow->GetMainWindow())) {
        const int32_t left = WindowOf(text.Get())->GetScreenAreaPtr()[0], right = main->GetScreenAreaPtr()[2];
        mMaxWidth = right - left - kMarginAtRight;
    }
}

void cTSWinProcNeighborhoodName::ShowName()
{
    if (!mWindow) return;
    cRZString name;
    if (cITSGlobals *const globals = TSGlobals()) {
        if (auto *const states = As<cITSGameStateController>(globals->GetGameStateController()))
            name.Copy(*states->GetNeighborhoodInfo()->GetName());
    }

    cRZAutoRefCount<cIGZWinText> texts[std::size(kNameTexts)];
    for (size_t i = 0; i < std::size(texts); ++i)
        mWindow->GetChildInterface(kNameTexts[i], cIGZWinText::kIID, texts[i].AsPPVoid());

    // The first text in which the name is not too wide; the last one takes any name.
    cIGZWinText *shown = nullptr;
    for (const auto &text : texts) {
        if (!text) continue;
        text->SetCaption(&name);
        text->SizeToText(true, true);
        if (&text != &texts[std::size(texts) - 1] && WindowOf(text.Get())->GetWidth() > mMaxWidth) continue;
        shown = text.Get();
        break;
    }
    if (shown == nullptr) return;
    for (const auto &text : texts) {
        if (text) WindowOf(text.Get())->SetFlag(cGZWin::kFlagVisible, text.Get() == shown);
    }

    Window *const window = WindowOf(shown);
    if (window->GetHeight() < mMinHeight) window->SetHeight(mMinHeight);
    if (window->GetWidth() < mMinWidth) window->SetWidth(mMinWidth);
    cRZAutoRefCount<Window> frame;
    if (mWindow->GetChildInterface(kFrame, ::cIGZWin::kIid, frame.AsPPVoid()))
        frame->SetWidth(window->GetWidth() + kFrameMargin - frame->GetLeft() + window->GetLeft());
}

// ---- messages --------------------------------------------------------------------------------------------------------

bool cTSWinProcNeighborhoodName::DoMessage(void *message)
{
    auto *const unknown = static_cast<cIGZUnknown *>(message);
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (unknown == nullptr || !unknown->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) return false;
    switch (standard->GetType()) {
    case kMsgNeighborhoodEntered:
        ShowName();
        if (standard->HasData4() && standard->GetData4() == 1) {
            WindowMessage click{};
            click.id = WindowMessage::kCommand;
            click.param1 = static_cast<int32_t>(kCommandButtonClick);
            click.param2 = kButtonMain;
            click.param3 = 3; // with the tutorials
            return OnButtonClick(mWindow.Get(), &click);
        }
        return true;
    case kMsgScreenSizeChanged:
        MeasureSpace();
        ShowName();
        return true;
    case kMsgNameChanged:
        ShowName();
        return true;
    case kMsgOpenMainChooser:
        OpenChooser(false, nhood_ui::kMainNeighborhood, kMainCategory);
        return true;
    default:
        return false;
    }
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcNeighborhoodNameAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnButtonClick(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}
void __fastcall Adapters::OpenChooser(Self *self, void *, bool openLearn, uint32_t kind, uint32_t category)
{
    self->Self::OpenChooser(openLearn, kind, category);
}
bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Self *>(face)->Self::DoMessage(message);
}
