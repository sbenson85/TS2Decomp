// Differential tests for cGZDBSegmentPackedFile: the info slot, reads, the scratch copy, close and compact.
// Fixtures (the arena, the fake store and file objects, the comparison helpers): gz_dbsegment_io_fixtures.h.
#include "gz_dbsegment_io_fixtures.h"

// ---- The info slot (vf51) ----

namespace {

constexpr int64_t kSubLock = 110, kSubUnlock = 111, kHas35 = 112, kSize36 = 113, kOff30 = 114, kStore4 = 115, kStore5 = 116;
bool gHasDir = false;
uint32_t gSize36 = 0, gOff30 = 0, gStore4 = 0, gStore5 = 0;

void __fastcall RecSubLock13(void *self, void *)
{
    Push(kSubLock, Off(self), 0);
}

void __fastcall RecSubUnlock14(void *self, void *)
{
    Push(kSubUnlock, Off(self), 0);
}

uint8_t __fastcall RecSub35Has(void *self, void *, const uint32_t *key)
{
    Push(kHas35, Off(self), 0);
    for (int i = 0; i < 4; ++i) gLog.push_back(key[i]);
    return gHasDir;
}

uint32_t __fastcall RecSub36Size(void *self, void *, const uint32_t *key)
{
    Push(kSize36, Off(self), 0);
    for (int i = 0; i < 4; ++i) gLog.push_back(key[i]);
    return gSize36;
}

uint32_t __fastcall RecPrim30Off(void *self, void *, const uint32_t *key)
{
    Push(kOff30, Off(self), 0);
    for (int i = 0; i < 4; ++i) gLog.push_back(key[i]);
    return gOff30;
}

uint32_t __fastcall RecStore4Fn(void *self, void *)
{
    Push(kStore4, Off(self), 0);
    return gStore4;
}

uint32_t __fastcall RecStore5Fn(void *self, void *)
{
    Push(kStore5, Off(self), 0);
    return gStore5;
}

void DescribeInfo(const PackedFileInfo &info, std::vector<int64_t> &out)
{
    const uint32_t scalars[] = {info.fileLength, info.storeBegin, info.storeEnd, info.zero0C, info.headerBytes, info.extentA, info.extentALength,
                                info.extentB, info.extentBLength, info.indexOffset, info.indexSize, info.totalA, info.totalB};
    for (uint32_t v : scalars) out.push_back(v);
    for (const auto *vec : {&info.freeA, &info.freeB}) {
        out.push_back(static_cast<int64_t>(vec->size()));
        out.push_back(static_cast<int64_t>(vec->capacity()));
        for (const auto &p : *vec) {
            out.push_back(p.first);
            out.push_back(p.second);
        }
    }
}

} // namespace

DIFF_TEST(cGZDBSegmentPackedFile_GetInfo, 0x9ab980)
{
    InitRecordFakes();
    ServiceScope service(ctx);
    gStoreTab[4] = reinterpret_cast<void *>(&RecStore4Fn);
    gStoreTab[5] = reinterpret_cast<void *>(&RecStore5Fn);
    using Fn = void(__thiscall *)(void *, PackedFileInfo *);
    auto orig = ctx.Original<Fn>(0x9ab980);
    Tables plain = MakeTables(ctx);
    plain.sub[13] = reinterpret_cast<void *>(&RecSubLock13);
    plain.sub[14] = reinterpret_cast<void *>(&RecSubUnlock14);
    plain.sub[35] = reinterpret_cast<void *>(&RecSub35Has);
    plain.sub[36] = reinterpret_cast<void *>(&RecSub36Size);
    plain.primary[30] = reinterpret_cast<void *>(&RecPrim30Off);
    Tables routed = plain;
    routed.primary[51] = reinterpret_cast<void *>(&A::GetInfo);
    std::mt19937 rng(0x9ab980);
    int withDir = 0, withStore = 0, grew = 0, inPlace = 0;
    for (int i = 0; i < 1000; ++i) {
        Image s = MakeImage(rng);
        Wire(s);
        if (rng() % 4 == 0) SetWord(s, 0x30, 0); // no store
        std::map<uint32_t, uint32_t> treeA, treeB;
        for (unsigned n = rng() % 7; n > 0; --n) treeA[static_cast<uint32_t>(rng() % 500)] = static_cast<uint32_t>(rng() % 90);
        for (unsigned n = rng() % 7; n > 0; --n) treeB[static_cast<uint32_t>(rng() % 500)] = static_cast<uint32_t>(rng() % 90);
        gHasDir = rng() % 2;
        gSize36 = static_cast<uint32_t>(rng() % 5000);
        gOff30 = static_cast<uint32_t>(rng());
        gStore4 = static_cast<uint32_t>(rng());
        gStore5 = static_cast<uint32_t>(rng());
        gLengths = {static_cast<uint32_t>(rng())};
        uint32_t infoSeed = static_cast<uint32_t>(rng());
        auto run = [&](const Tables &t, auto call) {
            return Run(t, s, [&](uint8_t *self) -> uint64_t {
                std::memcpy(self + 0x184, &treeA, 8);
                std::memcpy(self + 0x18c, &treeB, 8);
                // The vectors may hold entries and spare room already.
                std::mt19937 build(infoSeed);
                auto *info = new PackedFileInfo();
                for (auto *vec : {&info->freeA, &info->freeB}) {
                    unsigned pre = build() % 3, spare = build() % 4;
                    vec->reserve(pre + spare);
                    for (unsigned k = 0; k < pre; ++k) vec->emplace_back(build(), build());
                }
                // Whatever the object held before: every scalar is rewritten by the call.
                for (uint32_t *field : {&info->fileLength, &info->storeBegin, &info->storeEnd, &info->zero0C, &info->headerBytes, &info->extentA,
                                        &info->extentALength, &info->extentB, &info->extentBLength, &info->indexOffset, &info->indexSize, &info->totalA,
                                        &info->totalB})
                    *field = build();
                call(self, info);
                DescribeInfo(*info, gLog);
                delete info;
                std::memset(self + 0x184, 0, 16);
                return 0;
            });
        };
        auto a = run(plain, [&](uint8_t *self, PackedFileInfo *info) { orig(self, info); });
        auto b = run(plain, [&](uint8_t *self, PackedFileInfo *info) { Obj(self)->cGZDBSegmentPackedFile::GetInfo(info); });
        auto c = run(routed, [&](uint8_t *self, PackedFileInfo *info) { VirtualSlot<Fn>(self, 51)(self, info); });
        Compare(ctx, "GetInfo", a, b, c);
        withDir += gHasDir;
        withStore += s[0x30] + s[0x31] + s[0x32] + s[0x33] != 0;
        // Growth versus in-place appends, from the vector capacities before and after (rebuilt with the same seed).
        std::mt19937 probe(infoSeed);
        for (int v = 0; v < 2; ++v) {
            unsigned pre = probe() % 3, spare = probe() % 4;
            for (unsigned k = 0; k < pre * 2; ++k) (void)probe();
            size_t add = (v == 0 ? treeA : treeB).size();
            if (add == 0) continue;
            if (pre + add > pre + spare) ++grew; else ++inPlace;
        }
    }
    if (withDir < 300 || withStore < 500 || grew < 500 || inPlace < 200)
        ctx.Fail("GetInfo: setup reaches too little (%d with the DIR record, %d with a store, %d growing appends, %d in-place appends)", withDir, withStore, grew, inPlace);
}

// ---- Reading a record's bytes (vf28) ----

namespace {

constexpr int64_t kSeek12 = 80, kRead14 = 81, kSub5 = 82;
std::vector<uint8_t> gPendingFlags{0};
uint32_t gSeekDelta = 0, gSeekMut = 0;
uint8_t gIoRet = 1;

uint32_t __fastcall RecSeek12(void *self, void *, uint32_t position)
{
    Push(kSeek12, Off(self), position);
    if (gSeekMut != 0) *reinterpret_cast<uint32_t *>(gArena + 0xf4) += gSeekMut;
    return position + gSeekDelta;
}

uint8_t __fastcall RecRead14(void *self, void *, const void *destination, uint32_t count)
{
    Push(kRead14, Off(self), destination == nullptr ? -1 : Off(destination));
    gLog.push_back(count);
    return gIoRet;
}

uint8_t __fastcall RecSub5Flags(void *self, void *)
{
    Push(kSub5, Off(self), 0);
    return gPendingFlags[RecIndex(self) % gPendingFlags.size()];
}

} // namespace

