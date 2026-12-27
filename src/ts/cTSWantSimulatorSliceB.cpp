// cTSWantSimulator: the want tree test tools (developer cheats), the game's last four slots.
//   0x4908e0 SaveTreeTestCase (slot 58)    the selected sim's memories and the wants they give, saved as a new test
//   0x494a70 RunTreeTests (slot 59)        every saved test replayed and compared
//   0x490300 LoadMemoryHistory (slot 60)   a sim's memories replaced by those of its history file
//   0x48ca60 SaveMemoryHistory (slot 61)   a sim's memories written to its history file and opened
//   0x48ceb0 ChooseTestWants, 0x493730 LoadTestWants, 0x4987c0 SaveTestWants, 0x1ad5f0 cRZString::SkipPast (src/rz)
// Only the game's vtables reach the slots; no other caller exists.
#include "ts/cTSWantSimulator.h"

#include "app/AppInit.h"          // appinit::GetAppOptionList
#include "app/SpecialFolders.h"   // folders::EnsureDirectory
#include "gz/PadSlots.h"
#include "gz/cGZAny.h"            // GZString
#include "ifaces/GscObjectTable.h"
#include "ifaces/NbrPersonData.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSPerson.h"
#include "misc/HexParse.h"        // ParseHex32
#include "rz/CountedRefVector.h"
#include "rz/DirectoryScan.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZString.h"
#include "rz/cRZTextFile.h"
#include "simantics/TreeSimGlobals.h" // treesim::DebugService
#include "ts/cTSWantDefinition.h"
#include "ts/cTSWantInstance.h"
#include "ts/cTSWantTreeManager.h"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstdlib>
#include <list>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>

namespace {

// The directories cTSAppCommonImpl (slot 5) lists for an option (nodes and texts from the allocator service).
using DirectoryList = std::list<GZString, GZServiceAllocator<GZString>>;
constexpr uint32_t kWantsFolderOption = 0x4dd1e035;
// SaveTreeTestCase asks for this one when the tree manager does not hold exactly one tree, and does nothing with it.
constexpr uint32_t kUnreadFolderOption = 0x0d7ebaf1;

constexpr char kHistoryFileFormat[] = "%s%03d_history.csv"; // the sim's first name and id
constexpr uint32_t kTestFileVersion = 2;
constexpr int32_t kTestWantSlots = 4, kTestFearSlots = 3;

// The debugger service, as far as the history asks it: whether the finished file may be opened.
struct DebuggerService : padslots::PadAfter<cIGZUnknown, 2> {
    virtual bool SuppressesReports() = 0; // slot 5
};

bool Contains(const WantRefList &list, const cITSWantInstance *want)
{
    for (uint32_t i = 0; i < list.Size(); ++i)
        if (list.At(i) == want) return true;
    return false;
}

// The loaded memories given to a store, but for the default memory every store already has. As in the original, every
// loaded want's guid is taken to have a definition (ChooseTestWants alone checks for none).
void AddLoadedMemories(WantMemoryStore *store, const WantRefList &memories)
{
    for (uint32_t i = 0; i < memories.Size(); ++i) {
        cITSWantInstance *const want = memories.At(i);
        if (want->GetDefinition()->GetId() != kDefaultMemoryGuid) store->AddMemory(As<ifaces::cITSWantInstance>(want));
    }
}

// The store a test run works on: operator new and Construct, Destruct and the sized delete.
class TestStore {
public:
    TestStore() : mStore(static_cast<WantMemoryStore *>(::operator new(sizeof(WantMemoryStore)))->Construct()) {}
    ~TestStore()
    {
        mStore->Destruct();
        ::operator delete(mStore, sizeof(WantMemoryStore));
    }
    TestStore(const TestStore &) = delete;
    TestStore &operator=(const TestStore &) = delete;
    WantMemoryStore *Get() const { return mStore; }

private:
    WantMemoryStore *mStore;
};

} // namespace

