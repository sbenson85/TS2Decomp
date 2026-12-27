// Differential tests for nTSBusiness::cExpenseReport (src/ts/cTSBusinessExpenseReport.cpp, lane 261226g), each object made by
// the side's own factory and called through its own three vtables:
//   0x50cc80 the factory, 0x50ce10 QueryInterface (thunks 0x50ce5b and 0x50ce63), 0x50cb70 the deleting destructor,
//   0x50cf90 Add (0x50cfab), 0x50cf60 Set (0x50cf7b), 0x50cbb0 Clear (0x50cbe4), the forwarding slots 0x50cdd0, 0x50cb60,
//   0x50cdf0, 0x50cde0 (0x50cdd5, 0x50cb65, 0x50cdf5, 0x50cde5) and 0x50cf40 (0x50cf45, 0x50cf4d), AddRef's thunk 0x50cba4,
//   0x50cfc0 UpdateExtremes, 0x50ce00 IsEmpty, 0x50cd40 GetMetric, 0x50cdb0 GetMinMetric, 0x50cd90 GetMaxMetric, 0x50cc60 and
//   0x50cbf0 Merge, 0x50d000 Write, 0x50ce70 Read, 0x50cd30 GetGZCLSID.
// Narrowed:
//   0x50cf90, 0x50cf60, 0x50cdd0: only the ten categories there are: 0x499a8b and 0x499a78 index the array unchecked.
//   0x50ce70: at most ten categories and three metrics in a file: 0x50cec0 and 0x50cf02 write past the arrays for more.
#include "ts_sim_com_director_fx.h"

#include "ts/cTSBusinessExpenseReport.h"

using namespace simcomfx;

namespace {

using Report = nTSBusiness::cExpenseReport;

const vtpair::Entry kTables[] = {
    {"nTSBusiness::cExpenseReport", Report::kVTable, &TableOf<Report, 0, 0x30>},
    {"nTSBusiness::cExpenseReport (+0x30)", Report::kReportVTable, &TableOf<Report, 0x30, 0x30>},
    {"nTSBusiness::cExpenseReport (+0x34)", Report::kSerialVTable, &TableOf<Report, 0x34, 0x30>},
};
REGISTER_VT_PAIRS(kTables);

constexpr Face kFaces[] = {{0, Report::kVTable}, {0x30, Report::kReportVTable}, {0x34, Report::kSerialVTable}};
constexpr uint32_t kSerializableIid = 0xe4fda3d4;

void *MakeReport(int side) { return Make<Report>(side, 0x50cc80, 0x30); }

void State(Blob &b, int, void *object)
{
    auto *const report = static_cast<Report *>(object);
    b.push_back(report->mRefCount);
    for (const int32_t amount : report->mCategories) b.push_back(uint32_t(amount));
    for (const int32_t value : report->mMin) b.push_back(uint32_t(value));
    for (const int32_t value : report->mMax) b.push_back(uint32_t(value));
}

int32_t Amount(std::mt19937 &rng)
{
    switch (rng() % 8) {
    case 0: return 0;
    case 1: return int32_t(rng());
    default: return int32_t(rng() % 4001) - 2000;
    }
}

} // namespace

DIFF_TEST(BusinessExpenseReport_Create, 0x50cc80)
{
    CompareNew<Report>(ctx, 0x50cc80, 0x30, {kFaces[0], kFaces[1], kFaces[2]}, &State);
}

DIFF_TEST(BusinessExpenseReport_UnknownSlots, 0x50ce10)
{
    sided::UnknownSlots(ctx, {sizeof(Report), 4, {kFaces[0], kFaces[1], kFaces[2]}, {0, 0}, 10,
                              {0, 1, cITSExpenseReport::kIid, Report::kInterfaceId, Report::kInterfaceId + 1, kSerializableIid,
                               kSerializableIid + 1},
                              &MakeReport});
    for (const uint32_t id : {1u, Report::kInterfaceId, kSerializableIid, 0u})
        Compare(ctx, "QueryInterface into null", id, [&](int side, Blob &b) {
            void *const object = MakeReport(side);
            b.push_back(CallSlot<uint8_t>(object, 0, id, static_cast<void **>(nullptr)));
            Destroy(b, object);
        });
}

