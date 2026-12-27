#pragma once
// cTSUIDialogManager (0x80 bytes; RVAs 1.18.0.187): the UI service that has the dialogs. Most are made when they are first
// asked for and kept; those of the objects' trees are made anew each time.
//
// Faces (RTTI order):
//   +0    cTSUIService (game vtable 0xdece58, 7 slots; mRefCount at +4)
//   +8    cITSUIDialogManager (0xdece78, 26 slots)
//   +0xc  cIGZMessageTarget2 (0xdecee4, 4 slots)
//
// Standalone shape: the factory 0x6c99f6 is hooked and the only code that makes one, so every instance carries our
// compiler-emitted vtables; everything else is reached through it only, and trapped.
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cRZAutoRefCount.h"
#include "misc/ClassesRound4.h" // cTSUIService
#include "rz/MessageIdSet.h"
#include "ui/cITSUIDialogManager.h"

#include <cstddef>
#include <cstdint>

class cIGZMessage2Standard;
class cIGZScriptableControlSet;
class cITSWinProcBulldozeDialog;
class cITSWinProcGraphicsOptionsDialog;
namespace ifaces {
class cIGZWin;
}

class cTSUIDialogManager : public cTSUIService, public cITSUIDialogManager, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x80;
    static constexpr uint32_t kClassId = 0x6c1a728b;
    static constexpr uint32_t kOriginalVTable = 0xdece58;
    static constexpr uint32_t kOriginalManagerVTable = 0xdece78;
    static constexpr uint32_t kOriginalMessageTargetVTable = 0xdecee4;

    // The messages it listens to.
    // a neighbourhood was made or loaded (0xc3026a, 0xc471da); 0x6c97d7 lets go of the lot info dialog
    static constexpr uint32_t kMsgReleaseLotInfo = 0xc5;
    static constexpr uint32_t kMsgMakeABaby = 0xad90f890;             // data 1: a value for that dialog, 1 without
    static constexpr uint32_t kMsgShowScriptedProgress = 0xb1e593e6;  // data 1: the UI script; data 2: whether to pause
    static constexpr uint32_t kMsgHideScriptedProgress = 0xb1e593ed;
    static constexpr uint32_t kMsgSetScriptedProgress = 0xd1e593f4;   // data 1: a control's id; data 2: whether it is shown

    static const void *OwnVTable();
    static const void *OwnManagerVTable();
    static const void *OwnMessageTargetVTable();

    cTSUIDialogManager();                    // 0x6c930f
    ~cTSUIDialogManager() noexcept override; // 0x6c9465 (deleting: slot 6, 0x6c9700)
    cTSUIDialogManager(const cTSUIDialogManager &) = delete;
    cTSUIDialogManager &operator=(const cTSUIDialogManager &) = delete;

    // 0x6c99f6 (cdecl): the COM factory; a new object's +8 face.
    static cITSUIDialogManager *__cdecl Create();

    // cIGZUnknown, of all faces
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x6ca3cd
    uint32_t AddRef() override { return cTSUIService::AddRef(); }
    uint32_t Release() override { return cTSUIService::Release(); }

    // cITSUIService
    bool Init() override;     // slot 3, 0x6ca3ac
    bool Shutdown() override; // slot 4, 0x6ca976

    // cITSUIDialogManager
    void UnidentifiedDialogManager3() override {}
    void ShowGraphicsOptions() override;
    uint32_t ShowBulldozeDialog(const cIGZString *lotName) override;
    void ShowUITool() override;
    uint32_t ShowIntroDialog(bool force) override;
    void AskForName(const cIGZString *title, cIGZString *text) override;
    void AskForText(const cIGZString *title, cIGZString *text, uint32_t maxLength, TextValidator validator) override;
    bool CreateObjectDialog(uint32_t type, uint32_t iid, void **out) override;
    cITSWinProcPlaceLotDialog *GetPlaceLotDialog() override;
    cITSWinProcNameLotDialog *GetNameLotDialog() override;
    cITSWinProcLotInfoDialog *GetLotInfoDialog() override;
    cITSWinProcObjectDesignDialog *GetObjectDesignDialog() override;
    cITSWinProcCollectionDialog *GetCollectionDialog(bool forLots) override;
    cITSWinProcProductSortDialog *GetProductSortDialog() override;
    cITSWinProcCollectionsSortDialog *GetCollectionsSortDialog() override;
    cITSWinProcSelectCollectionDialog *GetSelectCollectionDialog() override;
    cITSWinProcModalProgressDialog *CreateRequestProgressDialog(uint32_t flags) override;
    cITSWinProcModalProgressDialog *CreateResetProgressDialog() override;
    cITSWinProcNeighborhoodCreateNeighborhood *GetCreateNeighborhoodDialog() override;
    cITSWinProcSendSimsToCollege *CreateSendSimsToCollege() override;
    cITSKissingPointsCodesDialog *GetKissingPointsCodesDialog() override;
    cITSScriptedProgressDialog *OpenScriptedProgressDialog(uint32_t scriptId) override;
    cITSScriptedProgressDialog *GetScriptedProgressDialog() override { return mScriptedProgress.Get(); }

    // cIGZMessageTarget2
    bool DoMessage(void *message) override; // slot 3, 0x6c97d7: false for anything but a cIGZMessage2Standard

