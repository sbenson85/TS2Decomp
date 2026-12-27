// cTSPerson, slice 11b (lane 261221ah): the debug dump of the last autonomy search, cITSPerson slot 24
// DumpScoredInteractions (0x5144a0), with its two helpers DumpScoredInteraction (0x5131e0) and GetMotiveDebugName
// (0x54a890). The file is tab-separated text with an .xls name, so that the shell opens it in a spreadsheet.
// Facts from the disassembly of 1.18.0.187; RVAs are given at each declaration in ts/cTSPerson.h.
#include "ts/cTSPerson.h"

#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "gz/cIGZOStream.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSMotives.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSSimulator.h"
#include "rz/cDebugStream.h"
#include "rz/cRZString.h"
#include "simantics/cTSBehavior.h"
#include "simantics/cTSTreeTable.h"
#include "simantics/cTSTreeTableEntry.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSSimSystem.h"

#include <cstdint>
#include <iterator>
#include <vector>

#include <windows.h>
#include <shellapi.h>

namespace {

constexpr uint32_t kMotiveCount = 16;
constexpr const char *kTab = "\t";
constexpr const char *kNewLine = "\n";
constexpr const char *kNoSettings = "No Settings";

// ScoreRecord::mFlags, as the dump reads them. The last two are why an interaction failed.
constexpr uint32_t kScoreFlagDynamic = 1u;
constexpr uint32_t kScoreFlagMemoried = 2u;
constexpr uint32_t kScoreFlagCheckTreeFailed = 4u;
constexpr uint32_t kScoreFlagRemovedForDynamic = 0x10u;

// ScoreRecord::mSkillValues: the relationship to the stack object, when that is a Sim (the UI bits are -1 for none).
constexpr size_t kLongTermRelationship = 0;
constexpr size_t kShortTermRelationship = 1;
constexpr size_t kRelationshipUiBits = 2;
constexpr size_t kFamilyRelation = 3;
constexpr uint32_t kNoRelationship = 0xffffffffu;

// The personality types a motive advertisement can depend on (cTSTreeTableAd::mFirst).
constexpr const char *kPersonalityNames[] = {
    "None",  "Nice",   "Grouchy",  "Active",  "Lazy",   "Generous", "Selfish",   "Playful", "Serious",  "Outgoing", "Shy",   "Neat",
    "Sloppy", "Cleaning", "Cooking", "Social", "Repair", "Gardening", "Music",   "Creative", "Literacy", "Physical", "Logic",
};
constexpr const char *kRelationshipBitNames[] = {
    "Crush", "Love", "Engaged", "Married", "Friend", "Best Friend", "Going Steady", "Enemy",
};
constexpr const char *kFamilyRelationNames[] = {
    "None", "Parent", "Child", "Sibling", "GrandParent", "GrandChild", "Uncle/Aunt", "Nephew/Niece", "Cousin", "Spouse",
};

// A pet's five traits: the names of a trait advertisement's three alternatives (high, low, in between).
constexpr size_t kTraitAlternatives = 3;
constexpr const char *kTraitNames[][kTraitAlternatives] = {
    {"Giffted", "Doofus", "Neutral (G-D)"},          {"Hyper", "Lazy", "Neutral (H-L)"},
    {"Independent", "Friendly", "Neutral (I-F)"},    {"Aggressive", "Cowardly", "Neutral (A-C)"},
    {"Pigpen", "Finicky", "Neutral (P-F)"},
};

// The debugger service, as far as the dump asks it (as in cTSWantSimulatorDump.cpp): whether the finished file may be opened.
class DebuggerService : public padslots::PadAfter<cIGZUnknown, 2> {
public:
    virtual bool SuppressesReports() = 0; // slot 5
};

const char *YesNo(bool value) { return value ? "Yes" : "No"; }

const char *FailureReason(uint32_t flags)
{
    if (flags & kScoreFlagCheckTreeFailed) return "Failed Check Tree";
    if (flags & kScoreFlagRemovedForDynamic) return "Removed because of dynamic interactions";
    return "Score zero or attenuation below minScore";
}

void WriteScore(cIGZOStream &out, float score)
{
    cRZString text;
    text.Sprintf("%.10f", static_cast<double>(score));
    out << text << kTab;
}

// `label`, then each motive's name in a column of its own.
void WriteMotiveNames(cIGZOStream &out, const char *label)
{
    out << label;
    for (uint32_t motive = 0; motive < kMotiveCount; ++motive) out << kTab << cTSPerson::GetMotiveDebugName(motive);
}

void WriteHeader(cIGZOStream &out, bool scored)
{
    static constexpr const char *kColumns[] = {
        "Number",       "Object Name",    "Tree Name",          "Interaction Name", "Score",         "Raw Score",
        "TreeTab index", "Object ID",     "Distance",           "Level of Obj",     "OE Attenuation", "Calc'd Attenuation",
        "Stack var 0",  "OwnershipBias",  "AutonomyBiasMultiplier", "Dynamic?",     "Memoried?",
    };
    out << kNewLine;
    for (const char *const column : kColumns) out << column << kTab;
    out << (scored ? "Checked?" : "Reason") << kTab << "motives being checked" << kNewLine;
}

// What a person's motive advertisements promise: the minimum, the maximum and the personality type for each motive.
void WriteMotiveAds(cIGZOStream &out, const std::vector<TreeTableAd> &ads)
{
    static const TreeTableAd kNoAd{};
    const auto adFor = [&ads](uint32_t motive) -> const TreeTableAd & { return motive < ads.size() ? ads[motive] : kNoAd; };

    out << kNewLine << "Min";
    for (uint32_t motive = 0; motive < kMotiveCount; ++motive) {
        out << kTab;
        out.SetSint16(adFor(motive).mSecond);
    }
    out << kNewLine << "Max";
    for (uint32_t motive = 0; motive < kMotiveCount; ++motive) {
        const TreeTableAd &ad = adFor(motive);
        out << kTab;
        out.SetSint16(static_cast<int16_t>(ad.mSecond + ad.mThird));
    }
    out << kNewLine << "Personality";
    for (uint32_t motive = 0; motive < kMotiveCount; ++motive)
        out << kTab << cRZString(kPersonalityNames[adFor(motive).mFirst]);
}

// What a pet's do: a row for each alternative of each trait.
void WriteTraitAds(cIGZOStream &out, const std::vector<std::vector<TraitAdValue>> &ads)
{
    static constexpr int16_t TraitAdValue::*kAlternatives[kTraitAlternatives] = {&TraitAdValue::mFirst, &TraitAdValue::mSecond,
                                                                                 &TraitAdValue::mThird};
    for (size_t trait = 0; trait < std::size(kTraitNames); ++trait) {
        for (size_t alternative = 0; alternative < kTraitAlternatives; ++alternative) {
            out << kNewLine << kTraitNames[trait][alternative];
            for (uint32_t motive = 0; motive < kMotiveCount; ++motive) {
                const bool advertised = motive < ads.size() && trait < ads[motive].size();
                out << kTab;
                out.SetSint16(advertised ? ads[motive][trait].*kAlternatives[alternative] : int16_t{0});
            }
        }
    }
}

// The Sim's relationship to the stack object: the two scores, the states the relationship panel shows and the kinship.
void WriteRelationship(cIGZOStream &out, const uint32_t (&values)[4])
{
    cRZString family;
    cRZString uiBits;
    for (size_t bit = 0; bit < std::size(kRelationshipBitNames); ++bit) {
        if (!(values[kRelationshipUiBits] & (1u << bit))) continue;
        if (!uiBits.mString.empty()) uiBits.mString.append(", ");
        uiBits.mString.append(kRelationshipBitNames[bit]);
    }
    if (uiBits.mString.empty()) uiBits.mString = kNoSettings;

    const uint32_t relation = values[kFamilyRelation];
    if (relation < std::size(kFamilyRelationNames)) family.mString = kFamilyRelationNames[relation];
    if (family.mString.empty()) family.mString = kNoSettings;

    out << "Relationship Info" << kTab << "STR = ";
    out.SetSint32(static_cast<int32_t>(values[kShortTermRelationship]));
    out << kTab << "LTR = ";
    out.SetSint32(static_cast<int32_t>(values[kLongTermRelationship]));
    out << kTab << "UI Bits = " << uiBits.ToChar() << kTab << "Family Bits = " << family.ToChar() << kNewLine;
}

} // namespace

