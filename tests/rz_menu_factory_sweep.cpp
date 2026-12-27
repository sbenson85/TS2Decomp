// The COM factories of the persist, file and script classes the menu makes (src/rz/MenuFactorySweep.cpp), the persist
// context's two face thunks, and the UI service base's constructor. tests/factory_fixture.h says what a factory's run
// compares; the classes' own members have their own tests.
#include "factory_fixture.h"
#include "gz_base_parser_form.h"
#include "fx_slots.h"
#include "gz/cBaseParser.h"
#include "gz/cGZDBSegmentDirectoryFiles.h"
#include "gz/cGZDBSegmentPackedFile.h"
#include "gz/cGZDBSerialRecordAsIGZFile.h"
#include "misc/ClassesRound4.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MenuFactorySweep.h"
#include "rz/cRZFile.h"
#include "rz/cRZRandom.h"
#include "code_patch.h"
#include "simantics/cTSTreeTableEntry.h"
#include "ts/cTSPersistContext.h"
#include "ui/cTSUINotificationService.h"

#include <cstring>

namespace {

using factoryfx::Factory;

// Two of the classes' own tables that no other test relates to the game's.
#pragma comment(linker, "/alternatename:_ts2test_cTSTreeTableEntry_vftable=??_7cTSTreeTableEntry@@6B@")
#pragma comment(linker, "/alternatename:_ts2test_cTSPersistContext_unknown_vftable=??_7cTSPersistContext@@6BcRZUnknown@@@")
extern "C" const uint8_t ts2test_cTSTreeTableEntry_vftable, ts2test_cTSPersistContext_unknown_vftable;
constexpr uint32_t kPersistContextUnknownVTable = 0xda7270;
constexpr vtpair::Entry kPairs[] = {
    {"cTSTreeTableEntry", cTSTreeTableEntry::kOriginalVTable, []() -> const void * { return &ts2test_cTSTreeTableEntry_vftable; }},
    {"cTSPersistContext (cRZUnknown)", kPersistContextUnknownVTable,
     []() -> const void * { return &ts2test_cTSPersistContext_unknown_vftable; }},
};
REGISTER_VT_PAIRS(kPairs);

constexpr uint32_t kUnknown = 1;

const Factory &PersistContext()
{
    static const Factory factory{.label = "cTSPersistContext",
                                 .rva = 0x1fa840,
                                 .ours = []() -> void * { return CreatePersistContext(); },
                                 .size = sizeof(cTSPersistContext),
                                 .face = 0,
                                 .tables = {{0, cTSPersistContext::kVTable}, {4, kPersistContextUnknownVTable}},
                                 .pointers = {0x10, 0x18, 0x1c, 0x20},
                                 .ids = {cTSPersistContext::kIdContext, kUnknown}};
    return factory;
}

// The directory segment's random generator is seeded from the clock: the seeding is stood in for, so that both sides hold
// the same words.
cRZRandom *__fastcall SeedRandom(cRZRandom *self, void *, uint32_t seed)
{
    drawfx::Note("random seed", seed);
    std::memset(static_cast<void *>(self), 0x3c, sizeof(*self));
    return self;
}

} // namespace

DIFF_TEST(cTSTreeTableEntry_Create, 0x432880)
{
    factoryfx::Run(ctx, {.label = "cTSTreeTableEntry",
                         .rva = 0x432880,
                         .ours = []() -> void * { return CreateTreeTableEntry(); },
                         .size = cTSTreeTableEntry::kSize,
                         .face = 0,
                         .tables = {{0, cTSTreeTableEntry::kOriginalVTable}},
                         .pointers = {},
                         .ids = {cTSTreeTableEntry::kInterfaceId, cTSTreeTableEntry::kClassId, cTSTreeTableEntry::kSerializableId, kUnknown}});
}

DIFF_TEST(cGZDBSerialRecordAsIGZFile_Create, 0x9b3100)
{
    factoryfx::Run(ctx, {.label = "cGZDBSerialRecordAsIGZFile",
                         .rva = 0x9b3100,
                         .ours = []() -> void * { return CreateSerialRecordAsFile(); },
                         .size = sizeof(cGZDBSerialRecordAsIGZFile),
                         .face = 0,
                         .tables = {{0, cGZDBSerialRecordAsIGZFile::kVTable}, {4, cGZDBSerialRecordAsIGZFile::kFileVTable}},
                         .pointers = {0xc},
                         .ids = {cGZDBSerialRecordAsIGZFile::kGZIID_cIGZFile, cGZDBSerialRecordAsIGZFile::kGZIID_Self, kUnknown}});
}

