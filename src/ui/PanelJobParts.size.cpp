// What the pages of the job panel do alike (src/ui/PanelJobParts.h).
#include "ui/PanelJobParts.h"

#include "app/AppInit.h"
#include "game/vtable.h"
#include "gz/cIGZWinBtn.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZLanguageManager.h"
#include "rz/cRZLanguageUtility.h"
#include "ts/cTSObjectSelector.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"

namespace panel_job {

namespace {

// The states of a picture shipped with an object.
enum PictureState : int32_t { kWholePicture = 1, kButtonPicture = 2 };

void GetPicture(PictureState state, ifaces::TokenObjectInfo *object, cRZAutoRefCount<cIGZBuffer> &picture)
{
    if (!GetUIServiceManager()) return;
    if (auto *const thumbnails = static_cast<cITSUIThumbnailService *>(GetUIServiceManager()->GetService3()))
        thumbnails->GetPrebuiltThumbnail(As<cITSObjectSelector>(object), cIGZBuffer::kIid, picture.AsPPVoid(), state);
}

} // namespace

cIGZWin *FindDescendant(cIGZWin *window, uint32_t id) { return As<cIGZWin>(window->GetChildWindowFromIDRecursive(id)); }

cIGZWin *WindowOf(cITSWinProcFillBar *bar) { return As<cIGZWin>(bar->GetWindow()); }

void SetTooltip(cIGZWin *window, const cIGZString &text)
{
    cRZAutoRefCount<cIGZWinBtn> button;
    if (window->QueryInterface(cIGZWinBtn::kIID, button.AsPPVoid())) button->SetTooltip(&text);
}

vacation_ui::TableText GradeText(int16_t grade)
{
    constexpr int16_t kBest = 13;
    constexpr uint16_t kBestEntry = 6;
    if (grade < 0 || grade > kBest) grade = kBest;
    if (grade == 0) grade = 1; // the worst grade
    return Text(kSchoolTexts, static_cast<uint16_t>(kBestEntry + kBest - grade));
}

cIGZLanguageUtility *Language()
{
    cIGZLanguageManager *const languages = appinit::LanguageManager();
    return languages ? languages->GetLanguageUtility(0) : nullptr;
}

Hours::Hours(int32_t start, int32_t length)
{
    constexpr int32_t kNotShown = -1; // the minute and the second
    constexpr int32_t kLastHour = 23;
    cIGZLanguageUtility *const language = Language();
    if (!language) return;
    language->FormatTime(start, kNotShown, kNotShown, &mStart);
    language->FormatTime(start + length, kNotShown, kNotShown, &mEnd);
    language->FormatTime(start == 0 ? kLastHour : start - 1, kNotShown, kNotShown, &mBefore);
}

void ShowPicture(cIGZWinBitmap *bitmap, ifaces::TokenObjectInfo *object)
{
    cRZAutoRefCount<cIGZBuffer> picture;
    GetPicture(kWholePicture, object, picture);
    if (!picture) {
        WindowOf(bitmap)->Hide();
        return;
    }
    WindowOf(bitmap)->SetVisible(1);
    WindowOf(bitmap)->SetSize(picture->GetWidth(), picture->GetHeight());
    bitmap->SetImage(AsImage(picture.Get()));
}

void ShowPictureUnderButton(cIGZWin *window, uint32_t bitmapId, uint32_t buttonId, ifaces::TokenObjectInfo *object,
                            const cIGZString &name)
{
    cRZAutoRefCount<cIGZWinBitmap> bitmap;
    if (!window->GetChildInterfaceRecursive(bitmapId, cIGZWinBitmap::kIID, bitmap.AsPPVoid())) return;
    ShowPicture(bitmap.Get(), object);
    cRZAutoRefCount<cIGZWinBtn> button;
    if (!window->GetChildInterfaceRecursive(buttonId, cIGZWinBtn::kIID, button.AsPPVoid())) return;
    if (!WindowOf(bitmap.Get())->IsVisible()) {
        button->GetWindow()->Hide();
        return;
    }
    button->GetWindow()->SetVisible(1);
    button->GetWindow()->SetAreaRect(WindowOf(bitmap.Get())->GetAreaPtr());
    button->SetTooltip(&name);
}

void SetTabPicture(cIGZWin *window, uint32_t id, ifaces::TokenObjectInfo *object, const cIGZString &name)
{
    constexpr uint32_t kFourImages = 3; // the button's image has one for each of its states
    cRZAutoRefCount<cIGZWinBtn> button;
    if (!window->GetChildInterfaceRecursive(id, cIGZWinBtn::kIID, button.AsPPVoid())) return;
    cRZAutoRefCount<cIGZBuffer> picture;
    GetPicture(kButtonPicture, object, picture);
    button->SetImage(kFourImages, AsImage(picture.Get()), nullptr);
    button->SizeToFit();
    button->SetTooltip(&name);
}

} // namespace panel_job
