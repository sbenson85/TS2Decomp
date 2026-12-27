#pragma once
#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectDefTable.h"
#include "ts/cTSInventory.h"

#include <cstddef>
#include <cstdint>
#include <map>

class cITSPerson;

// Which tokens of an inventory the food dialogs list (RVAs 1.18.0.187; anonymous-namespace classes in the original). A
// token counts only when the Sim owns it: token flag 1 set, 2 and 4 clear. The table of the objects' definitions leads
// from its guid to what is known of its object.

// cTSWinProcFridgeStorageDialog: fresh food.
class cTSFridgeTokenFilter : public cITSInventoryTokenFilter {
public:
    explicit cTSFridgeTokenFilter(ifaces::GscObjectDefTable *definitions) : mDefinitions(definitions) {}
    bool Accept(cITSInventoryToken *token) override; // 0x6fd791

private:
    ifaces::GscObjectDefTable *mDefinitions; // +4
};

// cTSWinProcJuicerDialog, filling the juicer: fresh food the lot's inventory does not count, and what only the juicer takes.
class cTSJuicerTokenFilter : public cITSInventoryTokenFilter {
public:
    explicit cTSJuicerTokenFilter(ifaces::GscObjectDefTable *definitions) : mDefinitions(definitions) {}
    bool Accept(cITSInventoryToken *token) override; // 0x700698

private:
    ifaces::GscObjectDefTable *mDefinitions; // +4
};

// cTSWinProcJuicerDialog, emptying the juicer: nothing, as the list then fills with what is taken out.
class cTSJuicerRemoveAllTokenFilter : public cITSInventoryTokenFilter {
public:
    bool Accept(cITSInventoryToken *) override { return false; } // folded 0x18a7a0
};

// cTSWinProcGrabLeftoverDialog: every single object with a definition.
class cTSLeftoverTokenFilter : public cITSInventoryTokenFilter {
public:
    explicit cTSLeftoverTokenFilter(ifaces::GscObjectDefTable *definitions) : mDefinitions(definitions) {}
    bool Accept(cITSInventoryToken *token) override; // 0x700c64

private:
    cRZAutoRefCount<ifaces::GscObjectDefTable> mDefinitions; // +4
};

// cTSWinProcFoodJudgingTableDialog: of each kind of dish the Sim carries, the best one.
class cTSFoodJudgingTokenFilter : public cITSInventoryTokenFilter {
public:
    // 0x714d62: puts each plate of the Sim's inventory on the lot for a moment to look at the food on it.
    explicit cTSFoodJudgingTokenFilter(cITSPerson *person);
    ~cTSFoodJudgingTokenFilter(); // 0x715009

    // 0x7150cf: each of the best dishes once.
    bool Accept(cITSInventoryToken *token) override;

private:
    struct Dish {
        int16_t mQuality;
        cITSInventoryToken *mToken;
    };

    void Look(cITSPerson *person, cITSInventoryToken *plate);

    cRZAutoRefCount<ifaces::GscObjectDefTable> mDefinitions; // +4: not used
    std::map<int32_t, Dish> mBest;                           // +8: by the food's guid
    std::map<cITSInventoryToken *, bool> mPending;           // +0x10: the best dishes that were not asked for yet
};
static_assert(sizeof(cTSFridgeTokenFilter) == 8 && sizeof(cTSJuicerTokenFilter) == 8 && sizeof(cTSLeftoverTokenFilter) == 8,
              "size");
static_assert(sizeof(cTSFoodJudgingTokenFilter) == 0x18, "size");
