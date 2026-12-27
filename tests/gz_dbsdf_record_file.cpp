// Differential tests for cGZDBSDFRecord's file slots (vf10-16: Flush, GetPath, GetFileName, GetExtension, OpenFile,
// CloseFile, AbortFile) and its deleting destructor (0x99eb00). The record slots tested against copies of the image's
// tables are in tests/gz_dbsegment_directory_files.cpp; these need the record whole.
//
// Each trial builds one record with our constructor over junk (a fake segment child that logs its AddRef and Release)
// and copies it to each side: the original's copy gets the image's five face tables (vtpair::ToGame), ours keeps ours,
// so the slots a body calls on the record itself (SetAccessFlags, SetKey, AbortFile) run each side's own code. Both
// copies then get the same open byte (+0x48), mode (+0x184) and a fake cIGZFile table on the file (+0x4c) and the backup
// file (+0xe8). The fakes log every call with the file it was made on and answer from the trial's script. Results, the
// log and the record's bytes (paired tables as the same word) are compared: original, our adapter (the hook row), and
// our slot through the interface.
//
// Strings: the image's operator new is stood in by the host's (the image's deletes go to shape::DeleteRecorder, which
// frees them outside a recording window); the temporary file name (0x1c255e, MakeTempFile) is a stand-in on both sides.
// The path helpers 0x1c1ea9 and 0x1c1e0e are each side's own (ours: tests/rz_path_parts.cpp).
// A string a slot returns is read and released.
//
// Narrowing (docs/verification.md): Flush's result is compared only when it flushes; the original leaves eax as the last
// compare left it otherwise, and its callers (the output stream's Flush) do not read it then.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "vt_pairs.h"
#include "gz/cGZDBSDFRecord.h"
#include "gz/cGZPersistResourceManager.h"
#include "rz/PathFileOps.h"
#include "rz/cRZFile.h"
#include "rz/cRZString.h"

#include <cstdio>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

constexpr size_t kSize = sizeof(cGZDBSDFRecord);
constexpr size_t kPad = 16;
constexpr uint32_t kFaces[] = {0, 4, 8, 0x24, 0x34};
constexpr uint32_t kFileAt = 0x4c, kBackupAt = 0xe8, kOpenAt = 0x48, kModeAt = 0x184;

enum Kind : int64_t {
    kChildAddRef = 1,
    kChildRelease,
    kOpen,
    kIsOpen,
    kClose,
    kFlush,
    kRemove,
    kCopy,
    kGetPath,
    kSetPath,
    kSetBuffering,
    kTempName,
    kFileDestruct,
    kPosition,
    kLength,
    kSetLength,
    kSeekRelative,
    kSeekPosition,
    kRead,
    kWrite,
    kSeek,
    kReadCounted,
    kWriteCounted,
    kText, // a string's text: its length, then each character
};

// The trial's script.
struct Script {
    bool fileOpen = false, backupOpen = false; // IsOpen
    bool openOk = false, copyOk = false, tempOk = false, removeOk = false, closeOk = false, flushOk = false;
    std::string filePath, tempPath;
};
Script gS;
std::vector<int64_t> gLog;
const uint8_t *gObject = nullptr; // the record of the run

void Push(int64_t kind, int64_t a = 0, int64_t b = 0, int64_t c = 0)
{
    gLog.push_back(kind);
    gLog.push_back(a);
    gLog.push_back(b);
    gLog.push_back(c);
}

// Which of the record's files `p` is: 0 the file, 1 the backup, else its offset into the record (+0x10000) or -1.
int64_t Which(const void *p)
{
    const auto *b = static_cast<const uint8_t *>(p);
    if (b == gObject + kFileAt) return 0;
    if (b == gObject + kBackupAt) return 1;
    if (b >= gObject && b < gObject + kSize) return 0x10000 + (b - gObject);
    return -1;
}

void PushText(const cIGZString &s)
{
    const char *text = s.ToChar();
    const size_t n = std::strlen(text);
    gLog.push_back(kText);
    gLog.push_back(static_cast<int64_t>(n));
    for (size_t i = 0; i < n; ++i) gLog.push_back(static_cast<uint8_t>(text[i]));
}

