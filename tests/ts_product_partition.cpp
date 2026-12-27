// Differential tests for the catalogue's partitions (src/ts/cTSProductPartition.h): cTSProductPartition, cTSProductWall,
// cTSProductHalfWall, cTSProductFence and cTSProductFenceArch, and the constructors of their five interfaces. The same random
// calls go through an object's own tables on an object the image built and on ours; every call's answer, all members and all
// tables are compared after it. Only the constructors and two destructors are hooked, no slot.
//
// Covered, by table (the slots of the base classes too, CallProduct and CallGuid in tests/ts_product_bases.h):
//   primary               slot 0 0xc1fe4e 0xc20736 0xc173d2 0xc15ad9 0xc22854, slots 6 to 8 0xba6920 0x6f6de0 0xc1ff57, a
//                         wall's slot 9 0xc2089c
//   cIGZUnknown           QueryInterface 0xc202c9 0xc209e3 0xc175cd 0xc15ce3 0xc22aa2, AddRef 0xc16d7f 0xc2076b 0xc15b06
//                         0xc22884, Release 0xc16edb 0xc20a45 0xc15d50 0xc22afc
//   cITSProduct32BitGUID  SetGuid 0xc2039f
//   cITSProductPartition  0xc20462 0x2b6de0 0xa0c2a0 0xa0c280 0xc2041a 0xc2043e 0xc20450 0xc204d4 0xc2042c 0xa0e780 0x2b7710
//                         0x9eeba0 0xc2037b 0xc2038d 0xc20357 0xc20369 0xa231d0 0xc15e81 0x9d97d0 0xc1fe78 0xc2032b 0xa232f0
//                         0xc1feba 0x25f090 0x259af0 0xa0bf50 0xa0bf40 0xc202b1 0xc2033f 0xc2034b 0xc204e6 0xc202bd 0x2b7350
//                         0x2b7410 0x9d3f10 0xc1fea2 0xc1feae 0xc1fe8a 0xc1fe96 0xa22c80 0xc15c4d 0x262980 0xc204f2 0xa22ce0,
//                         a wall's CreateCopy 0xc207ff, a half wall's GetPartitionId 0xc178f0
//   cITSProductWall       0xc20afa 0x9f3220 0xc2090d 0x9d9280
//   cITSProductFence      0xc15f2f 0xc15e2d 0xc15ef1 0xa231f0 0xa231d0 0xc15e81 0xc15d45 0xc15bec 0xc15cb7 0x9d9580 0xa22c80
//                         0xc15c4d, a half wall's 0xc1783c 0xc17742 0xc17806 0xc17816 0xc177e0 0xc1778e 0xc1766c 0xc174cd
//                         0xc17597 0xc175a7 0xc17571 0xc1751f
//   cITSProductHalfWall   0xc17752
//   cITSProductFenceArch  0xc22b5a 0xc22b7f 0xc22bc6 0xc22ba4 0xc228b8 0xc228cb 0xc228ee 0xc228de
//
// Not compared:
// - A null text is never given to a setter: each hands it to cRZString unchecked, and what a null does there is cRZString's
//   own. 0xc20afa (0xc20b06), 0xc15f2f (0xc15f3e), 0xc15e2d (0xc15e39), 0xc15ef1 (0xc15efd), 0xc22b5a (0xc22b69), 0xc22b7f
//   (0xc22b8e), 0xc22bc6 (0xc22bd2), 0xc22ba4 (0xc22bb0).
// - A half wall always has a fence when it is asked for its partition id or as a fence: 0xc178f0 (0xc178f3), 0xc1783c
//   (0xc1783f), 0xc17742 (0xc17745), 0xc17806 (0xc17809), 0xc17816 (0xc17819), 0xc177e0 (0xc177e3), 0xc1778e (0xc17791),
//   0xc1766c (0xc1766f), 0xc174cd (0xc174d0), 0xc17597 (0xc1759a), 0xc175a7 (0xc175aa), 0xc17571 (0xc17574), 0xc1751f
//   (0xc17522) read its table through the pointer unchecked. The catalogue sets it right after it makes one (AddHalfWall).
// - The original stores the virtual bases' pure tables first when it is the most derived: 0xc1fc65 (0xc1fc77-0xc1fcd7),
//   0xc204ff (0xc20519-0xc2058f), 0xc170be (0xc170dc-0xc1717e), 0xc157f4 (0xc1580e-0xc15884), 0xc22549 (0xc22563-0xc225d9).
//   The class's own tables overwrite them before anything reads them, so only the finished object is compared.
#include "ts_product_partition.h"

using namespace partfx;

