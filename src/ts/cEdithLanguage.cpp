#include "ts/cEdithLanguage.h"

#include "ifaces/GscObjectDefTable.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "simantics/PrimExpression.h"
#include "simantics/cTSBehavior.h"
#include "simantics/cTSBehaviorNode.h"
#include "simantics/cTSBehaviorTree.h"
#include "ts/cEdithLanguageFormattersL0.h"
#include "ts/cEdithLanguageFormattersL1A.h"
#include "ts/cEdithLanguageFormattersL1AText.h"
#include "ts/cEdithLanguageFormattersL1B.h"
#include "ts/cTSSimSystem.h"

#include <new>

namespace {

// The primitives by their opcode, those told apart here (simantics/SimAnticsParams.h has all).
enum PrimitiveOpcode : int16_t {
    kIdle = 0x00,
    kGenericSimCall = 0x01,
    kExpression = 0x02,
    kFindBestAction = 0x03,
    kUpdate = 0x07,
    kRandom = 0x08,
    kTutorial = 0x0a,
    kDistanceTo = 0x0b,
    kDirectionTo = 0x0c,
    kPushInteraction = 0x0d,
    kFindFunctionalObject = 0x0e,
    kTreeBreak = 0x0f,
    kFindGoodLocation = 0x10,
    kIdleForInput = 0x11,
    kKillObject = 0x12,
    kMakeNewCharacter = 0x13,
    kCallFunctionalTree = 0x14,
    kTurnTowards = 0x16,
    kPlaySound = 0x17,
    kAlterBudget = 0x19,
    kNewRelationship = 0x1a,
    kGotoRelative = 0x1b,
    kCallNamedTree = 0x1c,
    kSetMotiveDelta = 0x1d,
    kGosubAction = 0x1e,
    kSetToNext = 0x1f,
    kTestObjectType = 0x20,
    kFind5WorstMotives = 0x21,
    kUIEffect = 0x22,
    kUserEvent = 0x23,
    kDialog = 0x24,
    kTestInteractingWith = 0x25,
    kCreateObject = 0x2a,
    kGotoRoutingSlot = 0x2d,
    kSnap = 0x2e,
    kKillSounds = 0x30,
    kNotifyStackObject = 0x31,
    kMakeActionString = 0x32,
    kManageInventory = 0x33,
    kAnimateObj = 0x69,
    kAnimateSim = 0x6a,
    kAnimateOverlay = 0x6b,
    kAnimateStop = 0x6c,
    kMaterialChange = 0x6d,
    kLookAt = 0x6e,
    kChangeLight = 0x6f,
    kEffect = 0x70,
    kSnapInto = 0x71,
    kLoco = 0x72,
    kDebug = 0x73,
    kNewReach = 0x74,
    kAge = 0x75,
    kArrayOperation = 0x76,
    kMessage = 0x77,
    kRayTrace = 0x78,
    kChangeOutfit = 0x79,
    kOnTimer = 0x7a,
    kCinematic = 0x7b,
    kSatisfyWant = 0x7c,
    kFollowSim = 0x7d,
    kLuaScript = 0x7e,
};
constexpr int16_t kFirstTreeOpcode = 0x100; // from here on an opcode is the id of a tree that is called

// The kinds of trees and tables, as cITSSimSystem::GetKindForId numbers them.
enum TreeKind : int16_t { kGlobalKind = 1, kPrivateKind = 2, kSemiGlobalKind = 3 };

// The scope of a table in an operand, and the id of each scope's first table.
enum TableScope : uint32_t { kPrivateScope = 0, kSemiGlobalScope = 1, kGlobalScope = 2 };
constexpr uint32_t kFirstTable[] = {0x1000, 0x2000, 0x100};

// A table as operands name it.
struct TableNumber {
    uint32_t scope;
    int16_t number; // counted from the scope's first table

