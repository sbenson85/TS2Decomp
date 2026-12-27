// cTSWantSimulator slot 52 (0x489210, lane GF): the scored-wants dump, and the small original functions it is built on
// (WantSimContext::Assign 0x485e40, WantMemoryStore::AdvanceToTick 0x551320 (lane GG), IndexOfMatch 0x48ce50, WantFloatText 0x499000).
// The dump is a debug tool: it runs the sim's want update to the end (as RunUpdate does for one sim), then writes one row
// per want and fear slot (and per memory) with the scores the update computed, and opens the file with the shell.
#include "ts/cTSWantSimulator.h"
#include "ts/cTSWantDefinition.h"
#include "ts/cTSWantInstance.h"
#include "ts/cTSWantNode.h"
#include "ts/cTSWantTreeManager.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/NbrPersonData.h"
#include "ifaces/SimServiceC.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSRelationshipTable.h"
#include "ifaces/cTSObject.h"

#include "game/game.h"
#include "game/vtable.h"
#include "gz/CommandParser.h"
#include "gz/PadSlots.h"
#include "rz/CountedRefVector.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/RZFileStreams.h"
#include "rz/cRZString.h"
#include "simantics/TreeSimGlobals.h"
#include "simantics/cTSBehaviorTree.h" // RefPtrVector (Clear, 0x176f00)

#include <bit>
#include <cstdint>
#include <vector>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>

namespace {

// The debugger service, as far as the dump asks it: whether the finished file may be opened.
struct DebuggerService : padslots::PadAfter<cIGZUnknown, 2> {
    virtual bool SuppressesReports() = 0; // slot 5
};

// A cRZString this function builds (inline in the original: vtable, text, refcount 0) and destroys on scope exit.
struct Text {
    cRZString s;
    Text() { s.Construct(); }
    explicit Text(const char *text) { s.Construct(text); }
    Text(const Text &) = delete;
    Text &operator=(const Text &) = delete;
    ~Text() { s.Destruct(); }
    void operator=(const char *text) { s.mString.assign(text); }
};

// A cRZString a callee builds in place (0x499000, 0x498d20, 0x496af0), destroyed on scope exit.
struct Built {
    alignas(4) unsigned char raw[sizeof(cRZString)];
    Built() = default;
    Built(const Built &) = delete;
    Built &operator=(const Built &) = delete;
    cRZString *get() { return reinterpret_cast<cRZString *>(raw); }
    ~Built() { get()->Destruct(); }
};

// The text file (a cRZOFStream on the path, the four other arguments 0), closed by Close before the shell opens it. The
// writes go through the stream's interface; the error test, the flush and the destructor (0x1b52d8) are cRZOFStream's
// own, called directly as the game does (hence the qualified destructor call, not a virtual one).
class DumpFile {
public:
    explicit DumpFile(cRZString *path) : mStream(*path->AsInterface(), 0, 0, 0, 0) {}
    ~DumpFile() noexcept(false) { Close(); }
    DumpFile(const DumpFile &) = delete;
    DumpFile &operator=(const DumpFile &) = delete;
    // The game tests al only: the error byte.
    bool Fail() { return static_cast<uint8_t>(mStream.cRZOFStream::GetError()) != 0; }
    void Flush() { mStream.cRZOFStream::Flush(); }
    void Close()
    {
        if (!mOpen) return;
        mOpen = false;
        mStream.cRZOFStream::~cRZOFStream();
    }
    void Put(const char *text) { Out().SetRZCharStr(text); }
    void Put(cRZString &text) { Out().SetGZStr(text.AsInterface()); }
    void Put(Text &text) { Put(text.s); }
    void PutI16(int16_t value) { Out().SetSint16(value); }
    void PutI32(int32_t value) { Out().SetSint32(value); }
    void PutU32(uint32_t value) { Out().SetUint32(value); }
    void Cell(const char *text) { Put(text), Put(","); }
    void Cell(Text &text) { Put(text), Put(","); }
    void Cell(cRZString &text) { Put(text), Put(","); }

private:
    cIGZOStream &Out() { return mStream; }
    union {
        cRZOFStream mStream; // destroyed by Close
    };
    bool mOpen = true;
};

// Ticks to hours as the dump shows them (the original's constant, about 1/3600).
const float kTicksToHours = std::bit_cast<float>(0x3991a2b4u);

// ---- the lists, through the library functions the original calls ----
void CopyRefs(WantRefList &to, const WantRefList &from) // copy constructor (zeroes, then copies, counted; library code, 0x1d89b0)
{
    // Caller passes a default-constructed (empty) WantRefList; placement-new mirrors the original copy ctor 0x1d89b0.
    ::new (&to) CountedServiceVector(*reinterpret_cast<const CountedServiceVector *>(&from));
}
void ResizeRefs(WantRefList &list, uint32_t slots) // resize(slots, null) (library code 0x4992c0)
{
    ResizeCounted(&list, slots);
}
void AssignRefs(WantRefList &to, void **first, uint32_t count) // 0x483930 ret 8: assign (counted)
{
    to.Assign(first, count);
}
void AppendRefs(WantRefList &to, const WantRefList &from) // insert(end, first, count) (counted; library code, 0x1d6520)
{
    AppendCounted(&to, from.mFirst, from.Size());
}

} // namespace

