#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ts/cTSObjectSelector.h"

#include <cstddef>
#include <cstdint>

class cIGZString;
class cITSBehavior;
class cITSBehaviorNode;

// cIEdithLanguage (interface id 0xdb241994): the instruction set of an object's behaviour trees: it names and describes the
// primitives, checks their nodes, and packs and unpacks the constants their operands refer to. Users of slots 5 to 8 see
// it as cITSBehaviorPrimitives (simantics/cTSBehaviorTree.h).
class cIEdithLanguage : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xdb241994;

    virtual bool SetObject(cITSObjectSelector *object) = 0;                                               // slot 3
    virtual void GetTreeTypeName(int32_t type, cIGZString *out) = 0;                                      // slot 4
    // The whole node of the tree `treeId`: the primitive and what its operands mean.
    virtual void DescribeNode(cITSBehavior *behavior, uint32_t treeId, cITSBehaviorNode *node, cIGZString *out) = 0; // slot 5
    // Only what the node runs: the primitive's name, or for a call of another tree whose tree it is. An expression leaves
    // `out` as it is: its description says it all.
    virtual void DescribePrimitive(cITSBehavior *behavior, uint32_t treeId, cITSBehaviorNode *node, cIGZString *out) = 0; // slot 6
    virtual void GetPrimitiveName(uint32_t opcode, cIGZString *out) = 0;                                  // slot 7
    // Whether the node always leaves by its true exit, so that its false exit needs no target.
    virtual bool CheckNode(cITSBehaviorNode *node) = 0;                                                   // slot 8
    // Whether the node's primitive can take more than one tick (TENTATIVE meaning, from the opcodes: idling, walking,
    // turning, animating, dialogs, and the primitives that run another tree).
    virtual bool CanNodeTakeTime(cITSBehaviorNode *node) = 0;                                             // slot 9
    virtual cITSObjectSelector *GetObjectSelector() = 0;                                                  // slot 10
    // Slots 11 to 14 pack the number of a constant into the 16 bits a node's operand has: the scope and number of the
    // table (a BCON) and either the constant's index, or the temp that holds the index. False: it does not fit, or the
    // table is of no known scope; the outputs are left alone.
    virtual bool DecodeBconConst(uint32_t id, uint16_t *tableId, int32_t *index) = 0;                     // slot 11
    virtual bool EncodeBconConst(uint32_t tableId, int32_t index, uint16_t *id) = 0;                      // slot 12
    virtual bool DecodeBconTemp(uint32_t id, uint16_t *tableId, uint16_t *tempIndex) = 0;                 // slot 13
    virtual bool EncodeBconTemp(uint32_t tableId, uint32_t tempIndex, uint16_t *id) = 0;                  // slot 14
    // The string set that names the values of a variable (0: they have no names), given the variable's data owner and its
    // index there. The third argument is the variable's name, a cIGZString (0x43e5e8), which 0x449f90 does not read.
    // UNKNOWN: the fourth, which it doesn't read either; the one caller gives 0.
    virtual uint32_t GetValueStringSet(uint32_t owner, uint32_t index, uint32_t c, uint32_t d) = 0;       // slot 15
    // The objects whose attributes and trees DescribeOperand names for "my" and "the stack object's"
    // data; 0 forgets the object.
    virtual void SetDescribedObject(uint32_t guid) = 0;                                                   // slot 16
    virtual void SetDescribedStackObject(uint32_t guid) = 0;                                              // slot 17
    virtual ~cIEdithLanguage() = default;                                                                 // slot 18
};

// The objects of slots 16 and 17, uncounted; DescribeOperand reads them.
TS2_OWNED_STATIC(cITSObjectSelector *, 10da958); // whose data is "my" data
TS2_OWNED_STATIC(cITSObjectSelector *, 10da954); // whose data is "the stack object's"

// cEdithLanguage: 0xc bytes, made by Create 0x449d30 (class 0xdb241995 of the cTSSimCOMDirector), the only creation site.
//
// The describers of the primitives are in ts/cEdithLanguageFormattersL0.h, L1A.h and L1B.h.
//
// Standalone shape (docs/standalone-shape.md): the compiler emits the vtable; Create hooks directly.
class cEdithLanguage : public cIEdithLanguage {
public:
    static constexpr uint32_t kClassId = 0xdb241995;
    static constexpr uint32_t kVTable = 0xdc4bfc; // the game's, 19 slots
    static constexpr uint32_t kSize = 0xc;

