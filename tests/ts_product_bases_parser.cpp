// Differential tests for cTSProductParser and cTSProduct32BitGUIDParser, the base classes of the parsers of the catalogue's
// product scripts, and for the ten commands they register (src/ts/cTSProductParser.h). The routes are described in
// tests/ts_product_bases.h; every script of calls and script lines runs on all of them and is compared line by line: results,
// what the products, the string set and the persist system were asked and in which order, errors, and the members.
//
// Covered, by table:
//   primary        0xc17ad6 0xc1863c 0xc18433 0xc17bcf 0xc17b8d 0xc17af8 0xc18728 0xc18443 0xc184d5 0xc187a0 0xc1866f (and what
//                  they call, 0xc1856b and 0xc18661), cTSProduct32BitGUIDParser: 0xc212c1 0xc213c7 0xc212e3
//   cIBaseParser   0xc1812c 0xc17bb0
//   the commands (Execute, GetName)   catalogTextResource 0xc17e9a 0xc1840f, catalogTextIndex 0xc17ce2 0xc18403,
//                  catalogTextIndices 0xc17db2 0xc18409, buildTipIndex 0xc17c0d 0xc183f7, buildTipIndices 0xc17c6b 0xc183fd,
//                  notInCatalog 0xc17f82 0xc18421, subsort 0xc17fea 0xc18427, thumbnailResource 0xc1805f 0xc1842d,
//                  deprecated 0xc17f16 0xc1841b, default 0xc17efd 0xc18415
//
// Not compared:
// - The commands that work on the last product (catalogTextIndex, catalogTextIndices, notInCatalog, subsort,
//   thumbnailResource, deprecated) only run once a product was added: with none they ask for product -1, and GetProductAt reads
//   the word before the vector (0xc1864e). For the same reason GetProductAt is only given indices of products. "default" runs
//   with none too: it only stores the index.
// - A product that does not answer cITSProduct only meets thumbnailResource, deprecated and default: catalogTextIndex
//   (0xc17d57), catalogTextIndices (0xc17e39, 0xc17e47), notInCatalog (0xc17fb8) and subsort (0xc1802c) call it unchecked.
// - Every product answers cITSProduct32BitGUID: HasProduct (0xc21409, 0xc2143b) and HasDuplicateProducts (0xc2132e, 0xc2135c)
//   call the interface unchecked.
// - The persist system is never null: LoadStringSet (0xc18728) calls it unchecked (0xc1874e).
// - The pure tables the most derived constructors store first (0xc17970-0xc1798d in 0xc17946, 0xc211f1-0xc2120e in 0xc211d0)
//   are overwritten before anything reads them: only the finished object is compared. The members of cBaseParser below +0x1ac
//   are compared through what the parser does, not as bytes: that class has tests of its own.
#include "ts_product_bases.h"

#include "gz/CommandBase.h"
#include "gz/CommandParser.h"
#include "gz/cArguments.h"
#include "rz/ServiceGetters.h"
#include "ts/cTSPersistSystem.h"
#include "ts_services_fixture.h"

#include <memory>

using namespace prodfx;

