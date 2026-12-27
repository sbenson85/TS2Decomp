// The dialog that says what a novel is about (src/ui/cTSWinProcWriteNovelDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcWriteNovelDialog.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWin.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinScrollbar2.h"
#include "ifaces/GscObjectDefTable.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters2.h"   // GetUIServiceManager
#include "ts/cITSGlobals.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ui/cGZWinScrollbar2.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUIPaintingService.h" // ScaleBuffer
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"

#pragma comment(linker, "/alternatename:_cTSWinProcWriteNovelDialog_Constructor=??0cTSWinProcWriteNovelDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcWriteNovelDialog_Destructor=??1cTSWinProcWriteNovelDialog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcWriteNovelDialog_vftable=??_7cTSWinProcWriteNovelDialog@@6BcTSWinProcBaseDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcWriteNovelDialog_object_vftable=??_7cTSWinProcWriteNovelDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcWriteNovelDialog_face_vftable=??_7cTSWinProcWriteNovelDialog@@6BcITSWinProcWriteNovelDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcWriteNovelDialog_filter_vftable=??_7cTSWinProcWriteNovelDialog@@6BcIGZWinMessageFilter@@@")

using Window = ifaces::cIGZWin;

namespace {

using Dialog = cTSWinProcWriteNovelDialog;

constexpr int32_t kIcons = 44, kGenres = 7;
constexpr int32_t kLastIconPage = kIcons / Dialog::kIconsPerPage;
constexpr int32_t kLastGenrePage = kGenres / Dialog::kGenresPerPage;

// How far the sliders move for a page, and how much of them their thumbs take at the end.
constexpr int32_t kIconSliderPage = 50, kGenreSliderPage = 30;
constexpr float kSliderThumb = 20.0f;

// The object whose package has the pictures: the icons by their numbers, the genres from kGenrePictures on.
constexpr uint32_t kPicturesObject = 0xb462e927;
constexpr uint32_t kNoPicture = 0;
constexpr uint32_t kGenrePictures = 0x100;

constexpr uint32_t kGenreArgument = 5; // of the target; the chosen icons are the ones before

// The windows of the UI scripts that are shown once for each picture.
constexpr uint32_t kIconPlaceScript = 0x0bb40022;
constexpr uint32_t kGenrePlaceScript = 0x0bb40023;
constexpr uint32_t kPlaceButton = 5, kPlacePicture = 6;
constexpr int32_t kIconsPerColumn = 3, kIconGap = 5;
constexpr int32_t kGenreGap = 25;
constexpr int32_t kChosenIconGap = 28;

Window *ChildOf(Window *window, uint32_t id) { return static_cast<Window *>(window->GetChildWindowFromIDRecursive(id)); }

cRZAutoRefCount<cIGZWinBtn> ButtonIn(Window *window, uint32_t id)
{
    cRZAutoRefCount<cIGZWinBtn> button;
    window->GetChildInterfaceRecursive(id, cIGZWinBtn::kIID, button.AsPPVoid());
    return button;
}

cRZAutoRefCount<cIGZWinScrollbar2> SliderIn(Window *window, uint32_t id)
{
    cRZAutoRefCount<cIGZWinScrollbar2> slider;
    window->GetChildInterfaceRecursive(id, cIGZWinScrollbar2::kIID, slider.AsPPVoid());
    return slider;
}

// A new window of the UI script `script`, at (x, y) in `host`; null without that script.
Window *AddPlace(uint32_t script, Window *host, int32_t x, int32_t y)
{
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    LoadUIScript(script, nullptr, nullptr, controls.AsOut(), false);
    if (!controls) return nullptr;
    controls->SetOwnsWindows(false);
    auto *const place = As<Window>(controls->GetWindowAt(0));
    host->InsertChild(place);
    place->MoveTo(x, y);
    return place;
}

// Sets up the button in a place that was just added. `listener` hears of the clicks on `listenTo`, or on the button itself.
void SetUpButton(Window *place, uint32_t id, cIGZWinMessageFilter *listener, Window *listenTo = nullptr)
{
    const cRZAutoRefCount<cIGZWinBtn> button = ButtonIn(place, kPlaceButton);
    if (!button) return;
    button->GetWindow()->SetID(id);
    button->SetOnState(false);
    (listenTo ? listenTo : As<Window>(button->GetWindow()))->AddMessageHook(listener);
    button->GetWindow()->SetFlag(cGZWin::kFlagEnabled, 1);
    button->GetWindow()->SetFlag(cGZWin::kFlagVisible, 1);
}

void SetUpSlider(cIGZWinScrollbar2 *slider, int32_t maxValue, int32_t visibleRange, int32_t increment, int32_t value)
{
    slider->SetMinValue(0, true);
    slider->SetMaxValue(maxValue, true);
    slider->SetVisibleRange(visibleRange, true);
    slider->SetIncrement(increment);
    slider->SetValue(value, false);
}

// The page a slider of `sliderPage` a page stands for.
int32_t PageOf(cIGZWinScrollbar2 *slider, int32_t lastPage, int32_t sliderPage)
{
    const auto last = static_cast<float>(lastPage);
    const float range = last * static_cast<float>(sliderPage) - kSliderThumb;
    return static_cast<int32_t>(static_cast<float>(slider->Value()) / range * last);
}

} // namespace