DIFF_TEST(cGZDBSegmentPackedFile_Create, 0x9b30d0)
{
    using Segment = cGZDBSegmentPackedFile;
    factoryfx::Run(ctx, {.label = "cGZDBSegmentPackedFile",
                         .rva = 0x9b30d0,
                         .ours = []() -> void * { return CreateSegmentPackedFile(); },
                         .size = sizeof(Segment),
                         .face = 4,
                         .tables = {{0, Segment::kVTable}, {4, Segment::kSubVTable}},
                         .pointers = {0x10, 0x110, 0x184, 0x18c, 0x194},
                         .ids = {Segment::kIdSelf, Segment::kIdSub, Segment::kIdSubUnknown}});
}

DIFF_TEST(cGZDBSegmentDirectoryFiles_Create, 0x9b3090)
{
    using Segment = cGZDBSegmentDirectoryFiles;
    shape::StandIn random(0x1b8bc8, &cRZRandom::Construct, &SeedRandom);
    factoryfx::Run(ctx, {.label = "cGZDBSegmentDirectoryFiles",
                         .rva = 0x9b3090,
                         .ours = []() -> void * { return CreateSegmentDirectoryFiles(); },
                         .size = sizeof(Segment),
                         .face = 0,
                         .tables = {{0, Segment::kVTable}, {4, Segment::kSubVTable}},
                         .pointers = {0x10, 0x20, 0x28, 0x2c, 0x30, 0x84, 0x90, 0x98, 0x9c, 0xa0}, // the lock, maps
                         .ids = {Segment::kIdSelf, cIGZPersistDBSegment::kIID, kUnknown}});
}

DIFF_TEST(cBaseParser_Create, 0xb027e0)
{
    using Parser = nGZCommandParser::cBaseParser;
    factoryfx::Run(ctx, {.label = "cBaseParser",
                         .rva = 0xb027e0,
                         .ours = []() -> void * { return nGZCommandParser::CreateBaseParser(); },
                         .size = sizeof(Parser),
                         .face = 0x1b0,
                         .tables = {{0, Parser::kVTable}, {0x1b0, Parser::kUnknownVTable}, {0x1b8, Parser::kParserVTable}},
                         .pointers = {},
                         .ids = {0x95035f4, kUnknown},
                         .note = [](const void *object) { // its tables and lists by content
                             for (uint8_t byte : parserform::ParserForm(static_cast<const uint8_t *>(object), sizeof(Parser)))
                                 drawfx::Note("parser", byte);
                         }});
}

DIFF_TEST(cRZFile_Create, 0x1c1834)
{
    factoryfx::Run(ctx, {.label = "cRZFile",
                         .rva = 0x1c1834,
                         .ours = []() -> void * { return CreateRZFile(); },
                         .size = sizeof(cRZFile),
                         .face = 0,
                         .tables = {{0, cRZFile::kVTable}},
                         .pointers = {},
                         .ids = {0xe0203645, kUnknown}});
}

DIFF_TEST(cTSPersistContext_Create, 0x1fa840) { factoryfx::Run(ctx, PersistContext()); }

// The cRZUnknown face at +4: slot 0 (0x1fabe8) and the deleting destructor in slot 3 (0x1fa6c9).
DIFF_TEST(cTSPersistContext_FaceThunks, 0x1fabe8)
{
    using QueryFn = bool(__thiscall *)(void *, uint32_t, void **);
    using DeleteFn = void *(__thiscall *)(void *, uint32_t);
    factoryfx::RunThunk<QueryFn>(ctx, PersistContext(), "QueryInterface at +4", 0x1fabe8, 4, 0, 6, false,
                                 [](QueryFn query, void *face, uint32_t seed) {
                                     constexpr uint32_t kIds[] = {cTSPersistContext::kIdContext, kUnknown, 0x7badbeef};
                                     void *out = nullptr;
                                     const bool found = query(face, kIds[seed % 3], &out);
                                     drawfx::Note("answer", {found, drawfx::Ptr(out)});
                                 });
    factoryfx::RunThunk<DeleteFn>(ctx, PersistContext(), "deleting destructor at +4", 0x1fa6c9, 4, 3, 2, true,
                                  [](DeleteFn destroy, void *face, uint32_t) {
                                      void *const object = static_cast<uint8_t *>(face) - 4;
                                      drawfx::Note("returned the object", destroy(face, 1) == object);
                                  });
}