// ---- the segment child ----

uint32_t __fastcall ChildAddRef(void *, void *)
{
    Push(kChildAddRef);
    return 2;
}
uint32_t __fastcall ChildRelease(void *, void *)
{
    Push(kChildRelease);
    return 1;
}
void *gChildVt[3] = {nullptr, reinterpret_cast<void *>(&ChildAddRef), reinterpret_cast<void *>(&ChildRelease)};
struct FakeChild {
    void *vtable;
};
FakeChild gChild{gChildVt};

// ---- the files (cIGZFile slots) ----

bool __fastcall FileOpen(void *self, void *, uint32_t access, uint32_t creation, uint32_t sharing)
{
    Push(kOpen, Which(self), access, creation);
    gLog.push_back(sharing);
    return gS.openOk;
}
bool __fastcall FileIsOpen(void *self, void *)
{
    const int64_t which = Which(self);
    Push(kIsOpen, which);
    return which == 0 ? gS.fileOpen : which == 1 ? gS.backupOpen : false;
}
bool __fastcall FileClose(void *self, void *)
{
    Push(kClose, Which(self));
    return gS.closeOk;
}
bool __fastcall FileFlush(void *self, void *)
{
    Push(kFlush, Which(self));
    return gS.flushOk;
}
bool __fastcall FileRemove(void *self, void *)
{
    Push(kRemove, Which(self));
    return gS.removeOk;
}
bool __fastcall FileCopy(void *self, void *, const void *source, uint8_t overwrite)
{
    Push(kCopy, Which(self), Which(source), overwrite);
    return gS.copyOk;
}
void __fastcall FileGetPath(void *self, void *, cIGZString &out)
{
    Push(kGetPath, Which(self));
    out.FromChar(gS.filePath.c_str());
}
void __fastcall FileSetPath(void *self, void *, const cIGZString &path)
{
    Push(kSetPath, Which(self));
    PushText(path);
}
bool __fastcall FileSetBuffering(void *self, void *, int32_t read, int32_t write)
{
    Push(kSetBuffering, Which(self), read, write);
    return true;
}

int32_t __fastcall FilePosition(void *self, void *)
{
    Push(kPosition, Which(self));
    return 0x1357;
}
uint32_t __fastcall FileLength(void *self, void *)
{
    Push(kLength, Which(self));
    return 0x2468;
}
bool __fastcall FileSetLength(void *self, void *, uint32_t length)
{
    Push(kSetLength, Which(self), length);
    return gS.openOk;
}
int32_t __fastcall FileSeekRelative(void *self, void *, int32_t offset)
{
    Push(kSeekRelative, Which(self), offset);
    return gS.openOk ? 5 : -1;
}
int32_t __fastcall FileSeekPosition(void *self, void *, int32_t position)
{
    Push(kSeekPosition, Which(self), position);
    return gS.openOk ? 5 : -1;
}
bool __fastcall FileRead(void *self, void *, void *dst, uint32_t length)
{
    Push(kRead, Which(self), reinterpret_cast<intptr_t>(dst), length);
    return gS.openOk;
}
bool __fastcall FileWrite(void *self, void *, const void *src, uint32_t length)
{
    Push(kWrite, Which(self), reinterpret_cast<intptr_t>(src), length);
    return gS.openOk;
}

int32_t __fastcall FileSeek(void *self, void *, int32_t offset, int32_t origin)
{
    Push(kSeek, Which(self), offset, origin);
    return gS.openOk ? 5 : -1;
}
// The counted calls answer through the count: fewer bytes than asked for.
bool __fastcall FileReadWithCount(void *self, void *, void *dst, uint32_t &count)
{
    Push(kReadCounted, Which(self), reinterpret_cast<intptr_t>(dst), count);
    count /= 2;
    return gS.openOk;
}
bool __fastcall FileWriteWithCount(void *self, void *, const void *src, uint32_t &count)
{
    Push(kWriteCounted, Which(self), reinterpret_cast<intptr_t>(src), count);
    count /= 2;
    return gS.openOk;
}

void *gFileTable[34];

