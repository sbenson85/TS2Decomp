// Differential tests for cTSPerson slice 11b (lane 261221ah, src/ts/cTSPersonSlice11b.cpp): the debug dump of the last
// autonomy search.
//   - 0x54a890 cTSPerson::GetMotiveDebugName
//   - 0x5131e0 cTSPerson::DumpScoredInteraction
//   - 0x5144a0 cTSPersonITS::DumpScoredInteractions (cITSPerson slot 24)
//
// Both sides read the same person (a zeroed block with fake vtables and real record vectors; the dump changes nothing in
// it, which is checked). 0x5131e0 writes to a stream that records every slot call with its value, interleaved with the
// calls on the object, its table, tree owner and person face. 0x5144a0 writes a real file in the sandbox on each side,
// 0x5131e0 and 0x54a890 running for real below it; compared are the file's bytes, the ordered calls, both strings of the
// debug stream as the object dump sees them, the shell call (and that the file is closed by then) and the heap blocks.
//
// Stand-ins on both sides: DumpObjectDetails, DumpLotObjects (tests/ts_object_slice13b.cpp) and ShellExecuteA. The two
// cRZString tables the original reads (0x1014578, 0x1014858) are filled by our verified static initialisers, since the
// harness maps the image without running its own.
//
// Narrowing (docs/verification.md): the index is inside both vectors and a motive advertisement's personality type is
// 0..22 (both unchecked in the original); no NaN motives or scores; GetTreeOwner() is not null when the table has the entry.
#define _CRT_SECURE_NO_WARNINGS
#define NOMINMAX
#include "code_patch.h"
#include "difftest.h"
#include "ts_person_ours.h"
#include "shape.h"

#include "app/StaticInit.h"
#include "gz/cIGZOStream.h"
#include "gz/cIGZString.h"
#include "hook/hooks.h"
#include "ifaces/GscObjectTableStub.h"
#include "ifaces/cITSGlobalsStub.h"
#include "ifaces/cITSMotivesStub.h"
#include "ifaces/cITSPersonStub.h"
#include "ifaces/cTSObjectStub.h"
#include "ifaces/cTSSimulatorStub.h"
#include "rz/cDebugStream.h"
#include "ts/cTSPerson.h"

#include <windows.h>
#include <shellapi.h>

#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

// ---- the log ----

std::vector<std::string> gLog;

void Log(const char *fmt, ...)
{
    difftest::NotCounted notCounted;
    char buffer[2048];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);
    gLog.emplace_back(buffer);
}

[[noreturn]] void Fatal(const char *iface, const char *slot)
{
    std::fprintf(stderr, "UNASKED SLOT: %s::%s\n", iface, slot);
    std::fflush(stderr);
    std::abort();
}

std::string FirstDifference(const std::vector<std::string> &a, const std::vector<std::string> &b)
{
    size_t i = 0;
    while (i < a.size() && i < b.size() && a[i] == b[i]) ++i;
    return "call " + std::to_string(i) + " of " + std::to_string(a.size()) + "/" + std::to_string(b.size()) + ": '" +
           (i < a.size() ? a[i] : "-") + "' vs '" + (i < b.size() ? b[i] : "-") + "'";
}

uint32_t Pick(std::mt19937 &rng, uint32_t n) { return (rng() >> 8) % n; }

// ---- what the fakes answer; the same for both sides of a case ----

struct Answers {
    bool cheats = true;
    bool human = true;
    bool hasObject = true, hasTable = true, hasEntry = true;
    uint32_t treeId = 0;    // with junk above the word
    std::string treeName;   // empty: the behaviour leaves the name alone
    std::string objectName, personName;
    uint16_t personId = 0;
    int32_t ticks = 0;
    float motives[3][16] = {};
    uint32_t debuggerAnswer = 0; // al is the answer
};
Answers gAnswers;