// Random runs of the slots both report faces have, and of the ones the second adds; a fake report to take over or merge.
DIFF_TEST(BusinessExpenseReport_Runs, 0x50cf90)
{
    uint32_t merged = 0, emptied = 0;
    for (const uint32_t seed : fuzz::Seeds(500)) {
        Compare(ctx, "a run", seed, [&](int side, Blob &b) {
            std::mt19937 rng(seed);
            void *const object = MakeReport(side);
            static int32_t given[16];
            const auto answer = [](Obj *self, uint32_t *args) { return uint32_t(given[(self->value[0] + args[0]) % 16]); };
            for (int step = 0; step < 16; ++step) {
                void *const face = At(object, rng() % 2 ? 0x30 : 0);
                void *const own = At(object, 0x30);
                const uint32_t category = rng() % 10;
                const uint32_t metric = rng() % 8 ? rng() % 4 : rng();
                Obj &other = F(1);
                for (int32_t &amount : given) amount = Amount(rng);
                other.Set(4, "d", 0, answer);
                other.Set(12, "d", 0, answer);
                other.Set(13, "d", 0, answer);
                other.Values("d");
                other.value[0] = rng() % 16;
                b.push_back(CallSlot<uint8_t>(own, 10));
                switch (rng() % 12) {
                case 0:
                case 1:
                case 2: CallSlot<void>(face, 3, category, Amount(rng)); break;
                case 3:
                case 4: CallSlot<void>(face, 5, category, Amount(rng)); break;
                case 5:
                    if (rng() % 3) break;
                    CallSlot<void>(face, 6);
                    if (side == 1) ++emptied;
                    break;
                case 6: b.push_back(CallSlot<void *>(face, 7, &other) == object); break;
                case 7:
                    CallSlot<void>(own, 14, rng() % 4 ? &other : nullptr);
                    if (side == 1) ++merged;
                    break;
                case 8: CallSlot<void>(own, 15, &other); break;
                default: break;
                }
                State(b, side, object);
                b.push_back(CallSlot<uint32_t>(face, 4, category));
                b.push_back(CallSlot<uint32_t>(face, 8));
                b.push_back(CallSlot<uint32_t>(face, 9));
                for (const int slot : {11, 12, 13}) b.push_back(CallSlot<uint32_t>(own, slot, metric));
            }
            Destroy(b, object);
        });
    }
    fuzz::RequireOccurred(ctx, "a merge", merged, 100);
    fuzz::RequireOccurred(ctx, "a report cleared", emptied, 50);
}

// ---- the stream ------------------------------------------------------------------------------------------------------

namespace {

std::vector<uint32_t> gWords; // what the file holds, in the order it is read
size_t gNextWord;
uint32_t gFailFrom; // from this read on, nothing is given

template <class T> uint32_t ReadWord(Obj *, uint32_t *args)
{
    if (gNextWord >= gFailFrom || gNextWord >= gWords.size()) return ++gNextWord, fuzz::DirtyBool(false);
    const T value = static_cast<T>(gWords[gNextWord++]);
    std::memcpy(reinterpret_cast<void *>(uintptr_t(args[0])), &value, sizeof(value));
    return fuzz::DirtyBool(true);
}

template <class T> uint32_t NoteWritten(Obj *, uint32_t *args)
{
    Ev(evNote), Ev(uint32_t(static_cast<T>(args[0]))); // a narrow argument has junk above it
    return fuzz::DirtyBool(true);
}

} // namespace

DIFF_TEST(BusinessExpenseReport_Write, 0x50d000)
{
    for (const uint32_t seed : fuzz::Seeds(100))
        Compare(ctx, "Write", seed, [&](int side, Blob &b) {
            std::mt19937 rng(seed);
            void *const object = MakeReport(side);
            for (uint32_t n = rng() % 12; n > 0; --n) CallSlot<void>(object, 3, uint32_t(rng() % 10), Amount(rng));
            Obj &stream = F(0);
            stream.Set(5, "x", 0, &NoteWritten<uint8_t>); // logged by their low bits
            stream.Set(7, "x", 0, &NoteWritten<uint16_t>);
            stream.Set(8, "d");
            stream.Set(18, "", fuzz::DirtyBool(rng() % 3 == 0));
            b.push_back(CallSlot<uint8_t>(At(object, 0x34), 3, &stream));
            State(b, side, object);
            b.push_back(CallSlot<uint32_t>(At(object, 0x34), 5));
            Destroy(b, object);
        });
}

DIFF_TEST(BusinessExpenseReport_Read, 0x50ce70)
{
    uint32_t whole = 0, cut = 0, failed = 0;
    for (const uint32_t seed : fuzz::Seeds(300))
        Compare(ctx, "Read", seed, [&](int side, Blob &b) {
            std::mt19937 rng(seed);
            void *const object = MakeReport(side);
            AddRange(object, sizeof(Report), kObjectTag);
            for (uint32_t n = rng() % 4; n > 0; --n) CallSlot<void>(object, 3, uint32_t(rng() % 10), Amount(rng));
            const uint32_t categories = rng() % 2 ? 10 : rng() % 11, metrics = rng() % 2 ? 3 : rng() % 4;
            gWords = {uint32_t(rng() % 3), categories};
            for (uint32_t i = 0; i < categories; ++i) gWords.push_back(uint32_t(Amount(rng)));
            gWords.push_back(metrics);
            for (uint32_t i = 0; i < metrics * 2; ++i) gWords.push_back(uint32_t(Amount(rng)));
            gNextWord = 0;
            gFailFrom = rng() % 4 ? 0xffffffff : rng() % uint32_t(gWords.size()); // a file cut short
            Obj &stream = F(0);
            stream.Set(5, "p", 0, &ReadWord<uint8_t>);
            stream.Set(7, "p", 0, &ReadWord<uint16_t>);
            stream.Set(8, "p", 0, &ReadWord<int32_t>);
            const bool error = rng() % 3 == 0;
            stream.Set(18, "", fuzz::DirtyBool(error));
            b.push_back(CallSlot<uint8_t>(At(object, 0x34), 4, &stream));
            State(b, side, object);
            if (side == 1) ++(error ? failed : gFailFrom != 0xffffffff ? cut : whole);
            Destroy(b, object);
        });
    fuzz::RequireOccurred(ctx, "a whole file", whole, 50);
    fuzz::RequireOccurred(ctx, "a file cut short", cut, 20);
    fuzz::RequireOccurred(ctx, "a stream in error", failed, 50);
}
