// Differential tests for the parsers of the catalogue's pattern and terrain scripts (src/ts/cTSProductPatternTerrainParser.h): the
// pattern, terrain paint and terrain sculpting brush parsers with the 16 commands they register, and their base,
// cTSProductStringIDParser. Each script's lines run on a parser the image built and on ours. The image's parser makes the image's
// products, ours makes ours; the errors and all members of all products are compared after every line.
//
// Covered, by table:
//   primary         slot 0 0xc1889e 0xc18b7c 0xc0edcc 0xc0edee, HasProduct 0xc189ae, HasDuplicateProducts 0xc188c0
//   cIBaseParser    Initialise 0xc18fdb 0xc19a45 0xc19599
//   the commands (Execute, GetName), in the order they are registered
//     pattern        floorPattern 0xc18c40 0xc1919d, wallPattern 0xc18eca 0xc191af, material 0xc18d49 0xad9710, surfaceType
//                    0xc18e55 0xc191a9, routingCost 0xc18dbe 0xc191a3, crapScore 0xc18b9e 0xc19197
//     terrain paint  terrainPaint 0xc198ce 0xc19b86, brushWidth 0xc197d1 0xc19b7a, isWildSurfaceType 0xc19868 0xc19b80,
//                    terrainTypeSoundSuffix 0xc199c6 0xc19b8c
//     sculpt brush   sculptBrush 0xc194a1 0xc19773, profileTextureID 0xc192f7 0xc19761, operationName 0xc19282 0xc1975b,
//                    cursorName 0xc1920d 0xc19755, sculptBrushWidth 0xc1940a 0xc1976d, sculptBrushStrength 0xc19373 0xc19767
//
// Not compared:
// - The commands that work on the last product only run once there is one: with none they ask for product -1, and GetProductAt
//   reads the word before the vector (0xc1864e); the answer is called unchecked: 0xc18d49 (0xc18d8d), 0xc18e55 (0xc18e99),
//   0xc18dbe (0xc18e23), 0xc18b9e (0xc18c0e), 0xc197d1 (0xc19836), 0xc19868 (0xc198a2), 0xc199c6 (0xc19a0a), 0xc192f7
//   (0xc19342), 0xc19282 (0xc192c6), 0xc1920d (0xc19251), 0xc1940a (0xc1946f), 0xc19373 (0xc193d8).
// - No name in a script has a '%': the error for a name used twice is formatted with the name and then given to cError as its
//   format, which would read arguments that are not there: 0xc18c40 (0xc18d33), 0xc18eca (0xc18fbd), 0xc198ce (0xc199b0),
//   0xc194a1 (0xc19583). Ours formats once.
// - 0xc194a1 makes a brush whose profile texture id is what the memory was (the constructor it calls at 0xc194db does not write
//   it); ours is 0. The scripts give the original's new brush ours before they compare.
// - HasProduct and HasDuplicateProducts are only given products with a name: 0xc189ae (0xc189f2, 0xc18a24) and 0xc188c0
//   (0xc1890d, 0xc1893b) call what QueryInterface answered unchecked.
// - The order in which the base classes free their members, after the parser's own destructor goes on: 0xc18846 (0xc18899),
//   0xc18b24 (0xc18b77), 0xc19779 (0xc197cc), 0xc191b5 (0xc19208). The same blocks are freed, which is compared.
// - The original stores the virtual bases' pure tables first when it is the most derived: 0xc187ad (0xc187bd-0xc187f8), 0xc18a8b
//   (0xc18a9b-0xc18ad6), 0xc0e8f2 (0xc0e902-0xc0e93d), 0xc0e98b (0xc0e99b-0xc0e9d6). The class's own tables overwrite them
//   before anything reads them, so only the finished object is compared. The members of cBaseParser and cTSProductParser are
//   compared through what the parser does: those classes have tests of their own.
#include "ts_product_pattern_terrain_fixture.h"

#include "gz/CommandBase.h"
#include "gz/CommandParser.h"
#include "gz/cArguments.h"
#include "ts/cTSProductPatternTerrainParser.h"
#include "ts_services_fixture.h"

#include <algorithm>

using namespace namefx;