namespace {

template <typename T, size_t FaceOffset> const void *OwnVTable()
{
    static T probe;
    const void *table = nullptr;
    std::memcpy(&table, reinterpret_cast<const uint8_t *>(&probe) + FaceOffset, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {
    {"cTSProductPartition", cTSProductPartition::kPrimaryVTable, &OwnVTable<cTSProductPartition, 0>},
    {"cTSProductPartition cIGZUnknown", cTSProductPartition::kRootVTable, &OwnVTable<cTSProductPartition, 0x13c>},
    {"cTSProductPartition cITSProduct", cTSProductPartition::kProductVTable, &OwnVTable<cTSProductPartition, 0x144>},
    {"cTSProductPartition cITSProduct32BitGUID", cTSProductPartition::kGuidVTable, &OwnVTable<cTSProductPartition, 0x150>},
    {"cTSProductPartition cITSProductPartition", cTSProductPartition::kPartitionVTable, &OwnVTable<cTSProductPartition, 0x15c>},
    {"cTSProductWall", cTSProductWall::kPrimaryVTable, &OwnVTable<cTSProductWall, 0>},
    {"cTSProductWall cIGZUnknown", cTSProductWall::kRootVTable, &OwnVTable<cTSProductWall, 0x160>},
    {"cTSProductWall cITSProduct", cTSProductWall::kProductVTable, &OwnVTable<cTSProductWall, 0x168>},
    {"cTSProductWall cITSProduct32BitGUID", cTSProductWall::kGuidVTable, &OwnVTable<cTSProductWall, 0x174>},
    {"cTSProductWall cITSProductPartition", cTSProductWall::kPartitionVTable, &OwnVTable<cTSProductWall, 0x180>},
    {"cTSProductWall cITSProductWall", cTSProductWall::kWallVTable, &OwnVTable<cTSProductWall, 0x18c>},
    {"cTSProductHalfWall", cTSProductHalfWall::kPrimaryVTable, &OwnVTable<cTSProductHalfWall, 0>},
    {"cTSProductHalfWall cIGZUnknown", cTSProductHalfWall::kRootVTable, &OwnVTable<cTSProductHalfWall, 0x164>},
    {"cTSProductHalfWall cITSProduct", cTSProductHalfWall::kProductVTable, &OwnVTable<cTSProductHalfWall, 0x16c>},
    {"cTSProductHalfWall cITSProduct32BitGUID", cTSProductHalfWall::kGuidVTable, &OwnVTable<cTSProductHalfWall, 0x178>},
    {"cTSProductHalfWall cITSProductPartition", cTSProductHalfWall::kPartitionVTable, &OwnVTable<cTSProductHalfWall, 0x184>},
    {"cTSProductHalfWall cITSProductWall", cTSProductHalfWall::kWallVTable, &OwnVTable<cTSProductHalfWall, 0x190>},
    {"cTSProductHalfWall cITSProductFence", cTSProductHalfWall::kFenceVTable, &OwnVTable<cTSProductHalfWall, 0x19c>},
    {"cTSProductHalfWall cITSProductHalfWall", cTSProductHalfWall::kHalfWallVTable, &OwnVTable<cTSProductHalfWall, 0x1a8>},
    {"cTSProductFence", cTSProductFence::kPrimaryVTable, &OwnVTable<cTSProductFence, 0>},
    {"cTSProductFence cIGZUnknown", cTSProductFence::kRootVTable, &OwnVTable<cTSProductFence, 0x1a4>},
    {"cTSProductFence cITSProduct", cTSProductFence::kProductVTable, &OwnVTable<cTSProductFence, 0x1ac>},
    {"cTSProductFence cITSProduct32BitGUID", cTSProductFence::kGuidVTable, &OwnVTable<cTSProductFence, 0x1b8>},
    {"cTSProductFence cITSProductPartition", cTSProductFence::kPartitionVTable, &OwnVTable<cTSProductFence, 0x1c4>},
    {"cTSProductFence cITSProductFence", cTSProductFence::kFenceVTable, &OwnVTable<cTSProductFence, 0x1d0>},
    {"cTSProductFenceArch", cTSProductFenceArch::kPrimaryVTable, &OwnVTable<cTSProductFenceArch, 0>},
    {"cTSProductFenceArch cIGZUnknown", cTSProductFenceArch::kRootVTable, &OwnVTable<cTSProductFenceArch, 0x1bc>},
    {"cTSProductFenceArch cITSProduct", cTSProductFenceArch::kProductVTable, &OwnVTable<cTSProductFenceArch, 0x1c4>},
    {"cTSProductFenceArch cITSProduct32BitGUID", cTSProductFenceArch::kGuidVTable, &OwnVTable<cTSProductFenceArch, 0x1d0>},
    {"cTSProductFenceArch cITSProductPartition", cTSProductFenceArch::kPartitionVTable, &OwnVTable<cTSProductFenceArch, 0x1dc>},
    {"cTSProductFenceArch cITSProductFenceArch", cTSProductFenceArch::kArchVTable, &OwnVTable<cTSProductFenceArch, 0x1e8>},
};
REGISTER_VT_PAIRS(kPairs);

constexpr vtpair::Side kSides[] = {vtpair::Side::Original, vtpair::Side::Ours};

void DumpObject(Log &log, const ProductClass &c, const void *object, vtpair::Side side)
{
    DumpFaces(log, c, object, side);
    DumpMembers(log, c, object);
}

// ---- constructors ----

// As the most derived: every member and table. As the base part of a bigger object: the tables and vtordisps go where that
// object's virtual base table says, and its pointer, the interfaces' own and the space in between are left alone.
void CheckConstruct(difftest::Context &ctx, const ProductClass &c)
{
    Log logs[2];
    for (int side = 0; side < 2; ++side) {
        cTSProductPartition *const p = Build(ctx, c, kSides[side]);
        DumpObject(logs[side], c, p, kSides[side]);
        delete p;
    }
    CompareLogs(ctx, c.name, 0, logs[0], logs[1]);

    constexpr size_t kBlock = 0x2c0;
    int32_t offsets[8] = {-4};
    for (size_t i = 0; i < c.faces.size(); ++i) offsets[i + 1] = static_cast<int32_t>(0x200 + 0x14 * i + (i % 2) * 4);
    std::vector<uint8_t> bytes[2];
    int64_t left[2];
    for (int side = 0; side < 2; ++side) {
        auto *const block = static_cast<uint8_t *>(::operator new(kBlock));
        std::memset(block, 0xb7, kBlock);
        const int32_t *const table = offsets;
        std::memcpy(block + 4, &table, 4);
        const Constructor construct = side == 0 ? ctx.Original<Constructor>(c.constructor) : Code<Constructor>(c.ourConstructor);
        const Destructor destroy = side == 0 ? ctx.Original<Destructor>(c.destructor) : Code<Destructor>(c.ourDestructor);
        difftest::AllocationCounter counter;
        construct(block, 0);
        {
            difftest::NotCounted ownBookkeeping;
            bytes[side].assign(block, block + kBlock);
        }
        destroy(block);
        counter.Stop();
        left[side] = counter.Blocks();
        ::operator delete(block);
        for (size_t mapHead : {0xdc, 0xe4, 0xec}) std::memset(&bytes[side][mapHead], 0, 4);
    }
    ++ctx.cases;
    const size_t at = vtpair::FirstDiffBytes(bytes[0].data(), bytes[1].data(), kBlock);
    if (at != kBlock) ctx.Fail("%s as a base part: byte %zx differs", c.name, at);
    if (left[0] != 0 || left[1] != 0) ctx.Fail("%s as a base part: %lld and %lld blocks left", c.name, left[0], left[1]);
}

// ---- destructors ----

// Texts and map entries whose blocks all have sizes of their own, so the order of the frees names the members.
void Fill(const ProductClass &c, cTSProductPartition *p, cITSProductFence *fence)
{
    std::string text(100, 'x');
    const auto next = [&text]() -> const char * {
        text += std::string(16, 'y');
        return text.c_str();
    };
    p->SetKeyText(next());
    p->SetCatalogText(next(), "a description long enough to be a block of its own", 5);
    p->SetBuildTipText(next());
    p->SetFileName(next());
    p->SetSubsort(next());
    p->SetThumbnailResource(1, 2, 3);
    p->SetVariantCatalogText(7, "another name that is long enough to be a block", next(), 9);
    p->SetVariantBuildTipText(3, next());
    if (&c == &kWall || &c == &kHalfWall) static_cast<cTSProductWall *>(p)->SetDefaultPatternName(next());
    if (&c == &kHalfWall) static_cast<cTSProductHalfWall *>(p)->SetFence(fence);
    if (&c == &kFence) {
        auto *const object = static_cast<cTSProductFence *>(p);
        object->SetRailModelName(next());
        object->SetDiagRailModelName(next());
        object->SetPostModelName(next());
    }
    if (&c == &kFenceArch) {
        auto *const arch = static_cast<cTSProductFenceArch *>(p);
        arch->SetCenterModelName(next());
        arch->SetEastModelName(next());
        arch->SetWestModelName(next());
        arch->SetArchPostModelName(next());
    }
}

// The destructor itself, or the table's deleting one with `flags`. A half wall lets go of its fence.
void CheckDestruct(difftest::Context &ctx, const ProductClass &c, bool deleting, uint32_t flags)
{
    Log logs[2];
    for (int side = 0; side < 2; ++side) {
        auto *const fence = static_cast<cTSProductFence *>(Build(ctx, kFence, kSides[side]));
        fence->AddRef();
        cTSProductPartition *const p = Build(ctx, c, kSides[side]);
        Fill(c, p, fence);
        void *result = p;
        difftest::FreeRecorder frees;
        if (deleting) {
            result = SlotOf<Deleting>(p, 0)(p, flags);
        } else {
            (side == 0 ? ctx.Original<Destructor>(c.destructor) : Code<Destructor>(c.ourDestructor))(p);
        }
        frees.Stop();
        Log &log = logs[side];
        for (size_t i = 0; i < frees.Count(); ++i) {
            log.push_back(Format("freed %zu%s", frees.Size(i), frees.Pointer(i) == p ? " (the object)" : ""));
        }
        log.push_back(Format("returned the object: %d, freed it: %d", result == p, frees.Freed(p)));
        if (frees.Count() < 10) ctx.Fail("%s destructor: only %zu frees", c.name, frees.Count());
        if (!frees.Freed(p)) ::operator delete(p);
        const uint32_t left = fence->Release();
        if (left != 0) ctx.Fail("%s destructor: %u references to the fence left", c.name, left);
    }
    CompareLogs(ctx, c.name, flags, logs[0], logs[1]);
}

void CheckDestruct(difftest::Context &ctx, const ProductClass &c)
{
    CheckDestruct(ctx, c, false, 0);
    for (uint32_t flags : {0u, 1u, 3u, 0xfffffffeu}) CheckDestruct(ctx, c, true, flags);
}

// ---- scripts of random calls ----

template <class Result, class... Arguments> Result CallSlot(void *face, unsigned slot, Arguments... arguments)
{
    return SlotOf<Result(__thiscall *)(void *, Arguments...)>(face, slot)(face, arguments...);
}
// The bytes above a bool argument are junk.
uint32_t FlagWithJunk(Rng &rng) { return (rng() & 0xffffff00) | (rng() % 2); }

uint32_t RandomIid(Rng &rng)
{
    static const uint32_t kIids[] = {kUnknownIid,           cITSProduct::kIid,      cITSProduct32BitGUID::kIid, cITSProductPartition::kIid,
                                     cITSProductWall::kIid, cITSProductFence::kIid, cITSProductHalfWall::kIid,  cITSProductFenceArch::kIid,
                                     0,                     0x8c9fedd1,             0x09da4247};
    return kIids[rng() % 11];
}

constexpr unsigned kPartitionCalls = 49;

// Slot `call` of cITSProductPartition, then the primary table's own and QueryInterface for the interfaces here.
void CallPartition(Log &log, const ProductClass &c, cTSProductPartition *p, unsigned call, Rng &rng, vtpair::Side side)
{
    void *const face = static_cast<cITSProductPartition *>(p);
    const uint32_t word = RandomWord(rng), flag = FlagWithJunk(rng), iid = RandomIid(rng);
    const bool nullOut = rng() % 8 == 0;
    std::string line = Format("partition call %u: ", call);
    switch (call) {
    case 0: case 1: case 9: case 10: case 11: case 18: case 19: case 20: CallSlot<void>(face, call, word); break;
    case 2: case 3: case 4: case 5: case 6: case 7: case 8: case 12: case 13: case 14: case 15: case 16: case 17: case 21:
        CallSlot<void>(face, call, flag);
        break;
    case 22: { // the copy: a wall of a wall, a plain partition of the rest
        const ProductClass &made = &c == &kWall || &c == &kHalfWall ? kWall : kPartition;
        void *const untouched = &line;
        void *out = untouched;
        difftest::AllocationCounter counter;
        p->CreateCopy(iid, nullOut ? nullptr : &out);
        {
            difftest::NotCounted ownBookkeeping;
            line += out == untouched ? "no copy" : "a copy";
            if (out != untouched) DumpObject(log, made, ObjectOf(made, iid, out), side);
        }
        const uint32_t left = out == untouched ? 0 : ObjectOf(made, iid, out)->Release();
        counter.Stop();
        line += Format(", %u references and %lld blocks left", left, counter.Blocks());
        break;
    }
    case 23: case 24: case 32: case 33: case 34: case 41: line += Format("%x", CallSlot<uint32_t>(face, call)); break;
    case 25: case 26: case 27: case 28: case 29: case 30: case 31: case 35: case 36: case 37: case 38: case 39: case 40: case 43:
        line += Format("%x", CallSlot<uint8_t>(face, call));
        break;
    case 42: line += Format("%x of %x", CallSlot<uint8_t>(face, call, word), word); break;
    case 44: p->SetDeleteTools(word); break;
    case 45: line += Format("%x", p->GetDeleteTools()); break;
    default: {
        void *out = p;
        const bool answered = p->QueryInterface(iid, nullOut ? nullptr : &out);
        line += Format("%x: %d at %x", iid, answered, static_cast<unsigned>(static_cast<uint8_t *>(out) - reinterpret_cast<uint8_t *>(p)));
        if (answered) line += Format(", then %u", p->Release());
        break;
    }
    }
    log.push_back(line);
}

void CallWall(Log &log, cITSProductWall *wall, unsigned call, Rng &rng)
{
    const std::string text = RandomText(rng);
    const uint32_t word = RandomWord(rng);
    std::string line = Format("wall call %u: ", call % 4);
    switch (call % 4) {
    case 0: wall->SetDefaultPatternName(text.c_str()); break;
    case 1: wall->SetThickness(static_cast<WallThickness>(word)); break;
    case 2: line += Quoted(wall->GetDefaultPatternName()); break;
    default: line += Format("%x", static_cast<uint32_t>(wall->GetThickness())); break;
    }
    log.push_back(line);
}

void CallFence(Log &log, cITSProductFence *fence, unsigned call, Rng &rng)
{
    const std::string text = RandomText(rng);
    const uint32_t word = RandomWord(rng), flag = FlagWithJunk(rng);
    std::string line = Format("fence call %u: ", call % 12);
    switch (call % 12) {
    case 0: fence->SetRailModelName(text.c_str()); break;
    case 1: fence->SetDiagRailModelName(text.c_str()); break;
    case 2: fence->SetPostModelName(text.c_str()); break;
    case 3: fence->SetPostSpacing(word); break;
    case 4: case 5: CallSlot<void>(fence, call % 12, flag); break;
    case 6: line += Quoted(fence->GetRailModelName()); break;
    case 7: line += Quoted(fence->GetDiagRailModelName()); break;
    case 8: line += Quoted(fence->GetPostModelName()); break;
    case 9: line += Format("%x", fence->GetPostSpacing()); break;
    default: line += Format("%x", CallSlot<uint8_t>(fence, call % 12)); break;
    }
    log.push_back(line);
}

void CallFenceArch(Log &log, cITSProductFenceArch *arch, unsigned call, Rng &rng)
{
    const std::string text = RandomText(rng);
    std::string line = Format("arch call %u: ", call % 8);
    switch (call % 8) {
    case 0: arch->SetCenterModelName(text.c_str()); break;
    case 1: arch->SetEastModelName(text.c_str()); break;
    case 2: arch->SetWestModelName(text.c_str()); break;
    case 3: arch->SetArchPostModelName(text.c_str()); break;
    case 4: line += Quoted(arch->GetCenterModelName()); break;
    case 5: line += Quoted(arch->GetEastModelName()); break;
    case 6: line += Quoted(arch->GetWestModelName()); break;
    default: line += Quoted(arch->GetArchPostModelName()); break;
    }
    log.push_back(line);
}

using Fences = cTSProductFence *[2]; // the ones a half wall is given in turn

// A slot of the interfaces only this class has.
void CallOwn(Log &log, const ProductClass &c, cTSProductPartition *p, const Fences &fences, unsigned call, Rng &rng)
{
    if (&c == &kWall) CallWall(log, static_cast<cTSProductWall *>(p), call, rng);
    if (&c == &kFence) CallFence(log, static_cast<cTSProductFence *>(p), call, rng);
    if (&c == &kFenceArch) CallFenceArch(log, static_cast<cTSProductFenceArch *>(p), call, rng);
    if (&c != &kHalfWall) return;
    auto *const halfWall = static_cast<cTSProductHalfWall *>(p);
    const unsigned which = call % 8;
    if (which == 0) {
        const unsigned fence = rng() % 2;
        static_cast<cITSProductHalfWall *>(halfWall)->SetFence(fences[fence]);
        log.push_back(Format("half wall: fence %u", fence));
    } else if (which < 3) {
        CallWall(log, halfWall, call / 8, rng);
    } else {
        CallFence(log, halfWall, call / 8, rng);
    }
}

void RunCalls(difftest::Context &ctx, Log &log, const ProductClass &c, vtpair::Side side, unsigned seed)
{
    Fences fences;
    for (uint32_t i = 0; i < 2; ++i) {
        fences[i] = static_cast<cTSProductFence *>(Build(ctx, kFence, side));
        fences[i]->AddRef();
        fences[i]->SetPartitionId(0xfe0 + i);
    }
    cTSProductPartition *const p = Build(ctx, c, side);
    p->AddRef();
    if (&c == &kHalfWall) static_cast<cITSProductHalfWall *>(static_cast<cTSProductHalfWall *>(p))->SetFence(fences[0]);
    Rng rng(seed);
    for (int i = 0; i < 80; ++i) {
        const unsigned kind = rng() % 8, call = rng();
        if (kind < 4) {
            CallPartition(log, c, p, call % kPartitionCalls, rng, side);
        } else if (kind < 6 && &c != &kPartition) {
            CallOwn(log, c, p, fences, call, rng);
        } else if (kind == 7) {
            CallGuid(log, p, call % kGuidCalls, rng);
        } else {
            CallProduct(log, p, call % kProductCalls, rng);
        }
        LogAsks(log);
        DumpObject(log, c, p, side);
        if (&c == &kHalfWall) {
            for (const cTSProductFence *fence : fences) DumpMembers(log, kFence, fence);
        }
    }
    if (&c == &kHalfWall && rng() % 2 == 0) {
        static_cast<cITSProductHalfWall *>(static_cast<cTSProductHalfWall *>(p))->SetFence(nullptr);
        log.push_back(Format("no fence: %d", vtpair::WordAt(p, kHalfWallFence) == 0));
    }
    p->AddRef();
    while (p->Release() > 1) {} // the script may have left some
    difftest::FreeRecorder frees;
    const uint32_t left = p->Release();
    frees.Stop();
    if (left != 0 || !frees.Freed(p)) ctx.Fail("%s: the last Release left %u, freed %d", c.name, left, frees.Freed(p));
    for (cTSProductFence *fence : fences) {
        const uint32_t references = fence->Release();
        if (references != 0) ctx.Fail("%s: %u references to a fence left", c.name, references);
    }
}

void CheckCalls(difftest::Context &ctx, const ProductClass &c)
{
    tsfake::ManagerFixture manager(ctx);
    tsfake::gAnswerer = AnswerString;
    for (unsigned seed = 1; seed <= 200 && ctx.failures.empty(); ++seed) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            manager.Reset(tsfake::Mode::Present);
            RunCalls(ctx, logs[side], c, kSides[side], seed);
            if (tsfake::gResourcesCreated != tsfake::gResourcesReleased) ctx.Fail("%s: a string resource leaked", c.name);
        }
        CompareLogs(ctx, c.name, seed, logs[0], logs[1]);
    }
}

// ---- which virtuals the copies and the key texts go through, in which order ----

const void *gSource; // the object the copy is made of; the others are targets

uint32_t Word(uint32_t value) { return value; }
uint32_t Word(PartitionKind value) { return static_cast<uint32_t>(value); }
uint32_t Word(VerticalSpan value) { return static_cast<uint32_t>(value); }
uint32_t Word(WallThickness value) { return static_cast<uint32_t>(value); }

#define LOGGED_SETTER(Type, Name) \
    void Name(Type value) override { this->Note(Format(#Name " %x", Word(value))); TBase::Name(value); }
#define LOGGED_GETTER(Type, Name) \
    Type Name() override { this->Note(#Name); return TBase::Name(); }

// Logs every call and runs our body. No members of its own: CreateCopy and the setters of the ids want the faces where a whole
// object of the class has them.
template <class TBase> class Logging : public TBase {
public:
    void Note(const std::string &call) const { gCalls.push_back((this == gSource ? "source." : "target.") + call); }

    using TBase::CopyTo;
    void CopyTo(cTSProduct32BitGUID *target) override { Note("CopyTo (guid)"); TBase::CopyTo(target); }
    void CopyTo(cTSProductPartition *target) override { Note("CopyTo (partition)"); TBase::CopyTo(target); }
    void SetKeyText(const char *text) override { Note("SetKeyText " + Quoted(text)); TBase::SetKeyText(text); }
    LOGGED_SETTER(uint32_t, SetGuid)
    LOGGED_SETTER(uint32_t, SetDeleteTools)
    LOGGED_GETTER(uint32_t, GetDeleteTools)
    LOGGED_SETTER(uint32_t, SetPartitionId)
    LOGGED_SETTER(PartitionKind, SetKind)
    LOGGED_SETTER(bool, SetMayChangeSurface)
    LOGGED_SETTER(bool, SetMayAttachObjects)
    LOGGED_SETTER(bool, SetMayCutAway)
    LOGGED_SETTER(bool, SetRequiresFlatBottom)
    LOGGED_SETTER(bool, SetRequiresFlatTop)
    LOGGED_SETTER(bool, SetSubmersible)
    LOGGED_SETTER(bool, SetMayPlaceDiagonally)
    LOGGED_SETTER(VerticalSpan, SetVerticalSpan)
    LOGGED_SETTER(uint32_t, SetUnidentifiedBits)
    LOGGED_SETTER(uint32_t, SetUnidentifiedNumber)
    LOGGED_SETTER(bool, SetBlocksLocomotion)
    LOGGED_SETTER(bool, SetBlocksPlacement)
    LOGGED_SETTER(bool, SetBearsLoad)
    LOGGED_SETTER(bool, SetBlocksLight)
    LOGGED_SETTER(bool, SetHasLightMap)
    LOGGED_SETTER(bool, SetRendered)
    LOGGED_SETTER(uint32_t, SetVariant)
    LOGGED_SETTER(uint32_t, AddDeleteTools)
    LOGGED_SETTER(uint32_t, RemoveDeleteTools)
    LOGGED_SETTER(bool, SetRequiresSupportUnderneath)
    LOGGED_GETTER(uint32_t, GetPartitionId)
    LOGGED_GETTER(PartitionKind, GetKind)
    LOGGED_GETTER(bool, MayChangeSurface)
    LOGGED_GETTER(bool, MayAttachObjects)
    LOGGED_GETTER(bool, MayCutAway)
    LOGGED_GETTER(bool, RequiresFlatBottom)
    LOGGED_GETTER(bool, RequiresFlatTop)
    LOGGED_GETTER(bool, IsSubmersible)
    LOGGED_GETTER(bool, MayPlaceDiagonally)
    LOGGED_GETTER(VerticalSpan, GetVerticalSpan)
    LOGGED_GETTER(uint32_t, GetUnidentifiedBits)
    LOGGED_GETTER(uint32_t, GetUnidentifiedNumber)
    LOGGED_GETTER(bool, BlocksLocomotion)
    LOGGED_GETTER(bool, BlocksPlacement)
    LOGGED_GETTER(bool, BearsLoad)
    LOGGED_GETTER(bool, BlocksLight)
    LOGGED_GETTER(bool, HasLightMap)
    LOGGED_GETTER(bool, IsRendered)
    LOGGED_GETTER(uint32_t, GetVariant)
    LOGGED_GETTER(bool, RequiresSupportUnderneath)
};
class LoggingPartition : public Logging<cTSProductPartition> {};
class LoggingWall : public Logging<cTSProductWall> {
    using TBase = cTSProductWall;

public:
    using cTSProductWall::CopyTo;
    void CopyTo(cTSProductWall *target) override { Note("CopyTo (wall)"); TBase::CopyTo(target); }
    void SetDefaultPatternName(const char *name) override { Note("SetDefaultPatternName " + Quoted(name)); TBase::SetDefaultPatternName(name); }
    LOGGED_GETTER(const char *, GetDefaultPatternName)
    LOGGED_SETTER(WallThickness, SetThickness)
    LOGGED_GETTER(WallThickness, GetThickness)
};
#undef LOGGED_SETTER
#undef LOGGED_GETTER
static_assert(sizeof(LoggingPartition) == cTSProductPartition::kSize && sizeof(LoggingWall) == cTSProductWall::kSize);

void Randomise(Rng &rng, const ProductClass &c, cTSProductPartition *p)
{
    static const unsigned kSetters[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 44};
    Log unused;
    for (int i = 0; i < 40; ++i) CallPartition(unused, c, p, kSetters[rng() % 23], rng, vtpair::Side::Ours);
    for (int i = 0; i < 6; ++i) CallProduct(unused, p, rng() % 17, rng);
    for (int i = 0; i < 3; ++i) CallGuid(unused, p, rng() % 2, rng);
    if (&c == &kWall) {
        for (unsigned i = 0; i < 4; ++i) CallWall(unused, static_cast<cTSProductWall *>(p), i % 2, rng);
    }
}

// CopyTo at `rva` against ours, from one logging object to another.
template <class TLogging, class TClass>
void CheckCopyTo(difftest::Context &ctx, const ProductClass &c, uint32_t rva, void (*ours)(TClass *source, TClass *target), size_t least)
{
    using Copy = void(__thiscall *)(TClass *, TClass *);
    tsfake::ManagerFixture manager(ctx);
    tsfake::gAnswerer = AnswerString;
    for (unsigned seed = 1; seed <= 100 && ctx.failures.empty(); ++seed) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            manager.Reset(tsfake::Mode::Present);
            TLogging source, target;
            gSource = &source;
            Rng rng(seed);
            Randomise(rng, c, &source);
            gCalls.clear();
            if (side == 0) {
                ctx.Original<Copy>(rva)(&source, &target);
            } else {
                ours(&source, &target);
            }
            logs[side].swap(gCalls);
            DumpMembers(logs[side], c, &target);
            DumpMembers(logs[side], c, &source);
        }
        gCalls.clear();
        CompareLogs(ctx, "CopyTo", seed, logs[0], logs[1]);
        if (logs[0].size() < least) ctx.Fail("CopyTo: only %zu lines", logs[0].size());
    }
}

// CreateCopy's body at `rva` with a logging source: it copies through the class's own CopyTo slot.
template <class TLogging, class TClass>
void CheckCreateCopy(difftest::Context &ctx, const ProductClass &c, uint32_t rva, void (*ours)(TClass *source, uint32_t iid, void **out))
{
    using Create = void(__thiscall *)(cITSProductPartition *, uint32_t, void **);
    tsfake::ManagerFixture manager(ctx);
    tsfake::gAnswerer = AnswerString;
    for (unsigned seed = 1; seed <= 60 && ctx.failures.empty(); ++seed) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            manager.Reset(tsfake::Mode::Present);
            TLogging source;
            gSource = &source;
            Rng rng(seed);
            Randomise(rng, c, &source);
            gCalls.clear();
            void *out = nullptr;
            if (side == 0) {
                ctx.Original<Create>(rva)(&source, cITSProductPartition::kIid, &out);
            } else {
                ours(&source, cITSProductPartition::kIid, &out);
            }
            logs[side].swap(gCalls);
            if (!out) {
                ctx.Fail("CreateCopy: no copy");
                return;
            }
            cTSProductPartition *const copy = ObjectOf(c, cITSProductPartition::kIid, out);
            DumpObject(logs[side], c, copy, kSides[side]);
            logs[side].push_back(Format("released, %u left", copy->Release()));
        }
        gCalls.clear();
        CompareLogs(ctx, "CreateCopy", seed, logs[0], logs[1]);
    }
}

// ---- the interfaces' constructors ----

extern "C" int __cdecl _purecall();

struct InterfaceClass {
    const char *name;
    uint32_t constructor;
    const uint8_t *ourConstructor;
    std::vector<int> slots; // of its own table, then of its virtual bases' in the order of its virtual base table
};

// The tables, every slot _purecall, where the object's virtual base table says; nothing else is written.
void CheckInterface(difftest::Context &ctx, const InterfaceClass &c)
{
    for (int32_t step : {0x10, 0x1c}) {
        int32_t offsets[8] = {-4};
        for (size_t i = 1; i < c.slots.size(); ++i) offsets[i] = 0x10 + step * static_cast<int32_t>(i);
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            uint8_t block[0x140];
            std::memset(block, 0x5c, sizeof(block));
            const int32_t *const table = offsets;
            std::memcpy(block + 4, &table, 4);
            const Constructor construct = side == 0 ? ctx.Original<Constructor>(c.constructor) : Code<Constructor>(c.ourConstructor);
            const void *const pure = side == 0 ? GameAddress<void>(0x8261ba) : reinterpret_cast<const void *>(&_purecall);
            Log &log = logs[side];
            log.push_back(Format("itself %d", construct(block, 0) == block));
            for (size_t i = 0; i < c.slots.size(); ++i) {
                const size_t at = 4 + offsets[i];
                const void *const *stored;
                std::memcpy(&stored, block + at, 4);
                int slots = 0;
                while (slots < c.slots[i] && stored[slots] == pure) ++slots;
                if (slots != c.slots[i]) ctx.Fail("%s, side %d: slot %d of the table at %zx", c.name, side, slots, at);
                std::memset(block + at, 0, 4);
            }
            std::memset(block + 4, 0, 4);
            log.push_back(Bytes(block, sizeof(block)));
        }
        CompareLogs(ctx, c.name, static_cast<unsigned>(step), logs[0], logs[1]);
    }
}

} // namespace