// 0x4987c0: one line per want that is not transient: the want's guid, its parameter, its id, and a star when locked.
bool cTSWantSimulator::SaveTestWants(const cRZString *path, const WantRefList *list, int32_t wantSlots, int32_t fearSlots)
{
    cRZTextFile file(*path->AsInterface());
    if (!file.Open(2, 1, 1)) return false;

    file.WriteFormatted("Test Wants,Version,%d,Clock,%d,Wants,%d,Fears,%d", kTestFileVersion,
                        mHistoryStore->AdvanceToTick(), wantSlots, fearSlots);
    const cRZString columns("Want ID,Type,Subject,Number,Achievement,In UI");
    file.WriteLine(columns.Data(), columns.Strlen());

    for (uint32_t i = 0; i < list->Size(); ++i) {
        cITSWantInstance *const want = list->At(i);
        if (!want || want->IsTransient()) continue;
        const WantInstanceParam *const param = want->GetParam();
        const char *const locked = want->IsLocked() ? "*" : "";
        const uint32_t id = want->GetId();
        file.WriteFormatted("0x%08x,%d,%d,%d,%d,%s", want->GetGuid(), param->kind, param->value,
                            static_cast<int>(param->extra), id, locked);
    }
    file.Close();
    return true;
}

// 0x493730: the file SaveTestWants writes, read back as new wants (of no sim). The store's ids restart at the file's clock.
// A file older than version 2 has no slot counts; a newer one is refused, after the counts were taken.
bool cTSWantSimulator::LoadTestWants(const cRZString *path, WantRefList *out, int32_t *wantSlots, int32_t *fearSlots)
{
    out->Clear();
    cRZTextFile file(*path->AsInterface());
    if (!file.Open(1, 2, 1)) return false;

    cRZString header;
    file.ReadLine(*header.AsInterface());
    cRZString version, clock;
    header.SkipPast(','); // "Test Wants"
    header.SkipPast(','); // "Version"
    header.SplitAt(',', version);
    const int versionNumber = std::atoi(version.ToChar());
    header.SkipPast(','); // "Clock"
    header.SplitAt(',', clock);
    mHistoryStore->RestartIds(std::atoi(clock.ToChar()));

    if (versionNumber >= 2) {
        cRZString wants, fears;
        header.SkipPast(','); // "Wants"
        header.SplitAt(',', wants);
        *wantSlots = std::atoi(wants.ToChar());
        header.SkipPast(','); // "Fears"
        header.SplitAt(',', fears);
        *fearSlots = std::atoi(fears.ToChar());
        if (versionNumber > static_cast<int>(kTestFileVersion)) return false;
    } else {
        *wantSlots = kTestWantSlots;
        *fearSlots = kTestFearSlots;
    }

    cRZString columns, row;
    file.ReadLine(*columns.AsInterface());
    while (file.ReadLine(*row.AsInterface())) {
        cRZString guid, kind, value, extra, id, locked;
        for (cRZString *cell : {&guid, &kind, &value, &extra, &id, &locked}) row.SplitAt(',', *cell);
        const uint32_t wantGuid = hexparse::ParseHex32(guid.ToChar());
        WantInstanceParam param{};
        param.kind = static_cast<uint32_t>(std::atoi(kind.ToChar()));
        param.value = static_cast<uint32_t>(std::atoi(value.ToChar()));
        param.extra = static_cast<int16_t>(std::atoi(extra.ToChar()));
        const int wantId = std::atoi(id.ToChar());
        const bool isLocked = !locked.IsEmpty();

        const cRZAutoRefCount<cITSWantInstance> want(new cTSWantInstance(0, wantGuid, &param, nullptr, nullptr));
        if (wantId != 0) want->SetId(static_cast<uint32_t>(wantId));
        if (isLocked) want->SetLocked(true);
        out->PushBack(want.Get());
    }
    file.Close();
    return true;
}

// 0x48ceb0: an update run for the sim of the history store on empty slots, scoring by the middle of each range so that it
// repeats. `out` gets every candidate, locked when it was given a slot.
void cTSWantSimulator::ChooseTestWants(WantRefList *out)
{
    const uint8_t paused = mPaused;
    mPaused = 1;
    mUnidentified110 = 1;
    mPendingPriority = 0;
    WantSimContext *const context = &mUpdateContext;
    *context = WantSimContext{};
    mCurrentStore = mHistoryStore;
    mUpdateClock = static_cast<uint32_t>(mHistoryStore->AdvanceToTick());

    mPreviousWants.Clear();
    ResizeCounted(&mPreviousWants, kTestWantSlots);
    mPreviousFears.Clear();
    ResizeCounted(&mPreviousFears, kTestFearSlots);
    mCandidates.Clear();
    mNextTree = As<cITSWantTreeManager>(mDefinitions.object)->GetTrees()->begin();
    while (!GatherCandidates(100)) {
    }
    ScoreCandidates(context, &mCandidates);

    WantRefList wants, fears;
    ResizeCounted(&wants, kTestWantSlots);
    ResizeCounted(&fears, kTestFearSlots);
    ChooseWants(context, &mCandidates, &wants, &fears, true, true, false);
    ResizeCounted(&wants, kTestWantSlots);
    ResizeCounted(&fears, kTestFearSlots);
    mPaused = paused;
    mUnidentified110 = 0;

    out->Assign(mCandidates.mFirst, mCandidates.Size());
    for (uint32_t i = 0; i < out->Size(); ++i) {
        cITSWantInstance *const want = out->At(i);
        bool chosen = false;
        if (want->GetDefinition()) chosen = Contains(want->GetDefinition()->IsFear() ? fears : wants, want);
        want->SetLocked(chosen);
    }
}

