#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSWinProcBaseObjectDialog.h"

#include <cstddef>
#include <cstdint>

// cITSWinProcNameSongDialog (iid 0x54092195): nothing beyond cIGZUnknown.
class cITSWinProcNameSongDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x54092195;
};

// cTSWinProcNameSongDialog (0x2c bytes; class id 0x3409217b; RVAs 1.18.0.187): the player names a song a Sim composed on a
// synthesizer. The Sim (the dialog's target) keeps it, with what the target's arguments say about it, as one of up to 22.
//   +0x00 cTSWinProcBaseObjectDialog (game vtable 0xdf2a84, 31 slots; +0x0c cITSObjectDialog 0xdf2b04, 13 slots)
//   +0x20 cITSWinProcNameSongDialog (0xdf2b3c, 3 slots)
//
// Standalone shape: every instance comes from the COM factory 0x716210, which is hooked.
class cTSWinProcNameSongDialog : public cTSWinProcBaseObjectDialog, public cITSWinProcNameSongDialog {
public:
    static constexpr uint32_t kSize = 0x2c;
    static constexpr uint32_t kOriginalVTable = 0xdf2a84;
    static constexpr uint32_t kOriginalObjectVTable = 0xdf2b04;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf2b3c;

    static constexpr uint32_t kScriptInstance = 0x0bb4001e;

    enum Control : uint32_t {
        kNamePanel = 0xcdc2caa4,
        kNameEdit = 1, // in the panel
    };

    static const void *OwnVTable();
    static const void *OwnObjectVTable();
    static const void *OwnFaceVTable();
    static cITSWinProcNameSongDialog *__cdecl Create(); // 0x716210: a new dialog's own face, not counted

    cTSWinProcNameSongDialog();                    // 0x716077
    ~cTSWinProcNameSongDialog() noexcept override; // 0x7160bf (deleting: 0x71612a)

    // cIGZUnknown (every face)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x71653e
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x716149
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x7165f9: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x716729: detached

    // cTSWinProcBaseDialog
    uint32_t GetScriptInstance() override { return kScriptInstance; } // slot 25, 0x716253
    bool OnCommandA() override;                                       // slot 27, 0x716259: keeps the song and closes
    void FillDialog() override;                                       // slot 30, 0x716514

    // 0x716590 (ret 4): whether a song can have the name typed in `edit`; false without one.
    bool HasValidName(cIGZWinTextEdit *edit);

    cRZAutoRefCount<ifaces::cIGZWin> mNamePanel; // +0x24
    cRZAutoRefCount<cIGZWinTextEdit> mNameEdit;  // +0x28

private:
    void EnableAccept() { SetChildEnabled(kCommandShown, HasValidName(mNameEdit.Get())); }
};
static_assert(sizeof(cTSWinProcNameSongDialog) == cTSWinProcNameSongDialog::kSize, "size");
static_assert(offsetof(cTSWinProcNameSongDialog, mNamePanel) == 0x24, "layout");
static_assert(offsetof(cTSWinProcNameSongDialog, mNameEdit) == 0x28, "layout");

extern "C" const uint8_t cTSWinProcNameSongDialog_Constructor; // 0x716077
extern "C" const uint8_t cTSWinProcNameSongDialog_Destructor;  // 0x7160bf
extern "C" const OwnedVTable ts2_cTSWinProcNameSongDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNameSongDialog_object_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNameSongDialog_face_vftable;
inline const void *cTSWinProcNameSongDialog::OwnVTable() { return &ts2_cTSWinProcNameSongDialog_vftable; }
inline const void *cTSWinProcNameSongDialog::OwnObjectVTable() { return &ts2_cTSWinProcNameSongDialog_object_vftable; }
inline const void *cTSWinProcNameSongDialog::OwnFaceVTable() { return &ts2_cTSWinProcNameSongDialog_face_vftable; }
