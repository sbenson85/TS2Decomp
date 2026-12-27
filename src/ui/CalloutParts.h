#pragma once
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"

#include <cstdint>

class cIGZString;
class cIGZWin;
class cIGZWinText;
class cITSPerson;
class cITSWantSimulator;
class cTSWinProcPopup;

// What the callouts over the live panel's bars (cTSWinProcAspirationScorePopup, cTSWinProcInfluenceScorePopup,
// cTSWinProcLTAScorePopup and cTSWinProcMoodPopup) do alike. The game has each of these inlined in each class, so none
// has an RVA of its own.
namespace callout {

// The windows the three score callouts' scripts have in common. The texts stand below each other in the order of their
// places; a frame lies behind its texts and is given their height.
enum Control : uint32_t {
    kHeaderFrame = 0xa000, // around the header and the introduction
    kHeaderText = 0xa001,
    kIntroIcon = 0xa002, // beside the introduction
    kIntroText = 0xa003,
    kNameText = 0xa004, // names the Sim, or what the Sim is after
    kFooterFrame = 0xa007,
    kFooterText = 0xa008,
};

cIGZWin *WindowOf(const cTSWinProcPopup &popup); // null while the callout has no window
cIGZWin *WindowOf(cIGZWinText *text);
cIGZWin *Child(cIGZWin *window, uint32_t id);
void MoveTo(cIGZWin *window, int32_t top);

// How far the window `lowerId` begins below the end of `upperId`, 0 without both.
int32_t GapBetween(cIGZWin *window, uint32_t upperId, uint32_t lowerId);
int32_t GapBetween(cIGZWin *upper, cIGZWin *lower);
// How far the top of the window `id` is below that of `referenceId`, 0 without both.
int32_t TopOffset(cIGZWin *window, uint32_t id, uint32_t referenceId);
// How far the window goes on below its child.
int32_t MarginBelow(cIGZWin *window, cIGZWin *child);

// The texts of a callout from top to bottom. Each keeps the distance it has in the script from the one above, whatever
// that one's caption has grown to. A text the script does not have is left out.
class TextColumn {
public:
    explicit TextColumn(cIGZWin *window) : mWindow(window) {}

    cRZAutoRefCount<cIGZWinText> Find(uint32_t id) const;
    // The text `id`, moved to `gap` below the column's end.
    cRZAutoRefCount<cIGZWinText> Place(uint32_t id, int32_t gap) const;
    void EndWith(cIGZWin *window); // the column ends where the window does
    void Fit(cIGZWinText *text);   // the text made as large as its caption, and the column ends there
    void Fit(cIGZWinText *text, const cIGZString &caption);

    // The column ends with a text that keeps the height it has in the script; `iconId` beside it begins where it does.
    void EndWithUnfitted(cIGZWinText *text, uint32_t iconId);
    // Makes the header's frame end with the column.
    void CloseHeaderFrame();
    // The header and the introduction, with its icon `iconOffset` below its top, in their frame.
    void AddHeader(int32_t introGap, int32_t introIconOffset);
    // The footer `id` with the frame behind it.
    void AddFooter(uint32_t id, int32_t gap);

    int32_t Bottom() const { return mBottom; }

private:
    cIGZWin *mWindow;
    int32_t mBottom = 0;
};

cITSPerson *SelectedPerson();        // null outside a game
cITSWantSimulator *WantSimulator();  // null outside a game
cRZString NameOf(cITSPerson *person);

// The group of the texts about aspirations and influence.
constexpr uint32_t kTextGroup = 0x7f96c284;
// A text of that group with the Sim's name in the place it has for one.
cRZString NameLine(uint16_t table, uint16_t entry, const cRZString &name);

} // namespace callout
