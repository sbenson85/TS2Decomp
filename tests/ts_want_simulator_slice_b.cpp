// Differential tests for the want tree test tools of cTSWantSimulator (lane 261221as, src/ts/cTSWantSimulatorSliceB.cpp).
//
// Side 0 is the original RVA on a simulator carrying copies of the game's vtables, side 1 ours on one carrying ours
// (tests/ts_want_simulator_shape.h). The files, directories, memory stores, the update run's three stages (0x4978e0,
// 0x492160, 0x495650), the globals and the shell are stand-ins with seeded answers; the want instances are real, from the
// image's pool, and so are the lists, the strings and the sort. After every case the calls, the results, the bytes written,
// the simulator's fields and lists, every want in them, the reference counts and what is still allocated are compared.
//
// Narrowings (docs/verification.md):
//   - 0x493730 builds each want's parameter on the stack and leaves its two padding bytes (+0x0a) as they were: kind,
//     value and extra are compared, not the padding.
//   - Definition getters (GetId, IsFear, ...) have no side effects: how often each side asks is not compared.
//   - 0x4908e0 with no file in the wants folder appends whatever the listing's head node holds, ours nothing (DEVIATION(ub-fix)): the cases
//     always list at least one file there.
//   - Only al is the result of the functions returning bool.
//   - 0x48ca60 hands RestoreSimWants (slot 7) the whole dword it was called with, whose high half is the caller's: slot 7
//     reads the low half only (0x493510), which is what is compared.
#include "cas_body_part_system.h" // bpt::Env
#include "code_patch.h"
#include "difftest.h"
#include "rz_fixed_pool.h"
#include "ts_persist_world.h" // pworld::Patches
#include "ts_want_simulator_shape.h"

#include "app/AppInit.h"
#include "app/SpecialFolders.h"
#include "gz/cGZAny.h"
#include "ifaces/GscObjectTableStub.h"
#include "ifaces/NbrPersonDataStub.h"
#include "ifaces/cITSGlobalsStub.h"
#include "ifaces/cITSNeighborManagerStub.h"
#include "ifaces/cITSNeighborStub.h"
#include "ifaces/cITSPersonStub.h"
#include "rz/DirectoryScan.h"
#include "rz/cRZString.h"
#include "rz/cRZTextFile.h"
#include "ts/cTSWantDefinition.h"
#include "ts/cTSWantInstance.h"
#include "ts/cTSWantTreeManager.h"

#include <bit>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <list>
#include <map>
#include <random>
#include <string>
#include <vector>

#include <malloc.h>

namespace wantsliceb {

using W = cTSWantSimulator;
using Rng = std::mt19937;
using DirectoryList = std::list<GZString, GZServiceAllocator<GZString>>;

constexpr char kWantsDir[] = "D:\\wants\\";
constexpr uint32_t kGuids = 6;    // guids 100..105 have definitions, 103..105 are fears
constexpr uint32_t kUnknown = 77; // a guid without one

std::vector<std::string> gLog;
std::map<std::string, std::string> gWritten;
void Log(const char *format, ...)
{
    difftest::NotCounted untracked;
    char text[512];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof text, format, args);
    va_end(args);
    gLog.emplace_back(text);
}

[[noreturn]] void NotAFake(const char *iface, const char *slot)
{
    std::fprintf(stderr, "wantsliceb: %s::%s called\n", iface, slot);
    std::fflush(stderr);
    std::abort();
}
#define SLICEB_UNASKED [[noreturn]] void Unasked(const char *iface, const char *slot) const { NotAFake(iface, slot); }

// ---- a want of a file or of the candidates ----
struct Row {
    uint32_t guid, kind, value, id;
    int16_t extra;
    bool locked, transient;
};

struct Scenario {
    std::vector<Row> rows;        // the candidates of an update run
    std::vector<Row> history;     // the memories a store collects
    std::map<std::string, std::vector<std::string>> files; // path -> lines; a path not here does not open
    std::vector<std::string> noWrite; // path suffixes whose Open for writing fails
    std::vector<std::string> wantsFolder;
    uint32_t trees = 1, treeFiles = 0, testCases = 0, gatherCalls = 1;
    bool person = true, neighbor = true, store = true, stored = true, debugger = true, suppresses = false, copies = true;
    int16_t simId = 5;
    std::string name = "Bob";
    int32_t tick = 1000;
    uint32_t wantCount = 4, fearCount = 3;
};
Scenario gCase;

// ---- fakes ----
struct FakeDefinition : cITSWantDefinition {
    uint32_t id = 0;
    int32_t refs = 1;
    uint8_t fear = 0;
    cRZString text{""};
    cGZPersistResourceKey icon = {};
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return static_cast<uint32_t>(++refs); }
    uint32_t Release() override { return static_cast<uint32_t>(--refs); }
    uint32_t GetId() override { return id; }
    cRZString *GetName() override { return &text; }
    cRZString *GetCategory() override { return &text; }
    int32_t GetScore() override { return static_cast<int32_t>(id) * 3; }
    int32_t GetInfluence() override { return static_cast<int32_t>(id) * 5; }
    uint8_t IsFear() override { return fear; }
    uint32_t GetLevel() override { return 0; }
    cGZPersistResourceKey *GetPrimaryIcon() override { return &icon; }
    cGZPersistResourceKey *GetSecondaryIcon() override { return &icon; }
    void GetString(uint32_t, cIGZString *) override {}
    cRZString *GetCheckTree() override { return &text; }
    cRZString *GetFeedbackTree() override { return &text; }
    cRZString *GetSimArrayTree() override { return &text; }
    uint32_t GetObjectType() override { return 0; }
    uint32_t GetIntegerOperator() override { return 0; }
    int32_t GetIntegerMultiplier() override { return 0; }
    uint32_t GetGameVersionFlags() override { return 0; }
    void WriteProperties(cIGZPropertySetString *) override {}
    void ReadProperties(cIGZPropertySetString *) override {}
};

