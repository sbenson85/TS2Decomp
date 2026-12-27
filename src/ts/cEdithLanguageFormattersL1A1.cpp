// The describers of the primitives that move, ask about and change sims and objects: opcodes 0x0b to 0x33.
#include "simantics/SimAnticsParams.h"
#include "simantics/cTSBehavior.h"
#include "ts/cEdithLanguage.h"
#include "ts/cEdithLanguageFormattersL1A.h"
#include "ts/cEdithLanguageFormattersL1AText.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSString.h"

namespace edith {

void DescribeDistanceTo(cEdithLanguage &language, const XPrimParam *param, cITSObjectSelector *object, cIGZString *out, uint32_t treeId)
{
    constexpr uint32_t kMyObjectId = 0x0b;

    NodeText text(language, object, treeId, *out);
    text += "(";
    text.AppendOperand(kOwnerTemp, param->Word(4));
    text += " := distance from ";
    if (param->Byte(6) & 1) text.AppendOperand(param->Byte(7), param->Word(8));
    else text.AppendOperand(kOwnerMy, kMyObjectId);
    text += " to stack obj";
    if (param->Byte(0xa) & 2) text += " in 1/100ths of a tile";
    text += ")";
    out->Copy(text.Text());
}

void DescribePushInteraction(cEdithLanguage &language, const XPrimParam *param, cITSObjectSelector *object, cIGZString *out,
                             uint32_t treeId)
{
    const uint8_t flags = param->Byte(7);
    const uint8_t moreFlags = param->Byte(0x12);

    NodeText text(language, object, treeId, *out);
    if (flags & 0x10) {
        text += "getting interaction # from ";
        text.AppendOperand(param->Byte(9), param->Word(0xa));
        text += " of ";
    }
    if (moreFlags & 2) text += "getting interaction # from results of last FBA call ";
    else text.AppendFormat("#%d of ", param->Byte(4));
    text.AppendOperand(flags & 2 ? kOwnerLocal : kOwnerParameter, param->Byte(5));
    text += " onto the stack object's queue, ";
    text.AppendValue(kInteractionPriorities, param->Byte(6));
    if (flags & 1) {
        text += ", use icon from ";
        text.AppendOperand(kOwnerLocal, param->Byte(8));
    } else if (moreFlags & 4) {
        text += ", use Icon from selector GUID in temp4/5";
    }
    if (moreFlags & 8) text += ", Getting Icon Index from Temp6";
    else text.AppendFormat(", Icon Index is %d ", param->Byte(0x13));
    if (flags & 4) text += ", continue as current";
    if (flags & 8) text += ", use name";
    if (flags & 0x20) text += ", Force run check tree";
    if (moreFlags & 1) text += ", Passing first 4 params in";
    if (flags & 0x40) {
        text += ", Linking to interaction with ID in ";
        text.AppendOperand(param->Byte(0xc), param->Word(0xd));
    }
    if (flags & 0x80) {
        text += ", Returing ID in ";
        text.AppendOperand(param->Byte(0xf), param->Word(0x10));
    }
    text += ")";
    out->Copy(text.Text());
}

void DescribeAlterBudget(cEdithLanguage &language, const XPrimParam *param, cITSObjectSelector *object, cIGZString *out, uint32_t treeId)
{
    const uint8_t flags = param->Byte(8);
    const bool testsOnly = (flags & 1) != 0;
    const bool adds = (flags & 2) != 0;
    const bool amountInTemps = (flags & 8) != 0;

    NodeText text(language, object, treeId, *out);
    text += "(";
    if (testsOnly) text += "test if ";
    else text += adds ? "add " : "subtract ";
    if (amountInTemps) {
        text += "amount in temp 2 and 3";
    } else {
        uint8_t owner = param->Byte(5);
        switch (param->Byte(4)) {
        case 0: owner = kOwnerLiteral; break;
        case 1: owner = kOwnerParameter; break;
        case 2: owner = kOwnerLocal; break;
        }
        text.AppendOperand(owner, param->Word(6));
    }
    if (testsOnly) text += adds ? " may be added" : " may be subtracted";
    if (!amountInTemps) {
        if (flags & 4) text += " Multiplied by value in Temp2";
        else text.AppendFormat(" Multiplied by %d", param->Word(0xb));
    }
    text += " as ";
    text.AppendValue(kExpenseTypes, param->Byte(0xa));
    text += ")";
    out->Copy(text.Text());
}

namespace {

// The object's word for a relationship variable, or its semi-globals', or the global one; or its number.
void AppendRelationshipVariable(NodeText &text, cITSObjectSelector *object, uint8_t variable)
{
    const SetString own(kRelationshipVariables, variable, object->GetBehavior()->GetPrivateGroup());
    if (own.IsLoaded()) {
        text += own.Text();
        return;
    }
    if (cITSObjectFileRef *const semiGlobals = object->GetFileRef()) {
        const SetString semiGlobal(kRelationshipVariables, variable, semiGlobals->GetGroup());
        if (semiGlobal.IsLoaded()) {
            text += semiGlobal.Text();
            return;
        }
    }
    const SetString global(kRelationshipVariables, variable, kGlobalStrings);
    if (global.IsLoaded()) text += global.Text();
    else text.AppendFormat("variable %d", variable);
}

} // namespace

void DescribeNewRelationship(cEdithLanguage &language, const XPrimParam *param, cITSObjectSelector *object, cIGZString *out,
                             uint32_t treeId)
{
    const uint8_t flags = param->Byte(5);
    const bool failsIfTooSmall = (flags & 1) != 0;

    NodeText text(language, object, treeId, *out);
    text += " (";
    text += "Access var ";
    AppendRelationshipVariable(text, object, param->Byte(4));
    text += " of ";
    text.AppendOperand(param->Byte(6), param->Word(7));
    text += " to ";
    text.AppendOperand(param->Byte(9), param->Word(0xa));
    text += ". ";
    text += flags & 4 ? "Get value from " : "Put value into ";
    text.AppendOperand(param->Byte(0xc), param->Word(0xd));
    // ORIGINAL-BUG: the full stop that belongs here is added to a copy that is dropped (0x4441f8), so what follows runs on.
    if (failsIfTooSmall) text += "Fail if too small";
    if (flags & 2) {
        if (failsIfTooSmall) text += ", ";
        text += "Use Neighbor IDs";
    }
    text += ")";
    out->Copy(text.Text());
}

void DescribeSetMotiveDelta(cEdithLanguage &language, const XPrimParam *param, cITSObjectSelector *object, cIGZString *out,
                            uint32_t treeId)
{
    const uint8_t flags = param->Byte(7);

    NodeText text(language, object, treeId, *out);
    text += "(";
    if (flags & 1) {
        text += "clear all";
    } else {
        text.AppendOperand(kOwnerMyMotive, param->Byte(6));
        text += " += ";
        text.AppendOperand(param->Byte(4), param->Word(8));
        text += " per hr, stop at ";
        text.AppendOperand(param->Byte(5), param->Word(0xa));
    }
    if (flags & 2) text += ", Auto Clearing the Person Data Motive Decay value";
    text += ")";
    out->Copy(text.Text());
}

void DescribeSetToNext(cEdithLanguage &language, const XPrimParam *param, cITSObjectSelector *object, cIGZString *out, uint32_t treeId)
{
    // The kinds of objects that say more: of a type, or related to the object a local holds.
    enum Kind : uint8_t { kObjectOfType = 4, kNeighborOfType = 7, kObjectWithIdInLocal = 9, kObjectOfTypeInLocal = 0x22 };
    constexpr uint8_t kStackObjectId = 0x0a; // this owner's variable 0 is the stack object, which the node sets unless told otherwise
    const uint8_t kind = param->Byte(8) & 0x7f;
    const uint8_t flags = param->Byte(0xc);

    NodeText text(language, object, treeId, *out);
    text += "(";
    if (param->Byte(8) & 0x80 && (param->Byte(9) != kStackObjectId || param->Byte(0xb) != 0)) {
        text.AppendOperand(param->Byte(9), param->Byte(0xb));
        text += " := next ";
    }
    text.AppendValue(kSetToNextKinds, kind);
    switch (kind) {
    case kObjectOfType:
    case kNeighborOfType:
        text += " ";
        AppendObjectType(text, param->Dword(4));
        break;
    case kObjectWithIdInLocal:
    case kObjectOfTypeInLocal:
        text += " ";
        text.AppendOperand(kOwnerLocal, param->Byte(0xa));
        break;
    }
    if (flags & 2) {
        text += " where ";
        text.AppendValue(kObjectData, param->Word(0xd));
        text += " := ";
        text.AppendFormat("%d", static_cast<int16_t>(param->Word(0xf)));
    }
    if (flags & 1) text += " [including disabled objects]";
    text += ")";
    out->Copy(text.Text());
}

void DescribeTestObjectType(cEdithLanguage &language, const XPrimParam *param, cITSObjectSelector *object, cIGZString *out,
                            uint32_t treeId)
{
    constexpr uint32_t kTemporaryToken = 0x4c7cab2b; // stands for the token's GUID
    const uint32_t guid = param->Dword(4);
    const uint8_t flags = param->Byte(0xb);
    const bool returnsType = (flags & 4) != 0;

    NodeText text(language, object, treeId, *out);
    if (returnsType) {
        text += "(Return GUID selected in Temp0/1 ";
    } else {
        text += "(type of ";
        text.AppendOperand(param->Byte(0xa), param->Word(8));
        text += " == ";
    }
    if (guid == kTemporaryToken) text += "the GUID of the temporary inventory token";
    else if (cITSObjectSelector *const type = FindObjectType(guid)) text += type->GetNameText();
    else text.AppendFormat("%d", guid);
    if (!returnsType) {
        if (flags & 1) text += " Checking against original, not current GUID";
        if (flags & 2) text += ", incoming ID is a neighbor ID";
    }
    text += ")";
    out->Copy(text.Text());
}

// ---- MakeActionString ----

namespace {

enum ActionStringFlag : uint16_t {
    kGlobalText = 0x4,
    kSemiGlobalText = 0x8,
    kIndexInTemp = 0x10,
    kIconOfType = 0x20,
    kIconTypeInTemps = 0x40,
    kIconIndexInTemp = 0x80,
    kDisabledPropagating = 0x100,
    kDisabled = 0x200,
    kToSubQueue = 0x1000,
    kIconToSubQueue = 0x2000,
};

// The strings of interactions count from 0, as their numbers do.
void FindActionString(uint16_t index, uint32_t group, cRZString &text)
{
    cTSString string;
    string.Construct(kActionStrings, index, group, cTSString::kStringTableType);
    text.Copy(string.mString);
}

// The text the flags choose and where it is from; without either flag, the object's own or the first there is. Empty: none.
void FindInteractionText(uint16_t flags, uint16_t index, cITSObjectSelector *object, cRZString &text)
{
    const bool isGlobal = (flags & kGlobalText) != 0;
    const bool isSemiGlobal = !isGlobal && flags & kSemiGlobalText;
    if (object && !isGlobal) {
        if (cITSBehavior *const behavior = isSemiGlobal ? nullptr : object->GetBehavior())
            FindActionString(index, behavior->GetPrivateGroup(), text);
        if (!text.IsEmpty()) return;
        if (cITSObjectFileRef *const semiGlobals = object->GetFileRef()) FindActionString(index, semiGlobals->GetGroup(), text);
        if (!text.IsEmpty()) text += " from Semiglobal";
        if (!text.IsEmpty() || isSemiGlobal) return;
    }
    FindActionString(index, kGlobalStrings, text);
    if (!text.IsEmpty()) text += " from global";
}

} // namespace

void DescribeMakeActionString(cEdithLanguage &language, const XPrimParam *param, cITSObjectSelector *object, cIGZString *out,
                              uint32_t treeId)
{
    const uint16_t flags = param->Word(6);
    const bool changesIcon = param->Byte(0xd) != 0;

    NodeText text(language, object, treeId, *out);
    text += "(";
    if (!changesIcon) {
        text += "Add / Change Interaction string Mode, ";
        if (flags & kToSubQueue) text += "To Sub Queue, ";
        if (flags & kDisabledPropagating) text += "Disabled (Propagating), ";
        else if (flags & kDisabled) text += "Disabled (NonPropagating), ";
        if (flags & kIndexInTemp) {
            text += "Getting index from temp 0";
            if (flags & kGlobalText) text += ", getting string from globals";
            else if (flags & kSemiGlobalText) text += ", getting string from semiglobals";
            else text += ", getting string from privates";
        } else {
            cRZString string;
            FindInteractionText(flags, param->Word(0x12), object, string);
            if (string.IsEmpty()) text += "???";
            else text += string;
        }
    } else {
        text += "Interaction Icon Change Mode";
        if (flags & kIconToSubQueue) text += ", Applying Icon To SubQueue";
        if (flags & kIconOfType) {
            text += ", Using external guid for Thumbnail Outfit from ";
            if (flags & kIconTypeInTemps) text += "GUID in temp2/3";
            else AppendObjectType(text, param->Dword(9));
        } else {
            text += ", Using object ID in ";
            text.AppendOperand(param->Byte(0xf), param->Word(0x10));
        }
        if (flags & kIconIndexInTemp) text += ", Getting icon index into model table from temp 1";
        else text.AppendFormat(", Using index of %d", param->Byte(0xe));
    }
    text += ")";
    out->Copy(text.Text());
}

// ---- ManageInventory ----

namespace {

// Whose inventory, in the low three bits of a byte.
enum InventoryOwner : uint8_t { kGlobalInventory, kLotInventory, kFamilyInventory, kNeighborInventory, kGameWideInventory };

const char *InventoryName(uint8_t owner)
{
    switch (owner) {
    case kGlobalInventory: return "Global ";
    case kLotInventory: return "Lot ";
    case kFamilyInventory: return "Family ";
    case kNeighborInventory: return "Neighbor ";
    case kGameWideInventory: return "Game-Wide ";
    default: return "";
    }
}

// What a ManageInventory node does with the inventory it has named. The tokens of a counted one have a category and a
// count, those of a singular one have properties.
class InventoryOperation {
public:
    InventoryOperation(NodeText &text, const XPrimParam *param) : mText(text), mParam(param) { NameType(); }