// ======================================================================================================================
// Helpers (original functions of their own)
// ======================================================================================================================

// 0x485e40: simId copied, the person and the neighbour assigned as counted pointers (AddRef new, then Release old; nothing
// when the same), the attribute block copied.
WantSimContext *WantSimContext::Assign(const WantSimContext &other)
{
    simId = other.simId;
    auto assign = [](void *&slot, void *value) {
        void *const old = slot;
        if (value == old) return;
        if (value) As<cIGZUnknown>(value)->AddRef();
        slot = value;
        if (old) As<cIGZUnknown>(old)->Release();
    };
    if (&other.person != &person) assign(person, other.person);
    if (&other.neighbor != &neighbor) assign(reinterpret_cast<void *&>(neighbor), other.neighbor);
    attributes = other.attributes;
    return this;
}

// 0x551320 (the store's clock) is WantMemoryStore::AdvanceToTick, lane GG (src/ts/cTSWantSimulatorGG.cpp).

// 0x48ce50.
int32_t cTSWantSimulator::IndexOfMatch(void *want, WantRefList *list, void **out)
{
    for (uint32_t i = 0; i < list->Size(); ++i) {
        cITSWantInstance *const entry = list->At(i);
        *out = entry;
        if (entry && entry->Equals(As<cITSWantInstance>(want))) return int32_t(i);
    }
    *out = nullptr;
    return -1;
}

// 0x499000.
cRZString *__cdecl WantFloatText(cRZString *out, float value)
{
    char text[0x20];
    nGZCommandParser::FormatDecimal(double(value), text, int(sizeof(text)), 4);
    return out->Construct(text);
}

// ======================================================================================================================
// Slot 52
// ======================================================================================================================