DIFF_TEST(TSProductPartition_Construct, 0xc1fc65) { CheckConstruct(ctx, kPartition); }
DIFF_TEST(TSProductWall_Construct, 0xc204ff) { CheckConstruct(ctx, kWall); }
DIFF_TEST(TSProductHalfWall_Construct, 0xc170be) { CheckConstruct(ctx, kHalfWall); }
DIFF_TEST(TSProductFence_Construct, 0xc157f4) { CheckConstruct(ctx, kFence); }
DIFF_TEST(TSProductFenceArch_Construct, 0xc22549) { CheckConstruct(ctx, kFenceArch); }

DIFF_TEST(TSProductPartition_Destruct, 0xc1fdcb) { CheckDestruct(ctx, kPartition); }
DIFF_TEST(TSProductWall_Destruct, 0xc2067f) { CheckDestruct(ctx, kWall); }
DIFF_TEST(TSProductHalfWall_Destruct, 0xc172eb) { CheckDestruct(ctx, kHalfWall); }
DIFF_TEST(TSProductFence_Destruct, 0xc159fd) { CheckDestruct(ctx, kFence); }
DIFF_TEST(TSProductFenceArch_Destruct, 0xc22767) { CheckDestruct(ctx, kFenceArch); }

DIFF_TEST(TSProductPartition_Calls, 0xc20462) { CheckCalls(ctx, kPartition); }
DIFF_TEST(TSProductWall_Calls, 0xc20afa) { CheckCalls(ctx, kWall); }
DIFF_TEST(TSProductHalfWall_Calls, 0xc17752) { CheckCalls(ctx, kHalfWall); }
DIFF_TEST(TSProductFence_Calls, 0xc15f2f) { CheckCalls(ctx, kFence); }
DIFF_TEST(TSProductFenceArch_Calls, 0xc22b5a) { CheckCalls(ctx, kFenceArch); }

