// Differential tests for the catalogue's products known by a name (src/ts/cTSProductPatternTerrain.h): cTSProductStringID,
// cTSProductPattern, cTSProductTerrainPaint and cTSProductTerrainSculptBrush, and the constructors of their four interfaces. The
// same random calls go through an object's own tables on an object the image built and on ours; every call's answer, all members
// and all tables are compared after it. Only the constructors and the pattern factory are hooked, no slot.
//
// Covered, by table (the slots of cTSProduct too, CallProduct in tests/ts_product_bases.h):
//   primary                        slot 0 0xc1f55f 0xc14e4f 0xc16233 0xc20eae, slot 5 0xc1f5de
//   cIGZUnknown                    QueryInterface 0xc1f6dd 0xc1500c 0xc16367 0xc21018
//   cITSProductStringID            0xc1f7a7 0xc1f801 0xc1f691 0xc1f6cd 0x9e6df0
//   cITSProductPattern             0x9d70f0 0xc15146 0xc15115 0xc151d7 0x33f6c0 0xc151a7 0x9d6c20 0xc14fc6 0xc14fb3 0xc15233
//                                  0xa27ce0 0xc15215
//   cITSProductTerrainPaint        0xc16452 0xc164c4 0x9e1740 0xc16486 0xc16332 0xc164f5 0x9e1780 0xc162f1
//   cITSProductTerrainSculptBrush  0xc21121 0x9ee960 0xc2114d 0xc164c4 0x9e1740 0xa103c0 0xc20fc2 0x9edf30 0xc20fef 0xc1f39c
//                                  0x9e1780 0xa101c0
//
// Not compared:
// - A null text is never given to a setter: each hands it to cRZString unchecked, and what a null does there is cRZString's
//   own. 0xc1f7a7 (0xc1f7b6), 0xc1f801 (0xc1f810), 0xc15115 (0xc15127), 0xc151d7 (0xc151e3), 0xc151a7 (0xc151b3), 0xc164c4
//   (0xc164c9), 0xc2114d (0xc21152); 0xc15146 (0xc1515a), 0xc16452 (0xc16466) and 0xc21121 (0xc21135) go on to the first.
// - 0xc20cd5 leaves a brush's profile texture id as the memory was (0xc20d50 is the base class's constructor, the first member
//   written after it the operation name, 0xc20dd5); ours is 0. The tests check that the original leaves it and give it ours
//   before they compare.
// - The original stores the virtual bases' pure tables first when it is the most derived: 0xc1f3e4 (0xc1f3f4-0xc1f43f), 0xc14c5e
//   (0xc14c70-0xc14cd0), 0xc1607d (0xc1608f-0xc160ef), 0xc20cd5 (0xc20ce5-0xc20d47). The class's own tables overwrite them
//   before anything reads them, so only the finished object is compared.
#include "ts_product_pattern_terrain_fixture.h"