namespace {

template <typename T, size_t FaceOffset> const void *OwnVTable()
{
    static T probe;
    const void *table = nullptr;
    std::memcpy(&table, reinterpret_cast<const uint8_t *>(&probe) + FaceOffset, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {
    {"cTSProductStringIDParser", cTSProductStringIDParser::kPrimaryVTable, &OwnVTable<cTSProductStringIDParser, 0>},
    {"cTSProductStringIDParser cIGZUnknown", cTSProductStringIDParser::kRootVTable, &OwnVTable<cTSProductStringIDParser, 0x1d0>},
    {"cTSProductStringIDParser cIBaseParser", cTSProductStringIDParser::kParserVTable, &OwnVTable<cTSProductStringIDParser, 0x1d8>},
    {"cTSProductPatternParser", cTSProductPatternParser::kPrimaryVTable, &OwnVTable<cTSProductPatternParser, 0>},
    {"cTSProductPatternParser cIGZUnknown", cTSProductPatternParser::kRootVTable, &OwnVTable<cTSProductPatternParser, 0x1d0>},
    {"cTSProductPatternParser cIBaseParser", cTSProductPatternParser::kParserVTable, &OwnVTable<cTSProductPatternParser, 0x1d8>},
    {"cTSProductTerrainPaintParser", cTSProductTerrainPaintParser::kPrimaryVTable, &OwnVTable<cTSProductTerrainPaintParser, 0>},
    {"cTSProductTerrainPaintParser cIGZUnknown", cTSProductTerrainPaintParser::kRootVTable,
     &OwnVTable<cTSProductTerrainPaintParser, 0x1d0>},
    {"cTSProductTerrainPaintParser cIBaseParser", cTSProductTerrainPaintParser::kParserVTable,
     &OwnVTable<cTSProductTerrainPaintParser, 0x1d8>},
    {"cTSProductTerrainSculptBrushParser", cTSProductTerrainSculptBrushParser::kPrimaryVTable,
     &OwnVTable<cTSProductTerrainSculptBrushParser, 0>},
    {"cTSProductTerrainSculptBrushParser cIGZUnknown", cTSProductTerrainSculptBrushParser::kRootVTable,
     &OwnVTable<cTSProductTerrainSculptBrushParser, 0x1d0>},
    {"cTSProductTerrainSculptBrushParser cIBaseParser", cTSProductTerrainSculptBrushParser::kParserVTable,
     &OwnVTable<cTSProductTerrainSculptBrushParser, 0x1d8>},
};
REGISTER_VT_PAIRS(kPairs);

constexpr vtpair::Side kSides[] = {vtpair::Side::Original, vtpair::Side::Ours};

struct ParserClass {
    const char *name;
    uint32_t constructor, destructor;
    const uint8_t *ourConstructor, *ourDestructor;
    uint32_t primary, unknown, parser;  // the tables
    const ProductClass *product;        // what its script makes
    std::vector<const char *> makers;   // the commands that make a product
    std::vector<const char *> commands; // the others, which fill in the last one
};

template <class T>
ParserClass Describe(const char *name, uint32_t constructor, uint32_t destructor, const uint8_t *ourConstructor, const uint8_t *ourDestructor,
                     const ProductClass &product, std::vector<const char *> makers, std::vector<const char *> commands)
{
    return {name,           constructor,      destructor, ourConstructor,    ourDestructor,      T::kPrimaryVTable,
            T::kRootVTable, T::kParserVTable, &product,   std::move(makers), std::move(commands)};
}

const ParserClass kStringIdParser =
    Describe<cTSProductStringIDParser>("cTSProductStringIDParser", 0xc187ad, 0xc18846, &AN_cTSProductStringIDParser_Constructor,
                                       &AN_cTSProductStringIDParser_Destructor, kStringId, {}, {});
const ParserClass kPatternParser = Describe<cTSProductPatternParser>(
    "cTSProductPatternParser", 0xc18a8b, 0xc18b24, &AN_cTSProductPatternParser_Constructor, &AN_cTSProductPatternParser_Destructor, kPattern,
    {"floorPattern", "wallPattern"}, {"material", "surfaceType", "routingCost", "crapScore"});
const ParserClass kPaintParser = Describe<cTSProductTerrainPaintParser>(
    "cTSProductTerrainPaintParser", 0xc0e8f2, 0xc19779, &AN_cTSProductTerrainPaintParser_Constructor,
    &AN_cTSProductTerrainPaintParser_Destructor, kPaint, {"terrainPaint"}, {"brushWidth", "isWildSurfaceType", "terrainTypeSoundSuffix"});
const ParserClass kBrushParser = Describe<cTSProductTerrainSculptBrushParser>(
    "cTSProductTerrainSculptBrushParser", 0xc0e98b, 0xc191b5, &AN_cTSProductTerrainSculptBrushParser_Constructor,
    &AN_cTSProductTerrainSculptBrushParser_Destructor, kBrush, {"sculptBrush"},
    {"profileTextureID", "operationName", "cursorName", "sculptBrushWidth", "sculptBrushStrength"});
const ParserClass *const kParsers[] = {&kStringIdParser, &kPatternParser, &kPaintParser, &kBrushParser};

cTSProductStringIDParser *BuildParser(difftest::Context &ctx, const ParserClass &c, vtpair::Side side)
{
    void *const memory = ::operator new(cTSProductParser::kSize);
    std::memset(memory, 0xc9, cTSProductParser::kSize);
    const Constructor construct =
        side == vtpair::Side::Original ? ctx.Original<Constructor>(c.constructor) : Code<Constructor>(c.ourConstructor);
    if (construct(memory, 1) != memory) ctx.Fail("%s constructor: did not return the object", c.name);
    return static_cast<cTSProductStringIDParser *>(memory);
}

template <class Body> bool Guarded(Log &log, Body body)
{
    try {
        body();
        return true;
    } catch (const nGZCommandParser::cError &error) {
        log.push_back("error " + Quoted(error.GetText()));
        return false;
    }
}

cTSProductStringID *ProductAt(const ParserClass &c, cTSProductParser *parser, int32_t index)
{
    void *out = nullptr;
    parser->GetProductAt(index, cITSProductStringID::kIid, &out);
    cTSProductStringID *const product = ObjectOf(*c.product, cITSProductStringID::kIid, out);
    product->Release(); // the parser keeps it
    return product;
}

void DumpProducts(Log &log, const ParserClass &c, cTSProductParser *parser)
{
    const int32_t count = parser->GetProductCount();
    log.push_back(Format("%d products", count));
    for (int32_t i = 0; i < count; ++i) DumpMembers(log, *c.product, ProductAt(c, parser, i));
}

// ---- constructors and destructors ----

// As the most derived: the tables and the state. As the base part of a bigger object: the tables and vtordisps go where that
// object's virtual base table says, and nothing between the members and them is written.
void CheckConstruct(difftest::Context &ctx, const ParserClass &c)
{
    svcfx::AllocatorScope allocator;
    Log logs[2];
    for (int side = 0; side < 2; ++side) {
        cTSProductStringIDParser *const parser = BuildParser(ctx, c, kSides[side]);
        DumpTables(logs[side], reinterpret_cast<const uint8_t *>(parser), kSides[side], 8, c.primary, {{c.unknown, false}, {c.parser, true}});
        DumpProducts(logs[side], c, parser);
        logs[side].push_back(Format("state %x, initialised %d", vtpair::WordAt(parser, 4), parser->IsInitialised()));
        delete parser;
    }
    CompareLogs(ctx, c.name, 0, logs[0], logs[1]);

    static const int32_t kOffsets[] = {-8, 0x228, 0x240}, kFaceOffsets[] = {-4, -0x1c};
    constexpr size_t kBlock = 0x280, kVirtualPart = 0x14; // a parser ends with its virtual bases
    constexpr size_t kMembers = cTSProductParser::kSize - kVirtualPart;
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
        if (counter.Blocks() != 0) ctx.Fail("%s as a base part, side %d: %lld blocks left", c.name, side, counter.Blocks());
    }
    ::operator delete(block);
    ++ctx.cases;
    if (!vtpair::Same(vtpair::WordAt(bytes[0].data()), vtpair::WordAt(bytes[1].data()))) ctx.Fail("%s as a base part: the table", c.name);
    const size_t at = vtpair::FirstDiffBytes(bytes[0].data() + kMembers, bytes[1].data() + kMembers, kBlock - kMembers);
    if (at != kBlock - kMembers) ctx.Fail("%s as a base part: byte %zx differs", c.name, kMembers + at);
}

// A parser with or without its commands lets its products go and frees all it has. The test keeps a reference to the products to
// see them go: they are the last.
void CheckDestruct(difftest::Context &ctx, const ParserClass &c, bool initialised, bool deleting, uint32_t flags)
{
    Log logs[2];
    for (int time = 0; time < 2; ++time) { // the first time is to have what is allocated only once
        for (int side = 0; side < 2; ++side) {
            Log log;
            cTSProductStringID *products[3];
            difftest::AllocationCounter counter;
            cTSProductStringIDParser *const parser = BuildParser(ctx, c, kSides[side]);
            if (initialised) parser->Initialise(1);
            for (int i = 0; i < 3; ++i) {
                static const char *const kNames[] = {"one", "two", "three"};
                products[i] = Build(ctx, *c.product, kSides[side]);
                products[i]->AddRef();
                products[i]->SetStringId(kNames[i]);
                if (!parser->AddProduct(products[i])) ctx.Fail("%s: a product was refused", c.name);
            }
            void *result = parser;
            bool freed;
            {
                difftest::FreeRecorder frees;
                if (deleting) {
                    result = SlotOf<Deleting>(parser, 0)(parser, flags);
                } else {
                    (side == 0 ? ctx.Original<Destructor>(c.destructor) : Code<Destructor>(c.ourDestructor))(parser);
                }
                frees.Stop();
                freed = frees.Freed(parser);
                difftest::NotCounted ownBookkeeping;
                if (frees.Overflowed()) ctx.Fail("%s destructor, side %d: too many frees to record", c.name, side);
                for (size_t i = 0; i < frees.Count(); ++i) {
                    log.push_back(Format("freed %4zu%s", frees.Size(i), frees.Pointer(i) == parser ? " (the object)" : ""));
                }
                std::sort(log.begin(), log.end());
            }
            if (!freed) ::operator delete(parser);
            uint32_t left = 0;
            for (cTSProductStringID *product : products) left += product->Release();
            counter.Stop();
            log.push_back(Format("returned the object: %d, freed it: %d, %u references left, %lld blocks left", result == parser, freed, left,
                                 counter.Blocks()));
            if (left != 0) ctx.Fail("%s destructor, side %d: %u references to the products left", c.name, side, left);
            if (time == 1 && counter.Blocks() != 0) ctx.Fail("%s destructor, side %d: %lld blocks left", c.name, side, counter.Blocks());
            logs[side].swap(log);
        }
    }
    CompareLogs(ctx, c.name, flags, logs[0], logs[1]);
}

void CheckDestruct(difftest::Context &ctx, const ParserClass &c)
{
    svcfx::AllocatorScope allocator;
    for (bool initialised : {false, true}) {
        CheckDestruct(ctx, c, initialised, false, 0);
        for (uint32_t flags : {0u, 1u, 2u}) CheckDestruct(ctx, c, initialised, true, flags);
    }
}

// ---- products of the same name ----

// A product that answers a name of any case (a product of the class keeps its names in lower case) and logs what it is asked.
class AnyName final : public cTSProductStringID {
public:
    std::string mAnswer;
    int mNumber = 0;

    const char *GetStringId() override
    {
        gCalls.push_back(Format("%d.GetStringId", mNumber));
        return mAnswer.c_str();
    }
    bool QueryInterface(uint32_t iid, void **out) override
    {
        gCalls.push_back(Format("%d.QueryInterface %x, out %s", mNumber, iid, *out ? "not clear" : "clear"));
        return cTSProductStringID::QueryInterface(iid, out);
    }
};
// Logs how the bodies reach the products. No members of its own.
class LoggingIdParser final : public cTSProductStringIDParser {
public:
    int32_t GetProductCount() override
    {
        gCalls.push_back("GetProductCount");
        return cTSProductStringIDParser::GetProductCount();
    }
    bool GetProductAt(int32_t index, uint32_t iid, void **out) override
    {
        gCalls.push_back(Format("GetProductAt %d %x", index, iid));
        return cTSProductStringIDParser::GetProductAt(index, iid, out);
    }
};
static_assert(sizeof(LoggingIdParser) == cTSProductParser::kSize);

const char *RandomName(Rng &rng)
{
    static const char *const kNames[] = {"grass", "Grass", "GRASS", "grass ", "", "gras", "stone", "sTone", "[a]", "{A}", "dirt", "mud", "sand", "clay"};
    return kNames[rng() % 14];
}

void CheckNames(difftest::Context &ctx)
{
    using HasProduct = bool(__thiscall *)(void *, cITSProduct *);
    using HasDuplicates = bool(__thiscall *)(void *);
    svcfx::AllocatorScope allocator;
    constexpr int kMost = 5;
    int answers[2][2] = {};
    for (unsigned seed = 1; seed <= 400 && ctx.failures.empty(); ++seed) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            Rng rng(seed);
            LoggingIdParser parser;
            AnyName *products[kMost + 1];
            for (int i = 0; i <= kMost; ++i) {
                products[i] = new AnyName;
                products[i]->AddRef();
                products[i]->mNumber = i;
                products[i]->mAnswer = Format("%d", i); // none is refused
            }
            const int count = static_cast<int>(rng() % (kMost + 1));
            for (int i = 0; i < count; ++i) parser.AddProduct(products[i]);
            for (AnyName *product : products) product->mAnswer = RandomName(rng);
            gCalls.clear();
            const bool has = side == 0 ? ctx.Original<HasProduct>(0xc189ae)(&parser, products[kMost])
                                       : parser.cTSProductStringIDParser::HasProduct(products[kMost]);
            gCalls.push_back(Format("has %d", has));
            const bool duplicates = side == 0 ? ctx.Original<HasDuplicates>(0xc188c0)(&parser)
                                              : parser.cTSProductStringIDParser::HasDuplicateProducts();
            gCalls.push_back(Format("duplicates %d", duplicates));
            ++answers[0][has];
            ++answers[1][duplicates];
            const bool added = parser.AddProduct(products[kMost]); // through the table
            gCalls.push_back(Format("added %d", added));
            parser.Reset();
            for (AnyName *product : products) gCalls.push_back(Format("%u references", product->Release()));
            logs[side].swap(gCalls);
        }
        CompareLogs(ctx, "the names", seed, logs[0], logs[1]);
    }
    gCalls.clear();
    for (const auto &answer : answers) {
        if (ctx.failures.empty() && (answer[0] < 100 || answer[1] < 100)) ctx.Fail("only %d no and %d yes", answer[0], answer[1]);
    }
}