DIFF_TEST(cGZDBSegmentPackedFile_ReadRecordData, 0x9af7d0)
{
    InitRecordFakes();
    gFileTab[12] = reinterpret_cast<void *>(&RecSeek12);
    gFileTab[14] = reinterpret_cast<void *>(&RecRead14);
    gRecSub[5] = reinterpret_cast<void *>(&RecSub5Flags);
    using Fn = uint32_t(__thiscall *)(void *, const uint32_t *, void *, uint32_t *);
    auto orig = ctx.Original<Fn>(0x9af7d0);
    Tables plain = MakeTables(ctx);
    plain.sub[5] = reinterpret_cast<void *>(&RecOpen5);
    Tables routed = plain;
    routed.primary[28] = reinterpret_cast<void *>(&A::ReadRecordData);
    std::mt19937 rng(0x9af7d0);
    int pendingHits = 0, noRecord = 0, sizeQueries = 0, reads = 0, shortReads = 0, seekMissed = 0, ioFailed = 0, unreadable = 0;
    for (int i = 0; i < 2500; ++i) {
        Image s = MakeImage(rng);
        Wire(s);
        std::vector<void *> addresses;
        PendingBuild b = MakeRecords(s, rng, rng() % 7, addresses);
        LocalPending map;
        for (size_t k = 0; k < b.keys.size(); ++k) map[b.keys[k]] = addresses[k];
        s[0x24] = PickFlag(rng);
        bool tryOpen = rng() % 3 == 0;
        s[0x28] = tryOpen ? 1 + rng() % 3 : 0;
        s[0x29] = tryOpen ? static_cast<uint8_t>(rng() % 3) : 0;
        gOpensFile = rng() % 2;
        gPendingFlags.clear();
        for (int k = 0; k < 3; ++k) gPendingFlags.push_back(static_cast<uint8_t>(rng() % 4));
        gFindRet = (rng() % 5 == 0) ? nullptr : static_cast<void *>(gArena + kHit);
        SetWord(s, kHit + 0, rng() % 4 == 0 ? PickWord(rng) : static_cast<uint32_t>(rng() % 1000));
        SetWord(s, kHit + 4, rng() % 3 == 0 ? static_cast<uint32_t>(rng() % 20) : PickWord(rng));
        SetWord(s, kHit + 8, PickWord(rng));
        SetWord(s, 0xf4, static_cast<uint32_t>(rng() % 100));
        gSeekDelta = rng() % 4 == 0 ? 1 : 0;
        gSeekMut = rng() % 4 == 0 ? 7 : 0;
        if (gSeekMut != 0 && rng() % 2) gSeekDelta = gSeekMut; // lands only when +0xf4 is read again
        gIoRet = rng() % 4 == 0 ? 0 : static_cast<uint8_t>(1 + rng() % 3);
        std::array<uint32_t, 4> key = (!b.keys.empty() && rng() % 2) ? b.keys[rng() % b.keys.size()] : SmallKey(rng);
        std::memcpy(s.data() + kRecIn, key.data(), 16);
        bool nullDestination = rng() % 4 == 0;
        SetWord(s, kDst + 8, rng() % 3 == 0 ? static_cast<uint32_t>(rng()) : static_cast<uint32_t>(rng() % 30));
        auto call = [&](auto fn) {
            return [&, fn](uint8_t *self) -> uint64_t {
                std::memcpy(self + 0x110, &map, 8);
                gFindIdx = 0;
                uint64_t r = fn(self, reinterpret_cast<const uint32_t *>(self + kRecIn), nullDestination ? nullptr : static_cast<void *>(self + 0x390),
                                reinterpret_cast<uint32_t *>(self + kDst + 8));
                std::memset(self + 0x110, 0, 8);
                return r;
            };
        };
        auto a = Run(plain, s, call([&](uint8_t *self, const uint32_t *k, void *d, uint32_t *n) { return orig(self, k, d, n); }));
        auto bb = Run(plain, s, call([&](uint8_t *self, const uint32_t *k, void *d, uint32_t *n) { return Obj(self)->cGZDBSegmentPackedFile::ReadRecordData(k, d, n); }));
        auto c = Run(routed, s, call([&](uint8_t *self, const uint32_t *k, void *d, uint32_t *n) { return VirtualSlot<Fn>(self, 28)(self, k, d, n); }));
        Compare(ctx, "ReadRecordData", a, bb, c);
        bool sawSub5 = false, sawRead = false, sawSeek = false, sawFind = false;
        for (int64_t v : a.log) {
            sawSub5 |= v == kSub5;
            sawRead |= v == kRead14;
            sawSeek |= v == kSeek12;
            sawFind |= v == kFind11;
        }
        pendingHits += sawSub5 && !sawFind;
        noRecord += sawFind && !sawSeek && !sawRead && a.result == 0xffffffffull;
        sizeQueries += sawFind && nullDestination && a.result != 0xffffffffull;
        reads += sawRead;
        shortReads += sawRead && static_cast<uint32_t>(a.log[a.log.size() - 1]) < 20;
        seekMissed += sawSeek && !sawRead;
        ioFailed += sawRead && a.result == 0;
        unreadable += (s[0x24] & 1) == 0;
    }
    if (pendingHits < 100 || noRecord < 100 || sizeQueries < 100 || reads < 300 || seekMissed < 100 || ioFailed < 50 || unreadable < 300)
        ctx.Fail("ReadRecordData: setup reaches too little (%d pending, %d no record, %d size queries, %d reads, %d missed seeks, %d failed reads, %d unreadable)",
                 pendingHits, noRecord, sizeQueries, reads, seekMissed, ioFailed, unreadable);
}

// ---- The scratch copy (vf34): the scratch file is a real constructed object whose game vtable slots are patched ----

namespace {

constexpr int64_t kScrAddRef = 70, kScrRelease = 71, kScrInit = 72, kScrShutdown = 73, kScrSetPath = 74, kScrOpen = 75, kScrClose = 76, kCopy35 = 77;
std::vector<const void *> gSeen;
bool gInitOk = true, gSetPathOk = true, gOpenOk = true;
uint32_t gCopyResult = 0;

// A small id per object, in order of first appearance in the run (the scratch file lives on the heap, so its
// address differs between runs).
int64_t IdOf(const void *p)
{
    for (size_t i = 0; i < gSeen.size(); ++i) if (gSeen[i] == p) return static_cast<int64_t>(i);
    gSeen.push_back(p);
    return static_cast<int64_t>(gSeen.size() - 1);
}

uint32_t __fastcall ScrAddRef(void *self, void *)
{
    Push(kScrAddRef, IdOf(self), 0);
    return 1;
}

uint32_t __fastcall ScrRelease(void *self, void *)
{
    Push(kScrRelease, IdOf(self), 0);
    return 1;
}

uint8_t __fastcall ScrInit(void *self, void *)
{
    Push(kScrInit, IdOf(self), 0);
    return gInitOk;
}

uint8_t __fastcall ScrShutdown(void *self, void *)
{
    Push(kScrShutdown, IdOf(self), 0);
    return 1;
}

uint8_t __fastcall ScrSetPath(void *self, void *, void *path)
{
    Push(kScrSetPath, IdOf(self), Off(path));
    return gSetPathOk;
}

uint8_t __fastcall ScrOpen(void *self, void *, uint32_t a, uint32_t b)
{
    Push(kScrOpen, IdOf(static_cast<uint8_t *>(self) - 4), a & 0xff);
    gLog.push_back(b & 0xff);
    return gOpenOk;
}

void __fastcall ScrClose(void *self, void *)
{
    Push(kScrClose, IdOf(static_cast<uint8_t *>(self) - 4), 0);
}

uint32_t __fastcall RecCopy35(void *self, void *, void *sub, uint32_t a2, uint32_t a3, uint32_t a4)
{
    Push(kCopy35, Off(self), IdOf(static_cast<uint8_t *>(sub) - 4));
    gLog.push_back(a2);
    gLog.push_back(a3);
    gLog.push_back(a4);
    return gCopyResult;
}

} // namespace

