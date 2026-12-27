#include "ui/cGZWinToolTip.h"

#include "gz/cGZWinCtrlMgr.h"
#include "rz/MiscHelpersB.h"
#include "rz/cRZIniFile.h"

namespace {

constexpr uint32_t kEllipsisStringId = 0x5377be31u;

cIGZWinCtrlMgr *ControlManager()
{
    return static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB());
}

} // namespace

// 0x9611e0 (294 bytes, cdecl): truncates `text` to fit `maxWidth` in `font` with localized ellipsis (or "...").
bool __cdecl GZWinToolTipTruncateToWidth(cRZString *text, uint32_t maxWidth, cIGZFont *font)
{
    const uint32_t length = static_cast<uint32_t>(text->mString.size());
    const uint32_t fitCount = font->FitChars(text->mString.c_str(), length, maxWidth, nullptr);
    if (fitCount == 0 || fitCount == length) {
        return false;
    }

    cIGZWinCtrlMgr *const ctrlMgr = ControlManager();
    cRZString fallbackEllipsis("...");
    cIGZString *ellipsis = &fallbackEllipsis;
    if (ctrlMgr) {
        // The control manager's string 0x5377be31 is the localized ellipsis (cTSUIServiceManager::SetUpUIControls sets
        // it).
        if (cIGZString *const localized = static_cast<cIGZString *>(ctrlMgr->GetUnidentified8C(kEllipsisStringId))) {
            ellipsis = localized;
        }
    }

    const uint32_t ellipsisWidth = font->GetWidth(ellipsis->ToChar(), ellipsis->Strlen());
    if (ellipsisWidth < maxWidth) {
        const uint32_t kept = font->FitChars(text->mString.c_str(), length, maxWidth - ellipsisWidth, nullptr);
        // ORIGINAL-BUG: 0x9612c2 subtracts 1 from kept without guarding kept == 0 (underflows to npos).
        text->mString.erase(kept - 1);
        rzini::TrimTrailing(*text);
        text->mString.append(ellipsis->ToChar(), ellipsis->Strlen());
    } else {
        text->mString.erase(0);
    }
    return true;
}

// 0x9ce130 (150 bytes, cdecl): draws the 4 edges of `rect` into `buffer` via DrawLine.
bool __cdecl GZWinDrawBufferRectOutline(cIGZBuffer *buffer, const cGZRect *rect, uint32_t color, int32_t thickness)
{
    if (!buffer->DrawLine(rect->left, rect->top, rect->right - 1, rect->top, color, thickness)) {
        return false;
    }
    if (!buffer->DrawLine(rect->left, rect->bottom - thickness, rect->right - 1, rect->bottom - thickness, color,
                          thickness)) {
        return false;
    }
    if (!buffer->DrawLine(rect->right - thickness, rect->top, rect->right - thickness, rect->bottom - 1, color,
                          thickness)) {
        return false;
    }
    if (!buffer->DrawLine(rect->left, rect->top, rect->left, rect->bottom - 1, color, thickness)) {
        return false;
    }
    return true;
}