// ---- scripts ----

// The arguments command `name` takes, or now and then a wrong number of them or a wrong word.
std::string ArgumentsFor(Rng &rng, const std::string &name)
{
    static const char *const kNames[] = {"Floor_Oak", "\"Two Words\"", "\"\"", "CARPET", "a.b-C", "7"};
    static const char *const kNumbers[] = {"0", "1", "0x2f", "4096", "0xABCDEF01", "(3 + 4)", "2.5", "-3", "what"};
    static const char *const kFloats[] = {"0", "1", "0.5", "(1 / 3)", "2.9999", "3.5", "-1", "0.00001", "steep"};
    const unsigned odd = rng() % 16;
    if (odd == 0) return "";
    if (odd == 1) return " one two three";
    if (name == "isWildSurfaceType") return rng() % 4 == 0 ? " yes" : "";
    if (name == "profileTextureID") return std::string(" ") + kNumbers[rng() % 9];
    for (const char *number : {"routingCost", "crapScore", "brushWidth", "sculptBrushWidth", "sculptBrushStrength"}) {
        if (name == number) return std::string(" ") + kFloats[rng() % 9];
    }
    return std::string(" ") + kNames[rng() % 6];
}

struct Coverage {
    int products = 0, duplicates = 0, errors = 0, lines = 0;
};

