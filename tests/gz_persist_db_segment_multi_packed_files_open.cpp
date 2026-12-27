// Differential tests for cGZPersistDBSegmentMultiPackedFiles' Open (0x9b9670), AddPackedFile (0x9b9230) and AddItem
// (0x9b9020). Each side works on its own constructed object (the original's constructor, ours). The packages are fakes
// that record their calls, handed out by a stand-in COM registry or built by a stand-in for the packed-file
// constructor; the directory listing is a stand-in for ListFilesBelow (the DirectoryScan around it is each side's own).
#include "difftest.h"
#include "code_patch.h"
#include "gz/cGZDBSegmentPackedFile.h"
#include "gz/cGZPersistDBSegmentMultiPackedFiles.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "rz/DirectoryScan.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

using Self = cGZPersistDBSegmentMultiPackedFiles;
using A = cGZPersistDBSegmentMultiPackedFilesAdapters;
using Face = cIGZDBSegmentMultiPackedFiles;
using Key = cGZPersistResourceKey;

constexpr uint32_t kMaxSegments = 8;

// A fake package: the vtable words where the packed file has its two (its own face at 0, the segment at kSegment).
struct Script {
    uint8_t com, init, setPath, open, getClassObject;
    uint32_t keyCount;
    Key keys[5];
    uint32_t copied;
};

std::vector<std::string> gLog;
std::vector<std::string> gFiles;
Script gScripts[kMaxSegments];
void *gSegments[kMaxSegments]; // the segment pointers handed out this run
void *gBlocks[kMaxSegments];   // the blocks the constructor stand-in was given
uint32_t gHanded, gBuilt;
bool gHaveFramework;

size_t SegmentOffset()
{
    auto *probe = reinterpret_cast<cGZDBSegmentPackedFile *>(0x1000);
    return reinterpret_cast<uintptr_t>(static_cast<cGZPersistDBSegment *>(probe)) - 0x1000;
}

// Which package a pointer (either face) belongs to.
int IdOf(const void *p)
{
    for (uint32_t i = 0; i < gHanded; ++i) {
        if (p == gSegments[i]) return static_cast<int>(i);
        if (static_cast<const uint8_t *>(p) + SegmentOffset() == gSegments[i]) return static_cast<int>(i);
    }
    return -1;
}

void Log(const char *what, const void *self, uint32_t a = 0, uint32_t b = 0)
{
    char line[96];
    std::snprintf(line, sizeof line, "%s %d %x %x", what, IdOf(self), a, b);
    gLog.push_back(line);
}

const Script &ScriptOf(const void *self) { return gScripts[IdOf(self) & (kMaxSegments - 1)]; }

uint32_t __fastcall AddRefFn(void *self, void *) { Log("addref", self); return 1; }
uint32_t __fastcall ReleaseFn(void *self, void *) { Log("release", self); return 0; }
bool __fastcall InitFn(void *self, void *) { Log("init", self); return ScriptOf(self).init != 0; }
bool __fastcall ShutdownFn(void *self, void *) { Log("shutdown", self); return true; }
uint8_t __fastcall OpenFn(void *self, void *, uint32_t read, uint32_t write)
{
    Log("open", self, read & 0xff, write & 0xff);
    return ScriptOf(self).open;
}
uint8_t __fastcall CloseFn(void *self, void *) { Log("close", self); return 1; }
bool __fastcall SetPathFn(void *self, void *, const cIGZString &path)
{
    Log("setpath", self);
    gLog.push_back(path.ToChar());
    return ScriptOf(self).setPath != 0;
}
bool __fastcall SetSegmentIdFn(void *self, void *, const uint32_t *id) { Log("setid", self, *id); return true; }
uint32_t __fastcall KeyListFn(void *self, void *, cIGZPersistResourceKeyList *list, void *filter)
{
    Log("keys", self, static_cast<uint32_t>(list->size()), filter != nullptr);
    const Script &s = ScriptOf(self);
    for (uint32_t i = 0; i < s.keyCount; ++i) list->push_back(s.keys[i]);
    return s.keyCount;
}

void *gSegmentTable[48];
void *gFaceTable[48];

template <typename F> void *Word(F fn) { return reinterpret_cast<void *>(fn); }