struct FakeTrees : cITSWantTreeManager {
    WantTreeRefMap trees, definitions;
    FakeDefinition known[kGuids + 1];
    FakeTrees()
    {
        for (uint32_t i = 0; i <= kGuids; ++i) {
            known[i].id = i < kGuids ? 100 + i : kDefaultMemoryGuid;
            known[i].fear = i >= 3 && i < kGuids;
        }
    }
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool Init() override { return true; }
    bool Shutdown() override { return true; }
    cIGZUnknown *GetDefinition(uint32_t guid) override
    {
        for (FakeDefinition &d : known)
            if (d.id == guid) return &d;
        return nullptr;
    }
    WantTreeRefMap *GetTrees() override { return &trees; }
    WantTreeRefMap *GetDefinitions() override { return &definitions; }
    bool LoadTreesFromFile(uint32_t number) override
    {
        Log("LoadTreesFromFile %u", number);
        return number <= gCase.testCases;
    }
    bool Reload() override
    {
        Log("Reload");
        return true;
    }
};
FakeTrees *gTrees;

struct FakePersonData : ifaces::NbrPersonDataStub<FakePersonData> {
    SLICEB_UNASKED
    bool GetFirstName(void *text) override
    {
        Log("GetFirstName");
        const cRZString name(gCase.name);
        static_cast<cRZString *>(text)->AsInterface()->Copy(*const_cast<cRZString &>(name).AsInterface());
        return true;
    }
};
FakePersonData gPersonData;
struct FakeNeighbor : ifaces::cITSNeighborStub<FakeNeighbor> {
    SLICEB_UNASKED
    int32_t refs = 1;
    void vf1_cITSNeighbor() override { ++refs; } // AddRef / Release
    void vf2_cITSNeighbor() override { --refs; }
    ifaces::NbrPersonData *GetPersonData() override { return &gPersonData; }
};
FakeNeighbor gNeighbor;
struct FakePerson : ifaces::cITSPersonStub<FakePerson> {
    SLICEB_UNASKED
    int32_t refs = 1;
    uint32_t AddRef() override { return static_cast<uint32_t>(++refs); }
    uint32_t Release() override { return static_cast<uint32_t>(--refs); }
    uint16_t GetSimRow() override { return static_cast<uint16_t>(gCase.simId); }
};
FakePerson gPerson;
struct FakeNeighborManager : ifaces::cITSNeighborManagerStub<FakeNeighborManager> {
    SLICEB_UNASKED
    ifaces::cITSNeighbor *GetNeighbor(int32_t id, uint8_t flag) override
    {
        Log("GetNeighbor %d %u", id, flag);
        return gCase.neighbor ? &gNeighbor : nullptr;
    }
};
FakeNeighborManager gNeighborManager;
struct FakeObjectTable : ifaces::GscObjectTableStub<FakeObjectTable> {
    SLICEB_UNASKED
    ifaces::cITSPerson *GetSelectedPerson() override
    {
        Log("GetSelectedPerson");
        return gCase.person ? &gPerson : nullptr;
    }
};
FakeObjectTable gObjectTable;
W *gSim;
struct FakeGlobals : ifaces::cITSGlobalsStub<FakeGlobals> {
    SLICEB_UNASKED
    ifaces::cITSWantSimulator *GetWantFearService() override { return reinterpret_cast<ifaces::cITSWantSimulator *>(gSim); }
    ifaces::cITSNeighborManager *GetNeighborManager() override { return &gNeighborManager; }
    ifaces::GscObjectTable *GetObjectTable() override { return &gObjectTable; }
};
FakeGlobals gGlobals;

void *gDebuggerVt[8];
struct FakeDebugger {
    void **vtable = gDebuggerVt;
} gDebugger;
bool __fastcall SuppressesStand(void *, void *) { return gCase.suppresses; }

int __stdcall ShellStand(void *, const char *verb, const char *file, const char *parameters, const char *directory, int show)
{
    Log("ShellExecute %s [%s] %d %d %d", verb, file, parameters != nullptr, directory != nullptr, show);
    return 42;
}

// ---- wants ----
cTSWantInstance *NewWant(const Row &row)
{
    WantInstanceParam param{};
    param.kind = row.kind, param.value = row.value, param.extra = row.extra;
    auto *want = new cTSWantInstance(0, row.guid, &param, nullptr, nullptr);
    want->SetId(row.id);
    want->SetLocked(row.locked);
    want->SetTransient(row.transient);
    return want;
}
void Dump(const char *what, cITSWantInstance *want)
{
    if (!want) return Log("%s null", what);
    want->AddRef();
    const uint32_t refs = want->Release();
    const WantInstanceParam *p = want->GetParam();
    Log("%s guid %u kind %u value %u extra %d id %u locked %d transient %d sim %d refs %u", what, want->GetGuid(), p->kind,
        p->value, p->extra, want->GetId(), want->IsLocked(), want->IsTransient(), want->GetSimId(), refs);
}
void DumpList(const char *what, const WantRefList &list)
{
    Log("%s size %u", what, list.Size());
    for (uint32_t i = 0; i < list.Size(); ++i) Dump(what, list.At(i));
}