// ---- 0x54a890 ----

const char *__cdecl cTSPerson::GetMotiveDebugName(uint32_t motive)
{
    static constexpr const char *kNames[kMotiveCount] = {
        "Shopping", "Scratch-Chew", "unused2", "Mood",      "Meta-Mood", "Energy",      "Comfort",       "Hunger",
        "Hygiene",  "Bladder",      "unused3", "Alertness", "unused4",   "Environment", "Social-Public", "Fun",
    };
    return motive < kMotiveCount ? kNames[motive] : "Invalid motive ID";
}

// ---- 0x5131e0 ----

void cTSPerson::DumpScoredInteraction(uint32_t index, cIGZOStream *stream, bool scored)
{
    cIGZOStream &out = *stream;
    const ActionRecord &action = (scored ? mITS.mCandidates : mITS.mRejected)[index];
    const ScoreRecord &score = (scored ? mITS.mCandidateScores : mITS.mRejectedScores)[index];
    const int16_t objectId = static_cast<int16_t>(action.mStackObjectId);
    const int16_t entryIndex = static_cast<int16_t>(action.mEntryIndex);

    auto *const object = static_cast<ifaces::cTSObject *>(mContext->GetObjectTable()->FindObject(objectId));
    cRZString treeName("???");
    cRZString objectName("0");
    if (object) {
        if (auto *const table = As<cITSTreeTable>(object->GetInteractionTable(1))) {
            if (cITSTreeTableEntry *const entry = table->FindEntryByIndex(static_cast<uint32_t>(entryIndex))) {
                auto *const behavior = As<cITSBehavior>(object->GetTreeOwner());
                behavior->GetTreeName(entry->GetActionTreeId(), &treeName);
            }
        }
        objectName = object->GetName();
    }

    WriteHeader(out, scored);

    out.SetSint32(static_cast<int32_t>(index));
    out << kTab << objectName.ToChar() << kTab << treeName.ToChar() << kTab << action.mName.AsInterface()->ToChar() << kTab;
    WriteScore(out, action.mScore);
    WriteScore(out, action.mMotiveScore);
    out.SetSint16(entryIndex);
    out << kTab;
    out.SetSint16(objectId);
    out << kTab;
    WriteScore(out, action.mDistanceScale);
    out.SetSint32(score.mObjectCategory);
    out << kTab;
    WriteScore(out, action.mDistance);
    WriteScore(out, score.mProximityFactor);
    out.SetSint16(static_cast<int16_t>(action.mArguments[0]));
    out << kTab;
    out.SetFloat32(score.mObjectBonus);
    out << kTab;
    out.SetFloat32(score.mInteractionFactor);
    out << kTab << YesNo((score.mFlags & kScoreFlagDynamic) != 0) << kTab << YesNo((score.mFlags & kScoreFlagMemoried) != 0)
        << kTab;
    // ORIGINAL-BUG: a failed interaction's reason stands one column right of its heading and ends the row, so the motives
    // being checked start a row of their own (0x5131e0).
    if (scored) out << YesNo(action.mChecked != 0) << kTab;
    else out << kTab << cRZString(FailureReason(score.mFlags)) << kNewLine;
    for (uint32_t motive = 0; motive < kMotiveCount; ++motive)
        if (score.mInput & (1u << motive)) out << GetMotiveDebugName(motive) << kTab;
    out << kNewLine;

    WriteMotiveNames(out, "Motive Ads");
    if (As<ifaces::cITSPerson>(&mITS)->IsHuman()) WriteMotiveAds(out, score.mTableAds);
    else WriteTraitAds(out, score.mTraitAds);
    out << kNewLine;

    if (score.mSkillValues[kRelationshipUiBits] != kNoRelationship) WriteRelationship(out, score.mSkillValues);
}

