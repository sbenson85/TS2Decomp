#include "ts/cEdithLanguageFormattersL0.h"

#include "audio/cTSSoundInfo.h"
#include "gz/cIGZCOM.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "simantics/SimAnticsParams.h"
#include "simantics/cTSBehavior.h"
#include "ts/cEdithLanguage.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSSimSystem.h"
#include "ts/cTSTreeConstants.h"
#include "ts/cTSTreeProperties.h"

#include <cstdarg>

namespace edith {

void AppendValueName(cIGZString &text, StringSet set, uint32_t value)
{
    const SetString name(set, value);
    if (name.IsLoaded()) {
        text.Append(name.Text());
        return;
    }
    cRZString number;
    number.Sprintf("\"%d\"", static_cast<int16_t>(value + 1) - 1); // the entry's number, less one
    text.Append(number);
}

namespace {

void AppendFormat(cRZString &text, const char *format, ...)
{
    cRZString part;
    va_list args;
    va_start(args, format);
    part.SprintfVaList(format, args);
    va_end(args);
    text.Append(part);
}

} // namespace

// ---- the describers ----

void __stdcall DescribeGenericSimCall(const XPrimParam *param, cITSObjectSelector *, cIGZString *out)
{
    cRZString text(*out);
    text += "( GSC - ";
    AppendValueName(text, kGenericSimCalls, param->Word(4));
    text += ")";
    out->Copy(text);
}

void __stdcall DescribeFindBestAction(const XPrimParam *param, cITSObjectSelector *, cIGZString *out)
{
    static constexpr const char *kMotiveNames[] = {
        "Shopping", "Scratch-Chew", "UNUSED MOTIVE!?!?", "Mood",
        "Meta Mood", "Energy", "Comfort", "Hunger Food",
        "Hygiene", "Bladder", "UNUSED MOTIVE!?!?", "Alertness",
        "UNUSED MOTIVE!?!?", "Environment", "Social-Public", "Fun",
    };
    const uint8_t flags = param->Byte(7);

    cRZString text(*out);
    text += "( Find the best interaction for ";
    uint32_t motives = param->Word(4);
    if (!motives) {
        text += "the N current worst motives.";
    } else {
        for (const char *const name : kMotiveNames) {
            if (motives & 1) {
                if (motives == 1) text += "and "; // the last, even when it is the only one
                text += name;
                if (motives != 1) text += ", ";
            }
            motives >>= 1;
        }
        text += ".";
        if (flags & 1) text += "Choose remaining motives from the worst.";
    }
    if (flags & 2) {
        text += " Only test objects in room held in temp 0";
        if (flags & 4) text += ", including Out Of World Objects";
        text += ".";
    }
    if (flags & 8) {
        text += " Find Nested Interactions Only";
        if (flags & 0x10) text += " and only on current Interaction object";
        text += ".";
    }
    if (flags & 0x20) text += " Use location of object in Temp 1.";
    text += ")";
    out->Copy(text);
}

void __stdcall DescribeUpdate(const XPrimParam *param, cITSObjectSelector *, cIGZString *out)
{
    cRZString text(*out);
    text += "(";
    AppendValueName(text, kUpdateOwners, param->Word(4));
    text += " ";
    AppendValueName(text, kUpdateKinds, param->Word(6));
    text += ")";
    out->Copy(text);
}

void __stdcall DescribeTutorial(const XPrimParam *param, cITSObjectSelector *, cIGZString *out)
{
    cRZString text(*out);
    text += "(";
    AppendValueName(text, kTutorialActions, param->Byte(4));
    text += ")";
    out->Copy(text);
}

void __stdcall DescribeKillObject(const XPrimParam *param, cITSObjectSelector *, cIGZString *out)
{
    const uint8_t flags = param->Byte(6);

    cRZString text(*out);
    text += "(";
    AppendValueName(text, kKillObjectOptions, param->Word(4));
    if (flags & 1) text += ", return immediately";
    if (!(flags & 2)) text += ", cleanup all";
    text += ")";
    out->Copy(text);
}

void __stdcall DescribeCallFunctionalTree(const XPrimParam *param, cITSObjectSelector *, cIGZString *out)
{
    const uint16_t flags = param->Word(6);

    cRZString text(*out);
    text += "(";
    AppendValueName(text, kFunctionTableNames, param->Word(4));
    if (flags & 1) text += ", change icon";
    if (flags & 2) text += ", passing parameters from calling tree";
    if (flags & 4) text += ", running check tree only";
    text += ")";
    out->Copy(text);
}

void __stdcall DescribeTurnTowards(const XPrimParam *param, cITSObjectSelector *, cIGZString *out)
{
    const uint16_t target = param->Word(4);

    cRZString text(*out);
    text += "(";
    const SetString name(kTurnTargets, target);
    if (name.IsLoaded()) text += name.Text().ToChar();
    else AppendFormat(text, "type %d ", static_cast<int16_t>(target));
    text += ")";
    out->Copy(text);
}

void __stdcall DescribePlaySound(const XPrimParam *param, cITSObjectSelector *object, cIGZString *out)
{
    constexpr int32_t kFirstGlobalSound = 10000; // lower ones are the object's own
    constexpr uint32_t kSoundInfoClass = 0x1c03c383;
    const uint8_t flags = param->Byte(8);
    const bool stops = (flags & 0x40) != 0;

    cRZString text(*out);
    text += "(";
    text += stops ? "Stop Sound " : "Play Sound ";

    int32_t sound = static_cast<int16_t>(param->Word(4));
    cRZAutoRefCount<cITSSoundInfo> info;
    bool found = static_cast<uint8_t>(GZCOM()->GetClassObject(kSoundInfoClass, cITSSoundInfo::kIid, info.AsPPVoid())) != 0;
    if (found) {
        cITSBehavior *const behavior = object->GetBehavior();
        cITSObjectFileRef *source;
        if (sound >= kFirstGlobalSound) {
            source = behavior->GetGlobalSource();
            sound -= kFirstGlobalSound;
        } else {
            source = behavior->GetPrivateSource();
        }
        found = info.Get()->Load(source, sound);
    }
    if (found) {
        cRZString name;
        info.Get()->GetName(&name);
        text.Append(name);
    } else {
        AppendFormat(text, "%d", sound);
    }

    if (flags & 2) text += ", with stack obj as source";
    if (!stops) {
        if (flags & 0x10) text += ", auto vary";
        const uint16_t sampleRate = param->Word(6); // in 256ths; 0: as recorded
        const float rate = sampleRate ? static_cast<float>(sampleRate) * (1.0f / 256.0f) : 1.0f;
        if (rate != 1.0f) AppendFormat(text, ", sampled at %f", rate);
        const int8_t volume = static_cast<int8_t>(param->Byte(9));
        if (volume) AppendFormat(text, ", volume %d", volume);
    }
    text += ")";
    out->Copy(text);
}

void __stdcall DescribeGotoRelative(const XPrimParam *param, cITSObjectSelector *, cIGZString *out)
{
    // Both count from -2.
    const int32_t location = static_cast<int8_t>(param->Byte(6)) + 2;
    const int32_t direction = static_cast<int8_t>(param->Byte(7)) + 2;
    const uint8_t flags = param->Byte(0xa);

    cRZString text(*out);
    text += "(";
    AppendValueName(text, kRelativeLocations, location);
    text += ", ";
    AppendValueName(text, kRelativeDirections, direction);
    if (flags & 2) text += ", no failure trees";
    if (flags & 4) text += ", allow different altitudes";
    text += ")";
    out->Copy(text);
}

void __stdcall DescribeGosubAction(const XPrimParam *param, cITSObjectSelector *, cIGZString *out)
{
    cRZString text(*out);
    text += "(";
    AppendValueName(text, kGosubActions, param->Word(4));
    text += ")";
    out->Copy(text);
}

void __stdcall DescribeFind5WorstMotives(const XPrimParam *param, cITSObjectSelector *, cIGZString *out)
{
    cRZString text(*out);
    text += "(";
    AppendValueName(text, kMotiveOwners, param->Word(8));
    text += " lowest ";
    AppendValueName(text, kMotiveSearchTypes, param->Word(0xa));
    text += " into temps 0-4";
    text += ")";
    out->Copy(text);
}

void __stdcall DescribeSnap(const XPrimParam *param, cITSObjectSelector *, cIGZString *out)
{
    enum SnapTarget : uint16_t { kSlotInStackParam = 0, kSlotNumber = 3, kGlobalSlot = 4 }; // those that name a slot
    const uint16_t target = param->Word(6);
    const uint16_t flags = param->Word(8);

    cRZString text(*out);
    text += "(";
    AppendValueName(text, kSnapTargets, target);
    if (target == kSlotInStackParam || target == kSlotNumber || target == kGlobalSlot) {
        if (flags & 8) text += " to slot in temp 0";
        else AppendFormat(text, " %d", static_cast<int16_t>(param->Word(4)));
    }
    if (param->Word(0xe) == 1) text += ", from slot in temp 1";
    if (flags & 2) text += ", ask person to move";
    if (flags & 0x10) text += ", TEST ONLY";
    text += ")";
    out->Copy(text);
}

void __stdcall DescribeUserEvent(const XPrimParam *param, cITSObjectSelector *, cIGZString *out, uint32_t)
{
    const uint8_t flags = param->Byte(8);

    cRZString text(*out);
    text += "(";
    if (flags & 1) {
        text += "show stack obj";
        switch (param->Byte(7)) {
        case 1: text += ", far"; break;
        case 2: text += ", mid"; break;
        case 3: text += ", near"; break;
        }
        text += " zoom";
        if (!(flags & 0x40)) text += ", slow down";
        if (flags & 8) text += ", center";
        if (flags & 0x20) text += ", using timeout in temp 0";
        else AppendFormat(text, ", using timeout of %d", param->Word(4));
    } else {
        text += "un-show stack obj";
    }
    text += ")";
    out->Copy(text);
}

void __stdcall DescribeLoco(const XPrimParam *param, cITSObjectSelector *, cIGZString *out, uint32_t)
{
    const uint16_t action = param->Word(4); // 0 and 1 pop, the others push the group with the number below

    cRZString text(*out);
    text += "(";
    if (action == 0) {
        text += "Pop all entries from Stack.";
    } else if (action == 1) {
        text += "Pop last entry from Stack.";
    } else {
        const uint8_t scope = param->Byte(6);
        AppendFormat(text, "Push group #%d onto Stack", action - 1);
        text += " ,getting group from ";
        if (scope & 4) text += "Global.";
        else if (scope & 2) text += "SemiGlobal.";
        else text += "Private.";
    }
    text += ")";
    out->Copy(text);
}

void __stdcall DescribeTokenFlags(const XPrimParam *param, cIGZString *out)
{
    enum TokenFlag : uint8_t { kVisible = 1, kMemory = 2, kShopping = 8 };
    // Five bits each, across two bytes: which flags count, and what they must be.
    const uint32_t asked = param->Byte(0xd) >> 2 & 0x1f;
    const uint32_t wanted = (param->Byte(0xd) & 3) << 3 | (param->Byte(4) >> 4 & 3);

    out->Erase(0, 0xffffffff);
    if (asked & kVisible) out->Append(cRZString(wanted & kVisible ? "visible " : "hidden "));
    // ORIGINAL-BUG: the word for memories follows the visible flag, not their own (0x44137f, 0x441390).
    if (asked & kMemory) out->Append(cRZString(wanted & kVisible ? "memory " : "non-memory "));
    if (asked & kShopping) out->Append(cRZString(wanted & kShopping ? "shopping " : "non-shopping "));
}

} // namespace edith