// A vtable whose slots end the program unless a test sets them.
void __fastcall UnsetSlot(void *, void *) { Fatal("raw table", "unset"); }
struct RawFace {
    void **table = slots;
    void *slots[96];
    RawFace() { std::fill(std::begin(slots), std::end(slots), reinterpret_cast<void *>(&UnsetSlot)); }
};
RawFace gTreeTable, gEntry, gBehavior, gDebugger;

void *__fastcall TableFindEntryByIndex(void *, void *, uint32_t index)
{
    Log("table.FindEntryByIndex(%08x)", index);
    return gAnswers.hasEntry ? &gEntry : nullptr;
}
uint32_t __fastcall EntryGetActionTreeId(void *, void *)
{
    Log("entry.GetActionTreeId");
    return gAnswers.treeId;
}
void __fastcall BehaviorGetTreeName(void *, void *, uint32_t treeId, cIGZString *out)
{
    Log("behavior.GetTreeName(%08x, '%s')", treeId, out->ToChar());
    if (!gAnswers.treeName.empty()) out->FromChar(gAnswers.treeName.c_str());
}
uint32_t __fastcall DebuggerSuppressesReports(void *, void *)
{
    Log("debugger.SuppressesReports");
    return gAnswers.debuggerAnswer;
}

struct StackObject : ifaces::cTSObjectStub<StackObject> {
    [[noreturn]] void Unasked(const char *i, const char *s) const { Fatal(i, s); }
    ifaces::InteractionTable *GetInteractionTable(uint32_t flag) override
    {
        Log("object.GetInteractionTable(%u)", flag & 0xff);
        return gAnswers.hasTable ? reinterpret_cast<ifaces::InteractionTable *>(&gTreeTable) : nullptr;
    }
    ifaces::TreeOwner *GetTreeOwner() override
    {
        Log("object.GetTreeOwner");
        return reinterpret_cast<ifaces::TreeOwner *>(&gBehavior);
    }
    const char *GetName() override
    {
        Log("object.GetName");
        return gAnswers.objectName.c_str();
    }
};

// The person's primary face: its table goes into the person's block, so it uses no member.
struct PersonObject : ifaces::cTSObjectStub<PersonObject> {
    [[noreturn]] void Unasked(const char *i, const char *s) const { Fatal(i, s); }
    uint16_t GetObjectId() override
    {
        Log("person.GetObjectId");
        return gAnswers.personId;
    }
    const char *GetName() override
    {
        Log("person.GetName");
        return gAnswers.personName.c_str();
    }
};

StackObject gStackObject;
PersonObject gPersonObject;

struct PersonFace : ifaces::cITSPersonStub<PersonFace> {
    [[noreturn]] void Unasked(const char *i, const char *s) const { Fatal(i, s); }
    uint8_t IsHuman() override
    {
        Log("face.IsHuman");
        return gAnswers.human;
    }
    ifaces::cTSObject *GetSimObject() override
    {
        Log("face.GetSimObject");
        return &gStackObject;
    }
    float GetMotive(uint32_t motive) override
    {
        Log("face.GetMotive(%u)", motive);
        return gAnswers.motives[2][motive];
    }
};
template <int Which> struct SnapshotFace : ifaces::cITSMotivesStub<SnapshotFace<Which>> {
    [[noreturn]] void Unasked(const char *i, const char *s) const { Fatal(i, s); }
    float GetMotive(uint32_t motive) override
    {
        Log("snapshot%d.GetMotive(%u)", Which, motive);
        return gAnswers.motives[Which][motive];
    }
};
PersonFace gPersonFace;
SnapshotFace<0> gSnapshotA;
SnapshotFace<1> gSnapshotB;

struct Simulator : ifaces::cTSSimulatorStub<Simulator> {
    [[noreturn]] void Unasked(const char *i, const char *s) const { Fatal(i, s); }
    int32_t GetSimulationTicks() override
    {
        Log("simulator.GetSimulationTicks");
        return gAnswers.ticks;
    }
} gSimulator;