// ---- cITSPerson slot 24, 0x5144a0 ----

void cTSPersonITS::DumpSearchSummary(cIGZOStream &out)
{
    auto *const object = As<ifaces::cTSObject>(Person());

    out << "Scored Interactions" << kNewLine;
    out << "Name" << kTab << object->GetName() << kNewLine;
    out << "ID" << kTab;
    out.SetSint16(static_cast<int16_t>(object->GetObjectId()));
    out << kNewLine << "Base Happy" << kTab;
    out.SetFloat32(mSearchTime);
    out << kNewLine << "Ticks" << kTab;
    out.SetSint32(mSearchTick);
    out << kNewLine << "Level" << kTab;
    out.SetSint32(mLifeStageAtSearch);
    out << kNewLine << "Result" << kTab << (mHasChoice ? "succeeded" : "failed") << kNewLine;
    out << "Check Trees" << kTab;
    out.SetSint32(mChosenInput);
    out << " / ";
    out.SetSint32(static_cast<int32_t>(mCandidates.size()));
    out << kNewLine << kNewLine;

    WriteMotiveNames(out, "Motive Ads");
    out << kNewLine << "Motives at FBA time";
    for (uint32_t motive = 0; motive < kMotiveCount; ++motive) {
        const float value = As<ifaces::cITSMotives>(&mSnapshotA)->GetMotive(motive);
        out << kTab;
        out.SetFloat32(value);
    }
    out << kNewLine << "Current Motives";
    for (uint32_t motive = 0; motive < kMotiveCount; ++motive) {
        const float value = As<ifaces::cITSPerson>(this)->GetMotive(motive);
        out << kTab;
        out.SetFloat32(value);
    }
    out << kNewLine << "Motives Curves";
    for (uint32_t motive = 0; motive < kMotiveCount; ++motive) {
        out << kTab;
        out.SetFloat32(As<ifaces::cITSMotives>(&mSnapshotB)->GetMotive(motive));
    }
    out << kNewLine;
}