// ---- the name of a variable ----

namespace {

using namespace edith;

// Whose data an operand is, as the string set kDataOwners names them: those whose variables have names.
enum DataOwner : int16_t {
    kMyAttribute = 0x00,
    kStackObjectAttribute = 0x01,
    kMySemiAttribute = 0x02,
    kMy = 0x03,
    kStackObject = 0x04,
    kStackObjectSemiAttribute = 0x05,
    kGlobal = 0x06,
    kLiteral = 0x07,
    kParameter = 0x09,
    kCheckTreeAdRange = 0x0c,
    kMyMotive = 0x0e,
    kStackObjectMotive = 0x0f,
    kMyPersonData = 0x12,
    kStackObjectPersonData = 0x13,
    kStackObjectDefinition = 0x15,
    kRoom = 0x17,
    kNeighbor = 0x18,
    kLocal = 0x19,
    kConstant = 0x1a,
    kCheckTreeAdPersonality = 0x1c,
    kCheckTreeAdMinimum = 0x1d,
    kNeighborPersonData = 0x20,
    kJob = 0x21,
    kNeighborhood = 0x22,
    kStackObjectFunction = 0x23,
    kMyTypeAttribute = 0x24,
    kStackObjectTypeAttribute = 0x25,
    kNeighborDefinition = 0x26,
    kToken = 0x27,
    kStackObjectToken = 0x28,
    kMyArrayIndex = 0x29,
    kStackObjectArrayIndex = 0x2a,
    kMyArrayData = 0x2b,
    kStackObjectArrayData = 0x2c,
    kMyArrayElement = 0x2d,
    kStackObjectArrayElement = 0x2e,
    kConstantAtTemp = 0x2f,
    kStackObjectMasterDefinition = 0x33,
};

constexpr uint32_t kTreePropertiesType = 0x54505250; // 'TPRP'
constexpr uint32_t kTreePropertiesIid = 0x1b36c827;

cITSSimSystem *SimSystem() { return static_cast<cITSSimSystem *>(GetCachedSingletonC()); }

// The set that names an owner's variables, and the group it is in; no set, or no group: they have no names.
struct NameSource {
    uint16_t set = 0;
    uint32_t group = SetString::kBehaviorGroup;
};

// The described object's trees, or without one those the operand is in.
cITSBehavior *BehaviorOf(cITSObjectSelector *described, cITSBehavior *behavior)
{
    return described ? described->GetBehavior() : behavior;
}

NameSource Private(StringSet set, cITSBehavior *behavior) { return {set, behavior->GetPrivateGroup()}; }

NameSource SemiGlobal(StringSet set, cITSBehavior *behavior)
{
    cITSObjectFileRef *const source = behavior->GetSemiGlobalSource();
    return {set, source ? source->GetGroup() : 0};
}

NameSource FindNames(int16_t owner, cITSBehavior *behavior)
{
    cITSBehavior *const mine = BehaviorOf(ts2_rva_10da958, behavior);
    cITSBehavior *const stackObjects = BehaviorOf(ts2_rva_10da954, behavior);
    switch (owner) {
    case kMyAttribute: return Private(kAttributes, mine);
    case kStackObjectAttribute: return Private(kAttributes, stackObjects);
    case kMySemiAttribute: return SemiGlobal(kAttributes, mine);
    case kStackObjectSemiAttribute: return SemiGlobal(kAttributes, stackObjects);
    case kMyTypeAttribute: return Private(kTypeAttributes, mine);
    case kStackObjectTypeAttribute: return Private(kTypeAttributes, stackObjects);
    case kMyArrayIndex:
    case kMyArrayData:
    case kMyArrayElement: return Private(kObjectArrays, mine);
    case kStackObjectArrayIndex:
    case kStackObjectArrayData:
    case kStackObjectArrayElement: return Private(kObjectArrays, stackObjects);
    case kMy:
    case kStackObject: return {kObjectData};
    case kGlobal: return {kGlobalNames};
    case kCheckTreeAdRange:
    case kMyMotive:
    case kStackObjectMotive:
    case kCheckTreeAdPersonality:
    case kCheckTreeAdMinimum: return {kMotives};
    case kMyPersonData:
    case kStackObjectPersonData:
    case kNeighborPersonData: return {kPersonData};
    case kStackObjectDefinition:
    case kNeighborDefinition:
    case kStackObjectMasterDefinition: return {kDefinitionData};
    case kRoom: return {kRoomData};
    case kNeighbor: return {kNeighborData};
    case kJob: return {kJobData};
    case kNeighborhood: return {kNeighborhoodData};
    case kStackObjectFunction: return {kStackObjectFunctions};
    case kToken:
    case kStackObjectToken: return {kTokenProperties};
    default: return {};
    }
}

// The name the tree's author gave a parameter or a local; empty without one.
void FindTreeVariableName(cITSBehavior *behavior, uint32_t treeId, bool isLocal, uint32_t index, cRZString &name)
{
    cRZAutoRefCount<cITSTreeProperties> properties;
    SimSystem()->GetObjectResource(behavior, kTreePropertiesType, treeId, kTreePropertiesIid, properties.AsPPVoid());
    if (properties.Get()) properties.Get()->GetName(isLocal, static_cast<int16_t>(index), &name);
}

bool FindConstants(cITSBehavior *behavior, uint16_t tableId, cRZAutoRefCount<cITSTreeConstants> &constants)
{
    return SimSystem()->GetObjectResource(behavior, cTSTreeConstants::kClassId, tableId, cITSTreeConstants::kIid,
                                          constants.AsPPVoid());
}

} // namespace