DIFF_TEST(TSProductPartition_CopyTo, 0xc1ff57)
{
    CheckCopyTo<LoggingPartition, cTSProductPartition>(
        ctx, kPartition, 0xc1ff57,
        [](cTSProductPartition *source, cTSProductPartition *target) { source->cTSProductPartition::CopyTo(target); }, 60);
}
DIFF_TEST(TSProductWall_CopyTo, 0xc2089c)
{
    CheckCopyTo<LoggingWall, cTSProductWall>(
        ctx, kWall, 0xc2089c, [](cTSProductWall *source, cTSProductWall *target) { source->cTSProductWall::CopyTo(target); }, 64);
}
DIFF_TEST(TSProductPartition_CreateCopy, 0xc1feba)
{
    CheckCreateCopy<LoggingPartition, cTSProductPartition>(
        ctx, kPartition, 0xc1feba,
        [](cTSProductPartition *source, uint32_t iid, void **out) { source->cTSProductPartition::CreateCopy(iid, out); });
}
DIFF_TEST(TSProductWall_CreateCopy, 0xc207ff)
{
    CheckCreateCopy<LoggingWall, cTSProductWall>(
        ctx, kWall, 0xc207ff, [](cTSProductWall *source, uint32_t iid, void **out) { source->cTSProductWall::CreateCopy(iid, out); });
}

