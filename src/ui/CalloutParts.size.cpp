// What the callouts over the live panel's bars do alike (src/ui/CalloutParts.h). Built /O1 as the game's classes.
#include "ui/CalloutParts.h"

#include "gz/cIGZWin.h"
#include "gz/cIGZWinText.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ui/VacationDialogParts.h" // TableText
#include "ui/cTSUIBridge.h"
#include "ui/cTSWinProcPopup.h"

namespace callout {

cIGZWin *WindowOf(const cTSWinProcPopup &popup) { return static_cast<cIGZWin *>(popup.mWindow.mObject); }

cIGZWin *WindowOf(cIGZWinText *text) { return text->GetWindow(); }

cIGZWin *Child(cIGZWin *window, uint32_t id) { return As<cIGZWin>(window->GetChildWindowFromID(id)); }

void MoveTo(cIGZWin *window, int32_t top) { window->MoveTo(window->GetLeft(), top); }

int32_t GapBetween(cIGZWin *upper, cIGZWin *lower) { return upper && lower ? lower->GetTop() - upper->GetBottom() : 0; }

int32_t GapBetween(cIGZWin *window, uint32_t upperId, uint32_t lowerId)
{
    return GapBetween(Child(window, upperId), Child(window, lowerId));
}

int32_t TopOffset(cIGZWin *window, uint32_t id, uint32_t referenceId)
{
    cIGZWin *const child = Child(window, id);
    cIGZWin *const reference = Child(window, referenceId);
    return child && reference ? child->GetTop() - reference->GetTop() : 0;
}

int32_t MarginBelow(cIGZWin *window, cIGZWin *child) { return window->GetHeight() - child->GetBottom(); }

cRZAutoRefCount<cIGZWinText> TextColumn::Find(uint32_t id) const
{
    cRZAutoRefCount<cIGZWinText> text;
    mWindow->GetChildInterface(id, cIGZWinText::kIID, text.AsPPVoid());
    return text;
}

cRZAutoRefCount<cIGZWinText> TextColumn::Place(uint32_t id, int32_t gap) const
{
    cRZAutoRefCount<cIGZWinText> text = Find(id);
    if (text) MoveTo(WindowOf(text.Get()), mBottom + gap);
    return text;
}

void TextColumn::EndWith(cIGZWin *window) { mBottom = window->GetBottom(); }

void TextColumn::Fit(cIGZWinText *text)
{
    text->SizeToText(false, false);
    EndWith(WindowOf(text));
}

void TextColumn::Fit(cIGZWinText *text, const cIGZString &caption)
{
    text->SetCaption(&caption);
    Fit(text);
}

void TextColumn::EndWithUnfitted(cIGZWinText *text, uint32_t iconId)
{
    cIGZWin *const window = WindowOf(text);
    if (cIGZWin *const icon = Child(mWindow, iconId)) MoveTo(icon, window->GetTop());
    EndWith(window);
}

void TextColumn::CloseHeaderFrame()
{
    if (cIGZWin *const frame = Child(mWindow, kHeaderFrame)) frame->SetHeight(mBottom - frame->GetTop());
}

void TextColumn::AddHeader(int32_t introGap, int32_t introIconOffset)
{
    if (const auto header = Find(kHeaderText)) Fit(header.Get());
    const auto intro = Place(kIntroText, introGap);
    if (!intro) return;
    Fit(intro.Get());
    if (cIGZWin *const icon = Child(mWindow, kIntroIcon)) MoveTo(icon, WindowOf(intro.Get())->GetTop() + introIconOffset);
    CloseHeaderFrame();
}

void TextColumn::AddFooter(uint32_t id, int32_t gap)
{
    const auto footer = Place(id, gap);
    if (!footer) return;
    Fit(footer.Get());
    if (cIGZWin *const frame = Child(mWindow, kFooterFrame)) frame->SetAreaRect(WindowOf(footer.Get())->GetAreaPtr());
}

cITSPerson *SelectedPerson()
{
    cITSGlobals *const globals = TSGlobals();
    auto *const bridge = globals ? static_cast<cITSUIBridge *>(globals->GetUIBridge()) : nullptr;
    return bridge ? bridge->GetSelectedPerson() : nullptr;
}

cITSWantSimulator *WantSimulator()
{
    cITSGlobals *const globals = TSGlobals();
    return globals ? globals->GetWantFearService() : nullptr;
}

cRZString NameOf(cITSPerson *person)
{
    cRZString name;
    person->GetSimObject()->GetObjectInfo()->CopyCatalogName(&name);
    return name;
}

cRZString NameLine(uint16_t table, uint16_t entry, const cRZString &name)
{
    cRZString line;
    line.Sprintf(vacation_ui::TableText(table, entry, kTextGroup).ToChar(), name.ToChar());
    return line;
}

} // namespace callout