void RunScript(difftest::Context &ctx, Log &log, const ParserClass &c, vtpair::Side side, unsigned seed, Coverage &coverage)
{
    static const char *const kNewNames[] = {"grass", "Grass", "GRASS", "\"Red Brick\"", "\"red brick\"", "Tile_01", "\"\"", "7", "Mud"};
    Rng rng(seed);
    cTSProductStringIDParser *const parser = BuildParser(ctx, c, side);
    log.push_back(Format("Initialise %d", parser->Initialise(rng() % 2)));
    for (int step = 0; step < 60; ++step) {
        const int32_t before = parser->GetProductCount();
        std::string line;
        if (rng() % 24 == 0) {
            log.push_back("Reset");
            parser->Reset();
            DumpProducts(log, c, parser);
            continue;
        }
        if (before == 0 || rng() % 6 == 0) {
            static const char *const kBadNames[] = {"", " 1 2"};
            line = c.makers[rng() % c.makers.size()] + (rng() % 8 == 0 ? kBadNames[rng() % 2] : std::string(" ") + kNewNames[rng() % 9]);
        } else {
            const std::string name = c.commands[rng() % c.commands.size()];
            line = name + ArgumentsFor(rng, name);
        }
        log.push_back(line);
        ++coverage.lines;
        if (!Guarded(log, [&] { parser->RunLine(line.c_str()); })) {
            ++coverage.errors;
            if (log.back().find("used twice") != std::string::npos) ++coverage.duplicates;
        }
        const int32_t after = parser->GetProductCount();
        if (after > before) {
            ++coverage.products;
            if (side == vtpair::Side::Original) SettleProfileTexture(*c.product, ProductAt(c, parser, after - 1));
        }
        log.push_back(Format("duplicates %d", parser->HasDuplicateProducts()));
        DumpProducts(log, c, parser);
    }
    delete parser;
}