// ---- the memory store ----
alignas(WantMemoryStore) unsigned char gStoreBytes[sizeof(WantMemoryStore)];
WantMemoryStore *Store() { return reinterpret_cast<WantMemoryStore *>(gStoreBytes); }
std::vector<cITSWantInstance *> gHeld; // what AddMemory was given
const char *Which(const void *store) { return !store ? "null" : store == gStoreBytes ? "sim" : "new"; }
void DropHeld()
{
    for (cITSWantInstance *want : gHeld) want->Release();
    difftest::NotCounted untracked;
    gHeld.clear();
}
WantMemoryStore *__fastcall StoreConstruct(WantMemoryStore *self, void *)
{
    Log("Construct");
    self->lastTick = 0x3fffffff, self->nextId = 0;
    return self;
}
// The store a test run made is destroyed while its block is still allocated.
void __fastcall StoreDestruct(WantMemoryStore *self, void *)
{
    Log("Destruct %s allocated %d", Which(self), self == Store() || HeapValidate(GetProcessHeap(), 0, self) != 0);
}
void __fastcall StoreClear(WantMemoryStore *self, void *)
{
    Log("Clear %s", Which(self));
    DropHeld();
}
void __fastcall StoreSync(WantMemoryStore *self, void *) { Log("SyncTick %s", Which(self)); }
void __fastcall StoreAdd(WantMemoryStore *self, void *, ifaces::cITSWantInstance *want)
{
    cITSWantInstance *const w = As<cITSWantInstance>(want);
    Log("AddMemory %s", Which(self));
    w->AddRef(); // before the dump: a new want has no reference yet
    Dump("memory", w);
    difftest::NotCounted untracked;
    gHeld.push_back(w);
}
void __fastcall StoreCollect(WantMemoryStore *self, void *, MemoryList *out, bool all)
{
    Log("CollectMemories %s %d", Which(self), all);
    for (const Row &row : gCase.history) out->Append(As<ifaces::cITSWantInstance>(static_cast<cITSWantInstance *>(NewWant(row))));
}
int32_t __fastcall StoreAdvance(WantMemoryStore *self, void *)
{
    Log("AdvanceToTick %s", Which(self));
    return gCase.tick;
}
void __fastcall StoreRestart(WantMemoryStore *self, void *, int32_t id) { Log("RestartIds %s %d", Which(self), id); }

// ---- the update run ----
// The two bytes after the update's sim id, which nothing writes.
uint16_t &ContextPadding(W *w) { return reinterpret_cast<uint16_t *>(&w->mUpdateContext)[1]; }
uint32_t gGathers;
bool __fastcall StandGather(W *w, void *, uint32_t budget)
{
    Log("Gather %u paused %u range %u priority %u sim %u be %u person %d neighbor %d attributes %u store %s clock %u "
        "previous %u %u candidates %u tree %d",
        budget, w->mPaused, w->mUnidentified110, w->mPendingPriority, w->mUpdateContext.simId, ContextPadding(w),
        w->mUpdateContext.person != nullptr,
        w->mUpdateContext.neighbor != nullptr,
        std::bit_cast<uint32_t>(w->mUpdateContext.attributes), Which(w->mCurrentStore), w->mUpdateClock,
        w->mPreviousWants.Size(), w->mPreviousFears.Size(), w->mCandidates.Size(),
        w->mNextTree == gTrees->trees.begin());
    DumpList("previous wants", w->mPreviousWants);
    DumpList("previous fears", w->mPreviousFears);
    if (++gGathers < gCase.gatherCalls) return false;
    for (const Row &row : gCase.rows) w->mCandidates.PushBack(NewWant(row));
    return true;
}
void __fastcall StandScore(W *w, void *, WantSimContext *context, WantRefList *list)
{
    Log("Score %d %d", context == &w->mUpdateContext, list == &w->mCandidates);
}
// Gives the candidates marked locked a slot: fears to the fears, the rest to the wants.
void __fastcall StandChoose(W *w, void *, WantSimContext *context, WantRefList *candidates, WantRefList *wants,
                            WantRefList *fears, bool a, bool b, bool c)
{
    Log("Choose %d %d %u %u %d %d %d paused %u range %u", context == &w->mUpdateContext,
        candidates == &w->mCandidates, wants->Size(), fears->Size(), a, b, c, w->mPaused, w->mUnidentified110);
    uint32_t nextWant = 0, nextFear = 0;
    for (uint32_t i = 0; i < candidates->Size() && i < gCase.rows.size(); ++i) {
        if (!gCase.rows[i].locked) continue;
        const bool fear = gCase.rows[i].guid >= 103 && gCase.rows[i].guid < 100 + kGuids;
        WantRefList *to = fear ? fears : wants;
        uint32_t &next = fear ? nextFear : nextWant;
        if (next < to->Size()) to->SetAt(next++, candidates->At(i));
    }
    // The slots may come back shorter or longer: ChooseTestWants brings them back to four and three.
    if (gCase.tick % 5 == 1 && wants->Size() > 1) ResizeCounted(wants, 1);
    if (gCase.tick % 7 == 2 && fears->Size() > 1) ResizeCounted(fears, 1);
    if (gCase.tick % 3 == 0 && candidates->Size() > 0) {
        for (uint32_t i = 0; i < 2; ++i) wants->PushBack(candidates->At(0)), fears->PushBack(candidates->At(0));
    }
    // ChooseTestWants must unlock what was not given a slot and lock what was.
    for (uint32_t i = 0; i < candidates->Size(); ++i) candidates->At(i)->SetLocked(i % 2 == 0);
}