#include <limits>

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
    {"cTSProductStringID", cTSProductStringID::kPrimaryVTable, &OwnVTable<cTSProductStringID, 0>},
    {"cTSProductStringID cIGZUnknown", cTSProductStringID::kRootVTable, &OwnVTable<cTSProductStringID, 0x144>},
    {"cTSProductStringID cITSProduct", cTSProductStringID::kProductVTable, &OwnVTable<cTSProductStringID, 0x14c>},
    {"cTSProductStringID cITSProductStringID", cTSProductStringID::kStringIdVTable, &OwnVTable<cTSProductStringID, 0x158>},
    {"cTSProductPattern", cTSProductPattern::kPrimaryVTable, &OwnVTable<cTSProductPattern, 0>},
    {"cTSProductPattern cIGZUnknown", cTSProductPattern::kRootVTable, &OwnVTable<cTSProductPattern, 0x1ac>},
    {"cTSProductPattern cITSProduct", cTSProductPattern::kProductVTable, &OwnVTable<cTSProductPattern, 0x1b4>},
    {"cTSProductPattern cITSProductStringID", cTSProductPattern::kStringIdVTable, &OwnVTable<cTSProductPattern, 0x1c0>},
    {"cTSProductPattern cITSProductPattern", cTSProductPattern::kOwnVTable, &OwnVTable<cTSProductPattern, 0x1cc>},
    {"cTSProductTerrainPaint", cTSProductTerrainPaint::kPrimaryVTable, &OwnVTable<cTSProductTerrainPaint, 0>},
    {"cTSProductTerrainPaint cIGZUnknown", cTSProductTerrainPaint::kRootVTable, &OwnVTable<cTSProductTerrainPaint, 0x16c>},
    {"cTSProductTerrainPaint cITSProduct", cTSProductTerrainPaint::kProductVTable, &OwnVTable<cTSProductTerrainPaint, 0x174>},
    {"cTSProductTerrainPaint cITSProductStringID", cTSProductTerrainPaint::kStringIdVTable, &OwnVTable<cTSProductTerrainPaint, 0x180>},
    {"cTSProductTerrainPaint cITSProductTerrainPaint", cTSProductTerrainPaint::kOwnVTable, &OwnVTable<cTSProductTerrainPaint, 0x18c>},
    {"cTSProductTerrainSculptBrush", cTSProductTerrainSculptBrush::kPrimaryVTable, &OwnVTable<cTSProductTerrainSculptBrush, 0>},
    {"cTSProductTerrainSculptBrush cIGZUnknown", cTSProductTerrainSculptBrush::kRootVTable,
     &OwnVTable<cTSProductTerrainSculptBrush, 0x190>},
    {"cTSProductTerrainSculptBrush cITSProduct", cTSProductTerrainSculptBrush::kProductVTable,
     &OwnVTable<cTSProductTerrainSculptBrush, 0x198>},
    {"cTSProductTerrainSculptBrush cITSProductStringID", cTSProductTerrainSculptBrush::kStringIdVTable,
     &OwnVTable<cTSProductTerrainSculptBrush, 0x1a4>},
    {"cTSProductTerrainSculptBrush cITSProductTerrainSculptBrush", cTSProductTerrainSculptBrush::kOwnVTable,
     &OwnVTable<cTSProductTerrainSculptBrush, 0x1b0>},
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
        cTSProductStringID *const p = Build(ctx, c, kSides[side]);
        DumpObject(logs[side], c, p, kSides[side]);
        delete p;
    }
    CompareLogs(ctx, c.name, 0, logs[0], logs[1]);

    constexpr size_t kBlock = 0x240;
    int32_t offsets[5] = {-4};
    for (int i = 0; i < 4; ++i) offsets[i + 1] = 0x1c0 + 0x14 * i + (i % 2) * 4;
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
        if (&c == &kBrush) {
            if (vtpair::WordAt(bytes[side].data(), kProfileTexture) != (side == 0 ? 0xb7b7b7b7 : 0)) {
                ctx.Fail("side %d: the profile texture as a base part", side);
            }
            SettleProfileTexture(c, bytes[side].data());
        }
    }
    ++ctx.cases;
    const size_t at = vtpair::FirstDiffBytes(bytes[0].data(), bytes[1].data(), kBlock);
    if (at != kBlock) ctx.Fail("%s as a base part: byte %zx differs", c.name, at);
    if (left[0] != 0 || left[1] != 0) ctx.Fail("%s as a base part: %lld and %lld blocks left", c.name, left[0], left[1]);
}

// ---- destructors ----

// Texts and map entries whose blocks all have sizes of their own, so the order of the frees names the members.
void Fill(const ProductClass &c, cTSProductStringID *p)
{
    std::string text(100, 'x');
    const auto next = [&text]() -> const char * {
        text += std::string(16, 'y');
        return text.c_str();
    };
    p->SetStringId(next());
    p->SetDefaultStringId(next());
    p->SetCatalogText(next(), "a description long enough to be a block of its own", 5);
    p->SetBuildTipText(next());
    p->SetFileName(next());
    p->SetSubsort(next());
    p->SetThumbnailResource(1, 2, 3);
    p->SetVariantCatalogText(7, "another name that is long enough to be a block", next(), 9);
    p->SetVariantBuildTipText(3, next());
    if (&c == &kPattern) {
        auto *const pattern = static_cast<cTSProductPattern *>(p);
        pattern->SetMaterialName(next());
        pattern->SetSurfaceType(next());
        pattern->SetPatternFileName(next());
    } else if (&c == &kPaint) {
        static_cast<cTSProductTerrainPaint *>(p)->SetSoundSuffix(next());
    } else if (&c == &kBrush) {
        auto *const brush = static_cast<cTSProductTerrainSculptBrush *>(p);
        brush->SetOperationName(next());
        brush->SetCursorName(next());
    }
    p->SetKeyText(next());
}