void BuildTables()
{
    gSegmentTable[1] = Word(&AddRefFn);
    gSegmentTable[2] = Word(&ReleaseFn);
    gSegmentTable[3] = Word(&InitFn);
    gSegmentTable[4] = Word(&ShutdownFn);
    gSegmentTable[5] = Word(&OpenFn);
    gSegmentTable[9] = Word(&CloseFn);
    gSegmentTable[12] = Word(&SetPathFn);
    gSegmentTable[16] = Word(&SetSegmentIdFn);
    gSegmentTable[19] = Word(&KeyListFn);
    gFaceTable[1] = Word(&AddRefFn);
    gFaceTable[2] = Word(&ReleaseFn);
    gFaceTable[4] = Word(&InitFn);
    gFaceTable[5] = Word(&ShutdownFn);
    gFaceTable[9] = Word(&SetPathFn);
}

// The packed-file constructor: the fake's two vtable words.
void *__fastcall FakeConstruct(uint8_t *memory, void *)
{
    *reinterpret_cast<void ***>(memory) = gFaceTable;
    *reinterpret_cast<void ***>(memory + SegmentOffset()) = gSegmentTable;
    gBlocks[gBuilt++ & (kMaxSegments - 1)] = memory;
    gSegments[gHanded++ & (kMaxSegments - 1)] = memory + SegmentOffset();
    return memory;
}

// The registry's packages are segment pointers only.
struct ComSegment {
    void **table;
};
ComSegment gComSegments[kMaxSegments];

uint32_t __fastcall GetClassObjectFn(void *, void *, uint32_t classId, uint32_t iid, void **out)
{
    char line[96];
    std::snprintf(line, sizeof line, "class %x %x %d", classId, iid, static_cast<int>(*out != nullptr));
    gLog.push_back(line);
    const uint32_t n = gHanded & (kMaxSegments - 1);
    const uint8_t answer = gScripts[n].getClassObject;
    if (answer) {
        gComSegments[n].table = gSegmentTable;
        gSegments[n] = &gComSegments[n];
        *out = &gComSegments[n];
        ++gHanded;
    }
    return 0x5500u | answer; // only al counts
}

void *gComTable[16];
struct FakeCom {
    void **table;
} gCom{gComTable};

cIGZCOM *__cdecl FakeGZCOM() { return gHaveFramework ? reinterpret_cast<cIGZCOM *>(&gCom) : nullptr; }

bool __fastcall FakeListFilesBelow(DirectoryScan *, void *, const cRZString *directory, dscan::PathList *out,
                                   bool includeTop)
{
    gLog.push_back(std::string("list ") + directory->ToChar() + (includeTop ? " top" : ""));
    for (const std::string &name : gFiles) {
        cRZString path(name.c_str());
        out->emplace_back(path);
    }
    return true;
}

// The packages and the index, as words: package ids in the vector, then the index in iteration order.
std::string State(uint8_t *object)
{
    std::string out;
    char line[96];
    auto &items = *reinterpret_cast<std::vector<void *> *>(object + 0x68);
    for (void *item : items) {
        std::snprintf(line, sizeof line, "[%d]", IdOf(item));
        out += line;
    }
    const Self::Index &index = *reinterpret_cast<Self::Index *>(object + 0x74);
    std::snprintf(line, sizeof line, " n=%zu b=%zu", index.size(), index.bucket_count());
    out += line;
    for (const auto &entry : index) {
        std::snprintf(line, sizeof line, " %x.%x.%x.%x>%d", entry.first.type, entry.first.group, entry.first.instance,
                      entry.first.resource, IdOf(entry.second));
        out += line;
    }
    std::snprintf(line, sizeof line, " open=%u id=%x", object[0x64], *reinterpret_cast<uint32_t *>(object + 0x20));
    return out + line;
}

// The allocator service the key vector's memory comes from (cache 0x10c95d4, guard 0x10c95d8 as after its first use).
void *__fastcall ServiceAlloc(void *, void *, uint32_t bytes) { return std::malloc(bytes ? bytes : 1); }
void __fastcall ServiceFree(void *, void *, void *block) { std::free(block); }

struct ServiceScope {
    void **cache;
    int *guard;
    void *savedCache;
    int savedGuard;
    void *table[5] = {};
    void **object = table;
    explicit ServiceScope(difftest::Context &ctx) : cache(ctx.image.At<void *>(0x10c95d4)), guard(ctx.image.At<int>(0x10c95d8))
    {
        savedCache = *cache;
        savedGuard = *guard;
        table[3] = Word(&ServiceAlloc);
        table[4] = Word(&ServiceFree);
        *cache = &object;
        *guard = INT32_MIN;
    }
    ~ServiceScope()
    {
        *cache = savedCache;
        *guard = savedGuard;
    }
};

