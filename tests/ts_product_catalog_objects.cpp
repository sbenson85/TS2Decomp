// Differential tests for four kinds of catalogue product (src/ts/cTSProductCatalogObjects.h): cTSProductRoofPattern,
// cTSProductUserToolProxy, cTSProductObject and cTSProductNeighborhoodObject, and the constructors of their interfaces. The same
// random calls go through an object's own tables on an object the image built and on ours; every call's answer, all members and
// all tables are compared after it. Only the constructors are hooked, no slot.
//
// Covered, by table (the slots of the base classes too, CallProduct and CallGuid in tests/ts_product_bases.h, and both CopyTo):
//   primary                        slot 0 0xc1677e 0xc24da1 0xc153f8 0xc16d55
//   cIGZUnknown                    QueryInterface 0xc168b7 0xc24dcb 0xc154e2 0xc16e79
//   cITSProduct                    an object's SetCatalogText 0x377e0 and SetSubsort 0x300a0
//   cITSProductRoofPattern         0xc16ad6 0xc16a4e 0xc16a29 0xa232f0 0xc16a95 0xc151d7 0xc16a73 0xc16b1e 0xc16942 0xc1692f
//                                  0xa22ce0 0xc14fb3 0xc15233 0xc16955
//   cITSProductUserToolProxy       0xc24e43 0x2b6340
//   cITSProductObject              0xc155d8 0x2b6340
//   cITSProductNeighborhoodObject  0x2b6d00 0xc16f88 0xc16eeb 0xc16fc4 0xc16efd 0xa232a0 0xa103c0 0x25f090 0xc16e57 0xc16d8f
//                                  0xc16ff7 0xc16d9b 0x2629a0 0xa101c0
//
// Not compared:
// - A null text is never given to a roof pattern's setters: each hands it to cRZString unchecked, and what a null does there is
//   cRZString's own. 0xc16a4e (0xc16a5d), 0xc16a29 (0xc16a38), 0xc16a95 (0xc16aa4), 0xc151d7 (0xc151e3), 0xc16a73 (0xc16a7f).
// - The class id of a new user tool proxy: 0xc24c6e returns (0xc24d38) without writing it, ours starts with 0. The fixture looks
//   that the original did leave it, then makes it 0. Its one maker sets it at once (0xc1e2fe).
// - An object's selector is never null and always has a catalogue name and text: 0xc155d8 calls through all three unchecked
//   (0xc1560f, 0xc1565a, 0xc15654).
// - The original stores the virtual bases' pure tables first when it is the most derived: 0xc1655f (0xc16571-0xc165d1), 0xc24c6e
//   (0xc24c7e-0xc24cc9), 0xc15270 (0xc15287-0xc152d2), 0xc16b86 (0xc16b98-0xc16bf8). The class's own tables overwrite them before
//   anything reads them, so only the finished object is compared.
#include "ts_product_catalog_objects_fixture.h"

#include <limits>

using namespace objfx;