void CheckScripts(difftest::Context &ctx, const ParserClass &c)
{
    svcfx::AllocatorScope allocator;
    Coverage coverage;
    for (unsigned seed = 1; seed <= 150 && ctx.failures.empty(); ++seed) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) RunScript(ctx, logs[side], c, kSides[side], seed, coverage);
        CompareLogs(ctx, c.name, seed, logs[0], logs[1]);
    }
    if (ctx.failures.empty() && (coverage.products < 300 || coverage.errors < 500 || coverage.duplicates < 200)) {
        ctx.Fail("%s: only %d products, %d errors and %d names used twice in %d lines", c.name, coverage.products, coverage.errors,
                 coverage.duplicates, coverage.lines);
    }
}

// A whole script, every command once with an argument that is not a default: each field of the product has what its line says.
void CheckWholeScript(difftest::Context &ctx, const ParserClass &c, std::initializer_list<const char *> lines, const char *lastMembers)
{
    svcfx::AllocatorScope allocator;
    Log logs[2];
    for (int side = 0; side < 2; ++side) {
        cTSProductStringIDParser *const parser = BuildParser(ctx, c, kSides[side]);
        parser->Initialise(0);
        for (const char *line : lines) {
            if (!Guarded(logs[side], [&] { parser->RunLine(line); })) ctx.Fail("%s, side %d: %s", c.name, side, logs[side].back().c_str());
        }
        DumpProducts(logs[side], c, parser);
        if (logs[side].back() != lastMembers) ctx.Fail("%s, side %d: [%s]", c.name, side, logs[side].back().c_str());
        delete parser;
    }
    CompareLogs(ctx, c.name, 0, logs[0], logs[1]);
}