struct Object {
    alignas(8) uint8_t bytes[sizeof(Self)];
    Object(difftest::Context &ctx, bool original)
    {
        if (original)
            ctx.Original<void *(__thiscall *)(void *)>(0x9b8df0)(bytes);
        else
            A::Construct(bytes, nullptr);
    }
};

Key RandomKey(std::mt19937 &rng)
{
    // A few values per word, so that keys repeat and differ in single words.
    return {static_cast<uint32_t>(rng() % 2), static_cast<uint32_t>(rng() % 2), static_cast<uint32_t>(rng() % 12),
            static_cast<uint32_t>(rng() % 2)};
}

void RandomScripts(std::mt19937 &rng)
{
    for (Script &s : gScripts) {
        s.init = rng() % 5 != 0;
        s.setPath = rng() % 5 != 0;
        s.open = rng() % 4 != 0;
        s.getClassObject = rng() % 12 != 0;
        s.keyCount = rng() % 6;
        for (Key &key : s.keys) key = RandomKey(rng);
        s.copied = rng() % 100;
    }
}

void Reset()
{
    gLog.clear();
    gHanded = gBuilt = 0;
    std::memset(gSegments, 0, sizeof gSegments);
}

void FreeBlocks()
{
    for (uint32_t i = 0; i < gBuilt && i < kMaxSegments; ++i) ::operator delete(gBlocks[i]);
}

struct Result {
    std::vector<std::string> log;
    std::string state;
    uint32_t answer;
};

void Compare(difftest::Context &ctx, const char *what, int i, const Result &a, const Result &b)
{
    ++ctx.cases;
    if (a.answer != b.answer || a.state != b.state)
        ctx.Fail("%s case %d: %u/%u '%s' / '%s'", what, i, a.answer, b.answer, a.state.c_str(), b.state.c_str());
    else if (a.log != b.log) {
        size_t at = 0;
        while (at < a.log.size() && at < b.log.size() && a.log[at] == b.log[at]) ++at;
        ctx.Fail("%s case %d: calls differ at %zu of %zu/%zu: '%s' / '%s'", what, i, at, a.log.size(), b.log.size(),
                 at < a.log.size() ? a.log[at].c_str() : "-", at < b.log.size() ? b.log[at].c_str() : "-");
    }
}

} // namespace

DIFF_TEST(cGZPersistDBSegmentMultiPackedFiles_Open, 0x9b9670)
{
    ServiceScope service(ctx);
    BuildTables();
    gComTable[3] = Word(&GetClassObjectFn);
    shape::StandIn com(0x1ae18d, &GZCOM, &FakeGZCOM);
    shape::StandIn construct(0x9a6ed0, const_cast<uint8_t *>(&cGZDBSegmentPackedFile_Constructor), &FakeConstruct);
    shape::StandIn list(0x1c5bcb, &DirectoryScan::ListFilesBelow, &FakeListFilesBelow);
    auto original = ctx.Original<uint8_t(__thiscall *)(void *, bool, bool)>(0x9b9670);

    std::mt19937 rng(0x09e4);
    for (int i = 0; i < 600; ++i) {
        RandomScripts(rng);
        gHaveFramework = rng() % 2 != 0;
        gFiles.clear();
        for (uint32_t n = rng() % 5; n > 0; --n) gFiles.push_back("d:\\pkg\\" + std::string(1 + rng() % 40, 'a' + n) + ".dat");
        const bool read = rng() % 8 != 0, write = rng() % 8 == 0;
        const char *path = rng() % 8 == 0 ? "" : "d:\\pkg";
        const uint32_t id = rng();
        const uint8_t wasOpen = rng() % 3 == 0;

        Result results[2];
        for (int side = 0; side < 2; ++side) {
            Reset();
            Object object(ctx, side == 0);
            cRZString directory(path);
            A::SetPath(reinterpret_cast<Self *>(object.bytes), nullptr, directory);
            A::SetSegmentID(reinterpret_cast<Self *>(object.bytes), nullptr, &id);
            object.bytes[0x64] = wasOpen;
            Result &r = results[side];
            r.answer = side == 0 ? original(object.bytes, read, write)
                                 : A::Open(reinterpret_cast<Self *>(object.bytes), nullptr, read, write);
            r.state = State(object.bytes);
            r.log = gLog;
            FreeBlocks();
        }
        Compare(ctx, "Open", i, results[0], results[1]);
    }
}

