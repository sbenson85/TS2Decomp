#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSWinProcBaseUIDialog.h"

#include <cstddef>
#include <cstdint>

class cIGZString;

// cTSWinProcNameArchiveDialog (0x24 bytes; game vtable 0xdf8600, 32 slots; RVAs 1.18.0.187): the modal dialog that asks for
// the name and the description of what is about to be written to an archive to share. The bin of pets asks with it for those
// of a breed (cTSUICASComponentPetBin::OnExport).
class cTSWinProcNameArchiveDialog : public cTSWinProcBaseUIDialog {
public:
    static constexpr uint32_t kSize = 0x24;
    static constexpr uint32_t kOriginalVTable = 0xdf8600;
    static const void *OwnVTable();

    static constexpr uint32_t kScriptInstance = 0xfeed2050;
    // Each kind of thing has its own caption and its own text edit for the name.
    static constexpr uint32_t kFirstCaption = 0xaa;
    static constexpr uint32_t kFirstNameEdit = 0x101aa;
    static constexpr uint32_t kSecondCaption = 0xbb;
    static constexpr uint32_t kSecondNameEdit = 0x101bb;
    static constexpr uint32_t kDescriptionEdit = 0x10200;

    // What gets the name. The second kind packages a pet for TheSims2.com; 0x75dfad reads it, and the game only asks
    // for a breed's file.
    enum Kind : uint32_t { kBreed = 0, kUpload = 1 };

    explicit cTSWinProcNameArchiveDialog(bool loadWindow);  // 0x75de59
    ~cTSWinProcNameArchiveDialog() noexcept override;       // 0x75dea7 (deleting: slot 5, 0x75df17)

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x75e06f: finds the text edits
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x75e10c: lets go of them

    // cTSWinProcBaseDialog
    uint32_t GetScriptInstance() override { return kScriptInstance; } // slot 25, 0x75df91
    bool OnCommandA() override;                                       // slot 27, 0x75df97
    void FillDialog() override;                                       // slot 30, 0x75e010: shows the kind's controls

    virtual bool Run(); // slot 31, 0x75e000: asks; whether it was accepted

    void SetKind(Kind kind, bool clearTexts); // 0x75dfdf
    // What was typed, into `out`. False without the text edit.
    bool GetName(cIGZString *out);        // 0x75df5e
    bool GetDescription(cIGZString *out); // 0x75df36

    Kind mKind = kBreed;                                 // +0x14
    cRZAutoRefCount<cIGZWinTextEdit> mFirstNameEdit;     // +0x18
    cRZAutoRefCount<cIGZWinTextEdit> mSecondNameEdit;    // +0x1c
    cRZAutoRefCount<cIGZWinTextEdit> mDescriptionEdit;   // +0x20

private:
    void ShowPrompts(); // 0x75dfad
    void ShowControl(uint32_t id, bool shown);
};
static_assert(sizeof(cTSWinProcNameArchiveDialog) == cTSWinProcNameArchiveDialog::kSize, "layout");
static_assert(offsetof(cTSWinProcNameArchiveDialog, mKind) == 0x14, "layout");
static_assert(offsetof(cTSWinProcNameArchiveDialog, mFirstNameEdit) == 0x18, "layout");
static_assert(offsetof(cTSWinProcNameArchiveDialog, mDescriptionEdit) == 0x20, "layout");