    bool Find(uint32_t tableId) // false: a table of no known scope
    {
        cITSSimSystem *const system = static_cast<cITSSimSystem *>(GetCachedSingletonC());
        const uint32_t kind = system->GetKindForId(tableId);
        switch (static_cast<int16_t>(kind)) {
        case kGlobalKind: scope = kGlobalScope; break;
        case kPrivateKind: scope = kPrivateScope; break;
        case kSemiGlobalKind: scope = kSemiGlobalScope; break;
        default: return false;
        }
        number = static_cast<int16_t>(tableId - system->GetBaseIdForKind(kind));
        return true;
    }
};

// Whether a generic Sim call always succeeds.
bool AlwaysSucceeds(int16_t simCall)
{
    switch (simCall) {
    case 0x04: case 0x05: case 0x06: case 0x07: case 0x29: case 0x2b: case 0x2e: case 0x2f: case 0x31: case 0x34: case 0x35:
    case 0x3b: case 0x3c: case 0x3d: case 0x43: case 0x44: case 0x45: case 0x46: case 0x47:
        return false;
    default: return simCall >= 0 && simCall <= 0x4b;
    }
}

// Whether an expression only writes: the comparisons answer by the exit they take.
bool IsAssignment(uint8_t expressionOperator)
{
    switch (expressionOperator) {
    case kExprGreater:
    case kExprLess:
    case kExprEqual:
    case kExprTestBit:
    case kExprIncrementLess:
    case kExprGreaterEqual:
    case kExprLessEqual:
    case kExprNotEqual:
    case kExprDecrementGreater: return false;
    default: return true;
    }
}

// UNKNOWN: what the four dialog kinds are for which 0x44ad90 answers true: they always leave by the true exit.
bool HasOneAnswer(uint8_t dialogKind) { return dialogKind == 0 || dialogKind == 3 || dialogKind == 4 || dialogKind == 8; }

// The object with this id into `held`, unless it is there already.
void HoldObject(cITSObjectSelector *&held, uint32_t guid)
{
    if (held && held->GetGUID() == guid) return;
    held = guid ? static_cast<cITSObjectSelector *>(TSGlobals()->GetObjectDefTable()->FindRecord(guid)) : nullptr;
}

// What the string set calls the value.
void CopyValueName(edith::StringSet set, uint32_t value, cIGZString *out)
{
    const edith::SetString name(set, value);
    if (name.IsLoaded()) out->Copy(name.Text());
    else out->FromChar("unknown");
}

// Appends whose tree a node calls. False: it runs a primitive.
bool AppendTreeScope(cITSSimSystem &system, uint32_t opcode, cIGZString &out)
{
    uint32_t scope; // of the behavior strings, which start with the three
    switch (static_cast<int16_t>(system.GetKindForId(opcode))) {
    case kPrivateKind: scope = 0; break;
    case kGlobalKind: scope = 1; break;
    case kSemiGlobalKind: scope = 2; break;
    default: return false;
    }
    edith::AppendValueName(out, edith::kBehaviorStrings, scope);
    return true;
}

const char *AgeName(uint8_t age)
{
    switch (age) {
    case 1: return "Child";
    case 2: return "Toddler";
    case 3: return "Teen";
    case 4: return "Elder";
    case 0xd: return "Baby";
    case 0xe: return "Young Adult";
    default: return "Adult";
    }
}

// What the operands of a primitive without a describer of its own mean. False: it is not one of these.
bool AppendSimpleOperands(int16_t opcode, const XPrimParam &param, edith::NodeText &text)
{
    switch (opcode) {
    case kIdle:
        text += "(for ticks in ";
        text.AppendOperand(edith::kOwnerParameter, param.Word(4));
        text += ")";
        break;
    case kRandom:
        text += "(";
        text.AppendOperand(param.Word(6), param.Word(4));
        text += ":=random from 0 to <";
        text.AppendOperand(param.Word(0xa), param.Word(8));
        text += ")";
        break;
    case kTreeBreak:
        if (param.Byte(8) & 1) {
            text += "(IGNORE IN RELEASE)";
            break;
        }
        text += "(if ";
        text.AppendOperand(param.Word(6), param.Word(4));
        text += "!=0)";
        break;
    case kIdleForInput:
        text += "(";
        if (param.Byte(8) & 1) {
            text += "Handle Sub Queue Interactions";
        } else {
            text += "for ticks in ";
            text.AppendOperand(edith::kOwnerParameter, param.Word(4));
            text += param.Word(6) ? ", allow push" : ", do not allow push";
        }
        text += ")";
        break;
    case kTestInteractingWith: text += "(me with stack obj.)"; break;
    case kKillSounds: text += param.Word(4) ? "(of stack object)" : "(of me)"; break;
    case kNotifyStackObject: text += "(...)"; break;
    case kAge:
        text += " ((";
        if (param.Byte(5) & 1) {
            text += "Expect Age in Temp 0";
        } else {
            text += "Set Age to ";
            text += AgeName(param.Byte(4));
        }
        text += "))";
        break;
    default: return false;
    }
    return true;
}

// How the results of a tree are kept, for one whose results are.
void AppendCaching(cITSBehaviorTree &tree, cIGZString &out)
{
    enum TreeFlag : uint8_t { kIsCacheable = 8, kIgnoresStackObject = 0x10 };
    constexpr unsigned kTemps = 8;
    const uint8_t flags = tree.GetFlags();
    if (!(flags & kIsCacheable)) return;

    cRZString text(" [Cacheable");
    if (flags & kIgnoresStackObject) text += ". Ignore stack object in cache key";
    if (const uint8_t temps = tree.GetCacheFlags()) { // those in the key, a bit each
        text += ". Temps:";
        for (unsigned temp = 0; temp < kTemps; ++temp) {
            if (!(temps >> temp & 1)) continue;
            cRZString number;
            number.Sprintf(" %d", temp);
            text.Append(number);
        }
    }
    text += "]";
    out.Append(text);
}

} // namespace