bool cEdithLanguage::DescribeConstant(cITSBehavior *behavior, uint32_t id, cIGZString *out)
{
    uint16_t tableId;
    int32_t index;
    cRZAutoRefCount<cITSTreeConstants> constants;
    if (!DecodeBconConst(id, &tableId, &index) || !FindConstants(behavior, tableId, constants)) return false;
    cRZString table, text;
    constants.Get()->GetName(&table);
    if (cITSTreeConstant *const constant = constants.Get()->GetConstant(index)) {
        const cIGZString *const name = constant->GetName();
        const int16_t value = constant->GetValue();
        text.Sprintf("#%s %s (%i)", table.ToChar(), name->ToChar(), value);
    } else {
        text.Sprintf("#%s %d", table.ToChar(), index);
    }
    out->Append(text);
    return true;
}

bool cEdithLanguage::DescribeConstantAtTemp(cITSBehavior *behavior, uint32_t id, cIGZString *out)
{
    uint16_t tableId, tempIndex;
    cRZAutoRefCount<cITSTreeConstants> constants;
    if (!DecodeBconTemp(id, &tableId, &tempIndex) || !FindConstants(behavior, tableId, constants)) return false;
    cRZString table, text;
    constants.Get()->GetName(&table);
    text.Sprintf("#%s of Temp %d", table.ToChar(), static_cast<int16_t>(tempIndex));
    out->Append(text);
    return true;
}