struct ObjectTable : ifaces::GscObjectTableStub<ObjectTable> {
    [[noreturn]] void Unasked(const char *i, const char *s) const { Fatal(i, s); }
    void *FindObject(int32_t id) override
    {
        Log("objects.FindObject(%d)", id);
        return gAnswers.hasObject ? static_cast<ifaces::cTSObject *>(&gStackObject) : nullptr;
    }
} gObjectTable;

struct Globals : ifaces::cITSGlobalsStub<Globals> {
    [[noreturn]] void Unasked(const char *i, const char *s) const { Fatal(i, s); }
    void *GetSimulator() override
    {
        Log("globals.GetSimulator");
        return static_cast<ifaces::cTSSimulator *>(&gSimulator);
    }
    ifaces::GscObjectTable *GetObjectTable() override
    {
        Log("globals.GetObjectTable");
        return &gObjectTable;
    }
    bool TestingCheatsEnabled() override
    {
        Log("globals.TestingCheatsEnabled");
        return gAnswers.cheats;
    }
} gGlobals;

// Records every call; a slot the dump has no business with ends the program.
class RecordingStream : public cIGZOStream {
public:
    bool QueryInterface(uint32_t, void **) override { Fatal("stream", "QueryInterface"); }
    uint32_t AddRef() override { Fatal("stream", "AddRef"); }
    uint32_t Release() override { Fatal("stream", "Release"); }
    uint32_t Flush() override { Fatal("stream", "Flush"); }
    uint32_t SetSint8(int8_t) override { Fatal("stream", "SetSint8"); }
    uint32_t SetUint8(uint8_t) override { Fatal("stream", "SetUint8"); }
    uint32_t SetSint16(int16_t v) override { return Log("i16 %d", v), 1; }
    uint32_t SetUint16(uint16_t) override { Fatal("stream", "SetUint16"); }
    uint32_t SetSint32(int32_t v) override { return Log("i32 %d", v), 1; }
    uint32_t SetUint32(uint32_t) override { Fatal("stream", "SetUint32"); }
    uint32_t SetSint64(int64_t) override { Fatal("stream", "SetSint64"); }
    uint32_t SetUint64(uint64_t) override { Fatal("stream", "SetUint64"); }
    uint32_t SetFloat32(float v) override
    {
        uint32_t bits;
        std::memcpy(&bits, &v, sizeof(bits));
        return Log("f32 %08x", bits), 1;
    }
    uint32_t SetFloat64(double) override { Fatal("stream", "SetFloat64"); }
    uint8_t SetRZCharStr(const char *text) override { return Log("char '%s'", text), uint8_t{1}; }
    uint32_t SetGZStr(const cIGZString *text) override { return Log("string '%s'", text->ToChar()), 1; }
    uint32_t SetGZSerializable(cIGZSerializable *) override { Fatal("stream", "SetGZSerializable"); }
    uint32_t SetVoid(const void *, uint32_t) override { Fatal("stream", "SetVoid"); }
    uint32_t GetError() override { Fatal("stream", "GetError"); }
    void *SetOwner(cIGZVariant *) override { Fatal("stream", "SetOwner"); }
    cIGZVariant *GetOwner() override { Fatal("stream", "GetOwner"); }
    bool SetByteOrder(uint32_t) override { Fatal("stream", "SetByteOrder"); }
    bool Reset() override { Fatal("stream", "Reset"); }
};

// ---- the person ----

constexpr size_t kContextOffset = 0x40; // the primary's mTreeSim.mContext

struct TestPerson {
    alignas(16) uint8_t block[sizeof(cTSPerson)] = {};