// ---- life ------------------------------------------------------------------------------------------------------------

cITSWinProcWriteNovelDialog *__cdecl cTSWinProcWriteNovelDialog::Create() { return new cTSWinProcWriteNovelDialog; }

cTSWinProcWriteNovelDialog::cTSWinProcWriteNovelDialog() = default;
cTSWinProcWriteNovelDialog::~cTSWinProcWriteNovelDialog() noexcept = default;

bool cTSWinProcWriteNovelDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcWriteNovelDialog::kIid) return cTSWinProcBaseObjectDialog::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcWriteNovelDialog *>(this);
    AddRef();
    return true;
}

bool cTSWinProcWriteNovelDialog::OnGenMessage5(Window *window, WindowMessage *message)
{
    if (!cTSWinProcBaseObjectDialog::OnGenMessage5(window, message)) return false;
    mDialog = window;
    mGenre = kNoGenre;
    for (int32_t &icon : mChosen) icon = 0;
    mIconPage = 0;
    mGenrePage = 0;
    mChosenCount = 0;
    for (const uint32_t button : {kPreviousIcons, kNextIcons, kPreviousGenres, kNextGenres})
        Child(button)->AddMessageHook(static_cast<cIGZWinMessageFilter *>(this));
    EnableAccept(false);
    return true;
}

void cTSWinProcWriteNovelDialog::FillDialog()
{
    MakeIcons();
    MakeGenres();
    MakeChosenIcons();
}

Window *cTSWinProcWriteNovelDialog::Child(uint32_t id) const { return ChildOf(mDialog.Get(), id); }

cRZAutoRefCount<cIGZWinBtn> cTSWinProcWriteNovelDialog::Button(uint32_t id) const { return ButtonIn(mDialog.Get(), id); }

void cTSWinProcWriteNovelDialog::EnableAccept(bool enabled)
{
    Child(kAcceptButton)->SetFlag(cGZWin::kFlagEnabled, enabled);
}

void cTSWinProcWriteNovelDialog::ShowPageButton(uint32_t button, bool shown)
{
    if (const cRZAutoRefCount<cIGZWinBtn> found = Button(button)) found->GetWindow()->SetFlag(cGZWin::kFlagVisible, shown);
}

// ---- the places of the pictures --------------------------------------------------------------------------------------

void cTSWinProcWriteNovelDialog::MakeIcons()
{
    Window *const host = Child(kIconHost);
    int32_t x = 0, y = 0;
    for (int32_t i = 1; i <= kIconsPerPage; ++i) {
        Window *const place = AddPlace(kIconPlaceScript, host, x, y);
        if (!place) continue;
        y += kIconGap + place->GetHeight();
        if (i % kIconsPerColumn == 0) {
            y = 0;
            x += place->GetWidth();
        }
        SetUpButton(place, kIconButton | i, this);
        place->SetID(kIcon | i);
        SetPicture(i, place);
    }
    TurnIconPage(0, true);
}

void cTSWinProcWriteNovelDialog::MakeGenres()
{
    Window *const host = Child(kGenreHost);
    int32_t y = 0;
    for (int32_t i = 0; i < kGenresPerPage; ++i) {
        Window *const place = AddPlace(kGenrePlaceScript, host, 0, y);
        if (!place) continue;
        y += kGenreGap + place->GetHeight();
        SetUpButton(place, kGenreButton | i, this);
        place->SetID(kGenre | i);
        SetPicture(kGenrePictures + mGenrePage * kGenresPerPage + i, place);
    }
    TurnGenrePage(0, true);
}

void cTSWinProcWriteNovelDialog::MakeChosenIcons()
{
    Window *const host = Child(kChosenHost);
    int32_t x = 0;
    for (int32_t i = 0; i < kChosenIcons; ++i) {
        Window *const place = AddPlace(kIconPlaceScript, host, x, 0);
        if (!place) continue;
        x += kChosenIconGap + place->GetWidth();
        SetUpButton(place, kChosenIconButton | i, this, place);
        place->SetID(kChosenIcon | i);
    }
}