void InitFakes()
{
    gFileTable[3] = reinterpret_cast<void *>(&FileOpen);
    gFileTable[4] = reinterpret_cast<void *>(&FileIsOpen);
    gFileTable[5] = reinterpret_cast<void *>(&FileClose);
    gFileTable[6] = reinterpret_cast<void *>(&FilePosition);
    gFileTable[7] = reinterpret_cast<void *>(&FileLength);
    gFileTable[8] = reinterpret_cast<void *>(&FileSetLength);
    gFileTable[11] = reinterpret_cast<void *>(&FileSeekRelative);
    gFileTable[12] = reinterpret_cast<void *>(&FileSeekPosition);
    gFileTable[13] = reinterpret_cast<void *>(&FileSeek);
    gFileTable[14] = reinterpret_cast<void *>(&FileRead);
    gFileTable[15] = reinterpret_cast<void *>(&FileReadWithCount);
    gFileTable[16] = reinterpret_cast<void *>(&FileWrite);
    gFileTable[17] = reinterpret_cast<void *>(&FileWriteWithCount);
    gFileTable[18] = reinterpret_cast<void *>(&FileFlush);
    gFileTable[20] = reinterpret_cast<void *>(&FileRemove);
    gFileTable[23] = reinterpret_cast<void *>(&FileCopy);
    gFileTable[26] = reinterpret_cast<void *>(&FileGetPath);
    gFileTable[29] = reinterpret_cast<void *>(&FileSetPath);
    gFileTable[32] = reinterpret_cast<void *>(&FileSetBuffering);
}

// ---- stand-ins ----

bool __cdecl StandTempName(cIGZString *name, const cIGZString *suffix)
{
    Push(kTempName, suffix == nullptr);
    if (gS.tempOk) name->FromChar(gS.tempPath.c_str());
    return gS.tempOk;
}
// cRZFile's destructor (0x1c0e6d) on the record's two files: logged, the file left as it is.
void __fastcall StandFileDestruct(void *self, void *)
{
    Push(kFileDestruct, Which(self));
}
void *__cdecl HostNew(size_t n)
{
    return ::operator new(n);
}

struct Stands {
    shape::CodePatch imageNew{0x824632, reinterpret_cast<const void *>(&HostNew)};
    shape::DeleteRecorder deletes; // the image's deletes free the host's blocks (recording only where a test says)
    shape::StandIn tempName{0x1c255e, &MakeTempFile, &StandTempName};
};

// ---- the record ----

struct Slot {
    alignas(8) uint8_t bytes[kSize + 2 * kPad];
    uint8_t *Object() { return bytes + kPad; }
};

// One trial's record: built by our constructor over junk, the child's AddRef dropped from the log.
struct Base {
    Slot slot;
    bool open = false;
    uint32_t mode = 0;
    void Build(std::mt19937 &rng)
    {
        for (uint8_t &b : slot.bytes) b = static_cast<uint8_t>(rng());
        cIGZUnknown *child = rng() % 4 ? reinterpret_cast<cIGZUnknown *>(&gChild) : nullptr;
        new (slot.Object()) cGZDBSDFRecord(child);
        open = rng() % 3 != 0;
        static const uint32_t kModes[] = {0, 1, 1, 2, 2, 2, 3, 3, 4};
        mode = rng() % 8 ? kModes[rng() % 9] : rng();
    }
};

// A side's copy of the base: the original's with the image's face tables; the files on the fake table on both.
void Prepare(Slot &out, const Base &base, vtpair::Side side)
{
    std::memcpy(out.bytes, base.slot.bytes, sizeof(out.bytes));
    uint8_t *o = out.Object();
    if (side == vtpair::Side::Original)
        for (uint32_t at : kFaces) {
            uint32_t w;
            std::memcpy(&w, o + at, 4);
            w = vtpair::ToGame(w);
            std::memcpy(o + at, &w, 4);
        }
    const void *table = gFileTable;
    std::memcpy(o + kFileAt, &table, 4);
    std::memcpy(o + kBackupAt, &table, 4);
    o[kOpenAt] = base.open;
    std::memcpy(o + kModeAt, &base.mode, 4);
}

