// Differential tests for the creators of sounds nobody has registered (lane 261225zr, src/audio/cHitSegmentCreators.h):
// cHitSegmentTrackCreator (factory 0xb2a388, vtables 0xe81578, 0xe81590, 0xe815a4) and cHitSegmentDataSourceChannelCreator
// (factory 0xb2a372, vtables 0xe815b8, 0xe815d0, 0xe815e4).
//
// Each side's object comes from its class's factory and is driven through its own three vtables with the same random calls,
// up to the Release that deletes it. The services, what the managers find and what the registry makes are fakes that log,
// with random answers. Compared: the results, the log, every reference count, and the blocks left on the heap.
//
// Narrowed:
// 0xb2a6bd: the object given to SetParser has the parser's interface (the original goes through a null pointer otherwise).
//   HitSegmentCreators_NoParser checks ours alone.
// 0xb2a0f9: a sound that the registry makes has its register set, which both sides use unchecked.
#include "gz_snd_sources_fx.h"

#include "audio/cHitSegmentCreators.h"

namespace {

const vtpair::Entry kPairs[] = {
    {"cHitSegmentTrackCreator +0", cHitSegmentTrackCreator::kVTable, &OwnTable<cHitSegmentTrackCreator, 0>},
    {"cHitSegmentTrackCreator +4", cHitSegmentTrackCreator::kRegistrarVTable, &OwnTable<cHitSegmentTrackCreator, 1>},
    {"cHitSegmentTrackCreator +8", cHitSegmentTrackCreator::kParserVTable, &OwnTable<cHitSegmentTrackCreator, 2>},
    {"cHitSegmentDataSourceChannelCreator +0", cHitSegmentDataSourceChannelCreator::kVTable,
     &OwnTable<cHitSegmentDataSourceChannelCreator, 0>},
    {"cHitSegmentDataSourceChannelCreator +4", cHitSegmentDataSourceChannelCreator::kRegistrarVTable,
     &OwnTable<cHitSegmentDataSourceChannelCreator, 1>},
    {"cHitSegmentDataSourceChannelCreator +8", cHitSegmentDataSourceChannelCreator::kParserVTable,
     &OwnTable<cHitSegmentDataSourceChannelCreator, 2>},
};
REGISTER_VT_PAIRS(kPairs);

struct Sound : Fake {
    Face holder, registers;
};
Object gTrack, gPlayer, gSource, gParser, gResult;
Sound gSound;

uint32_t Give(Face &face, void **out)
{
    ++face.owner->refs;
    *out = &face;
    return Bool(true);
}

uint32_t __fastcall GetResource(Face *, void *, const uint32_t *key, uint32_t iid, void **out, uint32_t flags, uint32_t reserved)
{
    Log({0xa03, key[0], key[1], key[2], key[3], iid, flags, reserved, P(*out)});
    return Roll(4) == 0 ? Give(gTrack.face, out) : Bool(false);
}
Table gManagerTable{S(3, &GetResource)};

template <uint32_t Code> uint32_t __fastcall QueryResult(Face *, void *, uint32_t iid, void **out)
{
    Log({Code, iid});
    return iid % 4 ? Give(gResult.face, out) : Bool(false);
}
uint32_t __fastcall SetPropertySet(Face *, void *, Face *properties)
{
    Log({0xd07, uint32_t(properties == &gTrack.face)});
    return kDirty;
}
uint32_t __fastcall ClearRuntimeRegisters(Face *, void *)
{
    Log({0xd0c});
    return kDirty;
}
Table gPlayerTable{S(0, &QueryResult<0xd00>), S(7, &SetPropertySet), S(12, &ClearRuntimeRegisters)};
uint32_t __fastcall CreateTrackPlayer(Face *, void *, uint32_t iid, void **out)
{
    Log({0xe10, iid, P(*out)});
    const uint32_t roll = Roll(6);
    return roll == 0 ? Bool(false) : roll == 1 ? Bool(true) : Give(gPlayer.face, out); // or none
}
Table gHitManTable{S(16, &CreateTrackPlayer)};

uint32_t __fastcall CreateObject2(Face *, void *, uint32_t low, uint32_t high, uint32_t a, uint32_t b, uint32_t iid, void **out)
{
    Log({0x724, low, high, a, b, iid, P(*out)});
    return Roll(4) ? Give(gSource.face, out) : Bool(false);
}
Table gSoundManagerTable{S(24, &CreateObject2)};
uint32_t __fastcall GetClassObject(Face *, void *, uint32_t classId, uint32_t iid, void **out)
{
    Log({0xc03, classId, iid, P(*out)});
    return Roll(4) ? Give(gSound.holder, out) : Bool(false);
}
Table gRegistryTable{S(3, &GetClassObject)};
uint32_t __fastcall QuerySound(Face *face, void *, uint32_t iid, void **out)
{
    if (iid != 0xfd584467) return QueryResult<0xf00>(face, nullptr, iid, out);
    Log({0xf00, iid, P(*out)});
    return Give(gSound.registers, out);
}
uint32_t __fastcall SetDataSource(Face *, void *, Face *source, uint32_t mode)
{
    Log({0xf03, uint32_t(source == &gSource.face), mode});
    return kDirty;
}
uint32_t __fastcall SetRegister(Face *, void *, uint32_t id, uint32_t value, uint32_t quiet)
{
    Log({0xf13, id, value, quiet & 0xff});
    return kDirty;
}
Table gHolderTable{S(0, &QuerySound), S(3, &SetDataSource)}, gRegistersTable{S(3, &SetRegister)};

uint32_t __fastcall QueryParser(Face *face, void *, uint32_t iid, void **out)
{
    Log({0x7b8c, iid, P(*out)});
    return Give(*face, out);
}
Table gParserTable{S(0, &QueryParser)}, gPlainTable{};

void SetUp()
{
    SetUpServices(nullptr, gSoundManagerTable.slot, gHitManTable.slot, gManagerTable.slot, gRegistryTable.slot);
    const std::pair<Object *, Table *> objects[] = {
        {&gTrack, &gPlainTable}, {&gPlayer, &gPlayerTable}, {&gSource, &gPlainTable}, {&gParser, &gParserTable}, {&gResult, &gPlainTable}};
    for (const auto &[object, table] : objects) object->refs = 100, object->face = {table->slot, object};
    gSound.refs = 100;
    gSound.holder = {gHolderTable.slot, &gSound};
    gSound.registers = {gRegistersTable.slot, &gSound};
}
void LogRefs()
{
    for (const Fake *fake : {static_cast<Fake *>(&gTrack), static_cast<Fake *>(&gPlayer), static_cast<Fake *>(&gSource),
                             static_cast<Fake *>(&gParser), static_cast<Fake *>(&gResult), static_cast<Fake *>(&gSound)})
        Log({uint32_t(fake->refs)});
    LogServiceRefs();
}

// The groups that a creator has registered.
struct GroupNode {
    const GroupNode *next, *previous;
    uint32_t group;
};
struct GroupList {
    const GroupNode *head;
    uint32_t count;
};
void LogGroups(const void *creator, uint32_t offset)
{
    const GroupList &groups = *reinterpret_cast<const GroupList *>(static_cast<const uint8_t *>(creator) + offset);
    Log({groups.count});
    for (const GroupNode *node = groups.head->next; node != groups.head; node = node->next) Log({node->group});
}

template <class Creator> void Run(difftest::Context &ctx, uint32_t factory, uint32_t groupsOffset)
{
    const Services services;
    uint32_t made = 0, failed = 0;
    CompareSides(ctx, 2000, [&](uint32_t) {
        SetUp();
        void *const creator = Make(factory, &Creator::Create);
        void **const faces = static_cast<void **>(creator);
        CallSlot<uint32_t>(creator, 1);
        for (uint32_t i = 0, operations = 3 + Roll(15); i < operations; ++i) {
            const uint32_t operation = Roll(8);
            Log({0xffff0000 | operation});
            for (uint32_t face = 0; face < 3; ++face) {
                static constexpr uint32_t kTables[] = {Creator::kVTable, Creator::kRegistrarVTable, Creator::kParserVTable};
                Log({vtpair::IsTableOf(faces[face], SideNow(), kTables[face])});
            }
            void *const face = &faces[Roll(3)];
            switch (operation) {
            case 0: LogQueries(creator, {1, 0x1b6c8b18, 0x3af9866f, 0x5b8d131c, 0, 0x1b6c8b19}); break;
            case 1: LogQueries(&faces[1 + Roll(2)], {1, 0x1b6c8b18, 0x3af9866f, 0x5b8d131c, 0}); break;
            case 2: Log({CallSlot<uint32_t>(face, 1), CallSlot<uint32_t>(face, 2)}); break;
            case 3: case 4:
                Log({CallSlot<bool>(&faces[1], 3, Roll(100), static_cast<const cIGZString *>(nullptr), 0u, 0u)});
                break;
            case 5: Log({CallSlot<bool>(&faces[2], 3, static_cast<void *>(&gParser.face))}); break;
            default: {
                const uint32_t low = gRng(), high = gRng(), a = gRng(), b = gRng(), iid = gRng();
                void *found = reinterpret_cast<void *>(uintptr_t(0x5e5e));
                const bool ok = CallSlot<bool>(creator, 3, low, high, a, b, iid, &found);
                Log({ok, P(found)});
                (ok ? made : failed) += 1;
                break;
            }
            }
            LogRefs();
            LogGroups(creator, groupsOffset);
        }
        Log({CallSlot<uint32_t>(creator, 2)});
        LogRefs();
    });
    fuzz::RequireOccurred(ctx, "a sound was made", made);
    fuzz::RequireOccurred(ctx, "no sound was made", failed);
}

} // namespace