// ---- files and directories ----
bool __cdecl StandOptions(uint32_t id, void *list, uint32_t a, uint32_t b, int32_t mask)
{
    Log("GetAppOptionList %08x %u %u %d", id, a, b, mask);
    auto *const out = static_cast<DirectoryList *>(list);
    for (const std::string &dir : gCase.wantsFolder) out->emplace_back(dir.c_str());
    return true;
}
bool __fastcall StandScan(DirectoryScan *self, void *)
{
    Log("Scan %s", self->mDirectory.mString.c_str());
    return true;
}
bool __fastcall StandListFiles(DirectoryScan *self, void *, dscan::PathList *out)
{
    Log("ListFiles %s %d %d", self->mDirectory.mString.c_str(), self->mKeepDot, self->mKeepDotDot);
    for (const char *file : {"first.xml", "second.xml"}) {
        const cRZString name(file);
        out->emplace_back(name);
    }
    return true;
}
uint8_t __cdecl StandEnsure(cRZString *path)
{
    Log("EnsureDirectory %s", path->mString.c_str());
    return 1;
}
bool __cdecl StandExists(const cIGZString &path)
{
    const std::string text = path.ToChar();
    Log("PathExists %s", text.c_str());
    for (uint32_t n = 1; n <= gCase.treeFiles; ++n) {
        difftest::NotCounted untracked;
        if (text == std::string(kWantsDir) + "Test\\test" + std::to_string(n) + "_tree.xml") return true;
    }
    return false;
}
bool __cdecl StandCopy(const cIGZString &from, const cIGZString &to, uint8_t overwrite)
{
    Log("CopyPath %s %s %u", from.ToChar(), to.ToChar(), overwrite);
    return gCase.copies;
}
std::map<const void *, size_t> gRead;
bool __fastcall StandOpen(cRZFile *self, void *, uint32_t access, uint32_t creation, uint32_t sharing)
{
    const std::string &path = self->mPath.mString;
    Log("Open %s %u %u %u", path.c_str(), access, creation, sharing);
    difftest::NotCounted untracked;
    gRead[self] = 0;
    if (access == 1) return gCase.files.count(path) != 0;
    for (const std::string &suffix : gCase.noWrite)
        if (path.size() >= suffix.size() && path.compare(path.size() - suffix.size(), suffix.size(), suffix) == 0) return false;
    gWritten[path].clear();
    return true;
}
bool __fastcall StandReadLine(cRZTextFile *self, void *, cIGZString &out)
{
    const std::vector<std::string> &lines = gCase.files[self->mPath.mString];
    const size_t at = gRead[self]++;
    Log("ReadLine %zu", at);
    const cRZString line(at < lines.size() ? lines[at] : std::string());
    out.Copy(*const_cast<cRZString &>(line).AsInterface());
    return at < lines.size();
}
bool __fastcall StandWrite(cRZFile *self, void *, const void *data, uint32_t length)
{
    difftest::NotCounted untracked;
    gWritten[self->mPath.mString].append(static_cast<const char *>(data), length);
    return true;
}
bool __fastcall StandClose(cRZFile *self, void *)
{
    Log("Close %s", self->mPath.mString.c_str());
    return true;
}

// ---- the simulator's slots the tools use ----
// The queued updates the flush runs leave copies of their sims' slots behind.
void __fastcall SlotFlush(W *w, void *)
{
    Log("FlushUpdates");
    w->mMap50[3];
    w->mMap58[4];
}
void __fastcall SlotReset(W *, void *, int16_t simId) { Log("ResetMemories %d", simId); }
uint8_t __fastcall SlotRestore(W *w, void *, uint32_t simId)
{
    Log("RestoreSimWants %u", simId & 0xffff);
    w->mMemoryStores[static_cast<int16_t>(simId)] = Store();
    return 1;
}
WantMemoryStore *__fastcall StandStore(W *, void *, int16_t simId)
{
    Log("GetMemoryStore %d", simId);
    return gCase.store ? Store() : nullptr;
}

// ---- the instance pool 0x1015d58 on pages of ours ----
class PoolScope {
public:
    explicit PoolScope(difftest::Context &ctx) : mPool(ctx.image.At<GamePool>(0x1015d58)), mSaved(*mPool)
    {
        sVt[0] = reinterpret_cast<void *>(&AllocBlock);
        sVt[1] = reinterpret_cast<void *>(&FreeBlock);
        sVt[2] = reinterpret_cast<void *>(&NewPage);
        sVt[3] = reinterpret_cast<void *>(&FreePage);
        mArena = static_cast<uint8_t *>(_aligned_malloc(kPages * kPage, kPage));
        sActive = this;
        Reset();
    }
    ~PoolScope()
    {
        std::memcpy(static_cast<void *>(mPool), &mSaved, sizeof mSaved);
        _aligned_free(mArena);
        sActive = nullptr;
    }
    PoolScope(const PoolScope &) = delete;
    PoolScope &operator=(const PoolScope &) = delete;
    void Reset()
    {
        mUsed = 0;
        mPool->vtable = sVt;
        mPool->mFull = nullptr;
        mPool->mCurrent = NewPage(nullptr, nullptr);
    }
    int32_t Live() const
    {
        int32_t live = 0;
        for (uint32_t i = 0; i < mUsed; ++i) live += static_cast<int32_t>(PageAt(i)->used & 0xffff);
        return live;
    }

private:
    static constexpr uint32_t kPages = 32, kPage = 0x1000, kBlocks = 68, kBlock = 0x3c;
    static inline PoolScope *sActive = nullptr;
    static inline void *sVt[4] = {};
    GamePool *mPool;
    GamePool mSaved;
    uint8_t *mArena = nullptr;
    uint32_t mUsed = 0;

    RZFixedPage *PageAt(uint32_t i) const { return reinterpret_cast<RZFixedPage *>(mArena + i * kPage); }
    using Common = rz::cRZFastFixedAllocator2Common;
    using Sized = rz::cRZFastFixedAllocator2<kBlock>;
    static void *__fastcall AllocBlock(void *pool, void *) { return static_cast<Common *>(pool)->Common::Alloc(); }
    static void __fastcall FreeBlock(void *pool, void *, void *block) { static_cast<Sized *>(pool)->Sized::Free(block); }
    static RZFixedPage *__fastcall NewPage(void *, void *)
    {
        PoolScope *const s = sActive;
        if (s->mUsed == kPages) std::abort(); // the cases are far smaller
        RZFixedPage *const page = s->PageAt(s->mUsed++);
        page->next = page->prev = page;
        page->used = 0;
        uint8_t *const first = reinterpret_cast<uint8_t *>(page) + 0x10;
        page->freeList = first;
        for (uint32_t i = 0; i < kBlocks; ++i) {
            void *const next = i + 1 < kBlocks ? first + (i + 1) * kBlock : nullptr;
            std::memset(first + i * kBlock, 0xcd, kBlock);
            std::memcpy(first + i * kBlock, &next, sizeof next);
        }
        return page;
    }
    static void __fastcall FreePage(void *, void *, RZFixedPage *) {}
};

