#pragma once
// What the pages of the live mode's job panel (cTSWinProcPanelJob) do alike.
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWin.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ui/VacationDialogParts.h"
#include "ui/cITSWinProcFillBar.h"
#include "ui/cIGZWinBitmap.h"

#include <cstdint>

class cIGZLanguageUtility;
namespace ifaces {
class TokenObjectInfo;
}

namespace panel_job {

// The string tables of the panel's texts.
constexpr uint16_t kCareerNames = 0x88;
constexpr uint16_t kJobTexts = 0x89;
constexpr uint16_t kSchoolTexts = 0x8b;
constexpr uint16_t kCollegeTexts = 200;

constexpr uint16_t kHoursText = 0xc; // of kJobTexts: from, to

inline vacation_ui::TableText Text(uint16_t table, uint16_t entry)
{
    constexpr uint32_t kUITextGroup = 0x7f96c284;
    return vacation_ui::TableText(table, entry, kUITextGroup);
}

// The game's text `entry` of `table` with the arguments put in.
template <class... Arguments>
void Format(cRZString &out, uint16_t table, uint16_t entry, Arguments... arguments)
{
    out.Sprintf(Text(table, entry).ToChar(), arguments...);
}

// The window `id` anywhere under `window`, or null.
cIGZWin *FindDescendant(cIGZWin *window, uint32_t id);

inline cIGZWin *WindowOf(cIGZWinBitmap *bitmap) { return static_cast<cIGZWin *>(bitmap->GetWindow()); }
cIGZWin *WindowOf(cITSWinProcFillBar *bar);

// The tooltip of a window that is a button; nothing for another one.
void SetTooltip(cIGZWin *window, const cIGZString &text);

// Shows the grade a number from 0 to 13 stands for, the best for 13 and for a number past it.
vacation_ui::TableText GradeText(int16_t grade);

// The language the game runs in, or null.
cIGZLanguageUtility *Language();

// When someone starts and stops, and the hour before the start, in the language's way to tell the time. All stay empty
// without a language.
struct Hours {
    cRZString mStart, mEnd, mBefore;

    Hours(int32_t start, int32_t length);
};

// Puts the object's picture in the bitmap window and shows it at its size; hides it when the object has none.
void ShowPicture(cIGZWinBitmap *bitmap, ifaces::TokenObjectInfo *object);

// The same for the bitmap window `bitmapId` under `window`, with the button `buttonId`, which carries the tooltip, over it.
void ShowPictureUnderButton(cIGZWin *window, uint32_t bitmapId, uint32_t buttonId, ifaces::TokenObjectInfo *object,
                            const cIGZString &name);

// Gives the tab button `id` under `window` the object's picture and its name as the tooltip.
void SetTabPicture(cIGZWin *window, uint32_t id, ifaces::TokenObjectInfo *object, const cIGZString &name);

// Bitmaps and buttons take a buffer as their image.
inline cIGZLegacyImage *AsImage(cIGZBuffer *buffer) { return reinterpret_cast<cIGZLegacyImage *>(buffer); }

} // namespace panel_job
