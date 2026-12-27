#pragma once
#include "game/owned.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cIGZBuffer.h" // cGZPoint
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "rz/cNotificationHelp1.h"
#include "rz/cRZWinProc4.h"
#include "ui/cITSWinProcCASSimChooser.h"

#include <cstddef>
#include <cstdint>
#include <list>

class cITSPerson;
class cTSUIPropertyTable;

// cTSWinProcSimChooser (0x7c bytes, class id 0x0b93f5c6; RVAs are 1.18.0.187): the live mode's column of Sims, standing on
// the control panel: a thumbnail (cTSWinProcSimChooserThumbnail) for each Sim of the household on the lot. The thumbnails
// are strung on a skewer, and there is a second skewer beside the first for the pets and whoever else the player can't
// direct. What doesn't fit on its skewer goes to further columns.
//   +0x00 cRZWinProc4 (game vtable 0xde4a7c, 25 slots)
//   +0x08 cITSWinProcSimChooser (game vtable 0xde4ae4, 12 slots)
class cTSWinProcSimChooser : public cRZWinProc4, public cITSWinProcSimChooser {
public:
    static constexpr uint32_t kSize = 0x7c;
    static constexpr uint32_t kClassId = 0x0b93f5c6;
    static constexpr uint32_t kOriginalVTable = 0xde4a7c;
    static constexpr uint32_t kOriginalFaceVTable = 0xde4ae4;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    // The window message on which the Sims are listed again.
    static constexpr uint32_t kUpdateMessage = 0xed7f9ece;

    enum Row { kFamily = 0, kOthers = 1, kRowCount = 2 }; // the skewers

    // The window's parts, its children 0xa001 to 0xa007 (the names are ours, from how ArrangePanels stacks them): on the
    // base stand the family's skewer with its tip, and the foot of the others' skewer with that one and its tip.
    enum Panel {
        kFamilyTip = 0,
        kFamilySkewer = 1,
        kUnidentifiedPanel2 = 2, // UNKNOWN: only its height counts, against the room for the family's skewer (0x62fa45)
        kBase = 3,
        kOthersFoot = 4,
        kOthersTip = 5,
        kOthersSkewer = 6,
        kPanelCount = 7,
    };

    // The window of a Sim, and the procedure in it.
    struct Cell {
        cRZAutoRefCount<cIGZScriptableControlSet> mControls;       // +0x0
        cRZAutoRefCount<cITSWinProcSimChooserThumbnail> mThumbnail; // +0x4
    };
    using CellList = std::list<Cell>;
    using PersonList = std::list<cRZAutoRefCount<cITSPerson>>;

    cTSWinProcSimChooser();                    // 0x62f450
    ~cTSWinProcSimChooser() noexcept override; // 0x62f60a (deleting destructor 0x62f7b4)
    cTSWinProcSimChooser(const cTSWinProcSimChooser &) = delete;
    cTSWinProcSimChooser &operator=(const cTSWinProcSimChooser &) = delete;

    static cITSWinProcSimChooser *__cdecl Create(); // 0x62f9bc: the class factory; not counted

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x62fc70
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x62f94e
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x6318e0
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x631d9e

    // cITSWinProcSimChooser (+0x08)
    bool HasOthers() override;                                             // slot 3, 0x62fc50: whether kOthers has any
    void Show() override;                                                  // slot 4, 0x6300de
    void Hide() override;                                                  // slot 5, 0x62fc60
    void Layout() override;                                                // slot 6, 0x62fdeb
    void Update() override;                                                // slot 7, 0x62fd11
    void SetAnchor(ifaces::cIGZWin *anchor) override { mAnchor = anchor; } // slot 8 (folded 0x142080; eax-ignored: the member's address)
    bool AttachTo(ifaces::cIGZWin *parent) override;                       // slot 9, 0x62f7f5
    bool Detach() override;                                                // slot 10, 0x62f823
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); }        // slot 11 (folded 0x1e0950)

    // What Update does, first for the Sims and then for the layout.
    bool ListSims(PersonList &family, PersonList &others) const;          // 0x62fb0f; false without a lot's household
    int32_t CountCells(int32_t row) const;                                // 0x62fafb: 0 for a row there isn't
    void SetCellCount(int32_t row, uint32_t count);                       // 0x62fe17
    uint32_t GetCellScript(int32_t row) const;                            // 0x62fc3b
    void ShowSims(const PersonList &persons, const CellList &cells) const; // 0x63181b
    void Arrange();                                                       // 0x631389
    void ArrangePanels();                                                 // 0x6301d5
    int32_t GetSkewerHeight(int32_t row);                                 // 0x62fa45: what the cells need or have room for
    void ShowPanel(uint32_t panel, bool shown);                           // 0x6300f0
    void PlaceCells(int32_t row, cGZPoint &overflow);                     // 0x6316fe
    void NextOverflowPlace(cGZPoint &place);                              // 0x6315a0: the first one for a negative x

    // 0x744a9d: the number under `key`; false, and `value` as it was, without the key.
    static bool ReadProperty(const cTSUIPropertyTable &properties, const char *key, int32_t &value);

    nRZSTD::cNotificationHelp1 mWindowMessages; // +0x0c: listens to nothing
    CellList mCells[kRowCount];                 // +0x18: from the bottom
    int32_t mBottomMargin[kRowCount] = {2, 2};  // +0x28: of a skewer, below its cells
    int32_t mTopMargin[kRowCount] = {0, 0};     // +0x30
    int32_t mCeiling[kRowCount] = {100, 100};   // +0x38: how much a skewer leaves free of the parent above it
    int32_t mOverflowCeiling = 100;             // +0x40: the same for the further columns
    int32_t mCellLeft = 1;                      // +0x44: in its skewer
    int32_t mCellSpacing = 1;                   // +0x48
    int32_t mCellWidth = -1;                    // +0x4c: not known before there is a cell
    int32_t mCellHeight = -1;                   // +0x50
    int32_t mActionQueueGutter = 0;             // +0x54: between the family and the queue of interactions
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;   // +0x58
    cRZAutoRefCount<ifaces::cIGZWin> mAnchor;   // +0x5c
    cRZAutoRefCount<ifaces::cIGZWin> mPanels[kPanelCount]; // +0x60