cEdithLanguage *cEdithLanguage::Create()
{
    return new (std::nothrow) cEdithLanguage;
}

cEdithLanguage::~cEdithLanguage() noexcept
{
    mObject = nullptr;
}

bool cEdithLanguage::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kIid) return false;
    *out = static_cast<cIEdithLanguage *>(this);
    AddRef();
    return true;
}

uint32_t cEdithLanguage::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

bool cEdithLanguage::SetObject(cITSObjectSelector *object)
{
    mObject = object;
    return true;
}

// ---- questions about a node ----

bool cEdithLanguage::DoesTurnAlwaysSucceed(uint16_t what)
{
    return what < 1 || what > 3;
}

bool cEdithLanguage::CheckNode(cITSBehaviorNode *node)
{
    XPrimParam buffer;
    const XPrimParam *const param = node->CopyParamTo(&buffer);
    switch (static_cast<int16_t>(node->GetOpcode())) {
    case kGenericSimCall: return AlwaysSucceeds(static_cast<int16_t>(param->Word(4)));
    case kExpression: return IsAssignment(param->Byte(9));
    case kIdleForInput: return (param->Byte(8) & 1) == 0;
    case kTurnTowards: return DoesTurnAlwaysSucceed(param->Word(4));
    case kNewRelationship: return (param->Byte(5) & 1) == 0;
    case kDialog: return HasOneAnswer(param->Byte(9)) || (param->Byte(0xb) & 1) != 0;
    case kArrayOperation: return param->Byte(5) != 10;
    case kIdle:
    case kUpdate:
    case kRandom:
    case kDistanceTo:
    case kDirectionTo:
    case kTreeBreak:
    case kPlaySound:
    case kSetMotiveDelta:
    case kFind5WorstMotives:
    case kUIEffect:
    case kUserEvent:
    case kKillSounds:
    case kNotifyStackObject:
    case kMakeActionString:
    case kAnimateObj:
    case kAnimateOverlay:
    case kAnimateStop:
    case kMaterialChange:
    case kChangeLight:
    case kEffect:
    case kLoco:
    case kDebug:
    case kAge:
    case kChangeOutfit:
    case kOnTimer: return true;
    default: return false;
    }
}