void cTSPersonITS::DumpScoredInteractions()
{
    cTSPerson *const person = Person();
    cITSGlobals *const globals = person->mContext.Get();
    if (!globals->TestingCheatsEnabled()) return;

    auto *const object = As<ifaces::cTSObject>(person);
    cRZString path;
    {
        const int32_t ticks = As<ifaces::cTSSimulator>(globals->GetSimulator())->GetSimulationTicks();
        const int32_t id = static_cast<int16_t>(object->GetObjectId());
        path.Sprintf("%s%03d_ScoredInteractions_%d.xls", object->GetName(), id, ticks);
    }

    {
        cDebugStream stream(path);
        if (static_cast<uint8_t>(stream.cRZOFStream::GetError()) != 0) return;
        {
            // The stream's second string: a title nothing reads.
            cRZString title;
            const int32_t id = static_cast<int16_t>(object->GetObjectId());
            title.Sprintf("%s, ID %d", object->GetName(), id);
            stream.mUnused = static_cast<const cIGZString &>(title);

            DumpSearchSummary(stream);

            stream << "Scored Interactions" << kNewLine;
            for (uint32_t i = 0; i < mCandidates.size(); ++i) person->DumpScoredInteraction(i, &stream, true);
            stream << kNewLine << "Failed Interactions" << kNewLine;
            for (uint32_t i = 0; i < mRejected.size(); ++i) person->DumpScoredInteraction(i, &stream, false);
            stream << kNewLine;
            cTSObject::DumpObjectDetails(As<ifaces::cITSPerson>(this)->GetSimObject(), &stream);
            stream << kNewLine;
            cTSObject::DumpLotObjects(&stream, false);
            stream.cRZOFStream::Flush();
        }
    } // closed before the shell opens it

    auto *const debugger = As<DebuggerService>(GetDebuggerService());
    if (debugger && !debugger->SuppressesReports()) {
        const cRZString quote("\"");
        path.Insert(0, quote);
        path.Insert(path.Strlen(), quote);
        ShellExecuteA(nullptr, "open", path.ToChar(), nullptr, nullptr, SW_SHOWNORMAL);
    }
}
