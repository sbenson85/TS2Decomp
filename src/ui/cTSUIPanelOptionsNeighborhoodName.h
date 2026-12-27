#pragma once
#include "game/owned.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZWinProc4.h"
#include "ui/cTSWinProcNeighborhoodMainMenu.h"

#include <cstddef>
#include <cstdint>
#include <unordered_map>

class cITSNeighborhoodInfo;

// The strip over the options panel that names the neighbourhood and leads to others. RVAs are 1.18.0.187.

class cITSUIPanelOptionsNeighborhoodName : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x54288a42;

    virtual ifaces::cIGZWin *GetWindow() = 0; // slot 3
    virtual bool LoadWindow() = 0;            // slot 4: into the lot view; false without one
    // The strip shows once both of these are on; the first is on from the start.
    // cTSWinProcUCP sets both: slot 5 to whether the control panel is visible, slot 6 to whether it shows the
    // options mode.
    virtual void SetUnidentified29(bool on) = 0; // slot 5
    virtual void SetUnidentified28(bool on) = 0; // slot 6
    virtual void Show() = 0;                     // slot 7: the button alone, the strip closed
    virtual void Hide() = 0;                     // slot 8
    // slot 9: a window that is hidden with the strip while the player chooses a neighbourhood
    virtual void SetCompanion(ifaces::cIGZWin *window) = 0; // eax-ignored: the member's address
    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message) = 0; // slot 10
};

// cTSUIPanelOptionsNeighborhoodName (0x60 bytes, class id 0x3428a5f6): a button that opens and closes the strip of advanced
// neighbourhood options: the neighbourhood's name, and a button for each kind of neighbourhood to go to.
//   +0x00 cITSUIPanelOptionsNeighborhoodName (game vtable 0xde49b8, 11 slots)
//   +0x04 cRZWinProc4 (game vtable 0xde49e8, 25 slots)
//   +0x0c cIGZMessageTarget2 (game vtable 0xde4a50, 4 slots)
class cTSUIPanelOptionsNeighborhoodName : public cITSUIPanelOptionsNeighborhoodName,
                                          public cRZWinProc4,
                                          public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x60;
    static constexpr uint32_t kClassId = 0x3428a5f6;
    static constexpr uint32_t kOriginalVTable = 0xde49b8;
    static constexpr uint32_t kOriginalWinProcVTable = 0xde49e8;
    static constexpr uint32_t kOriginalMessageVTable = 0xde4a50;

    static const void *OwnVTable();
    static const void *OwnWinProcVTable();
    static const void *OwnMessageVTable();

    // The messages it listens for.
    static constexpr uint32_t kMsgChooseNeighborhood = 0xede66b7f; // from the options panel's exit button
    static constexpr uint32_t kMsgDisplayModeChanged = 0x0dab45a0;
    static constexpr uint32_t kMsgOptionsPageChanged = 0x742b6eaf; // data 1: whether it is the page the strip belongs to

    // A chooser of neighbourhoods, and its window.
    struct Menu {
        cRZAutoRefCount<cITSWinProcNeighborhoodMainMenu> mMenu;
        cRZAutoRefCount<cIGZScriptableControlSet> mControls;

        // 0x62e326: folded with the assignment of unrelated classes' pairs of counted references, so not hooked.
        Menu &operator=(const Menu &other);
    };

    cTSUIPanelOptionsNeighborhoodName();                    // 0x62e171
    ~cTSUIPanelOptionsNeighborhoodName() noexcept override; // 0x62e27a (deleting destructor 0x62e359)
    cTSUIPanelOptionsNeighborhoodName(const cTSUIPanelOptionsNeighborhoodName &) = delete;
    cTSUIPanelOptionsNeighborhoodName &operator=(const cTSUIPanelOptionsNeighborhoodName &) = delete;

    static cITSUIPanelOptionsNeighborhoodName *__cdecl Create(); // 0x62e568: the class factory; not counted

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x62e61d
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cITSUIPanelOptionsNeighborhoodName
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); }                  // slot 3 (folded 0x148ba0)
    bool LoadWindow() override;                                                      // slot 4, 0x62e5d3
    void SetUnidentified29(bool on) override;                                        // slot 5, 0x62ea44
    void SetUnidentified28(bool on) override;                                        // slot 6, 0x62ea1f
    void Show() override;                                                            // slot 7, 0x62ec0f
    void Hide() override;                                                            // slot 8, 0x62e5a0
    void SetCompanion(ifaces::cIGZWin *window) override { mCompanion = window; }     // slot 9 (folded 0x142080; eax-ignored: the member's address)
    bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 10, 0x62f0cc

    // cRZWinProc4 (+0x04)
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x62edea
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x62f379
    bool OnGenMessage3(ifaces::cIGZWin *, int32_t) override { return true; }         // slot 8 (folded 0x1477b0)
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x62f355

    // cIGZMessageTarget2 (+0x0c)
    bool DoMessage(void *message) override; // slot 3, 0x62e42a

    static bool __cdecl CanChangeNeighborhood();                              // 0x62e52d
    void MeasureName();                                                       // 0x62e380: how much room a name has
    void UpdateName();                                                        // 0x62e66f
    void MoveToPlace();                                                       // 0x62e9d1
    void ShowChooser(bool openLearn, uint32_t kind, uint32_t category);       // 0x62ea69

    // DEVIATION(init): 0x62e171 leaves mLeft and mTop unset.
    int32_t mLeft = 0;                             // +0x10
    int32_t mTop = 0;                              // +0x14
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;      // +0x18
    cRZAutoRefCount<ifaces::cIGZWin> mStrip;       // +0x1c
    cRZAutoRefCount<ifaces::cIGZWin> mButtonPanel; // +0x20: with the button that opens the strip
    cRZAutoRefCount<ifaces::cIGZWin> mCompanion;   // +0x24
    bool mUnidentified28 = false;                  // +0x28: the options mode is shown (slot 6)
    bool mUnidentified29 = true;                   // +0x29: the control panel is visible (slot 5)
    bool mUnidentified2A = false;                  // +0x2a. unused: only the constructor touches it
    MessageIdSet mMessageIds;                      // +0x2c
    int32_t mMinNameWidth = 50;                    // +0x34
    int32_t mMaxNameWidth = 200;                   // +0x38
    int32_t mMinNameHeight = 0;                    // +0x3c
    std::unordered_map<uint64_t, Menu> mMenus;     // +0x40: made when first shown; by kind (high half) and category