bool cEdithLanguage::CanNodeTakeTime(cITSBehaviorNode *node)
{
    switch (static_cast<int16_t>(node->GetOpcode())) {
    case kIdle:
    case kIdleForInput:
    case kCallFunctionalTree:
    case kTurnTowards:
    case kGotoRelative:
    case kCallNamedTree:
    case kGosubAction:
    case kUserEvent:
    case kDialog:
    case kGotoRoutingSlot:
    case kAnimateSim:
    case kNewReach:
    case kFollowSim: return true;
    default: return false;
    }
}

// ---- constants (BCON) in operands ----

// A constant, from the top: bit 6 of the table's number, two bits of scope, bits 0 to 5 of the number, seven bits of
// index. One whose index is in a temp: three bits of scope, ten of the table's number, three for which temp.

bool cEdithLanguage::DecodeBconConst(uint32_t id, uint16_t *tableId, int32_t *index)
{
    const uint32_t scope = id >> 13 & 3;
    if (scope > kGlobalScope) return false;
    *tableId = static_cast<uint16_t>(kFirstTable[scope] | (id >> 9 & 0x40) | (id >> 7 & 0x3f));
    *index = static_cast<int32_t>(id & 0x7f);
    return true;
}

bool cEdithLanguage::EncodeBconConst(uint32_t tableId, int32_t index, uint16_t *id)
{
    TableNumber table;
    if (!table.Find(tableId) || table.number >= 0x80 || index >= 0x80) return false;
    *id = static_cast<uint16_t>((table.number & 0x40) << 9 | table.scope << 13 | (table.number & 0x3f) << 7 | (index & 0x7f));
    return true;
}

bool cEdithLanguage::DecodeBconTemp(uint32_t id, uint16_t *tableId, uint16_t *tempIndex)
{
    const uint32_t scope = id >> 13 & 7;
    if (scope > kGlobalScope) return false;
    *tableId = static_cast<uint16_t>(kFirstTable[scope] + (id >> 3 & 0x3ff));
    *tempIndex = static_cast<uint16_t>(id & 7);
    return true;
}

bool cEdithLanguage::EncodeBconTemp(uint32_t tableId, uint32_t tempIndex, uint16_t *id)
{
    TableNumber table;
    if (!table.Find(tableId) || table.number >= 0x400) return false;
    *id = static_cast<uint16_t>(table.scope << 13 | (table.number & 0x3ff) << 3 | (tempIndex & 7));
    return true;
}

// ---- what the descriptions ask ----

uint32_t cEdithLanguage::GetValueStringSet(uint32_t owner, uint32_t index, uint32_t, uint32_t)
{
    // UNKNOWN: what most of the variables 0x449f90 knows are; the numbers are the string sets' in the game's text.
    switch (static_cast<int16_t>(owner)) {
    case 3: // an object's data
    case 4:
        switch (static_cast<int16_t>(index)) {
        case 0x05: return 0xd0;
        case 0x08: return 0x8e;
        case 0x0d:
        case 0x67: return 0xe5;
        case 0x22: return 0x200;
        case 0x28: return 0xd6;
        case 0x2a: return 0xca;
        case 0x2b: return 0xcb;
        case 0x3f: return 0xfb;
        case 0x45: return 0xfd;
        case 0x52: return 0x10e;
        case 0x62: return 0x205;
        }
        return 0;
    case 6: return static_cast<int16_t>(index) == 0x14 ? 0x89 : 0; // global data
    case 0x12: // a Sim's data
    case 0x13:
    case 0x1e:
    case 0x20:
        switch (static_cast<int16_t>(index)) {
        case 0x1e: return 0xb2;
        case 0x44: return 0x201;
        case 0x51: return 0x8f;
        case 0x54: return 0x206;
        case 0x9e: return 0x202;
        case 0x9f: return 0x204;
        case 0xae: return 0xff;
        case 0xe2: return 0x2bd;
        case 0xe3: return 0x2be;
        }
        return 0;
    case 0x15: // an object definition's data
    case 0x26:
    case 0x33:
        switch (static_cast<int16_t>(index)) {
        case 0x27: return 0xcd;
        case 0x28: return 0xce;
        case 0xd2: return 0x89;
        }
        return 0;
    default: return 0;
    }
}