DIFF_TEST(HitSegmentTrackCreator_Run, 0xb2a388)
{
    // Also reached: 0xb29eb2, 0xb29f9f, 0xb2a02d, 0xb2a14b, 0xb2a5a9, 0xb2a680, 0xb2a694.
    Run<cHitSegmentTrackCreator>(ctx, 0xb2a388, 0x14);
}

DIFF_TEST(HitSegmentDataSourceChannelCreator_Run, 0xb2a372)
{
    // Also reached: 0xb29e3b, 0xb29f2f, 0xb2a00e, 0xb2a06b, 0xb2a5a9, 0xb2a66c, 0xb2a694.
    Run<cHitSegmentDataSourceChannelCreator>(ctx, 0xb2a372, 0x10);
}

// Ours only: an object that isn't a parser leaves the creator without one.
DIFF_TEST(HitSegmentCreators_NoParser, 0xb2a694)
{
    const Services services;
    const auto check = [&](auto *creator) {
        SetUp();
        creator->AddRef();
        const bool set = creator->SetParser(reinterpret_cast<cIGZUnknown *>(&gParser.face));
        const int held = gParser.refs;
        const bool cleared = creator->SetParser(reinterpret_cast<cIGZUnknown *>(&gTrack.face));
        if (!set || !cleared || held != 101 || gParser.refs != 100 || gTrack.refs != 100)
            ctx.Fail("%d %d: the parser had %d references, then %d", set, cleared, held, gParser.refs);
        creator->Release();
        ++ctx.cases;
    };
    SetUp();
    check(cHitSegmentTrackCreator::Create());
    check(cHitSegmentDataSourceChannelCreator::Create());
}
