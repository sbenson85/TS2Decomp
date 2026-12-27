// cTSWinProcFillDialog (src/ui/cTSWinProcFillDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcFillDialog.h"

#include "gz/GZCOM.h"
#include "gz/cIGZWinBtn.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cTSTreeStackElem.h"
#include "rz/MiscHelpersA.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSSimulator.h"
#include "ui/NeighborLookup.h"
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/ScriptDialogParts.h"
#include "ui/UINameText.h"
#include "ui/cIGZWinGen.h"
#include "ui/cITSWinProcFillBar.h"
#include "ui/cTSWinProcGradientFillBar.h"
#include "ui/cTSWinProcSimlessLotValueUI.h" // FormatIntegerLocalized
#include "ui/cTSWinProcThumbnail.h"
#include "ui/cTSWinProcTutorialProgressDialog.h" // SetChildCaption
#include "ui/cTSWinSceneGraph.h" // UIMakeMoneyString

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcFillDialog_vftable=??_7cTSWinProcFillDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcFillDialog_face_vftable=??_7cTSWinProcFillDialog@@6BcITSWinProcFillDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcFillDialog_object_vftable=??_7cTSWinProcFillDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcFillDialog_Constructor=??0cTSWinProcFillDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcFillDialog_Destructor=??1cTSWinProcFillDialog@@UAE@XZ")

namespace {

constexpr uint32_t kAnswerArgument = 0; // of the target

// The dialog primitive's operand: the kind of dialog, and the first of the locals that say what it is about.
constexpr size_t kKindByte = 9;
constexpr size_t kFirstLocalByte = 0xf;

// Those locals, counted from the first. A kind has only the ones its case in Bind reads.
enum Local : int32_t {
    kFirstValueLocal = 0,
    kPriceLocal = 1,
    kBaseCostLocal = 2,
    kLastValueLocal = 3,
    kStockLocal = 4,
    kNeighborLocal = 4,
    kStockCapacityLocal = 5,
    kPriceHighLocal = 6, // times kPriceHighUnit
};
constexpr int kLocalMissing = 0x7c; // what the original throws
constexpr int32_t kPriceHighUnit = 10000;
constexpr int32_t kUnitsInPrice = 50; // of what is bought by the unit

// `value` in lots of `size`, the last one perhaps not full.
int32_t DivideRoundingUp(int32_t value, int32_t size) { return (value - 1 + size) / size; }

// The locals of the tree that opened the dialog, from the one its operand names.
class FrameLocals {
public:
    FrameLocals(ifaces::cTSTreeStackElem *frame, int32_t first) : mFrame(frame), mFirst(first) {}
    bool Has(Local local) const { return mFrame->GetLocalCount() > mFirst + local; }
    void Require(Local local) const
    {
        if (!Has(local)) throw kLocalMissing;
    }
    int32_t Get(Local local) const { return static_cast<int16_t>(mFrame->GetLocal(mFirst + local)); }

private:
    ifaces::cTSTreeStackElem *mFrame;
    int32_t mFirst;
};

} // namespace

cITSWinProcFillDialog *__cdecl cTSWinProcFillDialog::Create() { return new cTSWinProcFillDialog; }

cTSWinProcFillDialog::cTSWinProcFillDialog() {}

cTSWinProcFillDialog::~cTSWinProcFillDialog() noexcept {}

