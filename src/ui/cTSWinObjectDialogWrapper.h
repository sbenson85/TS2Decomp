#pragma once
#include <cstddef>
#include <cstdint>

#include "ui/cTSWinPictureDialog.h"

class cITSObjectDialog; // ui/cTSWinProcBaseObjectDialog.h

// cITSWinObjectDialogWrapper (iid 0x2797f007, 7 slots): a standard dialog that answers to an object dialog.
class cITSWinObjectDialogWrapper : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x2797f007;

    virtual cIGZWin *GetWindow() = 0;                               // slot 3
    virtual cITSWinPictureDialog *GetPictureDialog() = 0;           // slot 4
    virtual bool SetObjectDialog(cITSObjectDialog *dialog) = 0;     // slot 5
    virtual void ClearObjectDialog() = 0;                           // slot 6
};

// cTSWinObjectDialogWrapper: the standard dialog window of an object dialog, which it tells about the button pressed.
// RVAs are 1.18.0.187; class id 0x1797f002.
//
// Faces (RTTI order): cTSWinPictureDialog's at +0 (vtable 0xdd9a8c), +0xf8 (0xdd9d60) and +0xfc (0xdd9dac), and
// cITSWinObjectDialogWrapper at +0x1a8 (0xdd9de4, 7 slots). Size 0x1b0 (deleting destructor 0x5c4bd4).
class cTSWinObjectDialogWrapper : public cTSWinPictureDialog, public cITSWinObjectDialogWrapper {
public:
    static constexpr uint32_t kOriginalVTable = 0xdd9a8c;
    static constexpr uint32_t kOriginalDialogVTable = 0xdd9d60;
    static constexpr uint32_t kOriginalMsgBoxVTable = 0xdd9dac;
    static constexpr uint32_t kOriginalWrapperVTable = 0xdd9de4;
    static constexpr uint32_t kSize = 0x1b0;
    static const void *OwnVTable();
    static const void *OwnDialogVTable();
    static const void *OwnMsgBoxVTable();
    static const void *OwnWrapperVTable();

    static cITSWinObjectDialogWrapper *__cdecl Create(); // 0x5c627b: the COM factory

    cTSWinObjectDialogWrapper();                    // 0x5c453c
    ~cTSWinObjectDialogWrapper() noexcept override; // 0x5c4a27 (deleting: slot 170, 0x5c4bd4)
    cTSWinObjectDialogWrapper(const cTSWinObjectDialogWrapper &) = delete;
    cTSWinObjectDialogWrapper &operator=(const cTSWinObjectDialogWrapper &) = delete;

    // cIGZUnknown, shared by the four faces.
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x5c69c8 (thunks 0x5c6a0b, 0x5c6a16, 0x5c6a00)
    uint32_t AddRef() override { return cGZWin::AddRef(); }   // slot 1 (folded 0x15e520)
    uint32_t Release() override { return cGZWin::Release(); } // slot 2 (0x932619)

    bool OnCommand(uint32_t commandId, uint32_t buttonId) override; // cGZWin slot 165, 0x5c6318

    // cITSWinObjectDialogWrapper (GetWindow is slot 3 of three faces; thunk 0x5c520b here).
    cIGZWin *GetWindow() override { return this; }
    cITSWinPictureDialog *GetPictureDialog() override { return this; } // slot 4, 0x5c5216
    bool SetObjectDialog(cITSObjectDialog *dialog) override            // slot 5 (folded 0x437fc0)
    {
        mObjectDialog = dialog;
        return true;
    }
    void ClearObjectDialog() override { mObjectDialog = nullptr; } // slot 6, 0x5c5295

    cITSObjectDialog *mObjectDialog; // +0x1ac not counted: it owns this window
};

static_assert(sizeof(cTSWinObjectDialogWrapper) == cTSWinObjectDialogWrapper::kSize, "cTSWinObjectDialogWrapper size");
static_assert(offsetof(cTSWinObjectDialogWrapper, mObjectDialog) == 0x1ac, "cTSWinObjectDialogWrapper layout");

extern "C" const OwnedVTable ts2_cTSWinObjectDialogWrapper_vftable;
extern "C" const OwnedVTable ts2_cTSWinObjectDialogWrapper_dialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinObjectDialogWrapper_msgbox_vftable;
extern "C" const OwnedVTable ts2_cTSWinObjectDialogWrapper_wrapper_vftable;
inline const void *cTSWinObjectDialogWrapper::OwnVTable() { return &ts2_cTSWinObjectDialogWrapper_vftable; }
inline const void *cTSWinObjectDialogWrapper::OwnDialogVTable() { return &ts2_cTSWinObjectDialogWrapper_dialog_vftable; }
inline const void *cTSWinObjectDialogWrapper::OwnMsgBoxVTable() { return &ts2_cTSWinObjectDialogWrapper_msgbox_vftable; }
inline const void *cTSWinObjectDialogWrapper::OwnWrapperVTable()
{
    return &ts2_cTSWinObjectDialogWrapper_wrapper_vftable;
}

// The constructor under a plain function type, for the differential tests.
struct cTSWinObjectDialogWrapperAdapters {
    static cTSWinObjectDialogWrapper *__fastcall Construct(void *memory, void *edx);
};
