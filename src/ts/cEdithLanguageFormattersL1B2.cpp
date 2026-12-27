// The describers of primitives that compute, find, talk to the player and call trees.
#include "ts/cEdithLanguageFormattersL1B.h"

#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectDefTable.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "simantics/SimAnticsParams.h"
#include "simantics/cTSBehavior.h"
#include "simantics/cTSBehaviorTree.h"
#include "ts/cEdithLanguage.h"
#include "ts/cEdithLanguageFormattersL1BText.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSSimSystem.h"
#include "ts/cTSTreeProperties.h"

namespace edith {

// ---- values ----

void DescribeExpression(cEdithLanguage &language, const XPrimParam &param, cITSObjectSelector *object, cIGZString *out,
                        uint32_t treeId)
{
    enum Operator : uint8_t { kIsFlagSet = 8, kSetFlag = 9, kClearFlag = 0xa }; // see kExpressionOperators
    const uint16_t leftIndex = param.Word(4), rightIndex = param.Word(6);
    const uint8_t operation = param.Byte(9), leftOwner = param.Byte(0xa), rightOwner = param.Byte(0xb);

    NodeDescription text(language, object, *out, treeId);
    text.Variable(leftOwner, leftIndex);
    text << " ";
    text.Value(kExpressionOperators, operation);
    text << " ";
    cRZString flag; // the name of a flag of the variable; they count from 1
    if ((operation == kIsFlagSet || operation == kSetFlag || operation == kClearFlag) && rightOwner == kLiteralValue) {
        const uint32_t flagNames = language.GetValueStringSet(leftOwner, leftIndex, 0, 0);
        AppendValueName(flag, StringSet{static_cast<uint16_t>(flagNames)}, rightIndex - 1u);
    }
    if (flag.IsEmpty()) text.Variable(rightOwner, rightIndex);
    else text << flag;
    text.CopyTo(out);
}

void DescribeArrayOperation(cEdithLanguage &language, const XPrimParam &param, cITSObjectSelector *object, cIGZString *out,
                            uint32_t treeId)
{
    const auto describe = [&](uint32_t offset, cRZString &name) {
        language.DescribeOperand(object->GetBehavior(), param.Byte(offset), param.Word(offset + 1), &name, treeId, false);
    };
    const uint16_t array = param.Word(7);

    NodeDescription text(language, object, *out, treeId);
    text << "(" << (param.Byte(6) ? "Stack Object's Object Array: " : "My Object Array: ");
    {
        const SetString name(kObjectArrays, array, text.FindSetGroup(SetHolder::kObject));
        if (name.IsLoaded()) text << name.Text();
        else text.Format("%d", static_cast<int16_t>(array));
    }
    text << ". Operation: ";
    cRZString value, iterator;
    describe(9, value);
    describe(0xc, iterator);
    switch (param.Byte(5)) {
    case 0: text << "Clear contents of array."; break;
    case 1: text << "Return size of array into " << value << "."; break;
    case 2: text << "Resize array to size from " << value << "."; break;
    case 3: text << "Init all elements of the array with value from " << value << "."; break;
    case 4: text << "Insert element to array from " << value << " to the front of the array."; break;
    case 5: text << "Insert element to array from " << value << " to the back of the array."; break;
    case 6:
        text << "Insert element to array from " << value << " to the position indicated by iterator in " << iterator << ".";
        break;
    case 7: text << "Remove front element from array."; break;
    case 8: text << "Remove back element from array."; break;
    case 9: text << "Remove element from array at position given by iterator in " << iterator << "."; break;
    case 0xa: text << "Advance iterator in " << iterator << " to next occurance of element from " << value << "."; break;
    case 0xb: text << "Swap elements of array at iterator " << value << " and iterator " << iterator << "."; break;
    case 0xc: // ORIGINAL-BUG: both ways of sorting are described as the same (the table at 0x43ace8).
    case 0xd: text << "Sort array into highest to lowest order."; break;
    // A developer credit string from the original binary, kept verbatim; the C++ around it is clean-room
    // reverse engineering, not that author's source.
    default: text << "Alex Fennell's magic array operation. If you see this string....be afraid."; break;
    }
    text << ")";
    text.CopyTo(out);
}

void DescribeFindFunctionalObject(cEdithLanguage &language, const XPrimParam &param, cITSObjectSelector *object, cIGZString *out,
                                  uint32_t treeId)
{
    enum Flag : uint8_t {
        kOutside = 1,
        kInside = 2,
        kInRoom = 4,
        kNearObject = 8,
        kInSight = 0x10,
        kNotInRoom = 0x20,
        kRoomInTemp = 0x40,
        kIgnoreLockout = 0x80,
    };
    enum MoreFlag : uint8_t { kRoomArray = 1 };
    const uint8_t flags = param.Byte(6);

    NodeDescription text(language, object, *out, treeId);
    text << "(";
    text.Value(kFunctionTableNames, param.Word(4));
    if (flags & kOutside) text << ", Outside Only";
    else if (flags & kInside) text << ", Inside Only";
    else if (flags & kInRoom) text << ", In Room Only";
    else if (flags & kNotInRoom) text << ", Not In Room Only";
    else if (flags & kRoomInTemp) text << ", Using Room In Temp 0 Only";
    else if (param.Byte(0xa) & kRoomArray) text << ", Using Room Array Only";
    if (flags & kInSight) text << ", In Line Of Site";
    if (flags & kIgnoreLockout) text << ", Ignoring Lockout";
    if (flags & kNearObject) {
        text << ", Relative to object in ";
        text.PackedVariable(param, 7);
    }
    text << ")";
    text.CopyTo(out);
}

// ---- the user interface ----

void DescribeUIEffect(cEdithLanguage &language, const XPrimParam &param, cITSObjectSelector *object, cIGZString *out,
                      uint32_t treeId)
{
    enum Action : uint8_t {
        kPressControl = 0,
        kDisableControl = 1,
        kEnableControl = 2,
        kPlayEffect = 3,
        kSetEventTree = 4,
        kResetStates = 5, // this one and the next two are for all controls
        kDisableAll = 6,
        kResetEventTrees = 7,
        kSetNotificationTree = 8,
        kShowControl = 9,
        kHideControl = 0xa,
    };
    enum Flag : uint8_t { kGlobalWindow = 1, kSemiGlobalWindow = 2, kGlobalControl = 4, kSemiGlobalControl = 8 };
    constexpr uint32_t kControlNameType = 0x4d45f8e6; // the resource type of these sets
    const uint8_t action = param.Byte(4), flags = param.Byte(9);

    NodeDescription text(language, object, *out, treeId);
    const auto findName = [&](SetHolder holder, uint16_t value, cRZString &name) {
        if (const uint32_t group = text.FindSetGroup(holder))
            name.Copy(SetEntry(kWindowControls, value + 1u, group, kControlNameType).Text());
        if (name.IsEmpty()) name = "???";
    };
    text << "(";
    switch (action) {
    case kPressControl: text << "Press Control "; break;
    case kDisableControl: text << "Disable Control "; break;
    case kEnableControl: text << "Enable Control "; break;
    case kPlayEffect: text << "Play Effect on Control "; break;
    case kSetEventTree: text << "Set Event tree on Control "; break;
    case kResetStates: text << "Reset State on All Controls "; break;
    case kDisableAll: text << "Disable All Controls "; break;
    case kResetEventTrees: text << "Reset event trees on All Controls "; break;
    case kSetNotificationTree: text << "Set Event Tree on TNS node "; break;
    case kShowControl: text << "Set Control Visible "; break;
    case kHideControl: text << "Set Control Hidden "; break;
    }
    if (action != kSetNotificationTree) {
        if (action != kResetStates && action != kDisableAll && action != kResetEventTrees) {
            cRZString control;
            findName(HolderOf(flags & kGlobalControl, flags & kSemiGlobalControl), param.Word(7), control);
            text << control;
        }
        cRZString window;
        findName(HolderOf(flags & kGlobalWindow, flags & kSemiGlobalWindow), param.Word(5), window);
        text << " in window " << window;
        if (action == kPlayEffect) {
            // ORIGINAL-BUG: the words for stopping replace all before them (0x448e54), and what follows is the window's name
            // again, not the effect's (0x448f1c).
            if (param.Word(0xa)) text << " Starting Effect ";
            else text.StartAgain(" Stopping Effect ");
            text << window;
        }
    }
    if (action == kSetEventTree || action == kSetNotificationTree) {
        text << " Using ";
        text.EventTree(param.Byte(0xe), param.Word(0xc));
    }
    if (action == kSetNotificationTree) {
        text << ", Getting TNS ID from ";
        text.Variable(param.Byte(0x11), param.Word(0xf));
    }
    text << ")";
    text.CopyTo(out);
}

namespace {

enum DialogType : uint8_t {
    kTriChoice = 0x02,
    kNotification = 0x08,
    kStopNotification = 0x09,
    kModifyNotification = 0x0a,
    kMagazineRack = 0x0b,
    kJewelryRack = 0x0c,
    kVideoGames = 0x0d,
    kFoods = 0x0e,
    kBuyClothes = 0x10,
    kPickClothes = 0x11,
    kTutorialTasks = 0x12,
    kTryOnClothes = 0x14,
    kTutorialNext = 0x16,
    kTutorialNextModal = 0x19,
    kSewClothes = 0x4d,
    kSewCustomClothes = 0x4e,
};

// Null for those only the string set names.
const char *FindDialogTypeName(uint8_t type)
{
    switch (type) {
    case 0x00: return "message: ";
    case 0x01: return "choice: ";
    case kTriChoice: return "tri choice: ";
    case 0x03: return "text entry: ";
    case 0x04: return "tutorial: ";
    case 0x05: return "Phone Services ";
    case 0x06: return "Phone Invite ";
    case 0x07: return "Phone Party ";
    case kNotification: return "Text Notification ";
    case kStopNotification: return "Text Notification Stop ";
    case kModifyNotification: return "Text Notification Modify ";
    case kMagazineRack: return "Magazine Rack ";
    case kJewelryRack: return "Jewelry Rack ";
    case kVideoGames: return "VideoGame Selection ";
    case kFoods: return "Food Selection ";
    case 0x0f: return "Phone Special Services ";
    case kBuyClothes: return "Clothing Purchase ";
    case kPickClothes: return "Clothing Selection ";
    case kTutorialTasks: return "Tutorial Tasks ";
    case 0x13: return "ListSelect Dialog ";
    case kTryOnClothes: return "Clothing Try On ";
    case kTutorialNext: return "Tutorial Next ";
    case 0x17: return "Set Baby Name ";
    case 0x18: return "Aspirations ";
    case kTutorialNextModal: return "Tutorial Next Modal";
    case 0x1a: return "Set Major ";
    case 0x1b: return "Resurrectonomitron ";
    case 0x1c: return "Fire Forget Append ";
    case 0x1d: return "Move Grave To Lot ";
    case 0x1e:
    case 0x44: return "Visit Another Lot ";
    case 0x1f: return "Dating Services ";
    case 0x20: return "Manage Groups ";
    case 0x21: return "Phone Groups ";
    case 0x22: return "Set Turn On/Off's ";
    case 0x24: return "Hire Employees ";
    case 0x46: return "Transportation Picker ";
    case kSewClothes: return "Sew Clothing";
    case kSewCustomClothes: return "Sew Customized Clothing";
    case 0x56: return "Find Roommate ";
    default: return nullptr;
    }
}

bool HasMessage(uint8_t type)
{
    switch (type) {
    case kStopNotification:
    case kMagazineRack:
    case kJewelryRack:
    case kVideoGames:
    case kFoods:
    case kBuyClothes:
    case kPickClothes:
    case kTutorialTasks:
    case kTryOnClothes:
    case kSewClothes:
    case kSewCustomClothes: return false;
    default: return true;
    }
}

// The start of the dialog's message, after whose set it is in.
void AppendMessage(NodeDescription &text, SetHolder holder, uint16_t entry)
{
    constexpr uint32_t kShown = 0x30;
    cRZString message;
    if (const uint32_t group = text.FindSetGroup(holder)) {
        const SetEntry words(kDialogTexts, entry, group);
        if (words.IsLoaded()) {
            switch (holder) {
            case SetHolder::kObject: message = "from Private :"; break;
            case SetHolder::kSemiGlobal: message = "from Semiglobal :"; break;
            case SetHolder::kGlobal: message = "from Global :"; break;
            }
            message.Append(words.Text());
        }
    }
    if (message.IsEmpty()) message = "string error";
    text << cRZString(message, 0, kShown);
    if (message.Strlen() > kShown) text << "...";
}

void AppendIcon(NodeDescription &text, uint8_t kind, uint8_t icon)
{
    enum IconKind : uint8_t { kNumbered = 3, kNamed = 4 }; // see kDialogIcons
    constexpr int kFirstNumbered = 5000;
    text << ", icon: ";
    if (kind == kNumbered) {
        text.Format("#%d", icon + kFirstNumbered);
    } else if (kind == kNamed) {
        const SetEntry name(kDialogTexts, icon, text.FindSetGroup(SetHolder::kObject));
        if (name.IsLoaded()) text << name.Text();
        else text.Format("name %d", icon);
    } else {
        text.Value(kDialogIcons, kind);
    }
}

} // namespace

void DescribeDialog(cEdithLanguage &language, const XPrimParam &param, cITSObjectSelector *object, cIGZString *out,
                    uint32_t treeId)
{
    enum TextFlag : uint8_t { // which texts are of the semi-global or global objects, or said by a temp
        kSemiGlobalTexts = 1,
        kMessageInTemp = 2,
        kYesInTemp = 4,
        kNoInTemp = 8,
        kTitleInTemp = 0x10,
        kCancelInTemp = 0x20,
        kGlobalTexts = 0x40,
    };
    constexpr uint8_t kNoIcon = 1;
    static constexpr const char *kNotificationKinds[] = {
        ", TNS Sim Type",      ", TNS System Type",
        ", TNS System Dialog Type", ", TNS Birthday Type",
        ", TNS Sim (about Object ID in Temp 1) Type",
    };
    const uint8_t type = param.Byte(9), textFlags = param.Byte(0xc), notificationKind = param.Byte(0x10);
    // A byte of parts: how the dialog engages the player (its lowest and highest bit), the kind of icon, and a temp.
    const uint8_t options = param.Byte(0xb);
    const uint8_t engagement = (options >> 6 & 2) | (options & 1), iconKind = options >> 1 & 7, temp = options >> 4 & 7;

    NodeDescription text(language, object, *out, treeId);
    text << "(";
    if (type == kTriChoice) {
        text.Variable(kTemp, temp);
        text << " := ";
    }
    if (const char *const name = FindDialogTypeName(type))
        text << name;
    else
        text << SetEntry(kDialogTypes, type + 1u, SetString::kBehaviorGroup).Text() << " ";

    if (HasMessage(type)) {
        if (textFlags & kMessageInTemp) text << ", expecting message Index in temp 0";
        else AppendMessage(text, HolderOf(!(textFlags & kSemiGlobalTexts) && textFlags & kGlobalTexts, textFlags & kSemiGlobalTexts),
                           param.Word(0x11));
        if (type == kNotification || type == kModifyNotification) {
            if (notificationKind < 5) text << kNotificationKinds[notificationKind];
            text.Format(type == kNotification ? ", priority %d, timeout %d, putting Text ID in temp %d"
                                              : ", priority %d, timeout %d, getting Text ID in temp %d",
                        param.Byte(0xd) + 1, param.Byte(0xe), temp);
        } else {
            if (textFlags & kYesInTemp) text << ", expecting Yes button Index in temp 0";
            if (textFlags & kNoInTemp) text << ", expecting No button Index in temp 0";
            if (textFlags & kTitleInTemp) text << ", expecting Title Index in temp 0";
            if (textFlags & kCancelInTemp) text << ", expecting Cancel Index in temp 0";
            if (engagement) {
                text << ", ";
                text.Value(kDialogEngagements, engagement);
            }
        }
        if (type != kTutorialNext && type != kTutorialNextModal && iconKind != kNoIcon)
            AppendIcon(text, iconKind, param.Byte(5));
    } else if (type == kStopNotification) {
        text.Format(", Getting Text Notification ID from temp %d", temp);
        if (notificationKind < 2) text << kNotificationKinds[notificationKind];
    } else if (type == kFoods) {
        text.Format("passing through data starting with local var %d", param.Byte(0xf));
    }
    text << ")";
    text.CopyTo(out);
}

void DescribeDebug(cEdithLanguage &language, const XPrimParam &param, cITSObjectSelector *object, cIGZString *out,
                   uint32_t treeId)
{
    enum Flag : uint8_t { kSemiGlobalText = 1, kGlobalText = 2 };
    const uint8_t flags = param.Byte(0x12);

    NodeDescription text(language, object, *out, treeId);
    const auto appendEntry = [&] {
        const uint32_t group = flags & kGlobalText
                                   ? static_cast<cITSObjectFileRef *>(TSGlobals()->GetObjectDefTable()->GetConstantsSegment())->GetGroup()
                                   : text.FindSetGroup(HolderOf(false, flags & kSemiGlobalText));
        const int32_t entry = static_cast<int8_t>(param.Byte(0x10));
        if (group) text << SetString(kDebugTexts, entry - 1, group).Text();
    };
    text << "((";
    switch (param.Byte(0x11)) {
    case 0:
        appendEntry();
        text << ", param 0: ";
        text.PackedVariable(param, 4);
        text << ", param 1: ";
        text.PackedVariable(param, 7);
        text << ", param 2: ";
        text.PackedVariable(param, 0xa);
        text << ", param 3: ";
        text.PackedVariable(param, 0xd);
        text << ") ";
        break;
    case 1: text << "Toggle Window Open//Close) "; break;
    case 2: text << "Open Animation Ticker) "; break;
    case 3: text << "Show Slots) "; break;
    case 4: text << "Show Bones) "; break;
    case 5: text << "Toggle Anim Info to Debug Window) "; break;
    case 6:
        text << "Perform Cheat ";
        appendEntry();
        text << ") ";
        break;
    case 7: text << "Dump Happy Log) "; break;
    }
    text.CopyTo(out);
}

// ---- calls ----

void DescribeCallNamedTree(cEdithLanguage &language, const XPrimParam &param, cITSObjectSelector *object, cIGZString *out,
                           uint32_t treeId)
{
    // UNKNOWN: what the two flags shown as "true" or "false" (4 and 8, 0x43b55a) mean; the description doesn't say.
    enum Flag : uint16_t {
        kGlobal = 1,
        kSemiGlobal = 2,
        kUnidentified4 = 4,
        kUnidentified8 = 8,
        kPassOperands = 0x10,
        kPassCurrent = 0x20,
        kHighName = 0x40, // the name's number is 0x100 higher
    };
    const uint16_t flags = param.Word(6);
    const uint32_t entry = param.Byte(8) | (flags & kHighName ? 0x100 : 0);

    NodeDescription text(language, object, *out, treeId);
    text << "(";
    cRZString name;
    if (const uint32_t group = text.FindSetGroup(HolderOf(flags & kGlobal, flags & kSemiGlobal)))
        name.Copy(SetString(kNamedTrees, entry - 1, group).Text());
    text << OrUnknown(name) << ", " << (flags & kUnidentified4 ? "true" : "false") << (flags & kUnidentified8 ? "true" : "false");
    if (flags & kPassCurrent) {
        text << ", Passing in params from the current tree";
    } else if (flags & kPassOperands) {
        text << ", Passing in params where param 0 = ";
        text.PackedVariable(param, 0xa);
        text << ", param 1 = ";
        text.PackedVariable(param, 0xd);
        text << ", param 2 = ";
        text.PackedVariable(param, 0x10);
    }
    text << ", ";
    text.Value(kNamedTreeKinds, param.Byte(9));
    text << ")";
    text.CopyTo(out);
}

void DescribeTreeCall(cEdithLanguage &language, const XPrimParam &param, cITSObjectSelector *object, cIGZString *out,
                      uint16_t opcode, uint32_t treeId)
{
    constexpr int16_t kFirstTreeOpcode = 0x100;
    constexpr int16_t kFirstVersionWithFlags = -0x7ffd; // of the calling tree's format
    enum PassFlag : uint8_t { kPassVariables = 1, kPassOwnParameters = 2, kUnset = 0xff };
    constexpr uint32_t kTreePropertiesType = 0x54505250; // 'TPRP'
    constexpr uint32_t kTreePropertiesIid = 0x1b36c827;
    constexpr unsigned kNumbers = 4, kLastParameter = 7;
    constexpr uint32_t kTempsWords = 3; // of kBehaviorStrings
    // Operands never set are -1: the first temps are passed.
    const bool passesTemps = param.Dword(4) == 0xffffffff && param.Dword(8) == 0xffffffff;
    const auto number = [&](unsigned index) { return static_cast<int16_t>(param.Word(4 + 2 * index)); };

    NodeDescription text(language, object, *out, treeId);
    const cRZAutoRefCount<cITSBehavior> behavior(object->GetBehavior());
    const cRZAutoRefCount<cITSBehaviorTree> tree(static_cast<cITSBehaviorTree *>(behavior->GetTree(treeId)));
    if (static_cast<int16_t>(opcode) < kFirstTreeOpcode) {
        if (!passesTemps) text.Format("(params %d, %d, %d, %d)", number(0), number(1), number(2), number(3));
        text.CopyTo(out);
        return;
    }

    cRZAutoRefCount<cITSTreeProperties> properties; // of the tree called
    static_cast<cITSSimSystem *>(GetCachedSingletonC())
        ->GetObjectResource(object->GetBehavior(), kTreePropertiesType, opcode, kTreePropertiesIid, properties.AsPPVoid());
    if (!properties.Get()) {
        text.CopyTo(out);
        return;
    }
    // UNKNOWN: the property (0x447c81): a tree with it has its parameters shown without their names.
    if (properties->GetUnidentified23()) {
        if (passesTemps) {
            text << "(";
            text.Value(kBehaviorStrings, kTempsWords);
            text << ")";
        } else {
            text.Format("(stack %d, %d, %d, %d)", number(0), number(1), number(2), number(3));
        }
        text.CopyTo(out);
        return;
    }

    uint8_t passFlags = 0;
    if (tree.Get() && tree->GetFormatVersion() >= kFirstVersionWithFlags && param.Byte(0x10) != kUnset) passFlags = param.Byte(0x10);
    const int32_t count = properties->GetNameCount(0);
    unsigned shown = 0;
    for (int32_t i = 0; i < count; ++i) {
        const int16_t index = static_cast<int16_t>(i);
        if (!properties->GetParameterFlag(index)) continue;
        text << (shown ? ", " : "(with ");
        cRZString name;
        properties->GetName(0, index, &name);
        text << name << "=";
        if (passFlags & kPassVariables) {
            if (i < static_cast<int32_t>(kNumbers)) text.PackedVariable(param, 4 + 3 * i);
        } else if (passFlags & kPassOwnParameters) {
            text.Format("original param %d", i);
        } else if (passesTemps) {
            // ORIGINAL-BUG: the temp is appended to the parameter's name, which is so shown twice (0x44808e).
            language.DescribeOperand(object->GetBehavior(), kTemp, i, &name, opcode, false);
            text << name;
        } else {
            if (i < static_cast<int32_t>(kNumbers)) text.Format("%d", number(i));
            if (i == kLastParameter) break;
        }
        ++shown;
    }
    if (shown) text << ")";
    text.CopyTo(out);
}

} // namespace edith
