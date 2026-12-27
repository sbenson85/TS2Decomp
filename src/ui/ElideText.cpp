// ElideText (src/ui/ElideText.h).
#include "ui/ElideText.h"

#include "game/vtable.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MiscHelpersB.h"
#include "rz/cRZString.h"
#include "ui/cTSWinListBox.h"

namespace ui_text {

// ORIGINAL-BUG: 0x74190e allows for a missing control manager when it picks the ellipsis and then asks that manager for
// the font unchecked.
void __cdecl ElideText(cRZString *text, uint32_t fontId, int32_t width, int32_t height, bool wrap)
{
    const cRZString fallbackEllipsis("...");
    const cIGZString *ellipsis = &fallbackEllipsis;
    auto *const controls = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB());
    if (controls) ellipsis = As<cIGZString>(controls->GetUnidentified8C(cTSWinListBox::kEllipsisStringId));

    const cRZAutoRefCount<cIGZFont> font(As<cIGZFont>(controls->GetFont(fontId)));
    if (!font) return;
    cGZRect measured{0, 0, 0, 0};
    if (font->FitRect(text->ToChar(), text->Strlen(), &measured, 0, width, height)) return;
    const cGZRect box{0, 0, width, height};
    font->ClipText(text, ellipsis, &box, wrap);
}

void __cdecl SetElidedCaption(cIGZWin *window, const cIGZString *text, int32_t margin)
{
    cRZString caption(*text);
    cRZAutoRefCount<cIGZWinText> label;
    cRZAutoRefCount<cIGZWinBtn> button;
    uint32_t fontId = 0;
    const bool hasFont = (window->QueryInterface(cIGZWinText::kIID, label.AsPPVoid()) && label->GetFontID(&fontId)) ||
                         (window->QueryInterface(cIGZWinBtn::kIID, button.AsPPVoid()) && button->GetFontID(&fontId));
    if (hasFont) {
        const bool wrap = (label && label->IsStyleSet(cIGZWinText::kStyleWrap)) ||
                          (button && button->IsStyleSet(cIGZWinBtn::kStyleWrap));
        ElideText(&caption, fontId, window->GetWidth() - margin, window->GetHeight(), wrap);
    }
    window->SetCaption(&caption);
}

} // namespace ui_text
