#pragma once
#include "game/owned.h"
#include "ui/CASComponentList.h"
#include "ui/cTSUISimEditorLite.h"
#include "ui/cTSUISimViewCtrl.h"
#include "ui/cTSWinProcBaseObjectDialog.h"

#include <cstddef>
#include <cstdint>

// cTSWinProcSimEditorDialog (0x360 bytes; RVAs 1.18.0.187): a modal dialog that is a sim editor itself: it changes the
// looks of one neighbour, with a view of the Sim and a row of Create-a-Sim panels. The base of the dialogs that make a pet,
// dress one and choose a breed (cTSWinProcMakePetDialog, cTSWinProcPetVanityDialog, cTSWinProcChooseBreedDialog), which say
// what the panels and the script are.
//   +0x000 cTSUISimEditorLite (vtable 0xe0161c, 11 slots; +0x008 the editor's 0xe0164c, 95 slots)
//   +0x320 cTSWinProcBaseObjectDialog (vtable 0xe017cc, 31 slots; +0x32c cITSObjectDialog 0xe0184c, 13 slots)
//
// A real class. The constructor, the destructor and every slot body of its own are hooked to ours, from when the dialogs
// that derive from it were not ours. Its own vtables and the deleting destructor in them reach no object: the class is
// abstract.
class cTSWinProcSimEditorDialog : public cTSUISimEditorLite, public cTSWinProcBaseObjectDialog {
public:
    static constexpr uint32_t kSize = 0x360;
    static constexpr uint32_t kOriginalVTable = 0xe0161c;
    static constexpr uint32_t kOriginalEditorVTable = 0xe0164c;
    static constexpr uint32_t kOriginalDialogVTable = 0xe017cc;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xe0184c;

    explicit cTSWinProcSimEditorDialog(uint32_t features); // 0x7c70b5: SimEditorFeature bits
    ~cTSWinProcSimEditorDialog() noexcept override;        // 0x6fbb98 (deleting destructor 0x7c7144)

    // cIGZUnknown (all four faces): the dialog's
    bool QueryInterface(uint32_t riid, void **ppv) override // slot 0, 0x7c741f
    {
        return cTSWinProcBaseObjectDialog::QueryInterface(riid, ppv);
    }
    uint32_t AddRef() override { return cTSWinProcBaseObjectDialog::AddRef(); }
    uint32_t Release() override { return cTSWinProcBaseObjectDialog::Release(); }

    // The windows of the script that are panels have ids in one run, from the first to the last.
    virtual uint32_t GetFirstPanelId() = 0;                     // slot 6
    virtual uint32_t GetLastPanelId() = 0;                      // slot 7
    virtual bool LoadOutfit();                                  // slot 8, 0x7c7361: the neighbour's; false without one
    virtual void SetNeighborId(int32_t neighborId, bool load);  // slot 9, 0x7c7527: `load`: LoadOutfit, too
    virtual int32_t GetNeighborId() { return mNeighborId; }     // slot 10, 0x7c735a

    // cITSUISimEditor (+0x008)
    void NotifyComponentChange(uint32_t what) override;        // slot 18, 0x7c75b6: tells the open panel
    void ApplyBodyToModel() override;                          // slot 19, 0x7c75a2
    int32_t CreateSim(uint32_t age, uint32_t gender) override; // slot 85, 0x7c7297: and edits it
    int32_t CopySim(int32_t neighborId) override;              // slot 86, 0x7c7281: and edits it
    void SaveEditedSim() override;                             // slot 93, 0x7c7471: the look, as the neighbour's

    // cTSWinProcBaseObjectDialog (+0x320)
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x7c72b1: each tick
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x7c75cf: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x7c763a: detached

    // cITSObjectDialog (+0x32c)
    void Bind(cITSObjectHandle *object, const void *parameters) override; // slot 6, 0x7c7548: the target's argument 0

protected:
    bool AttachSimView();           // 0x7c724d: false when the window has no view
    void CreatePanels();            // 0x7c71ce
    void OnEdited(int32_t changes); // 0x7c7585: SimEditorChange bits, whatever they are

    // The panels by their windows' ids; one is open at a time.
    void OpenPanel(uint32_t id); // 0x7c7166: and closes the others
    uint32_t GetOpenPanelId();   // 0x7c732c: 0 without one
    nTSUICAS::cITSUICASComponent *GetPanel(uint32_t id) { return mPanels.Find(id); } // 0x7c734f: null without one

    ifaces::cIGZWin *DialogWindow() const { return static_cast<ifaces::cIGZWin *>(cTSWinProcBaseDialog::mWindow.mObject); }

    CASComponentList mPanels;   // +0x340
    cTSUISimViewCtrl mSimView;  // +0x34c
    // +0x358: whose looks are edited.
    // UNKNOWN: what needs the alignment: 0x6fc4d3 (a derived constructor) puts its first field at +0x360, not +0x35c, so
    // something in here has a double's alignment; cTSUISimEditorBase's unset words from +0x24 on have room for one.
    alignas(8) int32_t mNeighborId = 0;

private:
    friend struct cTSWinProcSimEditorDialogLayout;
};
static_assert(sizeof(cTSWinProcSimEditorDialog) == cTSWinProcSimEditorDialog::kSize, "size");
struct cTSWinProcSimEditorDialogLayout {
    static_assert(offsetof(cTSWinProcSimEditorDialog, mPanels) == 0x340, "layout");
    static_assert(offsetof(cTSWinProcSimEditorDialog, mSimView) == 0x34c, "layout");
    static_assert(offsetof(cTSWinProcSimEditorDialog, mNeighborId) == 0x358, "layout");
};

// The constructor's own code, hooked as it stands: the class is abstract, so no adapter can make one.
extern "C" const uint8_t cTSWinProcSimEditorDialog_Constructor; // 0x7c70b5
extern "C" const uint8_t cTSWinProcSimEditorDialog_Destructor;  // 0x6fbb98

extern "C" const OwnedVTable ts2_cTSWinProcSimEditorDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSimEditorDialog_editor_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSimEditorDialog_dialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSimEditorDialog_objectdialog_vftable;

// The game's slot RVAs: `this` in ecx (the face each slot belongs to), each running the member qualified; the calls inside
// stay virtual, as the original's.
struct cTSWinProcSimEditorDialogAdapters {
    using Self = cTSWinProcSimEditorDialog;
    using EditorFace = cTSUISimEditorBase;
    using DialogFace = cTSWinProcBaseObjectDialog;
    static bool __fastcall LoadOutfit(Self *self);
    static void __fastcall SetNeighborId(Self *self, void *, int32_t neighborId, bool load);
    static int32_t __fastcall GetNeighborId(Self *self);
    static void __fastcall NotifyComponentChange(EditorFace *face, void *, uint32_t what);
    static void __fastcall ApplyBodyToModel(EditorFace *face);
    static int32_t __fastcall CreateSim(EditorFace *face, void *, uint32_t age, uint32_t gender);
    static int32_t __fastcall CopySim(EditorFace *face, void *, int32_t neighborId);
    static void __fastcall SaveEditedSim(EditorFace *face);
    static bool __fastcall DoWinProcMessage(DialogFace *face, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage5(DialogFace *face, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(DialogFace *face, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall Bind(cITSObjectDialog *face, void *, cITSObjectHandle *object, const void *parameters);
};
