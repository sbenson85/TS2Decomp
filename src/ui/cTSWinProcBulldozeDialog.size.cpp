// cTSWinProcBulldozeDialog (src/ui/cTSWinProcBulldozeDialog.h). Built /O1 as the game's (slot bodies hooked to it).
#include "ui/cTSWinProcBulldozeDialog.h"

#include "gz/LoadUIScript.h"
#include "gz/cGZLegacyControl.h" // cIGZWinProcHost
#include "gz/cGZScriptableControlSet.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSFamilyManager.h"
#include "ifaces/cITSLotInfo.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersA.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSString.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcBulldozeDialog_vftable=??_7cTSWinProcBulldozeDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcBulldozeDialog_face_vftable=??_7cTSWinProcBulldozeDialog@@6BcITSWinProcBulldozeDialog@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcBulldozeDialog_Constructor=??0cTSWinProcBulldozeDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcBulldozeDialog_Destructor=??1cTSWinProcBulldozeDialog@@UAE@XZ")

namespace {
constexpr uint32_t kScriptInstance = 0x49001001; // the dialog's UI script
constexpr uint32_t kWinProcHostIid = 0x5386d516; // cIGZWinProcHost
constexpr uint32_t kControlIid = 0x22ba0121;     // what the three child controls are asked as
constexpr uint32_t kFirstTextId = 0xa1, kSecondTextId = 0xa2, kPanelId = 0xa3;

// The dialog's wordings: string table 0x83 of the name tables, one text of it per entry.
constexpr uint16_t kTextTable = 0x83;
constexpr uint32_t kTextGroup = 0x7f3a262a;
constexpr uint16_t kHomeWithFamily = 1, kHomeWithFamilyNote = 2, kEmptyLot = 6, kEmptyLotNote = 5;

// A text of that table, destroyed at the end of its scope as cRZString's.
struct TableText {
    union {
        cTSString value;
    };
    explicit TableText(uint16_t entry) { value.Construct(kTextTable, entry, kTextGroup, cTSString::kStringTableType); }
    ~TableText() { value.Destruct(); }
    TableText(const TableText &) = delete;
    TableText &operator=(const TableText &) = delete;
};

// Shows `text` (a visible control) with the wording of `entry`.
void Say(RZUnknownSlot &text, uint16_t entry)
{
    auto *window = static_cast<ifaces::cIGZWin *>(text.mObject);
    window->SetVisible(1);
    TableText words(entry);
    window->SetCaption(&words.value);
}

void LetGo(RZUnknownSlot &slot)
{
    if (slot.mObject != nullptr) static_cast<cIGZUnknown *>(slot.mObject)->Release();
}

// Sets a control to be found again as `id`; the old one (if any) is let go first.
void Refind(RZUnknownSlot &slot, ifaces::cIGZWin *window, uint32_t id)
{
    if (slot.mObject != nullptr) {
        cIGZUnknown *old = static_cast<cIGZUnknown *>(slot.mObject);
        slot.mObject = nullptr;
        old->Release();
    }
    window->GetChildInterface(id, kControlIid, &slot.mObject);
}
} // namespace

cTSWinProcBulldozeDialog::cTSWinProcBulldozeDialog() = default;

cTSWinProcBulldozeDialog::~cTSWinProcBulldozeDialog()
{
    LetGo(mPanel);
    LetGo(mSecondText);
    LetGo(mFirstText);
    LetGo(mWindow);
}

bool cTSWinProcBulldozeDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSWinProcBulldozeDialog::kIID) {
        *ppv = static_cast<cITSWinProcBulldozeDialog *>(this);
        AddRef();
        return true;
    }
    return cRZWinProc4::QueryInterface(riid, ppv);
}

bool cTSWinProcBulldozeDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow.Assign(window);
    if (window == nullptr) return false;
    auto *dialog = static_cast<ifaces::cIGZWin *>(mWindow.mObject);
    Refind(mFirstText, dialog, kFirstTextId);
    dialog = static_cast<ifaces::cIGZWin *>(mWindow.mObject);
    Refind(mSecondText, dialog, kSecondTextId);
    dialog = static_cast<ifaces::cIGZWin *>(mWindow.mObject);
    Refind(mPanel, dialog, kPanelId);
    if (mPanel.mObject != nullptr) {
        auto *panel = static_cast<ifaces::cIGZWin *>(mPanel.mObject);
        if (mSecondText.mObject != nullptr) {
            int32_t above = static_cast<ifaces::cIGZWin *>(mSecondText.mObject)->GetBottom();
            mTopGap = panel->GetTop() - above;
        }
        int32_t panelBottom = panel->GetBottom();
        mBottomGap = static_cast<ifaces::cIGZWin *>(mWindow.mObject)->GetHeight() - panelBottom;
    }
    return true;
}

bool cTSWinProcBulldozeDialog::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow.Assign(nullptr);
    mFirstText.Assign(nullptr);
    mSecondText.Assign(nullptr);
    mPanel.Assign(nullptr);
    return true;
}

bool cTSWinProcBulldozeDialog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 != kCommandControl) return false;
    return OnButton(window, message);
}

bool cTSWinProcBulldozeDialog::OnButton(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (window == nullptr) return false;
    uint32_t answer;
    switch (message->param2) {
    case kButtonA:
        if (mMode == 1 || mMode == 2) answer = kAnswerFirst;
        else if (mMode == 3 || mMode == 4) answer = kAnswerFourth;
        else return true;
        break;
    case kButtonB:
        if (mMode == 1 || mMode == 3) answer = kAnswerThird;
        else return true;
        break;
    case kButtonC:
        answer = kAnswerCancel;
        break;
    default:
        return false;
    }
    ServiceCallWithHeld(window, answer);
    return true;
}