// Slot 58: only with one want tree loaded. Writes test<N>_history.csv (the selected sim's memories), test<N>_result.csv
// (the wants they give) and test<N>_tree.xml (a copy of the wants folder's file), N the first number with no tree file.
bool cTSWantSimulator::SaveTreeTestCase()
{
    FlushUpdates();
    mMap50.clear();
    mMap58.clear();
    if (As<cITSWantTreeManager>(mDefinitions.object)->GetTrees()->size() != 1) {
        DirectoryList unread;
        appinit::GetAppOptionList(kUnreadFolderOption, &unread, 1, 0, 0xffffffffu);
        return false;
    }
    ifaces::cITSPerson *const person = TSGlobals()->GetObjectTable()->GetSelectedPerson();
    if (!person) return false;
    mHistoryStore = mMemoryStores[static_cast<int16_t>(person->GetSimRow())];

    DirectoryList directories; // the option always names a folder: back() is unchecked, here and below
    appinit::GetAppOptionList(kWantsFolderOption, &directories, 1, 0, 0xffffffffu);
    cRZString base(directories.back().c_str());
    base.mString.append("Test");
    base.mString.push_back('\\');
    folders::EnsureDirectory(&base);
    base.mString.append("test");
    uint32_t number = 1;
    for (; number != 0; ++number) {
        cRZString tree;
        tree.Sprintf("%s%d_tree.xml", base.ToChar(), number);
        if (!cRZFile::PathExists(*tree.AsInterface())) break;
    }
    base.Sprintf("%s%d", base.ToChar(), number);

    cRZString historyPath(base);
    historyPath.mString.append("_history.csv");
    bool saved;
    {
        MemoryList memories;
        mHistoryStore->CollectMemories(&memories, false);
        WantRefList history;
        history.AssignFromMemoryNodes(memories.head->next, memories.head);
        saved = SaveTestWants(&historyPath, &history, kTestWantSlots, kTestFearSlots);
        if (saved) {
            cRZString resultPath(base);
            resultPath.mString.append("_result.csv");
            WantRefList result;
            ChooseTestWants(&result);
            saved = SaveTestWants(&resultPath, &result, kTestWantSlots, kTestFearSlots);
        }
        mHistoryStore = nullptr;

        if (saved) {
            cRZString treePath(base);
            treePath.mString.append("_tree.xml");
            cRZString source;
            DirectoryList folders;
            appinit::GetAppOptionList(kWantsFolderOption, &folders, 1, 0, 0xffffffffu);
            source.mString.assign(folders.back().c_str());
            DirectoryScan scan(&source, true, false, false);
            dscan::PathList files;
            scan.ListFiles(&files);
            // DEVIATION(ub-fix): 0x4908e0 with no file in the folder appends whatever its list's head node holds; ours
            // appends nothing.
            if (!files.empty()) source.mString.append(files.front().s.mString);
            saved = cRZFile::CopyPath(*source.AsInterface(), *treePath.AsInterface(), 1);
        }
    }
    return saved;
}