// 0x75f30d: the base's table and a zero count, over whatever the block held; it returns the object.
DIFF_TEST(cTSUIService_Construct, 0x75f30d)
{
    using ConstructFn = void *(__thiscall *)(void *);
    for (uint32_t seed : fuzz::Seeds(20)) {
        std::mt19937 rng(seed);
        uint32_t filled[4];
        for (uint32_t &word : filled) word = uint32_t(rng()) | 1u;
        uint32_t objects[2][4];
        std::memcpy(objects[0], filled, sizeof filled);
        std::memcpy(objects[1], filled, sizeof filled);
        void *const original = ctx.Original<ConstructFn>(0x75f30d)(objects[0]);
        void *const ours = ConstructUIService(objects[1]);
        ++ctx.cases;
        if (original != objects[0] || ours != objects[1]) ctx.Fail("seed %u: the constructor did not return the object", seed);
        if (!vtpair::IsTableOf(objects[0][0], vtpair::Side::Original, cTSUIService::kVTable) ||
            !vtpair::IsTableOf(objects[1][0], vtpair::Side::Ours, cTSUIService::kVTable))
            ctx.Fail("seed %u: the service base's table", seed);
        if (!vtpair::SameBytes(objects[0], objects[1], sizeof filled)) ctx.Fail("seed %u: the service base's words", seed);
    }
}

// 0x6c249b: the service's face at +8; the ids it listens to are in a set of its own.
DIFF_TEST(cTSUINotificationService_Create, 0x6c249b)
{
    factoryfx::Run(ctx, {.label = "cTSUINotificationService",
                         .rva = 0x6c249b,
                         .ours = []() -> void * { return cTSUINotificationService::Create(); },
                         .size = cTSUINotificationService::kSize,
                         .face = cTSUINotificationService::kServiceFaceOffset,
                         .tables = {{0, 0xdec8dc}, {8, 0xdec8fc}, {0xc, 0xdec930}},
                         .pointers = {0x14},
                         .ids = {cITSUINotificationService::kIid, kUnknown}});
}

// 0x57ca80, an out-of-line cRZAutoRefCount<T>::operator=(T *): random runs of assignments of no object, the same one and
// others. The new object is counted before the old one is released, and the same one is left alone.
DIFF_TEST(CountedAssignment_Sequences, 0x57ca80)
{
    using Counted = cRZAutoRefCount<cIGZUnknown>;
    using AssignFn = Counted *(__thiscall *)(Counted *, cIGZUnknown *);
    Counted &(Counted::*const assign)(cIGZUnknown *) = &Counted::operator=;
    static drawfx::Fake things[3];
    uint32_t same = 0, replaced = 0, cleared = 0, taken = 0;
    for (uint32_t seed : fuzz::Seeds(200)) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side(
                [&] {
                    for (uint32_t i = 0; i < 3; ++i) things[i].Reset<fx_slots::cIGZWin>(20 + i); // slots 1 and 2 count
                },
                [&] {
                    std::mt19937 rng(seed);
                    Counted held;
                    for (int step = 0; step < 24; ++step) {
                        const uint32_t pick = rng() % 4;
                        auto *const next = pick == 3 ? nullptr : reinterpret_cast<cIGZUnknown *>(&things[pick]);
                        cIGZUnknown *const before = held.Get();
                        if (next == before) ++same;
                        else ++(!next ? cleared : before ? replaced : taken);
                        Counted *const result =
                            side == 0 ? ctx.Original<AssignFn>(0x57ca80)(&held, next) : &(held.*assign)(next);
                        drawfx::Note("assigned", {result == &held, drawfx::Ptr(held.Get())});
                        if (held.Get() != next) ctx.Fail("seed %u side %d: the pointer was not stored", seed, side);
                    }
                    held.~Counted();
                    ::new (&held) Counted;
                    for (const drawfx::Fake &thing : things) drawfx::Note("references", uint32_t(thing.refs));
                });
            logs[side] = std::move(out.first);
            errors.insert(errors.end(), out.second.begin(), out.second.end());
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "counted assignment", seed, errors)) return;
    }
    fuzz::RequireOccurred(ctx, "the same object again", same);
    fuzz::RequireOccurred(ctx, "another object", replaced);
    fuzz::RequireOccurred(ctx, "no object after one", cleared);
    fuzz::RequireOccurred(ctx, "an object after none", taken);
}