bool cTSWinProcFillDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cITSObjectDialog::kIID) {
        *ppv = static_cast<cITSObjectDialog *>(this);
    } else if (riid == cITSWinProcFillDialog::kIid) {
        *ppv = static_cast<cITSWinProcFillDialog *>(this);
    } else {
        return cRZWinProc4::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

// ---- the script's side -----------------------------------------------------------------------------------------------

void cTSWinProcFillDialog::SetTarget(cTSObject *target)
{
    mState = kIdle;
    mTarget = target;
}

void cTSWinProcFillDialog::Bind(cITSObjectHandle *object, const void *parameters)
{
    mState = kIdle;
    mPriceUnits = 1;
    if (!mTarget || !object) return;
    cITSGlobals *const globals = TSGlobals();
    if (ifaces::GscObjectTable *const objects = globals ? globals->GetObjectTable() : nullptr)
        mStackObject = As<cTSObject>(objects->FindObject(object->GetObjectId()));

    const auto *const operand = static_cast<const uint8_t *>(parameters);
    const FrameLocals locals(As<ifaces::cTSTreeStackElem>(object), operand[kFirstLocalByte]);
    locals.Require(kLastValueLocal);
    mFirstValue = locals.Get(kFirstValueLocal);
    mPrice = locals.Get(kPriceLocal);
    mBaseCost = locals.Get(kBaseCostLocal);
    mLastValue = locals.Get(kLastValueLocal);
    mStock = 0;
    mStockCapacity = 0;

    switch (operand[kKindByte]) {
    case kFill:
        mScriptId = kFillScript;
        mPriceUnits = kUnitsInPrice;
        break;
    case kFillWithStock:
        mScriptId = kFillWithStockScript;
        mStock = locals.Get(kStockLocal);
        mStockCapacity = locals.Get(kStockCapacityLocal);
        mPriceUnits = kUnitsInPrice;
        mPrice %= kPriceHighUnit;
        if (locals.Has(kPriceHighLocal)) mPrice += locals.Get(kPriceHighLocal) * kPriceHighUnit;
        break;
    case kFillForSim:
        mScriptId = kFillForSimScript;
        locals.Require(kNeighborLocal);
        mNeighborId = locals.Get(kNeighborLocal);
        break;
    case kFillForSim2:
        mScriptId = kFillForSim2Script;
        locals.Require(kNeighborLocal);
        mNeighborId = locals.Get(kNeighborLocal);
        break;
    default: break;
    }
}

cRZString &cTSWinProcFillDialog::GetName()
{
    static cRZString name;
    return name;
}

bool cTSWinProcFillDialog::Show()
{
    LoadWindow();
    if (mWindow && !mShowing) {
        if (const nhood_preview::WindowManagerRef manager; manager) {
            mShowing = true;
            mState = kOpen;
            script_dialog::RunModally(manager.Get(), mWindow.Get());
            mShowing = false;
            return true;
        }
    }
    mShowing = false;
    return false;
}

void cTSWinProcFillDialog::Accept()
{
    CancelAmount();
    mState = kClosed;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcFillDialog::LoadWindow() { return !mWindow && script_dialog::LoadWindow(mScriptId, this); }

bool cTSWinProcFillDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mWindow->GetChildInterfaceRecursive(kAcceptButton, cIGZWinBtn::kIID, mAcceptButton.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kCancelButton, cIGZWinBtn::kIID, mCancelButton.AsPPVoid());
    MakeSlider(kSliderHost, mLastValue, mFirstValue, mLastValue, true, mFirstValue, mSlider);
    MakeSlider(kStockSliderHost, mStockCapacity, 0, mStock, false, mStock, mStockSlider);
    UpdateTexts();
    if (cITSNeighbor *const neighbor = NeighborById(mNeighborId)) ShowSim(neighbor);
    return true;
}

bool cTSWinProcFillDialog::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mAcceptButton = nullptr;
    mCancelButton = nullptr;
    mSlider = nullptr;
    mStockSlider = nullptr;
    return true;
}

void cTSWinProcFillDialog::MakeSlider(uint32_t hostId, int32_t max, int32_t first, int32_t last, bool editable,
                                      int32_t value, Slider &slider)
{
    cRZAutoRefCount<cIGZWinGen> host;
    if (!mWindow->GetChildInterfaceRecursive(hostId, cIGZWinGen::kIID, host.AsPPVoid())) return;
    if (!static_cast<uint8_t>(
            GZCOM()->GetClassObject(cITSWinProcFillBar::kClassId, cTSWinProcGradientFillBar::kIid, slider.AsPPVoid())))
        return;
    slider->SetOrientation(cITSWinProcFillBar::kVertical);
    slider->SetMin(0);
    slider->SetMax(max);
    slider->SetLowerLimit(first);
    slider->SetUpperLimit(last);
    slider->SetEditable(editable);
    slider->SetHostWindow(mWindow.Get());
    host->SetWinProc(slider->AsWinProc());
    slider->SetValue(value, false, false);
    slider->SetChanged(false);
}