namespace {

template <typename T, size_t FaceOffset> const void *OwnVTable()
{
    static T probe;
    const void *table = nullptr;
    std::memcpy(&table, reinterpret_cast<const uint8_t *>(&probe) + FaceOffset, sizeof(table));
    return table;
}
const vtpair::Entry kParserPairs[] = {
    {"cTSProductParser", cTSProductParser::kPrimaryVTable, &OwnVTable<cTSProductParser, 0>},
    {"cTSProductParser cIGZUnknown", cTSProductParser::kRootVTable, &OwnVTable<cTSProductParser, cTSProductParser::kRootFace>},
    {"cTSProductParser cIBaseParser", cTSProductParser::kParserVTable, &OwnVTable<cTSProductParser, cTSProductParser::kParserFace>},
    {"cTSProduct32BitGUIDParser", cTSProduct32BitGUIDParser::kPrimaryVTable, &OwnVTable<cTSProduct32BitGUIDParser, 0>},
    {"cTSProduct32BitGUIDParser cIGZUnknown", cTSProduct32BitGUIDParser::kRootVTable,
     &OwnVTable<cTSProduct32BitGUIDParser, cTSProductParser::kRootFace>},
    {"cTSProduct32BitGUIDParser cIBaseParser", cTSProduct32BitGUIDParser::kParserVTable,
     &OwnVTable<cTSProduct32BitGUIDParser, cTSProductParser::kParserFace>},
};
REGISTER_VT_PAIRS(kParserPairs);

struct ParserClass {
    const char *name;
    uint32_t constructor, destructor;
    const uint8_t *ourConstructor, *ourDestructor;
    uint32_t primary, unknown, parser; // the tables
    size_t size;
};
const ParserClass kPlain{"cTSProductParser", 0xc17946, 0xc17a39, &AN_cTSProductParser_Constructor, &AN_cTSProductParser_Destructor,
                         cTSProductParser::kPrimaryVTable, cTSProductParser::kRootVTable, cTSProductParser::kParserVTable,
                         cTSProductParser::kSize};
const ParserClass kGuid{"cTSProduct32BitGUIDParser", 0xc211d0, 0xc21269, &AN_cTSProduct32BitGUIDParser_Constructor,
                        &AN_cTSProduct32BitGUIDParser_Destructor, cTSProduct32BitGUIDParser::kPrimaryVTable,
                        cTSProduct32BitGUIDParser::kRootVTable, cTSProduct32BitGUIDParser::kParserVTable, cTSProductParser::kSize};
// One of the game's own parsers (cTSProductModularStairsParser): its bodies on the image's base parts, with and without the hooks.
const ParserClass kDerived{"cTSProductModularStairsParser", 0xc1bd0c, 0xc1bdca, nullptr, nullptr, 0xe94f44, 0xe94f90, 0xe94fa0, 0x1ec};

template <class Fn> Fn Code(const uint8_t *symbol) { return reinterpret_cast<Fn>(const_cast<uint8_t *>(symbol)); }

cTSProductParser *Build(difftest::Context &ctx, const ParserClass &c, bool original)
{
    void *const memory = ::operator new(c.size);
    std::memset(memory, 0xc9, c.size);
    const Constructor construct = original ? ctx.Original<Constructor>(c.constructor) : Code<Constructor>(c.ourConstructor);
    if (construct(memory, 1) != memory) ctx.Fail("%s constructor: did not return the object", c.name);
    return static_cast<cTSProductParser *>(memory);
}

// ---- what the parser works with ----

// Its strings depend on the index alone: some are missing, the prices (every third from 1) are numbers, texts or empty.
class LoggingStringSet : public cIGZUnknown {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++mRefs; }
    uint32_t Release() override
    {
        gCalls.push_back(Format("string set released, %u left", mRefs - 1));
        return --mRefs;
    }
    virtual void Unasked3() { gCalls.push_back("string set slot 3"); }
    virtual void Unasked4() { gCalls.push_back("string set slot 4"); }
    virtual void Unasked5() { gCalls.push_back("string set slot 5"); }
    virtual void Unasked6() { gCalls.push_back("string set slot 6"); }
    virtual bool GetStringInto(cIGZString *out, uint32_t index, int32_t language)
    {
        gCalls.push_back(Format("string %x in %d", index, language));
        if (index % 13 == 0 || index % 17 == 0 || index % 19 == 0) return false;
        static const char *const kPrices[] = {"", "250", " 45x", "-7", "none", "99999999999"};
        const std::string text = index % 3 == 1 ? kPrices[index / 3 % 6] : index % 7 == 0 ? "" : Format("string number %u of the set", index);
        out->FromChar(text.c_str(), static_cast<uint32_t>(text.size()));
        return true;
    }
    uint32_t mRefs = 0;
};

