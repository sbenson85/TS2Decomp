#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ui/cTSUISkillsCtrl.h"
#include "ui/cTSWinProcBadgeGrid.h"
#include "ui/cTSWinProcNeighborGrid.h"

#include <cstddef>
#include <cstdint>

class cIGZWinGen;
class cITSBusinessInfo;
class cITSNeighbor;

// cTSWinProcEmployeeGrid (0x198 bytes; RVAs 1.18.0.187): the employees of a business; one of them is selected.
//   +0x000 cTSWinProcNeighborGrid (vtables 0xdef71c, +0x08 0xdef7ec, +0x0c 0xdef800, +0x160 0xdef814)
class cTSWinProcEmployeeGrid : public cTSWinProcNeighborGrid {
public:
    static constexpr uint32_t kSize = 0x198;
    static constexpr uint32_t kOriginalVTable = 0xdef71c;
    static constexpr uint32_t kOriginalGridVTable = 0xdef7ec;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xdef800;
    static constexpr uint32_t kOriginalFilterVTable = 0xdef814;

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnFilterVTable();

    cTSWinProcEmployeeGrid();                    // 0x6f0c8b
    ~cTSWinProcEmployeeGrid() noexcept override; // folded 0x6f0fce (deleting: 0x6f13db)

    // cTSWinProcGrid
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x6f4dd4: detached
    bool PopulateCell(GridCell *cell, uint32_t index) override;                   // slot 27, 0x6f3423
    bool CreateCell(ifaces::cIGZWin *parent, GridCell *cell) override;            // slot 28, 0x6f1f97

    // cTSWinProcNeighborGrid
    void SetNeighbors(const BusinessPersonIdVector &neighborIds) override; // slot 47, 0x6f3dac
    // slot 49, 0x6f2c23: selects the employee; the parent window is told when it is another one than before.
    void OnNeighborClick(const WindowMessage *message) override;

    cITSNeighbor *GetSelected() const { return mSelected.Get(); } // folded 0x6f27ab
    void SelectFirst();                                           // 0x6f32d6
    void DeselectCells();                                         // 0x6f3d8e

    // The one whose thumbnail is down.
    cRZAutoRefCount<cITSNeighbor> mSelected; // +0x190

private:
    int32_t GetSelectedId() const;
};
static_assert(sizeof(cTSWinProcEmployeeGrid) == cTSWinProcEmployeeGrid::kSize, "size");
static_assert(offsetof(cTSWinProcEmployeeGrid, mSelected) == 0x190, "layout");

// cTSWinProcEmployeePanel (0xc8 bytes, vtable 0xdef828, 25 slots; RVAs 1.18.0.187): the employees' page of a business's
// window: their grid, and what there is to know of the selected one on three tabs.
class cTSWinProcEmployeePanel : public cRZWinProc4 {
public:
    static constexpr uint32_t kSize = 0xc8;
    static constexpr uint32_t kOriginalVTable = 0xdef828;

    static constexpr int32_t kCommandButtonClick = 0x287259f6;

    enum Tab : int32_t { kInfoTab = 0, kSkillsTab = 1, kBadgesTab = 2 };
    enum Control : uint32_t {
        kNameText = 0xff0000a1,
        kWageText = 0xff0000a2,
        kJobText = 0xff0000a3,
        kStatusText = 0xff0000a5,
        kNoBadgesText = 0x1009,
        kGridHost = 0xacad,
        kNoEmployeesText = 0x709c6919,
        kInfoButton = 0x506e0939,
        kSkillsButton = 0x506e0940,
        kBadgesButton = 0x506e0941,
        kInfoPage = 0x309c5ad6,
        kSkillsPage = 0x4bdeff00, // with a skill's number, its bar
        kBadgesPage = 0xae,       // and the badges' grid
    };

    static const void *OwnVTable();

    cTSWinProcEmployeePanel();                    // 0x6f0cd5
    ~cTSWinProcEmployeePanel() noexcept override; // 0x6f1075 (deleting: 0x6f143e)

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x6f4862: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x6f4df7: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x6f4c17

    // 0x6f2931: makes the panel the window's procedure and fills it; false when a grid's place is missing.
    bool Attach(cIGZWinGen *window, cITSBusinessInfo *business, int32_t lotNumber);
    void SetEmployees(const BusinessPersonIdVector &neighborIds); // 0x6f3e2f
    cITSNeighbor *GetSelected() const;                          // 0x6f27b2

    void Update();              // 0x6f3f9f: all that depends on the selected employee
    void UpdateTexts();         // 0x6f3fbd
    void UpdateSkills();        // 0x6f41a5
    void UpdateBadges();        // 0x6f3e63
    void UpdateTabs();          // 0x6f43e9
    void SetTab(int32_t tab);   // 0x6f2c0a
    bool OnTabButton(uint32_t id); // 0x6f2bdd: false for another button

    cRZString GetNameText() const;   // 0x6f289f: the selected employee's name, or what the script shows without one
    cRZString GetStatusText() const; // 0x6f27c0: how the selected employee likes the job; empty without one

    int32_t mTab = kInfoTab;                       // +0x08
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;      // +0x0c
    cRZAutoRefCount<cTSWinProcEmployeeGrid> mGrid; // +0x10
    cTSUISkillsCtrl mSkills;                       // +0x14
    cRZAutoRefCount<cITSWinProcBadgeGrid> mBadges; // +0x40
    // The texts the script gives, those but the first with a place for what is shown in it.
    cRZString mNoNameText;                         // +0x44
    cRZString mWageFormat;                         // +0x64
    cRZString mStatusFormat;                       // +0x84
    cRZString mNoBadgesFormat;                     // +0xa4
    cITSBusinessInfo *mBusiness = nullptr;         // +0xc4: not counted
};
static_assert(sizeof(cTSWinProcEmployeePanel) == cTSWinProcEmployeePanel::kSize, "size");
static_assert(offsetof(cTSWinProcEmployeePanel, mSkills) == 0x14, "layout");
static_assert(offsetof(cTSWinProcEmployeePanel, mBadges) == 0x40, "layout");
static_assert(offsetof(cTSWinProcEmployeePanel, mNoBadgesFormat) == 0xa4, "layout");

extern "C" const uint8_t cTSWinProcEmployeeGrid_Constructor;  // 0x6f0c8b
extern "C" const uint8_t cTSWinProcEmployeePanel_Constructor; // 0x6f0cd5
extern "C" const uint8_t cTSWinProcEmployeePanel_Destructor;  // 0x6f1075
extern "C" const OwnedVTable ts2_cTSWinProcEmployeeGrid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcEmployeeGrid_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcEmployeeGrid_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcEmployeeGrid_filter_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcEmployeePanel_vftable;
inline const void *cTSWinProcEmployeeGrid::OwnVTable() { return &ts2_cTSWinProcEmployeeGrid_vftable; }
inline const void *cTSWinProcEmployeeGrid::OwnGridVTable() { return &ts2_cTSWinProcEmployeeGrid_grid_vftable; }
inline const void *cTSWinProcEmployeeGrid::OwnMsgTargetVTable() { return &ts2_cTSWinProcEmployeeGrid_msgtarget_vftable; }
inline const void *cTSWinProcEmployeeGrid::OwnFilterVTable() { return &ts2_cTSWinProcEmployeeGrid_filter_vftable; }
inline const void *cTSWinProcEmployeePanel::OwnVTable() { return &ts2_cTSWinProcEmployeePanel_vftable; }
