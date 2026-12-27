#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZMessageTarget;
class cIGZString;

// The window procedure of a text field that has to be filled in (cTSWinProcRequiredText). A field without a text shows a
// hint and blinks. RVAs are 1.18.0.187.
class cITSWinProcRequiredText : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xecc9de0f;

    // The commands the target of SetTarget is sent: param2 the field's window id, param3 this interface.
    static constexpr uint32_t kCommandTextChanged = 0xccc9df07;
    static constexpr uint32_t kCommandFocusLost = 0xad2c777a;

    // slot 3: how long the mark of the empty field is lit and how long not, in milliseconds.
    virtual void SetBlinkTimes(uint32_t onTime, uint32_t offTime) = 0;
    virtual void ShowHint() = 0;                               // slot 4: the field is empty
    virtual void GetText(cIGZString *text) = 0;                // slot 5: what stands in the field, the hint too
    virtual void SetText(const cIGZString *text) = 0;          // slot 6
    virtual bool QueryEdit(uint32_t riid, void **ppv) = 0;     // slot 7: an interface of the text edit
    virtual bool HasText() = 0;                                // slot 8: a text that is not the hint
    virtual void SetTarget(cIGZMessageTarget *target) = 0;     // slot 9: who is told of changes; not counted
    virtual void TakeFocus() = 0;                              // slot 10: at the window's next message
    virtual cIGZUnknown *AsWinProc() = 0;                      // slot 11
};
