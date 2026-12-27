// cTSWinProcAspirationScorePopup (src/ui/cTSWinProcAspirationScorePopup.h). Built /O1 as the game's.
#include "ui/cTSWinProcAspirationScorePopup.h"

#include "game/vtable.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cGZWin.h"                    // kFlagBufferAlpha
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinText.h"
#include "gz/cRZAutoRefCount.h"
#include "ts/cTSPerson.h"
#include "ts/cTSWantInstance.h"
#include "ts/cTSWantSimulator.h"
#include "ui/CalloutParts.h"
#include "ui/ObjectPicture.h"       // GetThumbnailService
#include "ui/VacationDialogParts.h" // TableText
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUIPaintingService.h" // ApplyAlphaMask
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSWinProcSetAspirationDialog.h" // aspiration::Bits

#pragma comment(linker, "/alternatename:_cTSWinProcAspirationScorePopup_Constructor=??0cTSWinProcAspirationScorePopup@@QAE@I@Z")
#pragma comment(linker, "/alternatename:_cTSWinProcAspirationScorePopup_Destructor=??1cTSWinProcAspirationScorePopup@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcAspirationScorePopup_vftable=??_7cTSWinProcAspirationScorePopup@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcAspirationScorePopup_popup_vftable=??_7cTSWinProcAspirationScorePopup@@6BcITSWinProcPopup@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcAspirationScorePopup_own_vftable=??_7cTSWinProcAspirationScorePopup@@6B@")

namespace {

using vacation_ui::TableText;

constexpr uint32_t kAspirationData = 0x2e; // of a person's data: aspiration::Bits

constexpr uint16_t kAspirationTexts = 0x91;
constexpr uint16_t kNameFormat = 0x18;
constexpr uint16_t kGoodScoreText = 0x26;
constexpr uint16_t kHighScoreText = 0x27;
constexpr int32_t kGoodScore = 50;
constexpr int32_t kHighScore = 75;

constexpr uint16_t kWantTexts = 0x9f;
constexpr uint16_t kLifetimeWantFormat = 8;

// The texts about a score: a table for each age, and in it 13 for each aspiration, of which two are about each level, of
// a man and of a woman. Toddlers and children share a table and have no aspirations to tell apart.
constexpr uint16_t kAdultTexts = 0x9a;
constexpr uint16_t kChildTexts = 0x9b;
constexpr uint16_t kTeenTexts = 0x9c;
constexpr uint16_t kElderTexts = 0x9d;
struct LevelTexts {
    uint16_t mTable;
    uint32_t mFirst;
};

// 0 for the aspiration to grow up, which these ages do not have.
uint32_t FirstLevelText(uint32_t aspiration)
{
    switch (aspiration) {
    case aspiration::kRomance: return 1;
    case aspiration::kFamily: return 0xe;
    case aspiration::kPopularity: return 0x1b;
    case aspiration::kFortune: return 0x28;
    case aspiration::kKnowledge: return 0x35;
    case aspiration::kPleasure: return 0x42;
    case aspiration::kGrilledCheese: return 0x4f;
    default: return 0;
    }
}

LevelTexts LevelTextsFor(cITSPerson *person, uint32_t aspiration)
{
    if (person->IsAdult()) return {kAdultTexts, FirstLevelText(aspiration)};
    if (person->IsTeen()) return {kTeenTexts, FirstLevelText(aspiration)};
    if (person->IsElder()) return {kElderTexts, FirstLevelText(aspiration)};
    if (person->IsToddler()) return {kChildTexts, 1};
    if (person->IsChild()) return {kChildTexts, 0xe};
    return {0, 0};
}

// The one of the Sim's aspirations that is not the secondary one.
uint32_t PrimaryAspiration(cITSPerson *person)
{
    const auto aspirations = static_cast<uint16_t>(person->GetPersonData(kAspirationData, 1));
    const int16_t secondary = WantGetSecondaryAspiration(As<ifaces::cITSPerson>(person));
    return secondary > 0 ? aspirations ^ static_cast<uint16_t>(secondary) : aspirations;
}

cITSWantInstance *LifetimeWant(cITSPerson *person)
{
    cITSWantSimulator *const wants = callout::WantSimulator();
    return wants ? static_cast<cITSWantInstance *>(wants->Value40(static_cast<int16_t>(person->GetSimRow()))) : nullptr;
}

void SetShown(cIGZWinBitmap *picture, bool visible)
{
    auto *const window = static_cast<cIGZWin *>(picture->GetWindow());
    if (visible) window->SetVisible(1);
    else window->Hide();
}

} // namespace

