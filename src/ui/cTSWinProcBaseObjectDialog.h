#pragma once
#include "gz/cIGZUnknown.h"
#include "rz/cRZString.h"
#include "ui/cTSWinProcBaseDialog.h"

#include <cstddef>
#include <cstdint>

class cTSObject;

// What cITSObjectDialog::Bind takes: an object that knows its id in the object table (slot 12, 0x30); the other slots
// are not known.
class cITSObjectHandle : public cIGZUnknown {
public:
    virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;
    virtual void UnidentifiedSlot5() = 0;
    virtual void UnidentifiedSlot6() = 0;
    virtual void UnidentifiedSlot7() = 0;
    virtual void UnidentifiedSlot8() = 0;
    virtual void UnidentifiedSlot9() = 0;
    virtual void UnidentifiedSlot10() = 0;
    virtual void UnidentifiedSlot11() = 0;
    virtual int16_t GetObjectId() = 0; // slot 12
};

// cITSObjectDialog (iid 0x797ea13, 13 slots): a dialog about one game object that runs modally.
class cITSObjectDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x797ea13;
    // The state the dialog moves through (the names are ours): Show opens it, the command bodies finish it.
    enum State : uint32_t { kIdle = 0, kOpen = 1, kCommandA = 2, kCommandB = 4, kClosed = 5 };

    virtual void UnidentifiedObjectDialog3(uint32_t) = 0;       // slot 3 (shared nop, ret 4)
    virtual void UnidentifiedObjectDialog4(uint32_t) = 0;       // slot 4 (shared nop, ret 4)
    virtual void SetTarget(cTSObject *target) = 0;                // slot 5
    virtual void Bind(cITSObjectHandle *object, const void *parameters) = 0; // slot 6: the dialog primitive's operand
    virtual uint32_t GetState() = 0;                            // slot 7
    virtual bool Show() = 0;                                    // slot 8
    virtual void Accept() = 0;                                  // slot 9
    virtual void MarkClosed() = 0;                              // slot 10
    virtual cRZString &GetName() = 0;                           // slot 11
    virtual cTSObject *GetTarget() = 0;                           // slot 12
};

// cTSWinProcBaseObjectDialog (0x20 bytes; RVAs 1.18.0.187): cTSWinProcBaseDialog (game vtable 0xe01034, 31 slots) and
// cITSObjectDialog (0xe010b4, 13 slots at +0xc). The base of the game's object dialogs (the dress-employee,
// custom-painting and sim-editor ones, and others); each fills slot 25.
//   +0x10 byte  mBusy: Show is running
//   +0x14       mState
//   +0x18       mTarget: set with SetTarget; Bind needs it
//   +0x1c       mObject: what the object table gave Bind
//
// A real class: the constructor, the destructor body and every slot body here are hooked to ours (the derived
// game-built dialogs call them); the deleting destructor (0x7c3838) is the base vtable's only and is trapped. The
// face's QueryInterface stays the hook in rz/QueryInterfaces.h (SimEditorDialog calls it).
class cTSWinProcBaseObjectDialog : public cTSWinProcBaseDialog, public cITSObjectDialog {
public:
    static constexpr uint32_t kSize = 0x20;
    static constexpr uint32_t kOriginalVTable = 0xe01034;
    static constexpr uint32_t kOriginalFaceVTable = 0xe010b4;
    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcBaseObjectDialog();           // 0x7c37dc
    ~cTSWinProcBaseObjectDialog() override; // 0x7c3826
    // Slots 6, 7 and 13 are cTSWinProcBaseDialog's (0x7b2617, 0x7b264c, 0x7b2630), kept as they are.

    cTSWinProcBaseObjectDialog(const cTSWinProcBaseObjectDialog &) = delete;
    cTSWinProcBaseObjectDialog &operator=(const cTSWinProcBaseObjectDialog &) = delete;