struct Outcome {
    uint64_t ret = 0;
    std::vector<int64_t> log;
    Slot slot;
};

// Runs `call(object)` on a side's copy of the base.
template <typename Call> Outcome Run(const Base &base, vtpair::Side side, Call call)
{
    Outcome o;
    Prepare(o.slot, base, side);
    gObject = o.slot.Object();
    gLog.clear();
    o.ret = call(o.slot.Object());
    o.log = gLog;
    return o;
}

void Compare(difftest::Context &ctx, const char *what, int i, const Outcome &want, const Outcome &got, const char *how)
{
    ++ctx.cases;
    if (want.ret != got.ret)
        ctx.Fail("%s case %d (%s): result original 0x%llx, ours 0x%llx", what, i, how, static_cast<unsigned long long>(want.ret),
                 static_cast<unsigned long long>(got.ret));
    if (want.log != got.log) {
        const size_t n = want.log.size() < got.log.size() ? want.log.size() : got.log.size();
        size_t at = 0;
        while (at < n && want.log[at] == got.log[at]) ++at;
        ctx.Fail("%s case %d (%s): calls differ at value %zu (original %zu values, ours %zu)", what, i, how, at,
                 want.log.size(), got.log.size());
    }
    const size_t diff = vtpair::FirstDiffBytes(want.slot.bytes, got.slot.bytes, sizeof(want.slot.bytes));
    if (diff != sizeof(want.slot.bytes))
        ctx.Fail("%s case %d (%s): record byte +0x%zx differs", what, i, how, diff - kPad);
}

// The three runs of a slot: the original, our hook row's adapter, our slot through the interface.
template <typename Orig, typename Adapter, typename Slotted>
void RunAll(difftest::Context &ctx, const char *what, int i, const Base &base, Orig orig, Adapter adapter, Slotted slotted)
{
    const Outcome a = Run(base, vtpair::Side::Original, orig);
    const Outcome b = Run(base, vtpair::Side::Ours, adapter);
    const Outcome c = Run(base, vtpair::Side::Ours, slotted);
    Compare(ctx, what, i, a, b, "adapter");
    Compare(ctx, what, i, a, c, "slot");
}

cGZDBSDFRecord *Rec(uint8_t *o)
{
    return reinterpret_cast<cGZDBSDFRecord *>(o);
}
cIGZPersistDBSDFRecord *Face(uint8_t *o)
{
    return static_cast<cIGZPersistDBSDFRecord *>(Rec(o));
}

std::string PickPath(std::mt19937 &rng)
{
    static const char *const kPaths[] = {
        "C:\\Neighborhoods\\N001\\Lots\\N001_Lot1.package",
        "data\\a.b.c",
        "noextension",
        "",
        "dir.x\\file",
        "x.y",
        ".hidden",
        "trailing.",
        "C:/forward/slash/name.ext",
    };
    return kPaths[rng() % (sizeof(kPaths) / sizeof(kPaths[0]))];
}

void PickScript(std::mt19937 &rng)
{
    gS.fileOpen = rng() % 2;
    gS.backupOpen = rng() % 4 == 0;
    gS.openOk = rng() % 4 != 0;
    gS.copyOk = rng() % 4 != 0;
    gS.tempOk = rng() % 5 != 0;
    gS.removeOk = rng() % 2;
    gS.closeOk = rng() % 2;
    gS.flushOk = rng() % 2;
    gS.filePath = PickPath(rng);
    gS.tempPath = rng() % 2 ? "C:\\Temp\\sdf1A2B.tmp" : "C:\\Users\\Someone\\AppData\\Local\\Temp\\0123456789.tmp";
}

// A string a slot gave: its text logged, the reference released (the release's count logged).
uint64_t TakeString(bool ok, cIGZString *&out)
{
    auto *const marker = reinterpret_cast<cIGZString *>(static_cast<uintptr_t>(0x5a5a5a5a));
    if (out == marker) {
        gLog.push_back(0x7777);
    } else if (out == nullptr) {
        gLog.push_back(0);
    } else {
        PushText(*out);
        gLog.push_back(out->Release());
    }
    out = marker;
    return ok;
}