void cTSWantSimulator::DumpScoredWants(int16_t simId, uint8_t withMemories, uint8_t plainName, uint8_t keepOptions)
{
    FlushUpdates();
    mMap50.clear();
    mMap58.clear();
    DebugOptions &options = mDebugOptions;
    options.keepDumpOptions = keepOptions;
    if (keepOptions) {
        options.dumpWithMemories = withMemories;
        options.dumpPlainName = plainName;
    }

    WantSimContext context(simId); // released last, after every list
    WantMemoryStore *const store = GetMemoryStore(context.simId);

    // The sim's update, run to the end on copies of its lists (wants padded to 4 slots, fears to 3).
    WantRefList newWants, newFears, wants, fears;
    CopyRefs(wants, mWants[simId]);
    CopyRefs(fears, mFears[simId]);
    if (wants.Size() < 4) ResizeRefs(wants, 4);
    if (fears.Size() < 3) ResizeRefs(fears, 3);
    ResizeRefs(newWants, wants.Size());
    ResizeRefs(newFears, fears.Size());
    mPendingPriority = 0;
    mUpdateContext = context;
    mCurrentStore = store;
    mUpdateClock = uint32_t(store->AdvanceToTick());
    AssignRefs(mPreviousWants, newWants.mFirst, newWants.Size());
    AssignRefs(mPreviousFears, newFears.mFirst, newFears.Size());
    mCandidates.Clear();
    mNextTree = As<cITSWantTreeManager>(mDefinitions.object)->GetTrees()->begin();
    while (!GatherCandidates(100)) {
    }
    ScoreCandidates(&context, &mCandidates);
    ChooseWants(&context, &mCandidates, &newWants, &newFears, true, true, false);

    // The rows: the wants, the fears, what the update left in mCandidates, then (on request) the sim's memories, oldest first.
    WantRefList rows;
    AssignRefs(rows, wants.mFirst, wants.Size());
    AppendRefs(rows, fears);
    AppendRefs(rows, mCandidates);
    mUpdateContext.simId = 0;
    mCandidates.Clear();
    if (withMemories) {
        MemoryList list;
        store->CollectMemories(&list, true);
        WantRefList memories;
        memories.AssignFromMemoryNodes(list.head->next, list.head);
        memories.Sort(&WantCompareByIdAsc);
        AppendRefs(rows, memories);
    }

    cITSGlobals *const globals = TSGlobals();
    auto *const person = As<ifaces::cITSPerson>(context.person);
    ifaces::cITSNeighbor *const neighbor = context.neighbor;
    Text name;
    if (person) name.s.mString.assign(person->GetSimObject()->GetName());
    else if (neighbor) neighbor->GetPersonData()->GetFirstName(&name.s);

    Text fileName;
    if (plainName) fileName.s.Sprintf("%s%03d_ScoredWants.dwh", name.s.ToChar(), int32_t(context.simId));
    else {
        const char *const text = name.s.ToChar();
        const int32_t clock = store->AdvanceToTick();
        fileName.s.Sprintf("%s%03d_ScoredWants_%d.csv", text, int32_t(context.simId), clock);
    }

    {
        DumpFile file(&fileName.s);
        if (file.Fail()) {
            file.Close();
        } else {
            // ORIGINAL-BUG: the attribute block is read whether or not the sim has one (a sim id with neither a person nor a
            // neighbour crashes here).
            const auto *attributes = reinterpret_cast<const uint8_t *>(context.attributes);
            auto attribute = [&](uint32_t offset) { return *reinterpret_cast<const int16_t *>(attributes + offset); };

            Text age("unknown");
            const int32_t ageCode = int32_t(As<ifaces::SimServiceC>(GetCachedSingletonC())->MapAgeStage(attribute(0x74)));
            switch (ageCode) {
            case 0: age = "Adult"; break;
            case 1: age = "Child"; break;
            case 2: age = "Toddler"; break;
            case 3: age = "Teen"; break;
            case 4: age = "Elder"; break;
            case 13: age = "Baby"; break;
            }
            Text aspiration("unknown");
            Text secondary("None");
            const int32_t primary = attribute(0x5c);
            // ORIGINAL-BUG: WantGetSecondaryAspiration is called with a null person when the sim is not instantiated.
            const int32_t second = WantGetSecondaryAspiration(person);
            auto aspirationName = [](int32_t value) -> const char * {
                switch (value) {
                case 1: return "Romance";
                case 2: return "Family";
                case 4: return "Fortune";
                case 16: return "Popularity";
                case 32: return "Knowledge";
                case 64: return "Grow Up";
                case 128: return "Pleasure Seeker";
                case 256: return "Grilled Cheese";
                }
                return nullptr;
            };
            if (const char *n = aspirationName(second > 0 ? primary ^ second : primary)) aspiration = n;
            if (const char *n = aspirationName(second)) secondary = n;
            uint32_t score = 0;
            if (person) score = ScoreAttributeA2(person, 0);
            else if (neighbor) score = ScoreMotiveA2(neighbor, 0);
            const int32_t aspirationScore = ScoreForValue(ageCode, int32_t(score));
            const int32_t mood = person ? int32_t(person->GetMotive(3)) : 0;

            file.Put("Scored Wants"), file.Put("\n");
            file.Cell("Name"), file.Put(name), file.Put("\n");
            file.Cell("Neighbor ID"), file.PutI16(context.simId), file.Put("\n");
            file.Cell("Personal Clock");
            file.PutI32(store->AdvanceToTick());
            file.Put("\n");
            file.Cell("Age"), file.Cell(age), file.PutI16(attribute(0x74)), file.Put("\n");
            file.Cell("Aspiration"), file.Put(aspiration), file.Put("\n");
            file.Cell("Secondary Aspiration"), file.Put(secondary), file.Put("\n");
            file.Cell("Aspiration Score"), file.PutI32(aspirationScore), file.Put(","), file.PutI32(int32_t(score)), file.Put("\n");
            file.Cell("Mood"), file.PutI32(mood), file.Put("\n");
            file.Put("Personality"), file.Put("\n");
            const std::pair<const char *, uint32_t> traits[] = {
                {"Mean / Nice", 0x4}, {"Lazy / Active", 0x6}, {"Serious / Playful", 0xa}, {"Shy / Outgoing", 0xc}, {"Sloppy / Neat", 0xe}};
            for (const auto &trait : traits) file.Put(","), file.Cell(trait.first), file.PutI16(attribute(trait.second)), file.Put("\n");
            file.Put("\n");
            static const char *const kColumns[] = {
                "want ID", "want category", "subject type", "subject ID", "subject name", "rel", "number", "op", "description",
                "achievement", "purged", "in panel", "priority", "CT", "chosen", "treeID", "node ID", "min", "max", "elapsed",
                "lifetime", "predecessor", "age wt", "age %", "asp wt", "asp %", "mood wt", "mood %", "pers wt", "pers %",
                "rel wt", "rel %", "score wt", "score %", "data wt", "data %", "data index", "excluded", "factors %",
                "base priority", "lifetime %"};
            for (const char *column : kColumns) file.Cell(column);
            file.Put("\n");

            uint32_t row = 0;
            for (void **it = rows.mFirst; it != rows.mLast; ++it, ++row) {
                auto *const want = As<cITSWantInstance>(*it);
                if (!want) {
                    file.Put("empty"), file.Put("\n");
                    continue;
                }
                const bool shown = !want->HasId() && row >= wants.Size() + fears.Size();
                cITSWantDefinition *const definition = want->GetDefinition();
                Text id;
                id.s.Sprintf("0x%08x", definition->GetId());
                const bool isFear = definition->IsFear() != 0;
                cITSWantNode *const wantContext = want->GetWantNode();

                // "+"/"-": the update chose it this time.
                const char *chosen = "";
                if (wantContext) {
                    const WantRefList &picked = isFear ? newFears : newWants;
                    for (void **p = picked.mFirst; p != picked.mLast; ++p)
                        if (*p == want) {
                            chosen = isFear ? "-" : "+";
                            break;
                        }
                }
                Text chosenText(chosen);
                // "++"/"--": in the panel; "+"/"-": purged from the copy of the panel (its slot released and emptied).
                Text panel;
                if (row < wants.Size() + fears.Size()) panel = isFear ? "--" : "++";
                else if (wantContext) {
                    void *match = nullptr;
                    WantRefList &list = isFear ? fears : wants;
                    const int32_t index = IndexOfMatch(want, &list, &match);
                    if (index >= 0) {
                        list.SetAt(uint32_t(index), nullptr);
                        panel = isFear ? "-" : "+";
                    }
                }
                const float priority = want->HasId() ? -1.0f : want->GetWeight();
                Text achievement(want->IsTransient() ? "*" : (want->IsFulfilled() ? "-" : ""));
                Text kind;
                switch (want->GetCheckState()) {
                case 0:
                    if (definition->GetCheckTree()->IsEqual("", 0xffffffffu, true)) kind = "n/a";
                    break;
                case 1: kind = "+"; break;
                case 2: kind = "-"; break;
                }

                Text node("no context");
                Text elapsed;
                Text lifetime;
                int32_t minimum = 0;
                int32_t maximum = 100;
                std::vector<float> factors;
                if (wantContext) {
                    node.s.Sprintf("0x%08x", wantContext->GetId());
                    wantContext->GetScoreRange(&minimum, &maximum);
                    const int32_t ticks = wantContext->GetLifetime();
                    cITSWantInstance *const predecessor = want->GetParentInstance();
                    if (predecessor && predecessor->HasId()) {
                        const int32_t clock = GetMemoryStore(simId)->AdvanceToTick();
                        const int32_t since = clock - int32_t(predecessor->GetId());
                        Built hours;
                        WantFloatText(hours.get(), float(since) * kTicksToHours);
                        elapsed.s.mString.assign(hours.get()->mString);
                    }
                    if (ticks <= 0) lifetime = "infinite";
                    else lifetime.s.Sprintf("%.0f", double(float(ticks) * kTicksToHours));
                    ScoreWant(&context, want, &factors);
                }
                Text predecessorText("no predecessor");
                if (cITSWantInstance *const predecessor = want->GetParentInstance()) predecessorText.s.Sprintf("0x%08x", predecessor->GetGuid());
                Text category("unknown");
                switch (definition->GetLevel()) {
                case 0: category = "transient"; break;
                case 1: category = "memorable"; break;
                case 2: category = "power want"; break;
                }

                auto param = [&] { return static_cast<const WantInstanceParam *>(want->GetParam()); };
                const uint32_t paramKind = param()->kind;
                Text subjectType("unknown"), subjectId("unknown"), subjectName("unknown"), rel, number;
                auto numberFromParam = [&] { number.s.Sprintf("%d", int32_t(param()->extra)); };
                switch (paramKind) {
                case 0:
                    subjectType = "none", subjectId = "none", subjectName = "none";
                    if (param()->extra != 0) numberFromParam();
                    break;
                case 1: {
                    subjectType = "person";
                    subjectId.s.Sprintf("%d", int32_t(want->GetParamSimId()));
                    ifaces::cITSNeighborManager *const neighbors = globals->GetNeighborManager();
                    if (ifaces::cITSNeighbor *const subject = neighbors->GetNeighbor(want->GetParamSimId(), 1)) {
                        subject->GetPersonData()->GetFirstName(&subjectName.s);
                        // ORIGINAL-BUG: the sim's neighbour is not checked (a want about a person, of a sim without one, crashes).
                        int32_t value = 0;
                        if (auto *const relationships = As<ifaces::cITSRelationshipTable>(neighbor->GetRelationshipTable())) {
                            if (relationships->GetValueCount(int16_t(subject->GetId())) > 2)
                                value = int32_t(relationships->GetValue(int16_t(subject->GetId()), 2));
                        }
                        rel.s.Sprintf("%d", value);
                    }
                    numberFromParam();
                    break;
                }
                case 2:
                    subjectType = "object";
                    subjectId.s.Sprintf("0x%08x", want->GetParamGuid());
                    numberFromParam();
                    if (ifaces::cITSObjectSelector *const object = want->GetTargetSelector()) {
                        // The first tile of a multi-tile object has the name.
                        auto *const named = object->GetMaster() ? As<ifaces::cITSObjectSelector>(object->GetMaster()) : object;
                        named->CopyCatalogName(&subjectName.s);
                    }
                    break;
                case 3:
                    subjectType = "object type";
                    subjectId.s.Sprintf("%d", param()->value);
                    numberFromParam();
                    WantText(uint16_t(param()->value), 1, &subjectName.s);
                    break;
                case 4:
                    subjectType = "skill";
                    subjectId.s.Sprintf("%d", int32_t(int16_t(param()->value)));
                    numberFromParam();
                    {
                        Built skill;
                        WantGetSkillDisplayName(skill.get(), static_cast<int16_t>(param()->value));
                        if (&subjectName.s != skill.get()) subjectName.s.mString.assign(skill.get()->mString);
                    }
                    if (subjectName.s.mString.size() == 0)
                        subjectName = uint16_t(param()->value) != 0 ? "<unspecified skill>" : "<unknown skill>";
                    break;
                case 5:
                case 6: {
                    subjectType = paramKind == 5 ? "career" : "badge";
                    subjectId.s.Sprintf("0x%08x", want->GetParamGuid());
                    numberFromParam();
                    ifaces::GscObjectTable *const objects = globals->GetObjectTable();
                    if (ifaces::cTSObject *const object = objects->FindObjectWithGuid(want->GetParamGuid()))
                        object->GetObjectInfo()->GetNameInto(&subjectName.s);
                    break;
                }
                }

                Text op;
                switch (definition->GetIntegerOperator()) {
                case 1: op = "="; break;
                case 2: op = "<"; break;
                case 3: op = ">"; break;
                case 4: op = "<="; break;
                case 5: op = ">="; break;
                }
                Text description;
                want->FormatDescription(&description.s, true, ' ', ' ');
                {
                    Built quotedDescription, quotedName;
                    cRZString *const descriptionCell = WantQuoteCsv(quotedDescription.get(), &description.s);
                    cRZString *const nameCell = WantQuoteCsv(quotedName.get(), &subjectName.s);
                    file.Cell(id), file.Cell(category), file.Cell(subjectType), file.Cell(subjectId), file.Cell(*nameCell);
                    file.Cell(rel), file.Cell(number), file.Cell(op), file.Cell(*descriptionCell);
                    file.PutI32(int32_t(want->GetId())), file.Put(",");
                    file.Cell(achievement), file.Cell(panel);
                }

                if (wantContext) {
                    if (shown) {
                        {
                            Built priorityText;
                            WantFloatText(priorityText.get(), priority);
                            const uint32_t tree = wantContext->GetNodeId();
                            file.Cell(*priorityText.get()), file.Cell(kind), file.Cell(chosenText), file.Cell(node);
                            file.PutU32(tree), file.Put(",");
                            file.PutI32(minimum), file.Put(",");
                            file.PutI32(maximum), file.Put(",");
                            file.Cell(elapsed), file.Cell(lifetime), file.Cell(predecessorText);
                        }
                        const uint32_t count = uint32_t(factors.size());
                        for (uint32_t i = 0; i < count; ++i) {
                            if (i == 8) {
                                file.Cell(factors[8] != 0.0f ? "*" : "");
                                continue;
                            }
                            if (i < 7) {
                                file.PutI32(wantContext->GetWeight(int32_t(i))), file.Put(",");
                                if (wantContext->IsSuperZero(int32_t(i))) file.Put("*");
                            }
                            Built factor;
                            WantFloatText(factor.get(), factors[i]);
                            file.Cell(*factor.get());
                        }
                    } else {
                        file.Cell(""), file.Cell(""), file.Cell(""), file.Cell(node);
                        file.PutU32(wantContext->GetNodeId());
                    }
                }
                file.Put("\n");
            }
            file.Flush();
            file.Close();

            // The file opened with the shell (quoted), unless the debugger service (its slot 5) says not to.
            auto *const debugger = As<DebuggerService>(treesim::DebugService());
            if (debugger && !debugger->SuppressesReports()) {
                {
                    Text quote("\"");
                    fileName.s.Insert(0, *quote.s.AsInterface());
                }
                {
                    Text quote("\"");
                    fileName.s.Insert(fileName.s.Strlen(), *quote.s.AsInterface());
                }
                ShellExecuteA(nullptr, "open", fileName.s.ToChar(), nullptr, nullptr, SW_SHOWNORMAL);
            }
        }
    }
}
