// What the two vacation dialogs do alike (src/ui/VacationDialogParts.h).
#include "ui/VacationDialogParts.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/PadSlots.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWin.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h"
#include "rz/Singleton_20ddfb.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIWinListBox.h"
#include "ui/cTSWinListBox.h"

namespace {

using cTSUIWinListBoxAdapters::ParseColorProperty;

constexpr uint32_t kPortraitFrame = 0x9000;
constexpr uint32_t kPortraitMask = 0x9001;
constexpr uint32_t kPortraitPicture = 0x9002;

// The thumbnail service, for the one slot the portraits need; the others are not used here.
class cIPortraitService : public padslots::PadAfter<cIGZUnknown, 8> {
public:
    // Slot 11: the portrait of the Sim with this person data id.
    virtual bool GetSimPortrait(uint32_t personDataId, uint32_t width, uint32_t height, uint32_t iid, void **out,
                                bool unidentifiedA, bool unidentifiedB) = 0;
};

} // namespace

namespace vacation_ui {

void ListColors::Load(cTSUIPropertyTable &properties)
{
    ParseColorProperty(&properties, nullptr, "kListBoxTextColorNormal", &mText[0]);
    ParseColorProperty(&properties, nullptr, "kListBoxTextColorSelected", &mText[1]);
    ParseColorProperty(&properties, nullptr, "kListBoxTextColorHighlited", &mText[2]);
    ParseColorProperty(&properties, nullptr, "kListBoxTextColorDisabled", &mText[3]);
    ParseColorProperty(&properties, nullptr, "kListBoxSelectedRowColor", &mSelectedRow);
}

template <class Image>
void LoadPropertyImage(const cTSUIPropertyTable &properties, const char *key, cRZAutoRefCount<Image> &image)
{
    ui_image::LoadUIImageResource(properties.GetNumber(key, true), cIGZBuffer::kIid, image.AsPPVoid(),
                                  cTSUIWinListBox::kImageGroupId);
}
template void LoadPropertyImage(const cTSUIPropertyTable &, const char *, cRZAutoRefCount<cIGZBuffer> &);
template void LoadPropertyImage(const cTSUIPropertyTable &, const char *, cRZAutoRefCount<cIGZLegacyImage> &);

void LoadListFont(const cTSUIPropertyTable &properties, cRZAutoRefCount<cIGZUnknown> &font)
{
    ServiceQueryHolder controls{};
    controls.QueryWithIdsC();
    if (auto *const manager = static_cast<cIGZWinCtrlMgr *>(controls.mObject)) {
        font = manager->GetFont(properties.GetNumber("kListBoxFont", true));
        if (!font) font = manager->GetFont(cTSUIWinListBox::kDefaultFont);
    }
    controls.ReleaseObject();
}

bool SetUpListBox(ifaces::cIGZWin *window, uint32_t id, const ListStyle &style, uint32_t iid, void **out)
{
    if (!window) return false;
    cRZAutoRefCount<cITSWinListBox> list;
    if (!window->GetChildInterfaceRecursive(id, cITSWinListBox::kIid, list.AsPPVoid())) return false;
    list->SetFont(As<cIGZFont>(style.mFont));
    list->SetRowHeight(style.mRowHeight);
    list->SetVisibleRowCount(static_cast<uint32_t>(list->AsIGZWin()->GetHeight()) / list->GetRowHeight());
    list->SetTransparentBackground(true);
    list->SetScrollbar(true, false, style.mScrollbarArrows, style.mScrollbarContainer, style.mScrollbarThumb, 3);
    list->SetSelectedBgColor(style.mSelectedRowColor, false);
    return list->QueryInterface(iid, out);
}

void LoadScriptWindow(uint32_t scriptInstance, cIGZWinProc *procedure)
{
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    const bool loaded = LoadUIScript(scriptInstance, nullptr, nullptr, controls.AsOut(), true);
    if (!loaded || !controls) return;
    controls->SetOwnsWindows(false);
    auto *const window = As<ifaces::cIGZWin>(controls->GetWindowAt(0));
    if (!window) return;
    if (auto *const parent = As<ifaces::cIGZWin>(window->GetParent())) parent->RemoveChild(window);
    cRZAutoRefCount<cIGZWinGen> host;
    if (window->QueryInterface(cIGZWinGen::kIID, host.AsPPVoid())) host->SetWinProc(procedure);
}

void CenterInMainWindow(ifaces::cIGZWinMgr *manager, ifaces::cIGZWin *window)
{
    auto *const main = As<ifaces::cIGZWin>(manager->GetMainWindow());
    if (!main) return;
    window->MoveTo((main->GetWidth() - window->GetWidth()) / 2, (main->GetHeight() - window->GetHeight()) / 2);
}

void ShowPortrait(ifaces::cIGZWin *window, uint32_t personDataId)
{
    cRZAutoRefCount<ifaces::cIGZWin> frame;
    if (!window->GetChildInterface(kPortraitFrame, cIGZWin::kIid, frame.AsPPVoid())) return;
    cRZAutoRefCount<cIGZWinBitmap> picture;
    if (!frame->GetChildInterface(kPortraitMask, cIGZWinBitmap::kIID, picture.AsPPVoid())) return;
    cRZAutoRefCount<cIGZBuffer> mask;
    if (!picture->GetImage(cIGZBuffer::kIid, mask.AsPPVoid())) return;
    if (!frame->GetChildInterface(kPortraitPicture, cIGZWinBitmap::kIID, picture.AsPPVoid())) return;

    ScopedRef services{};
    services.AcquireUIServiceManagerRef();
    auto *const manager = static_cast<cITSUIServiceManager *>(services.mObject);
    if (auto *const thumbnails = manager ? As<cIPortraitService>(manager->GetService3()) : nullptr) {
        cRZAutoRefCount<cIGZBuffer> portrait;
        if (thumbnails->GetSimPortrait(personDataId, mask->GetWidth(), mask->GetHeight(), cIGZBuffer::kIid,
                                       portrait.AsPPVoid(), true, true)) {
            ui_image::ApplyAlphaMask(mask.Get(), portrait.Get());
            picture->SetImage(As<cIGZLegacyImage>(portrait.Get()));
            frame->SetVisible(1);
        }
    }
    services.ReleaseObject();
}

} // namespace vacation_ui
