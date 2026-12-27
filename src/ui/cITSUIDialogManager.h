#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZString;
class cITSKissingPointsCodesDialog;
class cITSScriptedProgressDialog;
class cITSWinProcCollectionDialog;
class cITSWinProcCollectionsSortDialog;
class cITSWinProcLotInfoDialog;
class cITSWinProcModalProgressDialog;
class cITSWinProcNameLotDialog;
class cITSWinProcNeighborhoodCreateNeighborhood;
class cITSWinProcObjectDesignDialog;
class cITSWinProcPlaceLotDialog;
class cITSWinProcProductSortDialog;
class cITSWinProcSelectCollectionDialog;
class cITSWinProcSendSimsToCollege;

// cITSUIDialogManager (iid 0x8c1a728f, 26 slots at +8 of cTSUIDialogManager, game vtable 0xdece78; RVAs 1.18.0.187): the
// UI's dialogs, for the code that shows them (cITSUIServiceManager::GetService2). A Get function answers the manager's own
// dialog, made when it is first asked for and not counted for the caller; a Create function answers a new one each time.
class cITSUIDialogManager : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x8c1a728f;

    // Whether a dialog's text will do; its button is enabled only then.
    using TextValidator = bool(__cdecl *)(const cIGZString *text);

    // The answers of ShowIntroDialog, which are cITSTutorialManager::ChooseTutorial's.
    enum IntroResult : uint32_t {
        kIntroGoBack = 1, // from the list of tutorials: the intro dialog is shown again
        kIntroDone = 2,   // also when it is not shown
    };

    // Slot 3 does nothing.
    virtual void UnidentifiedDialogManager3() = 0;                               // slot 3, folded 0x140fe0

    // ---- Shown at once ----
    virtual void ShowGraphicsOptions() = 0;                                      // slot 4, 0x6ca4c0
    virtual uint32_t ShowBulldozeDialog(const cIGZString *lotName) = 0;          // slot 5, 0x6ca431: what it was closed with
    virtual void ShowUITool() = 0;                                               // slot 6, 0x6ca849
    // The welcome dialog, which offers the tutorials. Unless `force`, only while the player wants to see it.
    virtual uint32_t ShowIntroDialog(bool force) = 0;                            // slot 7, 0x6ca6f8
    // Ask for a line of text. `text` is what the dialog starts with, and gets what was typed.
    virtual void AskForName(const cIGZString *title, cIGZString *text) = 0;      // slot 8, 0x6ca546: a short one, not empty
    virtual void AskForText(const cIGZString *title, cIGZString *text, uint32_t maxLength,
                            TextValidator validator) = 0;                        // slot 9, 0x6ca55d: null takes any but an empty one

    // ---- The dialogs ----
    // The dialog an object's tree asks for: a new one, counted for the caller.
    virtual bool CreateObjectDialog(uint32_t type, uint32_t iid, void **out) = 0; // slot 10, 0x6c9e36
    virtual cITSWinProcPlaceLotDialog *GetPlaceLotDialog() = 0;                  // slot 11, 0x6ca18e
    virtual cITSWinProcNameLotDialog *GetNameLotDialog() = 0;                    // slot 12, 0x6c9d3c
    virtual cITSWinProcLotInfoDialog *GetLotInfoDialog() = 0;                    // slot 13, 0x6c9cbc
    virtual cITSWinProcObjectDesignDialog *GetObjectDesignDialog() = 0;          // slot 14, 0x6c9db9
    virtual cITSWinProcCollectionDialog *GetCollectionDialog(bool forLots) = 0;  // slot 15, 0x6c9aad
    virtual cITSWinProcProductSortDialog *GetProductSortDialog() = 0;            // slot 16, 0x6ca20b
    virtual cITSWinProcCollectionsSortDialog *GetCollectionsSortDialog() = 0;    // slot 17, 0x6c9b45
    virtual cITSWinProcSelectCollectionDialog *GetSelectCollectionDialog() = 0;  // slot 18, 0x6ca2e9
    virtual cITSWinProcModalProgressDialog *CreateRequestProgressDialog(uint32_t flags) = 0; // slot 19, 0x6c9a3c
    virtual cITSWinProcModalProgressDialog *CreateResetProgressDialog() = 0;     // slot 20, 0x6ca291
    virtual cITSWinProcNeighborhoodCreateNeighborhood *GetCreateNeighborhoodDialog() = 0; // slot 21, 0x6c9bcb: a new one
    virtual cITSWinProcSendSimsToCollege *CreateSendSimsToCollege() = 0;         // slot 22, 0x6ca366: not counted
    virtual cITSKissingPointsCodesDialog *GetKissingPointsCodesDialog() = 0;     // slot 23, 0x6c9c0b

    // ---- The progress dialog that scripts show ----
    // The one of UI script `scriptId`. Null while that of another script is shown, or without the script.
    virtual cITSScriptedProgressDialog *OpenScriptedProgressDialog(uint32_t scriptId) = 0; // slot 24, 0x6c9722
    virtual cITSScriptedProgressDialog *GetScriptedProgressDialog() = 0;         // slot 25, folded 0x1d3db0: null without one
};