bool cTSWinProcBulldozeDialog::LoadWindow(cIGZScriptableControlSet **out)
{
    if (out == nullptr) return false;
    if (!LoadUIScript(kScriptInstance, nullptr, nullptr, out, true)) return false;
    if (*out == nullptr) return false;
    cIGZUnknown *window = (*out)->GetWindowAt(0);
    if (window == nullptr) return false;
    auto *win = reinterpret_cast<ifaces::cIGZWin *>(window);
    if (win->GetParent() != nullptr) static_cast<ifaces::cIGZWin *>(win->GetParent())->RemoveChild(win);
    void *found = nullptr;
    bool result = false;
    if (window->QueryInterface(kWinProcHostIid, &found)) result = static_cast<cIGZWinProcHost *>(found)->SetWinProc(static_cast<cIGZWinProc *>(this));
    if (found != nullptr) static_cast<cIGZWinProcHost *>(found)->Release();
    return result;
}

void cTSWinProcBulldozeDialog::ArrangeForLot(const cIGZString *lotName)
{
    if (lotName == nullptr || mWindow.mObject == nullptr) return;
    cITSGlobals *globals = TSGlobals();
    if (globals != nullptr) {
        cITSNeighborhood *neighborhood = globals->GetNeighborhood();
        if (neighborhood != nullptr) {
            ifaces::cITSFamilyManager *families = globals->GetFamilyManager();
            if (families != nullptr) {
                ifaces::cITSLotInfo *lot = neighborhood->FindLotByName(lotName);
                if (lot != nullptr) {
                    auto *family = families->GetFamilyByLot(lot->GetLotNumber());
                    bool flag = lot->GetLotFlag();
                    if (family != nullptr) {
                        if (flag) {
                            mMode = 1;
                            if (mFirstText.mObject != nullptr) Say(mFirstText, kHomeWithFamily);
                            if (mSecondText.mObject != nullptr) Say(mSecondText, kHomeWithFamilyNote);
                        } else {
                            mMode = 2;
                            if (mFirstText.mObject != nullptr) Say(mFirstText, kHomeWithFamily);
                            if (mSecondText.mObject != nullptr) static_cast<ifaces::cIGZWin *>(mSecondText.mObject)->Hide();
                        }
                    } else if (lot->GetLotFlag()) {
                        mMode = 3;
                        if (mFirstText.mObject != nullptr) Say(mFirstText, kEmptyLot);
                        if (mSecondText.mObject != nullptr) Say(mSecondText, kEmptyLotNote);
                    } else {
                        mMode = 4;
                        if (mFirstText.mObject != nullptr) Say(mFirstText, kEmptyLot);
                        if (mSecondText.mObject != nullptr) static_cast<ifaces::cIGZWin *>(mSecondText.mObject)->Hide();
                    }
                }
            }
        }
    }
    if (mPanel.mObject == nullptr) return;
    auto *panel = static_cast<ifaces::cIGZWin *>(mPanel.mObject);
    RZUnknownSlot *texts[2] = {&mFirstText, &mSecondText};
    for (RZUnknownSlot *slot : texts) {
        auto *text = static_cast<ifaces::cIGZWin *>(slot->mObject);
        if (text != nullptr && text->IsVisible()) {
            int32_t y = mTopGap + text->GetBottom();
            panel->MoveTo(panel->GetLeft(), y);
        }
    }
    int32_t bottom = panel->GetBottom();
    static_cast<ifaces::cIGZWin *>(mWindow.mObject)->SetHeight(mBottomGap + bottom);
}

uint32_t cTSWinProcBulldozeDialog::Show(const cIGZString *lotName)
{
    if (mWindow.mObject == nullptr || mBusy) {
        mBusy = false;
        return 0;
    }
    ServiceQueryHolder holder;
    holder.QueryWithIdsA();
    if (holder.mObject == nullptr) {
        holder.ReleaseObject();
        mBusy = false;
        return 0;
    }
    auto *manager = static_cast<ifaces::cIGZWinMgr *>(holder.mObject);
    ArrangeForLot(lotName);
    auto *window = static_cast<ifaces::cIGZWin *>(mWindow.mObject);
    if (manager->GetMainWindow() != nullptr) {
        // Centre the window in the main one.
        auto *mainForHeight = static_cast<ifaces::cIGZWin *>(manager->GetMainWindow());
        auto *mainForWidth = static_cast<ifaces::cIGZWin *>(manager->GetMainWindow());
        int32_t windowHeight = window->GetHeight();
        int32_t y = (mainForHeight->GetHeight() - windowHeight) / 2;
        int32_t windowWidth = window->GetWidth();
        int32_t x = (mainForWidth->GetWidth() - windowWidth) / 2;
        window->MoveTo(x, y);
    }
    mBusy = true;
    uint32_t result = manager->DoModal(window);
    window->Hide();
    mBusy = false;
    holder.ReleaseObject();
    return result;
}

using Adapters = cTSWinProcBulldozeDialogAdapters;
bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnButton(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnButton(window, message);
}
bool __fastcall Adapters::LoadWindow(cITSWinProcBulldozeDialog *face, void *, cIGZScriptableControlSet **out)
{
    return static_cast<Self *>(face)->Self::LoadWindow(out);
}
uint32_t __fastcall Adapters::Show(cITSWinProcBulldozeDialog *face, void *, const cIGZString *lotName)
{
    return static_cast<Self *>(face)->Self::Show(lotName);
}
void __fastcall Adapters::ArrangeForLot(Self *self, void *, const cIGZString *lotName)
{
    self->Self::ArrangeForLot(lotName);
}
