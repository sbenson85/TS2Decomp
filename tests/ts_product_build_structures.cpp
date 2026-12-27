// Differential tests for the catalogue's build structures (src/ts/cTSProductBuildStructures.h): cTSProductAwning,
// cTSProductDeckFoundation, cTSProductFireplace, cTSProductModularStairs and cTSProductRoof, and the constructors of their five
// interfaces. The same random calls go through an object's own tables on an object the image built and on ours; every call's
// answer, all members and all tables are compared after it. Only the constructors are hooked, no slot.
//
// Covered, by table (the slots of the base classes too, CallProduct and CallGuid in tests/ts_product_bases.h):
//   primary                    slot 0 0xc24274 0xc230ad 0xc23e1c 0xc2392c 0xc24909, a deck foundation's slot 6 0xc231e6
//   cIGZUnknown                QueryInterface 0xc2447c 0xc23441 0xc23ecc 0xc23a61 0xc24a14
//   cITSProduct32BitGUID       a deck foundation's SetGuid 0xc23523
//   cITSProductAwning          0xc246b2 0xc24586 0xc24599 0xc245ac 0xc24573 0xc2452a 0xc2453d 0xc24550 0xc244f4 0xc24507 0xc24517
//                              0xc245bf 0xc24563 0x284eb0 0xc24334 0xc24347 0xc2435a 0xc24321 0xc242bf 0xc242d2 0xc23eab 0xc23e6c
//                              0xc23e7f 0xc23e59 0xc2436d 0xc242e5 0xc15215
//   cITSProductDeckFoundation  0x2b6cc0 0xc23603 0x9d7190 0xc15f2f 0xc15e2d 0xa231f0 0xc15ef1 0x9f3220 0x9d97d0 0xa232a0 0x2f4740
//                              0xc23149 0x2b67b0 0x2b6330 0x2b6310 0xc15d45 0xc15bec 0xc236b0 0xc15cb7 0xc23708 0x262980 0x2629a0
//                              0x2b6360
//   cITSProductFireplace       0xc23ff1 0xc23fbe 0xc23f44 0xc23f69 0xc23f8e 0xc151a7 0xc14fc6 0xc23eab 0xc23e59 0xc23e6c 0xc23e7f
//                              0xc15215
//   cITSProductModularStairs   0xc23b57 0xc23a21
//   cITSProductRoof            0xc24b73 0xc151d7 0xc16a73 0xc24b36 0xc24c1a 0xc15233 0xc16955 0xa101c0
//
// Not compared:
// - A null text is never given to a setter: each hands it to cRZString unchecked, and what a null does there is cRZString's
//   own. 0xc24586 (0xc2458e), 0xc24599 (0xc245a1), 0xc245ac (0xc245b4), 0xc24573 (0xc2457b), 0xc2452a (0xc24532), 0xc2453d
//   (0xc24545), 0xc24550 (0xc24558), 0xc244f4 (0xc244fc), 0xc24507 (0xc2450c), 0xc24517 (0xc2451f), 0xc245bf (0xc245c7),
//   0xc24563 (0xc24568), 0xc15f2f (0xc15f3e), 0xc15e2d (0xc15e39), 0xc15ef1 (0xc15efd), 0xc23fbe (0xc23fcd), 0xc23f44
//   (0xc23f53), 0xc23f69 (0xc23f78), 0xc23f8e (0xc23f9a), 0xc151a7 (0xc151b3), 0xc151d7 (0xc151e3), 0xc16a73 (0xc16a7f).
// - An awning is only asked for the model of a piece there is: 0xc242e5 (0xc242ef) reads the name at the number unchecked. Its
//   callers pass the piece AwningKindAndTurns answers.
// - The original stores the virtual bases' pure tables first when it is the most derived: 0xc240a4 (0xc240bd-0xc2411d),
//   0xc22e99 (0xc22eab-0xc22f0b), 0xc23c03 (0xc23c13-0xc23c75), 0xc2379b (0xc237ad-0xc2380d), 0xc2473a (0xc2474a-0xc247ac).
//   The class's own tables overwrite them before anything reads them, so only the finished object is compared.
#include "ts_product_build_fixture.h"

#include <limits>

using namespace buildfx;

