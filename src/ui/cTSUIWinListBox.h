#pragma once
#include <cstdint>
#include <memory>
#include <set>
#include <vector>

#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "misc/SmallVirtuals.h"
#include "rz/RZAutoRef.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSWinListBox.h"

class cITSNeighbor;
class cITSPerson;
class cITSRelationshipTable;
struct ServiceRefVector;

// cTSUIWinListBox: a thin wrapper around cITSWinListBox that configures it from a cTSUIPropertyTable.
// Not a COM class; created on the stack or embedded by derived classes. Vtable: 0xe02aa4, 2 slots.
// Size: 8 bytes (+0 vtable, +4 mListBox).
class cTSUIWinListBox {
public:
    static constexpr uint32_t kVTable = 0xe02aa4;
    static constexpr uint32_t kImageGroupId = 0x499db772;
    static constexpr uint32_t kDefaultFont = 0x6c17c8f0;

    explicit cTSUIWinListBox(cITSWinListBox *listBox); // 0x7d58e8
    // No virtual destructor (vtable has only slots 0 and 1); derived classes release mListBox.

    // slot 0, 0x7d59bd (936B): configures mListBox from props: font, row height, visible count,
    // transparent bg, scrollbar images, text colours, background colours.
    virtual bool Init(cTSUIPropertyTable *props);

    // slot 1, 0x7d590e (6B): returns 0xcccc (52428); cell style constant used by callers.
    virtual uint32_t GetCellStyle();

    // 0x7d59a7 (22B): true when mListBox is null or has no rows.
    bool IsListBoxEmpty() const;

    // 0x7d5914: takes the control and sets it up from the properties its window's script has in the child GetCellStyle().
    // False for null and for a script without them.
    bool Attach(cITSWinListBox *listBox);
    bool Attach(cITSWinListBox *listBox, cTSUIPropertyTable *props); // 0x7d598a: from these; answers what Init does
    void Detach();                                                   // 0x7d5d8f
    void SetShown(bool shown);                                       // 0x7d5d65

    cITSWinListBox *mListBox; // +4
};
static_assert(sizeof(cTSUIWinListBox) == 8 && offsetof(cTSUIWinListBox, mListBox) == 4, "layout");

// Hook adapters for cTSUIWinListBox and its standalone helpers.
namespace cTSUIWinListBoxAdapters {
cTSUIWinListBox *__fastcall Ctor(cTSUIWinListBox *self, void *, cITSWinListBox *listBox);
bool __fastcall Init(cTSUIWinListBox *self, void *, cTSUIPropertyTable *props);
uint32_t __fastcall GetCellStyle(cTSUIWinListBox *self, void *);
bool __fastcall IsListBoxEmpty(const cTSUIWinListBox *self, void *);
bool __fastcall Attach(cTSUIWinListBox *self, void *, cITSWinListBox *listBox);
bool __fastcall AttachWithProperties(cTSUIWinListBox *self, void *, cITSWinListBox *listBox, cTSUIPropertyTable *props);
void __fastcall Detach(cTSUIWinListBox *self);
void __fastcall SetShown(cTSUIWinListBox *self, void *, bool shown);
bool __fastcall GetNumericProperty(cTSUIPropertyTable *self, void *, const char *key, uint32_t *out);
bool __fastcall ParseColorProperty(cTSUIPropertyTable *self, void *, const char *key, uint32_t *out);
} // namespace cTSUIWinListBoxAdapters

// 0x744ac0: the number, decimal or hex, that the property `key` has, into *out; false, with *out as it was, without it.
bool GetNumericProperty(cTSUIPropertyTable *props, const char *key, uint32_t *out);

// cTSWinSimListBox: a cTSUIWinListBox of neighbours by name; each has the icon of what it is to the Sim the list is for
// (SetPerson). The row keys are the neighbour ids. Vtable: 0xe03210. Size: 0x40 bytes.
class cTSWinSimListBox : public cTSUIWinListBox {
public:
    static constexpr uint32_t kVTable = 0xe03210;
    static constexpr uint32_t kSize = 0x40;
    static constexpr uint32_t kImageGroupId = 0x499db772;

    explicit cTSWinSimListBox(cITSWinListBox *listBox); // 0x7da30a
    ~cTSWinSimListBox();                                // 0x7da367

    // slot 0, 0x7da6c3 (196B): loads icon images, adds two columns (name + icon), registers sort.
    bool Init(cTSUIPropertyTable *props) override;

    // 0x6ecdb8 (__cdecl, 190B): SortCompareFn comparing two rows' neighbor display names case-sensitively.
    // Ignores cellDataA, cellDataB, and ascending.
    static int8_t __cdecl CompareNeighborsByName(uint32_t cellDataA, uint32_t cellDataB, uint32_t rowKeyA,
                                                   uint32_t rowKeyB, bool ascending);

    void SetPerson(cITSPerson *person);                        // 0x7da682: the Sim the neighbours are friends, ... of
    void SetIds(const std::set<int32_t> *ids, bool refresh);   // 0x7c5f21: a copy of them; none for null
    uint32_t GetSelectedNeighborId();                          // 0x7da492: 0 without one
    void Refresh();                                            // 0x7da4a4: the rows again, sorted by name

    // The icons (mImages), as Init's property names have them.
    enum Icon : uint32_t { kBestFriend, kFriend, kPetFriend, kEnemy, kCrush, kLove, kMine, kPack, kMaster, kIconCount };