    cEdithLanguage() = default;
    ~cEdithLanguage() noexcept override; // slot 18: deleting destructor 0x438480
    cEdithLanguage(const cEdithLanguage &) = delete;
    cEdithLanguage &operator=(const cEdithLanguage &) = delete;

    // 0x449d30 (cdecl): a language bound to no object, uncounted; null when the allocation fails.
    static cEdithLanguage *Create();

    // 0x465800 (cdecl): whether a turn (the first operand of TurnTowards) cannot fail.
    static bool DoesTurnAlwaysSucceed(uint16_t what);

    // cIGZUnknown
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x44b060
    uint32_t AddRef() override { return ++mRefCount; }       // slot 1, folded 0x148fb0
    uint32_t Release() override;                             // slot 2, folded 0x44b090

    // cIEdithLanguage
    bool SetObject(cITSObjectSelector *object) override;                        // slot 3, 0x44ad50: always true
    cITSObjectSelector *GetObjectSelector() override { return mObject.Get(); } // slot 10, folded 0x46390

    bool CheckNode(cITSBehaviorNode *node) override;                                                  // slot 8, 0x44ad90
    bool CanNodeTakeTime(cITSBehaviorNode *node) override;                                            // slot 9, 0x44afb0
    bool DecodeBconConst(uint32_t id, uint16_t *tableId, int32_t *index) override;                    // slot 11, 0x449e40
    bool EncodeBconConst(uint32_t tableId, int32_t index, uint16_t *id) override;                     // slot 12, 0x449da0
    bool DecodeBconTemp(uint32_t id, uint16_t *tableId, uint16_t *tempIndex) override;                // slot 13, 0x449ea0
    bool EncodeBconTemp(uint32_t tableId, uint32_t tempIndex, uint16_t *id) override;                 // slot 14, 0x449f00
    uint32_t GetValueStringSet(uint32_t owner, uint32_t index, uint32_t c, uint32_t d) override;      // slot 15, 0x449f90
    void SetDescribedObject(uint32_t guid) override;                                                  // slot 16, 0x44b0b0
    void SetDescribedStackObject(uint32_t guid) override;                                             // slot 17, 0x44b100

    void GetTreeTypeName(int32_t type, cIGZString *out) override;      // slot 4, 0x44aca0
    void GetPrimitiveName(uint32_t opcode, cIGZString *out) override; // slot 7, 0x44abf0
    void DescribePrimitive(cITSBehavior *behavior, uint32_t treeId, cITSBehaviorNode *node,
                           cIGZString *out) override; // slot 6, 0x44a810
    void DescribeNode(cITSBehavior *behavior, uint32_t treeId, cITSBehaviorNode *node,
                      cIGZString *out) override; // slot 5, 0x44a280

    // 0x4453f0: appends the name of a variable, as operands give it: whose data it is (a data owner) and its index there,
    // for a node of the tree `treeId` of `behavior`. One without a name is shown by its number. `hideOwner` leaves out
    // whose it is.
    void DescribeOperand(cITSBehavior *behavior, uint32_t owner, uint32_t index, cIGZString *out, uint32_t treeId, bool hideOwner);
    // 0x444450: appends the meaning of the node's operands. Nothing without an object whose trees these are, or for a
    // primitive whose operands were never set. (The game's own also takes the behaviour, unread.)
    void DescribeOperands(cITSBehaviorNode *node, cIGZString *out, uint32_t treeId);

private:
    friend struct cEdithLanguageLayout;

    // The parts of DescribeOperand for the tuning constants; `id` packs the constant as slots 11 and 13 read it. False,
    // and nothing appended, when there is no such table.
    bool DescribeConstant(cITSBehavior *behavior, uint32_t id, cIGZString *out);
    bool DescribeConstantAtTemp(cITSBehavior *behavior, uint32_t id, cIGZString *out);

    uint32_t mRefCount = 0;
    cRZAutoRefCount<cITSObjectSelector> mObject; // whose trees these are
};

struct cEdithLanguageLayout {
    static_assert(sizeof(cEdithLanguage) == cEdithLanguage::kSize);
    static_assert(offsetof(cEdithLanguage, mRefCount) == 0x4);
    static_assert(offsetof(cEdithLanguage, mObject) == 0x8);
};