cTSWinProcAspirationScorePopup::cTSWinProcAspirationScorePopup(uint32_t scriptInstance) : mScriptInstance(scriptInstance)
{
}

cTSWinProcAspirationScorePopup::~cTSWinProcAspirationScorePopup() noexcept {}

bool cTSWinProcAspirationScorePopup::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcAspirationScorePopup::kIid) return cTSWinProcPopup::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcAspirationScorePopup *>(this);
    AddRef();
    return true;
}

uint32_t cTSWinProcAspirationScorePopup::GetScriptInstance() { return mScriptInstance ? mScriptInstance : kDefaultScript; }

// Takes the distances the texts have in the script.
bool cTSWinProcAspirationScorePopup::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcPopup::OnGenMessage5(window, message)) return false;
    cIGZWin *const popup = callout::WindowOf(*this);
    mIntroGap = callout::GapBetween(popup, callout::kHeaderText, callout::kIntroText);
    mIntroIconOffset = callout::TopOffset(popup, callout::kIntroIcon, callout::kIntroText);
    mNameGap = callout::GapBetween(popup, callout::kHeaderFrame, callout::kNameText);
    mWantHeadingGap = callout::GapBetween(popup, kLevelText, kWantHeading);
    mWantPanelGap = callout::GapBetween(popup, kWantHeading, kWantPanel);
    mWantTipGap = callout::GapBetween(As<cIGZWin>(popup->GetChildWindowFromIDRecursive(kWantDescription)),
                                      As<cIGZWin>(popup->GetChildWindowFromIDRecursive(kWantTip)));
    cIGZWin *const panel = callout::Child(popup, kWantPanel);
    mMinWantPanelHeight = panel ? panel->GetHeight() : 0;
    mFooterGap = callout::GapBetween(popup, kWantPanel, callout::kFooterFrame);
    if (cIGZWin *const frame = callout::Child(popup, callout::kFooterFrame))
        mBottomMargin = callout::MarginBelow(popup, frame);
    return true;
}

void cTSWinProcAspirationScorePopup::OnBeforeShow()
{
    cIGZWin *const window = callout::WindowOf(*this);
    if (!window) return;
    const cRZAutoRefCount<cITSPerson> person(callout::SelectedPerson());
    if (!person) return;
    const cRZString name = callout::NameOf(person.Get());
    const uint32_t aspiration = PrimaryAspiration(person.Get());

    callout::TextColumn column(window);
    column.AddHeader(mIntroGap, mIntroIconOffset);
    if (const auto text = column.Place(callout::kNameText, mNameGap))
        column.Fit(text.Get(), callout::NameLine(kAspirationTexts, kNameFormat, name));
    ShowLevel(column, person.Get(), aspiration);
    ShowLifetimeWant(column, LifetimeWant(person.Get()), name);
    column.AddFooter(callout::kFooterText, mFooterGap);
    window->SetHeight(column.Bottom() + GetPointerHeightDelta() + mBottomMargin);
    UpdateLayout();
}

void cTSWinProcAspirationScorePopup::ShowLevel(callout::TextColumn &column, cITSPerson *person, uint32_t aspiration)
{
    const auto text = column.Place(kLevelText, 0);
    if (!text) return;
    const LevelTexts texts = LevelTextsFor(person, aspiration);
    cITSWantSimulator *const wants = callout::WantSimulator();
    uint32_t entry = texts.mFirst;
    if (wants) entry += 2 * wants->LevelForKey(person);
    if (!person->IsMale()) ++entry;
    cRZString caption(*TableText(texts.mTable, static_cast<uint16_t>(entry), callout::kTextGroup).AsInterface());
    if (wants) {
        const auto score = static_cast<int32_t>(wants->ScoreAttributeA2(person, 1));
        if (score >= kGoodScore) {
            const uint16_t praise = score >= kHighScore ? kHighScoreText : kGoodScoreText;
            caption += " ";
            caption.Append(*TableText(kAspirationTexts, praise, callout::kTextGroup).AsInterface());
        }
    }
    text->SetCaption(&caption);
    column.EndWithUnfitted(text.Get(), kLevelIcon);
}