namespace {

template <typename T, size_t FaceOffset> const void *OwnVTable()
{
    static T probe;
    const void *table = nullptr;
    std::memcpy(&table, reinterpret_cast<const uint8_t *>(&probe) + FaceOffset, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {
    {"cTSProductAwning", cTSProductAwning::kPrimaryVTable, &OwnVTable<cTSProductAwning, 0>},
    {"cTSProductAwning cIGZUnknown", cTSProductAwning::kRootVTable, &OwnVTable<cTSProductAwning, 0x290>},
    {"cTSProductAwning cITSProduct", cTSProductAwning::kProductVTable, &OwnVTable<cTSProductAwning, 0x298>},
    {"cTSProductAwning cITSProduct32BitGUID", cTSProductAwning::kGuidVTable, &OwnVTable<cTSProductAwning, 0x2a4>},
    {"cTSProductAwning cITSProductAwning", cTSProductAwning::kOwnVTable, &OwnVTable<cTSProductAwning, 0x2b0>},
    {"cTSProductDeckFoundation", cTSProductDeckFoundation::kPrimaryVTable, &OwnVTable<cTSProductDeckFoundation, 0>},
    {"cTSProductDeckFoundation cIGZUnknown", cTSProductDeckFoundation::kRootVTable, &OwnVTable<cTSProductDeckFoundation, 0x18c>},
    {"cTSProductDeckFoundation cITSProduct", cTSProductDeckFoundation::kProductVTable, &OwnVTable<cTSProductDeckFoundation, 0x194>},
    {"cTSProductDeckFoundation cITSProduct32BitGUID", cTSProductDeckFoundation::kGuidVTable, &OwnVTable<cTSProductDeckFoundation, 0x1a0>},
    {"cTSProductDeckFoundation cITSProductDeckFoundation", cTSProductDeckFoundation::kOwnVTable,
     &OwnVTable<cTSProductDeckFoundation, 0x1ac>},
    {"cTSProductFireplace", cTSProductFireplace::kPrimaryVTable, &OwnVTable<cTSProductFireplace, 0>},
    {"cTSProductFireplace cIGZUnknown", cTSProductFireplace::kRootVTable, &OwnVTable<cTSProductFireplace, 0x1ac>},
    {"cTSProductFireplace cITSProduct", cTSProductFireplace::kProductVTable, &OwnVTable<cTSProductFireplace, 0x1b4>},
    {"cTSProductFireplace cITSProduct32BitGUID", cTSProductFireplace::kGuidVTable, &OwnVTable<cTSProductFireplace, 0x1c0>},
    {"cTSProductFireplace cITSProductFireplace", cTSProductFireplace::kOwnVTable, &OwnVTable<cTSProductFireplace, 0x1cc>},
    {"cTSProductModularStairs", cTSProductModularStairs::kPrimaryVTable, &OwnVTable<cTSProductModularStairs, 0>},
    {"cTSProductModularStairs cIGZUnknown", cTSProductModularStairs::kRootVTable, &OwnVTable<cTSProductModularStairs, 0x120>},
    {"cTSProductModularStairs cITSProduct", cTSProductModularStairs::kProductVTable, &OwnVTable<cTSProductModularStairs, 0x128>},
    {"cTSProductModularStairs cITSProduct32BitGUID", cTSProductModularStairs::kGuidVTable, &OwnVTable<cTSProductModularStairs, 0x134>},
    {"cTSProductModularStairs cITSProductModularStairs", cTSProductModularStairs::kOwnVTable, &OwnVTable<cTSProductModularStairs, 0x140>},
    {"cTSProductRoof", cTSProductRoof::kPrimaryVTable, &OwnVTable<cTSProductRoof, 0>},
    {"cTSProductRoof cIGZUnknown", cTSProductRoof::kRootVTable, &OwnVTable<cTSProductRoof, 0x150>},
    {"cTSProductRoof cITSProduct", cTSProductRoof::kProductVTable, &OwnVTable<cTSProductRoof, 0x158>},
    {"cTSProductRoof cITSProduct32BitGUID", cTSProductRoof::kGuidVTable, &OwnVTable<cTSProductRoof, 0x164>},
    {"cTSProductRoof cITSProductRoof", cTSProductRoof::kOwnVTable, &OwnVTable<cTSProductRoof, 0x170>},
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
        cTSProduct32BitGUID *const p = Build(ctx, c, kSides[side]);
        DumpObject(logs[side], c, p, kSides[side]);
        delete p;
    }
    CompareLogs(ctx, c.name, 0, logs[0], logs[1]);

    constexpr size_t kBlock = 0x340;
    int32_t offsets[5] = {-4};
    for (int i = 0; i < 4; ++i) offsets[i + 1] = 0x2a0 + 0x14 * i + (i % 2) * 4;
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
void Fill(const ProductClass &c, cTSProduct32BitGUID *p)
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
    if (&c == &kAwning) {
        auto *const awning = static_cast<cTSProductAwning *>(p);
        awning->SetQCrossModelName(next());
        awning->SetQExtModelName(next());
        awning->SetQTModelName(next());
        awning->SetQCapModelName(next());
        awning->SetHCrossModelName(next());
        awning->SetHExtModelName(next());
        awning->SetHTModelName(next());
        awning->SetHCapModelName(next());
        awning->SetHCapPoleModelName(next());
        awning->SetHCornerModelName(next());
        awning->SetTileModelName(next());
        awning->SetPoleModelName(next());
    } else if (&c == &kDeck) {
        auto *const deck = static_cast<cTSProductDeckFoundation *>(p);
        deck->SetFloorPatternName(next());
        deck->SetSupportObjectName(next());
        deck->SetUpperSupportObjectName(next());
    } else if (&c == &kFireplace) {
        auto *const fireplace = static_cast<cTSProductFireplace *>(p);
        fireplace->SetMantleObjectName(next());
        fireplace->SetChimneyHearthObjectName(next());
        fireplace->SetChimneyTopObjectName(next());
        fireplace->SetChimneyTopFPObjectName(next());
        fireplace->SetChimneyFoundationObjectName(next());
    } else if (&c == &kRoof) {
        auto *const roof = static_cast<cTSProductRoof *>(p);
        roof->SetDefaultRoofPatternName(next());
        roof->SetRoofFloorPatternName(next());
    }
}

// The destructor itself, or the table's deleting one with `flags`.
void CheckDestruct(difftest::Context &ctx, const ProductClass &c, bool deleting, uint32_t flags)
{
    Log logs[2];
    for (int side = 0; side < 2; ++side) {
        cTSProduct32BitGUID *const p = Build(ctx, c, kSides[side]);
        Fill(c, p);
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
    }
    CompareLogs(ctx, c.name, flags, logs[0], logs[1]);
}

void CheckDestruct(difftest::Context &ctx, const ProductClass &c)
{
    CheckDestruct(ctx, c, false, 0);
    for (uint32_t flags : {0u, 1u, 3u, 0xfffffffeu}) CheckDestruct(ctx, c, true, flags);
}

// ---- scripts of random calls ----

// A slot of the interface itself whose one argument or answer is a word.
void SetWord(void *face, unsigned slot, uint32_t word) { SlotOf<void(__thiscall *)(void *, uint32_t)>(face, slot)(face, word); }
uint32_t GetWord(void *face, unsigned slot) { return SlotOf<uint32_t(__thiscall *)(void *)>(face, slot)(face); }

uint32_t RandomIid(Rng &rng)
{
    static const uint32_t kIids[] = {kUnknownIid,
                                     cITSProduct::kIid,
                                     cITSProduct32BitGUID::kIid,
                                     cITSProductAwning::kIid,
                                     cITSProductDeckFoundation::kIid,
                                     cITSProductFireplace::kIid,
                                     cITSProductModularStairs::kIid,
                                     cITSProductRoof::kIid,
                                     0,
                                     0x2acd1427};
    return kIids[rng() % 10];
}

void CallQueryInterface(Log &log, cTSProduct32BitGUID *p, Rng &rng)
{
    const uint32_t iid = RandomIid(rng);
    const bool nullOut = rng() % 8 == 0;
    void *out = p;
    const bool answered = p->QueryInterface(iid, nullOut ? nullptr : &out);
    std::string line = Format("query %x: %d at %x", iid, answered,
                              static_cast<unsigned>(static_cast<uint8_t *>(out) - reinterpret_cast<uint8_t *>(p)));
    if (answered) line += Format(", then %u", p->Release());
    log.push_back(line);
}

void CallAwning(Log &log, cITSProductAwning *awning, unsigned call, Rng &rng)
{
    using Set = void (cITSProductAwning::*)(const char *);
    using Get = const char *(cITSProductAwning::*)();
    static const Set kSet[] = {&cITSProductAwning::SetQCrossModelName,   &cITSProductAwning::SetQExtModelName,
                               &cITSProductAwning::SetQTModelName,       &cITSProductAwning::SetQCapModelName,
                               &cITSProductAwning::SetHCrossModelName,   &cITSProductAwning::SetHExtModelName,
                               &cITSProductAwning::SetHTModelName,       &cITSProductAwning::SetHCapModelName,
                               &cITSProductAwning::SetHCapPoleModelName, &cITSProductAwning::SetHCornerModelName,
                               &cITSProductAwning::SetTileModelName,     &cITSProductAwning::SetPoleModelName};
    static const Get kGet[] = {&cITSProductAwning::GetQCrossModelName,   &cITSProductAwning::GetQExtModelName,
                               &cITSProductAwning::GetQTModelName,       &cITSProductAwning::GetQCapModelName,
                               &cITSProductAwning::GetHCrossModelName,   &cITSProductAwning::GetHExtModelName,
                               &cITSProductAwning::GetHTModelName,       &cITSProductAwning::GetHCapModelName,
                               &cITSProductAwning::GetHCapPoleModelName, &cITSProductAwning::GetHCornerModelName,
                               &cITSProductAwning::GetTileModelName,     &cITSProductAwning::GetPoleModelName};
    const std::string text = RandomText(rng);
    const uint32_t word = RandomWord(rng);
    const unsigned which = call % 38;
    std::string line = Format("awning call %u: ", which);
    if (which < 12) {
        (awning->*kSet[which])(text.c_str());
    } else if (which < 24) {
        line += Quoted((awning->*kGet[which - 12])());
    } else if (which < 36) {
        line += Quoted(awning->GetModelName(static_cast<AwningPiece>(which - 24)));
    } else if (which == 36) {
        awning->SetAwningId(word);
    } else {
        line += Format("%x", awning->GetAwningId());
    }
    log.push_back(line);
}

constexpr unsigned kDeckSetters = 11;

void CallDeck(Log &log, cTSProductDeckFoundation *object, unsigned call, Rng &rng, vtpair::Side side)
{
    cITSProductDeckFoundation *const deck = object;
    const std::string text = RandomText(rng);
    const uint32_t word = rng() % 3 ? RandomWord(rng) : 0, iid = RandomIid(rng);
    const bool nullOut = rng() % 8 == 0;
    const unsigned slot = call % 23;
    std::string line = Format("deck call %u: ", slot);
    switch (slot) {
    case 0: case 1: case 2: case 5: case 7: case 8: case 9: case 10: SetWord(deck, slot, word); break;
    case 3: deck->SetFloorPatternName(text.c_str()); break;
    case 4: deck->SetSupportObjectName(text.c_str()); break;
    case 6: deck->SetUpperSupportObjectName(text.c_str()); break;
    case 11: {
        void *const untouched = &line;
        void *out = untouched;
        deck->CreateCopy(iid, nullOut ? nullptr : &out);
        line += out == untouched ? "no copy" : "a copy";
        if (out != untouched) {
            cTSProduct32BitGUID *const copy = ObjectOf(kDeck, iid, out);
            DumpObject(log, kDeck, copy, side);
            line += Format(", %u references left", copy->Release());
        }
        break;
    }
    case 15: line += Quoted(deck->GetFloorPatternName()); break;
    case 16: line += Quoted(deck->GetSupportObjectName()); break;
    case 18: line += Quoted(deck->GetUpperSupportObjectName()); break;
    default: line += Format("%x", GetWord(deck, slot)); break;
    }
    log.push_back(line);
}

void CallFireplace(Log &log, cITSProductFireplace *fireplace, unsigned call, Rng &rng)
{
    const std::string text = RandomText(rng);
    const uint32_t word = RandomWord(rng);
    std::string line = Format("fireplace call %u: ", call % 12);
    switch (call % 12) {
    case 0: fireplace->SetFireplaceId(word); break;
    case 1: fireplace->SetMantleObjectName(text.c_str()); break;
    case 2: fireplace->SetChimneyHearthObjectName(text.c_str()); break;
    case 3: fireplace->SetChimneyTopObjectName(text.c_str()); break;
    case 4: fireplace->SetChimneyTopFPObjectName(text.c_str()); break;
    case 5: fireplace->SetChimneyFoundationObjectName(text.c_str()); break;
    case 6: line += Format("%x", fireplace->GetFireplaceId()); break;
    case 7: line += Quoted(fireplace->GetMantleObjectName()); break;
    case 8: line += Quoted(fireplace->GetChimneyHearthObjectName()); break;
    case 9: line += Quoted(fireplace->GetChimneyTopObjectName()); break;
    case 10: line += Quoted(fireplace->GetChimneyTopFPObjectName()); break;
    default: line += Quoted(fireplace->GetChimneyFoundationObjectName()); break;
    }
    log.push_back(line);
}

void CallStairs(Log &log, cITSProductModularStairs *stairs, unsigned call, Rng &rng)
{
    const uint32_t word = RandomWord(rng), piece = rng() % 5 == 0 ? RandomWord(rng) : rng() % 7;
    if (call % 2 == 0) {
        stairs->SetObjectGuid(word, static_cast<StairPiece>(piece));
        log.push_back(Format("stairs: %x is %x", piece, word));
    } else {
        log.push_back(Format("stairs: %x is %x?", piece, stairs->GetObjectGuid(static_cast<StairPiece>(piece))));
    }
}

void CallRoof(Log &log, cITSProductRoof *roof, unsigned call, Rng &rng)
{
    constexpr float kInfinity = std::numeric_limits<float>::infinity();
    static const float kSlopes[] = {0.0f,           -0.0f,          1.0f,   -2.5f, 3.0f,      3.0000002f, 2.9999998f, 0.0001f,
                                    0.00009999999f, 0.00010000001f, 1e-40f, 1e30f, kInfinity, -kInfinity, std::numeric_limits<float>::quiet_NaN()};
    static const unsigned kSlots[] = {0, 1, 2, 3, 3, 3, 4, 5, 6, 7};
    const std::string text = RandomText(rng);
    const uint32_t word = RandomWord(rng);
    const float slope = kSlopes[rng() % 15];
    const unsigned slot = kSlots[call % 10];
    std::string line = Format("roof call %u: ", slot);
    switch (slot) {
    case 0: roof->SetRoofId(word); break;
    case 1: roof->SetDefaultRoofPatternName(text.c_str()); break;
    case 2: roof->SetRoofFloorPatternName(text.c_str()); break;
    case 3: roof->SetSlope(slope); break;
    case 4: line += Format("%x", roof->GetRoofId()); break;
    case 5: line += Quoted(roof->GetDefaultRoofPatternName()); break;
    case 6: line += Quoted(roof->GetRoofFloorPatternName()); break;
    default: line += Format("%a", roof->GetSlope()); break;
    }
    log.push_back(line);
}

void CallOwn(Log &log, const ProductClass &c, cTSProduct32BitGUID *p, unsigned call, Rng &rng, vtpair::Side side)
{
    if (&c == &kAwning) CallAwning(log, static_cast<cTSProductAwning *>(p), call, rng);
    if (&c == &kDeck) CallDeck(log, static_cast<cTSProductDeckFoundation *>(p), call, rng, side);
    if (&c == &kFireplace) CallFireplace(log, static_cast<cTSProductFireplace *>(p), call, rng);
    if (&c == &kStairs) CallStairs(log, static_cast<cTSProductModularStairs *>(p), call, rng);
    if (&c == &kRoof) CallRoof(log, static_cast<cTSProductRoof *>(p), call, rng);
}

void RunCalls(difftest::Context &ctx, Log &log, const ProductClass &c, vtpair::Side side, unsigned seed)
{
    const GlobalsScope globals(seed % 8 == 0 ? Definitions::NoGlobals : seed % 8 == 1 ? Definitions::NoTable : Definitions::Present);
    cTSProduct32BitGUID *const p = Build(ctx, c, side);
    p->AddRef();
    Rng rng(seed);
    for (int i = 0; i < 80; ++i) {
        const unsigned kind = rng() % 8, call = rng();
        if (kind < 5) {
            CallOwn(log, c, p, call, rng, side);
        } else if (kind == 5) {
            CallQueryInterface(log, p, rng);
        } else if (kind == 6) {
            CallGuid(log, p, call % kGuidCalls, rng);
        } else {
            CallProduct(log, p, call % kProductCalls, rng);
        }
        LogLookups(log);
        LogAsks(log);
        DumpObject(log, c, p, side);
    }
    p->AddRef();
    while (p->Release() > 1) {} // the script may have left some
    difftest::FreeRecorder frees;
    const uint32_t left = p->Release();
    frees.Stop();
    if (left != 0 || !frees.Freed(p)) ctx.Fail("%s: the last Release left %u, freed %d", c.name, left, frees.Freed(p));
}

void CheckCalls(difftest::Context &ctx, const ProductClass &c)
{
    tsfake::ManagerFixture manager(ctx);
    tsfake::gAnswerer = AnswerString;
    gCalls.clear();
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

// ---- which virtuals the copy, the ids and the key texts go through, in which order ----

const void *gSource;      // the object the copy is made of; the others are targets
void *const *gOut = nullptr; // where QueryInterface leaves its answer, while a test looks at it

#define LOGGED_SETTER(Type, Name) \
    void Name(Type value) override { this->Note(Format(#Name " %x", static_cast<uint32_t>(value))); TBase::Name(value); }
#define LOGGED_TEXT_SETTER(Name) \
    void Name(const char *text) override { this->Note(#Name " " + Quoted(text)); TBase::Name(text); }
#define LOGGED_GETTER(Type, Name) \
    Type Name() override { this->Note(#Name); return TBase::Name(); }

// Logs every call and runs our body. No members of its own: the bodies want the faces where a whole object of the class has them.
template <class TBase> class Logging : public TBase {
public:
    void Note(const std::string &call) const { gCalls.push_back((this == gSource ? "source." : "target.") + call); }

    uint32_t AddRef() override
    {
        if (gOut) Note(Format("AddRef, answered %d", *gOut != nullptr));
        return TBase::AddRef();
    }
    using TBase::CopyTo;
    void CopyTo(cTSProduct32BitGUID *target) override { Note("CopyTo (guid)"); TBase::CopyTo(target); }
    LOGGED_TEXT_SETTER(SetKeyText)
    LOGGED_SETTER(uint32_t, SetGuid)
    LOGGED_GETTER(uint32_t, GetGuid)
};
class LoggingAwning : public Logging<cTSProductAwning> {};
class LoggingStairs : public Logging<cTSProductModularStairs> {};
class LoggingFireplace : public Logging<cTSProductFireplace> {};
class LoggingRoof : public Logging<cTSProductRoof> {};
class LoggingDeck : public Logging<cTSProductDeckFoundation> {
    using TBase = cTSProductDeckFoundation;

public:
    using cTSProductDeckFoundation::CopyTo;
    void CopyTo(cTSProductDeckFoundation *target) override
    {
        Note(Format("CopyTo (deck), copy handed out %d", gOut && *gOut));
        TBase::CopyTo(target);
    }
    LOGGED_SETTER(DeckKind, SetKind)
    LOGGED_SETTER(uint32_t, SetDeckFoundationId)
    LOGGED_SETTER(uint32_t, SetWallStyleId)
    LOGGED_TEXT_SETTER(SetFloorPatternName)
    LOGGED_TEXT_SETTER(SetSupportObjectName)
    LOGGED_SETTER(uint32_t, SetSupportObjectGuid)
    LOGGED_TEXT_SETTER(SetUpperSupportObjectName)
    LOGGED_SETTER(uint32_t, SetUpperSupportObjectGuid)
    LOGGED_SETTER(int32_t, SetSupportSpacing)
    LOGGED_SETTER(uint32_t, SetSupportLayout)
    LOGGED_SETTER(uint32_t, SetVariant)
    LOGGED_GETTER(DeckKind, GetKind)
    LOGGED_GETTER(uint32_t, GetDeckFoundationId)
    LOGGED_GETTER(uint32_t, GetWallStyleId)
    LOGGED_GETTER(const char *, GetFloorPatternName)
    LOGGED_GETTER(const char *, GetSupportObjectName)
    LOGGED_GETTER(uint32_t, GetSupportObjectGuid)
    LOGGED_GETTER(const char *, GetUpperSupportObjectName)
    LOGGED_GETTER(uint32_t, GetUpperSupportObjectGuid)
    LOGGED_GETTER(int32_t, GetSupportSpacing)
    LOGGED_GETTER(uint32_t, GetSupportLayout)
    LOGGED_GETTER(uint32_t, GetVariant)
};
#undef LOGGED_SETTER
#undef LOGGED_TEXT_SETTER
#undef LOGGED_GETTER
static_assert(sizeof(LoggingAwning) == cTSProductAwning::kSize && sizeof(LoggingStairs) == cTSProductModularStairs::kSize &&
              sizeof(LoggingDeck) == cTSProductDeckFoundation::kSize && sizeof(LoggingFireplace) == cTSProductFireplace::kSize &&
              sizeof(LoggingRoof) == cTSProductRoof::kSize);

void Randomise(Rng &rng, cTSProductDeckFoundation *deck)
{
    Log unused;
    for (int i = 0; i < 24; ++i) CallDeck(unused, deck, rng() % kDeckSetters, rng, vtpair::Side::Ours);
    for (int i = 0; i < 6; ++i) CallProduct(unused, deck, rng() % 17, rng);
    for (int i = 0; i < 3; ++i) CallGuid(unused, deck, rng() % 2, rng);
}

// CopyTo's body, from one logging deck foundation to another, and CreateCopy's, which copies through the class's own CopyTo slot.
void CheckCopies(difftest::Context &ctx, bool create)
{
    using Copy = void(__thiscall *)(cTSProductDeckFoundation *, cTSProductDeckFoundation *);
    using Create = void(__thiscall *)(cITSProductDeckFoundation *, uint32_t, void **);
    tsfake::ManagerFixture manager(ctx);
    tsfake::gAnswerer = AnswerString;
    const GlobalsScope globals(Definitions::Present);
    for (unsigned seed = 1; seed <= 100 && ctx.failures.empty(); ++seed) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            manager.Reset(tsfake::Mode::Present);
            LoggingDeck source, target;
            gSource = &source;
            Rng rng(seed);
            Randomise(rng, &source);
            gCalls.clear();
            void *out = nullptr;
            if (create) {
                gOut = &out;
                if (side == 0) {
                    ctx.Original<Create>(0xc23149)(&source, cITSProductDeckFoundation::kIid, &out);
                } else {
                    source.cTSProductDeckFoundation::CreateCopy(cITSProductDeckFoundation::kIid, &out);
                }
            } else if (side == 0) {
                ctx.Original<Copy>(0xc231e6)(&source, &target);
            } else {
                source.cTSProductDeckFoundation::CopyTo(&target);
            }
            gOut = nullptr;
            logs[side].swap(gCalls);
            if (create) {
                if (!out) {
                    ctx.Fail("CreateCopy: no copy");
                    return;
                }
                cTSProduct32BitGUID *const copy = ObjectOf(kDeck, cITSProductDeckFoundation::kIid, out);
                DumpObject(logs[side], kDeck, copy, kSides[side]);
                logs[side].push_back(Format("released, %u left", copy->Release()));
            } else {
                DumpMembers(logs[side], kDeck, &target);
            }
            DumpMembers(logs[side], kDeck, &source);
        }
        gCalls.clear();
        CompareLogs(ctx, create ? "CreateCopy" : "CopyTo", seed, logs[0], logs[1]);
        if (logs[0].size() < 40) ctx.Fail("a copy: only %zu lines", logs[0].size());
    }
}

// The answer is written before the reference is added, through the table; an interface that is not the class's own goes on to the
// base class.
template <class TLogging, class TProduct> void CheckQueryInterface(difftest::Context &ctx, const ProductClass &c, uint32_t rva)
{
    using Query = bool(__thiscall *)(void *, uint32_t, void **);
    for (uint32_t iid : {c.faces.back().iid, cITSProduct32BitGUID::kIid, 0x12345678u}) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            TLogging product;
            gSource = &product;
            gCalls.clear();
            void *out = nullptr;
            gOut = &out;
            void *const face = reinterpret_cast<uint8_t *>(&product) + c.faces.front().offset;
            const bool answered = side == 0 ? ctx.Original<Query>(rva)(face, iid, &out) : product.TProduct::QueryInterface(iid, &out);
            gOut = nullptr;
            logs[side].swap(gCalls);
            logs[side].push_back(Format("%d at %x", answered, out ? static_cast<uint8_t *>(out) - reinterpret_cast<uint8_t *>(&product) : -1));
        }
        gCalls.clear();
        CompareLogs(ctx, c.name, iid, logs[0], logs[1]);
    }
}

using SetId = void(__thiscall *)(void *, uint32_t);
using GetId = uint32_t(__thiscall *)(void *);
constexpr uint32_t kIds[] = {0, 1, 0xa, 0x12345678, 0x80000000, 0xffffffff};

// An id that is the product's: set and read through the table of cITSProduct32BitGUID, then the key text through the primary one.
template <class TLogging>
void CheckProductId(difftest::Context &ctx, const ProductClass &c, uint32_t setRva, uint32_t getRva, void (*set)(TLogging &, uint32_t),
                    uint32_t (*get)(TLogging &))
{
    for (uint32_t id : kIds) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            TLogging product;
            gSource = &product;
            gCalls.clear();
            void *const face = reinterpret_cast<uint8_t *>(&product) + c.faces.back().offset;
            if (side == 0) {
                ctx.Original<SetId>(setRva)(face, id);
            } else {
                set(product, id);
            }
            const uint32_t answer = side == 0 ? ctx.Original<GetId>(getRva)(face) : get(product);
            logs[side].swap(gCalls);
            logs[side].push_back(Format("answers %x", answer));
            DumpMembers(logs[side], c, &product);
        }
        gCalls.clear();
        CompareLogs(ctx, c.name, id, logs[0], logs[1]);
        if (logs[0].size() < 6) ctx.Fail("%s: %zu lines", c.name, logs[0].size());
    }
}

// ---- the interfaces' constructors ----

extern "C" int __cdecl _purecall();

// The tables, every slot _purecall, where the object's virtual base table says; nothing else is written.
void CheckInterface(difftest::Context &ctx, const char *name, uint32_t constructor, const uint8_t *ourConstructor, int ownSlots)
{
    const int slots[] = {ownSlots, 3, 35, 5}; // of its own table, then of its virtual bases'
    for (int32_t step : {0x10, 0x1c}) {
        const int32_t offsets[] = {-4, 0x10 + step, 0x10 + step * 2, 0x10 + step * 3};
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            uint8_t block[0xc0];
            std::memset(block, 0x5c, sizeof(block));
            const int32_t *const table = offsets;
            std::memcpy(block + 4, &table, 4);
            const Constructor construct = side == 0 ? ctx.Original<Constructor>(constructor) : Code<Constructor>(ourConstructor);
            const void *const pure = side == 0 ? GameAddress<void>(0x8261ba) : reinterpret_cast<const void *>(&_purecall);
            Log &log = logs[side];
            log.push_back(Format("itself %d", construct(block, 0) == block));
            for (int i = 0; i < 4; ++i) {
                const size_t at = 4 + offsets[i];
                const void *const *stored;
                std::memcpy(&stored, block + at, 4);
                int pureSlots = 0;
                while (pureSlots < slots[i] && stored[pureSlots] == pure) ++pureSlots;
                if (pureSlots != slots[i]) ctx.Fail("%s, side %d: slot %d of the table at %zx", name, side, pureSlots, at);
                std::memset(block + at, 0, 4);
            }
            std::memset(block + 4, 0, 4);
            log.push_back(partfx::Bytes(block, sizeof(block)));
        }
        CompareLogs(ctx, name, static_cast<unsigned>(step), logs[0], logs[1]);
    }
}

} // namespace

DIFF_TEST(TSProductAwning_Construct, 0xc240a4) { CheckConstruct(ctx, kAwning); }
DIFF_TEST(TSProductDeckFoundation_Construct, 0xc22e99) { CheckConstruct(ctx, kDeck); }
DIFF_TEST(TSProductFireplace_Construct, 0xc23c03) { CheckConstruct(ctx, kFireplace); }
DIFF_TEST(TSProductModularStairs_Construct, 0xc2379b) { CheckConstruct(ctx, kStairs); }
DIFF_TEST(TSProductRoof_Construct, 0xc2473a) { CheckConstruct(ctx, kRoof); }

DIFF_TEST(TSProductAwning_Destruct, 0xc241da) { CheckDestruct(ctx, kAwning); }
DIFF_TEST(TSProductDeckFoundation_Destruct, 0xc22fee) { CheckDestruct(ctx, kDeck); }
DIFF_TEST(TSProductFireplace_Destruct, 0xc23d3b) { CheckDestruct(ctx, kFireplace); }
DIFF_TEST(TSProductModularStairs_Destruct, 0xc238a9) { CheckDestruct(ctx, kStairs); }
DIFF_TEST(TSProductRoof_Destruct, 0xc2485b) { CheckDestruct(ctx, kRoof); }

DIFF_TEST(TSProductAwning_Calls, 0xc242e5) { CheckCalls(ctx, kAwning); }
DIFF_TEST(TSProductDeckFoundation_Calls, 0xc236b0) { CheckCalls(ctx, kDeck); }
DIFF_TEST(TSProductFireplace_Calls, 0xc23fbe) { CheckCalls(ctx, kFireplace); }
DIFF_TEST(TSProductModularStairs_Calls, 0xc23b57) { CheckCalls(ctx, kStairs); }
DIFF_TEST(TSProductRoof_Calls, 0xc24b36) { CheckCalls(ctx, kRoof); }

DIFF_TEST(TSProductAwning_QueryInterface, 0xc2447c) { CheckQueryInterface<LoggingAwning, cTSProductAwning>(ctx, kAwning, 0xc2447c); }
DIFF_TEST(TSProductDeckFoundation_QueryInterface, 0xc23441)
{
    CheckQueryInterface<LoggingDeck, cTSProductDeckFoundation>(ctx, kDeck, 0xc23441);
}
DIFF_TEST(TSProductFireplace_QueryInterface, 0xc23ecc)
{
    CheckQueryInterface<LoggingFireplace, cTSProductFireplace>(ctx, kFireplace, 0xc23ecc);
}
DIFF_TEST(TSProductModularStairs_QueryInterface, 0xc23a61)
{
    CheckQueryInterface<LoggingStairs, cTSProductModularStairs>(ctx, kStairs, 0xc23a61);
}
DIFF_TEST(TSProductRoof_QueryInterface, 0xc24a14) { CheckQueryInterface<LoggingRoof, cTSProductRoof>(ctx, kRoof, 0xc24a14); }

DIFF_TEST(TSProductDeckFoundation_CopyTo, 0xc231e6) { CheckCopies(ctx, false); }
DIFF_TEST(TSProductDeckFoundation_CreateCopy, 0xc23149) { CheckCopies(ctx, true); }

// The word after the last object's is not read for a piece there is not.
DIFF_TEST(TSProductModularStairs_LastPiece, 0xc23a21)
{
    using Get = uint32_t(__thiscall *)(void *, uint32_t);
    constexpr uint32_t kAfterLast = 0xdeadbeef;
    for (uint32_t piece : {4u, 5u, 6u, 0xffffffffu}) {
        uint32_t answers[2];
        for (int side = 0; side < 2; ++side) {
            LoggingStairs stairs;
            uint8_t *const words = reinterpret_cast<uint8_t *>(&stairs) + kOwnMembers + sizeof(StairsMembers::guids);
            uint32_t saved;
            std::memcpy(&saved, words, 4);
            stairs.SetObjectGuid(0x55, StairPiece{4});
            std::memcpy(words, &kAfterLast, 4);
            void *const face = reinterpret_cast<uint8_t *>(&stairs) + kStairs.faces.back().offset;
            answers[side] = side == 0 ? ctx.Original<Get>(0xc23a21)(face, piece)
                                      : stairs.cTSProductModularStairs::GetObjectGuid(static_cast<StairPiece>(piece));
            std::memcpy(words, &saved, 4);
        }
        ++ctx.cases;
        if (answers[0] != answers[1]) ctx.Fail("piece %x: %x and %x", piece, answers[0], answers[1]);
    }
}

DIFF_TEST(TSProductFireplace_Id, 0xc23ff1)
{
    CheckProductId<LoggingFireplace>(
        ctx, kFireplace, 0xc23ff1, 0xc14fc6,
        [](LoggingFireplace &fireplace, uint32_t id) { fireplace.cTSProductFireplace::SetFireplaceId(id); },
        [](LoggingFireplace &fireplace) { return fireplace.cTSProductFireplace::GetFireplaceId(); });
}
DIFF_TEST(TSProductRoof_Id, 0xc24b73)
{
    CheckProductId<LoggingRoof>(
        ctx, kRoof, 0xc24b73, 0xc24c1a, [](LoggingRoof &roof, uint32_t id) { roof.cTSProductRoof::SetRoofId(id); },
        [](LoggingRoof &roof) { return roof.cTSProductRoof::GetRoofId(); });
}

// Both ids write the key text through the table: the product's id leaves the deck foundation's in hexadecimal there, the deck
// foundation's own its decimal digits.
DIFF_TEST(TSProductDeckFoundation_KeyText, 0xc23523)
{
    for (uint32_t id : kIds) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            LoggingDeck deck;
            gSource = &deck;
            gCalls.clear();
            if (side == 0) {
                ctx.Original<SetId>(0xc23523)(static_cast<cITSProduct32BitGUID *>(&deck), id);
                ctx.Original<SetId>(0xc23603)(static_cast<cITSProductDeckFoundation *>(&deck), id ^ 0x5a);
                ctx.Original<SetId>(0xc23523)(static_cast<cITSProduct32BitGUID *>(&deck), id);
            } else {
                deck.cTSProductDeckFoundation::SetGuid(id);
                deck.cTSProductDeckFoundation::SetDeckFoundationId(id ^ 0x5a);
                deck.cTSProductDeckFoundation::SetGuid(id);
            }
            logs[side].swap(gCalls);
            DumpMembers(logs[side], kDeck, &deck);
        }
        gCalls.clear();
        CompareLogs(ctx, "the key text", id, logs[0], logs[1]);
        if (logs[0].size() < 8) ctx.Fail("the key text: %zu lines", logs[0].size());
    }
}