DIFF_TEST(cGZDBSegmentPackedFile_CopyToFile, 0x9a8f00)
{
    WorldScope world(ctx);
    InitFakes();
    // The scratch file's vtables are the game's: patch the slots the function calls.
    SlotPatch p1(ctx, cGZDBSegmentPackedFile::kVTable, 1, reinterpret_cast<void *>(&ScrAddRef));
    SlotPatch p2(ctx, cGZDBSegmentPackedFile::kVTable, 2, reinterpret_cast<void *>(&ScrRelease));
    SlotPatch p4(ctx, cGZDBSegmentPackedFile::kVTable, 4, reinterpret_cast<void *>(&ScrInit));
    SlotPatch p5(ctx, cGZDBSegmentPackedFile::kVTable, 5, reinterpret_cast<void *>(&ScrShutdown));
    SlotPatch p9(ctx, cGZDBSegmentPackedFile::kVTable, 9, reinterpret_cast<void *>(&ScrSetPath));
    SlotPatch s5(ctx, cGZDBSegmentPackedFile::kSubVTable, 5, reinterpret_cast<void *>(&ScrOpen));
    SlotPatch s9(ctx, cGZDBSegmentPackedFile::kSubVTable, 9, reinterpret_cast<void *>(&ScrClose));
    // Ours builds its scratch file with `new`, which carries our own tables: the same slots there.
    const void *own = cGZDBSegmentPackedFile::OwnVTable(), *ownSegment = cGZDBSegmentPackedFile::OwnSegmentVTable();
    OwnSlotPatch o1(own, 1, reinterpret_cast<void *>(&ScrAddRef));
    OwnSlotPatch o2(own, 2, reinterpret_cast<void *>(&ScrRelease));
    OwnSlotPatch o4(own, 4, reinterpret_cast<void *>(&ScrInit));
    OwnSlotPatch o5(own, 5, reinterpret_cast<void *>(&ScrShutdown));
    OwnSlotPatch o9(own, 9, reinterpret_cast<void *>(&ScrSetPath));
    OwnSlotPatch os5(ownSegment, 5, reinterpret_cast<void *>(&ScrOpen));
    OwnSlotPatch os9(ownSegment, 9, reinterpret_cast<void *>(&ScrClose));
    using Fn = uint32_t(__thiscall *)(void *, void *, uint32_t, uint32_t, uint32_t);
    auto orig = ctx.Original<Fn>(0x9a8f00);
    Tables plain = MakeTables(ctx);
    plain.primary[35] = reinterpret_cast<void *>(&RecCopy35);
    Tables routed = plain;
    routed.primary[34] = reinterpret_cast<void *>(&A::CopyToFile);
    std::mt19937 rng(0x9a8f00);
    int full = 0, initFailed = 0, pathFailed = 0, openFailed = 0, flagZero = 0, flagOne = 0;
    for (int i = 0; i < 1200; ++i) {
        ResetWorld();
        Image img = MakeImage(rng);
        Wire(img);
        std::memcpy(gArena, img.data(), kBytes);
        gInitOk = rng() % 5 != 0;
        gSetPathOk = rng() % 5 != 0;
        gOpenOk = rng() % 5 != 0;
        gCopyResult = static_cast<uint32_t>(rng());
        uint32_t a2 = static_cast<uint32_t>(rng());
        // The bytes decide the Open flag; the rest of the dwords is arbitrary.
        uint32_t a3 = (static_cast<uint32_t>(rng()) & ~0xffu) | (rng() % 3 == 0 ? 0 : 1 + rng() % 255);
        uint32_t a4 = (static_cast<uint32_t>(rng()) & ~0xffu) | (rng() % 3 == 0 ? 0 : 1 + rng() % 255);
        void *path = gArena + kRecIn;
        Snapshot snap;
        snap.Take();
        auto run = [&](const Tables &t, auto call) {
            return WorldRun(snap, t, [&](uint8_t *self) -> uint64_t {
                gSeen.clear();
                return call(self);
            });
        };
        auto a = run(plain, [&](uint8_t *self) -> uint64_t { return orig(self, path, a2, a3, a4); });
        auto b = run(plain, [&](uint8_t *self) -> uint64_t { return Obj(self)->cGZDBSegmentPackedFile::CopyToFile(path, reinterpret_cast<cIGZPersistResourceKeyFilter *>(static_cast<uintptr_t>(a2)), a3, a4); });
        auto c = run(routed, [&](uint8_t *self) -> uint64_t { return VirtualSlot<Fn>(self, 34)(self, path, a2, a3, a4); });
        WorldCompare(ctx, "CopyToFile", a, b, c);
        bool called35 = false;
        for (int64_t v : a.log) if (v == kCopy35) called35 = true;
        full += called35;
        initFailed += !gInitOk;
        pathFailed += gInitOk && !gSetPathOk;
        openFailed += gInitOk && gSetPathOk && !gOpenOk;
        bool flag = ((a3 & 0xff) == 0 || (a4 & 0xff) == 0);
        if (gInitOk && gSetPathOk) { flagOne += flag; flagZero += !flag; }
    }
    if (full < 300 || initFailed < 100 || pathFailed < 100 || openFailed < 100 || flagOne < 200 || flagZero < 100)
        ctx.Fail("CopyToFile: setup reaches too little (%d complete, %d init failures, %d path failures, %d open failures, %d flag 1, %d flag 0)", full, initFailed,
                 pathFailed, openFailed, flagOne, flagZero);
}

namespace {

// Close (0x9a80c0) and its subobject slot (0x9a8080): the same trials, three ways of making the call.
// `routedSub9` is ours for the slot-9 trial (the third side goes through the vtable), null otherwise.
template <typename RunA, typename RunB, typename RunC>
void CloseTrials(difftest::Context &ctx, const char *name, uint32_t seed, void *routedSub9, RunA runA, RunB runB, RunC runC)
{
    InitCloseFakes();
    HelperFakes helpers(ctx);
    Tables plain = MakeTables(ctx);
    plain.sub[10] = reinterpret_cast<void *>(&Flush10);
    Tables routed = plain;
    if (routedSub9 != nullptr) routed.sub[9] = routedSub9;
    std::mt19937 rng(seed);
    int closedFile = 0, readOnly = 0, flushed = 0, committed = 0, noFlush = 0, withStore = 0, withMaps = 0, treeNodes = 0;
    for (int i = 0; i < 1500; ++i) {
        ResetWorld();
        Image img = MakeImage(rng);
        WireClose(img);
        static const uint8_t states[] = {0, 1, 2, 3, 3, 3, 0x83, 0xff, 0xfc};
        img[0x24] = states[rng() % 9];
        if (rng() % 4 == 0) SetWord(img, 0x30, 0);
        img[0x34] = rng() % 3 ? 0 : 1 + rng() % 200;
        img[0x19d] = rng() % 3 ? 0 : 1 + rng() % 200;
        img[0x178] = rng() % 3 ? 0 : 1 + rng() % 200;
        std::memcpy(gArena, img.data(), kBytes);
        auto r1 = BuildRanges(rng, 0x184, 8);
        auto r2 = BuildRanges(rng, 0x18c, 8);
        gFlushAnswer = rng() % 4 == 0 ? static_cast<uint8_t>(rng()) : 1;
        uint32_t flush = (static_cast<uint32_t>(rng()) & ~0xffu) | (rng() % 3 == 0 ? 0 : 1 + rng() % 255);
        bool hasMaps = rng() % 3 != 0;
        uint32_t mapSeed = static_cast<uint32_t>(rng());
        Snapshot snap;
        snap.Take();
        auto run = [&](const Tables &t, auto fn) {
            return WorldRun(snap, t, [&](uint8_t *self) -> uint64_t { return WithMaps(self, hasMaps, mapSeed, [&](uint8_t *p) -> uint64_t { return fn(p, flush) & 0xff; }); });
        };
        auto a = run(plain, runA);
        auto b = run(plain, runB);
        auto c = run(routed, runC);
        WorldCompare(ctx, name, a, b, c);
        bool open = (img[0x24] & 3) != 0, writable = (img[0x24] & 2) != 0;
        bool doFlush = open && writable && (flush & 0xff) != 0;
        closedFile += !open;
        readOnly += open && !writable;
        flushed += doFlush;
        noFlush += writable && open && !doFlush;
        bool pending = img[0x34] || img[0x19d] || img[0x178];
        committed += doFlush && pending;
        withStore += (img[0x30] | img[0x31] | img[0x32] | img[0x33]) != 0;
        withMaps += hasMaps;
        treeNodes += !r1.empty() && !r2.empty();
    }
    if (closedFile < 100 || readOnly < 100 || flushed < 200 || committed < 100 || noFlush < 50 || withStore < 800 || withMaps < 800 || treeNodes < 400)
        ctx.Fail("%s: setup reaches too little (%d closed, %d read-only, %d flushed, %d committed, %d no-flush, %d stores, %d maps, %d trees)", name, closedFile,
                 readOnly, flushed, committed, noFlush, withStore, withMaps, treeNodes);
}

} // namespace

