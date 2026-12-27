#pragma once
#include "game/owned.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZWinProc4.h"
#include "ui/cTSWinProcNeighborhoodMainMenu.h" // cITSWinProcNeighborhoodMainMenu

#include <cstddef>
#include <cstdint>
#include <unordered_map>

class cIGZWinText;

// cITSWinProcNeighborhoodName (iid 0xac8d6351): nothing but cIGZUnknown's slots.
class cITSWinProcNeighborhoodName : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xac8d6351;
};

// cTSWinProcNeighborhoodName (0x48 bytes; RVAs 1.18.0.187): the bar with the neighbourhood's name at the top of the
// neighbourhood view, and its buttons: the choosers of the neighbourhoods and of those that belong to this one, the way
// back to the main one, and the dialog of the seasons.
//   +0x00 cRZWinProc4 (the game's vtable 0xdfdd94)
//   +0x08 cITSWinProcNeighborhoodName (0xdfde04, 3 slots)
//   +0x0c cIGZMessageTarget2 (0xdfde14, 4 slots; QueryInterface does not answer it)
class cTSWinProcNeighborhoodName : public cRZWinProc4,
                                   public cITSWinProcNeighborhoodName,
                                   public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x48;
    static constexpr uint32_t kOriginalVTable = 0xdfdd94;
    static constexpr uint32_t kOriginalFaceVTable = 0xdfde04;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xdfde14;

    static constexpr uint32_t kCommandButtonClick = 0x287259f6; // param2 the button

    // The messages it listens to (mMessageIds).
    static constexpr uint32_t kMsgNeighborhoodEntered = 0xba;         // data 4: 1 opens the main chooser
    static constexpr uint32_t kMsgNameChanged = 0xedb60de4;
    static constexpr uint32_t kMsgOpenMainChooser = 0xede66b7f;
    static constexpr uint32_t kMsgScreenSizeChanged = 0x0dab45a0;
    static constexpr uint32_t kMsgGoToNeighborhood = 0xcbea26d7;      // sent: data 1 is 0, the object its record

    // The buttons and the other windows of its script.
    static constexpr uint32_t kFrame = 1;
    static constexpr uint32_t kButtonMain = 2; // each opens a chooser
    static constexpr uint32_t kButtonUniversities = 4;
    static constexpr uint32_t kButtonGoToMain = 5; // back to the main neighbourhood
    static constexpr uint32_t kButtonDowntowns = 6;
    static constexpr uint32_t kButtonVacations = 8;
    static constexpr uint32_t kButtonTemplateFlag = 0x10000000; // the rest of the id is a category of templates
    static constexpr uint32_t kNameTexts[] = {3, 0xb3, 0xa3};   // the name in three sizes, the largest first

    static constexpr uint32_t kSeasonCategory = 7; // opens the season dialog in the place of a chooser

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnMsgTargetVTable();

    cTSWinProcNeighborhoodName();                    // 0x78c7f0
    ~cTSWinProcNeighborhoodName() noexcept override; // 0x78c8b2 (deleting: 0x78c914)
    cTSWinProcNeighborhoodName(const cTSWinProcNeighborhoodName &) = delete;
    cTSWinProcNeighborhoodName &operator=(const cTSWinProcNeighborhoodName &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x78caf2
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x78d1f7
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x78d516
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13 (folded 0x5d6cc9)

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x78d3c4
    // slot 26, 0x78ce89: shows the chooser of the neighbourhoods of this kind and category in the place of the
    // neighbourhood's controls, and brings those back; each chooser is made once.
    virtual void OpenChooser(bool openLearn, uint32_t kind, uint32_t category);

    // cIGZMessageTarget2 (+0x0c)
    bool DoMessage(void *message) override; // slot 3, 0x78c9dd

    void MeasureSpace(); // 0x78c933: how high the name's first text is, and how wide the name can be
    void ShowName();     // 0x78cb3f: the neighbourhood's name, in the largest text it fits in

    // A chooser and what its script made. In the map by the kind, in the high half of the key, and the category.
    struct Chooser {
        cRZAutoRefCount<cITSWinProcNeighborhoodMainMenu> mMenu;
        cRZAutoRefCount<cIGZScriptableControlSet> mControls;
    };

    cRZAutoRefCount<ifaces::cIGZWin> mWindow;       // +0x10
    MessageIdSet mMessageIds;                       // +0x14
    int32_t mMinWidth = 50;                         // +0x1c
    int32_t mMaxWidth = 200;                        // +0x20
    int32_t mMinHeight = 0;                         // +0x24
    std::unordered_map<uint64_t, Chooser> mChoosers; // +0x28

private:
    void ShowGoToMainTooltip();
    void GoToMainNeighborhood();
    cITSWinProcNeighborhoodMainMenu *FindOrMakeChooser(uint32_t kind, uint32_t category);
};
static_assert(sizeof(cTSWinProcNeighborhoodName) == cTSWinProcNeighborhoodName::kSize, "size");
static_assert(sizeof(cTSWinProcNeighborhoodName::Chooser) == 8, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodName, mWindow) == 0x10, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodName, mMessageIds) == 0x14, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodName, mMinWidth) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodName, mChoosers) == 0x28, "layout");

extern "C" const uint8_t cTSWinProcNeighborhoodName_Constructor; // 0x78c7f0
extern "C" const uint8_t cTSWinProcNeighborhoodName_Destructor;  // 0x78c8b2

extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodName_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodName_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodName_msgtarget_vftable;
inline const void *cTSWinProcNeighborhoodName::OwnVTable() { return &ts2_cTSWinProcNeighborhoodName_vftable; }
inline const void *cTSWinProcNeighborhoodName::OwnFaceVTable() { return &ts2_cTSWinProcNeighborhoodName_face_vftable; }
inline const void *cTSWinProcNeighborhoodName::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcNeighborhoodName_msgtarget_vftable;
}

// The game's RVAs (src/hook/tables/cTSWinProcNeighborhoodName.cpp): each runs the member qualified.
struct cTSWinProcNeighborhoodNameAdapters {
    using Self = cTSWinProcNeighborhoodName;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall OpenChooser(Self *self, void *, bool openLearn, uint32_t kind, uint32_t category);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
};