DIFF_TEST(ITSProductAwning_Construct, 0xc2406f)
{
    CheckInterface(ctx, "cITSProductAwning", 0xc2406f, &AN_cITSProductAwning_Constructor, 27);
}
DIFF_TEST(ITSProductDeckFoundation_Construct, 0xc22e64)
{
    CheckInterface(ctx, "cITSProductDeckFoundation", 0xc22e64, &AN_cITSProductDeckFoundation_Constructor, 23);
}
DIFF_TEST(ITSProductFireplace_Construct, 0xc23bce)
{
    CheckInterface(ctx, "cITSProductFireplace", 0xc23bce, &AN_cITSProductFireplace_Constructor, 12);
}
DIFF_TEST(ITSProductModularStairs_Construct, 0xc23766)
{
    CheckInterface(ctx, "cITSProductModularStairs", 0xc23766, &AN_cITSProductModularStairs_Constructor, 2);
}
DIFF_TEST(ITSProductRoof_Construct, 0xc24705)
{
    CheckInterface(ctx, "cITSProductRoof", 0xc24705, &AN_cITSProductRoof_Constructor, 8);
}

// The vtordisp thunks of the game's tables, by class: every interface slot the tests call leads through them.
//   cTSProductDeckFoundation
//     0xc230cf 0xc230df 0xc230ed 0xc230fb 0xc23109 0xc23125 0xc23133 0xc23391 0xc2339f 0xc233ad 0xc233bb 0xc233c9
//     0xc233d7 0xc233e5 0xc233f3 0xc23401 0xc2340f 0xc2341d 0xc2342b 0xc2349b 0xc234ab 0xc234b9 0xc234c7 0xc234d5
//     0xc234e3 0xc234f1 0xc234ff 0xc2350d 0xc2351b 0xc23599 0xc235a7 0xc235b5 0xc235c3 0xc235d1 0xc235df 0xc235ed
//     0xc235fb 0xc23670 0xc2367e 0xc2368c 0xc2369a 0xc23758
//   cTSProductModularStairs
//     0xc2394e 0xc2395e 0xc23969 0xc23974 0xc2397f 0xc2398a 0xc23995 0xc239a0 0xc239ab 0xc239b6 0xc239c1 0xc239cc
//     0xc239d7 0xc239e2 0xc239ed 0xc239f8 0xc23a03 0xc23a0e 0xc23a43 0xc23a4e 0xc23abb 0xc23acb 0xc23ad6 0xc23ae1
//     0xc23aec 0xc23af7 0xc23b02 0xc23b0d 0xc23b18 0xc23b23 0xc23b2e 0xc23b39 0xc23b44 0xc23b6b 0xc23b76 0xc23b81
//     0xc23b8c 0xc23b97 0xc23ba2 0xc23bad 0xc23bb8 0xc23bc3
//   cTSProductFireplace
//     0xc23e3e 0xc23e87 0xc23e95 0xc23eb6 0xc23f29 0xc23fa8 0xc23fdb 0xc23fe9
//   cTSProductAwning
//     0xc24296 0xc242a9 0xc24378 0xc24386 0xc24394 0xc243b0 0xc243be 0xc243cc 0xc243da 0xc243e8 0xc243f6 0xc24404
//     0xc24412 0xc24420 0xc2442e 0xc2443c 0xc2444a 0xc24458 0xc24466 0xc244d9 0xc245ca 0xc245d8 0xc245e6 0xc245f4
//     0xc24602 0xc24610 0xc2461e 0xc2462c 0xc2463a 0xc24648 0xc24656 0xc24664 0xc24672 0xc24680 0xc2468e 0xc2469c
//     0xc246bf 0xc246cd 0xc246db 0xc246e9 0xc246f7
//   cTSProductRoof
//     0xc2492b 0xc2493b 0xc24946 0xc24951 0xc2495c 0xc24967 0xc24972 0xc2497d 0xc24988 0xc24993 0xc2499e 0xc249a9
//     0xc249b4 0xc249bf 0xc249ca 0xc249d5 0xc249e0 0xc249eb 0xc249f6 0xc24a01 0xc24a6e 0xc24a7e 0xc24a89 0xc24a94
//     0xc24a9f 0xc24aaa 0xc24ab5 0xc24ac0 0xc24acb 0xc24ad6 0xc24ae1 0xc24aec 0xc24af7 0xc24b02 0xc24b0d 0xc24b18
//     0xc24b23 0xc24b2e 0xc24b6b 0xc24bf1 0xc24bfc 0xc24c07 0xc24c31 0xc24c3c
//   thunks right in front of the bodies listed at the top
//     0xc14fbe 0xc1519f 0xc151cf 0xc1520d 0xc1522b 0xc1694d 0xc16a6b 0xc23141 0xc23439 0xc236a8 0xc23700 0xc23a19
//     0xc23a59 0xc23b4f 0xc23e51 0xc23e64 0xc23e77 0xc23ea3 0xc23ec4 0xc23f3c 0xc23f61 0xc23f86 0xc23fb6 0xc242b7
//     0xc242ca 0xc242dd 0xc24319 0xc2432c 0xc2433f 0xc24352 0xc24365 0xc24474 0xc244ec 0xc244ff 0xc2450f 0xc24522
//     0xc24535 0xc24548 0xc2455b 0xc2456b 0xc2457e 0xc24591 0xc245a4 0xc245b7 0xc246aa 0xc24a0c 0xc24c12
