// cTSObject's three reference vectors (mSlots +0x248, mRoutingSlots +0x254, mModelSlots +0x260): ReloadReferences
// (0x531320) and the check it runs first, ResyncReferenceSource (0x53ea00). Field map in src/ts/cTSObject.h.
#include "ts/cTSObject.h"
#include "game/vtable.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cITSObjectSlot.h"
#include "ifaces/cITSSlotLoader.h"
#include "ifaces/cTSObject.h"
#include "simantics/cTSBehaviorTree.h"
#include "ts/cTSObjectSelector.h"

#include <cstdint>
#include <vector>

namespace {

// The interface the reference tables are asked for (mSelector slot 17).
constexpr uint32_t kReferenceTableIid = 0xfba4da51;

// Definition fields (mDefinition slot 3).
constexpr uint32_t kFieldTableId = 0x14;
constexpr uint32_t kFieldSource = 0x2c;

// A counted reference held for the length of a call (AddRef slot 1, Release slot 2).
class CountedRef {
public:
    CountedRef() = default;
    // Takes `object` and adds a reference of its own, as the original's holders constructed from a pointer do.
    explicit CountedRef(void *object) : mObject(object)
    {
        if (mObject) static_cast<cIGZUnknown *>(mObject)->AddRef();
    }
    CountedRef(const CountedRef &) = delete;
    CountedRef &operator=(const CountedRef &) = delete;
    ~CountedRef() { Reset(); }

    void *Get() const { return mObject; }
    // For a lookup that stores an already counted pointer: drops the current one first.
    void **Out()
    {
        Reset();
        return &mObject;
    }

private:
    void Reset()
    {
        if (void *const old = mObject) {
            mObject = nullptr;
            static_cast<cIGZUnknown *>(old)->Release();
        }
    }

    void *mObject = nullptr;
};

// The definition's field (slot 3), as the full dword the original tests.
uint32_t DefinitionField(ifaces::cITSObjectDefinition *definition, uint32_t field)
{
    return static_cast<uint32_t>(definition->GetField(field));
}

bool Empty(const RefPtrVector &v)
{
    return v.mFirst == v.mLast;
}

} // namespace

void cTSObject::ResyncReferenceSource()
{
    if (static_cast<uint32_t>(As<ifaces::cTSObject>(this)->ObjectKind()) != 2) return;
    if (!Empty(mSlots) || !Empty(mRoutingSlots) || !Empty(mModelSlots)) return;
    if (!mDefinition || DefinitionField(mDefinition, kFieldTableId) == 0) return;
    if (!mSelector) return;

    const CountedRef other(mSelector->FindDefinitionRecord());
    if (!other.Get()) return;
    auto *const otherSelector = static_cast<cITSObjectSelector *>(other.Get());
    ifaces::cITSObjectDefinition *const otherDefinition = otherSelector->GetDefinition();
    if (!otherDefinition) return;
    if (DefinitionField(mDefinition, kFieldSource) == DefinitionField(otherDefinition, kFieldSource)) return;

    const uint16_t id = static_cast<uint16_t>(DefinitionField(mDefinition, kFieldTableId));
    const uint32_t signedId = static_cast<uint32_t>(static_cast<int16_t>(id));
    CountedRef ours;
    mSelector->GetSlotResource(signedId, kReferenceTableIid, ours.Out());
    auto *const ourLoader = static_cast<ifaces::cITSSlotLoader *>(ours.Get());
    if (!ourLoader || !ourLoader->ReadFromFile(id)) return;
    CountedRef theirs;
    otherSelector->GetSlotResource(signedId, kReferenceTableIid, theirs.Out());
    auto *const theirLoader = static_cast<ifaces::cITSSlotLoader *>(theirs.Get());
    if (!theirLoader || !theirLoader->ReadFromFile(id)) return;

    // Their list (slot 11) replaces ours unless the two have the same length.
    const uint32_t theirLength = static_cast<RefPtrVector *>(theirLoader->GetSlotList())->Size();
    const uint32_t ourLength = static_cast<RefPtrVector *>(ourLoader->GetSlotList())->Size();
    if (ourLength == theirLength) return;
    void *const list = theirLoader->GetSlotList();
    ourLoader->SetSlotList(id, list);
}

void cTSObject::ReloadReferences(bool keepStates)
{
    ResyncReferenceSource();

    // The first vector's entries report a state word (slot 4) that goes back to the new entry at the same position.
    std::vector<uint16_t> states;
    states.reserve(mSlots.Size());
    if (keepStates)
        for (uint32_t i = 0; i < mSlots.Size(); ++i)
            if (void *const ref = mSlots.mFirst[i])
                states.push_back(static_cast<uint16_t>(As<ifaces::cITSObjectSlot>(ref)->GetOccupantId()));
    mSlots.Clear();
    mRoutingSlots.Clear();
    mModelSlots.Clear();

    if (mDefinition && DefinitionField(mDefinition, kFieldTableId) != 0) {
        CountedRef table;
        const uint16_t id = static_cast<uint16_t>(DefinitionField(mDefinition, kFieldTableId));
        const uint32_t signedId = static_cast<uint32_t>(static_cast<int16_t>(id));
        mSelector->GetSlotResource(signedId, kReferenceTableIid, table.Out());
        // Precondition: the table resource exists and implements cITSSlotLoader when a definition has a table id.
        static_cast<ifaces::cITSSlotLoader *>(table.Get())->FillObjectSlots(id, &mSlots, &mRoutingSlots, &mModelSlots);
        if (keepStates)
            for (uint32_t i = 0; i < mSlots.Size() && i < states.size(); ++i)
                if (void *const ref = mSlots.mFirst[i])
                    As<ifaces::cITSObjectSlot>(ref)->SetOccupantId(states[i]);
    }

    auto *const self = As<ifaces::cTSObject>(this);
    // mData[0x43] = slot count, mData[0x37] = container slot count (cTSObject.h is owned by a sibling lane).
    mData[0x43] = static_cast<uint16_t>(self->GetSlotCount());
    mData[0x37] = static_cast<uint16_t>(self->GetContainerSlotCount());
    self->NegateSecondRoutingSlotRadius();
}