void cTSWinProcWriteNovelDialog::SetPicture(uint32_t picture, Window *place)
{
    cRZAutoRefCount<cIGZWinBitmap> control;
    if (!place->GetChildInterfaceRecursive(kPlacePicture, cIGZWinBitmap::kIID, control.AsPPVoid())) return;
    auto *const window = static_cast<Window *>(control->GetWindow());
    const auto width = static_cast<uint32_t>(window->GetWidth());
    const auto height = static_cast<uint32_t>(window->GetHeight());

    auto *const thumbnails = static_cast<cITSUIThumbnailService *>(GetUIServiceManager()->GetService3());
    const cRZAutoRefCount<cITSObjectSelector> object(
        As<cITSObjectSelector>(TSGlobals()->GetObjectDefTable()->FindRecord(kPicturesObject)));
    if (picture == kNoPicture) {
        window->SetFlag(cGZWin::kFlagVisible, 0);
        return;
    }
    cRZAutoRefCount<cIGZBuffer> image;
    if (!thumbnails->GetPrebuiltThumbnail(object.Get(), cIGZBuffer::kIid, image.AsPPVoid(), picture)) {
        place->SetFlag(cGZWin::kFlagVisible, 0);
        return;
    }
    cRZAutoRefCount<cIGZBuffer> sized;
    if (image->GetWidth() > width || image->GetHeight() > height) {
        ui_image::ScaleBuffer(image.Get(), width, height, cIGZBuffer::kIid, sized.AsPPVoid(), false);
        image = sized.Get();
    } else if (image->GetWidth() < width) {
        ui_image::FitBuffer(image.Get(), width, height, cIGZBuffer::kIid, sized.AsPPVoid());
        image = sized.Get();
    }
    control->SetImage(As<cIGZLegacyImage>(image.Get()));
    window->SetVisible(1);
    place->SetFlag(cGZWin::kFlagVisible, 1);
}

// ---- pages -----------------------------------------------------------------------------------------------------------

void cTSWinProcWriteNovelDialog::ShowIcons()
{
    Window *const host = Child(kIconHost);
    for (int32_t i = 1; i <= kIconsPerPage; ++i)
        SetPicture(mIconPage * kIconsPerPage + i, ChildOf(host, kIcon | i));
}

void cTSWinProcWriteNovelDialog::ShowGenres()
{
    Window *const host = Child(kGenreHost);
    for (int32_t i = 0; i < kGenresPerPage; ++i)
        SetPicture(kGenrePictures + mGenrePage * kGenresPerPage + i, ChildOf(host, kGenre | i));
}

void cTSWinProcWriteNovelDialog::ShowChosenIcons()
{
    Window *const host = Child(kChosenHost);
    for (int32_t i = 0; i < kChosenIcons; ++i)
        SetPicture(mChosen[i], ChildOf(host, kChosenIcon | i));
}

void cTSWinProcWriteNovelDialog::TurnIconPage(int32_t step, bool moveSlider)
{
    if (mIconPage + step >= 0) mIconPage += step;
    ShowPageButton(kPreviousIcons, mIconPage > 0);
    ShowPageButton(kNextIcons, mIconPage < kLastIconPage);
    if (moveSlider) {
        // The thumb is given 2 of the slider's units here, and an arrow more than all the pages.
        if (const cRZAutoRefCount<cIGZWinScrollbar2> slider = SliderIn(mDialog.Get(), kIconSlider))
            SetUpSlider(slider.Get(), kLastIconPage * kIconSliderPage, kLastIconPage, 500, mIconPage * kIconSliderPage);
    }
    ShowIcons();
}

void cTSWinProcWriteNovelDialog::TurnGenrePage(int32_t step, bool moveSlider)
{
    if (mGenrePage + step >= 0) mGenrePage += step;
    ShowPageButton(kPreviousGenres, mGenrePage > 0);
    ShowPageButton(kNextGenres, mGenrePage < kLastGenrePage);
    if (moveSlider) {
        if (const cRZAutoRefCount<cIGZWinScrollbar2> slider = SliderIn(mDialog.Get(), kGenreSlider))
            SetUpSlider(slider.Get(), kLastGenrePage * kGenreSliderPage, 20, 60, mGenrePage * kGenreSliderPage);
    }
    ShowGenres();
    for (int32_t i = 0; i < kGenresPerPage; ++i) {
        const cRZAutoRefCount<cIGZWinBtn> button = Button(kGenreButton | i);
        if (!button) continue;
        if (mGenrePage * kGenresPerPage + i == mGenre) button->SetOn();
        else button->SetOff();
    }
}

