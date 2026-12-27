// cTSWinProcWantInfoPopup (src/ui/cTSWinProcWantInfoPopup.h). Built /O1 as the game's.
#include "ui/cTSWinProcWantInfoPopup.h"

#include "game/vtable.h"
#include "gz/cGZWin.h" // SetChildFlagNotify, kFlagBufferAlpha
#include "gz/cIGZWinText.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cITSBehavior.h"
#include "ifaces/cITSBehaviorConstants.h"
#include "ifaces/cITSDataTables.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "rz/Singleton_20ddfb.h"
#include "simantics/BconTable.h" // kBconTableInterfaceId
#include "ts/DataTableValue.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ts/cTSWantDefinition.h"
#include "ui/ObjectPicture.h" // GetThumbnailService
#include "ui/VacationDialogParts.h" // TableText
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUIPaintingService.h" // ApplyAlphaMask
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSWinProcSimlessLotValueUI.h" // FormatIntegerLocalized

#pragma comment(linker, "/alternatename:_cTSWinProcWantInfoPopup_Constructor=??0cTSWinProcWantInfoPopup@@QAE@I@Z")
#pragma comment(linker, "/alternatename:_cTSWinProcWantInfoPopup_Destructor=??1cTSWinProcWantInfoPopup@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcWantInfoPopup_vftable=??_7cTSWinProcWantInfoPopup@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcWantInfoPopup_popup_vftable=??_7cTSWinProcWantInfoPopup@@6BcITSWinProcPopup@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcWantInfoPopup_want_vftable=??_7cTSWinProcWantInfoPopup@@6B@")

namespace {

constexpr uint32_t kMarkedLevel = 2; // of a want's definition
constexpr uint32_t kNeighborData = 0x1f; // of a person's data: the neighbor's id

// The texts of the description's last lines.
constexpr uint32_t kTextGroup = 0x7f96c284;
constexpr uint16_t kWantTexts = 0x9f;
constexpr uint16_t kInfluenceText = 9;
constexpr uint16_t kScoreText = 0xc;
constexpr uint16_t kInfluenceTexts = 0xd8;
constexpr uint16_t kBoundlessText = 0x3c;

// The tuning of influence.
constexpr uint32_t kInfluenceTuning = 0x156;
constexpr uint32_t kBoundlessInfluenceFactor = 0xf;

ifaces::cIGZWin *WindowOf(cIGZWinText *text) { return As<ifaces::cIGZWin>(text->GetWindow()); }

void MoveTo(ifaces::cIGZWin *window, int32_t top) { window->MoveTo(window->GetLeft(), top); }

// A line "<label> +<number>", or " <number>" for a negative one, which brings its own sign.
cRZString ValueLine(uint16_t label, int32_t value, const cRZString &number)
{
    cRZString amount;
    amount.Sprintf(value < 0 ? " %s" : " +%s", number.ToChar());
    cRZString line("\n");
    line.Append(*vacation_ui::TableText(kWantTexts, label, kTextGroup).AsInterface());
    line.Append(amount);
    return line;
}

bool HasBoundlessInfluence(ifaces::cITSNeighbor *neighbor)
{
    static constexpr char kEntry[] = "Boundless Influence";
    ifaces::cITSDataTables *const tables = neighbor ? neighbor->GetDataTables(1) : nullptr;
    if (!tables) return false;
    const DataTableValue key(kEntry);
    return tables->HasEntry(1, &key) && tables->GetBoolEntry(1, kEntry);
}

// How often a gain of influence counts for a Sim with boundless influence, by the Sim's own tuning.
int16_t BoundlessFactor(cITSPerson *person)
{
    cRZAutoRefCount<ifaces::cITSBehaviorConstants> constants;
    As<ifaces::cITSBehavior>(person->GetSimObject()->GetObjectInfo()->GetBehavior())
        ->GetConstants(kInfluenceTuning, kBconTableInterfaceId, constants.AsPPVoid());
    return constants->GetConstant(kBoundlessInfluenceFactor);
}

// The selected Sim, if it has boundless influence.
cITSPerson *FindBoundlessPerson()
{
    auto *const person = As<cITSPerson>(TSGlobals()->GetObjectTable()->GetSelectedPerson());
    if (!person) return nullptr;
    const auto id = static_cast<int16_t>(person->GetPersonData(kNeighborData, 1));
    return HasBoundlessInfluence(TSGlobals()->GetNeighborManager()->GetNeighbor(id, 1)) ? person : nullptr;
}

// Shows `image`, cut to the shape of `mask`; hides the control when there is none.
void ShowImage(cIGZWinBitmap *control, cIGZBuffer *image, cIGZBuffer *mask)
{
    auto *const window = static_cast<ifaces::cIGZWin *>(control->GetWindow());
    if (!image) {
        window->Hide();
        return;
    }
    if (mask) ui_image::ApplyAlphaMask(mask, image);
    control->SetImage(As<cIGZLegacyImage>(image));
    window->SetVisible(1);
}

} // namespace

cTSWinProcWantInfoPopup::cTSWinProcWantInfoPopup(uint32_t scriptInstance) : mScriptInstance(scriptInstance) {}