// ---- the world ----
struct Cell {
    void **at;
    void *saved;
    Cell(difftest::Context &ctx, uint32_t rva, void *value) : at(ctx.image.At<void *>(rva)), saved(*at) { *at = value; }
    ~Cell() { *at = saved; }
    Cell(const Cell &) = delete;
    Cell &operator=(const Cell &) = delete;
};

struct World {
    bpt::Env env;
    pworld::Patches p;
    PoolScope pool;
    FakeTrees trees;
    Cell globals;
    alignas(8) unsigned char simBuffer[sizeof(W)];
    // The shell: the image's import cell, and the function our import reaches.
    void **shellCell;
    void *savedShell;
    DWORD protect = 0;
    shape::CodePatch shell;

    explicit World(difftest::Context &ctx)
        : env(ctx), pool(ctx), globals(ctx, 0x10cc288, static_cast<ifaces::cITSGlobals *>(&gGlobals)),
          shellCell(ctx.image.At<void *>(0xd9a484)),
          shell(reinterpret_cast<void *>(GetProcAddress(GetModuleHandleA("shell32.dll"), "ShellExecuteA")),
                reinterpret_cast<const void *>(&ShellStand))
    {
        VirtualProtect(shellCell, 4, PAGE_READWRITE, &protect);
        savedShell = *shellCell;
        *shellCell = reinterpret_cast<void *>(&ShellStand);
        gTrees = &trees;
        gDebuggerVt[5] = reinterpret_cast<void *>(&SuppressesStand);
        p.Heap();
        p.Both(0x48d650, &W::GetMemoryStore, &StandStore);
        p.Both(0x5509c0, &WantMemoryStore::Construct, &StoreConstruct);
        p.Both(0x550b70, &WantMemoryStore::Destruct, &StoreDestruct);
        p.Both(0x5516d0, &WantMemoryStore::Clear, &StoreClear);
        p.Both(0x551360, &WantMemoryStore::SyncTick, &StoreSync);
        p.Both(0x550cb0, &WantMemoryStore::AddMemory, &StoreAdd);
        p.Both(0x550d80, &WantMemoryStore::CollectMemories, &StoreCollect);
        p.Both(0x551320, &WantMemoryStore::AdvanceToTick, &StoreAdvance);
        p.Both(0x5516a0, &WantMemoryStore::RestartIds, &StoreRestart);
        p.Both(0x4978e0, &W::GatherCandidates, &StandGather);
        p.Both(0x492160, &W::ScoreCandidates, &StandScore);
        p.Both(0x495650, &W::ChooseWants, &StandChoose);
        p.Both(0x1d0c60, &appinit::GetAppOptionList, &StandOptions);
        p.Both(0x1c5896, &DirectoryScan::Scan, &StandScan);
        p.Both(0x1c5bbd, &DirectoryScan::ListFiles, &StandListFiles);
        p.Both(0x1c5031, &folders::EnsureDirectory, &StandEnsure);
        p.Both(0x1c1242, &cRZFile::PathExists, &StandExists);
        p.Both(0x1c0ff8, &cRZFile::CopyPath, &StandCopy);
        p.Both(0x1c401a, shape::OurVirtualBody<cRZTextFile>(&cRZTextFile::Open), &StandOpen);
        p.Both(0x1c408f, static_cast<bool (cRZTextFile::*)(cIGZString &)>(&cRZTextFile::ReadLine), &StandReadLine);
        p.Both(0x1c3bec, shape::OurVirtualBody<cRZFile>(&cRZFile::Write), &StandWrite);
        p.Both(0x1c0faa, shape::OurVirtualBody<cRZFile>(&cRZFile::Close), &StandClose);
        wantshape::ClearPatches();
        wantshape::gPatch[0][7] = reinterpret_cast<void *>(&SlotRestore);
        wantshape::gPatch[0][45] = reinterpret_cast<void *>(&SlotReset);
        wantshape::gPatch[0][55] = reinterpret_cast<void *>(&SlotFlush);
    }
    ~World()
    {
        wantshape::ClearPatches();
        *shellCell = savedShell;
        VirtualProtect(shellCell, 4, protect, &protect);
    }
    World(const World &) = delete;
    World &operator=(const World &) = delete;
};