private:
    static constexpr int kCollectionKinds = 2; // of objects, of lots

    using ControlsRef = cRZAutoRefCount<cIGZScriptableControlSet>;

    void LoadUITool(); // inline in 0x6ca849
    // The parts of DoMessage (0x6c97d7, where they are inline).
    void ReleaseLotInfoDialog();
    static void RunMakeABabyDialog(cIGZMessage2Standard *message);

    MessageIdSet mMessageIds; // +0x10
    // Never set: Shutdown (0x6ca976) and the destructor release it, and none of the class's 27 functions stores to it.
    cRZAutoRefCount<cIGZUnknown> mUnidentified18; // +0x18

    // The dialogs. Beside one whose window comes from a UI script are the controls that the script built.
    cRZAutoRefCount<cITSWinProcGraphicsOptionsDialog> mGraphicsOptions;       // +0x1c
    ControlsRef mGraphicsOptionsControls;                                     // +0x20
    cRZAutoRefCount<ifaces::cIGZWin> mUIToolWindow;                           // +0x24
    ControlsRef mUIToolControls;                                              // +0x28
    cRZAutoRefCount<cITSWinProcBulldozeDialog> mBulldoze;                     // +0x2c
    ControlsRef mBulldozeControls;                                            // +0x30
    cRZAutoRefCount<cITSWinProcPlaceLotDialog> mPlaceLot;                     // +0x34
    ControlsRef mPlaceLotControls;                                            // +0x38
    cRZAutoRefCount<cITSWinProcNameLotDialog> mNameLot;                       // +0x3c
    ControlsRef mNameLotControls;                                             // +0x40
    cRZAutoRefCount<cITSWinProcLotInfoDialog> mLotInfo;                       // +0x44
    ControlsRef mLotInfoControls;                                             // +0x48
    cRZAutoRefCount<cITSWinProcObjectDesignDialog> mObjectDesign;             // +0x4c
    ControlsRef mObjectDesignControls;                                        // +0x50
    cRZAutoRefCount<cITSWinProcCollectionDialog> mCollection[kCollectionKinds]; // +0x54
    ControlsRef mCollectionControls[kCollectionKinds];                        // +0x5c
    cRZAutoRefCount<cITSWinProcProductSortDialog> mProductSort;               // +0x64
    cRZAutoRefCount<cITSWinProcCollectionsSortDialog> mCollectionsSort;       // +0x68
    cRZAutoRefCount<cITSWinProcSelectCollectionDialog> mSelectCollection;     // +0x6c
    ControlsRef mSelectCollectionControls;                                    // +0x70
    cRZAutoRefCount<cITSKissingPointsCodesDialog> mKissingPointsCodes;        // +0x74
    cRZAutoRefCount<cITSScriptedProgressDialog> mScriptedProgress;            // +0x78
    bool mIntroShown = false;                                                 // +0x7c: only ever set

    static void CheckLayout();
};

extern "C" const OwnedVTable ts2_cTSUIDialogManager_vftable;
extern "C" const OwnedVTable ts2_cTSUIDialogManager_manager_vftable;
extern "C" const OwnedVTable ts2_cTSUIDialogManager_msgtarget_vftable;
inline const void *cTSUIDialogManager::OwnVTable() { return &ts2_cTSUIDialogManager_vftable; }
inline const void *cTSUIDialogManager::OwnManagerVTable() { return &ts2_cTSUIDialogManager_manager_vftable; }
inline const void *cTSUIDialogManager::OwnMessageTargetVTable() { return &ts2_cTSUIDialogManager_msgtarget_vftable; }