class LoggingPersistSystem {
public:
    LoggingPersistSystem()
    {
        mSlots[5] = reinterpret_cast<void *>(&GetResource);
        mSlots[10] = reinterpret_cast<void *>(&GetGroupIdForPathChars);
    }
    LoggingPersistSystem(const LoggingPersistSystem &) = delete;

private:
    static uint32_t __fastcall GetResource(LoggingPersistSystem *self, void *, const uint32_t *key, uint32_t iid, void **out,
                                           uint32_t segment, uint32_t flags)
    {
        gCalls.push_back(Format("resource %x %x %x %x as %x, %x %x, out %s", key[0], key[1], key[2], key[3], iid, segment, flags,
                                *out ? "not clear" : "clear"));
        if (key[2] % 4 == 3) return 0xffffff00; // the result is a byte
        *out = &self->mStringSet;
        self->mStringSet.AddRef();
        return 0x301;
    }
    static uint32_t __fastcall GetGroupIdForPathChars(LoggingPersistSystem *, void *, const char *path)
    {
        gCalls.push_back("group of " + Quoted(path));
        return 0x7f000000 + static_cast<uint32_t>(std::strlen(path));
    }
    void *const *mTable = mSlots;
    void *mSlots[11]{};

public:
    LoggingStringSet mStringSet;
};

// The fakes in place for one test: the persist system in its cache cell, the resource manager behind cTSString, the game's
// allocator.
class World {
public:
    explicit World(difftest::Context &ctx) : mManager(ctx), mSavedPersist(ts2_rva_10faf6c)
    {
        tsfake::gAnswerer = AnswerString;
        ts2_rva_10faf6c = &mPersist;
    }
    World(const World &) = delete;
    ~World() { ts2_rva_10faf6c = mSavedPersist; }
    void Reset()
    {
        mManager.Reset(tsfake::Mode::Present);
        mPersist.mStringSet.mRefs = 0;
        gCalls.clear();
    }
    // After a run: everything the parser held was let go.
    void CheckReleased(difftest::Context &ctx, const char *what) const
    {
        if (mPersist.mStringSet.mRefs != 0) ctx.Fail("%s: %u references to the string set left", what, mPersist.mStringSet.mRefs);
        if (tsfake::gResourcesCreated != tsfake::gResourcesReleased) ctx.Fail("%s: a string resource leaked", what);
    }

private:
    svcfx::AllocatorScope mAllocator;
    tsfake::ManagerFixture mManager;
    LoggingPersistSystem mPersist;
    void *mSavedPersist;
};

// The members after cBaseParser's as they lie in memory, whichever side built them.
struct ParserMembers {
    int32_t stringSetInstance;
    std::vector<cITSProduct *> products;
    int32_t defaultProduct;
    void *stringSet;
    std::map<uint32_t, uint32_t> buildTipIds;
};
static_assert(offsetof(ParserMembers, products) == 4 && offsetof(ParserMembers, buildTipIds) == 0x18 && sizeof(ParserMembers) == 0x20);
constexpr size_t kMembers = 0x1ac;

const ParserMembers &MembersOf(const void *parser)
{
    return *reinterpret_cast<const ParserMembers *>(static_cast<const uint8_t *>(parser) + kMembers);
}

void DumpMembers(Log &log, const void *parser)
{
    const ParserMembers &m = MembersOf(parser);
    log.push_back(Format("instance %d, %zu products, default %d, string set %d", m.stringSetInstance, m.products.size(), m.defaultProduct,
                         m.stringSet != nullptr));
    for (const auto &[variant, tip] : m.buildTipIds) log.push_back(Format("build tip %x: %x", variant, tip));
}

// The logs of the fakes since the last call, then the members.
void Collect(Log &log, const void *parser)
{
    log.insert(log.end(), gCalls.begin(), gCalls.end());
    gCalls.clear();
    LogAsks(log);
    DumpMembers(log, parser);
}

// ---- products for the parser ----

uint32_t gNextTag;

LoggingProduct *NewProduct(uint32_t guid)
{
    auto *const product = new LoggingProduct(++gNextTag);
    product->SetGuid(guid);
    product->AddRef();
    return product;
}

// Hands a new product to the parser and keeps no reference of its own.
bool Add(cTSProductParser *parser, uint32_t guid)
{
    LoggingProduct *const product = NewProduct(guid);
    const bool added = parser->AddProduct(product);
    product->Release();
    return added;
}