DIFF_TEST(cGZDBSegmentPackedFile_Close, 0x9a80c0)
{
    WorldScope world(ctx);
    using Fn = uint8_t(__thiscall *)(void *, uint32_t);
    auto orig = ctx.Original<Fn>(0x9a80c0);
    CloseTrials(
        ctx, "Close", 0x9a80c0, nullptr, [&](uint8_t *p, uint32_t flush) -> uint64_t { return orig(p, flush); },
        [&](uint8_t *p, uint32_t flush) -> uint64_t { return Obj(p)->cGZDBSegmentPackedFile::CloseFile(flush); },
        [&](uint8_t *p, uint32_t flush) -> uint64_t { return Obj(p)->cGZDBSegmentPackedFile::CloseFile(flush); });
}

DIFF_TEST(cGZDBSegmentPackedFile_CloseSlot, 0x9a8080)
{
    WorldScope world(ctx);
    using Fn = uint8_t(__thiscall *)(void *);
    auto orig = ctx.Original<Fn>(0x9a8080);
    CloseTrials(
        ctx, "CloseSlot", 0x9a8080, reinterpret_cast<void *>(&A::Close),
        [&](uint8_t *p, uint32_t) -> uint64_t { return orig(p + 4); },
        [&](uint8_t *p, uint32_t) -> uint64_t { return Hooked(&A::Close, p + 4); },
        [&](uint8_t *p, uint32_t) -> uint64_t { return VirtualSlot<Fn>(p + 4, 9)(p + 4); });
}

DIFF_TEST(cGZDBSegmentPackedFile_Reopen, 0x9b0620)
{
    WorldScope world(ctx);
    InitCloseFakes();
    HelperFakes helpers(ctx);
    using Fn = uint8_t(__thiscall *)(void *);
    auto orig = ctx.Original<Fn>(0x9b0620);
    Tables plain = MakeTables(ctx);
    plain.sub[10] = reinterpret_cast<void *>(&Flush10);
    plain.sub[5] = reinterpret_cast<void *>(&ReopenOpen);
    Tables routed = plain;
    routed.primary[23] = reinterpret_cast<void *>(&A::ReopenIfDirty);
    std::mt19937 rng(0x9b0620);
    int nothingPending = 0, notAllowed = 0, reopened = 0;
    for (int i = 0; i < 1500; ++i) {
        ResetWorld();
        Image img = MakeImage(rng);
        WireClose(img);
        static const uint8_t states[] = {0, 1, 2, 3, 3, 3, 0x83, 0xff, 0xfc, 0x02};
        img[0x24] = states[rng() % 10];
        img[0x34] = rng() % 3 ? 0 : 1 + rng() % 200;
        img[0x19d] = rng() % 3 ? 0 : 1 + rng() % 200;
        img[0x178] = rng() % 3 ? 0 : 1 + rng() % 200;
        SetWord(img, 0x17c, (rng() % 2 ? 0x10u : 0u) | (static_cast<uint32_t>(rng()) & ~0x10u));
        SetPointer(img, 0x30, nullptr);
        SetWord(img, 0x1a0, 0);
        SetWord(img, 0x1a4, 0);
        std::memcpy(gArena, img.data(), kBytes);
        auto r1 = BuildRanges(rng, 0x184, 5);
        auto r2 = BuildRanges(rng, 0x18c, 5);
        gFlushAnswer = rng() % 4 == 0 ? static_cast<uint8_t>(rng()) : 1;
        gReopenOpenAnswer = rng() % 3 == 0 ? static_cast<uint8_t>(rng()) : 1;
        Snapshot snap;
        snap.Take();
        auto a = WorldRun(snap, plain, [&](uint8_t *self) -> uint64_t { return orig(self) & 0xff; });
        auto b = WorldRun(snap, plain, [&](uint8_t *self) -> uint64_t { return Obj(self)->cGZDBSegmentPackedFile::ReopenIfDirty() & 0xff; });
        auto c = WorldRun(snap, routed, [&](uint8_t *self) -> uint64_t { return VirtualSlot<Fn>(self, 23)(self) & 0xff; });
        WorldCompare(ctx, "ReopenIfDirty", a, b, c);
        bool anyFlag = img[0x34] || img[0x19d] || img[0x178];
        nothingPending += !anyFlag;
        notAllowed += anyFlag && !(img[0x17c] & 0x10);
        for (size_t k = 0; k + 2 < a.log.size(); k += 3) {
            if (a.log[k] == kReopenOpen) { ++reopened; break; }
        }
        (void)r1;
        (void)r2;
    }
    if (nothingPending < 300 || notAllowed < 150 || reopened < 200) ctx.Fail("ReopenIfDirty: setup reaches too little (%d nothing pending, %d not allowed, %d reopened)", nothingPending, notAllowed, reopened);
}

DIFF_TEST(cGZDBSegmentPackedFile_Compact, 0x9a8370)
{
    InitCloseFakes();
    HelperFakes helpers(ctx);
    using Fn = uint8_t(__thiscall *)(void *);
    auto orig = ctx.Original<Fn>(0x9a8370);
    Tables plain = MakeTables(ctx);
    plain.sub[5] = reinterpret_cast<void *>(&RecOpen5);
    Tables routed = plain;
    routed.primary[36] = reinterpret_cast<void *>(&A::Compact);
    std::mt19937 rng(0x9a8370);
    int ran = 0, busy = 0, closedFile = 0, opened = 0;
    for (int i = 0; i < 1500; ++i) {
        Image s = MakeImage(rng);
        WireClose(s);
        static const uint8_t states[] = {0, 1, 2, 3, 3, 0x83, 0xff, 0x80};
        s[0x24] = states[rng() % 8];
        s[0x19e] = rng() % 3 ? 0 : 1 + rng() % 200;
        bool tryOpen = rng() % 2 == 0;
        s[0x28] = tryOpen ? 1 + rng() % 3 : 0;
        s[0x29] = tryOpen ? static_cast<uint8_t>(rng() % 3) : 0;
        gOpensFile = rng() % 2;
        gCompactAnswer = rng() % 4 == 0 ? static_cast<uint8_t>(rng()) : 1;
        auto a = Run(plain, s, [&](uint8_t *self) -> uint64_t { return orig(self) & 0xff; });
        auto b = Run(plain, s, [&](uint8_t *self) -> uint64_t { return Obj(self)->cGZDBSegmentPackedFile::Compact() & 0xff; });
        auto c = Run(routed, s, [&](uint8_t *self) -> uint64_t { return VirtualSlot<Fn>(self, 36)(self) & 0xff; });
        Compare(ctx, "Compact", a, b, c);
        for (size_t k = 0; k + 2 < a.log.size(); k += 3) {
            if (a.log[k] == kCompactCall) { ++ran; break; }
        }
        busy += s[0x19e] != 0;
        closedFile += (s[0x24] & 3) == 0;
        for (size_t k = 0; k + 2 < a.log.size(); k += 3) {
            if (a.log[k] == kOpen5) { ++opened; break; }
        }
    }
    if (ran < 300 || busy < 300 || closedFile < 100 || opened < 100) ctx.Fail("Compact: setup reaches too little (%d ran, %d busy, %d closed, %d auto-opened)", ran, busy, closedFile, opened);
}

namespace {

// The record store at +0x30 may be absent (or created by the fake index load); the first load decides.
void PrepareStoreTrial(Image &s, std::mt19937 &rng)
{
    WireClose(s);
    static const uint8_t states[] = {0, 1, 2, 3, 3, 0x83};
    s[0x24] = states[rng() % 6];
    if (rng() % 2) SetWord(s, 0x30, 0);
    bool tryOpen = rng() % 2 == 0;
    s[0x28] = tryOpen ? 1 + rng() % 3 : 0;
    s[0x29] = tryOpen ? static_cast<uint8_t>(rng() % 3) : 0;
    gOpensFile = rng() % 2;
    gLoadIndexAnswer = rng() % 2;
    gLoadCreatesStore = rng() % 2;
    gCountAnswer = static_cast<uint32_t>(rng());
    gStore10Answer = static_cast<uint32_t>(rng());
}

} // namespace