    TestPerson()
    {
        CopyTable(0, static_cast<ifaces::cTSObject *>(&gPersonObject));
        CopyTable(offsetof(cTSPerson, mITS), static_cast<ifaces::cITSPerson *>(&gPersonFace));
        CopyTable(offsetof(cTSPerson, mITS) + offsetof(cTSPersonITS, mSnapshotA), static_cast<ifaces::cITSMotives *>(&gSnapshotA));
        CopyTable(offsetof(cTSPerson, mITS) + offsetof(cTSPersonITS, mSnapshotB), static_cast<ifaces::cITSMotives *>(&gSnapshotB));
        ifaces::cITSGlobals *const globals = &gGlobals;
        std::memcpy(block + kContextOffset, &globals, sizeof(globals));
        ::new (&Face().mCandidates) std::vector<ActionRecord>();
        ::new (&Face().mCandidateScores) std::vector<ScoreRecord>();
        ::new (&Face().mRejected) std::vector<ActionRecord>();
        ::new (&Face().mRejectedScores) std::vector<ScoreRecord>();
    }
    ~TestPerson()
    {
        Face().mRejectedScores.~vector();
        Face().mRejected.~vector();
        Face().mCandidateScores.~vector();
        Face().mCandidates.~vector();
    }
    TestPerson(const TestPerson &) = delete;
    TestPerson &operator=(const TestPerson &) = delete;

    cTSPersonITS &Face() { return reinterpret_cast<OurPerson *>(block)->mITS; }
    std::vector<uint8_t> Bytes() const { return {block, block + sizeof(block)}; }

private:
    void CopyTable(size_t offset, const void *fake) { std::memcpy(block + offset, fake, sizeof(void *)); }
};

float PickScore(std::mt19937 &rng)
{
    static constexpr float kScores[] = {0.0f, -0.0f, -1.0f, 1.0f, 0.1f, 1e-7f, 123456.789f, -3.25f, 1e20f};
    if (Pick(rng, 3) == 0) return kScores[Pick(rng, std::size(kScores))];
    return static_cast<float>(static_cast<int32_t>(rng())) / 65536.0f;
}

std::string PickText(std::mt19937 &rng, uint32_t longest)
{
    std::string text;
    for (uint32_t n = Pick(rng, longest + 1); n > 0; --n) text += static_cast<char>('a' + Pick(rng, 26));
    return text;
}

int16_t PickWord(std::mt19937 &rng)
{
    static constexpr int16_t kWords[] = {0, 1, -1, 32767, -32768, 100, -100, 256};
    return Pick(rng, 2) ? kWords[Pick(rng, std::size(kWords))] : static_cast<int16_t>(rng());
}

void AddAction(std::mt19937 &rng, std::vector<ActionRecord> &actions)
{
    ActionRecord &action = actions.emplace_back();
    action.mStackObjectId = static_cast<uint16_t>(PickWord(rng));
    action.mEntryIndex = static_cast<uint16_t>(PickWord(rng));
    action.mScore = PickScore(rng);
    for (uint16_t &argument : action.mArguments) argument = static_cast<uint16_t>(PickWord(rng));
    action.mMotiveScore = PickScore(rng);
    action.mDistanceScale = PickScore(rng);
    action.mDistance = PickScore(rng);
    action.mName.mString.mString = PickText(rng, 24);
    action.mChecked = static_cast<uint8_t>(Pick(rng, 3)); // any nonzero byte is a yes
}