using U32Fn = uint32_t(__thiscall *)(void *);
using BoolFn = bool(__thiscall *)(void *);
using StringFn = bool(__thiscall *)(void *, cIGZString **);
using OpenFn = bool(__thiscall *)(void *, const cGZPersistResourceKey *, const cIGZString *, uint32_t);
using DeletingFn = void *(__thiscall *)(void *, uint32_t);

} // namespace

DIFF_TEST(cGZDBSDFRecord_Flush, 0x9a10d0)
{
    InitFakes();
    Stands stands;
    auto orig = ctx.Original<U32Fn>(0x9a10d0);
    std::mt19937 rng(0x9a10d0);
    for (int i = 0; i < 600; ++i) {
        Base base;
        base.Build(rng);
        PickScript(rng);
        const bool flushes = base.open && base.mode != cGZDBSDFRecord::kModeRead;
        auto shown = [&](uint32_t r) -> uint64_t { return flushes ? (r & 0xff) : 0; };
        RunAll(
            ctx, "Flush", i, base, [&](uint8_t *o) { return shown(orig(o)); },
            [&](uint8_t *o) { return shown(cGZDBSDFRecordAdapters::Flush(Rec(o), nullptr)); },
            [&](uint8_t *o) { return shown(Face(o)->Flush()); });
    }
}

namespace {

void StringSlot(difftest::Context &ctx, const char *what, uint32_t rva, uint32_t seed,
                bool(__fastcall *adapter)(cGZDBSDFRecord *, void *, cIGZString **),
                bool (cIGZPersistDBSDFRecord::*member)(cIGZString **))
{
    InitFakes();
    Stands stands;
    auto orig = ctx.Original<StringFn>(rva);
    std::mt19937 rng(seed);
    cIGZString *out = reinterpret_cast<cIGZString *>(static_cast<uintptr_t>(0x5a5a5a5a));
    for (int i = 0; i < 600; ++i) {
        Base base;
        base.Build(rng);
        PickScript(rng);
        RunAll(
            ctx, what, i, base, [&](uint8_t *o) { return TakeString(orig(o, &out), out); },
            [&](uint8_t *o) { return TakeString(adapter(Rec(o), nullptr, &out), out); },
            [&](uint8_t *o) { return TakeString((Face(o)->*member)(&out), out); });
    }
}

} // namespace

DIFF_TEST(cGZDBSDFRecord_GetPath, 0x9a1b00)
{
    StringSlot(ctx, "GetPath", 0x9a1b00, 0x9a1b00, &cGZDBSDFRecordAdapters::GetPath, &cIGZPersistDBSDFRecord::GetPath);
}

DIFF_TEST(cGZDBSDFRecord_GetFileName, 0x9a1a60)
{
    StringSlot(ctx, "GetFileName", 0x9a1a60, 0x9a1a60, &cGZDBSDFRecordAdapters::GetFileName,
               &cIGZPersistDBSDFRecord::GetFileName);
}

DIFF_TEST(cGZDBSDFRecord_GetExtension, 0x9a13c0)
{
    StringSlot(ctx, "GetExtension", 0x9a13c0, 0x9a13c0, &cGZDBSDFRecordAdapters::GetExtension,
               &cIGZPersistDBSDFRecord::GetExtension);
}

// OpenFile (key, path, mode): the mode and the open byte cover every branch (already open, the mode-2 backup with
// the temporary name or the copy failing, the open failing into AbortFile, success storing the key).
DIFF_TEST(cGZDBSDFRecord_OpenFile, 0x9a1c80)
{
    InitFakes();
    Stands stands;
    auto orig = ctx.Original<OpenFn>(0x9a1c80);
    std::mt19937 rng(0x9a1c80);
    for (int i = 0; i < 2000; ++i) {
        Base base;
        base.Build(rng);
        PickScript(rng);
        cGZPersistResourceKey key;
        for (size_t at = 0; at < sizeof(key); ++at) reinterpret_cast<uint8_t *>(&key)[at] = static_cast<uint8_t>(rng());
        const cRZString path(PickPath(rng).c_str());
        static const uint32_t kModes[] = {0, 1, 2, 2, 2, 3, 4};
        const uint32_t mode = rng() % 8 ? kModes[rng() % 7] : rng();
        RunAll(
            ctx, "OpenFile", i, base, [&](uint8_t *o) -> uint64_t { return orig(o, &key, &path, mode); },
            [&](uint8_t *o) -> uint64_t { return cGZDBSDFRecordAdapters::OpenFile(Rec(o), nullptr, &key, &path, mode); },
            [&](uint8_t *o) -> uint64_t { return Face(o)->OpenFile(&key, &path, mode); });
    }
}