// ---- the cases ----
uint32_t AnyGuid(Rng &rng) { return 100 + rng() % kGuids; }
Row AnyRow(Rng &rng, bool unknown)
{
    Row row{};
    row.guid = unknown && rng() % 6 == 0 ? kUnknown : AnyGuid(rng);
    row.kind = rng() % 7;
    row.value = rng() % 4 ? rng() % 5 : rng() % 100000;
    row.extra = static_cast<int16_t>(rng() % 3 ? rng() % 4 : -int(rng() % 1000));
    row.id = rng() % 3 ? rng() % 50 : 0;
    row.locked = rng() % 2 == 0;
    row.transient = rng() % 5 == 0;
    return row;
}
std::string Line(const Row &row)
{
    char text[128];
    std::snprintf(text, sizeof text, "0x%08x,%u,%u,%d,%u,%s", row.guid, row.kind, row.value, row.extra, row.id,
                  row.locked ? "*" : "");
    return text;
}
std::vector<std::string> FileOf(Rng &rng, const std::vector<Row> &rows)
{
    const uint32_t version = rng() % 8 == 0 ? rng() % 4 : 2;
    std::string header = "Test Wants,Version," + std::to_string(version) + ",Clock," + std::to_string(rng() % 2000);
    if (version >= 2 || rng() % 3 == 0)
        header += ",Wants," + std::to_string(rng() % 6) + ",Fears," + std::to_string(rng() % 5);
    std::vector<std::string> lines{header, "Want ID,Type,Subject,Number,Achievement,In UI"};
    for (const Row &row : rows) lines.push_back(Line(row));
    return lines;
}
Scenario AnyCase(uint32_t seed)
{
    Rng rng(seed * 7919 + 3);
    Scenario c;
    c.wantsFolder = {"C:\\other\\", kWantsDir};
    for (uint32_t i = 0, n = rng() % 6; i < n; ++i) c.rows.push_back(AnyRow(rng, true));
    for (uint32_t i = 0, n = rng() % 5; i < n; ++i) c.history.push_back(AnyRow(rng, false));
    c.trees = rng() % 8 == 0 ? rng() % 3 : 1;
    c.treeFiles = rng() % 4;
    c.testCases = rng() % 4;
    c.gatherCalls = 1 + rng() % 3;
    c.person = rng() % 8 != 0;
    c.neighbor = rng() % 8 != 0;
    c.store = rng() % 16 != 0;
    c.stored = rng() % 2 == 0;
    c.debugger = rng() % 4 != 0;
    c.suppresses = rng() % 3 == 0;
    c.copies = rng() % 4 != 0;
    c.simId = static_cast<int16_t>(rng() % 3 ? rng() % 1000 : -int(rng() % 100));
    c.name = rng() % 4 ? "Bob" : "";
    c.tick = static_cast<int32_t>(rng() % 100000);
    c.wantCount = rng() % 6;
    c.fearCount = rng() % 5;
    if (rng() % 6 == 0) {
        static const char *const kSuffixes[] = {"_history.csv", "_result.csv", "_failed.csv"};
        c.noWrite.push_back(kSuffixes[rng() % 3]);
    }
    return c;
}
// The test files of slot 59: what an update run over the case's candidates gives, now and then with something else.
void AddTestFiles(Scenario &c, uint32_t seed)
{
    Rng rng(seed * 31 + 11);
    for (uint32_t number = 1; number <= c.testCases; ++number) {
        const std::string base = std::string(kWantsDir) + "Test\\test" + std::to_string(number);
        std::vector<Row> expected = c.rows;
        for (Row &row : expected) {
            const bool known = row.guid != kUnknown;
            row.locked = row.locked && known;
            if (row.locked) { // the slots there are
                const bool fear = row.guid >= 103;
                uint32_t before = 0;
                for (const Row &other : expected) {
                    if (&other == &row) break;
                    before += other.locked && (other.guid >= 103) == fear;
                }
                row.locked = before < (fear ? 3u : 4u);
            }
        }
        if (rng() % 3 == 0) {
            if (!expected.empty() && rng() % 2) {
                Row &row = expected[rng() % expected.size()];
                if (rng() % 2) row.locked = !row.locked;
                else row.guid = AnyGuid(rng);
            } else if (rng() % 2 && !expected.empty()) expected.pop_back();
            else expected.push_back(AnyRow(rng, true));
        }
        if (rng() % 8) c.files[base + "_result.csv"] = FileOf(rng, expected);
        std::vector<Row> history = c.history;
        if (rng() % 2) history.push_back({kDefaultMemoryGuid, 0, 0, 0, 0, false, false});
        if (rng() % 8) c.files[base + "_history.csv"] = FileOf(rng, history);
    }
}

// The cases must reach what they are about: each entry is a set of texts one case's calls hold together.
using Reached = std::vector<std::vector<const char *>>;
bool Holds(const std::vector<std::string> &log, const char *text)
{
    for (const std::string &line : log)
        if (line.find(text) != std::string::npos) return true;
    return false;
}

// Both sides of `cases` seeds of `body`; what is left allocated afterwards is a failure.
template <class Prepare, class Body>
void ForSeeds(difftest::Context &ctx, World &world, const char *what, uint32_t cases, const Reached &reach, Prepare prepare,
              Body body)
{
    std::vector<uint32_t> reached(reach.size());
    for (uint32_t seed = 0; seed < cases; ++seed) {
        ++ctx.cases;
        gCase = AnyCase(seed);
        prepare(seed);
        std::vector<std::string> logs[2];
        std::map<std::string, std::string> written[2];
        for (int side = 0; side < 2; ++side) {
            wantshape::gRoute = side;
            gLog.clear(), gWritten.clear(), gRead.clear();
            gGathers = 0;
            gPerson.refs = gNeighbor.refs = 1;
            for (FakeDefinition &d : world.trees.known) d.refs = 1;
            world.trees.trees.clear();
            for (uint32_t i = 0; i < gCase.trees; ++i) world.trees.trees[i + 1];
            world.pool.Reset();
            Cell debugger(ctx, 0x10cc294, gCase.debugger ? &gDebugger : nullptr);
            difftest::AllocationCounter counter;
            {
                W *const w = wantshape::Construct(world.simBuffer);
                gSim = w;
                w->mDefinitions.object = &world.trees;
                w->mHistoryStore = Store();
                body(side, w);
                Log("fields paused %u range %u priority %u sim %u be %u attributes %u current %s clock %u tree %d history %s",
                    w->mPaused, w->mUnidentified110, w->mPendingPriority, w->mUpdateContext.simId, ContextPadding(w),
                    std::bit_cast<uint32_t>(w->mUpdateContext.attributes), Which(w->mCurrentStore), w->mUpdateClock,
                    w->mNextTree == world.trees.trees.begin(), Which(w->mHistoryStore));
                DumpList("previous wants", w->mPreviousWants);
                DumpList("previous fears", w->mPreviousFears);
                DumpList("candidates", w->mCandidates);
                Log("maps %zu %zu %zu", w->mMap50.size(), w->mMap58.size(), w->mMemoryStores.size());
                for (cITSWantInstance *want : gHeld) Dump("held", want);
                DropHeld();
                w->mMemoryStores.clear();
                wantshape::Destroy(w);
                gSim = nullptr;
            }
            Log("refs %d %d live %d", gPerson.refs, gNeighbor.refs, world.pool.Live());
            if (counter.Blocks() != 0) ctx.Fail("%s seed %u side %d: %d blocks left", what, seed, side, int(counter.Blocks()));
            logs[side] = gLog;
            written[side] = gWritten;
        }
        wantshape::gRoute = 0;
        for (size_t i = 0; i < reach.size(); ++i) {
            bool all = true;
            for (const char *text : reach[i]) all = all && Holds(logs[0], text);
            reached[i] += all;
        }
        if (logs[0] != logs[1]) {
            size_t i = 0;
            while (i < logs[0].size() && i < logs[1].size() && logs[0][i] == logs[1][i]) ++i;
            ctx.Fail("%s seed %u: call %zu of %zu / %zu: '%s' vs '%s'", what, seed, i, logs[0].size(), logs[1].size(),
                     i < logs[0].size() ? logs[0][i].c_str() : "-", i < logs[1].size() ? logs[1][i].c_str() : "-");
        }
        if (written[0] != written[1]) {
            std::string a, b;
            for (auto &[path, text] : written[0]) a += path + ":" + text;
            for (auto &[path, text] : written[1]) b += path + ":" + text;
            ctx.Fail("%s seed %u: written '%.300s' vs '%.300s'", what, seed, a.c_str(), b.c_str());
        }
        if (ctx.failures.size() > 8) return;
    }
    for (size_t i = 0; i < reach.size(); ++i)
        if (!reached[i]) ctx.Fail("%s: no case reached '%s' (%zu)", what, reach[i].front(), i);
}