    // QueryInterface (slot 0, both faces; 0x7c39bb for the face): kIID answers the face (+0xc), the rest cRZWinProc4's.
    bool QueryInterface(uint32_t riid, void **ppv) override;
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cTSWinProcBaseDialog
    bool OnCommandA() override; // slot 27, 0x7c39a8: the base's, then state kCommandA
    bool OnCommandB() override; // slot 28, 0x7c3995: the base's, then state kCommandB
    // slot 29, 0x7c38c5: loads the script window (GetScriptInstance) unless there is one, takes it from its parent and
    // makes this its window procedure; false when it could not.
    bool LoadWindows() override;

    // cITSObjectDialog (the face's slots 3 and 4 and 12 are shared bodies, not hooked)
    void UnidentifiedObjectDialog3(uint32_t) override {}
    void UnidentifiedObjectDialog4(uint32_t) override {}
    void SetTarget(cTSObject *target) override;                 // 0x7c3a08 (ret 4): state kIdle
    void Bind(cITSObjectHandle *object, const void *) override;   // 0x7c3a16 (ret 8): throws 10 without a target
    uint32_t GetState() override { return mState; }            // 0x46390
    bool Show() override;                                      // 0x7c3a77
    void Accept() override;                                    // 0x7c3857: slot 28 of the dialog, state kClosed
    void MarkClosed() override { mState = kClosed; }           // 0x7c3a00
    cRZString &GetName() override;                             // 0x7c386b: an empty string kept for the program's life
    cTSObject *GetTarget() override { return mTarget; }          // 0x145770

    bool mBusy = false;      // +0x10
    uint32_t mState = kIdle; // +0x14
    cTSObject *mTarget = nullptr;    // +0x18
    void *mObject = nullptr; // +0x1c
};
static_assert(sizeof(cTSWinProcBaseObjectDialog) == cTSWinProcBaseObjectDialog::kSize, "layout");
static_assert(offsetof(cTSWinProcBaseObjectDialog, mBusy) == 0x10, "layout");
static_assert(offsetof(cTSWinProcBaseObjectDialog, mState) == 0x14, "layout");
static_assert(offsetof(cTSWinProcBaseObjectDialog, mTarget) == 0x18, "layout");
static_assert(offsetof(cTSWinProcBaseObjectDialog, mObject) == 0x1c, "layout");

extern "C" const uint8_t cTSWinProcBaseObjectDialog_Constructor; // 0x7c37dc
extern "C" const uint8_t cTSWinProcBaseObjectDialog_Destructor;  // 0x7c3826

extern "C" const OwnedVTable ts2_cTSWinProcBaseObjectDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcBaseObjectDialog_face_vftable;
inline const void *cTSWinProcBaseObjectDialog::OwnVTable() { return &ts2_cTSWinProcBaseObjectDialog_vftable; }
inline const void *cTSWinProcBaseObjectDialog::OwnFaceVTable() { return &ts2_cTSWinProcBaseObjectDialog_face_vftable; }

// The game's slot RVAs: `this` in ecx (the dialog's, for the face bodies the face's address), each running the member
// qualified.
struct cTSWinProcBaseObjectDialogAdapters {
    using Self = cTSWinProcBaseObjectDialog;
    static bool __fastcall OnCommandA(Self *self);                            // 0x7c39a8
    static bool __fastcall OnCommandB(Self *self);                            // 0x7c3995
    static bool __fastcall LoadWindows(Self *self);                           // 0x7c38c5
    // the face's: ecx is the face (this + 0xc)
    static void __fastcall SetTarget(cITSObjectDialog *face, void *, cTSObject *target);                  // 0x7c3a08
    static void __fastcall Bind(cITSObjectDialog *face, void *, cITSObjectHandle *object, const void *);   // 0x7c3a16
    static bool __fastcall Show(cITSObjectDialog *face);                                               // 0x7c3a77
    static void __fastcall Accept(cITSObjectDialog *face);                                             // 0x7c3857
    static void __fastcall MarkClosed(cITSObjectDialog *face);                                         // 0x7c3a00
    static cRZString *__fastcall GetName(cITSObjectDialog *face);                                      // 0x7c386b
};