void cEdithLanguage::DescribeOperand(cITSBehavior *behavior, uint32_t owner, uint32_t index, cIGZString *out, uint32_t treeId,
                                     bool hideOwner)
{
    const int16_t dataOwner = static_cast<int16_t>(owner);
    cRZString ownerName;
    if (dataOwner != kLiteral) {
        const SetString name(kDataOwners, owner);
        if (name.IsLoaded()) {
            ownerName.Append(name.Text());
            ownerName += " ";
        } else {
            ownerName.Sprintf("owner %d ", dataOwner);
        }
    }

    // Constants and the tree's own variables go by their name alone.
    switch (dataOwner) {
    case kParameter:
    case kLocal: {
        cRZString name;
        FindTreeVariableName(behavior, treeId, dataOwner == kLocal, index, name);
        if (name.IsEmpty()) break;
        out->Append(name);
        return;
    }
    case kConstant:
        if (DescribeConstant(behavior, index, out)) return;
        break;
    case kConstantAtTemp:
        if (DescribeConstantAtTemp(behavior, index, out)) return;
        break;
    }

    const NameSource names = FindNames(dataOwner, behavior);
    if (!hideOwner) out->Append(ownerName);
    if (names.set && names.group) {
        const SetString name(names.set, index, names.group);
        if (!name.Text().IsEmpty()) {
            out->Append(name.Text());
            return;
        }
    }
    cRZString numbered;
    numbered.Sprintf("%s%d", out->ToChar(), static_cast<int16_t>(index));
    *out = numbered;
}