cTSWinProcWantInfoPopup::~cTSWinProcWantInfoPopup() noexcept {}

bool cTSWinProcWantInfoPopup::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIID) return cTSWinProcPopup::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcWantInfoPopup *>(this);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

ifaces::cIGZWin *cTSWinProcWantInfoPopup::Child(uint32_t id) const
{
    return static_cast<ifaces::cIGZWin *>(Window()->GetChildWindowFromID(id));
}

ifaces::cIGZWin *cTSWinProcWantInfoPopup::Descendant(uint32_t id) const
{
    return static_cast<ifaces::cIGZWin *>(Window()->GetChildWindowFromIDRecursive(id));
}

cRZAutoRefCount<cIGZWinText> cTSWinProcWantInfoPopup::TextControl(uint32_t id) const
{
    cRZAutoRefCount<cIGZWinText> text;
    Window()->GetChildInterface(id, cIGZWinText::kIID, text.AsPPVoid());
    return text;
}

int32_t cTSWinProcWantInfoPopup::GapBetween(uint32_t upperId, uint32_t lowerId) const
{
    ifaces::cIGZWin *const upper = Child(upperId);
    ifaces::cIGZWin *const lower = Child(lowerId);
    return upper && lower ? lower->GetTop() - upper->GetBottom() : 0;
}

uint32_t cTSWinProcWantInfoPopup::GetScriptInstance() { return mScriptInstance ? mScriptInstance : kDefaultScript; }

// Takes the places of the texts in the script, for the texts to keep their distances.
bool cTSWinProcWantInfoPopup::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    SetBodyControlId(kBody);
    SetPointerControl(mIsPointerBelow ? kPointerBelow : kPointerAbove, mIsPointerBelow);
    if (!cTSWinProcPopup::OnGenMessage5(window, message)) return false;

    if (ifaces::cIGZWin *const description = Child(kDescriptionText); description && Child(kTipText)) {
        mTipGap = GapBetween(kDescriptionText, kTipText);
        mMinDescriptionHeight = description->GetHeight();
    }
    mLineGap = GapBetween(kTipText, kTipLine);
    mFooterGap = GapBetween(kTipLine, kFooterText);
    ifaces::cIGZWin *const footer = Child(kFooterText);
    ifaces::cIGZWin *const footerIcon = Child(kFooterIcon);
    mFooterIconOffset = footer && footerIcon ? footerIcon->GetTop() - footer->GetTop() : 0;
    if (footer) mBottomMargin = Window()->GetHeight() - footer->GetBottom();
    return true;
}

// Gives the other body the size the base class has given the first.
void cTSWinProcWantInfoPopup::UpdateLayout()
{
    cTSWinProcPopup::UpdateLayout();
    if (!Window()) return;
    ifaces::cIGZWin *const alternate = Descendant(kBodyAlternate);
    ifaces::cIGZWin *const body = Descendant(kBody);
    if (alternate && body) alternate->SetSize(body->GetWidth(), body->GetHeight());
}

void cTSWinProcWantInfoPopup::ShowBackground()
{
    if (!Window()) return;
    const uint32_t pointer = mIsPointerBelow ? kPointerBelow : mIsAlternate ? kPointerAboveAlternate : kPointerAbove;
    const auto show = [this](uint32_t id, bool visible) {
        ifaces::cIGZWin *const window = Descendant(id);
        if (!window) return;
        if (visible) window->SetVisible(1);
        else window->Hide();
    };
    show(kBodyAlternate, mIsAlternate);
    show(kBody, !mIsAlternate);
    for (const uint32_t id : {kPointerBelow, kPointerAbove, kPointerAboveAlternate}) show(id, id == pointer);
}

void cTSWinProcWantInfoPopup::SetScoreIsEmpty(bool on)
{
    mIsAlternate = on;
    if (Window()) ShowBackground();
}

// ---- the want --------------------------------------------------------------------------------------------------------

void cTSWinProcWantInfoPopup::OnBeforeShow()
{
    if (!Window() || !mWant) return;
    ShowBackground();
    SetChildFlagNotify(Window(), kLevel2Mark, mWant->GetDefinition()->GetLevel() == kMarkedLevel, 0);

    // The texts stand below each other, and the window grows with them.
    int32_t bottom = 0;
    if (const auto description = TextControl(kDescriptionText)) bottom = ShowDescription(description.Get());
    if (const auto tip = TextControl(kTipText)) bottom = ShowTip(tip.Get(), bottom + mTipGap);
    if (ifaces::cIGZWin *const line = Child(kTipLine)) {
        MoveTo(line, bottom + mLineGap);
        bottom = line->GetBottom();
    }
    if (const auto footer = TextControl(kFooterText)) bottom = PlaceFooter(footer.Get(), bottom + mFooterGap);
    ShowPicture();
    ShowIcon();
    Window()->SetHeight(bottom + mBottomMargin);
    UpdateLayout();
}