    RZAutoRef mImages[kIconCount];                          // +0x08
    cRZAutoRefCount<cITSNeighbor> mNeighbor;                // +0x2c: mPerson's
    cRZAutoRefCount<cITSPerson> mPerson;                    // +0x30
    cRZAutoRefCount<cITSRelationshipTable> mRelationships;  // +0x34: mNeighbor's
    // Shown in place of mOwnIds when there is one. No code of the game sets it to anything but null.
    const std::vector<int32_t> *mSharedIds = nullptr;       // +0x38
    std::unique_ptr<std::vector<int32_t>> mOwnIds;          // +0x3c

private:
    const RZAutoRef *IconOf(uint32_t relationship, bool neighborIsPet, bool personIsHuman) const;
};
static_assert(sizeof(cTSWinSimListBox) == cTSWinSimListBox::kSize, "layout");
static_assert(offsetof(cTSWinSimListBox, mImages) == 8 && offsetof(cTSWinSimListBox, mNeighbor) == 0x2c &&
                  offsetof(cTSWinSimListBox, mPerson) == 0x30 && offsetof(cTSWinSimListBox, mRelationships) == 0x34 &&
                  offsetof(cTSWinSimListBox, mSharedIds) == 0x38 && offsetof(cTSWinSimListBox, mOwnIds) == 0x3c,
              "layout");

namespace cTSWinSimListBoxAdapters {
cTSWinSimListBox *__fastcall Ctor(cTSWinSimListBox *self, void *, cITSWinListBox *listBox);
void __fastcall Dtor(cTSWinSimListBox *self, void *);
bool __fastcall Init(cTSWinSimListBox *self, void *, cTSUIPropertyTable *props);
void __fastcall SetPerson(cTSWinSimListBox *self, void *, cITSPerson *person);
void __fastcall SetIds(cTSWinSimListBox *self, void *, const std::set<int32_t> *ids, bool refresh);
uint32_t __fastcall GetSelectedNeighborId(cTSWinSimListBox *self);
void __fastcall Refresh(cTSWinSimListBox *self);
} // namespace cTSWinSimListBoxAdapters

// cTSWinLearnedBehaviorsListBox: a cTSUIWinListBox that also embeds a cTSUISimCtrl, loads a type
// mask, and refreshes the list from the Sim's behaviour services.
// Primary vtable: 0xe02ab4 (2 slots, cTSUIWinListBox face). Secondary vtable: 0xe02ac0 (4 slots,
// cTSUISimCtrl face). Size: 0x14 bytes.
class cTSWinLearnedBehaviorsListBox : public cTSUIWinListBox, public cTSUISimCtrl {
public:
    static constexpr uint32_t kVTable = 0xe02ab4;
    static constexpr uint32_t kSimCtrlVTable = 0xe02ac0;
    static constexpr uint32_t kSize = 0x14;

    explicit cTSWinLearnedBehaviorsListBox(cITSWinListBox *listBox); // 0x7d5d9a
    ~cTSWinLearnedBehaviorsListBox();                                // 0x7d5de4

    // slot 0 on primary face, 0x7d600c (90B): base Init + type mask + single full-width column.
    bool Init(cTSUIPropertyTable *props) override;

    // slot 3 on cTSUISimCtrl face, 0x7d5e5c (432B): refreshes list from the Sim's behaviour service.
    void Refresh() override;

    uint32_t mTypeMask; // +0x10 (initially 0xffffffff)

    // 0x7d4eaa (76B): QI mSim.mObject for CLSID 0x3b43bf8a; borrow-and-release, return raw ptr.
    cIGZUnknown *QueryBehaviorListA();
    // 0x7d4ef6 (76B): QI mSim.mObject for CLSID 0x5a69d3d5; borrow-and-release, return raw ptr.
    cIGZUnknown *QueryBehaviorListB();
};
static_assert(sizeof(cTSWinLearnedBehaviorsListBox) == cTSWinLearnedBehaviorsListBox::kSize, "layout");
static_assert(offsetof(cTSWinLearnedBehaviorsListBox, mTypeMask) == 0x10, "layout");

// The Sim a cTSUISimCtrl shows, as a person (0x7d4ef6) or as a neighbour (0x7d4eaa); uncounted, null when it is not one.
cITSPerson *PersonOf(cTSUISimCtrl *control);
cITSNeighbor *NeighborOf(cTSUISimCtrl *control);

namespace cTSWinLearnedBehaviorsListBoxAdapters {
cTSWinLearnedBehaviorsListBox *__fastcall Ctor(cTSWinLearnedBehaviorsListBox *self, void *,
                                               cITSWinListBox *listBox);
void __fastcall Dtor(cTSWinLearnedBehaviorsListBox *self, void *);
bool __fastcall Init(cTSWinLearnedBehaviorsListBox *self, void *, cTSUIPropertyTable *props);
// Deleting dtor for the cTSUISimCtrl secondary face (0x7d5e3d): receives the full object (the
// vtable entry for the secondary face adjusts this by -8 before calling here).
void *__fastcall DeletingDtor(cTSWinLearnedBehaviorsListBox *self, void *, uint32_t flags);
void __fastcall Refresh(cTSUISimCtrl *self, void *);
cIGZUnknown *__fastcall QueryBehaviorListA(cTSUISimCtrl *self, void *);
cIGZUnknown *__fastcall QueryBehaviorListB(cTSUISimCtrl *self, void *);
void __fastcall FreeLocalServiceRefVector(ServiceRefVector *self, void *);
} // namespace cTSWinLearnedBehaviorsListBoxAdapters
