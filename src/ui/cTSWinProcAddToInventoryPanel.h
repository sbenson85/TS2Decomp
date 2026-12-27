#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"

#include <cstddef>
#include <cstdint>

class cIGZString;
class cIGZWin;
class cIGZWinBitmap;
class cITSObject;

// cTSWinProcAddToInventoryPanel (0x34 bytes; the game's vtable 0xde71cc; RVAs 1.18.0.187): what the rewards panel shows in
// place of a Sim's inventory while the player holds an object: its picture, and a button that puts it away.
class cTSWinProcAddToInventoryPanel : public cRZWinProc4 {
public:
    static constexpr uint32_t kSize = 0x34;
    static constexpr uint32_t kOriginalVTable = 0xde71cc;

    enum Control : uint32_t {
        kAddButton = 0x16001000,
        kText = 0x16001001, // its caption in the script is the format of the object's name
        kPicture = 0x16001002,
        kNoObjectText = 0x16001003,
    };

    // To the parent window: the object (parameter 2) goes into the inventory.
    static constexpr uint32_t kCommandAddObject = 0x2f726bad;

    static const void *OwnVTable();

    cTSWinProcAddToInventoryPanel();                    // 0x6676ea
    ~cTSWinProcAddToInventoryPanel() noexcept override; // 0x667d3e (deleting: 0x6682ad)
    cTSWinProcAddToInventoryPanel(const cTSWinProcAddToInventoryPanel &) = delete;
    cTSWinProcAddToInventoryPanel &operator=(const cTSWinProcAddToInventoryPanel &) = delete;

    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x66ecf6: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x66fcbf: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13 (folded 0x5d6cc9)

    virtual bool OnButton(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x66f4dc
    virtual void UnidentifiedSlot26() {}                                    // slot 26 (folded 0x140fe0)
    // slot 27, 0x66e523: the object, or that there is none. Always answers false.
    virtual bool ShowObject(cITSObject *object, const cIGZString *unused);

    cRZAutoRefCount<cIGZWin> mWindow;        // +0x8
    cRZAutoRefCount<cIGZWinBitmap> mPicture; // +0xc
    int16_t mObjectId = 0;                   // +0x10
    cRZString mTextFormat;                   // +0x14

private:
    void ShowPicture(cITSObject *object);
    void ShowText(cITSObject *object);
};
static_assert(sizeof(cTSWinProcAddToInventoryPanel) == cTSWinProcAddToInventoryPanel::kSize, "size");
static_assert(offsetof(cTSWinProcAddToInventoryPanel, mWindow) == 0x8, "layout");
static_assert(offsetof(cTSWinProcAddToInventoryPanel, mPicture) == 0xc, "layout");
static_assert(offsetof(cTSWinProcAddToInventoryPanel, mObjectId) == 0x10, "layout");
static_assert(offsetof(cTSWinProcAddToInventoryPanel, mTextFormat) == 0x14, "layout");

extern "C" const uint8_t cTSWinProcAddToInventoryPanel_Constructor; // 0x6676ea
extern "C" const uint8_t cTSWinProcAddToInventoryPanel_Destructor;  // 0x667d3e
extern "C" const OwnedVTable ts2_cTSWinProcAddToInventoryPanel_vftable;
inline const void *cTSWinProcAddToInventoryPanel::OwnVTable() { return &ts2_cTSWinProcAddToInventoryPanel_vftable; }

// The game's slot RVAs (src/hook/tables/cTSWinProcPanelsRewardsWantsMotives.cpp).
struct cTSWinProcAddToInventoryPanelAdapters {
    using Self = cTSWinProcAddToInventoryPanel;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnButton(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall ShowObject(Self *self, void *, cITSObject *object, const cIGZString *unused);
};