// What the want is, and on a line each the aspiration points and the influence it is worth.
cRZString cTSWinProcWantInfoPopup::GetDescription()
{
    cRZString text;
    mWant->FormatDescription(&text, false, '\n', '\n');
    if (const int32_t score = mWant->GetScore()) text.Append(ValueLine(kScoreText, score, *FormatIntegerLocalized(score)));
    if (const int32_t influence = mWant->GetInfluence()) {
        cRZString number(*FormatIntegerLocalized(influence));
        if (cITSPerson *const person = FindBoundlessPerson()) {
            cRZString note;
            note.Sprintf(vacation_ui::TableText(kInfluenceTexts, kBoundlessText, kTextGroup).ToChar(),
                         FormatIntegerLocalized(BoundlessFactor(person))->ToChar());
            number += "(";
            number.Append(note);
            number += ")";
        }
        text.Append(ValueLine(kInfluenceText, influence, number));
    }
    return text;
}

int32_t cTSWinProcWantInfoPopup::ShowDescription(cIGZWinText *text)
{
    const cRZString description = GetDescription();
    text->SetCaption(&description);
    text->SizeToText(false, false);
    ifaces::cIGZWin *const window = WindowOf(text);
    if (static_cast<uint32_t>(window->GetHeight()) < mMinDescriptionHeight) window->SetHeight(mMinDescriptionHeight);
    return window->GetBottom();
}

int32_t cTSWinProcWantInfoPopup::ShowTip(cIGZWinText *text, int32_t top)
{
    MoveTo(WindowOf(text), top);
    cRZString tip;
    mWant->GetTooltipString(&tip);
    text->SetCaption(&tip);
    text->SizeToText(false, false);
    const int32_t bottom = WindowOf(text)->GetBottom();
    if (ifaces::cIGZWin *const frame = Child(kTipFrame)) MoveTo(frame, WindowOf(text)->GetTop());
    return bottom;
}

int32_t cTSWinProcWantInfoPopup::PlaceFooter(cIGZWinText *text, int32_t top)
{
    MoveTo(WindowOf(text), top);
    text->SizeToText(false, false);
    const int32_t bottom = WindowOf(text)->GetBottom();
    if (ifaces::cIGZWin *const icon = Child(kFooterIcon)) MoveTo(icon, WindowOf(text)->GetTop() + mFooterIconOffset);
    if (ifaces::cIGZWin *const frame = Child(kTipFrame)) frame->SetHeight(bottom - frame->GetTop());
    return bottom;
}

// ---- the pictures ----------------------------------------------------------------------------------------------------

// The thing the want is about, or without one the want's own icon.
void cTSWinProcWantInfoPopup::ShowPicture()
{
    cRZAutoRefCount<cIGZWinBitmap> control;
    if (!Window()->GetChildInterfaceRecursive(kPicture, cIGZWinBitmap::kIID, control.AsPPVoid())) return;
    if (!mPictureMask) control->GetImage(cIGZBuffer::kIid, mPictureMask.AsPPVoid());

    auto *const window = static_cast<ifaces::cIGZWin *>(control->GetWindow());
    const uint32_t width = window->GetWidth();
    const uint32_t height = window->GetHeight();
    cRZAutoRefCount<cIGZBuffer> image;
    bool isPrebuilt = false;
    if (cITSUIThumbnailService *const thumbnails = GetThumbnailService()) {
        auto *const target = As<cITSObjectSelector>(mWant->GetTargetSelector());
        if (!target) {
            const cGZPersistResourceKey icon = mWant->GetPrimaryIcon();
            isPrebuilt = thumbnails->GetResourceThumbnail(&icon, width, height, cIGZBuffer::kIid, image.AsPPVoid(), true);
        } else if (target->IsPortalType()) { // a person
            thumbnails->GetScaledSelectorThumbnail(target, width, height, cIGZBuffer::kIid, image.AsPPVoid(), true, true);
        } else {
            thumbnails->GetScaledCatalogThumbnail(&isPrebuilt, target, width, height, cIGZBuffer::kIid, image.AsPPVoid(),
                                                  true, mWant->GetLevel());
        }
    }
    ShowImage(control.Get(), image.Get(), mPictureMask.Get());
    if (image) window->SetFlag(cGZWin::kFlagBufferAlpha, !isPrebuilt);
}

void cTSWinProcWantInfoPopup::ShowIcon()
{
    cRZAutoRefCount<cIGZWinBitmap> control;
    if (!Window()->GetChildInterfaceRecursive(kIcon, cIGZWinBitmap::kIID, control.AsPPVoid())) return;
    if (!mIconMask) control->GetImage(cIGZBuffer::kIid, mIconMask.AsPPVoid());

    auto *const window = static_cast<ifaces::cIGZWin *>(control->GetWindow());
    const uint32_t width = window->GetWidth();
    const uint32_t height = window->GetHeight();
    cRZAutoRefCount<cIGZBuffer> image;
    if (cITSUIThumbnailService *const thumbnails = GetThumbnailService()) {
        const cGZPersistResourceKey icon = mWant->GetSecondaryIcon();
        thumbnails->GetResourceThumbnail(&icon, width, height, cIGZBuffer::kIid, image.AsPPVoid(), true);
    }
    ShowImage(control.Get(), image.Get(), mIconMask.Get());
}
