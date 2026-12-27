#pragma once
#include "ui/cTSWinProcNeighborsPhoneBookGrid.h"
#include "ui/cTSWinProcPhoneBookDialog.h"

// cITSWinProcPhoneBookNeighbors (iid 0x8c16ca0f, 4 slots): the class's own face at +0x124.
class cITSWinProcPhoneBookNeighbors : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x8c16ca0f;

    virtual cITSWinProcPhoneBookDialog *AsPhoneBookDialog() = 0; // slot 3
};

// cTSWinProcPhoneBookNeighbors (0x138 bytes; RVAs 1.18.0.187): the phone book from which the player picks one Sim to call.
// The Sims are shown as a list or as a grid of portraits, in one of three orders. Accepting leaves the picked Sim's
// neighbour id in the stack object's first id list.
//   +0x000 cTSWinProcPhoneBookDialog (vtables 0xdee458, 0xdee4f4, 0xdee508)
//   +0x124 cITSWinProcPhoneBookNeighbors (0xdee540, 4 slots)
class cTSWinProcPhoneBookNeighbors : public cTSWinProcPhoneBookDialog, public cITSWinProcPhoneBookNeighbors {
public:
    static constexpr uint32_t kSize = 0x138;
    static constexpr uint32_t kOriginalVTable = 0xdee458;
    static constexpr uint32_t kOriginalFaceVTable = 0xdee4f4;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdee508;
    static constexpr uint32_t kOriginalNeighborsVTable = 0xdee540;

    static constexpr uint32_t kDialogScript = 0x8c159244;
    static constexpr uint32_t kGridRows = 4;
    static constexpr uint32_t kGridColumns = 7;

    enum Control : uint32_t {
        kSortByNameButton = 0x1000,
        kSortByRelationshipButton = 0x2000,
        kGridButton = 0x3000,
        kListButton = 0x4000,
        kPortraitFrame = 0x5000,
        kPortraitMask = 0x5001,
        kPortraitPicture = 0x5002,
        kNameText = 0x6000,
        kLotText = 0x7000,
        kListFrame = 0x8000,
        kList = 0x8001,
        kGrid = 0x9000,
        kTitleText = 0xa000,
        kSortBySortValueButton = 0xb000,
    };

    // How the Sims are shown: the three orders in the list, then the same three in the grid.
    enum Mode : uint32_t {
        kListByRelationship = 1,
        kListByName = 2,
        kListBySortValue = 3,
        kGridByRelationship = 4,
        kGridByName = 5,
        kGridBySortValue = 6,
    };

    // The dialog's own texts (kTextTable).
    enum Text : uint16_t {
        kTitleFormatText = 10, // the picked Sim's name
        kNameFormatText = 16,  // the picked Sim's name
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnObjectDialogVTable();
    static const void *OwnNeighborsVTable();

    cTSWinProcPhoneBookNeighbors();                    // 0x6dfd24
    ~cTSWinProcPhoneBookNeighbors() noexcept override; // 0x6dfe61 (deleting: 0x6dff0f)

    // 0x6e003f (__cdecl, class 0x8c16ca13): a new dialog's +0x124 face.
    static cITSWinProcPhoneBookNeighbors *__cdecl Create();

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6e02fa
    uint32_t AddRef() override { return cTSWinProcPhoneBookDialog::AddRef(); }
    uint32_t Release() override { return cTSWinProcPhoneBookDialog::Release(); }

    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x6e11a8
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x6e15e9
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x6e14f2
    bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 25, 0x6e1313
    bool AcceptChoice() override;                                                 // slot 26, 0x6e0148
    bool OnBeforeModal() override;                                                // slot 28, 0x6e019f

    cITSWinProcPhoneBookDialog *AsPhoneBookDialog() override { return this; } // folded 0x6df598

    static bool __stdcall IsListMode(uint32_t mode);       // 0x6e013a
    static uint32_t __stdcall ToListMode(uint32_t mode);   // 0x6e10b0: the same order in the list
    static uint32_t __stdcall ToGridMode(uint32_t mode);   // 0x6e10c0: the same order in the grid
    uint32_t GetSelectedNeighborId();                      // 0x6e00b6: 0 without a picked Sim
    void SelectEntry(uint32_t personDataId);               // 0x6e0afa: shows the Sim's name, home and portrait
    void SetMode(uint32_t mode);                           // 0x6e068d: sorts the Sims and fills the list or the grid

    uint32_t mMode = kGridByName;                                  // +0x128
    // DEVIATION(init): 0x6dfd24 leaves mSelectedId unset.
    uint32_t mSelectedId = 0;                                      // +0x12c: a person data id
    cRZAutoRefCount<cITSWinListBox> mList;                         // +0x130: the row keys are person data ids
    cRZAutoRefCount<cITSWinProcNeighborsPhoneBookGrid> mGrid;      // +0x134

private:
    void FillList();
    void ShowPortrait(ifaces::cIGZWin *frame, uint32_t personDataId);
};

static_assert(sizeof(cTSWinProcPhoneBookNeighbors) == cTSWinProcPhoneBookNeighbors::kSize, "size");
static_assert(offsetof(cTSWinProcPhoneBookNeighbors, mMode) == 0x128, "layout");
static_assert(offsetof(cTSWinProcPhoneBookNeighbors, mGrid) == 0x134, "layout");

extern "C" const uint8_t cTSWinProcPhoneBookNeighbors_Constructor; // 0x6dfd24
extern "C" const uint8_t cTSWinProcPhoneBookNeighbors_Destructor;  // 0x6dfe61

extern "C" const OwnedVTable ts2_cTSWinProcPhoneBookNeighbors_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPhoneBookNeighbors_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPhoneBookNeighbors_object_dialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPhoneBookNeighbors_neighbors_vftable;
inline const void *cTSWinProcPhoneBookNeighbors::OwnVTable() { return &ts2_cTSWinProcPhoneBookNeighbors_vftable; }
inline const void *cTSWinProcPhoneBookNeighbors::OwnFaceVTable()
{
    return &ts2_cTSWinProcPhoneBookNeighbors_face_vftable;
}
inline const void *cTSWinProcPhoneBookNeighbors::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcPhoneBookNeighbors_object_dialog_vftable;
}
inline const void *cTSWinProcPhoneBookNeighbors::OwnNeighborsVTable()
{
    return &ts2_cTSWinProcPhoneBookNeighbors_neighbors_vftable;
}

// The game's RVAs (src/hook/tables/cTSWinProcPhoneBookDialog.cpp).
struct cTSWinProcPhoneBookNeighborsAdapters {
    using Self = cTSWinProcPhoneBookNeighbors;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall AcceptChoice(Self *self);
    static bool __fastcall OnBeforeModal(Self *self);
};