// The destructor itself, or the table's deleting one with `flags`.
void CheckDestruct(difftest::Context &ctx, const ProductClass &c, bool deleting, uint32_t flags)
{
    Log logs[2];
    for (int side = 0; side < 2; ++side) {
        cTSProductStringID *const p = Build(ctx, c, kSides[side]);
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

uint32_t RandomIid(Rng &rng)
{
    static const uint32_t kIids[] = {kUnknownIid,
                                     cITSProduct::kIid,
                                     cITSProductStringID::kIid,
                                     cITSProductPattern::kIid,
                                     cITSProductTerrainPaint::kIid,
                                     cITSProductTerrainSculptBrush::kIid,
                                     cITSProduct32BitGUID::kIid,
                                     0,
                                     0x0ce2cfdc};
    return kIids[rng() % 9];
}

float RandomNumber(Rng &rng)
{
    constexpr float kInfinity = std::numeric_limits<float>::infinity();
    static const float kNumbers[] = {0.0f,  -0.0f, 1.0f,      -2.5f,      0.1f,
                                     1e-40f, 1e30f, kInfinity, -kInfinity, std::numeric_limits<float>::quiet_NaN()};
    return kNumbers[rng() % 10];
}

void CallQueryInterface(Log &log, cTSProductStringID *p, Rng &rng)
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

void CallStringId(Log &log, cITSProductStringID *p, unsigned call, Rng &rng)
{
    const std::string text = RandomText(rng);
    std::string line = Format("name call %u: ", call % 5);
    switch (call % 5) {
    case 0: p->SetStringId(text.c_str()); break;
    case 1: p->SetDefaultStringId(text.c_str()); break;
    case 2: line += Quoted(p->GetStringId()); break;
    case 3: line += Quoted(p->GetDefaultStringId()); break;
    default: line += Format("%d", p->HasDefaultStringId()); break;
    }
    log.push_back(line);
}

void CallPattern(Log &log, cITSProductPattern *pattern, unsigned call, Rng &rng)
{
    const std::string text = RandomText(rng);
    const uint32_t word = RandomWord(rng);
    const float number = RandomNumber(rng);
    std::string line = Format("pattern call %u: ", call % 12);
    switch (call % 12) {
    case 0: pattern->SetPatternType(static_cast<PatternType>(word)); break;
    case 1: pattern->SetPatternName(text.c_str()); break;
    case 2: pattern->SetMaterialName(text.c_str()); break;
    case 3: pattern->SetSurfaceType(text.c_str()); break;
    case 4: pattern->SetRoutingCost(number); break;
    case 5: pattern->SetPatternFileName(text.c_str()); break;
    case 6: line += Format("%x", static_cast<uint32_t>(pattern->GetPatternType())); break;
    case 7: line += Quoted(pattern->GetPatternName()); break;
    case 8: line += Quoted(pattern->GetMaterialName()); break;
    case 9: line += Quoted(pattern->GetSurfaceType()); break;
    case 10: line += Format("%a", pattern->GetRoutingCost()); break;
    default: line += Quoted(pattern->GetPatternFileName()); break;
    }
    log.push_back(line);
}

void CallPaint(Log &log, cITSProductTerrainPaint *paint, unsigned call, Rng &rng)
{
    const std::string text = RandomText(rng);
    const auto bits = static_cast<uint8_t>(1u << rng() % 8 | (rng() % 3 == 0 ? rng() : 0));
    const float number = RandomNumber(rng);
    std::string line = Format("paint call %u: ", call % 8);
    switch (call % 8) {
    case 0: paint->SetName(text.c_str()); break;
    case 1: paint->SetSoundSuffix(text.c_str()); break;
    case 2: paint->SetBrushWidth(number); break;
    case 3: paint->SetFlags(bits); break;
    case 4: line += Quoted(paint->GetName()); break;
    case 5: line += Quoted(paint->GetSoundSuffix()); break;
    case 6: line += Format("%a", paint->GetBrushWidth()); break;
    default: line += Format("%x: %d", bits, paint->TestFlags(bits)); break;
    }
    log.push_back(line);
}

void CallBrush(Log &log, cITSProductTerrainSculptBrush *brush, unsigned call, Rng &rng)
{
    const std::string text = RandomText(rng);
    const uint32_t word = RandomWord(rng);
    const float number = RandomNumber(rng);
    std::string line = Format("brush call %u: ", call % 12);
    switch (call % 12) {
    case 0: brush->SetName(text.c_str()); break;
    case 1: brush->SetProfileTextureId(word); break;
    case 2: brush->SetOperationName(text.c_str()); break;
    case 3: brush->SetCursorName(text.c_str()); break;
    case 4: brush->SetWidth(number); break;
    case 5: brush->SetStrength(number); break;
    case 6: line += Quoted(brush->GetName()); break;
    case 7: line += Format("%x", brush->GetProfileTextureId()); break;
    case 8: line += Quoted(brush->GetOperationName()); break;
    case 9: line += Quoted(brush->GetCursorName()); break;
    case 10: line += Format("%a", brush->GetWidth()); break;
    default: line += Format("%a", brush->GetStrength()); break;
    }
    log.push_back(line);
}

void CallOwn(Log &log, const ProductClass &c, cTSProductStringID *p, unsigned call, Rng &rng)
{
    if (&c == &kStringId) CallStringId(log, p, call, rng);
    if (&c == &kPattern) CallPattern(log, static_cast<cTSProductPattern *>(p), call, rng);
    if (&c == &kPaint) CallPaint(log, static_cast<cTSProductTerrainPaint *>(p), call, rng);
    if (&c == &kBrush) CallBrush(log, static_cast<cTSProductTerrainSculptBrush *>(p), call, rng);
}

// A copy to a new product of the class, through the table: the catalogue entry and the names, not the class's own members.
void CallCopyTo(difftest::Context &ctx, Log &log, const ProductClass &c, cTSProductStringID *p, vtpair::Side side)
{
    cTSProductStringID *const copy = Build(ctx, c, side);
    copy->AddRef();
    p->CopyTo(copy);
    log.push_back("copy");
    DumpObject(log, c, copy, side);
    log.push_back(Format("copy released, %u left", copy->Release()));
}

void RunCalls(difftest::Context &ctx, Log &log, const ProductClass &c, vtpair::Side side, unsigned seed)
{
    cTSProductStringID *const p = Build(ctx, c, side);
    p->AddRef();
    Rng rng(seed);
    for (int i = 0; i < 80; ++i) {
        const unsigned kind = rng() % 16, call = rng();
        if (kind < 9) {
            CallOwn(log, c, p, call, rng);
        } else if (kind < 11) {
            CallQueryInterface(log, p, rng);
        } else if (kind < 13) {
            CallStringId(log, p, call, rng);
        } else if (kind < 15) {
            CallProduct(log, p, call % kProductCalls, rng);
        } else {
            CallCopyTo(ctx, log, c, p, side);
        }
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

// ---- which virtuals the bodies go through, in which order ----

const void *gSource;         // the object under test; the others are targets
void *const *gOut = nullptr; // where QueryInterface leaves its answer, while a test looks at it

// Logs every call and runs our body. No members of its own: the bodies want the faces where a whole object of the class has them.
template <class TBase> class Logging : public TBase {
public:
    void Note(const std::string &call) const { gCalls.push_back((this == gSource ? "source." : "target.") + call); }

    uint32_t AddRef() override
    {
        if (gOut) Note(Format("AddRef, answered %d", *gOut != nullptr));
        return TBase::AddRef();
    }
    void SetKeyText(const char *text) override { Note("SetKeyText " + Quoted(text)); TBase::SetKeyText(text); }
    void SetFileName(const char *name) override { Note("SetFileName " + Quoted(name)); TBase::SetFileName(name); }
    void SetStringId(const char *id) override { Note("SetStringId " + Quoted(id)); TBase::SetStringId(id); }
    void SetDefaultStringId(const char *id) override { Note("SetDefaultStringId " + Quoted(id)); TBase::SetDefaultStringId(id); }
    const char *GetStringId() override { Note("GetStringId"); return TBase::GetStringId(); }
    const char *GetDefaultStringId() override { Note("GetDefaultStringId"); return TBase::GetDefaultStringId(); }
    bool HasDefaultStringId() override { Note("HasDefaultStringId"); return TBase::HasDefaultStringId(); }
};
class LoggingStringId : public Logging<cTSProductStringID> {};
class LoggingPattern : public Logging<cTSProductPattern> {};
class LoggingBrush : public Logging<cTSProductTerrainSculptBrush> {};
class LoggingPaint : public Logging<cTSProductTerrainPaint> {
public:
    bool TestFlags(uint8_t mask) override
    {
        Note(Format("TestFlags %x", mask));
        return cTSProductTerrainPaint::TestFlags(mask);
    }
};
static_assert(sizeof(LoggingStringId) == cTSProductStringID::kSize && sizeof(LoggingPattern) == cTSProductPattern::kSize &&
              sizeof(LoggingPaint) == cTSProductTerrainPaint::kSize && sizeof(LoggingBrush) == cTSProductTerrainSculptBrush::kSize);

using SetText = void(__thiscall *)(void *, const char *);
using GetText = const char *(__thiscall *)(void *);

// One slot of the class's last interface on a logging object, the image's body or ours, for several texts.
template <class TLogging>
void CheckSetter(difftest::Context &ctx, const ProductClass &c, uint32_t rva, void (*set)(TLogging &, const char *))
{
    for (const char *text : {"", "Oak_Floor", "a longer NAME that needs a block of its own", "\xc3\x89t\xc3\xa9 100%s"}) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            TLogging product;
            gSource = &product;
            gCalls.clear();
            if (side == 0) {
                ctx.Original<SetText>(rva)(reinterpret_cast<uint8_t *>(&product) + c.faces.back().offset, text);
            } else {
                set(product, text);
            }
            logs[side].swap(gCalls);
            DumpMembers(logs[side], c, &product);
        }
        gCalls.clear();
        CompareLogs(ctx, c.name, rva, logs[0], logs[1]);
    }
}
template <class TLogging> void CheckGetter(difftest::Context &ctx, const ProductClass &c, uint32_t rva, const char *(*get)(TLogging &))
{
    for (const char *text : {"", "Oak_Floor"}) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            TLogging product;
            product.SetStringId(text);
            gSource = &product;
            gCalls.clear();
            const char *const answer =
                side == 0 ? ctx.Original<GetText>(rva)(reinterpret_cast<uint8_t *>(&product) + c.faces.back().offset) : get(product);
            logs[side].swap(gCalls);
            logs[side].push_back(Quoted(answer));
        }
        gCalls.clear();
        CompareLogs(ctx, c.name, rva, logs[0], logs[1]);
        if (logs[0].size() != 2) ctx.Fail("%s, %x: %zu lines", c.name, rva, logs[0].size());
    }
}