// "add <guid>", as a derived parser's commands make products: inside a script, so AddProduct sees the script's name.
class AddCommand : public gzcmd::cCommandT {
public:
    void Execute(nGZCommandParser::cIArguments *arguments) override
    {
        const char *const *const words = arguments->PositionalExactly(1);
        auto *const parser = static_cast<cTSProductParser *>(mState);
        gCalls.push_back(Format("added: %d", Add(parser, static_cast<uint32_t>(std::atoi(words[0])))));
    }
    const char *GetName() override { return "add"; }
};

// ---- constructors and destructors ----

void CheckConstruct(difftest::Context &ctx, const ParserClass &c)
{
    World world(ctx);
    Log logs[2];
    for (int side = 0; side < 2; ++side) {
        world.Reset();
        cTSProductParser *const parser = Build(ctx, c, side == 0);
        DumpTables(logs[side], reinterpret_cast<const uint8_t *>(parser), side == 0 ? vtpair::Side::Original : vtpair::Side::Ours, 8,
                   c.primary, {{c.unknown, false}, {c.parser, true}});
        DumpMembers(logs[side], parser);
        logs[side].push_back(Format("state %x, initialised %d", vtpair::WordAt(parser, 4), parser->IsInitialised()));
        delete parser;
    }
    CompareLogs(ctx, c.name, 0, logs[0], logs[1]);

    // As the base part of a bigger object: the tables and vtordisps go where that object's virtual base table says, and nothing
    // between the members and them is written.
    static const int32_t kOffsets[] = {-8, 0x208, 0x220}, kFaceOffsets[] = {-4, -0x1c};
    constexpr size_t kBlock = 0x260, kMapHead = 0x1c4;
    std::vector<uint8_t> bytes[2];
    auto *const block = static_cast<uint8_t *>(::operator new(kBlock));
    for (int side = 0; side < 2; ++side) {
        std::memset(block, 0xb7, kBlock);
        const int32_t *const table = kOffsets, *const faceTable = kFaceOffsets;
        std::memcpy(block + 8, &table, 4);
        std::memcpy(block + 8 + kOffsets[2] + 4, &faceTable, 4);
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
        std::memset(&bytes[side][kMapHead], 0, 4);
        if (counter.Blocks() != 0) ctx.Fail("%s as a base part, side %d: %lld blocks left", c.name, side, counter.Blocks());
    }
    ::operator delete(block);
    ++ctx.cases;
    if (!vtpair::Same(vtpair::WordAt(bytes[0].data()), vtpair::WordAt(bytes[1].data()))) ctx.Fail("%s as a base part: the table", c.name);
    const size_t at = vtpair::FirstDiffBytes(bytes[0].data() + kMembers, bytes[1].data() + kMembers, kBlock - kMembers);
    if (at != kBlock - kMembers) ctx.Fail("%s as a base part: byte %zx differs", c.name, kMembers + at);
}

void Fill(cTSProductParser *parser, bool initialised)
{
    if (initialised) parser->Initialise(1);
    for (uint32_t i = 0; i < 5; ++i) Add(parser, i);
    parser->LoadStringSet("catalog.package", 1);
    for (uint32_t i = 0; i < 4; ++i) parser->SetBuildTipId(i, 2 + 5 * i);
}

// An initialised parser lets its products go in Shutdown, then the string set; Shutdown leaves one that was never initialised
// alone, so there the members go in reverse: the string set (0xc17aaf), then the products (0xc17ab8).
void CheckDestruct(difftest::Context &ctx, World &world, const ParserClass &c, bool initialised, bool deleting, uint32_t flags)
{
    Log logs[3];
    for (int route = 0; route < 3; ++route) { // the third: our deleting destructor on the image's object
        if (route == 2 && !deleting) break;
        world.Reset();
        gNextTag = 0;
        cTSProductParser *const parser = Build(ctx, c, route != 1);
        Fill(parser, initialised);
        if (MembersOf(parser).products.size() != 5 || MembersOf(parser).buildTipIds.size() != 4 || !MembersOf(parser).stringSet) {
            ctx.Fail("%s: the parser was not filled", c.name);
        }
        std::unique_ptr<HookedImage> hooked;
        if (route == 2) hooked = std::make_unique<HookedImage>();
        gCalls.clear();
        void *result = parser;
        difftest::AllocationCounter counter;
        difftest::FreeRecorder frees;
        if (deleting) {
            result = SlotOf<Deleting>(parser, 0)(parser, flags);
        } else {
            (route == 0 ? ctx.Original<Destructor>(c.destructor) : Code<Destructor>(c.ourDestructor))(parser);
        }
        frees.Stop();
        counter.Stop();
        Log &log = logs[route];
        log.swap(gCalls);
        log.push_back(Format("returned the object: %d, freed it: %d, %lld blocks", result == parser, frees.Freed(parser), counter.Blocks()));
        world.CheckReleased(ctx, c.name);
        if (!frees.Freed(parser)) ::operator delete(parser);
    }
    CompareLogs(ctx, c.name, flags, logs[0], logs[1]);
    if (deleting) CompareLogs(ctx, "the hooked deleting destructor", flags, logs[0], logs[2]);
}