DIFF_TEST(cGZDBSegmentPackedFile_GetRecordCount, 0x9a9880)
{
    InitCloseFakes();
    HelperFakes helpers(ctx);
    using Fn = uint32_t(__thiscall *)(void *, uint32_t);
    auto orig = ctx.Original<Fn>(0x9a9880);
    Tables plain = MakeTables(ctx);
    plain.sub[5] = reinterpret_cast<void *>(&RecOpen5);
    Tables routed = plain;
    routed.sub[44] = reinterpret_cast<void *>(&A::DoGetRecordCount);
    std::mt19937 rng(0x9a9880);
    int filtered = 0, loaded = 0, counted = 0, noStore = 0;
    for (int i = 0; i < 1500; ++i) {
        Image s = MakeImage(rng);
        PrepareStoreTrial(s, rng);
        uint32_t filter = rng() % 2 ? 0 : static_cast<uint32_t>(rng());
        auto a = Run(plain, s, [&](uint8_t *self) -> uint64_t { return orig(self + 4, filter); });
        auto b = Run(plain, s, [&](uint8_t *self) -> uint64_t { return Hooked(&A::DoGetRecordCount, self + 4, filter); });
        auto c = Run(routed, s, [&](uint8_t *self) -> uint64_t { return VirtualSlot<Fn>(self + 4, 44)(self + 4, filter); });
        Compare(ctx, "DoGetRecordCount", a, b, c);
        filtered += filter != 0;
        for (size_t k = 0; k + 2 < a.log.size(); k += 3) {
            if (a.log[k] == kLoadIndexCall) { ++loaded; break; }
        }
        for (size_t k = 0; k + 2 < a.log.size(); k += 3) {
            if (a.log[k] == kStore3) { ++counted; break; }
        }
        noStore += filter == 0 && a.result == 0;
    }
    if (filtered < 500 || loaded < 200 || counted < 300 || noStore < 50) ctx.Fail("DoGetRecordCount: setup reaches too little (%d filtered, %d loads, %d counted, %d no store)", filtered, loaded, counted, noStore);
}

DIFF_TEST(cGZDBSegmentPackedFile_GetResourceKeyList, 0x9a99b0)
{
    InitCloseFakes();
    HelperFakes helpers(ctx);
    using Fn = uint32_t(__thiscall *)(void *, uint32_t, uint32_t);
    auto orig = ctx.Original<Fn>(0x9a99b0);
    Tables plain = MakeTables(ctx);
    plain.sub[5] = reinterpret_cast<void *>(&RecOpen5);
    Tables routed = plain;
    routed.sub[45] = reinterpret_cast<void *>(&A::DoGetResourceKeyList);
    std::mt19937 rng(0x9a99b0);
    int loaded = 0, listed = 0, noStore = 0;
    for (int i = 0; i < 1500; ++i) {
        Image s = MakeImage(rng);
        PrepareStoreTrial(s, rng);
        uint32_t x = static_cast<uint32_t>(rng()), y = static_cast<uint32_t>(rng());
        auto a = Run(plain, s, [&](uint8_t *self) -> uint64_t { return orig(self + 4, x, y); });
        auto b = Run(plain, s, [&](uint8_t *self) -> uint64_t { return Hooked(&A::DoGetResourceKeyList, self + 4, x, y); });
        auto c = Run(routed, s, [&](uint8_t *self) -> uint64_t { return VirtualSlot<Fn>(self + 4, 45)(self + 4, x, y); });
        Compare(ctx, "DoGetResourceKeyList", a, b, c);
        for (size_t k = 0; k + 2 < a.log.size(); k += 3) {
            if (a.log[k] == kLoadIndexCall) { ++loaded; break; }
        }
        for (size_t k = 0; k + 2 < a.log.size(); k += 3) {
            if (a.log[k] == kStore10) { ++listed; break; }
        }
        noStore += a.result == 0 && a.log.size() < 12;
    }
    if (loaded < 200 || listed < 300 || noStore < 50) ctx.Fail("DoGetResourceKeyList: setup reaches too little (%d loads, %d listed, %d no store)", loaded, listed, noStore);
}

DIFF_TEST(cGZDBSegmentPackedFile_TestForRecord, 0x9aa4d0)
{
    InitCloseFakes();
    HelperFakes helpers(ctx);
    using Fn = bool(__thiscall *)(void *, const uint32_t *);
    auto orig = ctx.Original<Fn>(0x9aa4d0);
    Tables plain = MakeTables(ctx);
    plain.sub[5] = reinterpret_cast<void *>(&RecOpen5);
    Tables routed = plain;
    routed.sub[35] = reinterpret_cast<void *>(&A::DoTestForRecord);
    std::mt19937 rng(0x9aa4d0);
    int stored = 0, pendingYes = 0, pendingNo = 0, noStore = 0;
    for (int i = 0; i < 1500; ++i) {
        Image s = MakeImage(rng);
        PrepareStoreTrial(s, rng);
        std::vector<void *> addresses;
        PendingBuild pb = MakeRecords(s, rng, rng() % 9, addresses);
        LocalPending map;
        for (size_t k = 0; k < pb.keys.size(); ++k) map[pb.keys[k]] = addresses[k];
        gFindRet = (rng() % 3 == 0) ? static_cast<void *>(gArena + kHit) : nullptr;
        std::array<uint32_t, 4> key = (!pb.keys.empty() && rng() % 2) ? pb.keys[rng() % pb.keys.size()] : SmallKey(rng);
        std::memcpy(s.data() + kRecIn, key.data(), 16);
        auto call = [&](auto fn) {
            return [&, fn](uint8_t *self) -> uint64_t {
                std::memcpy(self + 0x110, &map, 8);
                uint64_t r = fn(self);
                std::memset(self + 0x110, 0, 8);
                return r;
            };
        };
        auto a = Run(plain, s, call([&](uint8_t *self) { return static_cast<uint64_t>(orig(self + 4, reinterpret_cast<const uint32_t *>(self + kRecIn))) & 0xff; }));
        auto b = Run(plain, s, call([&](uint8_t *self) {
            return static_cast<uint64_t>(Hooked(&A::DoTestForRecord, self + 4, reinterpret_cast<const uint32_t *>(self + kRecIn))) & 0xff;
        }));
        auto c = Run(routed, s, call([&](uint8_t *self) {
            return static_cast<uint64_t>(VirtualSlot<Fn>(self + 4, 35)(self + 4, reinterpret_cast<const uint32_t *>(self + kRecIn))) & 0xff;
        }));
        Compare(ctx, "DoTestForRecord", a, b, c);
        bool inTree = map.count(key) != 0;
        bool anyFind = false;
        for (size_t k = 0; k + 2 < a.log.size(); k += 3) anyFind |= a.log[k] == kFind11;
        stored += anyFind && gFindRet != nullptr && a.result == 1;
        pendingYes += anyFind && gFindRet == nullptr && inTree && a.result == 1;
        pendingNo += anyFind && gFindRet == nullptr && !inTree && a.result == 0;
        noStore += !anyFind;
    }
    if (stored < 100 || pendingYes < 100 || pendingNo < 100 || noStore < 100) ctx.Fail("DoTestForRecord: setup reaches too little (%d stored, %d pending, %d absent, %d no store)", stored, pendingYes, pendingNo, noStore);
}

DIFF_TEST(cGZDBSegmentPackedFile_CopyRecordsTo, 0x9a8fe0)
{
    WorldScope world(ctx);
    ServiceScope service(ctx);
    InitCloseFakes();
    HelperFakes helpers(ctx);
    using Fn = uint32_t(__thiscall *)(void *, void *, uint32_t, uint32_t, uint32_t);
    auto orig = ctx.Original<Fn>(0x9a8fe0);
    Tables plain = MakeTables(ctx);
    plain.sub[13] = reinterpret_cast<void *>(&SubLock13);
    plain.sub[14] = reinterpret_cast<void *>(&SubUnlock14);
    plain.sub[45] = reinterpret_cast<void *>(&SubList45);
    Tables routed = plain;
    routed.primary[35] = reinterpret_cast<void *>(&A::CopyRecordsTo);
    std::mt19937 rng(0x9a8fe0);
    int fromOther = 0, fromSelf = 0, copied = 0, empty = 0, freedList = 0;
    for (int i = 0; i < 1200; ++i) {
        ResetWorld();
        Image img = MakeImage(rng);
        WireClose(img);
        std::memcpy(gArena, img.data(), kBytes);
        gEntries.clear();
        for (unsigned n = rng() % 7; n > 0; --n) gEntries.push_back({static_cast<uint32_t>(rng()), static_cast<uint32_t>(rng()), static_cast<uint32_t>(rng()), static_cast<uint32_t>(rng())});
        gExtraCapacity = rng() % 3;
        gCopyAnswers.clear();
        for (int k = 0; k < 5; ++k) gCopyAnswers.push_back(rng() % 3 == 0 ? static_cast<uint8_t>(rng()) : static_cast<uint8_t>(rng() % 2));
        uint32_t filter = static_cast<uint32_t>(rng());
        uint32_t a3 = (static_cast<uint32_t>(rng()) & ~0xffu) | (rng() % 3 == 0 ? 0 : 1 + rng() % 255);
        uint32_t a4 = static_cast<uint32_t>(rng());
        void *other = gArena + kOther;
        Snapshot snap;
        snap.Take();
        auto run = [&](const Tables &t, auto fn) {
            return WorldRun(snap, t, [&](uint8_t *self) -> uint64_t {
                gCopyIdx = 0;
                gFilledBlock = nullptr;
                return fn(self);
            });
        };
        auto a = run(plain, [&](uint8_t *self) -> uint64_t { return orig(self, other, filter, a3, a4); });
        auto b = run(plain, [&](uint8_t *self) -> uint64_t { return Obj(self)->cGZDBSegmentPackedFile::CopyRecordsTo(static_cast<cIGZPersistDBSegment *>(other), reinterpret_cast<cIGZPersistResourceKeyFilter *>(static_cast<uintptr_t>(filter)), a3, a4); });
        auto c = run(routed, [&](uint8_t *self) -> uint64_t { return VirtualSlot<Fn>(self, 35)(self, other, filter, a3, a4); });
        WorldCompare(ctx, "CopyRecordsTo", a, b, c);
        bool useOther = (a3 & 0xff) != 0;
        fromOther += useOther;
        fromSelf += !useOther;
        copied += a.result != 0;
        empty += gEntries.empty();
        for (size_t k = 0; k + 2 < a.log.size(); k += 3) {
            if (a.log[k] == kSvcFree && a.log[k + 1] == 1) { ++freedList; break; }
        }
    }
    if (fromOther < 300 || fromSelf < 300 || copied < 400 || empty < 100 || freedList < 300)
        ctx.Fail("CopyRecordsTo: setup reaches too little (%d from the other file, %d from this one, %d with copies, %d empty, %d list blocks freed)", fromOther, fromSelf, copied, empty,
                 freedList);
}

