#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"

#include <cstddef>
#include <cstdint>

class cIGZScriptableControlSet;

// The dialog's own face (+8, iid 0xed90efeb, 5 slots).
class cITSWinProcMakeABabyProgressDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xed90efeb;
    static constexpr uint32_t kClassId = 0xed90f2ec;

    // `value` is how many babies were made (nTSSG::PostCharactersMade; 0x6c97d7 passes it on). The dialog shows its
    // first picture for 1 and its second for anything else.
    virtual bool LoadWindow(uint32_t scriptId, uint32_t value) = 0; // slot 3: true; only keeps both for ShowModal
    virtual bool ShowModal() = 0;                                   // slot 4: false when it could not be shown
};

// cTSWinProcMakeABabyProgressDialog (0x24 bytes; RVAs 1.18.0.187): the dialog shown while the game makes the looks of a new
// Sim from its parents'. It closes itself once Create-a-Sim's system has no work left.
//   +0x00 cRZWinProc4 (game vtable 0xdedef8, 25 slots)
//   +0x08 cITSWinProcMakeABabyProgressDialog (0xdedf60, 5 slots)
//   +0x0c cIGZMessageTarget2 (0xdedf78, 4 slots)
//
// Standalone shape: every instance comes from the COM factory 0x6da73d, which is hooked.
class cTSWinProcMakeABabyProgressDialog : public cRZWinProc4,
                                          public cITSWinProcMakeABabyProgressDialog,
                                          public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x24;
    static constexpr uint32_t kOriginalVTable = 0xdedef8;
    static constexpr uint32_t kOriginalFaceVTable = 0xdedf60;
    static constexpr uint32_t kOriginalTargetVTable = 0xdedf78;

    static constexpr uint32_t kMsgFinished = 0xed90eff5; // the dialog tells itself so

    enum Control : uint32_t {
        kFirstPicture = 1,
        kSecondPicture = 2,
        kAnimation = 0x0da20fcf,
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnTargetVTable();
    static cITSWinProcMakeABabyProgressDialog *__cdecl Create(); // 0x6da73d: a new dialog's own face, not counted

    cTSWinProcMakeABabyProgressDialog();                    // 0x6da64c
    ~cTSWinProcMakeABabyProgressDialog() noexcept override; // 0x6da6a5 (deleting: 0x6da6ef)

    // cIGZUnknown (every face)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6da793
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x6daa48: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x6daa75: detached
    bool OnTick(ifaces::cIGZWin *window) override; // slot 24, 0x6daaa3: posts kMsgFinished once the work is done

    // cITSWinProcMakeABabyProgressDialog
    bool LoadWindow(uint32_t scriptId, uint32_t value) override; // 0x6da780
    bool ShowModal() override;                                   // 0x6da7ef

    // cIGZMessageTarget2
    bool DoMessage(void *message) override; // 0x6da70e: closes the dialog

    ifaces::cIGZWin *mWindow = nullptr;                  // +0x10, not counted
    bool mFinished = false;                              // +0x14
    bool mShowing = false;                               // +0x15
    uint32_t mValue = 0;                                 // +0x18
    uint32_t mScriptId = 0;                              // +0x1c
    cRZAutoRefCount<cIGZScriptableControlSet> mControls; // +0x20: owns the window
};
static_assert(sizeof(cTSWinProcMakeABabyProgressDialog) == cTSWinProcMakeABabyProgressDialog::kSize, "size");
static_assert(offsetof(cTSWinProcMakeABabyProgressDialog, mWindow) == 0x10, "layout");
static_assert(offsetof(cTSWinProcMakeABabyProgressDialog, mFinished) == 0x14, "layout");
static_assert(offsetof(cTSWinProcMakeABabyProgressDialog, mShowing) == 0x15, "layout");
static_assert(offsetof(cTSWinProcMakeABabyProgressDialog, mValue) == 0x18, "layout");
static_assert(offsetof(cTSWinProcMakeABabyProgressDialog, mScriptId) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcMakeABabyProgressDialog, mControls) == 0x20, "layout");

extern "C" const uint8_t cTSWinProcMakeABabyProgressDialog_Constructor; // 0x6da64c
extern "C" const uint8_t cTSWinProcMakeABabyProgressDialog_Destructor;  // 0x6da6a5
extern "C" const OwnedVTable ts2_cTSWinProcMakeABabyProgressDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcMakeABabyProgressDialog_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcMakeABabyProgressDialog_target_vftable;
inline const void *cTSWinProcMakeABabyProgressDialog::OwnVTable()
{
    return &ts2_cTSWinProcMakeABabyProgressDialog_vftable;
}
inline const void *cTSWinProcMakeABabyProgressDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcMakeABabyProgressDialog_face_vftable;
}
inline const void *cTSWinProcMakeABabyProgressDialog::OwnTargetVTable()
{
    return &ts2_cTSWinProcMakeABabyProgressDialog_target_vftable;
}