// Lists a test hands to a member: filled with the case's wants, one entry empty now and then.
void Fill(WantRefList &list, const std::vector<Row> &rows, uint32_t seed)
{
    for (const Row &row : rows) list.PushBack(NewWant(row));
    if (seed % 3 == 0) list.PushBack(nullptr);
}

// ---- the tests ----
void TestSkipPast(difftest::Context &ctx)
{
    using Fn = bool(__thiscall *)(cRZString *, char);
    pworld::Patches p;
    p.Heap();
    Rng rng(1);
    for (uint32_t n = 0; n < 4000; ++n) {
        ++ctx.cases;
        std::string text;
        for (uint32_t i = 0, length = rng() % (n % 4 ? 12 : 60); i < length; ++i) text += "ab,;*"[rng() % 5];
        const char separator = ",;a*z"[rng() % 5];
        cRZString a(text), b(text);
        const bool x = ctx.Original<Fn>(0x1ad5f0)(&a, separator);
        const bool y = cRZStringAdapters::SkipPast(&b, nullptr, separator);
        if (x != y || a.mString != b.mString)
            ctx.Fail("SkipPast '%s' '%c': %d '%s' vs %d '%s'", text.c_str(), separator, x, a.mString.c_str(), y,
                     b.mString.c_str());
    }
}

void TestSaveWants(difftest::Context &ctx)
{
    using Fn = bool(__thiscall *)(W *, const cRZString *, const WantRefList *, int32_t, int32_t);
    World world(ctx);
    ForSeeds(ctx, world, "SaveTestWants", 600, {{"result 1"}, {"result 0"}}, [](uint32_t) {}, [&](int side, W *w) {
        const cRZString path(gCase.noWrite.empty() ? "a_history.csv" : ("a" + gCase.noWrite.front()).c_str());
        WantRefList list;
        Fill(list, gCase.rows.empty() ? gCase.history : gCase.rows, gCase.tick);
        const int32_t wants = static_cast<int32_t>(gCase.wantCount), fears = static_cast<int32_t>(gCase.fearCount);
        const bool saved = side == 0 ? ctx.Original<Fn>(0x4987c0)(w, &path, &list, wants, fears)
                                     : w->SaveTestWants(&path, &list, wants, fears);
        Log("result %d", saved);
    });
}

void TestLoadWants(difftest::Context &ctx)
{
    using Fn = bool(__thiscall *)(W *, const cRZString *, WantRefList *, int32_t *, int32_t *);
    World world(ctx);
    ForSeeds(ctx, world, "LoadTestWants", 1500,
        {{"result 1"}, {"result 0 -7 -8"}, {"result 1 4 3"}, {"RestartIds", "result 0", "ReadLine 0"}, {"loaded guid"}},
        [](uint32_t seed) {
            Rng rng(seed + 99);
            std::vector<Row> rows = gCase.rows;
            rows.insert(rows.end(), gCase.history.begin(), gCase.history.end());
            if (seed % 9) gCase.files["in.csv"] = FileOf(rng, rows);
            if (seed % 13 == 1 && seed % 9) gCase.files["in.csv"].push_back(rng() % 2 ? "0X1F,1" : "zz");
        },
        [&](int side, W *w) {
            const cRZString path("in.csv");
            WantRefList out;
            Fill(out, gCase.history, gCase.tick); // cleared first
            int32_t wants = -7, fears = -8;
            const bool loaded = side == 0 ? ctx.Original<Fn>(0x493730)(w, &path, &out, &wants, &fears)
                                          : w->LoadTestWants(&path, &out, &wants, &fears);
            Log("result %d %d %d", loaded, wants, fears);
            DumpList("loaded", out);
        });
}

// The update run's context as an earlier run left it.
void DirtyUpdate(W *w, uint32_t seed)
{
    Rng rng(seed + 5);
    w->mPaused = static_cast<uint8_t>(rng() % 3);
    w->mUnidentified110 = 0;
    w->mPendingPriority = rng();
    w->mUpdateClock = rng();
    w->mNextTree = std::bit_cast<WantResourceMap::iterator>(static_cast<uint32_t>(rng()));
    w->mCurrentStore = nullptr;
    WantSimContext *const context = &w->mUpdateContext;
    context->simId = static_cast<int16_t>(rng());
    ContextPadding(w) = static_cast<uint16_t>(rng());
    context->person = rng() % 2 ? &gPerson : nullptr;
    if (context->person) ++gPerson.refs;
    context->neighbor = rng() % 2 ? &gNeighbor : nullptr;
    if (context->neighbor) ++gNeighbor.refs;
    context->attributes = std::bit_cast<const int16_t *>(static_cast<uint32_t>(rng()));
    for (WantRefList *list : {&w->mPreviousWants, &w->mPreviousFears, &w->mCandidates})
        for (uint32_t i = 0, n = rng() % 6; i < n; ++i) list->PushBack(rng() % 3 ? NewWant(AnyRow(rng, false)) : nullptr);
    w->mMap50[1];
    w->mMap58[2];
}