void AddScore(std::mt19937 &rng, std::vector<ScoreRecord> &scores)
{
    ScoreRecord &score = scores.emplace_back();
    score.mScore = PickScore(rng);
    score.mFlags = rng() & (Pick(rng, 2) ? 0xffffffffu : 0x1bu); // the failure reasons each alone, both and neither
    score.mObjectBonus = PickScore(rng);
    score.mInteractionFactor = PickScore(rng);
    score.mInput = rng() & (Pick(rng, 4) ? 0xffffffffu : 0u);
    score.mObjectCategory = static_cast<int32_t>(rng());
    score.mProximityFactor = PickScore(rng);
    for (uint32_t &value : score.mSkillValues) value = rng();
    switch (Pick(rng, 5)) {
    case 0: score.mSkillValues[2] = 0xffffffffu; break;           // no relationship
    case 1: score.mSkillValues[2] = 0; break;                     // one without any bit
    case 2: score.mSkillValues[2] = rng() & 0xffffff00u; break;   // only bits without a name
    case 3: score.mSkillValues[2] = 1u << Pick(rng, 8); break;
    default: break;
    }
    if (Pick(rng, 5)) score.mSkillValues[3] = Pick(rng, 13); // around the end of the names
    for (uint32_t n = Pick(rng, 4) ? Pick(rng, 19) : 16; n > 0; --n) {
        TreeTableAd &ad = score.mTableAds.emplace_back();
        ad.mFirst = static_cast<int16_t>(Pick(rng, 23));
        ad.mSecond = PickWord(rng);
        ad.mThird = PickWord(rng);
    }
    for (uint32_t n = Pick(rng, 4) ? Pick(rng, 19) : 16; n > 0; --n) {
        std::vector<TraitAdValue> &traits = score.mTraitAds.emplace_back();
        for (uint32_t t = Pick(rng, 2) ? Pick(rng, 7) : 5; t > 0; --t) {
            TraitAdValue &value = traits.emplace_back();
            value.mFirst = PickWord(rng);
            value.mSecond = PickWord(rng);
            value.mThird = PickWord(rng);
        }
    }
}

void FillPerson(std::mt19937 &rng, TestPerson &person, uint32_t candidates, uint32_t rejected)
{
    cTSPersonITS &face = person.Face();
    for (uint32_t i = 0; i < candidates; ++i) AddAction(rng, face.mCandidates), AddScore(rng, face.mCandidateScores);
    for (uint32_t i = 0; i < rejected; ++i) AddAction(rng, face.mRejected), AddScore(rng, face.mRejectedScores);
    face.mSearchTick = static_cast<int32_t>(rng());
    face.mSearchTime = PickScore(rng);
    face.mHasChoice = static_cast<uint8_t>(Pick(rng, 3));
    face.mChosenInput = static_cast<int32_t>(rng());
    face.mLifeStageAtSearch = static_cast<int32_t>(rng());
}

void FillAnswers(std::mt19937 &rng)
{
    gAnswers = Answers{};
    gAnswers.human = Pick(rng, 2) != 0;
    gAnswers.hasObject = Pick(rng, 6) != 0;
    gAnswers.hasTable = Pick(rng, 6) != 0;
    gAnswers.hasEntry = Pick(rng, 6) != 0;
    gAnswers.treeId = rng() | 0x80000000u;
    gAnswers.treeName = PickText(rng, 24);
    gAnswers.objectName = PickText(rng, 24);
    gAnswers.personId = static_cast<uint16_t>(PickWord(rng));
    gAnswers.ticks = static_cast<int32_t>(rng());
    for (auto &set : gAnswers.motives)
        for (float &value : set) value = PickScore(rng);
}

// The two cRZString tables 0x5131e0 reads, as the game's start-up leaves them; the file's bytes are put back after.
int __cdecl IgnoreAtExit(void(__cdecl *)()) { return 0; }
class NameTables {
public:
    explicit NameTables(difftest::Context &ctx)
    {
        const staticinit::RegisterAtExit bound = staticinit::BoundAtExit();
        staticinit::BindAtExit(&IgnoreAtExit);
        size_t count = 0;
        const staticinit::RZStringStatic *const statics = staticinit::RZStringStatics(&count);
        for (size_t i = 0; i < count; ++i) {
            if (statics[i].storage != 0x1014578 && statics[i].storage != 0x1014858) continue;
            uint8_t *const at = ctx.image.At<uint8_t>(statics[i].storage);
            mSaved.push_back({at, std::vector<uint8_t>(at, at + statics[i].count * statics[i].stride)});
            staticinit::InitRZString(&statics[i]);
        }
        staticinit::BindAtExit(bound);
        if (mSaved.size() != 2) ctx.Fail("%zu of the 2 name tables have an initialiser", mSaved.size());
    }
    ~NameTables()
    {
        for (const Saved &s : mSaved) std::memcpy(s.at, s.bytes.data(), s.bytes.size());
    }
    NameTables(const NameTables &) = delete;
    NameTables &operator=(const NameTables &) = delete;

private:
    struct Saved {
        uint8_t *at;
        std::vector<uint8_t> bytes;
    };
    std::vector<Saved> mSaved;
};

