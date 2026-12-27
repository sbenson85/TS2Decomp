#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cTSWinProcGrid2.h"
#include "ui/cTSWitchReagentThumbnail.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

class cITSWinProcWitchSpellbook;

// cITSWinProcReagentGrid (iid 0x1509e101, 11 slots): the +0x160 face, through which the spellbook uses its grid.
class cITSWinProcReagentGrid : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x1509e101;

    using ReagentList = std::vector<WitchReagentCount *>;

    // Slot 3: the reagents to show, from the first page. The caller keeps them.
    virtual void SetReagents(const ReagentList *reagents) = 0;
    virtual void SetThumbnailScript(uint32_t script) = 0;             // slot 4
    virtual void SetLayout(uint32_t rows, uint32_t columns) = 0;      // slot 5: of a page
    virtual void UnidentifiedSlot6(bool on) = 0;                      // slot 6: 0x44cfb0 keeps it; nothing reads it
    virtual void SetDialog(cITSWinProcWitchSpellbook *dialog) = 0;    // slot 7: counted until the grid is detached; eax-ignored: only 0x71db29 calls it
    virtual void RebuildCells() = 0;                                  // slot 8
    virtual void UpdateLayout() = 0;                                  // slot 9
    virtual cIGZWinProc *AsWinProc() = 0;                             // slot 10
};

// cTSWinProcReagentGrid (0x184 bytes; RVAs 1.18.0.187): the witch spellbook's grid of the reagents a spell takes.
//   +0x000 cTSWinProcGrid2 (the game's vtable 0xdf2f60, 48 slots; +0x08 0xdf3024, +0x0c 0xdf3038)
//   +0x160 cITSWinProcReagentGrid (0xdf304c, 11 slots)
class cTSWinProcReagentGrid : public cTSWinProcGrid2, public cITSWinProcReagentGrid {
public:
    static constexpr uint32_t kSize = 0x184;
    static constexpr uint32_t kOriginalVTable = 0xdf2f60;
    static constexpr uint32_t kOriginalGridVTable = 0xdf3024;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xdf3038;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf304c;

    static constexpr uint32_t kThumbnailScript = 0xfeed0001;
    // The grid's layout flags it goes without.
    static constexpr uint32_t kFlagsOff =
        kFlagAllowHorizontalResizing | kFlagAllowVerticalResizing | kFlagResizeThumbArea;

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnFaceVTable();

    cTSWinProcReagentGrid();                    // 0x71b6a7
    ~cTSWinProcReagentGrid() noexcept override; // 0x71b9a7 (deleting: 0x71bd92)

    // cIGZUnknown (all four faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x71c053
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cTSWinProcGrid
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, folded 0x704a40: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x71d1b6: detached
    uint32_t GetItemCount() override { return static_cast<uint32_t>(mReagents.size()); } // slot 25, folded 0x669e54
    bool PopulateCell(GridCell *cell, uint32_t index) override;                          // slot 27, 0x71c642
    cTSWinProcGridThumbnail *CreateThumbnail() override;                                 // slot 46, 0x71be0c
    virtual uint32_t GetDefaultThumbnailScript() { return kThumbnailScript; } // slot 47, 0x71bede: nothing calls it

    // cITSWinProcReagentGrid; UpdateLayout also cITSWinProcGrid's
    void SetReagents(const ReagentList *reagents) override;       // slot 3, 0x71c622
    void SetThumbnailScript(uint32_t script) override;            // slot 4, 0x71c6c9
    void SetLayout(uint32_t rows, uint32_t columns) override;     // slot 5, folded 0x6d1d29
    void UnidentifiedSlot6(bool on) override { mUnidentified174 = on; } // slot 6, folded 0x44cfb0
    void SetDialog(cITSWinProcWitchSpellbook *dialog) override;   // slot 7, folded 0x607543
    void RebuildCells() override;                                 // slot 8, 0x71c13f
    void UpdateLayout() override { cTSWinProcGrid::UpdateLayout(); } // slot 9, folded 0x660a04
    cIGZWinProc *AsWinProc() override { return static_cast<cRZWinProc4 *>(this); } // slot 10, folded 0x6d070f

    ReagentList mReagents;          // +0x164: the dialog's
    uint32_t mReagentScript = 0;    // +0x170: mThumbnailScriptId once more; not read
    bool mUnidentified174 = false;  // +0x174: unused but for slot 6. DEVIATION(init): unset in 0x71b6a7
    cRZAutoRefCount<cITSWinProcWitchSpellbook> mDialog; // +0x178
    // Sixteen-byte values by number. Nothing fills it; RebuildCells (0x71c13f) clears it.
    struct Unidentified17c {
        uint32_t mWords[4];
    };
    std::map<int32_t, Unidentified17c> mUnidentified17c; // +0x17c
};
static_assert(sizeof(cTSWinProcReagentGrid) == cTSWinProcReagentGrid::kSize, "size");
static_assert(offsetof(cTSWinProcReagentGrid, mReagents) == 0x164, "layout");
static_assert(offsetof(cTSWinProcReagentGrid, mReagentScript) == 0x170, "layout");
static_assert(offsetof(cTSWinProcReagentGrid, mUnidentified174) == 0x174, "layout");
static_assert(offsetof(cTSWinProcReagentGrid, mDialog) == 0x178, "layout");
static_assert(offsetof(cTSWinProcReagentGrid, mUnidentified17c) == 0x17c, "layout");

extern "C" const uint8_t cTSWinProcReagentGrid_Constructor; // 0x71b6a7
extern "C" const uint8_t cTSWinProcReagentGrid_Destructor;  // 0x71b9a7

extern "C" const OwnedVTable ts2_cTSWinProcReagentGrid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcReagentGrid_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcReagentGrid_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcReagentGrid_face_vftable;
inline const void *cTSWinProcReagentGrid::OwnVTable() { return &ts2_cTSWinProcReagentGrid_vftable; }
inline const void *cTSWinProcReagentGrid::OwnGridVTable() { return &ts2_cTSWinProcReagentGrid_grid_vftable; }
inline const void *cTSWinProcReagentGrid::OwnMsgTargetVTable() { return &ts2_cTSWinProcReagentGrid_msgtarget_vftable; }
inline const void *cTSWinProcReagentGrid::OwnFaceVTable() { return &ts2_cTSWinProcReagentGrid_face_vftable; }