// Slot 59: test<N>_history.csv's memories must give test<N>_result.csv's wants again, with the same ones chosen;
// otherwise what they gave is written to test<N>_failed.csv. The wants folder's trees are reloaded at the end.
bool cTSWantSimulator::RunTreeTests()
{
    FlushUpdates();
    mMap50.clear();
    mMap58.clear();
    int32_t wantSlots = kTestWantSlots, fearSlots = kTestFearSlots;
    bool passed = true;
    {
        WantRefList expected, results;
        const TestStore store;
        mHistoryStore = store.Get();
        mHistoryStore->SyncTick();
        auto *const trees = As<cITSWantTreeManager>(mDefinitions.object);
        for (uint32_t number = 1; trees->LoadTreesFromFile(number); ++number) {
            DirectoryList directories;
            appinit::GetAppOptionList(kWantsFolderOption, &directories, 1, 0, 0xffffffffu);
            cRZString base;
            base.Sprintf("%sTest%ctest%d", directories.back().c_str(), '\\', number);
            cRZString resultPath(base);
            resultPath.mString.append("_result.csv");

            bool matches = LoadTestWants(&resultPath, &expected, &wantSlots, &fearSlots);
            if (matches) {
                cRZString historyPath(base);
                historyPath.mString.append("_history.csv");
                WantRefList history;
                mHistoryStore->Clear();
                mHistoryStore->SyncTick();
                WantInstanceParam none{};
                auto *const defaultMemory = new cTSWantInstance(0, kDefaultMemoryGuid, &none, nullptr, nullptr);
                mHistoryStore->AddMemory(As<ifaces::cITSWantInstance>(static_cast<cITSWantInstance *>(defaultMemory)));
                matches = LoadTestWants(&historyPath, &history, &wantSlots, &fearSlots);
                // A refused file (missing or too new) returns before its rows are read: nothing is added then.
                AddLoadedMemories(mHistoryStore, history);
            }
            if (matches) {
                ChooseTestWants(&results);
                matches = expected.Size() == results.Size();
                for (uint32_t i = 0; matches && i < expected.Size(); ++i) {
                    cITSWantInstance *const want = expected.At(i);
                    cITSWantInstance *const result = results.At(i);
                    if (!want->Equals(result)) matches = false;
                    else {
                        const bool chosen = result->IsLocked();
                        matches = want->IsLocked() == chosen;
                    }
                }
                if (!matches) {
                    cRZString failedPath(base);
                    failedPath.mString.append("_failed.csv");
                    resultPath.mString.assign(failedPath.mString);
                    SaveTestWants(&resultPath, &results, wantSlots, fearSlots);
                }
            }
            passed = passed && matches;
        }
        trees->Reload();
        mHistoryStore->Clear();
        mHistoryStore = nullptr;
    }
    return passed;
}

// Slot 60: the sim's memories replaced by those of "<first name><id>_history.csv" (the working directory's).
void cTSWantSimulator::LoadMemoryHistory(int16_t simId)
{
    FlushUpdates();
    ifaces::cITSNeighbor *const neighbor = TSGlobals()->GetNeighborManager()->GetNeighbor(simId, 1);
    if (!neighbor) return;

    cRZString name;
    neighbor->GetPersonData()->GetFirstName(&name);
    cRZString path;
    path.Sprintf(kHistoryFileFormat, name.ToChar(), static_cast<int>(simId));
    WantRefList history;
    ResetMemories(simId);
    mHistoryStore = GetMemoryStore(simId);
    int32_t wantSlots, fearSlots; // read and not used
    LoadTestWants(&path, &history, &wantSlots, &fearSlots);
    AddLoadedMemories(mHistoryStore, history);
    mHistoryStore = nullptr;
}

// Slot 61: the sim's memories, oldest first, written to "<first name><id>_history.csv", which is then opened.
void cTSWantSimulator::SaveMemoryHistory(int16_t simId)
{
    FlushUpdates();
    ifaces::cITSNeighbor *const neighbor = TSGlobals()->GetNeighborManager()->GetNeighbor(simId, 1);
    if (!neighbor) return;
    if (!mMemoryStores.contains(simId)) RestoreSimWants(static_cast<uint32_t>(simId));

    cRZString name;
    neighbor->GetPersonData()->GetFirstName(&name);
    cRZString path;
    path.Sprintf(kHistoryFileFormat, name.ToChar(), static_cast<int>(simId));
    mHistoryStore = GetMemoryStore(simId);

    MemoryList memories;
    mHistoryStore->CollectMemories(&memories, false);
    WantRefList history;
    history.AssignFromMemoryNodes(memories.head->next, memories.head);
    history.Sort(&WantCompareByIdAsc);
    const uint32_t fearSlots = mFears[simId].Size();
    const uint32_t wantSlots = mWants[simId].Size();
    SaveTestWants(&path, &history, static_cast<int32_t>(wantSlots), static_cast<int32_t>(fearSlots));
    mHistoryStore = nullptr;

    auto *const debugger = As<DebuggerService>(treesim::DebugService());
    if (debugger && !debugger->SuppressesReports()) {
        {
            const cRZString quote("\"");
            path.Insert(0, *quote.AsInterface());
        }
        {
            const cRZString quote("\"");
            path.Insert(path.Strlen(), *quote.AsInterface());
        }
        ShellExecuteA(nullptr, "open", path.ToChar(), nullptr, nullptr, SW_SHOWNORMAL);
    }
}