void SetUpFakes()
{
    gTreeTable.slots[13] = reinterpret_cast<void *>(&TableFindEntryByIndex);
    gEntry.slots[76] = reinterpret_cast<void *>(&EntryGetActionTreeId);
    gBehavior.slots[34] = reinterpret_cast<void *>(&BehaviorGetTreeName);
    gDebugger.slots[5] = reinterpret_cast<void *>(&DebuggerSuppressesReports);
}

// ---- 0x5144a0's surroundings ----

// The original's stdio and locale state: see tests/rz_file_streams.cpp.
constexpr uint32_t kStreamTableCell = 0x10dfcb4;
constexpr uint32_t kInitializeStdio = 0x838d0d;
constexpr uint32_t kInitLocks = 0x821884;
constexpr uint32_t kInitLocksCount = 0x104f49c;
constexpr uint32_t kClassicLocale = 0x10df6cc;

struct OriginalStdio {
    uint8_t *locale;
    uint8_t saved[8];
    explicit OriginalStdio(difftest::Context &ctx) : locale(ctx.image.At<uint8_t>(kClassicLocale))
    {
        std::memcpy(saved, locale, sizeof(saved));
        if (*ctx.image.At<int32_t>(kInitLocksCount) == -1) {
            uint32_t dummy = 0;
            ctx.Original<void *(__thiscall *)(void *)>(kInitLocks)(&dummy);
        }
        if (!*ctx.image.At<void *>(kStreamTableCell)) ctx.Original<int(__cdecl *)()>(kInitializeStdio)();
    }
    ~OriginalStdio() { std::memcpy(locale, saved, sizeof(saved)); }
};

template <class T> struct SavedCell {
    T *cell;
    T saved;
    DWORD protection = 0;
    SavedCell(difftest::Context &ctx, uint32_t rva) : cell(ctx.image.At<T>(rva)), saved(*cell)
    {
        VirtualProtect(cell, sizeof(T), PAGE_READWRITE, &protection);
    }
    ~SavedCell()
    {
        *cell = saved;
        VirtualProtect(cell, sizeof(T), protection, &protection);
    }
};

void __cdecl StandDumpObjectDetails(ifaces::cTSObject *object, cIGZOStream *stream)
{
    const auto *const debugStream = reinterpret_cast<const cDebugStream *>(stream);
    Log("DumpObjectDetails(%d) line '%s' title '%s'", object == &gStackObject, debugStream->mLine.mString.c_str(),
        debugStream->mUnused.mString.c_str());
    stream->SetRZCharStr("<object details>");
}
void __cdecl StandDumpLotObjects(cIGZOStream *stream, bool verbose)
{
    Log("DumpLotObjects(%d)", verbose);
    stream->SetRZCharStr("<lot objects>");
}
HINSTANCE __stdcall StandShellExecuteA(HWND window, LPCSTR verb, LPCSTR file, LPCSTR parameters, LPCSTR directory, INT show)
{
    difftest::NotCounted notCounted;
    // The path between its quotes can be opened with no sharing once the dump has closed it.
    std::string path = file;
    path = path.size() >= 2 ? path.substr(1, path.size() - 2) : "";
    const HANDLE handle = CreateFileA(path.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    Log("ShellExecuteA(%d, %s, %s, %d, %d, %d) closed %d", window != nullptr, verb, file, parameters != nullptr,
        directory != nullptr, show, handle != INVALID_HANDLE_VALUE);
    if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle);
    return reinterpret_cast<HINSTANCE>(33);
}