namespace {

// A package already in the segment, for SumPackedFiles: it hands itself out and copies a scripted number.
struct Held {
    void **table;
    uint32_t id;
};

bool __fastcall HeldQueryInterface(Held *self, void *, uint32_t riid, void **out)
{
    char line[64];
    std::snprintf(line, sizeof line, "qi %u %x", self->id, riid);
    gLog.push_back(line);
    *out = self;
    return gScripts[self->id].keyCount != 0;
}
uint32_t __fastcall HeldRelease(Held *self, void *)
{
    gLog.push_back("held release " + std::to_string(self->id));
    return 0;
}
uint32_t __fastcall HeldCopy(Held *self, void *, void *to, void *filter, uint32_t a, uint32_t b)
{
    char line[96];
    std::snprintf(line, sizeof line, "copy %u %d %x %u %u", self->id, IdOf(to), static_cast<uint32_t>(reinterpret_cast<uintptr_t>(filter)),
                  a & 0xff, b & 0xff);
    gLog.push_back(line);
    return gScripts[self->id].copied;
}

} // namespace

DIFF_TEST(cGZPersistDBSegmentMultiPackedFiles_AddPackedFile, 0x9b9230)
{
    BuildTables();
    void *heldTable[48] = {};
    heldTable[0] = Word(&HeldQueryInterface);
    heldTable[2] = Word(&HeldRelease);
    heldTable[35] = Word(&HeldCopy);
    shape::StandIn construct(0x9a6ed0, const_cast<uint8_t *>(&cGZDBSegmentPackedFile_Constructor), &FakeConstruct);
    auto original = ctx.Original<uint32_t(__thiscall *)(void *, const void *, void *)>(0x9b9230);

    std::mt19937 rng(0x0add);
    for (int i = 0; i < 600; ++i) {
        RandomScripts(rng);
        const uint32_t heldCount = rng() % 4;
        const cRZString path(("d:\\out\\" + std::to_string(rng() % 1000)).c_str());
        auto *filter = reinterpret_cast<cIGZPersistResourceKeyFilter *>(static_cast<uintptr_t>(rng() % 2 ? 0x1234 : 0));

        Result results[2];
        for (int side = 0; side < 2; ++side) {
            Reset();
            Object object(ctx, side == 0);
            Held held[4];
            auto &items = *reinterpret_cast<std::vector<void *> *>(object.bytes + 0x68);
            for (uint32_t n = 0; n < heldCount; ++n) {
                held[n] = {heldTable, n + 1};
                items.push_back(&held[n]);
            }
            Result &r = results[side];
            r.answer = side == 0 ? original(object.bytes + 0x18, &path, filter)
                                 : A::AddPackedFile(reinterpret_cast<Face *>(object.bytes + 0x18), nullptr, path, filter);
            items.clear(); // the fakes: their ids are not the registry's
            r.state = State(object.bytes);
            r.log = gLog;
            FreeBlocks();
        }
        Compare(ctx, "AddPackedFile", i, results[0], results[1]);
    }
}

DIFF_TEST(cGZPersistDBSegmentMultiPackedFiles_AddItem, 0x9b9020)
{
    auto original = ctx.Original<void(__thiscall *)(void *, const Key *, void *)>(0x9b9020);
    std::mt19937 rng(0x017e);
    for (int i = 0; i < 40; ++i) {
        Reset();
        Object a(ctx, true), b(ctx, false);
        static uint8_t packages[3];
        for (int n = 0; n < 3; ++n) gSegments[n] = &packages[n];
        gHanded = 3;
        // Up to a few hundred adds over many instances, so that the table grows.
        const uint32_t instances = 1 + rng() % 200;
        for (uint32_t step = rng() % 300; step > 0; --step) {
            Key key = RandomKey(rng);
            key.instance = rng() % instances;
            auto *item = rng() % 8 ? reinterpret_cast<cIGZPersistDBSegment *>(&packages[rng() % 3]) : nullptr;
            original(a.bytes + 0x18, &key, item);
            A::AddItem(reinterpret_cast<Face *>(b.bytes + 0x18), nullptr, key, item);
            ++ctx.cases;
            const std::string left = State(a.bytes), right = State(b.bytes);
            if (left != right) {
                ctx.Fail("AddItem table %d step %u: '%.200s' / '%.200s'", i, step, left.c_str(), right.c_str());
                break;
            }
        }
    }
}

namespace {

// A package for the slot walk: it records which of its slots each of ours reaches.
template <uint32_t N> uint32_t __fastcall Note0(void *, void *)
{
    gLog.push_back("package " + std::to_string(N));
    return 1;
}
template <uint32_t N> uint32_t __fastcall Note1(void *, void *, void *)
{
    gLog.push_back("package " + std::to_string(N));
    return 1;
}
template <uint32_t N> uint32_t __fastcall Note3(void *, void *, void *, void *, void *)
{
    gLog.push_back("package " + std::to_string(N));
    return 1;
}

struct WalkRecord {
    void **table;
    Key key;
};
const Key *__fastcall WalkRecordKey(WalkRecord *self, void *) { return &self->key; }

} // namespace