void CheckDestruct(difftest::Context &ctx, const ParserClass &c, bool deleting, uint32_t flags)
{
    World world(ctx);
    for (bool initialised : {true, false}) CheckDestruct(ctx, world, c, initialised, deleting, flags);
}

// ---- scripts of calls and lines ----

const char *const kCommands[] = {"catalogTextResource", "catalogTextIndex",  "catalogTextIndices", "buildTipIndex", "buildTipIndices",
                                 "notInCatalog",        "subsort",           "thumbnailResource",  "deprecated",    "default"};

std::string Number(Rng &rng, uint32_t limit)
{
    const uint32_t value = rng() % limit;
    return rng() % 3 == 0 ? Format("0x%x", value) : Format("%u", value);
}

// A line for command `which` with arguments it takes, or now and then a wrong number of them.
std::string Line(Rng &rng, unsigned which)
{
    std::string line = kCommands[which];
    if (rng() % 12 == 0) {
        for (unsigned n = rng() % 5; n > 0; --n) line += " " + Number(rng, 20);
        return line;
    }
    switch (which) {
    case 0: line += Format(" file%u.package ", rng() % 3) + Number(rng, 9); break;
    case 1: line += " " + Number(rng, 12); break;
    case 2:
        for (unsigned n = rng() % 4; n > 0; --n) line += " " + Number(rng, 9);
        break;
    case 3: line += " " + Number(rng, 20); break;
    case 4:
        for (unsigned n = rng() % 5; n > 0; --n) line += " " + Number(rng, 40);
        break;
    case 6: line += rng() % 2 ? " chairs" : " \"some tables\""; break;
    case 7:
        if (rng() % 2) line += " " + Number(rng, 4);
        line += Format(" 0x%x", static_cast<uint32_t>(rng())) + " " + Number(rng, 100000);
        break;
    default: break;
    }
    return line;
}

// One of the commands that may run now (see the header comment).
unsigned RandomCommand(Rng &rng, bool hasProduct, bool lastAnswers)
{
    static const unsigned kWithoutProduct[] = {0, 3, 4, 9}, kWithoutInterface[] = {0, 3, 4, 7, 8, 9};
    if (!hasProduct) return kWithoutProduct[rng() % 4];
    if (!lastAnswers) return kWithoutInterface[rng() % 6];
    return rng() % 10;
}

// Lets go of an interface QueryInterface answered `iid` with, and names the object it belongs to. The product interfaces have
// cIGZUnknown as a virtual base, so each is a type of its own.
std::string TakeBack(uint32_t iid, void *out)
{
    const size_t before = gCalls.size();
    if (iid == cITSProduct32BitGUID::kIid) {
        static_cast<cITSProduct32BitGUID *>(out)->Release();
    } else if (iid == cITSProduct::kIid) {
        static_cast<cITSProduct *>(out)->Release();
    } else {
        static_cast<cIGZUnknown *>(out)->Release();
    }
    return gCalls.size() > before ? gCalls[before] : "no call";
}

struct Coverage {
    int errors = 0, added = 0, refused = 0, duplicates = 0;
};

template <class Body> void Guarded(Log &log, Coverage &coverage, Body body)
{
    try {
        body();
    } catch (const nGZCommandParser::cError &error) {
        ++coverage.errors;
        log.push_back("error " + Quoted(error.GetText()));
    }
}