std::string Narrow(const std::wstring &wide)
{
    std::string text;
    for (const wchar_t c : wide) text += static_cast<char>(c);
    return text;
}

std::string ReadAndDelete(const std::string &path)
{
    std::string bytes = "<no file>";
    if (FILE *const file = std::fopen(path.c_str(), "rb")) {
        bytes.clear();
        char buffer[4096];
        while (const size_t n = std::fread(buffer, 1, sizeof(buffer), file)) bytes.append(buffer, n);
        std::fclose(file);
        std::remove(path.c_str());
    }
    return bytes;
}

} // namespace

DIFF_TEST(TSPerson11b_GetMotiveDebugName, 0x54a890)
{
    const auto original = ctx.Original<const char *(__cdecl *)(uint32_t)>(0x54a890);
    static constexpr uint32_t kMore[] = {0x80000000u, 0xffffffffu, 0x7fffffffu, 0x100u, 0x10000u};
    for (uint32_t i = 0; i < 40 + std::size(kMore); ++i) {
        const uint32_t motive = i < 40 ? i : kMore[i - 40];
        ++ctx.cases;
        const char *const a = original(motive), *const b = cTSPerson::GetMotiveDebugName(motive);
        if (std::strcmp(a, b) != 0) ctx.Fail("motive %08x: '%s' vs '%s'", motive, a, b);
    }
}

DIFF_TEST(TSPerson11b_DumpScoredInteraction, 0x5131e0)
{
    using Fn = void(__thiscall *)(void *, uint32_t, cIGZOStream *, uint32_t);
    const auto original = ctx.Original<Fn>(0x5131e0);
    const auto ours = reinterpret_cast<Fn>(MemberAddress<&cTSPerson::DumpScoredInteraction>());
    const NameTables names(ctx);
    SetUpFakes();
    for (uint32_t seed = 0; seed < 2000; ++seed) {
        std::mt19937 rng(seed ^ 0x5131e0u);
        FillAnswers(rng);
        TestPerson person;
        const uint32_t count = 1 + Pick(rng, 3);
        FillPerson(rng, person, count, count);
        const uint32_t index = Pick(rng, count);
        // The low byte says which list; the rest is junk.
        const uint32_t scored = (rng() & 0xffffff00u) | (Pick(rng, 2) ? 1 + Pick(rng, 255) : 0);
        const std::vector<uint8_t> before = person.Bytes();

        std::vector<std::string> logs[2];
        long long blocks[2];
        for (int side = 0; side < 2; ++side) {
            RecordingStream stream;
            gLog.clear();
            difftest::AllocationCounter counter;
            // A bool argument of ours is 0 or 1, as every caller passes it.
            if (side == 0) original(person.block, index, &stream, scored);
            else ours(person.block, index, &stream, (scored & 0xff) != 0);
            counter.Stop();
            blocks[side] = counter.Blocks();
            logs[side] = gLog;
        }
        ++ctx.cases;
        if (logs[0] != logs[1]) ctx.Fail("seed %u: %s", seed, FirstDifference(logs[0], logs[1]).c_str());
        if (blocks[0] != 0 || blocks[1] != 0) ctx.Fail("seed %u: heap blocks %lld vs %lld", seed, blocks[0], blocks[1]);
        if (person.Bytes() != before) ctx.Fail("seed %u: the person changed", seed);
        if (ctx.failures.size() >= 10) return;
    }
}