// ---- CompactBody (0x9a83d0): full differential coverage of early exits, empty-index fast path, and temp-file rewrite ----

namespace {

constexpr int64_t kCbIsEmpty = 120, kCbTotalSize = 121, kCbKeyList = 122, kCbFlush = 123, kCbSetLen = 124,
                  kCbSetBuf = 125, kCbThisClose = 126, kCbThisOpen = 127, kCbCacheDel = 128, kCbTempName = 129,
                  kCbExists = 130, kCbDelete = 131, kCbMove = 132, kCbScrSetBuf = 133, kCbScrSetNs = 134,
                  kCbScrSetComp = 135, kCbScrAlloc = 136, kCbScrAddFree = 137, kCbScrSetOpts = 138,
                  kCbScrIsOpen = 139, kCbScrCloseRet = 140;
constexpr size_t kCbCache = 0x520;
void *gCbCacheTab[32];

bool gCbIndexEmpty = false;
uint32_t gCbTotalSize = 0;
uint32_t gCbKeyCount = 0;
bool gCbTempOk[2] = {true, true};
int gCbTempIdx = 0;
bool gCbExistsRet[3] = {false, false, false};
int gCbExistsIdx = 0;
bool gCbMoveRet[3] = {true, true, true};
int gCbMoveIdx = 0;
bool gCbAllocOk = true;
uint32_t gCbAllocOut = 0;
bool gCbTempCloseOk = true;
bool gCbTempIsOpen = false;
bool gCbThisCloseOk = true;
uint8_t gCbThisOpenRet = 1;

void PushText(const char *text)
{
    uint32_t h = 2166136261u;
    size_t len = 0;
    if (text != nullptr) {
        for (; text[len] != '\0'; ++len) h = (h ^ static_cast<uint8_t>(text[len])) * 16777619u;
    }
    gLog.push_back(static_cast<int64_t>(len));
    gLog.push_back(static_cast<int64_t>(h));
}

uint8_t __fastcall CbIndexIsEmpty(void *self, void *)
{
    Push(kCbIsEmpty, Off(self), 0);
    return gCbIndexEmpty ? 1 : 0;
}

uint32_t __fastcall CbIndexTotalSize(void *self, void *)
{
    Push(kCbTotalSize, Off(self), 0);
    return gCbTotalSize;
}

uint32_t __fastcall CbIndexKeyList(void *self, void *, void *list, void *filter)
{
    Push(kCbKeyList, Off(self), list == nullptr ? 0 : 1);
    gLog.push_back(filter == nullptr ? 0 : 1);
    return gCbKeyCount;
}

uint8_t __fastcall CbSubFlush(void *self, void *)
{
    Push(kCbFlush, Off(self), 0);
    return 1;
}

uint8_t __fastcall CbFileSetLength(void *self, void *, uint32_t len)
{
    Push(kCbSetLen, Off(self), len);
    return 1;
}

uint8_t __fastcall CbFileSetBuf(void *self, void *, int32_t r, int32_t w)
{
    Push(kCbSetBuf, Off(self), r);
    gLog.push_back(w);
    return 1;
}

uint8_t __fastcall CbThisClose(void *self, void *)
{
    uint32_t opts = 0;
    std::memcpy(&opts, static_cast<const uint8_t *>(self) - 4 + 0x17c, 4);
    Push(kCbThisClose, Off(self), opts);
    return gCbThisCloseOk ? 1 : 0;
}

uint8_t __fastcall CbThisOpen(void *self, void *, uint32_t a, uint32_t b)
{
    Push(kCbThisOpen, Off(self), a & 0xff);
    gLog.push_back(b & 0xff);
    return gCbThisOpenRet;
}

uint8_t __fastcall CbCacheDeleteRecord(void *self, void *, const uint32_t *key)
{
    Push(kCbCacheDel, Off(self), key[0]);
    gLog.push_back(key[1]);
    gLog.push_back(key[2]);
    gLog.push_back(key[3]);
    return 1;
}

uint8_t __fastcall CbScrSetPath(void *self, void *, const void *path)
{
    Push(kScrSetPath, IdOf(self), 0);
    PushText(reinterpret_cast<const cRZString *>(path)->Data());
    return 1;
}

uint8_t __fastcall CbScrSetBuf(void *self, void *, uint32_t r, uint32_t w)
{
    Push(kCbScrSetBuf, IdOf(self), r);
    gLog.push_back(w);
    return 1;
}

uint8_t __fastcall CbScrSetNs(void *self, void *, void *ns)
{
    Push(kCbScrSetNs, IdOf(static_cast<uint8_t *>(self) - 4), static_cast<int64_t>(reinterpret_cast<uintptr_t>(ns)));
    return 1;
}

uint8_t __fastcall CbScrSetComp(void *self, void *, uint32_t val)
{
    Push(kCbScrSetComp, IdOf(self), val & 0xff);
    return 1;
}

uint8_t __fastcall CbScrAlloc(void *self, void *, uint32_t *outOffset, uint32_t size)
{
    Push(kCbScrAlloc, IdOf(self), size);
    if (gCbAllocOk) *outOffset = gCbAllocOut;
    return gCbAllocOk ? 1 : 0;
}

uint8_t __fastcall CbScrAddFree(void *self, void *, uint32_t off, uint32_t len, uint32_t which)
{
    Push(kCbScrAddFree, IdOf(self), off);
    gLog.push_back(len);
    gLog.push_back(which & 0xff);
    return 1;
}

uint8_t __fastcall CbScrSetOpts(void *self, void *, uint32_t opts)
{
    Push(kCbScrSetOpts, IdOf(self), opts);
    return 1;
}

uint8_t __fastcall CbScrCloseRet(void *self, void *)
{
    Push(kCbScrCloseRet, IdOf(static_cast<uint8_t *>(self) - 4), 0);
    return gCbTempCloseOk ? 1 : 0;
}

uint8_t __fastcall CbScrIsOpen(void *self, void *)
{
    Push(kCbScrIsOpen, IdOf(static_cast<uint8_t *>(self) - 4), 0);
    return gCbTempIsOpen ? 1 : 0;
}

bool __cdecl CbMakeTempFileIn(const cIGZString *dir, cIGZString *prefixAndOut, const cIGZString *ext)
{
    const auto *dirStr = reinterpret_cast<const cRZString *>(dir);
    auto *outStr = reinterpret_cast<cRZString *>(prefixAndOut);
    int idx = gCbTempIdx++;
    Push(kCbTempName, idx, ext == nullptr ? 0 : 1);
    PushText(dirStr->Data());
    PushText(outStr->Data());
    bool ok = idx < 2 ? gCbTempOk[idx] : false;
    if (ok) {
        std::string made = std::string(dirStr->Data()) + "\\" + outStr->Data() + (idx == 0 ? "B.tmp" : "A.tmp");
        outStr->FromChar(made.c_str(), static_cast<uint32_t>(made.size()));
    }
    return ok;
}

bool __cdecl CbPathExists(const cIGZString &path)
{
    int idx = gCbExistsIdx++;
    Push(kCbExists, idx, 0);
    PushText(reinterpret_cast<const cRZString *>(&path)->Data());
    return idx < 3 ? gCbExistsRet[idx] : false;
}

bool __cdecl CbPathDelete(const cIGZString *path)
{
    Push(kCbDelete, 0, 0);
    PushText(reinterpret_cast<const cRZString *>(path)->Data());
    return true;
}

bool __cdecl CbMovePath(const cIGZString &src, const cIGZString &dst)
{
    int idx = gCbMoveIdx++;
    Push(kCbMove, idx, 0);
    PushText(reinterpret_cast<const cRZString *>(&src)->Data());
    PushText(reinterpret_cast<const cRZString *>(&dst)->Data());
    return idx < 3 ? gCbMoveRet[idx] : false;
}

void CbInitTree(uint8_t *at)
{
    auto *head = static_cast<uint32_t *>(WorldAlloc()->Malloc(0x18, 0));
    uint32_t addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(head));
    head[0] = addr;
    head[1] = addr;
    head[2] = addr;
    head[3] = 0x00000101u;
    head[4] = 0;
    head[5] = 0;
    auto *tree = reinterpret_cast<RangeTree *>(at);
    tree->head = head;
    tree->size = 0;
}