void RunScript(Log &log, cTSProductParser *parser, unsigned seed, bool guids, Coverage &coverage)
{
    Rng rng(seed);
    gNextTag = 0;
    log.push_back(Format("Initialise %d", parser->Initialise(rng() % 2)));
    parser->RegisterCommand(static_cast<nGZCommandParser::cICommand *>(new AddCommand));
    LoggingProduct *last = nullptr; // the parser's last product, while it is one added by this function
    for (int step = 0; step < 50; ++step) {
        const unsigned kind = rng() % 20;
        const int32_t count = parser->GetProductCount();
        const std::string text = RandomText(rng);
        const uint32_t variant = rng() % 4, word = rng() % 30;
        std::string line = Format("step %d, %d products, kind %u: ", step, count, kind);
        switch (kind) {
        case 0: case 1: case 2: case 3: case 4: case 5: case 6: {
            const std::string script = Line(rng, RandomCommand(rng, count != 0, !last || last->mAnswersProduct));
            line += script;
            Guarded(log, coverage, [&] { parser->RunLine(script.c_str()); });
            break;
        }
        case 7: case 8: { // a script with a name: a product, then commands on the last one
            if (last) last->mAnswersProduct = true; // the new one may be refused
            last = nullptr;
            std::string script = Format("add %u\n", rng() % 12);
            for (int i = 0; i < 2; ++i) script += Line(rng, rng() % 10) + "\n";
            line += script;
            std::vector<char> buffer(script.begin(), script.end());
            buffer.push_back('\0');
            Guarded(log, coverage, [&] { parser->RunText(buffer.data(), static_cast<uint32_t>(script.size()), "script.txt"); });
            break;
        }
        case 9: case 10: {
            LoggingProduct *const product = NewProduct(rng() % 12);
            product->mAnswersProduct = rng() % 4 != 0;
            const bool added = parser->AddProduct(product);
            ++(added ? coverage.added : coverage.refused);
            line += Format("added %d", added);
            if (added) last = product;
            product->Release();
            break;
        }
        case 11: {
            if (count == 0) break;
            static const uint32_t kIids[] = {1, cITSProduct::kIid, cITSProduct32BitGUID::kIid, 0x1234};
            void *out = nullptr;
            const bool found = parser->GetProductAt(static_cast<int32_t>(word) % count, kIids[variant], &out);
            line += Format("GetProductAt %d ", found);
            if (found) line += TakeBack(kIids[variant], out);
            break;
        }
        case 12: {
            const int32_t index = static_cast<int32_t>(rng() % static_cast<uint32_t>(count + 4)) - 2;
            parser->SetDefaultProductIndex(index);
            void *out = nullptr;
            const bool found = parser->GetDefaultProduct(cITSProduct::kIid, &out);
            line += Format("default %d: %d ", index, found);
            if (found) line += TakeBack(cITSProduct::kIid, out);
            break;
        }
        case 13: line += Format("GetBuildTipId %x", parser->GetBuildTipId(variant)); break;
        case 14: line += Format("SetBuildTipId %d", parser->SetBuildTipId(rng() % 5 == 0 ? 0xffffffff : variant, word)); break;
        case 15: line += Format("LoadStringSet %d", parser->LoadStringSet(text.c_str(), static_cast<int32_t>(rng() % 12) - 3)); break;
        case 16: case 17: {
            LoggingProduct *const product = NewProduct(0);
            const int32_t index = static_cast<int32_t>(word) - 1;
            const bool set = kind == 16 ? parser->SetProductCatalogText(product, index)
                                        : parser->SetVariantCatalogText(variant, product, index);
            line += Format("texts of %d: %d", index, set);
            product->Release();
            break;
        }
        case 18: {
            LoggingProduct *const product = NewProduct(rng() % 12);
            const bool duplicates = parser->HasDuplicateProducts();
            if (duplicates) ++coverage.duplicates;
            line += Format("has it %d, duplicates %d", parser->HasProduct(product), duplicates);
            product->Release();
            break;
        }
        case 19:
            if (rng() % 4 == 0) {
                line += "Reset";
                parser->Reset();
                last = nullptr;
            } else if (count > 1 && guids) { // two products that may become the same one after they were added
                line += "another id";
                void *out = nullptr;
                parser->GetProductAt(count - 1, cITSProduct32BitGUID::kIid, &out);
                static_cast<cITSProduct32BitGUID *>(out)->SetGuid(rng() % 12);
                TakeBack(cITSProduct32BitGUID::kIid, out);
            }
            break;
        default: break;
        }
        log.push_back(line);
        Collect(log, parser);
    }
}