// CopyTo's body, from one logging product to another.
void CheckCopyTo(difftest::Context &ctx)
{
    using Copy = void(__thiscall *)(cTSProductStringID *, cTSProductStringID *);
    tsfake::ManagerFixture manager(ctx);
    tsfake::gAnswerer = AnswerString;
    int withDefault = 0;
    for (unsigned seed = 1; seed <= 100 && ctx.failures.empty(); ++seed) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            manager.Reset(tsfake::Mode::Present);
            LoggingStringId source, target;
            gSource = &source;
            Rng rng(seed);
            Log unused;
            for (int i = 0; i < 6; ++i) CallProduct(unused, &source, rng() % 17, rng);
            for (int i = 0; i < 2; ++i) CallStringId(unused, &source, rng() % 2, rng);
            withDefault += source.HasDefaultStringId();
            gCalls.clear();
            if (side == 0) {
                ctx.Original<Copy>(0xc1f5de)(&source, &target);
            } else {
                source.cTSProductStringID::CopyTo(&target);
            }
            logs[side].swap(gCalls);
            DumpMembers(logs[side], kStringId, &target);
            DumpMembers(logs[side], kStringId, &source);
        }
        gCalls.clear();
        CompareLogs(ctx, "CopyTo", seed, logs[0], logs[1]);
    }
    if (ctx.failures.empty() && (withDefault < 40 || withDefault > 180)) ctx.Fail("CopyTo: %d of 200 with a default name", withDefault);
}