// Every slot of both vtables, called virtually on each side's own object (the game's tables, ours).
DIFF_TEST(cGZPersistDBSegmentMultiPackedFiles_Slots, 0x9b8df0)
{
    void *table[48] = {};
    table[1] = Word(&Note0<1>);
    table[2] = Word(&Note0<2>);
    table[4] = Word(&Note0<4>);
    table[9] = Word(&Note0<9>);
    table[20] = Word(&Note1<20>);
    table[21] = Word(&Note1<21>);
    table[22] = Word(&Note3<22>);
    table[24] = Word(&Note1<24>);
    table[25] = Word(&Note1<25>);
    table[27] = Word(&Note3<27>);
    // GetResourceKeyList takes two arguments; QueryInterface (SumPackedFiles) refuses.
    struct Two {
        static uint32_t __fastcall List(void *, void *, void *, void *)
        {
            gLog.push_back("package 19");
            return 3;
        }
        static bool __fastcall Refuse(void *, void *, uint32_t, void **) { return false; }
    };
    table[19] = Word(&Two::List);
    table[0] = Word(&Two::Refuse);

    ServiceScope service(ctx);
    Result results[2];
    for (int side = 0; side < 2; ++side) {
        Reset();
        Object object(ctx, side == 0);
        Result &r = results[side];
        auto note = [&](uint32_t value) { gLog.push_back(std::to_string(value)); };
        void **package = table;
        auto *held = reinterpret_cast<cIGZPersistDBSegment *>(&package);
        gSegments[0] = held;
        gHanded = 1;
        auto *segment = reinterpret_cast<cGZPersistDBSegment *>(object.bytes);
        cIGZPersistDBSegment *db = segment;
        auto *face = reinterpret_cast<Face *>(object.bytes + 0x18);

        void *out = nullptr;
        note(db->QueryInterface(Face::kIid, &out));
        note(out == face);
        note(face->QueryInterface(Face::kIid, &out));
        note(face->AddRef());
        note(face->Release());
        note(db->AddRef());
        note(db->Release());
        note(db->Release()); // one reference stays: the object is the test's
        note(db->Init());
        const cRZString path("d:\walk"), pattern("*.p");
        note(db->SetPath(path));
        cRZString read;
        db->GetPath(read);
        gLog.push_back(read.ToChar());
        const uint32_t id = 0x1234;
        note(db->SetSegmentID(&id));
        note(db->GetSegmentID());
        gLog.push_back(face->SetPattern(pattern).ToChar());
        note(db->Open(false, false));
        note(db->AutoOpen(true, false));
        note(db->IsOpen());
        note(db->IsWritable());
        note(db->Flush());

        const Key key{1, 2, 3, 4};
        reinterpret_cast<std::vector<void *> *>(object.bytes + 0x68)->push_back(held);
        face->AddItem(key, held);
        object.bytes[0x64] = 1;
        note(face->ItemCount());
        note(face->ItemAt(0) == held);
        cIGZPersistDBSegment *item = nullptr;
        note(face->GetItem(key, &item));
        note(item == held);
        void *recordTable[8] = {};
        recordTable[3] = Word(&WalkRecordKey);
        WalkRecord record{recordTable, key};
        auto *handle = reinterpret_cast<cIGZPersistDBRecord *>(&record);
        cIGZPersistDBRecord *opened = nullptr;
        uint8_t data[4];
        uint32_t size = 4;
        note(db->TestForRecord(key));
        note(db->GetRecordSize(key));
        note(db->OpenRecord(key, &opened, 1));
        note(db->CreateNewRecord(key, &opened));
        note(db->CloseRecord(handle));
        note(db->AbortRecord(handle));
        note(db->DeleteRecord(key));
        note(db->ReadRecord(key, data, &size));
        note(db->WriteRecord(key, data, 4));
        note(db->GetRecordCount(nullptr));
        cIGZPersistResourceKeyList keys;
        note(db->GetResourceKeyList(&keys, nullptr));
        note(face->SumPackedFiles(held, nullptr));
        face->RemoveItem(key, 0);
        r.state = State(object.bytes);
        face->AddItem(key, held);
        note(db->Close());
        note(db->Shutdown());
        r.state += " / " + State(object.bytes);
        r.answer = 0;
        r.log = gLog;
    }
    Compare(ctx, "slots", 0, results[0], results[1]);
}