void CheckScripts(difftest::Context &ctx, const ParserClass &c, bool guids)
{
    World world(ctx);
    Coverage coverage;
    const bool derived = !c.ourConstructor;
    for (unsigned seed = 1; seed <= 200 && ctx.failures.empty(); ++seed) {
        Log logs[3];
        for (int route = 0; route < 3; ++route) {
            if (derived && route == 1) continue;
            world.Reset();
            std::unique_ptr<HookedImage> hooked;
            if (derived && route == 2) hooked = std::make_unique<HookedImage>(); // from before the construction
            cTSProductParser *const parser = Build(ctx, c, route != 1);
            if (!derived && route == 2) hooked = std::make_unique<HookedImage>();
            RunScript(logs[route], parser, seed, guids, coverage);
            if (derived) {
                ctx.Original<Destructor>(c.destructor)(parser);
                ::operator delete(parser);
            } else {
                delete parser;
            }
            logs[route].insert(logs[route].end(), gCalls.begin(), gCalls.end());
            world.CheckReleased(ctx, c.name);
        }
        if (!derived) CompareLogs(ctx, c.name, seed, logs[0], logs[1]);
        CompareLogs(ctx, "the hooks", seed, logs[0], logs[2]);
    }
    if (coverage.errors < 100 || coverage.added < 100 || (guids && (coverage.refused < 100 || coverage.duplicates < 20))) {
        ctx.Fail("%s: only %d errors, %d added, %d refused, %d duplicates", c.name, coverage.errors, coverage.added, coverage.refused,
                 coverage.duplicates);
    }
}

} // namespace

DIFF_TEST(TSProductParser_Construct, 0xc17946) { CheckConstruct(ctx, kPlain); }
DIFF_TEST(TSProduct32BitGUIDParser_Construct, 0xc211d0) { CheckConstruct(ctx, kGuid); }
DIFF_TEST(TSProductParser_Destruct, 0xc17a39) { CheckDestruct(ctx, kPlain, false, 0); }
DIFF_TEST(TSProduct32BitGUIDParser_Destruct, 0xc21269) { CheckDestruct(ctx, kGuid, false, 0); }
DIFF_TEST(TSProductParser_DeletingDestructor, 0xc17ad6)
{
    for (uint32_t flags : {0u, 1u}) CheckDestruct(ctx, kPlain, true, flags);
}
DIFF_TEST(TSProduct32BitGUIDParser_DeletingDestructor, 0xc212c1)
{
    for (uint32_t flags : {0u, 1u}) CheckDestruct(ctx, kGuid, true, flags);
}
DIFF_TEST(TSProductParser_Scripts, 0xc1863c) { CheckScripts(ctx, kPlain, false); }
DIFF_TEST(TSProduct32BitGUIDParser_Scripts, 0xc213c7) { CheckScripts(ctx, kGuid, true); }
DIFF_TEST(TSProductParser_GameDerivedClass, 0xc17af8) { CheckScripts(ctx, kDerived, true); }

