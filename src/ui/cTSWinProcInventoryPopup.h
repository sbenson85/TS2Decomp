#pragma once
#include "game/owned.h"
#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ts/cTSCatalog.h" // ProductRef
#include "ui/cTSWinProcPopup.h"

#include <cstddef>
#include <cstdint>

class cIGZWinText;
class cITSObject;
class cITSObjectSelector;
class cITSProduct;

// cITSWinProcInventoryPopup (iid 0xcf627f36, 6 slots): cTSWinProcInventoryPopup's face at +0x90.
class cITSWinProcInventoryPopup : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xcf627f36;

    virtual cITSWinProcPopup *GetPopup() = 0; // slot 3, folded 0x5d723b: the same object
    // slot 4, 0x784bab: what to describe, by one of the first two; the other is null.
    virtual void SetItem(cITSProduct *product, cITSObject *object, const cIGZString *name,
                         const cIGZString *description) = 0;
    virtual void UnidentifiedSlot5(bool) = 0; // slot 5, folded 0x1f0e90
};

// cTSWinProcInventoryPopup (0x100 bytes; RVAs 1.18.0.187): the callout that describes an item of an inventory: its
// name with what it sells for, its description, who made it, and its picture.
//   +0x00 cTSWinProcPopup (vtable 0xdfd098, 30 slots; +0x08 0xdfd114)
//   +0x90 cITSWinProcInventoryPopup (0xdfd16c, 6 slots)
//
// A real class. Its constructor is hooked, so the game's cTSWinProcInventoryNew (0x6702a0) makes ours as well and
// nothing reaches the game's own tables.
class cTSWinProcInventoryPopup : public cTSWinProcPopup, public cITSWinProcInventoryPopup {
public:
    static constexpr uint32_t kSize = 0x100;
    static constexpr uint32_t kOriginalVTable = 0xdfd098;
    static constexpr uint32_t kOriginalPopupVTable = 0xdfd114;
    static constexpr uint32_t kOriginalInventoryVTable = 0xdfd16c;

    // The windows of the callout's script.
    enum Control : uint32_t {
        kUnusedWindow1 = 0x1000, // always hidden
        kUnusedWindow2 = 0x2000,
        kNameText = 0x3000,
        kDescriptionText = 0x4000,
        kMakerText = 0x5000,
        kPathText = 0x6000,
        kPictureFrame = 0x8000,
        kPicture = 0x8001,
    };

    static const void *OwnVTable();
    static const void *OwnPopupVTable();
    static const void *OwnInventoryVTable();

    explicit cTSWinProcInventoryPopup(uint32_t scriptInstance); // 0x783d64
    ~cTSWinProcInventoryPopup() noexcept override;              // 0x783dfd (deleting: 0x783e97)

    // cIGZUnknown (all three faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x784b58
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, folded 0x660f2d: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x784c87: detached
    uint32_t GetScriptInstance() override { return mScriptInstance; }             // slot 25, folded 0x24bde0
    void OnBeforeShow() override;                                                 // slot 26, 0x783ee5: fills the window
    void OnBeforeHide() override { ForgetItem(); }                                // slot 27, 0x783eb9

    cITSWinProcPopup *GetPopup() override { return this; }
    void SetItem(cITSProduct *product, cITSObject *object, const cIGZString *name,
                 const cIGZString *description) override;
    void UnidentifiedSlot5(bool value) override { mUnidentified9c = value; }

    uint32_t mScriptInstance; // +0x94
    // DEVIATION(init): 0x783d64 leaves it unset; it is read only once the window is attached.
    int32_t mMinHeight = 0;       // +0x98: the script's own height
    bool mUnidentified9c = false; // +0x9c: unused: set by 0x783da6 and slot 5, read by no code of the class
    uint32_t mUnidentifiedA0[4] = {}; // +0xa0: unused: only the constructor 0x783d64 touches them, with 0
    cRZAutoRefCount<cITSObjectSelector> mObjectInfo; // +0xb0: of the object or product, while shown
    ProductRef mProduct;                             // +0xb4
    cRZAutoRefCount<cITSObject> mObject;             // +0xb8
    cRZString mName;                                 // +0xbc
    cRZString mDescription;                          // +0xdc

private:
    ifaces::cIGZWin *Window() const { return static_cast<ifaces::cIGZWin *>(mWindow.mObject); }
    ifaces::cIGZWin *PointerWindow() const { return static_cast<ifaces::cIGZWin *>(mPointerWindow.mObject); }
    cRZAutoRefCount<cIGZWinText> TextControl(uint32_t id) const;
    cITSProduct *Product() const { return As<cITSProduct>(mProduct.Get()); }

    void ForgetItem();
    cITSObjectSelector *FindObjectInfo() const;
    int32_t ShowMaker(cIGZWinText *text, int32_t top);
    int32_t ShowPath(cIGZWinText *text, int32_t top);
    cRZString GetPathText() const;
    void ShowPicture();
    void CenterPictureFrame();
};

static_assert(sizeof(cTSWinProcInventoryPopup) == cTSWinProcInventoryPopup::kSize, "size");
static_assert(offsetof(cTSWinProcInventoryPopup, mScriptInstance) == 0x94, "layout");
static_assert(offsetof(cTSWinProcInventoryPopup, mMinHeight) == 0x98, "layout");
static_assert(offsetof(cTSWinProcInventoryPopup, mObjectInfo) == 0xb0, "layout");
static_assert(offsetof(cTSWinProcInventoryPopup, mObject) == 0xb8, "layout");
static_assert(offsetof(cTSWinProcInventoryPopup, mName) == 0xbc, "layout");
static_assert(offsetof(cTSWinProcInventoryPopup, mDescription) == 0xdc, "layout");

extern "C" const uint8_t cTSWinProcInventoryPopup_Constructor; // 0x783d64
extern "C" const OwnedVTable ts2_cTSWinProcInventoryPopup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcInventoryPopup_popup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcInventoryPopup_inventory_vftable;
inline const void *cTSWinProcInventoryPopup::OwnVTable() { return &ts2_cTSWinProcInventoryPopup_vftable; }
inline const void *cTSWinProcInventoryPopup::OwnPopupVTable() { return &ts2_cTSWinProcInventoryPopup_popup_vftable; }
inline const void *cTSWinProcInventoryPopup::OwnInventoryVTable()
{
    return &ts2_cTSWinProcInventoryPopup_inventory_vftable;
}