void cTSWinProcWriteNovelDialog::OnIconSlider()
{
    const cRZAutoRefCount<cIGZWinScrollbar2> slider = SliderIn(mDialog.Get(), kIconSlider);
    if (!slider) return;
    const int32_t page = PageOf(slider.Get(), kLastIconPage, kIconSliderPage);
    if (page != mIconPage) TurnIconPage(page - mIconPage, false);
}

void cTSWinProcWriteNovelDialog::OnGenreSlider()
{
    const cRZAutoRefCount<cIGZWinScrollbar2> slider = SliderIn(mDialog.Get(), kGenreSlider);
    if (!slider) return;
    const int32_t page = PageOf(slider.Get(), kLastGenrePage, kGenreSliderPage);
    if (page != mGenrePage) TurnGenrePage(page - mGenrePage, false);
}

// ---- choosing --------------------------------------------------------------------------------------------------------

void cTSWinProcWriteNovelDialog::AddIcon(int32_t icon)
{
    if (mChosenCount < kChosenIcons) mChosen[mChosenCount++] = icon;
    ShowChosenIcons();
    if (mChosenCount == kChosenIcons && mGenre != kNoGenre) EnableAccept(true);
}

void cTSWinProcWriteNovelDialog::RemoveIcon(int32_t place)
{
    // ORIGINAL-BUG: the first empty place passes too. Removing nothing there still counts one icon less, so the last one
    // is on the screen but the next one takes its place.
    if (place <= mChosenCount && mChosenCount > 0) {
        for (int32_t i = place; i < kChosenIcons - 1; ++i) mChosen[i] = mChosen[i + 1];
        mChosen[kChosenIcons - 1] = 0;
        --mChosenCount;
        EnableAccept(false);
    }
    ShowChosenIcons();
}

void cTSWinProcWriteNovelDialog::ChooseGenre(int32_t genre, uint32_t button)
{
    mGenre = genre;
    for (int32_t i = 0; i < kGenresPerPage; ++i) {
        const uint32_t id = kGenreButton | i;
        const cRZAutoRefCount<cIGZWinBtn> other = Button(id);
        if (other && id != button) other->SetOff();
    }
    if (mChosenCount == kChosenIcons) EnableAccept(true);
}

bool cTSWinProcWriteNovelDialog::OnCommandId(uint32_t id)
{
    switch (id) {
    case kPreviousIcons: TurnIconPage(-1, true); return true;
    case kNextIcons: TurnIconPage(1, true); return true;
    case kPreviousGenres: TurnGenrePage(-1, true); return true;
    case kNextGenres: TurnGenrePage(1, true); return true;
    case kAcceptButton: OnCommandA(); return true;
    case kCancelButton: OnCommandB(); return true;
    }
    for (int32_t i = 1; i <= kIconsPerPage; ++i)
        if (id == (kIconButton | i)) AddIcon(mIconPage * kIconsPerPage + i);
    for (int32_t i = 0; i < kChosenIcons; ++i)
        if (id == (kChosenIconButton | i)) RemoveIcon(i);
    for (int32_t i = 0; i < kGenres; ++i) // though a page has fewer
        if (id == (kGenreButton | i)) ChooseGenre(mGenrePage * kGenresPerPage + i, id);
    return cTSWinProcBaseObjectDialog::OnCommandId(id);
}

bool cTSWinProcWriteNovelDialog::OnCommandA()
{
    if (cTSObject *const target = GetTarget()) {
        for (int32_t i = 0; i < kChosenIcons; ++i) target->SetArgument(i, static_cast<uint16_t>(mChosen[i]));
        target->SetArgument(kGenreArgument, static_cast<uint16_t>(mGenre));
    }
    return cTSWinProcBaseObjectDialog::OnCommandA();
}

bool cTSWinProcWriteNovelDialog::FilterMessage(Window *window, WindowMessage *message)
{
    switch (message->id) {
    case WindowMessage::kMouseUp: OnCommandId(window->GetID()); break;
    case cGZWinScrollbar2::kNotifyValue: {
        const auto isFrom = [&](uint32_t slider) { return window->GetID() == static_cast<Window *>(Child(slider)->GetParent())->GetID(); };
        if (isFrom(kIconSlider)) OnIconSlider();
        else if (isFrom(kGenreSlider)) OnGenreSlider();
        break;
    }
    }
    return false;
}