DIFF_TEST(TSPerson11b_DumpScoredInteractions, 0x5144a0)
{
    using Fn = void(__thiscall *)(void *);
    const auto original = ctx.Original<Fn>(0x5144a0);
    const OriginalStdio stdio(ctx);
    const NameTables names(ctx);
    SetUpFakes();
    const shape::StandIn details(0x528740, &cTSObject::DumpObjectDetails, &StandDumpObjectDetails);
    const shape::StandIn lotObjects(0x527a30, &cTSObject::DumpLotObjects, &StandDumpLotObjects);
    const SavedCell<void *> shellImport(ctx, 0xd9a484);
    *shellImport.cell = reinterpret_cast<void *>(&StandShellExecuteA);
    const shape::CodePatch shell(reinterpret_cast<void *>(GetProcAddress(GetModuleHandleA("shell32.dll"), "ShellExecuteA")),
                                 reinterpret_cast<const void *>(&StandShellExecuteA));
    const SavedCell<void *> debugger(ctx, 0x10cc294); // GetDebuggerService's cache

    const std::string folder = Narrow(difftest::SandboxPath(L""));
    uint32_t written = 0, opened = 0;
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed ^ 0x5144a0u);
        FillAnswers(rng);
        gAnswers.cheats = Pick(rng, 10) != 0;
        const bool badFolder = Pick(rng, 10) == 0;
        gAnswers.personName = folder + (badFolder ? "no_such_folder\\" : "") + "p" + PickText(rng, 12);
        const uint32_t debuggerKind = Pick(rng, 4); // none, holds reports back, lets them through (twice as often)
        *debugger.cell = debuggerKind ? &gDebugger : nullptr;
        gAnswers.debuggerAnswer = (rng() & 0xffffff00u) | (debuggerKind == 1 ? 1 + Pick(rng, 255) : 0);
        TestPerson person;
        FillPerson(rng, person, Pick(rng, 4), Pick(rng, 4));
        const std::vector<uint8_t> before = person.Bytes();
        char suffix[64];
        std::snprintf(suffix, sizeof(suffix), "%03d_ScoredInteractions_%d.xls", static_cast<int16_t>(gAnswers.personId),
                      gAnswers.ticks);
        const std::string path = gAnswers.personName + suffix;

        std::vector<std::string> logs[2];
        std::string files[2];
        long long blocks[2];
        // The first case runs twice: what each side's library sets up once is not the dump's.
        for (int side = seed == 0 ? -2 : 0; side < 2; ++side) {
            const int which = side & 1;
            gLog.clear();
            difftest::AllocationCounter counter;
            if (which == 0) original(&person.Face());
            else Ours(person.Face()).DumpScoredInteractions();
            counter.Stop();
            blocks[which] = counter.Blocks();
            logs[which] = gLog;
            files[which] = ReadAndDelete(path);
        }
        ++ctx.cases;
        const bool expectFile = gAnswers.cheats && !badFolder;
        if ((files[0] != "<no file>") != expectFile) ctx.Fail("seed %u: the original's file is missing or extra", seed);
        if (files[0] != files[1]) {
            size_t at = 0;
            while (at < files[0].size() && at < files[1].size() && files[0][at] == files[1][at]) ++at;
            const size_t from = at > 30 ? at - 30 : 0;
            ctx.Fail("seed %u: the files differ at %zu (%zu / %zu bytes): '%s' vs '%s'", seed, at, files[0].size(),
                     files[1].size(), files[0].substr(from, 60).c_str(), files[1].substr(from, 60).c_str());
        }
        if (logs[0] != logs[1]) ctx.Fail("seed %u: %s", seed, FirstDifference(logs[0], logs[1]).c_str());
        if (blocks[0] != blocks[1]) ctx.Fail("seed %u: heap blocks %lld vs %lld", seed, blocks[0], blocks[1]);
        if (person.Bytes() != before) ctx.Fail("seed %u: the person changed", seed);
        written += expectFile;
        opened += !logs[0].empty() && logs[0].back().find("ShellExecuteA(0, open, \"") == 0 &&
                  logs[0].back().find("closed 1") != std::string::npos;
        if (ctx.failures.size() >= 10) return;
    }
    if (written < 200 || opened < 80) ctx.Fail("only %u files written and %u opened", written, opened);
}