// The answer is written before the reference is added, through the table; an interface that is not the class's own goes on to the
// base class.
template <class TLogging, class TProduct> void CheckQueryInterface(difftest::Context &ctx, const ProductClass &c, uint32_t rva)
{
    using Query = bool(__thiscall *)(void *, uint32_t, void **);
    for (uint32_t iid : {c.faces.back().iid, cITSProductStringID::kIid, cITSProduct::kIid, kUnknownIid, 0x12345678u}) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            TLogging product;
            gSource = &product;
            gCalls.clear();
            void *out = nullptr;
            gOut = &out;
            void *const face = reinterpret_cast<uint8_t *>(&product) + c.faces.front().offset;
            const bool answered = side == 0 ? ctx.Original<Query>(rva)(face, iid, &out) : product.TProduct::QueryInterface(iid, &out);
            const bool toNothing = side == 0 ? ctx.Original<Query>(rva)(face, iid, nullptr) : product.TProduct::QueryInterface(iid, nullptr);
            gOut = nullptr;
            logs[side].swap(gCalls);
            logs[side].push_back(Format("%d at %x, %d", answered,
                                        out ? static_cast<uint8_t *>(out) - reinterpret_cast<uint8_t *>(&product) : -1, toNothing));
        }
        gCalls.clear();
        CompareLogs(ctx, c.name, iid, logs[0], logs[1]);
    }
}