// Every line of a script with all commands, errors among them, frees what it allocates.
void CheckNothingLeaks(difftest::Context &ctx, const ParserClass &c)
{
    svcfx::AllocatorScope allocator;
    std::vector<std::string> lines;
    for (const char *maker : c.makers) {
        for (const char *arguments : {"", " \"a name that is long enough for a block of its own\"", " \"A name that is long enough for a block of its own\"",
                                      " another"}) {
            lines.push_back(maker + std::string(arguments));
        }
    }
    for (const char *command : c.commands) {
        for (const char *arguments : {" 3", " \"a name that is long enough for a block of its own\"", "", " 1 2"}) {
            lines.push_back(command + std::string(arguments));
        }
    }
    for (int side = 0; side < 2; ++side) {
        for (int time = 0; time < 2; ++time) { // the first time is to have what is allocated only once
            difftest::AllocationCounter counter;
            cTSProductStringIDParser *const parser = BuildParser(ctx, c, kSides[side]);
            parser->Initialise(0);
            for (const std::string &line : lines) {
                try {
                    parser->RunLine(line.c_str());
                } catch (const nGZCommandParser::cError &) {
                }
            }
            delete parser;
            counter.Stop();
            ++ctx.cases;
            if (time == 1 && counter.Blocks() != 0) ctx.Fail("%s, side %d: %lld blocks left", c.name, side, counter.Blocks());
        }
    }
}

// ---- the interfaces' tables ----

// Where a slot leads: through the compiler's vtordisp thunk (sub ecx, [ecx - 4]; sub ecx, N; jmp), if there is one, to a body.
struct Lead {
    const uint8_t *body;
    int32_t displacement; // N, -1 without a thunk
};
Lead Follow(const void *code)
{
    const auto *at = static_cast<const uint8_t *>(code);
    if (std::memcmp(at, "\x2b\x49\xfc", 3) != 0) return {at, -1};
    at += 3;
    int32_t displacement = 0;
    if (at[0] == 0x83 && at[1] == 0xe9) {
        displacement = static_cast<int8_t>(at[2]);
        at += 3;
    } else if (at[0] == 0x81 && at[1] == 0xe9) {
        std::memcpy(&displacement, at + 2, 4);
        at += 6;
    }
    int32_t distance = 0;
    if (at[0] == 0xe9) {
        std::memcpy(&distance, at + 1, 4);
        at += 5 + distance;
    } else if (at[0] == 0xeb) {
        at += 2 + static_cast<int8_t>(at[1]);
    }
    return {at, displacement};
}

// Every slot of the two interfaces' tables: the thunk's displacement, and whether it leads to the body cTSProductParser's own table
// leads to. Only Initialise does not, and that of cTSProductStringIDParser does too.
void CheckInterfaceTables(difftest::Context &ctx, const ParserClass &c)
{
    constexpr unsigned kUnknownSlots = 3, kParserSlots = 51, kInitialise = 0;
    constexpr size_t kVirtualBases = 8; // the virtual base table pointer
    Log logs[2];
    for (int side = 0; side < 2; ++side) {
        cTSProductStringIDParser *const parser = BuildParser(ctx, c, kSides[side]);
        cTSProductParser base;
        const auto *const bytes = reinterpret_cast<const uint8_t *>(parser), *const baseBytes = reinterpret_cast<const uint8_t *>(&base);
        const uint32_t baseTables[] = {cTSProductParser::kRootVTable, cTSProductParser::kParserVTable};
        const size_t baseFaces[] = {cTSProductParser::kRootFace, cTSProductParser::kParserFace};
        for (int face = 0; face < 2; ++face) {
            void *const *const table = TableOf(bytes + kVirtualBases + OffsetsAt(bytes, kVirtualBases)[face + 1]);
            void *const *const baseTable =
                side == 0 ? GameAddress<void *const>(baseTables[face]) : TableOf(baseBytes + baseFaces[face]);
            for (unsigned slot = 0; slot < (face == 0 ? kUnknownSlots : kParserSlots); ++slot) {
                const Lead lead = Follow(table[slot]);
                const bool inherited = lead.body == Follow(baseTable[slot]).body;
                logs[side].push_back(Format("face %d slot %u: displacement %d, inherited %d", face, slot, lead.displacement, inherited));
                if (inherited == (face == 1 && slot == kInitialise && &c != &kStringIdParser)) {
                    ctx.Fail("%s, side %d: face %d slot %u, inherited %d", c.name, side, face, slot, inherited);
                }
            }
        }
        delete parser;
    }
    CompareLogs(ctx, c.name, 0, logs[0], logs[1]);
}

