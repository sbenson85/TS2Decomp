// Interactions as things queued and offered: copying, their flags and serial numbers, their records, and the order of
// a container of them.
#include "areas.h"
#include "fakes.h"

#include "ifaces/GscObjectTableStub.h"
#include "rz/cRZString.h"
#include "simantics/cTSInteraction.h"
#include "ts/cTSInteractionContainer.h"

#include <string>
#include <vector>

// Engine statics that standalone/owned_statics.cpp does not hold, defined here: the cache of the language service,
// asked when a saved interaction's name is read, and of a service the linked code can reach.
TS2_OWNED_STATIC(void *, 10f51c8){};
TS2_OWNED_STATIC(void *, 10cc290){};

#include "ifaces/TokenLanguageServiceStub.h"

namespace golden {
namespace {

class Language final : public Refusing<ifaces::TokenLanguageServiceStub, Language> {
public:
    uint32_t GetLanguageId() override { return mId; }
    uint32_t mId = 1;
};

// A lot with no objects, where an interaction's stack object is looked up.
class NoObjects final : public Refusing<ifaces::GscObjectTableStub, NoObjects> {
public:
    void *FindObject(int32_t) override { return nullptr; }
    void vf1_GscObjectTable() override {} // AddRef, as the globals hold it
    void vf2_GscObjectTable() override {} // Release
};

struct World {
    World() : cache(ts2_rva_10f51c8, static_cast<void *>(&language)) { world.Globals().SetObjectTable(&objects); }
    Language language;
    NoObjects objects;
    ModelWorld world;
    Swapped<void *> cache;
};

Counted<cTSInteraction> Made(uint32_t priority, int16_t menuOrder)
{
    Counted<cTSInteraction> made = Hold(cTSInteraction::Create());
    made->mPriority = priority;
    made->mMenuOrder = menuOrder;
    return made;
}

std::string Order(cTSInteractionContainer &container)
{
    std::string order;
    for (uint32_t i = 0; i < container.GetCount(); ++i)
        order += std::to_string(static_cast<cTSInteraction *>(container.Get(i))->mInteractionIndex);
    return order;
}

void Fill(cTSInteractionContainer &container, std::initializer_list<std::pair<uint32_t, int16_t>> of)
{
    int32_t index = 0;
    for (const auto &[priority, menu] : of) {
        const Counted<cTSInteraction> made = Made(priority, menu);
        made->mInteractionIndex = index++;
        container.Add(made.get());
    }
}

void SortedByPriority(Test &t)
{
    World w;
    const Counted<cTSInteractionContainer> container = Hold(cTSInteractionContainer::Create());
    Fill(*container, {{2, 0}, {50, 0}, {0xffffffff, 0}, {50, 0}, {0, 0}});
    container->Sort(cITSInteractionContainer::kPriority);
    t.Equal("priorities are signed, equal ones keep their order", Order(*container), "13042");
    t.Equal("how many", container->GetCount(), 5u);
}

void SortedForTheMenu(Test &t)
{
    World w;
    const Counted<cTSInteractionContainer> container = Hold(cTSInteractionContainer::Create());
    Fill(*container, {{1, 5}, {2, 9}, {3, -3}, {4, 9}, {5, 5}});
    container->Sort(static_cast<cITSInteractionContainer::SortKey>(7));
    t.Equal("an unknown key changes nothing", Order(*container), "01234");
    container->Sort(cITSInteractionContainer::kMenuOrder);
    t.Equal("the highest menu order first", Order(*container), "13042");
}

void ContainerHoldsReferences(Test &t)
{
    World w;
    const Counted<cTSInteraction> kept = Made(1, 0);
    {
        const Counted<cTSInteractionContainer> container = Hold(cTSInteractionContainer::Create());
        container->Add(kept.get());
        container->Add(kept.get());
        t.Equal("two holds and ours", kept->mRefCount, 3u);
        void *face = nullptr;
        t.Equal("the interface", container->QueryInterface(cITSInteractionContainer::kIid, &face), true);
        container->Release();
        t.Equal("another interface", container->QueryInterface(0x1234, &face), false);
    }
    t.Equal("given back with the container", kept->mRefCount, 1u);
}

void SerialNumbersRise(Test &t)
{
    World w;
    const Counted<cTSInteraction> first = Made(0, 0), second = Made(0, 0);
    t.Equal("none before", first->HasSerial(), false);
    first->AssignSerial();
    second->AssignSerial();
    t.Equal("one after the other", second->GetSerial() - first->GetSerial(), 1u);
    t.Equal("has one now", first->HasSerial(), true);
}

std::string Flags(cTSInteraction &i)
{
    std::string bits;
    for (const bool flag : {i.GetAutoFirstSelect(), i.GetFlag1(), i.GetFlag14(), i.GetCheckPending(),
                            i.HasPassedCheck(), i.GetFlag4(), i.GetBranchFlag(), i.GetFlag6(), i.GetFlag10(),
                            i.GetFlag11()})
        bits += flag ? '1' : '0';
    return bits;
}

void FlagsAreIndependent(Test &t)
{
    World w;
    const Counted<cTSInteraction> made = Made(0, 0);
    void (cTSInteraction::*const set[])(bool) = {
        &cTSInteraction::SetAutoFirstSelect, &cTSInteraction::SetFlag1,        &cTSInteraction::SetFlag14,
        &cTSInteraction::SetCheckPending,    &cTSInteraction::SetCheckPassed,  &cTSInteraction::SetFlag4,
        &cTSInteraction::SetBranchFlag,      &cTSInteraction::SetFlag6,        &cTSInteraction::SetFlag10,
        &cTSInteraction::SetFlag11};
    for (size_t i = 0; i < 10; ++i) {
        (made.get()->*set[i])(true);
        std::string only(10, '0');
        only[i] = '1';
        t.Equal("flag " + std::to_string(i) + " alone", Flags(*made), only);
        (made.get()->*set[i])(false);
    }
    t.Equal("all off again", Flags(*made), std::string(10, '0'));
}

void Fill(cTSInteraction &i)
{
    i.mSourceKind = 3;
    i.mActorId = 11;
    i.mStackObjectId = 12;
    i.mGroupObjectId = 13;
    i.mExtraObjectId = 14;
    i.mInteractionIndex = 7;
    const int16_t arguments[4] = {1, -2, 3, -4};
    i.SetArguments(arguments);
    i.mPriority = 50;
    i.mActionTreeId = 0x2001;
    i.mAttenuation = 0.25f;
    i.mAllowSubQueue = 1;
    i.mTypeSubQueue = 2;
    i.mLinkId = 9;
    i.mLinkNext = 10;
    i.mUIDisplayType = 4;
    i.mIconMask = 6;
    i.mMenuOrder = 8;
    i.mParameterA = 0x11;
    i.mParameterB = 0x22;
    cRZString name("Synthetic");
    i.SetName(name.AsInterface());
    i.SetFlag1(true);
    i.SetBranchFlag(true);
}

std::string Fields(cTSInteraction &i)
{
    std::string s;
    for (const int v : {static_cast<int>(i.mSourceKind), int(i.mActorId), int(i.mStackObjectId),
                        int(i.mGroupObjectId), int(i.mExtraObjectId), int(i.mInteractionIndex), int(i.mArguments[0]),
                        int(i.mArguments[1]), int(i.mArguments[2]), int(i.mArguments[3]), int(i.mPriority),
                        int(i.mActionTreeId), int(i.mAllowSubQueue), int(i.mTypeSubQueue), int(i.mLinkId),
                        int(i.mLinkNext), int(i.mUIDisplayType), int(i.mIconMask), int(i.mParameterA),
                        int(i.mParameterB), static_cast<int>(i.mFlags)})
        s += std::to_string(v) + " ";
    return s + std::to_string(i.mAttenuation) + " " + i.GetName()->ToChar();
}

void Copied(Test &t)
{
    World w;
    const Counted<cTSInteraction> original = Made(0, 0), copy = Made(0, 0);
    Fill(*original);
    t.Equal("from nothing", copy->CopyFrom(nullptr), false);
    t.Equal("copied", copy->CopyFrom(original.get()), true);
    t.Equal("every field", Fields(*copy), Fields(*original));
    t.Equal("the menu order is not copied", copy->mMenuOrder, 0);
    t.Equal("the source keeps one holder", original->mRefCount, 1u);
}

constexpr uint32_t kNewest = 0xbb;

void SavedAndLoaded(Test &t)
{
    World w;
    const Counted<cTSInteraction> original = Made(0, 0), loaded = Made(0, 0);
    Fill(*original);
    original->AssignSerial();
    const Bytes bytes = Saved(*original);
    if (!t.True("Read", Load(*loaded, bytes, kNewest))) return;
    const Bytes again = Saved(*loaded);
    t.True("saving again gives the same record", again == bytes);
    t.Equal("every field", Fields(*loaded), Fields(*original));
    t.Equal("the serial", loaded->GetSerial(), original->GetSerial());
    const Counted<cTSInteraction> next = Made(0, 0);
    next->AssignSerial();
    t.Equal("serials continue after the loaded one", next->GetSerial(), original->GetSerial() + 1);
}

void LoadedSerialsAreNotReused(Test &t)
{
    World w;
    const Counted<cTSInteraction> original = Made(0, 0), loaded = Made(0, 0), next = Made(0, 0);
    original->mSerial = 1000000;
    t.Equal("Read", Load(*loaded, Saved(*original), kNewest), true);
    next->AssignSerial();
    t.Equal("past the highest seen", next->GetSerial(), 1000001u);
}

void NameOfAnotherLanguage(Test &t)
{
    World w;
    const Counted<cTSInteraction> original = Made(0, 0), loaded = Made(0, 0);
    Fill(*original);
    w.language.mId = 3; // the save was written in language 1
    if (!t.True("Read", Load(*loaded, Saved(*original), kNewest))) return;
    t.Equal("the name is dropped", std::string(loaded->GetName()->ToChar()), "");
    t.Equal("the rest is kept", loaded->mPriority, 50u);
}

// A pending queue worked off over ticks: the highest priority runs first, one that arrives more urgent goes ahead.
void QueueByPriority(Test &t)
{
    World w;
    const Counted<cTSInteractionContainer> queue = Hold(cTSInteractionContainer::Create());
    std::string ran;
    int32_t next = 0;
    const uint32_t arrives[] = {10, 30, 20, 30, 90, 10, 5};
    for (int tick = 0; tick < 20; ++tick) {
        if (next < 7 && tick % 2 == 0) {
            const Counted<cTSInteraction> made = Made(arrives[next], 0);
            made->mInteractionIndex = next++;
            queue->Add(made.get());
            queue->Sort(cITSInteractionContainer::kPriority);
        }
        if (tick % 3 == 2 && queue->GetCount() != 0) {
            const Counted<cTSInteraction> first = Hold(static_cast<cTSInteraction *>(queue->Get(0)));
            ran += std::to_string(first->mInteractionIndex);
            queue->mInteractions.erase(queue->mInteractions.begin()); // done or cancelled
        }
    }
    t.Equal("the order they ran in", ran, "124305");
    t.Equal("none left", queue->GetCount(), 1u);
}

} // namespace

Area InteractionTests()
{
    return {"interactions",
            {{"sorted by priority", &SortedByPriority},
             {"sorted for the menu", &SortedForTheMenu},
             {"a container's references", &ContainerHoldsReferences},
             {"serial numbers", &SerialNumbersRise},
             {"independent flags", &FlagsAreIndependent},
             {"copied", &Copied},
             {"through its record", &SavedAndLoaded},
             {"serials after a load", &LoadedSerialsAreNotReused},
             {"a name of another language", &NameOfAnotherLanguage},
             {"a queue by priority over many ticks", &QueueByPriority}}};
}

} // namespace golden