// ---- the interfaces' constructors ----

extern "C" int __cdecl _purecall();

// The tables, every slot _purecall, where the object's virtual base table says; nothing else is written. `slots`: of the
// interface's own table, then of its virtual bases'.
void CheckInterface(difftest::Context &ctx, const char *name, uint32_t constructor, const uint8_t *ourConstructor,
                    const std::vector<int> &slots)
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

DIFF_TEST(TSProductStringID_Construct, 0xc1f3e4) { CheckConstruct(ctx, kStringId); }
DIFF_TEST(TSProductPattern_Construct, 0xc14c5e) { CheckConstruct(ctx, kPattern); }
DIFF_TEST(TSProductTerrainPaint_Construct, 0xc1607d) { CheckConstruct(ctx, kPaint); }
DIFF_TEST(TSProductTerrainSculptBrush_Construct, 0xc20cd5) { CheckConstruct(ctx, kBrush); }

DIFF_TEST(TSProductStringID_Destruct, 0xc1f4ce) { CheckDestruct(ctx, kStringId); }
DIFF_TEST(TSProductPattern_Destruct, 0xc14d90) { CheckDestruct(ctx, kPattern); }
DIFF_TEST(TSProductTerrainPaint_Destruct, 0xc16199) { CheckDestruct(ctx, kPaint); }
DIFF_TEST(TSProductTerrainSculptBrush_Destruct, 0xc20e00) { CheckDestruct(ctx, kBrush); }

DIFF_TEST(TSProductStringID_Calls, 0xc1f691) { CheckCalls(ctx, kStringId); }
DIFF_TEST(TSProductPattern_Calls, 0xc14fb3) { CheckCalls(ctx, kPattern); }
DIFF_TEST(TSProductTerrainPaint_Calls, 0xc162f1) { CheckCalls(ctx, kPaint); }
DIFF_TEST(TSProductTerrainSculptBrush_Calls, 0xc20fef) { CheckCalls(ctx, kBrush); }

DIFF_TEST(TSProductStringID_QueryInterface, 0xc1f6dd)
{
    CheckQueryInterface<LoggingStringId, cTSProductStringID>(ctx, kStringId, 0xc1f6dd);
}
DIFF_TEST(TSProductPattern_QueryInterface, 0xc1500c) { CheckQueryInterface<LoggingPattern, cTSProductPattern>(ctx, kPattern, 0xc1500c); }
DIFF_TEST(TSProductTerrainPaint_QueryInterface, 0xc16367)
{
    CheckQueryInterface<LoggingPaint, cTSProductTerrainPaint>(ctx, kPaint, 0xc16367);
}
DIFF_TEST(TSProductTerrainSculptBrush_QueryInterface, 0xc21018)
{
    CheckQueryInterface<LoggingBrush, cTSProductTerrainSculptBrush>(ctx, kBrush, 0xc21018);
}

DIFF_TEST(TSProductStringID_CopyTo, 0xc1f5de) { CheckCopyTo(ctx); }