void cTSWinProcFillDialog::ShowSim(cITSNeighbor *neighbor)
{
    auto *const person = As<cITSObjectSelector>(neighbor->GetPersonData());
    if (auto *const label = As<ifaces::cIGZWin>(mWindow->GetChildWindowFromIDRecursive(kSimNameText))) {
        cRZString first;
        cRZString last;
        person->CopyCatalogName(&first);
        person->CopyCatalogDescription(&last);
        cRZString caption;
        caption.Sprintf(static_cast<const cIGZString *>(label->GetCaption())->ToChar(),
                        ui_text::JoinFullName(&first, &last)->ToChar());
        label->SetCaption(&caption);
    }
    cRZAutoRefCount<cIGZWinGen> host;
    if (!mWindow->GetChildInterfaceRecursive(kPortraitHost, cIGZWinGen::kIID, host.AsPPVoid())) return;
    const cRZAutoRefCount<cITSWinProcThumbnail> portrait(new cTSWinProcThumbnail);
    host->SetWinProc(static_cast<cIGZWinProc *>(portrait->AsWinProc()));
    portrait->SetObjectInfo(person);
}

void cTSWinProcFillDialog::EnableAccept(bool enabled)
{
    if (mAcceptButton) As<ifaces::cIGZWin>(mAcceptButton->GetWindow())->SetFlag(nhood_preview::kFlagEnabled, enabled);
}

void cTSWinProcFillDialog::UpdateTexts()
{
    if (!mWindow || !mSlider) return;
    ifaces::cIGZWin *const window = mWindow.Get();
    const int32_t units = mSlider->GetValue() - mFirstValue;
    ui_text::SetChildCaption(window, kUnitsText, FormatIntegerLocalized(units));
    if (mStockSlider) ui_text::SetChildCaption(window, kStockText, FormatIntegerLocalized(mStock - units));
    ui_text::SetChildCaption(window, kUnitPriceText, UIMakeMoneyString(GetUnitPrice()));
    ui_text::SetChildCaption(window, kBaseCostText, UIMakeMoneyString(mBaseCost));
    const int32_t total = GetTotalCost(units);
    ui_text::SetChildCaption(window, kUnitsCostText, UIMakeMoneyString(total - mBaseCost));
    ui_text::SetChildCaption(window, kTotalCostText, UIMakeMoneyString(total));
    EnableAccept(units > 0);
}

int32_t cTSWinProcFillDialog::GetUnitPrice() { return DivideRoundingUp(mPrice, mPriceUnits); }

int32_t cTSWinProcFillDialog::GetTotalCost(int32_t units)
{
    return mBaseCost + DivideRoundingUp(mPrice * units, mPriceUnits);
}

// ---- the player's side -----------------------------------------------------------------------------------------------

bool cTSWinProcFillDialog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == nhood_preview::kCommandButtonClick) return OnButtonClick(window, message);
    if (message->param1 == cITSWinProcFillBar::kValueChanged) OnSliderMoved();
    return cRZWinProc4::OnCommand(window, message);
}

void cTSWinProcFillDialog::OnSliderMoved()
{
    int32_t units = mSlider->GetValue() - mFirstValue;
    cITSGlobals *const globals = TSGlobals();
    auto *const simulator = globals ? static_cast<cITSSimulator *>(globals->GetSimulator()) : nullptr;
    // One unit less, and the next message takes off another: the slider sends one for each value it is given.
    if (simulator && simulator->GetFamilyFunds() < GetTotalCost(units))
        mSlider->SetValue(mSlider->GetValue() - 1, false, false);
    if (mSlider->GetValue() < mFirstValue) {
        mSlider->SetValue(mFirstValue, false, false);
        units = 0;
    }
    if (mStockSlider) {
        if (units > mStock) {
            units = mStock;
            mSlider->SetValue(mFirstValue + units, false, false);
        }
        mStockSlider->SetValue(mStock - units, false, false);
    }
    UpdateTexts();
}

bool cTSWinProcFillDialog::OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!window) return false;
    switch (static_cast<uint32_t>(message->param2)) {
    case kAcceptButton: return AcceptAmount();
    case kCancelButton: return CancelAmount();
    default: return false;
    }
}

bool cTSWinProcFillDialog::AcceptAmount()
{
    if (!mWindow) return false;
    if (mTarget && mSlider)
        mTarget->SetArgument(kAnswerArgument, static_cast<uint32_t>(mSlider->GetValue() - mFirstValue));
    ServiceCallWithHeld(mWindow.Get(), 1);
    mState = kCommandA;
    return true;
}

bool cTSWinProcFillDialog::CancelAmount()
{
    if (!mWindow) return false;
    ServiceCallWithHeld(mWindow.Get(), 0);
    mState = kCommandB;
    return true;
}