    void DescribeCounted();
    void DescribeSingular();

private:
    void NameType();
    void AppendCategory() { mText.AppendFormat(" with category %d", mParam->Byte(0xd)); }
    void AppendFlags()
    {
        cRZString flags;
        DescribeTokenFlags(mParam, &flags);
        mText += flags;
    }
    // The node's three variables; the first two bytes of the type are the third's.
    void AppendIndex() { mText.AppendOperand(mParam->Byte(0xe), mParam->Word(0xf)); }
    void AppendValue() { mText.AppendOperand(mParam->Byte(0x11), mParam->Word(0x12)); }
    void AppendTokenIndex() { mText.AppendOperand(mParam->Byte(0xa), mParam->Word(0xb)); }
    void AppendDirection() { mText += mParam->Byte(4) & 0x80 ? ", Reversed." : "."; }
    void DescribePropertyMove(const char *value);
    void DescribeCopy();

    NodeText &mText;
    const XPrimParam *mParam;
    cRZString mType; // which tokens, by the GUID of their object
};

void InventoryOperation::NameType()
{
    const uint32_t guid = mParam->Dword(9);
    if (!guid) {
        mType = "of GUID from Stack Object";
        return;
    }
    cITSObjectSelector *const type = FindObjectType(guid);
    mType = "of GUID: ";
    mType += type ? type->GetNameText() : "semi or global file";
}

// Copies a token from another inventory.
void InventoryOperation::DescribeCopy()
{
    const uint8_t source = mParam->Byte(0xa) & 7;
    mText += "\nCopy token at index ";
    AppendIndex();
    mText += " from the ";
    mText += InventoryName(source);
    switch (source) {
    case kLotInventory:
    case kFamilyInventory:
    case kNeighborInventory:
        mText += "inventory with id ";
        AppendValue();
        mText += ". ";
        break;
    default: mText += "inventory. "; break;
    }
}

void InventoryOperation::DescribePropertyMove(const char *value)
{
    cRZString indexName, valueName;
    mText.NameOperand(mParam->Byte(0xe), mParam->Word(0xf), indexName);
    mText.NameOperand(mParam->Byte(0x11), mParam->Word(0x12), valueName);
    mText += indexName;
    mText += value;
    mText += indexName; // ORIGINAL-BUG: not `valueName`: the variable with the value is never shown (0x441f43).
    mText += ".";
}

void InventoryOperation::DescribeCounted()
{
    switch (mParam->Byte(8)) {
    case 0:
        mText += "Add token ";
        mText += mType;
        AppendCategory();
        mText += ". Pull count from ";
        AppendValue();
        mText += ".";
        break;
    case 1:
        mText += "Add to token at index from ";
        AppendIndex();
        mText += ". Pull count from ";
        AppendValue();
        mText += ".";
        break;
    case 2:
        mText += "Remove token ";
        mText += mType;
        AppendCategory();
        mText += ". Pull count from ";
        AppendValue();
        mText += ".";
        break;
    case 3:
        mText += "Remove to token at index from ";
        AppendIndex();
        mText += ". Pull count from ";
        AppendValue();
        mText += ".";
        break;
    case 4:
        mText += "Remove all tokens ";
        mText += mType;
        AppendCategory();
        mText += ".";
        break;
    case 5:
        mText += "Remove all tokens from token at index from ";
        AppendIndex();
        mText += ".";
        break;
    case 6:
        mText += "Find the token ";
        mText += mType;
        AppendCategory();
        mText += ". Put count into ";
        AppendValue();
        mText += ".";
        break;
    case 7:
        mText += "Read token ";
        mText += mType;
        AppendCategory();
        mText += " into My Temp Token.";
        break;
    case 8:
        mText += "read token at index from ";
        AppendIndex();
        mText += " into My Temp Token.";
        break;
    case 9:
        mText += "Set To Next token ";
        AppendCategory();
        mText += ". Starting at index from ";
        AppendIndex();
        mText += ".";
        break;
    case 10:
        mText += "Store the count of the tokens in this inventory into ";
        AppendValue();
        mText += ".";
        break;
    case 11: DescribeCopy(); break;
    }
}

void InventoryOperation::DescribeSingular()
{
    switch (mParam->Byte(8)) {
    case 0:
        mText += "Add token ";
        mText += mType;
        mText += ".";
        break;
    case 1:
        mText += "Remove token at index from ";
        AppendIndex();
        mText += ".";
        break;
    case 2:
        mText += "Remove ";
        AppendFlags();
        mText += "tokens  ";
        mText += mType;
        mText += ".";
        break;
    case 3:
        mText += "Set To Next ";
        AppendFlags();
        mText += "token ";
        mText += mType;
        mText += ". Starting at index from ";
        AppendIndex();
        AppendDirection();
        break;
    case 4:
        mText += "Push property on token at index from ";
        DescribePropertyMove(". Get property value from ");
        break;
    case 5:
        mText += "Pop property off token at index from ";
        DescribePropertyMove(". Put property value into ");
        break;
    case 6:
        mText += "Read token into My Temp Token at index from ";
        AppendIndex();
        mText += ".";
        break;
    case 7:
        mText += "Get property from token in My Temp Token at index from ";
        AppendIndex();
        mText += ". Put property value into ";
        AppendValue();
        mText += ".";
        break;
    case 9: mText += "Save My Temp Token back to the location it was loaded from."; break;
    case 10:
        mText += "Store the count of the tokens in this inventory into ";
        AppendValue();
        mText += ".";
        break;
    case 12:
        mText += "Set To Next ";
        AppendFlags();
        mText += "token. Starting at index from ";
        AppendIndex();
        AppendDirection();
        break;
    case 13:
        mText += "Store the count of the ";
        AppendFlags();
        mText += "tokens in this inventory into ";
        AppendValue();
        mText += ".";
        break;
    case 14:
        mText += "\nToken Index ";
        AppendTokenIndex();
        mText += ", Property ";
        AppendIndex();
        mText += " Assign to: ";
        AppendValue();
        mText += ".";
        break;
    case 15:
        mText += "\n";
        AppendValue();
        mText += " Assign to: Token Index ";
        AppendTokenIndex();
        mText += ", Property ";
        AppendIndex();
        mText += ".";
        break;
    case 16: mText += "\nAdd Token And Instance Info of Stack Object."; break;
    case 17: mText += "\nCreate Object from Token at Index."; break;
    case 18: DescribeCopy(); break;
    case 19: mText += "\nAdd Token And Instance Info of Stack Object excluding contained objects."; break;
    }
}

} // namespace

void DescribeManageInventory(cEdithLanguage &language, const XPrimParam *param, cITSObjectSelector *object, cIGZString *out,
                             uint32_t treeId)
{
    const uint8_t owner = param->Byte(4) & 7;
    const bool isCounted = (param->Byte(4) & 8) != 0;

    NodeText text(language, object, treeId, *out);
    text += "(";
    text += "Access the ";
    text += InventoryName(owner);
    text += isCounted ? "Counted Inventory" : "Singular Inventory";
    if (owner != kGlobalInventory) {
        text += " from ID ";
        text.AppendOperand(param->Byte(5), param->Word(6));
    }
    text += ". ";
    InventoryOperation operation(text, param);
    if (isCounted) operation.DescribeCounted();
    else operation.DescribeSingular();
    text += ")";
    out->Copy(text.Text());
}

} // namespace edith