DIFF_TEST(cGZDBSDFRecord_CloseFile, 0x99fa50)
{
    InitFakes();
    Stands stands;
    auto orig = ctx.Original<BoolFn>(0x99fa50);
    std::mt19937 rng(0x99fa50);
    for (int i = 0; i < 600; ++i) {
        Base base;
        base.Build(rng);
        PickScript(rng);
        RunAll(
            ctx, "CloseFile", i, base, [&](uint8_t *o) -> uint64_t { return orig(o); },
            [&](uint8_t *o) -> uint64_t { return cGZDBSDFRecordAdapters::CloseFile(Rec(o), nullptr); },
            [&](uint8_t *o) -> uint64_t { return Face(o)->CloseFile(); });
    }
}

DIFF_TEST(cGZDBSDFRecord_AbortFile, 0x99ed10)
{
    InitFakes();
    Stands stands;
    auto orig = ctx.Original<BoolFn>(0x99ed10);
    std::mt19937 rng(0x99ed10);
    for (int i = 0; i < 600; ++i) {
        Base base;
        base.Build(rng);
        PickScript(rng);
        RunAll(
            ctx, "AbortFile", i, base, [&](uint8_t *o) -> uint64_t { return orig(o); },
            [&](uint8_t *o) -> uint64_t { return cGZDBSDFRecordAdapters::AbortFile(Rec(o), nullptr); },
            [&](uint8_t *o) -> uint64_t { return Face(o)->AbortFile(); });
    }
}

// The deleting destructor (flags): a file the fakes call open puts the record back as AbortFile does; the two files'
// destructors (0x1c0e6d) are logged stand-ins on both sides; the serial record's part runs for real (the child's
// Release logged). In place (flags without bit 0) the record's bytes are compared; on the heap, the delete (block and
// size) through shape::DeleteRecorder.
DIFF_TEST(cGZDBSDFRecord_DeletingDestructor, 0x99eb00)
{
    InitFakes();
    Stands stands;
    shape::StandIn fileDestruct{0x1c0e6d, const_cast<uint8_t *>(&cRZFile_Destructor), &StandFileDestruct};
    auto orig = ctx.Original<DeletingFn>(0x99eb00);
    std::mt19937 rng(0x99eb00);
    {
        // Warm-up, not recorded: in a fresh process the first destruction through the image frees four host blocks
        // that are not the record's (harness state made on first use), which a recorded case 0 would count.
        Base warm;
        warm.Build(rng);
        Slot copy;
        Prepare(copy, warm, vtpair::Side::Original);
        void *block = ::operator new(kSize);
        std::memcpy(block, copy.Object(), kSize);
        gObject = static_cast<uint8_t *>(block);
        orig(block, 1);
    }
    for (int i = 0; i < 1500; ++i) {
        Base base;
        base.Build(rng);
        PickScript(rng);
        const bool heap = rng() % 2;
        const uint32_t flags = heap ? (rng() | 1u) : (rng() & ~1u);
        if (!heap) {
            RunAll(
                ctx, "DeletingDestructor (in place)", i, base, [&](uint8_t *o) -> uint64_t { return orig(o, flags) == o; },
                [&](uint8_t *o) -> uint64_t {
                    return cGZDBSDFRecordAdapters::DeletingDestructor(Rec(o), nullptr, flags) == Rec(o);
                },
                [&](uint8_t *o) -> uint64_t {
                    // Our destructor through the serial face's virtual slot (the compiler's own deleting destructor).
                    cGZPersistDBSerialRecord *serial = Rec(o);
                    serial->~cGZPersistDBSerialRecord();
                    return 1;
                });
            continue;
        }
        Outcome o[2];
        struct Freed {
            int count;
            bool block;
            uint32_t size;
        } freed[2] = {};
        for (int side = 0; side < 2; ++side) {
            const vtpair::Side s = side ? vtpair::Side::Ours : vtpair::Side::Original;
            Prepare(o[side].slot, base, s);
            auto *block = static_cast<uint8_t *>(::operator new(kSize));
            std::memcpy(block, o[side].slot.Object(), kSize);
            gObject = block;
            gLog.clear();
            stands.deletes.Begin();
            const void *returned = side ? static_cast<void *>(cGZDBSDFRecordAdapters::DeletingDestructor(Rec(block), nullptr, flags))
                                        : orig(block, flags);
            stands.deletes.End();
            o[side].ret = returned == block;
            o[side].log = gLog;
            freed[side] = {stands.deletes.Count(), stands.deletes.Deleted(block),
                           stands.deletes.Count() ? stands.deletes.At(0).size : 0u};
            if (!freed[side].block) ::operator delete(block);
            stands.deletes.Release();
            o[side].slot = o[0].slot; // the bytes are not compared on the heap
        }
        Compare(ctx, "DeletingDestructor (heap)", i, o[0], o[1], "adapter");
        if (freed[0].count != freed[1].count || freed[0].block != freed[1].block || freed[0].size != freed[1].size)
            ctx.Fail("DeletingDestructor case %d (flags 0x%x): deletes original %d (block %d, size 0x%x), ours %d (block %d, "
                     "size 0x%x)",
                     i, flags, freed[0].count, freed[0].block, freed[0].size, freed[1].count, freed[1].block, freed[1].size);
        if (freed[0].count != 1 || !freed[0].block)
            ctx.Fail("DeletingDestructor case %d: the original did not delete the block once", i);
    }
}