void cEdithLanguage::SetDescribedObject(uint32_t guid) { HoldObject(ts2_rva_10da958, guid); }
void cEdithLanguage::SetDescribedStackObject(uint32_t guid) { HoldObject(ts2_rva_10da954, guid); }

// ---- names and descriptions ----

void cEdithLanguage::GetTreeTypeName(int32_t type, cIGZString *out) { CopyValueName(edith::kTreeTypes, type, out); }
void cEdithLanguage::GetPrimitiveName(uint32_t opcode, cIGZString *out) { CopyValueName(edith::kPrimitives, opcode, out); }

void cEdithLanguage::DescribePrimitive(cITSBehavior *behavior, uint32_t, cITSBehaviorNode *node, cIGZString *out)
{
    const uint16_t opcode = node->GetOpcode();
    if (opcode == kExpression) return;
    cRZString name;
    behavior->GetTreeName(opcode, &name);
    out->Erase(0, 0xffffffff);
    cITSSimSystem *const system = static_cast<cITSSimSystem *>(GetCachedSingletonC());
    if (!system) return;
    if (AppendTreeScope(*system, opcode, *out)) return;
    if (opcode == kLuaScript) {
        XPrimParam param;
        node->CopyParamTo(&param);
        const uint8_t scope = param.Byte(8);
        out->Append(cRZString(scope & 2 ? "Private " : scope & 4 ? "Semi-Global " : "Global "));
        out->Append(name);
        out->Append(cRZString(":"));
        return;
    }
    out->Append(name);
}

void cEdithLanguage::DescribeNode(cITSBehavior *behavior, uint32_t treeId, cITSBehaviorNode *node, cIGZString *out)
{
    const uint16_t opcode = node->GetOpcode();
    if (opcode != kExpression) { // whose operands say it all
        cRZString name;
        behavior->GetTreeName(opcode, &name);
        out->FromChar("");
        if (auto *const system = static_cast<cITSSimSystem *>(GetCachedSingletonC())) AppendTreeScope(*system, opcode, *out);
        out->Append(name);
        out->Append(" ");
    }
    DescribeOperands(node, out, treeId);
    if (auto *const called = static_cast<cITSBehaviorTree *>(behavior->GetTree(opcode))) AppendCaching(*called, *out);
}

