#pragma once
#include "gz/cGZWin.h"
#include "gz/cIGZUnknown.h"

#include <cstddef>
#include <cstdint>

class cIGZScriptableControlSet;

// cITSScriptedProgressDialog (iid 0xf1e55e58, vtable 0xe009cc at +0xf8, 8 slots): lifecycle and child-flag control
// for a scripted progress dialog window.
class cITSScriptedProgressDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xf1e55e58;

    virtual uint32_t GetStatus() = 0;                                   // slot 3 (0x46390)
    virtual uint32_t GetScriptResId() = 0;                              // slot 4 (0x147a30)
    virtual bool Show(bool pauseGame) = 0;                              // slot 5 (0x7c0268)
    virtual bool HideDialog() = 0;                                      // slot 6 (0x7c0193)
    virtual bool SetChildProperty(uint32_t key, uint32_t value) = 0;    // slot 7 (0x7c033c): whether there is such a child
};

// cTSScriptedProgressDialog (0x10c bytes; RVAs 1.18.0.187): own 174-slot primary vtable 0xe00710 at +0 (extending
// cGZWin's 173 slots; deleting dtor at slot 170) and cITSScriptedProgressDialog (+0xf8, vtable 0xe009cc, 8 slots).
// Loads a UI script dialog window, attaches it to the main window when shown, optionally pushes/pops the toolbar pause
// counter, and notifies children.
class cTSScriptedProgressDialog : public cGZWin, public cITSScriptedProgressDialog {
public:
    static constexpr uint32_t kSize = 0x10c;
    static constexpr uint32_t kFaceOffset = 0xf8;
    static constexpr uint32_t kOriginalVTable = 0xe00710; // own 174-slot primary vtable (extends cGZWin's 173 slots)
    static constexpr uint32_t kOriginalFaceVTable = 0xe009cc;
    static constexpr uint32_t kStatusUnloaded = 0;
    static constexpr uint32_t kStatusShown = 1;
    static constexpr uint32_t kStatusHidden = 2;
    static constexpr uint32_t kPlacementCenter = 0x100;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSScriptedProgressDialog();           // 0x7c00bc
    ~cTSScriptedProgressDialog() override; // 0x7c0115 (deleting: slot 170, 0x7c0171)

    cTSScriptedProgressDialog(const cTSScriptedProgressDialog &) = delete;
    cTSScriptedProgressDialog &operator=(const cTSScriptedProgressDialog &) = delete;

    // cGZWin overrides.
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x7c02f1 (face thunk 0x7c0331)
    uint32_t AddRef() override { return cGZWin::AddRef(); }
    uint32_t Release() override { return cGZWin::Release(); }

    // slot 173 on primary vtable (0x255140 folded): returns mScriptResId (+0xfc).
    virtual uint32_t GetWindowScriptResId() { return mScriptResId; }

    // cITSScriptedProgressDialog overrides.
    uint32_t GetStatus() override { return mStatus; }                      // slot 3, 0x46390
    uint32_t GetScriptResId() override { return mScriptResId; }            // slot 4, 0x147a30
    bool Show(bool pauseGame) override;                                    // slot 5, 0x7c0268
    bool HideDialog() override;                                            // slot 6, 0x7c0193
    bool SetChildProperty(uint32_t key, uint32_t value) override;          // slot 7, 0x7c033c

    // Non-virtual member 0x7c01fc (ret 4): loads the dialog UI script, fits to children, hides, sets status hidden.
    bool Load(uint32_t scriptResId);

    uint32_t mScriptResId = 0;                       // +0xfc (face +0x04)
    uint32_t mStatus = 0;                            // +0x100 (face +0x08)
    bool mPausedGame = false;                        // +0x104 (face +0x0c)
    cIGZScriptableControlSet *mControlSet = nullptr; // +0x108 (face +0x10), counted ref
};

static_assert(sizeof(cTSScriptedProgressDialog) == cTSScriptedProgressDialog::kSize, "layout");
static_assert(offsetof(cTSScriptedProgressDialog, mScriptResId) == 0xfc, "layout");
static_assert(offsetof(cTSScriptedProgressDialog, mStatus) == 0x100, "layout");
static_assert(offsetof(cTSScriptedProgressDialog, mPausedGame) == 0x104, "layout");
static_assert(offsetof(cTSScriptedProgressDialog, mControlSet) == 0x108, "layout");

extern "C" const OwnedVTable ts2_cTSScriptedProgressDialog_vftable;
extern "C" const OwnedVTable ts2_cTSScriptedProgressDialog_face_vftable;
inline const void *cTSScriptedProgressDialog::OwnVTable() { return &ts2_cTSScriptedProgressDialog_vftable; }
inline const void *cTSScriptedProgressDialog::OwnFaceVTable() { return &ts2_cTSScriptedProgressDialog_face_vftable; }

struct cTSScriptedProgressDialogAdapters {
    using Self = cTSScriptedProgressDialog;
    using Face = cITSScriptedProgressDialog;

    static Self *__fastcall Construct(void *memory, void *);                              // 0x7c00bc
    static void __fastcall Destruct(Self *self, void *);                                  // 0x7c0115
    static Self *__fastcall DeletingDestruct(Self *self, void *, uint32_t flags);         // 0x7c0171
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out); // 0x7c02f1
    static bool __fastcall Load(Self *self, void *, uint32_t scriptResId);                // 0x7c01fc
    static bool __fastcall Show(Face *face, void *, bool pauseGame);                      // 0x7c0268
    static bool __fastcall HideDialog(Face *face, void *);                                // 0x7c0193
    static bool __fastcall SetChildProperty(Face *face, void *, uint32_t key,
                                            uint32_t value);                              // 0x7c033c
};