namespace {

// Slot `slot` of the table the record carries at `face`, called with `this` = that face.
template <class R, class... A> R CallFace(uint8_t *object, uint32_t face, unsigned slot, A... args)
{
    void *const self = object + face;
    using Fn = R(__thiscall *)(void *, A...);
    return (*static_cast<Fn *const *>(self))[slot](self, args...);
}

// A slot called through the table: an adjustor thunk to the record's own function in one of the four faces past the first,
// or one of the functions whose other tests (gz_dbsegment_directory_files.cpp) reach ours only through the hook adapters.
enum class Call { Query, AddRef, Release, Void, Size, SetSize, Seek, Flush, Delete, Counted, PositionTo, SeekTo, AsRecord };
struct FaceSlot {
    uint32_t rva;
    uint32_t face, slot;
    Call call;
};
const FaceSlot kFaceSlots[] = {
    {0x9a2637, 4, 0, Call::Query},       {0x99f2e8, 4, 1, Call::AddRef},       {0x9a2788, 4, 2, Call::Release},
    {0x9a148f, 4, 27, Call::Void},       {0x9a2906, 4, 51, Call::Void},        {0x9a1c63, 4, 52, Call::Size},
    {0x9a263f, 8, 0, Call::Query},       {0x99f2f0, 8, 1, Call::AddRef},       {0x9a2790, 8, 2, Call::Release},
    {0x9a1497, 8, 8, Call::Void},        {0x9a290e, 8, 9, Call::Void},         {0x9a1c6b, 8, 10, Call::Size},
    {0x9a2a56, 8, 11, Call::SetSize},    {0x9a1ba3, 8, 12, Call::Size},        {0x9a284a, 8, 13, Call::Seek},
    {0x9a288a, 8, 14, Call::Seek},       {0x99ead3, 8, 19, Call::Delete},      {0x9a2647, 0x24, 0, Call::Query},
    {0x99f2f8, 0x24, 1, Call::AddRef},   {0x9a2798, 0x24, 2, Call::Release},   {0x9a10e9, 0x24, 3, Call::Flush},
    {0x99eadb, 0x24, 21, Call::Delete},  {0x9a264f, 0x34, 0, Call::Query},     {0x99f300, 0x34, 1, Call::AddRef},
    {0x9a27a0, 0x34, 2, Call::Release},  {0x99eae3, 0x34, 21, Call::Delete},
    // not thunks
    {0x9a2740, 0, 6, Call::Counted},     {0x9a2bd0, 0, 7, Call::Counted},      {0x9a2ba0, 0, 8, Call::PositionTo},
    {0x9a27e0, 0, 9, Call::SeekTo},      {0x99f330, 4, 3, Call::AsRecord},
};

} // namespace