// Both ids write the key text through the table, always the partition's id in hexadecimal.
DIFF_TEST(TSProductPartition_KeyText, 0xc2039f)
{
    using Set = void(__thiscall *)(void *, uint32_t);
    for (uint32_t id : {0u, 1u, 0xau, 0x12345678u, 0xffffffffu}) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            LoggingPartition product;
            gSource = &product;
            gCalls.clear();
            if (side == 0) {
                ctx.Original<Set>(0xc2039f)(static_cast<cITSProduct32BitGUID *>(&product), id);
                ctx.Original<Set>(0xc20462)(static_cast<cITSProductPartition *>(&product), id ^ 0x5a);
                ctx.Original<Set>(0xc2039f)(static_cast<cITSProduct32BitGUID *>(&product), id);
            } else {
                product.cTSProductPartition::SetGuid(id);
                product.cTSProductPartition::SetPartitionId(id ^ 0x5a);
                product.cTSProductPartition::SetGuid(id);
            }
            logs[side].swap(gCalls);
            DumpMembers(logs[side], kPartition, &product);
        }
        CompareLogs(ctx, "the key text", id, logs[0], logs[1]);
        if (logs[0].size() < 4) ctx.Fail("the key text: %zu lines", logs[0].size());
    }
}

DIFF_TEST(ITSProductPartition_Construct, 0xc157bf)
{
    CheckInterface(ctx, {"cITSProductPartition", 0xc157bf, &AN_cITSProductPartition_Constructor, {44, 3, 35, 5}});
}
DIFF_TEST(ITSProductWall_Construct, 0xc1707b)
{
    CheckInterface(ctx, {"cITSProductWall", 0xc1707b, &AN_cITSProductWall_Constructor, {4, 3, 35, 5, 44}});
}
DIFF_TEST(ITSProductFence_Construct, 0xc1577c)
{
    CheckInterface(ctx, {"cITSProductFence", 0xc1577c, &AN_cITSProductFence_Constructor, {12, 3, 35, 5, 44}});
}
DIFF_TEST(ITSProductHalfWall_Construct, 0xc1701c)
{
    CheckInterface(ctx, {"cITSProductHalfWall", 0xc1701c, &AN_cITSProductHalfWall_Constructor, {1, 3, 35, 5, 44, 4, 12}});
}
DIFF_TEST(ITSProductFenceArch_Construct, 0xc22506)
{
    CheckInterface(ctx, {"cITSProductFenceArch", 0xc22506, &AN_cITSProductFenceArch_Constructor, {8, 3, 35, 5, 44}});
}