namespace {

template <typename T, size_t FaceOffset> const void *OwnVTable()
{
    static T probe;
    const void *table = nullptr;
    std::memcpy(&table, reinterpret_cast<const uint8_t *>(&probe) + FaceOffset, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {
    {"cTSProductRoofPattern", cTSProductRoofPattern::kPrimaryVTable, &OwnVTable<cTSProductRoofPattern, 0>},
    {"cTSProductRoofPattern cIGZUnknown", cTSProductRoofPattern::kRootVTable, &OwnVTable<cTSProductRoofPattern, 0x1b0>},
    {"cTSProductRoofPattern cITSProduct", cTSProductRoofPattern::kProductVTable, &OwnVTable<cTSProductRoofPattern, 0x1b8>},
    {"cTSProductRoofPattern cITSProduct32BitGUID", cTSProductRoofPattern::kGuidVTable, &OwnVTable<cTSProductRoofPattern, 0x1c4>},
    {"cTSProductRoofPattern cITSProductRoofPattern", cTSProductRoofPattern::kOwnVTable, &OwnVTable<cTSProductRoofPattern, 0x1d0>},
    {"cTSProductUserToolProxy", cTSProductUserToolProxy::kPrimaryVTable, &OwnVTable<cTSProductUserToolProxy, 0>},
    {"cTSProductUserToolProxy cIGZUnknown", cTSProductUserToolProxy::kRootVTable, &OwnVTable<cTSProductUserToolProxy, 0x104>},
    {"cTSProductUserToolProxy cITSProduct", cTSProductUserToolProxy::kProductVTable, &OwnVTable<cTSProductUserToolProxy, 0x10c>},
    {"cTSProductUserToolProxy cITSProductUserToolProxy", cTSProductUserToolProxy::kOwnVTable, &OwnVTable<cTSProductUserToolProxy, 0x118>},
    {"cTSProductObject", cTSProductObject::kPrimaryVTable, &OwnVTable<cTSProductObject, 0>},
    {"cTSProductObject cIGZUnknown", cTSProductObject::kRootVTable, &OwnVTable<cTSProductObject, 0x104>},
    {"cTSProductObject cITSProduct", cTSProductObject::kProductVTable, &OwnVTable<cTSProductObject, 0x10c>},
    {"cTSProductObject cITSProductObject", cTSProductObject::kOwnVTable, &OwnVTable<cTSProductObject, 0x118>},
    {"cTSProductNeighborhoodObject", cTSProductNeighborhoodObject::kPrimaryVTable, &OwnVTable<cTSProductNeighborhoodObject, 0>},
    {"cTSProductNeighborhoodObject cIGZUnknown", cTSProductNeighborhoodObject::kRootVTable,
     &OwnVTable<cTSProductNeighborhoodObject, 0x13c>},
    {"cTSProductNeighborhoodObject cITSProduct", cTSProductNeighborhoodObject::kProductVTable,
     &OwnVTable<cTSProductNeighborhoodObject, 0x144>},
    {"cTSProductNeighborhoodObject cITSProduct32BitGUID", cTSProductNeighborhoodObject::kGuidVTable,
     &OwnVTable<cTSProductNeighborhoodObject, 0x150>},
    {"cTSProductNeighborhoodObject cITSProductNeighborhoodObject", cTSProductNeighborhoodObject::kOwnVTable,
     &OwnVTable<cTSProductNeighborhoodObject, 0x15c>},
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
        cTSProduct *const p = Build(ctx, c, kSides[side]);
        DumpObject(logs[side], c, p, kSides[side]);
        delete p;
    }
    CompareLogs(ctx, c.name, 0, logs[0], logs[1]);

    constexpr size_t kBlock = 0x280;
    int32_t offsets[5] = {-4};
    for (int i = 0; i < 4; ++i) offsets[i + 1] = 0x1e0 + 0x14 * i + (i % 2) * 4;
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
            SettleClassId(ctx, c, block, kSides[side], 0xb7b7b7b7);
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

// Texts and map entries whose blocks all have sizes of their own, so the order of the frees names the members. An object's
// selector frees a block of its own when it is released.
void Fill(const ProductClass &c, cTSProduct *p, FakeSelector &selector)
{
    std::string text(100, 'x');
    const auto next = [&text]() -> const char * {
        text += std::string(16, 'y');
        return text.c_str();
    };
    if (&c == &kObject) static_cast<cTSProductObject *>(p)->SetSelector(selector.Face());
    p->cTSProduct::SetCatalogText(next(), "a description long enough to be a block of its own", 5);
    p->SetKeyText(next());
    p->SetBuildTipText(next());
    p->SetFileName(next());
    p->cTSProduct::SetSubsort(next());
    p->SetThumbnailResource(1, 2, 3);
    p->SetVariantCatalogText(7, "another name that is long enough to be a block", next(), 9);
    p->SetVariantBuildTipText(3, next());
    if (&c == &kPattern) {
        auto *const pattern = static_cast<cTSProductRoofPattern *>(p);
        pattern->SetTopTexture(next());
        pattern->SetTopBumpTexture(next());
        pattern->SetUnderTexture(next());
        pattern->SetEdgesTexture(next());
        pattern->SetTrimTexture(next());
    } else if (&c == &kDecoration) {
        static_cast<cTSProductNeighborhoodObject *>(p)->SetModelName(cRZString(next()));
    }
}

// The destructor itself, or the table's deleting one with `flags`.
void CheckDestruct(difftest::Context &ctx, const ProductClass &c, bool deleting, uint32_t flags)
{
    Log logs[2];
    for (int side = 0; side < 2; ++side) {
        FakeSelector selector;
        cTSProduct *const p = Build(ctx, c, kSides[side]);
        Fill(c, p, selector);
        gCalls.clear();
        gCalls.reserve(16); // no growth of the log itself among the frees
        void *result = p;
        difftest::FreeRecorder frees;
        if (deleting) {
            result = SlotOf<Deleting>(p, 0)(p, flags);
        } else {
            (side == 0 ? ctx.Original<Destructor>(c.destructor) : Code<Destructor>(c.ourDestructor))(p);
        }
        frees.Stop();
        Log &log = logs[side];
        bool marked = false;
        for (size_t i = 0; i < frees.Count(); ++i) {
            if (frees.Size(i) == FakeSelector::kMark) marked = true;
            log.push_back(Format("freed %zu%s", frees.Size(i), frees.Pointer(i) == p ? " (the object)" : ""));
        }
        log.push_back(Format("returned the object: %d, freed it: %d", result == p, frees.Freed(p)));
        LogLookups(log);
        if (frees.Count() < 10) ctx.Fail("%s destructor: only %zu frees", c.name, frees.Count());
        if (marked != (&c == &kObject) || selector.references != 1) {
            ctx.Fail("%s destructor: the selector was released %d, %u references", c.name, marked, selector.references);
        }
        if (!frees.Freed(p)) ::operator delete(p);
    }
    CompareLogs(ctx, c.name, flags, logs[0], logs[1]);
}

void CheckDestruct(difftest::Context &ctx, const ProductClass &c)
{
    tsfake::ManagerFixture manager(ctx);
    tsfake::gAnswerer = AnswerString;
    manager.Reset(tsfake::Mode::Present);
    CheckDestruct(ctx, c, false, 0);
    for (uint32_t flags : {0u, 1u, 3u, 0xfffffffeu}) CheckDestruct(ctx, c, true, flags);
    tsfake::gAsks.clear();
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
                                     cITSProductRoofPattern::kIid,
                                     cITSProductUserToolProxy::kIid,
                                     cITSProductObject::kIid,
                                     cITSProductNeighborhoodObject::kIid,
                                     0,
                                     0x2acd1427};
    return kIids[rng() % 9];
}

void CallQueryInterface(Log &log, cTSProduct *p, Rng &rng)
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

void CallPattern(Log &log, cITSProductRoofPattern *pattern, unsigned call, Rng &rng)
{
    const std::string text = RandomText(rng);
    const uint32_t word = RandomWord(rng);
    std::string line = Format("pattern call %u: ", call % 14);
    switch (call % 14) {
    case 0: pattern->SetRoofPatternId(word); break;
    case 1: pattern->SetTopTexture(text.c_str()); break;
    case 2: pattern->SetTopBumpTexture(text.c_str()); break;
    case 3: pattern->SetMayUseBump(word % 2 != 0); break;
    case 4: pattern->SetUnderTexture(text.c_str()); break;
    case 5: pattern->SetEdgesTexture(text.c_str()); break;
    case 6: pattern->SetTrimTexture(text.c_str()); break;
    case 7: line += Format("%x", pattern->GetRoofPatternId()); break;
    case 8: line += Quoted(pattern->GetTopTexture()); break;
    case 9: line += Quoted(pattern->GetTopBumpTexture()); break;
    case 10: line += Format("%d", pattern->MayUseBump()); break;
    case 11: line += Quoted(pattern->GetUnderTexture()); break;
    case 12: line += Quoted(pattern->GetEdgesTexture()); break;
    default: line += Quoted(pattern->GetTrimTexture()); break;
    }
    log.push_back(line);
}

void CallProxy(Log &log, cITSProductUserToolProxy *proxy, unsigned call, Rng &rng)
{
    const uint32_t word = RandomWord(rng);
    if (call % 2 == 0) {
        proxy->SetUserToolClassId(word);
        log.push_back(Format("class id %x", word));
    } else {
        log.push_back(Format("class id %x?", proxy->GetUserToolClassId()));
    }
}

void CallObject(Log &log, cITSProductObject *object, unsigned call, Rng &rng, FakeSelector (&selectors)[2])
{
    if (call % 2 == 0) {
        FakeSelector &selector = selectors[rng() % 2];
        selector.Randomise(rng);
        object->SetSelector(selector.Face());
        log.push_back(Format("selector %u", selector.tag));
    } else {
        const cITSObjectSelector *const selector = object->GetSelector();
        log.push_back(Format("selector %d?", selector == selectors[0].Face() ? 0 : selector == selectors[1].Face() ? 1 : selector ? 2 : -1));
    }
}

void CallDecoration(Log &log, cITSProductNeighborhoodObject *decoration, unsigned call, Rng &rng)
{
    constexpr float kInfinity = std::numeric_limits<float>::infinity();
    static const float kHeights[] = {0.0f, -0.0f, -100.0f, 12.5f, 1e-40f, kInfinity, -kInfinity, std::numeric_limits<float>::quiet_NaN()};
    const cRZString text(RandomText(rng).c_str());
    const uint32_t word = RandomWord(rng);
    const float height = kHeights[rng() % 8];
    const unsigned slot = call % 14;
    std::string line = Format("decoration call %u: ", slot);
    switch (slot) {
    case 0: case 5: SetWord(decoration, slot, word); break; // any number, not only the enumerators
    case 1: decoration->SetModelName(text); break;
    case 2: decoration->SetAllowedInLot(word % 2 != 0); break;
    case 3: decoration->SetRemovedOnLotPlop(word % 2 != 0); break;
    case 4: decoration->SetAllowedOnRoad(word % 2 != 0); break;
    case 6: decoration->SetHeight(height); break;
    case 8: {
        const cIGZString *const name = decoration->GetModelName();
        const auto distance = reinterpret_cast<const uint8_t *>(name) - reinterpret_cast<const uint8_t *>(decoration);
        line += Format("at %x ", static_cast<unsigned>(distance)) + Quoted(name->ToChar());
        break;
    }
    case 9: line += Format("%d", decoration->IsAllowedInLot()); break;
    case 10: line += Format("%d", decoration->IsRemovedOnLotPlop()); break;
    case 11: line += Format("%d", decoration->IsAllowedOnRoad()); break;
    case 13: line += Format("%a", decoration->GetHeight()); break;
    default: line += Format("%x", GetWord(decoration, slot)); break;
    }
    log.push_back(line);
}

void CallOwn(Log &log, const ProductClass &c, cTSProduct *p, unsigned call, Rng &rng, FakeSelector (&selectors)[2])
{
    if (&c == &kPattern) CallPattern(log, static_cast<cTSProductRoofPattern *>(p), call, rng);
    if (&c == &kProxy) CallProxy(log, static_cast<cTSProductUserToolProxy *>(p), call, rng);
    if (&c == &kObject) CallObject(log, static_cast<cTSProductObject *>(p), call, rng, selectors);
    if (&c == &kDecoration) CallDecoration(log, static_cast<cTSProductNeighborhoodObject *>(p), call, rng);
}

// The catalogue entry copied to a new object of the class. The class's own members are not: none of the four has a copy of its own.
void CallCopy(difftest::Context &ctx, Log &log, const ProductClass &c, cTSProduct *p, bool guidToo, vtpair::Side side)
{
    cTSProduct *const target = Build(ctx, c, side);
    if (guidToo && c.hasGuid) {
        static_cast<cTSProduct32BitGUID *>(p)->CopyTo(static_cast<cTSProduct32BitGUID *>(target));
    } else {
        p->CopyTo(target);
    }
    log.push_back(Format("copied (%d):", guidToo));
    DumpObject(log, c, target, side);
    delete target;
}

void RunCalls(difftest::Context &ctx, Log &log, const ProductClass &c, vtpair::Side side, unsigned seed, FakeSelector (&selectors)[2])
{
    cTSProduct *const p = Build(ctx, c, side);
    p->AddRef();
    Rng rng(seed);
    for (int i = 0; i < 80; ++i) {
        const unsigned kind = rng() % 10, call = rng();
        if (kind < 5) {
            CallOwn(log, c, p, call, rng, selectors);
        } else if (kind == 5) {
            CallQueryInterface(log, p, rng);
        } else if (kind == 6 && c.hasGuid) {
            CallGuid(log, static_cast<cTSProduct32BitGUID *>(p), call % kGuidCalls, rng);
        } else if (kind == 7) {
            CallCopy(ctx, log, c, p, call % 2 != 0, side);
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
    LogLookups(log);
    for (const FakeSelector &selector : selectors) {
        if (selector.references != 1 || selector.name.mRefCount != 1 || selector.description.mRefCount != 1) {
            ctx.Fail("%s: %u references to selector %u, %u and %u to its texts", c.name, selector.references, selector.tag,
                     selector.name.mRefCount, selector.description.mRefCount);
        }
    }
}

void CheckCalls(difftest::Context &ctx, const ProductClass &c)
{
    tsfake::ManagerFixture manager(ctx);
    tsfake::gAnswerer = AnswerString;
    gCalls.clear();
    FakeSelector selectors[2];
    selectors[1].tag = 1;
    for (unsigned seed = 1; seed <= 200 && ctx.failures.empty(); ++seed) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            manager.Reset(tsfake::Mode::Present);
            RunCalls(ctx, logs[side], c, kSides[side], seed, selectors);
            if (tsfake::gResourcesCreated != tsfake::gResourcesReleased) ctx.Fail("%s: a string resource leaked", c.name);
        }
        CompareLogs(ctx, c.name, seed, logs[0], logs[1]);
    }
}

// ---- which virtuals the bodies go through, in which order ----

void *const *gOut = nullptr; // where QueryInterface leaves its answer, while a test looks at it

// Logs the calls the bodies make on their own object, and runs our body. No members of its own: the bodies want the faces where a
// whole object of the class has them.
template <class TBase> class Logging : public TBase {
public:
    void Note(const std::string &call) const { gCalls.push_back("self." + call); }

    uint32_t AddRef() override
    {
        if (gOut) Note(Format("AddRef, answered %d", *gOut != nullptr));
        return TBase::AddRef();
    }
    void SetKeyText(const char *text) override
    {
        Note("SetKeyText " + Quoted(text));
        TBase::SetKeyText(text);
    }
};
template <class TBase> class LoggingWithGuid : public Logging<TBase> {
public:
    void SetGuid(uint32_t guid) override
    {
        this->Note(Format("SetGuid %x", guid));
        TBase::SetGuid(guid);
    }
    uint32_t GetGuid() override
    {
        this->Note("GetGuid");
        return TBase::GetGuid();
    }
};
class LoggingPattern : public LoggingWithGuid<cTSProductRoofPattern> {};
class LoggingDecoration : public LoggingWithGuid<cTSProductNeighborhoodObject> {};
class LoggingProxy : public Logging<cTSProductUserToolProxy> {};
class LoggingObject : public Logging<cTSProductObject> {
    using Base = cTSProductObject;

public:
    void SetCatalogText(const char *name, const char *description, uint32_t price) override
    {
        Note("SetCatalogText");
        Base::SetCatalogText(name, description, price);
    }
    void SetScoreScale(float scale) override
    {
        Note("SetScoreScale");
        Base::SetScoreScale(scale);
    }
    void SetBuildTipFromTable(uint32_t table, uint32_t entry) override
    {
        Note(Format("SetBuildTipFromTable %x %x", table, entry));
        Base::SetBuildTipFromTable(table, entry);
    }
    void AppendBuildTipsToDescriptions() override
    {
        Note("AppendBuildTipsToDescriptions");
        Base::AppendBuildTipsToDescriptions();
    }
};
static_assert(sizeof(LoggingPattern) == cTSProductRoofPattern::kSize && sizeof(LoggingProxy) == cTSProductUserToolProxy::kSize &&
              sizeof(LoggingObject) == cTSProductObject::kSize && sizeof(LoggingDecoration) == cTSProductNeighborhoodObject::kSize);

// The answer is written before the reference is added, through the table; an interface that is not the class's own goes on to the
// base class.
template <class TLogging, class TProduct> void CheckQueryInterface(difftest::Context &ctx, const ProductClass &c, uint32_t rva)
{
    using Query = bool(__thiscall *)(void *, uint32_t, void **);
    for (uint32_t iid : {c.faces.back().iid, cITSProduct32BitGUID::kIid, cITSProduct::kIid, 0x12345678u}) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            TLogging product;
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

// What is set through the class's id and read back, and the virtuals it takes.
template <class TLogging>
void CheckId(difftest::Context &ctx, const ProductClass &c, uint32_t setRva, uint32_t getRva, void (*set)(TLogging &, uint32_t),
             uint32_t (*get)(TLogging &))
{
    for (uint32_t id : {0u, 1u, 0xau, 0x12345678u, 0x80000000u, 0xffffffffu}) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            TLogging product;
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
            if (answer != id) ctx.Fail("%s: id %x became %x", c.name, id, answer);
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
void CheckInterface(difftest::Context &ctx, const char *name, uint32_t constructor, const uint8_t *ourConstructor,
                    const std::vector<int> &slots) // of its own table, then of its virtual bases'
{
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
            for (size_t i = 0; i < slots.size(); ++i) {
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

DIFF_TEST(TSProductRoofPattern_Construct, 0xc1655f) { CheckConstruct(ctx, kPattern); }
DIFF_TEST(TSProductUserToolProxy_Construct, 0xc24c6e) { CheckConstruct(ctx, kProxy); }
DIFF_TEST(TSProductObject_Construct, 0xc15270) { CheckConstruct(ctx, kObject); }
DIFF_TEST(TSProductNeighborhoodObject_Construct, 0xc16b86) { CheckConstruct(ctx, kDecoration); }

DIFF_TEST(TSProductRoofPattern_Destruct, 0xc1669d) { CheckDestruct(ctx, kPattern); }
DIFF_TEST(TSProductUserToolProxy_Destruct, 0xc24d3b) { CheckDestruct(ctx, kProxy); }
DIFF_TEST(TSProductObject_Destruct, 0xc15355) { CheckDestruct(ctx, kObject); }
DIFF_TEST(TSProductNeighborhoodObject_Destruct, 0xc16cbb) { CheckDestruct(ctx, kDecoration); }

DIFF_TEST(TSProductRoofPattern_Calls, 0xc16a4e) { CheckCalls(ctx, kPattern); }
DIFF_TEST(TSProductUserToolProxy_Calls, 0xc24e43) { CheckCalls(ctx, kProxy); }
DIFF_TEST(TSProductObject_Calls, 0xc155d8) { CheckCalls(ctx, kObject); }
DIFF_TEST(TSProductNeighborhoodObject_Calls, 0xc16f88) { CheckCalls(ctx, kDecoration); }

DIFF_TEST(TSProductRoofPattern_QueryInterface, 0xc168b7)
{
    CheckQueryInterface<LoggingPattern, cTSProductRoofPattern>(ctx, kPattern, 0xc168b7);
}
DIFF_TEST(TSProductUserToolProxy_QueryInterface, 0xc24dcb)
{
    CheckQueryInterface<LoggingProxy, cTSProductUserToolProxy>(ctx, kProxy, 0xc24dcb);
}
DIFF_TEST(TSProductObject_QueryInterface, 0xc154e2) { CheckQueryInterface<LoggingObject, cTSProductObject>(ctx, kObject, 0xc154e2); }
DIFF_TEST(TSProductNeighborhoodObject_QueryInterface, 0xc16e79)
{
    CheckQueryInterface<LoggingDecoration, cTSProductNeighborhoodObject>(ctx, kDecoration, 0xc16e79);
}

DIFF_TEST(TSProductRoofPattern_Id, 0xc16ad6)
{
    CheckId<LoggingPattern>(
        ctx, kPattern, 0xc16ad6, 0xc16b1e, [](LoggingPattern &pattern, uint32_t id) { pattern.cTSProductRoofPattern::SetRoofPatternId(id); },
        [](LoggingPattern &pattern) { return pattern.cTSProductRoofPattern::GetRoofPatternId(); });
}
DIFF_TEST(TSProductUserToolProxy_Id, 0xc24e43)
{
    CheckId<LoggingProxy>(
        ctx, kProxy, 0xc24e43, 0x2b6340, [](LoggingProxy &proxy, uint32_t id) { proxy.cTSProductUserToolProxy::SetUserToolClassId(id); },
        [](LoggingProxy &proxy) { return proxy.cTSProductUserToolProxy::GetUserToolClassId(); });
}

// What an object asks its selector and does with the answers, in order: its catalogue text and score go past its own slots, which
// for the text does nothing; its key text and build tip through them.
DIFF_TEST(TSProductObject_SetSelector, 0xc155d8)
{
    using Set = void(__thiscall *)(cITSProductObject *, cITSObjectSelector *);
    tsfake::ManagerFixture manager(ctx);
    tsfake::gAnswerer = AnswerString;
    FakeSelector selectors[2];
    selectors[1].tag = 1;
    for (unsigned seed = 1; seed <= 300 && ctx.failures.empty(); ++seed) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            manager.Reset(tsfake::Mode::Present);
            Rng rng(seed);
            gCalls.clear();
            {
                LoggingObject object;
                for (int time = 0; time < 3; ++time) {
                    FakeSelector &selector = selectors[rng() % 2];
                    selector.Randomise(rng);
                    if (side == 0) {
                        ctx.Original<Set>(0xc155d8)(&object, selector.Face());
                    } else {
                        object.cTSProductObject::SetSelector(selector.Face());
                    }
                    LogLookups(logs[side]);
                    LogAsks(logs[side]);
                    DumpMembers(logs[side], kObject, &object);
                    if (object.GetSelector() != selector.Face()) ctx.Fail("seed %u: another selector", seed);
                }
            }
            LogLookups(logs[side]);
        }
        CompareLogs(ctx, "SetSelector", seed, logs[0], logs[1]);
        if (logs[0].size() < 60) ctx.Fail("SetSelector: only %zu lines", logs[0].size());
    }
}

DIFF_TEST(ITSProductRoofPattern_Construct, 0xc1652a)
{
    CheckInterface(ctx, "cITSProductRoofPattern", 0xc1652a, &AN_cITSProductRoofPattern_Constructor, {14, 3, 35, 5});
}
DIFF_TEST(ITSProductUserToolProxy_Construct, 0xc24c47)
{
    CheckInterface(ctx, "cITSProductUserToolProxy", 0xc24c47, &AN_cITSProductUserToolProxy_Constructor, {2, 3, 35});
}
DIFF_TEST(ITSProductObject_Construct, 0xc15249)
{
    CheckInterface(ctx, "cITSProductObject", 0xc15249, &AN_cITSProductObject_Constructor, {2, 3, 35});
}
DIFF_TEST(ITSProductNeighborhoodObject_Construct, 0xc16b51)
{
    CheckInterface(ctx, "cITSProductNeighborhoodObject", 0xc16b51, &AN_cITSProductNeighborhoodObject_Constructor, {14, 3, 35, 5});
}

// The vtordisp thunks of the game's tables, by class: every interface slot the tests call leads through them.
//   cTSProductRoofPattern
//     0xc167a0 0xc167b3 0xc167c1 0xc167cf 0xc167dd 0xc167f9 0xc16807 0xc16815 0xc16823 0xc16831 0xc1683f 0xc1684d
//     0xc1685b 0xc16869 0xc16877 0xc16885 0xc16893 0xc168a1 0xc16914 0xc1695d 0xc1696b 0xc16979 0xc16987 0xc16995
//     0xc169a3 0xc169b1 0xc169bf 0xc169cd 0xc169db 0xc169e9 0xc169f7 0xc16a05 0xc16a13 0xc16ab2 0xc16ac0 0xc16aec
//     0xc16afa 0xc16b08 0xc16b35 0xc16b43
//   cTSProductUserToolProxy (the thunks 0xc15... are cTSProductObject's too)
//     0xc1541a 0xc1542a 0xc15435 0xc15440 0xc1544b 0xc15456 0xc15461 0xc1546c 0xc15477 0xc15482 0xc1548d 0xc15498
//     0xc154a3 0xc154ae 0xc154b9 0xc154c4 0xc154cf 0xc1553c 0xc1554c 0xc15557 0xc15562 0xc1556d 0xc15578 0xc15583
//     0xc1558e 0xc15599 0xc155a4 0xc155af 0xc155ba 0xc155c5 0xc1571e 0xc15729 0xc15734 0xc1573f 0xc1574a 0xc24e25
//     0xc24e30 0xc24e3b
//   cTSProductObject
//     0xc155d0
//   cTSProductNeighborhoodObject
//     0xc16d77 0xc16d9f 0xc16daa 0xc16db5 0xc16dc0 0xc16dcb 0xc16dd6 0xc16de1 0xc16dec 0xc16df7 0xc16e02 0xc16e0d
//     0xc16e18 0xc16e23 0xc16e2e 0xc16e39 0xc16e44 0xc16e5b 0xc16e66 0xc16ed3 0xc16f07 0xc16f12 0xc16f1d 0xc16f28
//     0xc16f33 0xc16f3e 0xc16f49 0xc16f54 0xc16f5f 0xc16f6a 0xc16f75 0xc16f90 0xc16f9b 0xc16fa6 0xc16fb1 0xc16fce
//     0xc16fd9 0xc16fe4 0xc16ffb 0xc17006 0xc17011
//   thunks in front of the bodies listed at the top
//     0x263a70 0x2b6ce9 0xc154da 0xc168af 0xc16927 0xc1693a 0xc16a21 0xc16a46 0xc16a8d 0xc16ace 0xc16b16 0xc16d87
//     0xc16d93 0xc16e4f 0xc16e71 0xc16ee3 0xc16ef5 0xc16f80 0xc16fbc 0xc16fef 0xc24dc3