void TestChoose(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(W *, WantRefList *);
    World world(ctx);
    ForSeeds(ctx, world, "ChooseTestWants", 800, {{"locked 1 transient"}, {"chosen guid 77"}, {"Gather 100"}}, [](uint32_t) {}, [&](int side, W *w) {
        DirtyUpdate(w, static_cast<uint32_t>(gCase.tick));
        WantRefList out;
        Fill(out, gCase.history, gCase.tick);
        if (side == 0) ctx.Original<Fn>(0x48ceb0)(w, &out);
        else w->ChooseTestWants(&out);
        DumpList("chosen", out);
    });
}

void TestSaveTreeTestCase(difftest::Context &ctx)
{
    using Fn = bool(__thiscall *)(void *);
    World world(ctx);
    ForSeeds(ctx, world, "SaveTreeTestCase", 800,
             {{"result 1"}, {"result 0", "CopyPath"}, {"result 0", "Open", "_history.csv"}, {"GetAppOptionList 0d7ebaf1"},
              {"test2_tree.xml"}, {"GetSelectedPerson", "result 0"}},
             [](uint32_t) {}, [&](int, W *w) {
        DirtyUpdate(w, static_cast<uint32_t>(gCase.tick));
        if (gCase.stored) w->mMemoryStores[gCase.simId] = Store();
        Log("result %d", wantshape::Call<Fn>(ctx, w, 0x4908e0, 0, nullptr));
    });
}

void TestRunTreeTests(difftest::Context &ctx)
{
    using Fn = bool(__thiscall *)(void *);
    World world(ctx);
    ForSeeds(ctx, world, "RunTreeTests", 1500,
             {{"result 1", "Choose"}, {"result 0", "Choose"}, {"_failed.csv"}, {"result 1", "test3_result.csv"}, {"AddMemory", "_history.csv"}},
             [](uint32_t seed) { AddTestFiles(gCase, seed); }, [&](int, W *w) {
        DirtyUpdate(w, static_cast<uint32_t>(gCase.tick));
        Log("result %d", wantshape::Call<Fn>(ctx, w, 0x494a70, 0, nullptr));
    });
}

void TestLoadHistory(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *, uint32_t);
    World world(ctx);
    ForSeeds(ctx, world, "LoadMemoryHistory", 800, {{"AddMemory"}, {"GetNeighbor", "ResetMemories"}},
        [](uint32_t seed) {
            Rng rng(seed + 17);
            std::vector<Row> rows = gCase.history;
            if (seed % 2) rows.push_back({kDefaultMemoryGuid, 0, 0, 0, 0, false, false});
            char path[64];
            std::snprintf(path, sizeof path, "%s%03d_history.csv", gCase.name.c_str(), gCase.simId);
            if (seed % 7) gCase.files[path] = FileOf(rng, rows);
        },
        [&](int, W *w) {
            const uint32_t high = gCase.tick % 2 ? 0x12340000u : 0u;
            wantshape::Call<Fn>(ctx, w, 0x490300, 0, nullptr, high | static_cast<uint16_t>(gCase.simId));
        });
}

void TestSaveHistory(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *, uint32_t);
    World world(ctx);
    ForSeeds(ctx, world, "SaveMemoryHistory", 800, {{"ShellExecute"}, {"RestoreSimWants"}, {"Open", "Close"}}, [](uint32_t) {}, [&](int, W *w) {
        Rng rng(static_cast<uint32_t>(gCase.tick));
        if (gCase.stored) w->mMemoryStores[gCase.simId] = Store();
        for (uint32_t i = 0; i < gCase.wantCount; ++i) w->mWants[gCase.simId].PushBack(nullptr);
        for (uint32_t i = 0; i < gCase.fearCount; ++i) w->mFears[gCase.simId].PushBack(nullptr);
        const uint32_t high = rng() % 2 ? 0x12340000u : 0u;
        wantshape::Call<Fn>(ctx, w, 0x48ca60, 0, nullptr, high | static_cast<uint16_t>(gCase.simId));
        Log("sizes %u %u", w->mWants[gCase.simId].Size(), w->mFears[gCase.simId].Size());
    });
}

} // namespace wantsliceb

DIFF_TEST(WantSimSliceB_SkipPast, 0x1ad5f0) { wantsliceb::TestSkipPast(ctx); }
DIFF_TEST(WantSimSliceB_SaveTestWants, 0x4987c0) { wantsliceb::TestSaveWants(ctx); }
DIFF_TEST(WantSimSliceB_LoadTestWants, 0x493730) { wantsliceb::TestLoadWants(ctx); }
DIFF_TEST(WantSimSliceB_ChooseTestWants, 0x48ceb0) { wantsliceb::TestChoose(ctx); }
DIFF_TEST(WantSimSliceB_SaveTreeTestCase, 0x4908e0) { wantsliceb::TestSaveTreeTestCase(ctx); }
DIFF_TEST(WantSimSliceB_RunTreeTests, 0x494a70) { wantsliceb::TestRunTreeTests(ctx); }
DIFF_TEST(WantSimSliceB_LoadMemoryHistory, 0x490300) { wantsliceb::TestLoadHistory(ctx); }
DIFF_TEST(WantSimSliceB_SaveMemoryHistory, 0x48ca60) { wantsliceb::TestSaveHistory(ctx); }