// The vtordisp thunks of the game's tables, by the first class with the slot. The calls of the scripts go through them (a body right behind its
// thunk belongs to the same function).
//   cTSProductFence
//     0xa231da 0xc15afb 0xc15b06 0xc15b16 0xc15b21 0xc15b2f 0xc15b3a 0xc15b45 0xc15b50 0xc15b5b 0xc15b69 0xc15b77
//     0xc15b93 0xc15ba1 0xc15baf 0xc15bba 0xc15bc8 0xc15bd6 0xc15be4 0xc15bf4 0xc15c02 0xc15c10 0xc15c1b 0xc15c29
//     0xc15c37 0xc15c51 0xc15c5f 0xc15c6a 0xc15c75 0xc15c80 0xc15c8b 0xc15c99 0xc15ca4 0xc15caf 0xc15cbf 0xc15ccd
//     0xc15cdb 0xc15d3d 0xc15d50 0xc15d60 0xc15d6b 0xc15d76 0xc15d81 0xc15d8c 0xc15d97 0xc15da2 0xc15dad 0xc15db8
//     0xc15dc3 0xc15dd1 0xc15ddf 0xc15ded 0xc15dfb 0xc15e09 0xc15e17 0xc15e25 0xc15e47 0xc15e55 0xc15e60 0xc15e6b
//     0xc15e8b 0xc15e99 0xc15ea4 0xc15eaf 0xc15eba 0xc15ec5 0xc15ed3 0xc15ede 0xc15ee9 0xc15f0b 0xc15f19 0xc15f27
//     0xc15f4c 0xc15f57 0xc15f62 0xc15f6d 0xc15f7b 0xc15f86 0xc15f94 0xc15f9f 0xc15faa 0xc15fb8 0xc15fc6 0xc15fd1
//     0xc15fdc 0xc15fe7 0xc15ff5 0xc16000 0xc1600b 0xc16019 0xc16027 0xc16032 0xc1603d
//   cTSProductPartition
//     0xc15c45 0xc15e79 0xc1fe70 0xc1fe82 0xc1fe8e 0xc1fe9a 0xc1fea6 0xc1feb2 0xc202a9 0xc202b5 0xc202c1 0xc20323
//     0xc20337 0xc20343 0xc2034f 0xc20361 0xc20373 0xc20385 0xc20397 0xc20412 0xc20424 0xc20436 0xc20448 0xc2045a
//     0xc204cc 0xc204de 0xc204ea
//   cTSProductHalfWall
//     0xc173f4 0xc173ff 0xc1740a 0xc17415 0xc17420 0xc1742b 0xc17436 0xc17441 0xc1744c 0xc17457 0xc17462 0xc1746d
//     0xc17478 0xc17483 0xc1748e 0xc17499 0xc174a4 0xc174af 0xc174ba 0xc174c5 0xc174d5 0xc174e0 0xc174eb 0xc174f6
//     0xc17501 0xc1750c 0xc17517 0xc17527 0xc17532 0xc1753d 0xc17548 0xc17553 0xc1755e 0xc17569 0xc17579 0xc17584
//     0xc1758f 0xc1759f 0xc175af 0xc175ba 0xc175c5 0xc17664 0xc17674 0xc1767f 0xc1768a 0xc17695 0xc176a0 0xc176ab
//     0xc176b6 0xc176c1 0xc176cc 0xc176d7 0xc176e2 0xc176ed 0xc176f8 0xc17703 0xc1770e 0xc17719 0xc17724 0xc1772f
//     0xc1773a 0xc1774a 0xc1775a 0xc17765 0xc17770 0xc1777b 0xc17786 0xc17796 0xc177a1 0xc177ac 0xc177b7 0xc177c2
//     0xc177cd 0xc177d8 0xc177e8 0xc177f3 0xc177fe 0xc1780e 0xc1781e 0xc17829 0xc17834 0xc17843 0xc1784e 0xc17859
//     0xc17864 0xc1786f 0xc1787a 0xc17885 0xc17890 0xc1789b 0xc178a6 0xc178b1 0xc178bc 0xc178c7 0xc178d2 0xc178dd
//     0xc178e8 0xc17904 0xc1790f 0xc1791a 0xc17925 0xc17930 0xc1793b
//   cTSProductWall
//     0xc20758 0xc20763 0xc20773 0xc2077e 0xc20789 0xc20794 0xc2079f 0xc207aa 0xc207b5 0xc207c0 0xc207cb 0xc207d6
//     0xc207e1 0xc207ec 0xc207f7 0xc208fa 0xc20905 0xc20915 0xc20920 0xc2092b 0xc20936 0xc20941 0xc2094c 0xc20957
//     0xc20962 0xc2096d 0xc20978 0xc20983 0xc2098e 0xc20999 0xc209a4 0xc209af 0xc209ba 0xc209c5 0xc209d0 0xc209db
//     0xc20a3d 0xc20a4d 0xc20a58 0xc20a63 0xc20a6e 0xc20a79 0xc20a84 0xc20a8f 0xc20a9a 0xc20aa5 0xc20ab0 0xc20abb
//     0xc20ac6 0xc20ad1 0xc20adc 0xc20ae7 0xc20af2 0xc20b14 0xc20b1f 0xc20b2a 0xc20b35 0xc20b40 0xc20b4b 0xc20b56
//     0xc20b61 0xc20b6c 0xc20b77 0xc20b82 0xc20b8d 0xc20b98 0xc20ba3 0xc20bae 0xc20bb9 0xc20bc4 0xc20bcf 0xc20bda
//     0xc20be5 0xc20bf0 0xc20bfb 0xc20c06 0xc20c11 0xc20c1c 0xc20c27 0xc20c32 0xc20c3d 0xc20c48 0xc20c53 0xc20c5e
//     0xc20c69 0xc20c74 0xc20c7f 0xc20c8a 0xc20c95
//   cTSProductFenceArch
//     0xc22876 0xc22884 0xc22894 0xc228a2 0xc228b0 0xc228c3 0xc228d6 0xc228e6 0xc228f6 0xc22904 0xc22912 0xc22920
//     0xc2292e 0xc2293c 0xc2294a 0xc22966 0xc22974 0xc22982 0xc22990 0xc2299e 0xc229ac 0xc229ba 0xc229c8 0xc229d6
//     0xc229e4 0xc229f2 0xc22a00 0xc22a0e 0xc22a1c 0xc22a2a 0xc22a38 0xc22a46 0xc22a54 0xc22a62 0xc22a70 0xc22a7e
//     0xc22a8c 0xc22a9a 0xc22afc 0xc22b0c 0xc22b1a 0xc22b28 0xc22b36 0xc22b44 0xc22b52 0xc22b77 0xc22b9c 0xc22bbe
//     0xc22be0 0xc22bee 0xc22bfc 0xc22c0a 0xc22c18 0xc22c26 0xc22c34 0xc22c42 0xc22c50 0xc22c5e 0xc22c6c 0xc22c7a
//     0xc22c88 0xc22c96 0xc22ca4 0xc22cb2 0xc22cc0 0xc22cce 0xc22cdc 0xc22cea 0xc22cf8 0xc22d06 0xc22d14 0xc22d22
//     0xc22d30 0xc22d3e 0xc22d4c 0xc22d5a 0xc22d68 0xc22d76 0xc22d84 0xc22d92 0xc22da0 0xc22dae 0xc22dbc 0xc22dca
//     0xc22dd8 0xc22de6 0xc22df4 0xc22e02 0xc22e10 0xc22e1e 0xc22e2c 0xc22e3a 0xc22e48 0xc22e56