DIFF_TEST(TSProductStringID_SetStringId, 0xc1f7a7)
{
    CheckSetter<LoggingStringId>(ctx, kStringId, 0xc1f7a7, [](LoggingStringId &p, const char *text) { p.cTSProductStringID::SetStringId(text); });
}
DIFF_TEST(TSProductStringID_SetDefaultStringId, 0xc1f801)
{
    CheckSetter<LoggingStringId>(ctx, kStringId, 0xc1f801,
                                 [](LoggingStringId &p, const char *text) { p.cTSProductStringID::SetDefaultStringId(text); });
}
DIFF_TEST(TSProductPattern_SetPatternName, 0xc15146)
{
    CheckSetter<LoggingPattern>(ctx, kPattern, 0xc15146, [](LoggingPattern &p, const char *text) { p.cTSProductPattern::SetPatternName(text); });
}
DIFF_TEST(TSProductPattern_SetMaterialName, 0xc15115)
{
    CheckSetter<LoggingPattern>(ctx, kPattern, 0xc15115, [](LoggingPattern &p, const char *text) { p.cTSProductPattern::SetMaterialName(text); });
}
DIFF_TEST(TSProductPattern_GetPatternName, 0xc14fc6)
{
    CheckGetter<LoggingPattern>(ctx, kPattern, 0xc14fc6, [](LoggingPattern &p) { return p.cTSProductPattern::GetPatternName(); });
}
DIFF_TEST(TSProductTerrainPaint_SetName, 0xc16452)
{
    CheckSetter<LoggingPaint>(ctx, kPaint, 0xc16452, [](LoggingPaint &p, const char *text) { p.cTSProductTerrainPaint::SetName(text); });
}
DIFF_TEST(TSProductTerrainPaint_GetName, 0xc16332)
{
    CheckGetter<LoggingPaint>(ctx, kPaint, 0xc16332, [](LoggingPaint &p) { return p.cTSProductTerrainPaint::GetName(); });
}
// Null without the flag, the text with it: the flag is asked for through the table.
DIFF_TEST(TSProductTerrainPaint_GetSoundSuffix, 0xc164f5)
{
    constexpr uint8_t kNone = 0, kAll = 0xff;
    for (uint8_t flags : {kNone, TerrainPaintFlag::kWildSurfaceType, TerrainPaintFlag::kHasSoundSuffix, kAll}) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            LoggingPaint paint;
            paint.SetSoundSuffix("_Grass");
            paint.SetFlags(flags);
            gSource = &paint;
            gCalls.clear();
            const char *const answer = side == 0 ? ctx.Original<GetText>(0xc164f5)(static_cast<cITSProductTerrainPaint *>(&paint))
                                                 : paint.cTSProductTerrainPaint::GetSoundSuffix();
            logs[side].swap(gCalls);
            logs[side].push_back(Quoted(answer));
        }
        gCalls.clear();
        CompareLogs(ctx, "GetSoundSuffix", flags, logs[0], logs[1]);
    }
}
DIFF_TEST(TSProductTerrainSculptBrush_SetName, 0xc21121)
{
    CheckSetter<LoggingBrush>(ctx, kBrush, 0xc21121, [](LoggingBrush &p, const char *text) { p.cTSProductTerrainSculptBrush::SetName(text); });
}
DIFF_TEST(TSProductTerrainSculptBrush_GetName, 0xc20fc2)
{
    CheckGetter<LoggingBrush>(ctx, kBrush, 0xc20fc2, [](LoggingBrush &p) { return p.cTSProductTerrainSculptBrush::GetName(); });
}

// The factory's answer is the cIGZUnknown face of a new pattern without a reference; its last Release frees it.
DIFF_TEST(TSProductPattern_Create, 0xc14f1b)
{
    using Create = cIGZUnknown *(__cdecl *)();
    Log logs[2];
    for (int side = 0; side < 2; ++side) {
        cIGZUnknown *const face = side == 0 ? ctx.Original<Create>(0xc14f1b)() : cTSProductPattern::Create();
        cTSProductStringID *const pattern = ObjectOf(kPattern, kUnknownIid, face);
        DumpObject(logs[side], kPattern, pattern, kSides[side]);
        logs[side].push_back(Format("AddRef %u", face->AddRef()));
        void *out = nullptr;
        logs[side].push_back(Format("a pattern %d", face->QueryInterface(cITSProductPattern::kIid, &out)));
        logs[side].push_back(Format("at %x, %u", static_cast<uint8_t *>(out) - reinterpret_cast<uint8_t *>(pattern), face->Release()));
        difftest::FreeRecorder frees;
        const uint32_t left = face->Release();
        frees.Stop();
        logs[side].push_back(Format("left %u, freed %d", left, frees.Freed(pattern)));
    }
    CompareLogs(ctx, "the factory", 0, logs[0], logs[1]);
}