void cEdithLanguage::DescribeOperands(cITSBehaviorNode *node, cIGZString *out, uint32_t treeId)
{
    constexpr uint32_t kUnset = 0xffffffff;
    XPrimParam param;
    node->CopyParamTo(&param);
    cITSObjectSelector *const object = mObject.Get();
    if (!object || !object->GetBehavior()) return;
    const int16_t opcode = static_cast<int16_t>(node->GetOpcode());
    if (opcode < kFirstTreeOpcode && param.Dword(4) == kUnset && param.Dword(8) == kUnset) return;

    switch (opcode) {
    case kGenericSimCall: return edith::DescribeGenericSimCall(&param, object, out);
    case kExpression: return edith::DescribeExpression(*this, param, object, out, treeId);
    case kFindBestAction: return edith::DescribeFindBestAction(&param, object, out);
    case kUpdate: return edith::DescribeUpdate(&param, object, out);
    case kTutorial: return edith::DescribeTutorial(&param, object, out);
    case kDistanceTo: return edith::DescribeDistanceTo(*this, &param, object, out, treeId);
    case kDirectionTo: return edith::DescribeDirectionTo(*this, param, object, out, treeId);
    case kPushInteraction: return edith::DescribePushInteraction(*this, &param, object, out, treeId);
    case kFindFunctionalObject: return edith::DescribeFindFunctionalObject(*this, param, object, out, treeId);
    case kFindGoodLocation: return edith::DescribeFindGoodLocation(*this, param, object, out, treeId);
    case kKillObject: return edith::DescribeKillObject(&param, object, out);
    case kMakeNewCharacter: return edith::DescribeMakeNewCharacter(*this, param, object, out, treeId);
    case kCallFunctionalTree: return edith::DescribeCallFunctionalTree(&param, object, out);
    case kTurnTowards: return edith::DescribeTurnTowards(&param, object, out);
    case kPlaySound: return edith::DescribePlaySound(&param, object, out);
    case kAlterBudget: return edith::DescribeAlterBudget(*this, &param, object, out, treeId);
    case kNewRelationship: return edith::DescribeNewRelationship(*this, &param, object, out, treeId);
    case kGotoRelative: return edith::DescribeGotoRelative(&param, object, out);
    case kCallNamedTree: return edith::DescribeCallNamedTree(*this, param, object, out, treeId);
    case kSetMotiveDelta: return edith::DescribeSetMotiveDelta(*this, &param, object, out, treeId);
    case kGosubAction: return edith::DescribeGosubAction(&param, object, out);
    case kSetToNext: return edith::DescribeSetToNext(*this, &param, object, out, treeId);
    case kTestObjectType: return edith::DescribeTestObjectType(*this, &param, object, out, treeId);
    case kFind5WorstMotives: return edith::DescribeFind5WorstMotives(&param, object, out);
    case kUIEffect: return edith::DescribeUIEffect(*this, param, object, out, treeId);
    case kUserEvent: return edith::DescribeUserEvent(&param, object, out, treeId);
    case kDialog: return edith::DescribeDialog(*this, param, object, out, treeId);
    case kCreateObject: return edith::DescribeCreateObject(*this, param, object, out, treeId);
    case kGotoRoutingSlot: return edith::DescribeGotoRoutingSlot(*this, param, object, out, treeId);
    case kSnap: return edith::DescribeSnap(&param, object, out);
    case kMakeActionString: return edith::DescribeMakeActionString(*this, &param, object, out, treeId);
    case kManageInventory: return edith::DescribeManageInventory(*this, &param, object, out, treeId);
    case kAnimateObj: return edith::DescribeAnimateObject(*this, param, object, out, treeId);
    case kAnimateSim: return edith::DescribeAnimateSim(*this, &param, object, out, treeId);
    case kAnimateOverlay: return edith::DescribeAnimateOverlay(*this, param, object, out, treeId);
    case kAnimateStop: return edith::DescribeAnimateStop(*this, param, object, out, treeId);
    case kMaterialChange: return edith::DescribeMaterialChange(*this, param, object, out, treeId);
    case kLookAt: return edith::DescribeLookAt(*this, &param, object, out, treeId);
    case kChangeLight: return edith::DescribeChangeLight(*this, &param, object, out, treeId);
    case kEffect: return edith::DescribeEffect(*this, &param, object, out, treeId);
    case kSnapInto: return edith::DescribeSnapInto(*this, param, object, out, treeId);
    case kLoco: return edith::DescribeLoco(&param, object, out, treeId);
    case kDebug: return edith::DescribeDebug(*this, param, object, out, treeId);
    case kNewReach: return edith::DescribeNewReach(*this, &param, object, out, treeId);
    case kArrayOperation: return edith::DescribeArrayOperation(*this, param, object, out, treeId);
    case kMessage: return edith::DescribeMessage(*this, &param, object, out, treeId);
    case kRayTrace: return edith::DescribeRayTrace(*this, param, object, out, treeId);
    case kChangeOutfit: return edith::DescribeChangeOutfit(*this, &param, object, out, treeId);
    case kOnTimer: return edith::DescribeOnTimer(*this, param, object, out, treeId);
    case kCinematic: return edith::DescribeCinematic(*this, &param, object, out, treeId);
    case kSatisfyWant: return edith::DescribeSatisfyWant(*this, &param, object, out, treeId);
    case kFollowSim: return edith::DescribeFollowSim(*this, &param, object, out, treeId);
    case kLuaScript: return edith::DescribeLuaScript(*this, &param, object, out, treeId);
    default: break;
    }
    edith::NodeText text(*this, object, treeId, *out);
    if (AppendSimpleOperands(opcode, param, text)) out->Copy(text.Text());
    else edith::DescribeTreeCall(*this, param, object, out, static_cast<uint16_t>(opcode), treeId);
}