uint32_t CbWord(const Image &s, size_t at)
{
    uint32_t v = 0;
    std::memcpy(&v, s.data() + at, 4);
    return v;
}

} // namespace

DIFF_TEST(cGZDBSegmentPackedFile_CompactBody, 0x9a83d0)
{
    WorldScope world(ctx);
    InitFakes();
    gStoreTab[2] = reinterpret_cast<void *>(&CbIndexIsEmpty);
    gStoreTab[4] = reinterpret_cast<void *>(&CbIndexTotalSize);
    gStoreTab[10] = reinterpret_cast<void *>(&CbIndexKeyList);
    gFileTab[8] = reinterpret_cast<void *>(&CbFileSetLength);
    gFileTab[32] = reinterpret_cast<void *>(&CbFileSetBuf);
    gCbCacheTab[26] = reinterpret_cast<void *>(&CbCacheDeleteRecord);

    // Patch both game and our own vtables for the temporary cGZDBSegmentPackedFile created during compaction.
    SlotPatch p1(ctx, cGZDBSegmentPackedFile::kVTable, 1, reinterpret_cast<void *>(&ScrAddRef));
    SlotPatch p2(ctx, cGZDBSegmentPackedFile::kVTable, 2, reinterpret_cast<void *>(&ScrRelease));
    SlotPatch p4(ctx, cGZDBSegmentPackedFile::kVTable, 4, reinterpret_cast<void *>(&ScrInit));
    SlotPatch p5(ctx, cGZDBSegmentPackedFile::kVTable, 5, reinterpret_cast<void *>(&ScrShutdown));
    SlotPatch p9(ctx, cGZDBSegmentPackedFile::kVTable, 9, reinterpret_cast<void *>(&CbScrSetPath));
    SlotPatch p14(ctx, cGZDBSegmentPackedFile::kVTable, 14, reinterpret_cast<void *>(&CbScrSetBuf));
    SlotPatch p15(ctx, cGZDBSegmentPackedFile::kVTable, 15, reinterpret_cast<void *>(&CbScrSetOpts));
    SlotPatch p38(ctx, cGZDBSegmentPackedFile::kVTable, 38, reinterpret_cast<void *>(&CbScrSetComp));
    SlotPatch p44(ctx, cGZDBSegmentPackedFile::kVTable, 44, reinterpret_cast<void *>(&CbScrAlloc));
    SlotPatch s5(ctx, cGZDBSegmentPackedFile::kSubVTable, 5, reinterpret_cast<void *>(&ScrOpen));
    SlotPatch s7(ctx, cGZDBSegmentPackedFile::kSubVTable, 7, reinterpret_cast<void *>(&CbScrIsOpen));
    SlotPatch s9(ctx, cGZDBSegmentPackedFile::kSubVTable, 9, reinterpret_cast<void *>(&CbScrCloseRet));
    SlotPatch s31(ctx, cGZDBSegmentPackedFile::kSubVTable, 31, reinterpret_cast<void *>(&CbScrSetNs));

    const void *own = cGZDBSegmentPackedFile::OwnVTable();
    const void *ownSeg = cGZDBSegmentPackedFile::OwnSegmentVTable();
    OwnSlotPatch o1(own, 1, reinterpret_cast<void *>(&ScrAddRef));
    OwnSlotPatch o2(own, 2, reinterpret_cast<void *>(&ScrRelease));
    OwnSlotPatch o4(own, 4, reinterpret_cast<void *>(&ScrInit));
    OwnSlotPatch o5(own, 5, reinterpret_cast<void *>(&ScrShutdown));
    OwnSlotPatch o9(own, 9, reinterpret_cast<void *>(&CbScrSetPath));
    OwnSlotPatch o14(own, 14, reinterpret_cast<void *>(&CbScrSetBuf));
    OwnSlotPatch o15(own, 15, reinterpret_cast<void *>(&CbScrSetOpts));
    OwnSlotPatch o38(own, 38, reinterpret_cast<void *>(&CbScrSetComp));
    OwnSlotPatch o44(own, 44, reinterpret_cast<void *>(&CbScrAlloc));
    OwnSlotPatch os5(ownSeg, 5, reinterpret_cast<void *>(&ScrOpen));
    OwnSlotPatch os7(ownSeg, 7, reinterpret_cast<void *>(&CbScrIsOpen));
    OwnSlotPatch os9(ownSeg, 9, reinterpret_cast<void *>(&CbScrCloseRet));
    OwnSlotPatch os31(ownSeg, 31, reinterpret_cast<void *>(&CbScrSetNs));

    // Redirect file-system helpers and temp->AddFreeRangeTo on both sides.
    Redirect rMakeOrig(ctx, 0x1c23bf, reinterpret_cast<void *>(&CbMakeTempFileIn));
    Redirect rMakeOurs(reinterpret_cast<void *>(&MakeTempFileIn), reinterpret_cast<void *>(&CbMakeTempFileIn));
    Redirect rExistsOrig(ctx, 0x1c1242, reinterpret_cast<void *>(&CbPathExists));
    Redirect rExistsOurs(reinterpret_cast<void *>(&cRZFile::PathExists), reinterpret_cast<void *>(&CbPathExists));
    Redirect rDelOrig(ctx, 0x1c2e25, reinterpret_cast<void *>(&CbPathDelete));
    Redirect rDelOurs(reinterpret_cast<void *>(&PathDelete), reinterpret_cast<void *>(&CbPathDelete));
    Redirect rMoveOrig(ctx, 0x1c2f48, reinterpret_cast<void *>(&CbMovePath));
    Redirect rMoveOurs(reinterpret_cast<void *>(&cRZFile::MovePath), reinterpret_cast<void *>(&CbMovePath));
    Redirect rAddFreeOrig(ctx, 0x9ab860, reinterpret_cast<void *>(&CbScrAddFree));
    Redirect rAddFreeOurs(MemberAddress<&cGZDBSegmentPackedFile::AddFreeRangeTo>(), reinterpret_cast<void *>(&CbScrAddFree));

    using Fn = uint8_t(__thiscall *)(void *);
    auto orig = ctx.Original<Fn>(0x9a83d0);
    Tables plain = MakeTables(ctx);
    plain.primary[35] = reinterpret_cast<void *>(&RecCopy35);
    plain.sub[5] = reinterpret_cast<void *>(&CbThisOpen);
    plain.sub[9] = reinterpret_cast<void *>(&CbThisClose);
    plain.sub[10] = reinterpret_cast<void *>(&CbSubFlush);

    // Synthetic path literals: all filesystem calls are intercepted by stand-ins, nothing touches host disk.
    static const char *const kPaths[] = {
        "C:\\s\\a.pkg",
        "C:\\Sandbox\\Neighborhoods\\N001\\Lots\\N001_Lot12.package",
    };

    std::mt19937 rng(0x9a83d0);
    int cEarlyNoHoles = 0, cEarlyHoleZero = 0, cHoleMerged = 0, cNotWritable = 0, cHasOpenRec = 0, cEmptyIndex = 0;
    int cTemp1Fail = 0, cTemp2Fail = 0, cInitFail = 0, cTempOpenFail = 0, cCopyMismatch = 0, cTempCloseFail = 0;
    int cThisCloseFail = 0, cMove1Fail = 0, cMove2Rollback = 0, cFullSuccess = 0, cWithCache = 0;

    for (int i = 0; i < 1500; ++i) {
        ResetWorld();
        Image img = MakeImage(rng);
        Wire(img);
        SetWord(img, kCbCache, reinterpret_cast<uintptr_t>(gCbCacheTab));
        SetWord(img, 0x14, (rng() % 2 == 0) ? reinterpret_cast<uintptr_t>(gArena + kCbCache) : 0u);
        SetWord(img, 0x18, (rng() % 2 == 0) ? (0x12340000u + (rng() & 0xff)) : 0u); // namespace ptr value
        img[0x24] = (rng() % 6 == 0) ? static_cast<uint8_t>(rng() & ~2u) : static_cast<uint8_t>(2u | (rng() & 1u));
        SetWord(img, 0x114, (rng() % 8 == 0) ? (1u + rng() % 3) : 0u); // open records count
        SetWord(img, 0x17c, (rng() & 0x1fu)); // options incl. bit 0 and bit 4
        SetWord(img, 0xf8, 0x400u + (rng() % 0x800));
        SetWord(img, 0xfc, 0x800u + (rng() % 0x800));
        SetWord(img, 0x148, (rng() % 3 == 0) ? 0u : (1u + rng() % 5)); // holeCount
        SetWord(img, 0x14c, (rng() % 4 == 0) ? 0u : (0x60u + rng() % 0x200)); // holeOffset
        SetWord(img, 0x150, (rng() % 4 == 0) ? 0u : (0x10u + rng() % 0x100)); // holeSize
        std::memcpy(gArena, img.data(), kBytes);

        // Initialize the two RangeTrees at +0x184 and +0x18c in WorldAlloc.
        CbInitTree(gArena + 0x184);
        CbInitTree(gArena + 0x18c);
        unsigned nFree = (rng() % 4 == 0) ? 0 : (1 + rng() % 3);
        unsigned nPend = (rng() % 3 == 0) ? 0 : (1 + rng() % 3);
        for (unsigned k = 0; k < nFree; ++k)
            RangeTree::AddRange(reinterpret_cast<RangeTree *>(gArena + 0x184), 0x100u + k * 0x40u, 0x10u + (rng() % 0x20));
        for (unsigned k = 0; k < nPend; ++k)
            RangeTree::AddRange(reinterpret_cast<RangeTree *>(gArena + 0x18c), 0x300u + k * 0x40u, 0x10u + (rng() % 0x20));

        // Construct mPath (short or long cRZString) at +0x38.
        const char *pathText = kPaths[rng() % 2];
        alignas(8) uint8_t strBuf[0x20];
        reinterpret_cast<cRZString *>(strBuf)->Construct(pathText);
        std::memcpy(gArena + 0x38, strBuf, sizeof(strBuf));

        gCbIndexEmpty = (rng() % 8 == 0);
        gCbTotalSize = 0x100u + (rng() % 0x1000);
        gCbKeyCount = 1u + (rng() % 8);
        gCopyResult = (rng() % 5 == 0) ? (gCbKeyCount - 1) : gCbKeyCount;
        gCbTempOk[0] = (rng() % 10 != 0);
        gCbTempOk[1] = (rng() % 10 != 0);
        for (int k = 0; k < 3; ++k) gCbExistsRet[k] = (rng() % 2 == 0);
        gInitOk = (rng() % 10 != 0);
        gOpenOk = (rng() % 8 != 0);
        gCbAllocOk = (rng() % 3 != 0);
        gCbAllocOut = 0x60u + (rng() % 0x400);
        gCbTempCloseOk = (rng() % 8 != 0);
        gCbTempIsOpen = (rng() % 2 == 0);
        gCbThisCloseOk = (rng() % 8 != 0);
        gCbMoveRet[0] = (rng() % 6 != 0);
        gCbMoveRet[1] = (rng() % 6 != 0);
        gCbMoveRet[2] = true;
        gCbThisOpenRet = (rng() % 3 == 0) ? 0 : 1;

        Snapshot snap;
        snap.Take();
        auto run = [&](auto fn) {
            return WorldRun(snap, plain, [&](uint8_t *self) -> uint64_t {
                gSeen.clear();
                gCbTempIdx = 0;
                gCbExistsIdx = 0;
                gCbMoveIdx = 0;
                return fn(self) & 0xff;
            });
        };
        auto a = run([&](uint8_t *self) { return orig(self); });
        auto b = run([&](uint8_t *self) { return Obj(self)->CompactBody(); });

        // Destroy the heap string buffer owned by strBuf (both runs only read mPath).
        reinterpret_cast<cRZString *>(strBuf)->~cRZString();
        WorldCompare(ctx, "CompactBody", a, b, b);

        // Tally branch coverage.
        bool hadTemp = false, hadMove = false, hadCache = false, hadEmpty = false;
        int tempCalls = 0, moveCalls = 0;
        for (size_t k = 0; k < a.log.size(); ++k) {
            if (a.log[k] == kCbTempName) { hadTemp = true; ++tempCalls; }
            if (a.log[k] == kCbMove) { hadMove = true; ++moveCalls; }
            if (a.log[k] == kCbCacheDel) hadCache = true;
            if (a.log[k] == kCbSetLen) hadEmpty = true;
        }
        if (nFree == 0 && nPend == 0 && CbWord(img, 0x148) == 0) ++cEarlyNoHoles;
        if (nFree == 0 && nPend == 0 && CbWord(img, 0x148) != 0 && (CbWord(img, 0x14c) == 0 || CbWord(img, 0x150) == 0)) ++cEarlyHoleZero;
        if (nFree == 0 && nPend == 0 && CbWord(img, 0x148) != 0 && CbWord(img, 0x14c) != 0 && CbWord(img, 0x150) != 0) ++cHoleMerged;
        if ((img[0x24] & 2) == 0 && !hadEmpty && !hadTemp && (nFree != 0 || nPend != 0)) ++cNotWritable;
        if ((img[0x24] & 2) != 0 && CbWord(img, 0x114) != 0 && !hadEmpty && !hadTemp && (nFree != 0 || nPend != 0)) ++cHasOpenRec;
        cEmptyIndex += hadEmpty;
        if (hadTemp && !gCbTempOk[0]) ++cTemp1Fail;
        if (hadTemp && gCbTempOk[0] && !gCbTempOk[1]) ++cTemp2Fail;
        if (hadTemp && gCbTempOk[0] && gCbTempOk[1] && !gInitOk) ++cInitFail;
        if (hadTemp && gCbTempOk[0] && gCbTempOk[1] && gInitOk && !gOpenOk) ++cTempOpenFail;
        if (hadTemp && gCbTempOk[0] && gCbTempOk[1] && gInitOk && gOpenOk && gCopyResult != gCbKeyCount) ++cCopyMismatch;
        if (hadTemp && gCbTempOk[0] && gCbTempOk[1] && gInitOk && gOpenOk && gCopyResult == gCbKeyCount && !gCbTempCloseOk) ++cTempCloseFail;
        if (hadTemp && gCbTempOk[0] && gCbTempOk[1] && gInitOk && gOpenOk && gCopyResult == gCbKeyCount && gCbTempCloseOk && !gCbThisCloseOk) ++cThisCloseFail;
        if (hadMove && !gCbMoveRet[0]) ++cMove1Fail;
        if (hadMove && gCbMoveRet[0] && !gCbMoveRet[1]) ++cMove2Rollback;
        if (hadMove && gCbMoveRet[0] && gCbMoveRet[1] && a.result == 1) ++cFullSuccess;
        cWithCache += hadCache;
    }
    if (cEarlyNoHoles < 15 || cEarlyHoleZero < 15 || cHoleMerged < 15 || cNotWritable < 30 || cHasOpenRec < 20 ||
        cEmptyIndex < 30 || cTemp1Fail < 20 || cTemp2Fail < 20 || cInitFail < 20 || cTempOpenFail < 20 ||
        cCopyMismatch < 20 || cTempCloseFail < 20 || cThisCloseFail < 20 || cMove1Fail < 20 ||
        cMove2Rollback < 20 || cFullSuccess < 40 || cWithCache < 40)
        ctx.Fail("CompactBody: setup reaches too little (%d/%d/%d/%d/%d/%d/%d/%d/%d/%d/%d/%d/%d/%d/%d/%d/%d)",
                 cEarlyNoHoles, cEarlyHoleZero, cHoleMerged, cNotWritable, cHasOpenRec, cEmptyIndex, cTemp1Fail,
                 cTemp2Fail, cInitFail, cTempOpenFail, cCopyMismatch, cTempCloseFail, cThisCloseFail, cMove1Fail,
                 cMove2Rollback, cFullSuccess, cWithCache);
}