private:
    static cITSNeighborhoodInfo *FindMainNeighborhood();
    void ToggleStrip();
    void GoToMainNeighborhood();
    void SetButtonTooltip(uint16_t entry);
};

static_assert(sizeof(cTSUIPanelOptionsNeighborhoodName) == cTSUIPanelOptionsNeighborhoodName::kSize, "size");
static_assert(offsetof(cTSUIPanelOptionsNeighborhoodName, mLeft) == 0x10 &&
                  offsetof(cTSUIPanelOptionsNeighborhoodName, mWindow) == 0x18 &&
                  offsetof(cTSUIPanelOptionsNeighborhoodName, mStrip) == 0x1c &&
                  offsetof(cTSUIPanelOptionsNeighborhoodName, mButtonPanel) == 0x20 &&
                  offsetof(cTSUIPanelOptionsNeighborhoodName, mCompanion) == 0x24 &&
                  offsetof(cTSUIPanelOptionsNeighborhoodName, mUnidentified28) == 0x28 &&
                  offsetof(cTSUIPanelOptionsNeighborhoodName, mUnidentified29) == 0x29 &&
                  offsetof(cTSUIPanelOptionsNeighborhoodName, mUnidentified2A) == 0x2a &&
                  offsetof(cTSUIPanelOptionsNeighborhoodName, mMessageIds) == 0x2c &&
                  offsetof(cTSUIPanelOptionsNeighborhoodName, mMinNameWidth) == 0x34 &&
                  offsetof(cTSUIPanelOptionsNeighborhoodName, mMaxNameWidth) == 0x38 &&
                  offsetof(cTSUIPanelOptionsNeighborhoodName, mMinNameHeight) == 0x3c &&
                  offsetof(cTSUIPanelOptionsNeighborhoodName, mMenus) == 0x40,
              "layout");

extern "C" const uint8_t cTSUIPanelOptionsNeighborhoodName_Constructor; // 0x62e171
extern "C" const uint8_t cTSUIPanelOptionsNeighborhoodName_Destructor;  // 0x62e27a
extern "C" const OwnedVTable ts2_cTSUIPanelOptionsNeighborhoodName_vftable;
extern "C" const OwnedVTable ts2_cTSUIPanelOptionsNeighborhoodName_winproc_vftable;
extern "C" const OwnedVTable ts2_cTSUIPanelOptionsNeighborhoodName_msg_vftable;
inline const void *cTSUIPanelOptionsNeighborhoodName::OwnVTable()
{
    return &ts2_cTSUIPanelOptionsNeighborhoodName_vftable;
}
inline const void *cTSUIPanelOptionsNeighborhoodName::OwnWinProcVTable()
{
    return &ts2_cTSUIPanelOptionsNeighborhoodName_winproc_vftable;
}
inline const void *cTSUIPanelOptionsNeighborhoodName::OwnMessageVTable()
{
    return &ts2_cTSUIPanelOptionsNeighborhoodName_msg_vftable;
}

// The game's RVAs (src/hook/tables/cTSUIPanelOptionsNeighborhoodName.cpp).
struct cTSUIPanelOptionsNeighborhoodNameAdapters {
    using Self = cTSUIPanelOptionsNeighborhoodName;
    using Window = ifaces::cIGZWin;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall LoadWindow(Self *self);
    static void __fastcall SetUnidentified29(Self *self, void *, bool on);
    static void __fastcall SetUnidentified28(Self *self, void *, bool on);
    static void __fastcall Show(Self *self);
    static void __fastcall Hide(Self *self);
    static bool __fastcall OnButtonClick(Self *self, void *, Window *window, WindowMessage *message);
    static bool __fastcall OnGenMessage5(cRZWinProc4 *face, void *, Window *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(cRZWinProc4 *face, void *, Window *window, WindowMessage *message);
    static bool __fastcall OnCommand(cRZWinProc4 *face, void *, Window *window, WindowMessage *message);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
    static void __fastcall MeasureName(Self *self);
    static void __fastcall UpdateName(Self *self);
    static void __fastcall MoveToPlace(Self *self);
    static void __fastcall ShowChooser(Self *self, void *, bool openLearn, uint32_t kind, uint32_t category);
};