// The commands a parser has after Initialise, by their answers in the slots of the command interface, in the order they were
// registered, and that a script may be of any version. A second Initialise registers them again and is true all the same.
void CheckInitialise(difftest::Context &ctx, const ParserClass &c)
{
    constexpr size_t kVersionRange = 0x5c; // cBaseParser's: a flag, then the lowest and the highest
    svcfx::AllocatorScope allocator;
    for (uint8_t caseSensitive : {uint8_t{0}, uint8_t{1}}) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            cTSProductStringIDParser *const parser = BuildParser(ctx, c, kSides[side]);
            Log &log = logs[side];
            for (int time = 0; time < 2; ++time) {
                log.push_back(Format("Initialise %d", parser->Initialise(caseSensitive)));
                const uint32_t count = parser->CommandCount();
                log.push_back(Format("%u commands, case sensitive %d", count, parser->IsCaseSensitive()));
                for (uint32_t i = 0; i < count; ++i) {
                    auto *const command = static_cast<nGZCommandParser::cICommand *>(parser->CommandAt(i));
                    log.push_back(Quoted(command->GetName()) + Quoted(command->GetHelp(0)) + Quoted(command->GetHelp(1)) +
                                  Format(" %d %u", command->ChecksSwitches(), command->GetLevelOffset()));
                }
                log.push_back(Format("versions %d", MembersAt<uint8_t>(parser, kVersionRange)));
            }
            for (const auto *names : {&c.makers, &c.commands}) {
                for (const char *name : *names) {
                    if (!parser->HasCommand(name)) ctx.Fail("%s, side %d: no command %s", c.name, side, name);
                }
            }
            delete parser;
        }
        CompareLogs(ctx, c.name, caseSensitive, logs[0], logs[1]);
    }
}

// Logs what goes through the parser's tables while it is set up and while a script line makes a product, and runs our body.
// No members of its own: Initialise wants the faces where a whole parser of the class has them.
Log *gSteps;
const ProductClass *gStepProduct;
template <class TParser> class LoggingParser : public TParser {
public:
    void RegisterCommand(void *command) override
    {
        gSteps->push_back("register " + Quoted(static_cast<nGZCommandParser::cICommand *>(command)->GetName()));
        TParser::RegisterCommand(command);
    }
    bool AddProduct(cITSProduct *product) override
    {
        gSteps->push_back("add");
        cTSProductStringID *const object = ObjectOf(*gStepProduct, cITSProduct::kIid, product);
        SettleProfileTexture(*gStepProduct, object);
        DumpMembers(*gSteps, *gStepProduct, object);
        return TParser::AddProduct(product);
    }
};

// The commands are registered in order, and a new product has all its line gives it when it is added.
template <class TParser> void CheckSteps(difftest::Context &ctx, const ParserClass &c, uint32_t initialise)
{
    using Initialise = bool(__thiscall *)(void *, uint8_t);
    using Logging = LoggingParser<TParser>;
    static_assert(sizeof(Logging) == sizeof(TParser));
    svcfx::AllocatorScope allocator;
    gStepProduct = c.product;
    Log logs[2];
    for (int side = 0; side < 2; ++side) {
        gSteps = &logs[side];
        Logging parser;
        void *const face = reinterpret_cast<uint8_t *>(&parser) + cTSProductParser::kParserFace;
        logs[side].push_back(Format("%d", side == 0 ? ctx.Original<Initialise>(initialise)(face, 1) : parser.TParser::Initialise(1)));
        for (const char *maker : c.makers) parser.RunLine(Format("%s Name%d", maker, parser.GetProductCount()).c_str());
    }
    CompareLogs(ctx, c.name, 0, logs[0], logs[1]);
}

} // namespace

DIFF_TEST(TSProductNameParsers_InterfaceTables, 0xc18fdb)
{
    svcfx::AllocatorScope allocator;
    for (const ParserClass *c : kParsers) CheckInterfaceTables(ctx, *c);
}