// The commands a parser has after Initialise: the last ten are these, with the game's tables on the original side, and the same
// names and answers in the slots of the command interface. A second Initialise registers them again (its base's part does nothing
// then) and is true all the same.
DIFF_TEST(TSProductParser_Initialise, 0xc1812c)
{
    static const uint32_t kTables[] = {0xe93890, 0xe938ec, 0xe9394c, 0xe9398c, 0xe939ec, 0xe93a28, 0xe93a64, 0xe93a98, 0xe93ad8, 0xe93b10};
    World world(ctx);
    for (uint8_t caseSensitive : {uint8_t{0}, uint8_t{1}}) {
        Log logs[3];
        for (int route = 0; route < 3; ++route) {
            world.Reset();
            cTSProductParser *const parser = Build(ctx, kPlain, route != 1);
            std::unique_ptr<HookedImage> hooked;
            if (route == 2) hooked = std::make_unique<HookedImage>();
            Log &log = logs[route];
            for (int time = 0; time < 2; ++time) {
                log.push_back(Format("Initialise %d", parser->Initialise(caseSensitive)));
                const uint32_t count = parser->CommandCount();
                log.push_back(Format("%u commands, case sensitive %d", count, parser->IsCaseSensitive()));
                for (uint32_t i = 0; i < 10 && count >= 10; ++i) {
                    auto *const command = static_cast<nGZCommandParser::cICommand *>(parser->CommandAt(count - 10 + i));
                    if (route == 0 && TableOf(command) != ctx.image.At<void *>(kTables[i])) {
                        ctx.Fail("command %u does not have the table %x", i, kTables[i]);
                    }
                    void *out = nullptr;
                    const bool answers = command->QueryInterface(nGZCommandParser::cICommand::kIid, &out);
                    log.push_back(Quoted(command->GetName()) + Quoted(command->GetHelp(0)) + Quoted(command->GetHelp(1)) +
                                  Format(" %d %u, answers %d %d", command->ChecksSwitches(), command->GetLevelOffset(), answers,
                                         out == command));
                    if (answers) log.push_back(Format("released, %u left", command->Release()));
                }
            }
            for (const char *name : kCommands) log.push_back(Format("has %s: %d", name, parser->HasCommand(name)));
            delete parser;
        }
        CompareLogs(ctx, "the commands", caseSensitive, logs[0], logs[1]);
        CompareLogs(ctx, "the hooked commands", caseSensitive, logs[0], logs[2]);
    }
}

// ReadCatalogText with each out-pointer null or not, with and without a string set, for indices whose price, name or
// description is missing; a missing text leaves the ones after it alone.
DIFF_TEST(TSProductParser_ReadCatalogText, 0xc1856b)
{
    using Read = bool(__thiscall *)(void *, int32_t, cIGZString *, cIGZString *, int32_t *);
    World world(ctx);
    int found = 0, missing = 0;
    for (int32_t index = -3; index < 40 && ctx.failures.empty(); ++index) {
        for (unsigned given = 0; given < 16; ++given) {
            Log logs[2];
            for (int side = 0; side < 2; ++side) {
                world.Reset();
                cTSProductParser *const parser = Build(ctx, kPlain, side == 0);
                if (given & 8) parser->LoadStringSet("catalog.package", 1);
                cRZString name("name"), description("description");
                int32_t price = 0x55;
                cRZString *const namePointer = given & 1 ? &name : nullptr, *const descriptionPointer = given & 2 ? &description : nullptr;
                int32_t *const pricePointer = given & 4 ? &price : nullptr;
                const bool read = side == 0 ? ctx.Original<Read>(0xc1856b)(parser, index, namePointer, descriptionPointer, pricePointer)
                                            : cTSProductParserAdapters::ReadCatalogText(parser, nullptr, index, namePointer,
                                                                                        descriptionPointer, pricePointer);
                ++(read ? found : missing);
                logs[side].push_back(Format("read %d, price %d ", read, price) + TextOf(name) + TextOf(description));
                Collect(logs[side], parser);
                delete parser;
            }
            CompareLogs(ctx, "ReadCatalogText", static_cast<unsigned>(index * 16 + static_cast<int32_t>(given)), logs[0], logs[1]);
        }
    }
    if (found < 200 || missing < 200) ctx.Fail("%d read, %d missing", found, missing);
}

DIFF_TEST(TSProductParser_ReleaseStringSet, 0xc18661)
{
    World world(ctx);
    Log logs[2];
    for (int side = 0; side < 2; ++side) {
        world.Reset();
        cTSProductParser *const parser = Build(ctx, kPlain, side == 0);
        for (bool loaded : {false, true, false}) {
            if (loaded) parser->LoadStringSet("catalog.package", 1);
            if (side == 0) {
                ctx.Original<Destructor>(0xc18661)(parser);
            } else {
                cTSProductParserAdapters::ReleaseStringSet(parser, nullptr);
            }
            Collect(logs[side], parser);
        }
        delete parser;
    }
    CompareLogs(ctx, "ReleaseStringSet", 0, logs[0], logs[1]);
}