private:
    void AddCell(int32_t row);
};

static_assert(sizeof(cTSWinProcSimChooser) == cTSWinProcSimChooser::kSize, "size");
static_assert(sizeof(cTSWinProcSimChooser::Cell) == 8, "layout");
static_assert(offsetof(cTSWinProcSimChooser, mWindowMessages) == 0x0c && offsetof(cTSWinProcSimChooser, mCells) == 0x18 &&
                  offsetof(cTSWinProcSimChooser, mBottomMargin) == 0x28 &&
                  offsetof(cTSWinProcSimChooser, mTopMargin) == 0x30 && offsetof(cTSWinProcSimChooser, mCeiling) == 0x38 &&
                  offsetof(cTSWinProcSimChooser, mOverflowCeiling) == 0x40 &&
                  offsetof(cTSWinProcSimChooser, mCellLeft) == 0x44 &&
                  offsetof(cTSWinProcSimChooser, mCellSpacing) == 0x48 &&
                  offsetof(cTSWinProcSimChooser, mCellWidth) == 0x4c &&
                  offsetof(cTSWinProcSimChooser, mCellHeight) == 0x50 &&
                  offsetof(cTSWinProcSimChooser, mActionQueueGutter) == 0x54 &&
                  offsetof(cTSWinProcSimChooser, mWindow) == 0x58 && offsetof(cTSWinProcSimChooser, mAnchor) == 0x5c &&
                  offsetof(cTSWinProcSimChooser, mPanels) == 0x60,
              "layout");

extern "C" const uint8_t cTSWinProcSimChooser_Constructor; // 0x62f450
extern "C" const uint8_t cTSWinProcSimChooser_Destructor;  // 0x62f60a
extern "C" const OwnedVTable ts2_cTSWinProcSimChooser_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSimChooser_face_vftable;
inline const void *cTSWinProcSimChooser::OwnVTable() { return &ts2_cTSWinProcSimChooser_vftable; }
inline const void *cTSWinProcSimChooser::OwnFaceVTable() { return &ts2_cTSWinProcSimChooser_face_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcSimChooser.cpp).
struct cTSWinProcSimChooserAdapters {
    using Self = cTSWinProcSimChooser;
    using Face = cITSWinProcSimChooser;
    using Window = ifaces::cIGZWin;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static bool __fastcall DoWinProcMessage(Self *self, void *, Window *window, WindowMessage *message);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message);
    static bool __fastcall HasOthers(Face *face);
    static void __fastcall Show(Face *face);
    static void __fastcall Hide(Face *face);
    static void __fastcall Layout(Face *face);
    static void __fastcall Update(Face *face);
    static bool __fastcall AttachTo(Face *face, void *, Window *parent);
    static bool __fastcall Detach(Face *face);
    static bool __fastcall ListSims(Self *self, void *, Self::PersonList *family, Self::PersonList *others);
    static int32_t __fastcall CountCells(Self *self, void *, int32_t row);
    static void __fastcall SetCellCount(Self *self, void *, int32_t row, uint32_t count);
    static uint32_t __fastcall GetCellScript(Self *self, void *, int32_t row);
    static void __fastcall ShowSims(Self *self, void *, Self::PersonList *persons, Self::CellList *cells);
    static void __fastcall Arrange(Self *self);
    static void __fastcall ArrangePanels(Self *self);
    static int32_t __fastcall GetSkewerHeight(Self *self, void *, int32_t row);
    static void __fastcall ShowPanel(Self *self, void *, uint32_t panel, bool shown);
    static void __fastcall PlaceCells(Self *self, void *, int32_t row, cGZPoint *overflow);
    static void __fastcall NextOverflowPlace(Self *self, void *, cGZPoint *place);
    static bool __fastcall ReadProperty(cTSUIPropertyTable *properties, void *, const char *key, int32_t *value);
};
