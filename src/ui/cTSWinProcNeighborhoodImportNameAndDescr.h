#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ui/cIGZWinMessageFilter.h"

#include <cstddef>
#include <cstdint>

class cIGZScriptableControlSet;
class cIGZWinBtn;
class cIGZWinTextEdit;

namespace ifaces {
class cIGZWin;
}

// cITSWinProcNeighborhoodImportNameAndDescr (10 slots), which the import dialog uses.
class cITSWinProcNeighborhoodImportNameAndDescr : public cIGZUnknown {
public:
    enum Choice : uint32_t { kCancelled = 0, kAccepted = 1 };

    // slot 3: loads the dialog's window; the script's controls go to *controls.
    virtual bool Init(cIGZScriptableControlSet **controls) = 0;
    virtual uint32_t Run(const cIGZString *terrainFile) = 0; // slot 4: a Choice; the file's name picks the first terrain type
    virtual void GetName(cIGZString *name) = 0;               // slot 5
    virtual void GetDescription(cIGZString *description) = 0; // slot 6
    virtual void GetTerrainType(cIGZString *type) = 0;        // slot 7
    virtual ifaces::cIGZWin *GetWindow() = 0;                 // slot 8
    virtual void Center() = 0;                                // slot 9: again, in the middle of the screen
};

// The dialog that asks for the name, the story and the terrain type of a neighbourhood made from an imported terrain.
// RVAs are 1.18.0.187.
//   +0x00 cRZWinProc4 (game vtable 0xe0275c, 26 slots)
//   +0x08 cITSWinProcNeighborhoodImportNameAndDescr (game vtable 0xe027c8, 10 slots)
//   +0x0c cIGZWinMessageFilter (game vtable 0xe027f4, 4 slots), for both texts: a click clears the prompt in them
class cTSWinProcNeighborhoodImportNameAndDescr : public cRZWinProc4,
                                                 public cITSWinProcNeighborhoodImportNameAndDescr,
                                                 public cIGZWinMessageFilter {
public:
    static constexpr uint32_t kSize = 0x84;
    static constexpr uint32_t kOriginalVTable = 0xe0275c;
    static constexpr uint32_t kOriginalFaceVTable = 0xe027c8;
    static constexpr uint32_t kOriginalFilterVTable = 0xe027f4;
    static constexpr uint32_t kIID = 0x0d9a418a; // the import dialog's too

    static constexpr uint32_t kScript = 0x49001024;

    // The controls of the script; the terrain types' buttons are nhood_preview::TerrainType::mButton.
    static constexpr uint32_t kFirstTerrainButton = 10;
    static constexpr uint32_t kTerrainButtonCount = 4;
    static constexpr uint32_t kAcceptButton = 0xc2;
    static constexpr uint32_t kCancelButton = 0xc3;
    static constexpr uint32_t kName = 0x1001;
    static constexpr uint32_t kDescription = 0x1002;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnFilterVTable();

    cTSWinProcNeighborhoodImportNameAndDescr();                    // 0x7d1598
    ~cTSWinProcNeighborhoodImportNameAndDescr() noexcept override; // 0x7d17aa (deleting destructor 0x7d1877)
    cTSWinProcNeighborhoodImportNameAndDescr(const cTSWinProcNeighborhoodImportNameAndDescr &) = delete;
    cTSWinProcNeighborhoodImportNameAndDescr &operator=(const cTSWinProcNeighborhoodImportNameAndDescr &) = delete;

    // cIGZUnknown, on the three faces
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0 (folded 0x7d2496)
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    // slot 3, 0x7d1b9c: Escape cancels, Enter accepts when the button is enabled, Tab goes from the name to the story.
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override;
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7d391a: finds the controls
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x7d4056: lets go of them
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13 (folded 0x5d6cc9)
    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message);  // slot 25, 0x7d3a78

    // cITSWinProcNeighborhoodImportNameAndDescr (face +8)
    bool Init(cIGZScriptableControlSet **controls) override;        // slot 3, 0x7d2197
    uint32_t Run(const cIGZString *terrainFile) override;           // slot 4, 0x7d2d7c
    void GetName(cIGZString *name) override;                        // slot 5, 0x7d1f7a
    void GetDescription(cIGZString *description) override;          // slot 6, 0x7d1f4f
    void GetTerrainType(cIGZString *type) override;                 // slot 7, 0x7d1f8e
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); } // slot 8 (folded 0x46390)
    void Center() override;                                         // slot 9, 0x7d25b8

    // cIGZWinMessageFilter (face +0xc)
    bool FilterMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x7d1899: never stops one

    void CommitDescription(); // 0x7d3156
    void CommitName();        // 0x7d317d
    bool ValidateName();      // 0x7d3484: tells the player when the name cannot be used
    bool ChooseTerrainType(const cIGZString &terrainFile); // 0x7d2376: by the file's name; false for one it does not know

    cRZAutoRefCount<ifaces::cIGZWin> mWindow;           // +0x10
    cRZAutoRefCount<cIGZWinTextEdit> mNameEdit;         // +0x14
    cRZAutoRefCount<cIGZWinTextEdit> mDescriptionEdit;  // +0x18
    cRZAutoRefCount<cIGZWinBtn> mAcceptButton;          // +0x1c
    cRZString mName;                                    // +0x20
    cRZString mDescription;                             // +0x40
    cRZString mTerrainType;                             // +0x60
    bool mRunning = false;                              // +0x80
    bool mSelectName = false;                           // +0x81 when the dialog first gets the focus

private:
    bool OnKeyDownBefore(ifaces::cIGZWin *window, const WindowMessage *message);
    void OnNameChanged();
    bool IsNameTaken(const cRZString &name);
    void EnableAcceptButton(bool enable);
};

static_assert(sizeof(cTSWinProcNeighborhoodImportNameAndDescr) == cTSWinProcNeighborhoodImportNameAndDescr::kSize, "size");
static_assert(offsetof(cTSWinProcNeighborhoodImportNameAndDescr, mWindow) == 0x10 &&
                  offsetof(cTSWinProcNeighborhoodImportNameAndDescr, mNameEdit) == 0x14 &&
                  offsetof(cTSWinProcNeighborhoodImportNameAndDescr, mAcceptButton) == 0x1c &&
                  offsetof(cTSWinProcNeighborhoodImportNameAndDescr, mName) == 0x20 &&
                  offsetof(cTSWinProcNeighborhoodImportNameAndDescr, mDescription) == 0x40 &&
                  offsetof(cTSWinProcNeighborhoodImportNameAndDescr, mTerrainType) == 0x60 &&
                  offsetof(cTSWinProcNeighborhoodImportNameAndDescr, mRunning) == 0x80 &&
                  offsetof(cTSWinProcNeighborhoodImportNameAndDescr, mSelectName) == 0x81,
              "layout");

extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodImportNameAndDescr_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodImportNameAndDescr_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodImportNameAndDescr_filter_vftable;
inline const void *cTSWinProcNeighborhoodImportNameAndDescr::OwnVTable()
{
    return &ts2_cTSWinProcNeighborhoodImportNameAndDescr_vftable;
}
inline const void *cTSWinProcNeighborhoodImportNameAndDescr::OwnFaceVTable()
{
    return &ts2_cTSWinProcNeighborhoodImportNameAndDescr_face_vftable;
}
inline const void *cTSWinProcNeighborhoodImportNameAndDescr::OwnFilterVTable()
{
    return &ts2_cTSWinProcNeighborhoodImportNameAndDescr_filter_vftable;
}
