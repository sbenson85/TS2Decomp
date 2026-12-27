#pragma once
#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"

#include <cstdint>

struct CollectionItemId;
struct cGZPersistResourceKey;
class cIGZScriptableControlSet;
class cIGZString;
namespace nTSCASCore {
class cITSBinFilter;
class cITSBinInfo;
} // namespace nTSCASCore

// The dialog that asks for one of the player's collections (cTSWinProcSelectCollectionDialog's +0x08 face).
class cITSWinProcSelectCollectionDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x2cb0ca2b;
    static constexpr uint32_t kAllTypes = 0x100; // what the mask is put back to

    // slot 3: makes the dialog's window; the controls are the caller's to keep.
    virtual bool LoadWindow(cIGZScriptableControlSet **controls) = 0;
    // slot 4: false when cancelled. Collections that have the item already can't be picked.
    virtual bool Run(CollectionItemId *item) = 0;
    virtual void SetTypeMask(uint32_t types) = 0;     // slot 5
    virtual void SetShowsHidden(bool shows) = 0;      // slot 6
    virtual cIGZUnknown *GetSelectedCollection() = 0; // slot 7
};

// The dialog that makes a collection or changes one: its name, its picture and, for the lots', which lots it is for.
// cTSWinProcCollectionDialog's +0x160 face.
class cITSWinProcCollectionDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x2cad02c4;

    // slot 3: makes the dialog's window, that for lots or that for objects; the controls are the caller's to keep.
    virtual bool LoadWindow(cIGZScriptableControlSet **controls, bool forLots) = 0;
    virtual void SetCollection(nTSCASCore::cITSBinInfo *collection) = 0; // slot 4: starts with what this one has
    virtual void SetTypeMask(uint32_t types) = 0;                        // slot 5
    virtual bool Run() = 0;                                              // slot 6: false when cancelled
    virtual bool GetName(cIGZString *name) = 0;                          // slot 7
    virtual bool GetIconKey(cGZPersistResourceKey *key) = 0;             // slot 8: false when none was picked
    virtual uint32_t GetTypeMask() = 0;                                  // slot 9
};

// The dialog in which the player orders the collections (cTSWinProcCollectionsSortDialog's +0x50 face).
class cITSWinProcCollectionsSortDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xb1679ac0;

    virtual void Reset() = 0;                                            // slot 3
    virtual void SetFilter(nTSCASCore::cITSBinFilter *filter) = 0;       // slot 4: which collections it lists; counted
    virtual void SelectCollection(const cGZPersistResourceKey *key) = 0; // slot 5
    virtual bool Run() = 0;                                              // slot 6
    virtual bool GetSelectedKey(cGZPersistResourceKey *key) = 0;         // slot 7: false with none selected
};

// The dialog in which the player orders the products of a collection (cTSWinProcProductSortDialog's +0x50 face).
class cITSWinProcProductSortDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xb165c973;

    virtual void SetCollection(cIGZUnknown *info) = 0; // slot 3: a cITSBinInfo, counted; eax-ignored: 0x751e9e drops it
    virtual bool Run() = 0;                            // slot 4
};

// The service that holds the UI's dialogs (cITSUIServiceManager::GetService2).
class cITSUICollectionDialogService : public padslots::PadAfter<cIGZUnknown, 12> {
public:
    virtual cITSWinProcCollectionDialog *GetCollectionDialog(bool forLots) = 0; // slot 15
};
class cITSUISortDialogService : public cITSUICollectionDialogService {
public:
    virtual cITSWinProcProductSortDialog *GetProductSortDialog() = 0;         // slot 16, 0x6ca20b
    virtual cITSWinProcCollectionsSortDialog *GetCollectionsSortDialog() = 0; // slot 17
};
class cITSUIDialogService : public cITSUISortDialogService {
public:
    virtual cITSWinProcSelectCollectionDialog *GetSelectCollectionDialog() = 0; // slot 18
};