// Each slot called through the side's own table (the original's checked to hold the entry's RVA), so a
// face whose slots sit elsewhere in ours, or whose offset differs, runs another function or on another object.
DIFF_TEST(cGZDBSDFRecord_FaceSlots, 0x9a2637)
{
    InitFakes();
    Stands stands;
    shape::StandIn fileDestruct{0x1c0e6d, const_cast<uint8_t *>(&cRZFile_Destructor), &StandFileDestruct};
    const uint32_t ids[] = {cGZDBSDFRecord::kIid, 1, 0xe56b8f03, 0x051b11bd, 0xc51b11cb, 0x12345678};
    std::mt19937 rng(0x9a2637);
    for (const FaceSlot &t : kFaceSlots) {
        for (int i = 0; i < 60; ++i) {
            Base base;
            base.Build(rng);
            PickScript(rng);
            if (i % 4) {
                base.open = true;
                base.mode = 1 + i % 3; // read, write, create: each body past its own refusals
            }
            const uint32_t id = ids[i % 6], value = rng() % 0x3000;
            auto call = [&](uint8_t *o) -> uint64_t {
                switch (t.call) {
                case Call::Query: {
                    void *out = nullptr;
                    const bool answer = CallFace<bool>(o, t.face, t.slot, id, &out);
                    gLog.push_back(out ? static_cast<uint8_t *>(out) - o : -1);
                    return answer;
                }
                case Call::AddRef: return CallFace<uint32_t>(o, t.face, t.slot);
                case Call::Release: // a reference stays: the last one's delete is the destructor test's
                    CallFace<uint32_t>(o, 0, 1);
                    CallFace<uint32_t>(o, 0, 1);
                    CallFace<uint32_t>(o, 0, 1);
                    return CallFace<uint32_t>(o, t.face, t.slot);
                case Call::Void: return CallFace<bool>(o, t.face, t.slot, static_cast<void *>(gFileTable), value);
                case Call::Size: return CallFace<uint32_t>(o, t.face, t.slot);
                case Call::SetSize:
                case Call::Seek: return CallFace<bool>(o, t.face, t.slot, value);
                case Call::Flush: {
                    const uint32_t r = CallFace<uint32_t>(o, t.face, t.slot);
                    return base.open && base.mode != cGZDBSDFRecord::kModeRead ? (r & 0xff) : 0;
                }
                case Call::Delete: return CallFace<void *>(o, t.face, t.slot, value & ~1u) == o;
                case Call::Counted: return CallFace<uint32_t>(o, t.face, t.slot, static_cast<void *>(gFileTable), value);
                case Call::PositionTo: {
                    int32_t position = 0x5a5a;
                    const bool answer = CallFace<bool>(o, t.face, t.slot, &position);
                    gLog.push_back(position);
                    return answer;
                }
                case Call::SeekTo: return CallFace<bool>(o, t.face, t.slot, value, value % 3); // the origins the table has
                case Call::AsRecord: return CallFace<uint8_t *>(o, t.face, t.slot) - o;
                }
                return 0;
            };
            Slot probe;
            Prepare(probe, base, vtpair::Side::Original);
            const void *const *table;
            std::memcpy(&table, probe.Object() + t.face, sizeof(table));
            if (table[t.slot] != ctx.image.At<void>(t.rva)) {
                ctx.Fail("0x%x is not slot %u of the original's table at +0x%x", t.rva, t.slot, t.face);
                break;
            }
            char what[32];
            std::snprintf(what, sizeof(what), "entry 0x%x", t.rva);
            const Outcome want = Run(base, vtpair::Side::Original, call);
            const Outcome got = Run(base, vtpair::Side::Ours, call);
            Compare(ctx, what, i, want, got, "slot");
        }
    }
}