DIFF_TEST(ITSProductStringID_Construct, 0xc14c37)
{
    CheckInterface(ctx, "cITSProductStringID", 0xc14c37, &AN_cITSProductStringID_Constructor, {5, 3, 35});
}
DIFF_TEST(ITSProductPattern_Construct, 0xc14c02)
{
    CheckInterface(ctx, "cITSProductPattern", 0xc14c02, &AN_cITSProductPattern_Constructor, {12, 3, 35, 5});
}
DIFF_TEST(ITSProductTerrainPaint_Construct, 0xc16048)
{
    CheckInterface(ctx, "cITSProductTerrainPaint", 0xc16048, &AN_cITSProductTerrainPaint_Constructor, {8, 3, 35, 5});
}
DIFF_TEST(ITSProductTerrainSculptBrush_Construct, 0xc20ca0)
{
    CheckInterface(ctx, "cITSProductTerrainSculptBrush", 0xc20ca0, &AN_cITSProductTerrainSculptBrush_Constructor, {12, 3, 35, 5});
}

// The vtordisp thunks of the game's tables, by class: every interface slot the tests call leads through them.
//   cTSProductTerrainPaint
//     0x2741db 0x9e1735 0x9e1769 0xc16255 0xc16265 0xc16270 0xc1627b 0xc16286 0xc16291 0xc1629c 0xc162a7 0xc162b2
//     0xc162bd 0xc162c8 0xc162d3 0xc162de 0xc162e9 0xc162fe 0xc16309 0xc16314 0xc1631f 0xc1632a 0xc16349 0xc16354
//     0xc1635f 0xc163c1 0xc163d1 0xc163dc 0xc163e7 0xc163f2 0xc163fd 0xc16408 0xc16413 0xc1641e 0xc16429 0xc16434
//     0xc1643f 0xc1644a 0xc16468 0xc16473 0xc1647e 0xc16490 0xc1649b 0xc164a6 0xc164b1 0xc164bc 0xc164cc 0xc164d7
//     0xc164e2 0xc164ed 0xc1651f
//   cTSProductPattern
//     0x33f6a9 0x9d6c15 0x9d70dd 0xa27cd3 0xc14e71 0xc14e81 0xc14e8f 0xc14e9d 0xc14eab 0xc14eb9 0xc14ec7 0xc14ed5
//     0xc14ee3 0xc14ef1 0xc14eff 0xc14f0d 0xc14f6b 0xc14f79 0xc14f84 0xc14f8f 0xc14f9d 0xc14fab 0xc14fdd 0xc14feb
//     0xc14ff9 0xc15004 0xc15066 0xc15076 0xc15084 0xc15092 0xc150a0 0xc150ae 0xc150bc 0xc150ca 0xc150d8 0xc150e6
//     0xc150f1 0xc150ff 0xc1510d 0xc1513e 0xc1515c 0xc1516a 0xc15178 0xc15183 0xc15191 0xc151c1 0xc151f1 0xc151ff
//     0xc1521d 0xc1523b
//   cTSProductStringID
//     0x9e6de4 0xc1f581 0xc1f591 0xc1f59c 0xc1f5a7 0xc1f5b2 0xc1f5bd 0xc1f5c8 0xc1f5d3 0xc1f652 0xc1f65d 0xc1f668
//     0xc1f673 0xc1f67e 0xc1f689 0xc1f699 0xc1f6a4 0xc1f6af 0xc1f6ba 0xc1f6c5 0xc1f6d5 0xc1f737 0xc1f747 0xc1f752
//     0xc1f75d 0xc1f768 0xc1f773 0xc1f77e 0xc1f789 0xc1f794 0xc1f79f 0xc1f7cd 0xc1f7d8 0xc1f7e3 0xc1f7ee 0xc1f7f9
//     0xc1f823 0xc1f82e 0xc1f839 0xc1f844 0xc1f84f 0xc1f85a 0xc1f865
//   cTSProductTerrainSculptBrush
//     0x9edf19 0x9ee94a 0xa101b1 0xa103ad 0xc1f394 0xc20ed0 0xc20ee0 0xc20eee 0xc20efc 0xc20f0a 0xc20f26 0xc20f34
//     0xc20f42 0xc20f50 0xc20f5e 0xc20f6c 0xc20f7a 0xc20f88 0xc20f93 0xc20f9e 0xc20fac 0xc20fba 0xc20fd9 0xc20fe7
//     0xc20ff7 0xc21005 0xc21010 0xc21072 0xc21082 0xc21090 0xc2109e 0xc210ac 0xc210ba 0xc210c8 0xc210d6 0xc210e4
//     0xc210f2 0xc210fd 0xc2110b 0xc21119 0xc21137 0xc21145 0xc21155 0xc21163 0xc2116e 0xc2117c 0xc2118a 0xc21198
//     0xc211a6 0xc211b4 0xc211c2