DIFF_TEST(TSProductStringIDParser_Construct, 0xc187ad) { CheckConstruct(ctx, kStringIdParser); }
DIFF_TEST(TSProductPatternParser_Construct, 0xc18a8b) { CheckConstruct(ctx, kPatternParser); }
DIFF_TEST(TSProductTerrainPaintParser_Construct, 0xc0e8f2) { CheckConstruct(ctx, kPaintParser); }
DIFF_TEST(TSProductTerrainSculptBrushParser_Construct, 0xc0e98b) { CheckConstruct(ctx, kBrushParser); }

DIFF_TEST(TSProductStringIDParser_Destruct, 0xc18846) { CheckDestruct(ctx, kStringIdParser); }
DIFF_TEST(TSProductPatternParser_Destruct, 0xc18b24) { CheckDestruct(ctx, kPatternParser); }
DIFF_TEST(TSProductTerrainPaintParser_Destruct, 0xc19779) { CheckDestruct(ctx, kPaintParser); }
DIFF_TEST(TSProductTerrainSculptBrushParser_Destruct, 0xc191b5) { CheckDestruct(ctx, kBrushParser); }

DIFF_TEST(TSProductStringIDParser_HasProduct, 0xc189ae) { CheckNames(ctx); }
DIFF_TEST(TSProductStringIDParser_HasDuplicateProducts, 0xc188c0) { CheckNames(ctx); }

DIFF_TEST(TSProductStringIDParser_Initialise, 0xc187ad) { CheckInitialise(ctx, kStringIdParser); }
DIFF_TEST(TSProductPatternParser_Initialise, 0xc18fdb) { CheckInitialise(ctx, kPatternParser); }
DIFF_TEST(TSProductTerrainPaintParser_Initialise, 0xc19a45) { CheckInitialise(ctx, kPaintParser); }
DIFF_TEST(TSProductTerrainSculptBrushParser_Initialise, 0xc19599) { CheckInitialise(ctx, kBrushParser); }

DIFF_TEST(TSProductPatternParser_Steps, 0xc18fdb) { CheckSteps<cTSProductPatternParser>(ctx, kPatternParser, 0xc18fdb); }
DIFF_TEST(TSProductTerrainPaintParser_Steps, 0xc19a45) { CheckSteps<cTSProductTerrainPaintParser>(ctx, kPaintParser, 0xc19a45); }
DIFF_TEST(TSProductTerrainSculptBrushParser_Steps, 0xc19599)
{
    CheckSteps<cTSProductTerrainSculptBrushParser>(ctx, kBrushParser, 0xc19599);
}

DIFF_TEST(TSProductPatternParser_Scripts, 0xc18c40) { CheckScripts(ctx, kPatternParser); }
DIFF_TEST(TSProductTerrainPaintParser_Scripts, 0xc198ce) { CheckScripts(ctx, kPaintParser); }
DIFF_TEST(TSProductTerrainSculptBrushParser_Scripts, 0xc194a1) { CheckScripts(ctx, kBrushParser); }

DIFF_TEST(TSProductPatternParser_WholeScript, 0xc18eca)
{
    CheckWholeScript(ctx, kPatternParser,
                     {"floorPattern First", "wallPattern Second", "material Mat_A", "surfaceType Hard", "routingCost 2.5", "crapScore 3"},
                     "type 2 cost 40200000 0:\"mat_a\"0:\"hard\"0:\"\"");
}
DIFF_TEST(TSProductTerrainPaintParser_WholeScript, 0xc198ce)
{
    CheckWholeScript(ctx, kPaintParser, {"terrainPaint Mud", "brushWidth 2.5", "isWildSurfaceType", "terrainTypeSoundSuffix _Mud"},
                     "width 40200000 flags 3 0:\"_Mud\"");
}
DIFF_TEST(TSProductTerrainSculptBrushParser_WholeScript, 0xc194a1)
{
    CheckWholeScript(ctx, kBrushParser,
                     {"sculptBrush Hill", "profileTextureID 0x2f", "operationName Raise", "cursorName Up", "sculptBrushWidth 2.5",
                      "sculptBrushStrength 0.5"},
                     "texture 2f width 40200000 strength 3f000000 0:\"Raise\"0:\"Up\"");
}

DIFF_TEST(TSProductNameParsers_NothingLeaks, 0xc18d49)
{
    for (const ParserClass *c : {&kPatternParser, &kPaintParser, &kBrushParser}) CheckNothingLeaks(ctx, *c);
}

// The vtordisp thunks of the game's tables, by class: every interface slot the tests call leads through them.
//   cTSProductTerrainPaintParser
//     0xc10861
//   cTSProductTerrainSculptBrushParser
//     0xc10869
//   cTSProductStringIDParser
//     0xc18124
//   cTSProductPatternParser
//     0xc18fd3