// Without a lifetime want its part of the callout is hidden and takes no room.
void cTSWinProcAspirationScorePopup::ShowLifetimeWant(callout::TextColumn &column, cITSWantInstance *want,
                                                      const cRZString &name)
{
    const auto heading = column.Find(kWantHeading);
    cIGZWin *const panel = callout::Child(callout::WindowOf(*this), kWantPanel);
    if (!want) {
        if (heading) callout::WindowOf(heading.Get())->Hide();
        if (panel) panel->Hide();
        return;
    }
    if (heading) {
        callout::MoveTo(callout::WindowOf(heading.Get()), column.Bottom() + mWantHeadingGap);
        column.Fit(heading.Get(), callout::NameLine(kWantTexts, kLifetimeWantFormat, name));
    }
    if (!panel) return;
    panel->MoveTo(callout::WindowOf(heading.Get())->GetLeft(), column.Bottom() + mWantPanelGap);
    ShowWantPicture(want);
    ShowWantTexts(panel, want);
    panel->SetVisible(1);
    column.EndWith(panel);
}

void cTSWinProcAspirationScorePopup::ShowWantPicture(cITSWantInstance *want)
{
    cIGZWin *const window = callout::WindowOf(*this);
    cRZAutoRefCount<cIGZWinBitmap> picture;
    if (!window->GetChildInterfaceRecursive(kWantPicture, cIGZWinBitmap::kIID, picture.AsPPVoid())) return;
    cRZAutoRefCount<cIGZWinBitmap> mark;
    window->GetChildInterfaceRecursive(kWantMark, cIGZWinBitmap::kIID, mark.AsPPVoid());

    auto *const pictureWindow = static_cast<cIGZWin *>(picture->GetWindow());
    cRZAutoRefCount<cIGZBuffer> mask;
    picture->GetImage(cIGZBuffer::kIid, mask.AsPPVoid());
    cRZAutoRefCount<cIGZBuffer> image;
    bool isPrebuilt = false;
    if (cITSUIThumbnailService *const thumbnails = GetThumbnailService()) {
        const cGZPersistResourceKey icon = want->GetPrimaryIcon();
        isPrebuilt = thumbnails->GetResourceThumbnail(&icon, pictureWindow->GetWidth(), pictureWindow->GetHeight(),
                                                      cIGZBuffer::kIid, image.AsPPVoid(), true);
    }
    const bool hasImage = image.Get() != nullptr;
    if (hasImage) {
        if (mask) ui_image::ApplyAlphaMask(mask.Get(), image.Get());
        picture->SetImage(As<cIGZLegacyImage>(image.Get()));
    }
    SetShown(picture.Get(), hasImage);
    if (hasImage) pictureWindow->SetFlag(cGZWin::kFlagBufferAlpha, !isPrebuilt);
    if (mark) SetShown(mark.Get(), hasImage && want->HasId());
}

// What the want is and is worth, and below it the tip; the panel grows with them.
void cTSWinProcAspirationScorePopup::ShowWantTexts(cIGZWin *panel, cITSWantInstance *want)
{
    cIGZWin *const window = callout::WindowOf(*this);
    cRZAutoRefCount<cIGZWinText> description;
    if (window->GetChildInterfaceRecursive(kWantDescription, cIGZWinText::kIID, description.AsPPVoid())) {
        cRZString caption;
        want->FormatDescription(&caption, true, '\n', ' ');
        description->SetCaption(&caption);
        description->SizeToText(false, false);
    }
    cRZAutoRefCount<cIGZWinText> tip;
    if (!window->GetChildInterfaceRecursive(kWantTip, cIGZWinText::kIID, tip.AsPPVoid())) return;
    cRZString caption;
    want->GetTooltipString(&caption);
    cIGZWin *const tipWindow = callout::WindowOf(tip.Get());
    if (description) callout::MoveTo(tipWindow, callout::WindowOf(description.Get())->GetBottom() + mWantTipGap);
    tip->SetCaption(&caption);
    tip->SizeToText(false, false);
    const int32_t bottom = tipWindow->GetBottom();
    if (bottom > mMinWantPanelHeight) panel->SetHeight(bottom);
}
