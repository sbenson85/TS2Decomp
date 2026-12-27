// The describers of the primitives that show something (animations, effects, scenes) and of the later ones: opcodes 0x6a to 0x7e.
#include "ifaces/GscObjectDefTable.h"
#include "rz/Singleton_20ddfb.h"
#include "simantics/SimAnticsParams.h"
#include "simantics/cTSBehavior.h"
#include "ts/cEdithLanguage.h"
#include "ts/cEdithLanguageFormattersL1A.h"
#include "ts/cEdithLanguageFormattersL1AText.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSString.h"
#include "ts/cTSWantDefinition.h"
#include "ts/cTSWantSimulator.h"

#include <iterator>

namespace edith {

// ---- AnimateSim ----

namespace {

constexpr uint8_t kGlobalAnimations = 0x80; // a list of its own: the adult animations of the object, called global

struct AnimationList {
    const char *name;
    ObjectStringSet set;
};

AnimationList FindAnimationList(uint8_t list)
{
    switch (list) {
    case kAdultAnimations: return {"Adult list", kAdultAnimations};
    case kChildAnimations: return {"Child list", kChildAnimations};
    case kSocialAnimations: return {"Social Interaction list", kSocialAnimations};
    case kToddlerAnimations: return {"Toddler list", kToddlerAnimations};
    case kTeenAnimations: return {"Teen list", kTeenAnimations};
    case kElderAnimations: return {"Elder list", kElderAnimations};
    case kCatAnimations: return {"Cat list", kCatAnimations};
    case kDogAnimations: return {"Dog list", kDogAnimations};
    case kBabyAnimations: return {"Baby list", kBabyAnimations};
    case kPuppyAnimations: return {"Puppy list", kPuppyAnimations};
    case kKittenAnimations: return {"Kitten list", kKittenAnimations};
    default: return {"Object list", kObjectAnimations};
    }
}

} // namespace

void DescribeAnimateSim(cEdithLanguage &language, const XPrimParam *param, cITSObjectSelector *object, cIGZString *out, uint32_t treeId)
{
    enum Priority : uint8_t { kLow, kMedium, kHigh };
    const uint16_t animation = param->Word(4);
    const uint8_t flags = param->Byte(6);
    const uint8_t moreFlags = param->Byte(0xc);

    NodeText text(language, object, treeId, *out);
    text += "(";
    text += flags & 4 ? "anim id in s.v. " : "anim id ";
    text.AppendFormat("%d", animation);
    text += " from ";
    cRZString name;
    if (param->Byte(0xa) == kGlobalAnimations) {
        text += "Global list";
        FindPrivateName(kAdultAnimations, animation, object, name);
        if (name.IsEmpty()) name = "???";
    } else {
        const AnimationList list = FindAnimationList(param->Byte(0xa));
        text += list.name;
        FindAnimationName(list.set, animation, object, name);
    }
    text += ", name: ";
    text += name;
    text += ", ";
    text.AppendEventTree(param->Byte(0xb), param->Word(8));
    if (flags & 8) text += ", Interruptible";
    if (flags & 1) text += ", Flipped";
    if (flags & 0x20) text += ", Trans to Idle";
    if (flags & 0x80) text += ", No Blend in";
    if (flags & 0x40) text += ", No Blend out";
    if (flags & 0x10) text += ", Start at tag in Temp 0";
    if (flags & 2) text += ", Anim Speed in Temp 2";
    if (moreFlags & 1) text += ", Flip Flag in Temp 3";
    if (moreFlags & 2) text += ", Synching Anim to last Anim Run";
    if (moreFlags & 0x10) text += ", Using Controlling Object as Anim Source";
    if (moreFlags & 0x20) text += ", Not Hurryable";
    text += " ,IK Object ";
    text.AppendOperand(param->Byte(0xd), param->Word(0xe));
    switch (param->Byte(0x10)) {
    case kLow: text += ", low priority"; break;
    case kMedium: text += ", medium priority"; break;
    case kHigh: text += ", high priority"; break;
    }
    text += ")";
    out->Copy(text.Text());
}

void DescribeLookAt(cEdithLanguage &language, const XPrimParam *param, cITSObjectSelector *object, cIGZString *out, uint32_t treeId)
{
    enum SlotKind : uint8_t { kNoSlot, kTargetingSlot, kRoutingSlot }; // the others are containment slots
    const uint8_t flags = param->Byte(4);
    const uint8_t moreFlags = param->Byte(0x13);

    NodeText text(language, object, treeId, *out);
    text += "(";
    if (flags & 1) {
        text += "STOP";
    } else {
        text.AppendEventTree(param->Byte(0xf), param->Word(0xd));
        if (flags & 0x80) {
            text += " Targeting Camera ";
        } else {
            text += " Targeting ID in ";
            text.AppendOperand(param->Byte(5), param->Word(6));
        }
        text += " using ";
        const uint8_t slotKind = param->Byte(0x12);
        if (slotKind == kNoSlot) {
            text += "default 3/4 height";
        } else {
            if (slotKind == kTargetingSlot) text += " targeting slot";
            else if (slotKind == kRoutingSlot) text += " routing slot";
            else text += " containment slot";
            text.AppendFormat(" number %d", param->Byte(0xc));
        }
        if (flags & 4) text += ", including Spine";
        if (flags & 0x10) text += ", using duration in temp 0";
        if (flags & 2) text += ", no early exit";
    }
    // The node has the speeds in half degrees.
    if (flags & 8) text += ", using turnTowardsSpeed in temp 1";
    else text.AppendFormat(", turn towards speed of %d degrees per second", param->Byte(8) * 2);
    if (moreFlags & 2) text += ", using turnAwaySpeed in temp 1";
    else if (moreFlags & 1) text += ", using turnAwaySpeed in temp 2";
    else text.AppendFormat(", turn away speed of %d degrees per second", param->Byte(9) * 2);
    if (flags & 0x20) text += ", ignoring Room";
    if (flags & 0x40) text += ", ignoring Frustrum";
    if (moreFlags & 4) text += ", Not Hurryable";
    text += ")";
    out->Copy(text.Text());
}

void DescribeChangeLight(cEdithLanguage &language, const XPrimParam *param, cITSObjectSelector *object, cIGZString *out, uint32_t treeId)
{
    constexpr int8_t kAllLights = -1;
    const uint8_t flags = param->Byte(5);
    const int8_t light = static_cast<int8_t>(param->Byte(0xc));

    NodeText text(language, object, treeId, *out);
    text += "(";
    text += " Changing Light on object in ";
    text.AppendOperand(param->Byte(6), param->Word(7));
    if (light == kAllLights) {
        text += ", Targeting all lights on Object";
    } else {
        text += ", Targeting light ";
        cRZString name;
        FindPrivateName(kLights, light, object, name);
        if (name.IsEmpty()) name = "???";
        text += name;
    }
    if (flags & 1) {
        text += ", Fade duration in Temp 1,";
    } else {
        text += ", Fading over a duration of ";
        text.AppendFormat(" %d", param->Word(9));
        text += " ticks,";
    }
    if (flags & 2) {
        text += " Intensity in Temp 0";
    } else {
        text += " Intensity of ";
        text.AppendFormat(" %d", param->Byte(0xb));
        text += " percent";
    }
    text += ")";
    out->Copy(text.Text());
}

// ---- Effect ----

namespace {

enum EffectAction : uint8_t {
    kSoftStart = 0,
    kHardStart = 1,
    kSoftStop = 2,
    kHardStop = 3,
    kSoftStopAll = 4,
    kHardStopAll = 5,
    kFireAndForget = 6,
    kInterrogateBone = 7,
    kHardStopAllAndClearQueue = 8,
    kHardStopEverything = 9,
    kFirstSetState = 0x0a, // sets state 1, the next ones states 2 to 4
    kLastSetState = 0x0d,
    kSoftStopEverything = 0x0e,
};

enum EffectFlag : uint16_t {
    kGlobalEffect = 0x1,
    kSemiGlobalEffect = 0x2,
    kIconOfObject = 0x4,
    kIconOfNeighbor = 0x10,
    kConversationIcon = 0x20,
    kEffectIdInTemp = 0x40,
    kPriorityQueue = 0x80,
    kIconOfTypeInTemps = 0x400,
    kModelInTemp = 0x800,
    kIconInTemp = 0x1000,
};

bool IsSetState(uint8_t action) { return action >= kFirstSetState && action <= kLastSetState; }

void AppendEffectAction(NodeText &text, uint8_t action)
{
    switch (action) {
    case kSoftStart: text += " Soft Start Effect on object in "; break;
    case kHardStart: text += " Hard start effect on object in "; break;
    case kSoftStop: text += " Soft stop effect on object in "; break;
    case kHardStop: text += " Hard stop effect on object in "; break;
    case kSoftStopAll: text += " Soft stop all effects on object in "; break;
    case kHardStopAll: text += " Hard stop all effects on object in "; break;
    case kFireAndForget: text += " Fire and Forget Effect on object in "; break;
    case kInterrogateBone: text += " Interrogate Bone for effects on object in "; break;
    case kHardStopAllAndClearQueue: text += " Hard stop all effects and clear Queue on object in "; break;
    case kHardStopEverything: text += " Hard stop ALL effects on object in "; break;
    case kSoftStopEverything: text += " Soft stop ALL effects on object in"; break;
    default:
        if (IsSetState(action)) text.AppendFormat(" Set State %d for all effects on object in ", action - kFirstSetState + 1);
        break;
    }
}

// The effect a node starts or stops: its number in the object's list, the semi-globals' or the global one.
void AppendEffect(NodeText &text, cITSObjectSelector *object, uint8_t effect, uint16_t flags)
{
    constexpr uint8_t kDefaultEffect = 0xff;
    if (effect == kDefaultEffect) {
        text += ", Affecting default effect";
        return;
    }
    text += ", Affecting ";
    const int32_t value = static_cast<int8_t>(effect + 1) - 1; // the entry's number is a signed byte
    cRZString name;
    if (flags & kGlobalEffect) FindName(kEffects, value, kGlobalStrings, name);
    else if (flags & kSemiGlobalEffect) FindSemiGlobalName(kEffects, value, object, name);
    else FindPrivateName(kEffects, value, object, name);
    if (name.IsEmpty()) name = "???";
    text += name;
}

// The sheet of a conversation icon, after the scope that has it: private, semi-global or global.
void AppendIconSheet(NodeText &text, cITSObjectSelector *object, uint8_t sheet)
{
    const char *scope = "P:";
    cRZString name;
    FindPrivateName(kConversationIcons, sheet, object, name);
    if (name.IsEmpty()) {
        scope = "S:";
        FindSemiGlobalName(kConversationIcons, sheet, object, name);
    }
    if (name.IsEmpty()) {
        scope = "G:";
        FindName(kConversationIcons, sheet, kGlobalStrings, name);
    }
    if (name.IsEmpty()) {
        text += "???";
        return;
    }
    text += scope;
    text += name;
}

} // namespace

void DescribeEffect(cEdithLanguage &language, const XPrimParam *param, cITSObjectSelector *object, cIGZString *out, uint32_t treeId)
{
    enum SlotType : uint8_t { kTarget, kRouting }; // the others are containment slots
    const uint8_t action = param->Byte(4);
    const uint16_t flags = param->Word(0xe);

    NodeText text(language, object, treeId, *out);
    text += "(";
    AppendEffectAction(text, action);
    text.AppendOperand(param->Byte(5), param->Word(6));

    if (action == kSoftStopAll || action == kHardStopAll) {
        if (flags & kEffectIdInTemp) text += "Passing in effect ID in temp 1";
    } else if (action != kInterrogateBone && action != kHardStopAllAndClearQueue && action != kHardStopEverything && !IsSetState(action)) {
        AppendEffect(text, object, param->Byte(8), flags);
    }
    if (action != kHardStopEverything) {
        text += ", of Slot Type ";
        const uint8_t slotType = param->Byte(0xd);
        text += slotType == kTarget ? "Target" : slotType == kRouting ? "Routing" : "Containment";
        text.AppendFormat(",using slot number %d", param->Byte(0xa));
    }

    const char *const model = flags & kModelInTemp ? " getting model name index from Temp6" : " using default object model";
    if (flags & kIconInTemp) {
        text += ", getting icon value from Temp6";
    } else if (flags & kIconOfTypeInTemps) {
        text += ", putting in Icon with GUID in temp4/5 ";
        text += model;
    } else if (flags & kIconOfNeighbor) {
        text += ", putting in Icon from neighbor ID in ";
        text.AppendOperand(param->Byte(0x10), param->Word(0x11));
    } else if (flags & kConversationIcon) {
        text += ", putting in Conversation Icon index found in ";
        text.AppendOperand(param->Byte(0x10), param->Word(0x11));
        text += " using sheet ";
        AppendIconSheet(text, object, param->Byte(0x13));
    } else if (flags & kIconOfObject) {
        text += ", putting in Icon from object in ";
        text.AppendOperand(param->Byte(0x10), param->Word(0x11));
        text += model;
    }
    if (flags & kPriorityQueue) text += ", putting effect in priority Queue";
    text += ")";
    out->Copy(text.Text());
}

void DescribeNewReach(cEdithLanguage &language, const XPrimParam *param, cITSObjectSelector *object, cIGZString *out, uint32_t treeId)
{
    enum Action : uint8_t { kPickUp, kDropOntoObject, kDropOntoFloor };
    constexpr uint16_t kNoAnimation = 0xffff;
    const uint8_t action = param->Byte(0xe);
    const uint8_t flags = param->Byte(0xd);
    const uint16_t objectAnimation = param->Word(0x11);
    const uint16_t graspAnimation = param->Word(0xf);

    NodeText text(language, object, treeId);
    text += "        (";
    if (action == kDropOntoFloor) {
        text += "Drop object onto Floor ";
    } else {
        text += action == kPickUp ? "Pick up Object in " : "Drop onto Object in ";
        text.AppendOperand(param->Byte(7), param->Word(8));
        if (action == kDropOntoObject) {
            if (flags & 1) text += ", using slot # in temp 0";
            else text.AppendFormat(",using slot number %d", param->Byte(0xa));
        }
    }

    cRZString name;
    text += ", object anim : ";
    if (objectAnimation == kNoAnimation) {
        text += "none";
    } else {
        FindAnimationName(kObjectAnimations, objectAnimation, object, name);
        text += name;
        if (flags & 4) text += ", using Sim age as filter on object Anim";
    }
    text += ", grasp anim : ";
    if (graspAnimation == kNoAnimation) {
        text += "none";
    } else {
        FindAnimationName(kAdultAnimations, graspAnimation, object, name);
        text += name;
    }
    if (flags & 2) text += ", expecting handedness in temp 3";
    text += ")";
    out->Copy(text.Text());
}

void DescribeMessage(cEdithLanguage &language, const XPrimParam *param, cITSObjectSelector *object, cIGZString *out, uint32_t treeId)
{
    static constexpr const char *kReceivers[] = {
        "Selectable Sims", "Selectable Sims + Neighbors", "Selectable Sims + NPCS", "Neighbors Only",
        "NPCS Only", "All Sims", "Objects", "Everything",
    };
    enum Filter : uint8_t { kSameRoom, kSameLevel, kOnLot, kInsideBuilding, kOutsideBuilding };
    const uint8_t flags = param->Byte(8);

    NodeText text(language, object, treeId, *out);
    text += " ((";
    text += "Sending Message ID inside ";
    text.AppendOperand(param->Byte(0x13), param->Word(5));
    text.AppendFormat(", priority %d", param->Byte(0xc));
    if (flags & 2) {
        text += " Targetting specific target in ";
        text.AppendOperand(param->Byte(9), param->Word(0xa));
    } else {
        text += " Targeting ";
        if (param->Byte(7) < std::size(kReceivers)) text += kReceivers[param->Byte(7)];
        text += " using filter ";
        switch (param->Byte(4)) {
        case kSameRoom:
            text += "In Same Room Only";
            if (flags & 1) {
                text += " targeting rooom in ";
                text.AppendOperand(param->Byte(9), param->Word(0xa));
            }
            break;
        case kSameLevel: text += "On Same Level Only"; break;
        case kOnLot: text += "On Lot"; break;
        case kInsideBuilding: text += "Inside building Only"; break;
        case kOutsideBuilding: text += "OutSide Building Only"; break;
        }
    }
    text += ", getting user data from ";
    text.AppendOperand(param->Byte(0xd), param->Word(0xe));
    text += ", and ";
    text.AppendOperand(param->Byte(0x10), param->Word(0x11));
    text += "))";
    out->Copy(text.Text());
}

void DescribeChangeOutfit(cEdithLanguage &language, const XPrimParam *param, cITSObjectSelector *object, cIGZString *out,
                          uint32_t treeId)
{
    const uint8_t flags = param->Byte(4);
    const bool rebuilds = (flags & 0x10) != 0;

    NodeText text(language, object, treeId, *out);
    text += rebuilds ? "(Rebuild current outfit on sim in " : "(Change Outfit on sim in ";
    text.AppendOperand(param->Byte(0xd), param->Word(0xe));
    if (!rebuilds) {
        if (flags & 1) {
            text += " using Stack Object";
        } else if (flags & 2) {
            text += " using GUID of ";
            if (cITSObjectSelector *const type = FindObjectType(param->Dword(8))) {
                cRZString name;
                type->GetName(&name);
                text += name;
            } else {
                text += " Selector of missing object";
            }
        } else if (flags & 0x40) {
            text += " using GUID in temp0/1";
        } else {
            text += " using that sims outfits";
        }
        text += " as source, using outfit ";
        if (flags & 4) {
            text += "index from ";
            text.AppendOperand(param->Byte(5), param->Word(6));
        } else {
            text.AppendValue(kOutfits, param->Byte(0xc));
        }
        if (flags & 0x20) text += ", clearing GUID pointers in person data fields";
        if (flags & 8) text += ", writing changes to the .iff";
    }
    text += ")";
    out->Copy(text.Text());
}

void DescribeCinematic(cEdithLanguage &language, const XPrimParam *param, cITSObjectSelector *object, cIGZString *out, uint32_t treeId)
{
    enum Flag : uint8_t {
        kFlipped = 0x1,
        kFlipInTemp = 0x2,
        kStartNow = 0x4,
        kShowHouse = 0x8,
        kSceneInVariable = 0x10,
        kGlobalScene = 0x20,
        kSemiGlobalScene = 0x40,
    };
    const uint16_t scene = param->Word(4);
    const uint8_t flags = param->Byte(9);

    NodeText text(language, object, treeId, *out);
    if (flags & kSceneInVariable) {
        text += "(Using scene name index found in ";
        text.AppendOperand(param->Byte(0xa), param->Word(0xb));
    } else {
        text += "(Using Scene ";
        cRZString name;
        if (flags & kGlobalScene) {
            auto *const globals = static_cast<cITSObjectFileRef *>(TSGlobals()->GetObjectDefTable()->GetConstantsSegment());
            FindName(kScenes, scene, globals->GetGroup(), name);
        } else if (flags & kSemiGlobalScene) {
            FindSemiGlobalName(kScenes, scene, object, name);
        } else {
            FindPrivateName(kScenes, scene, object, name);
        }
        text += name;
    }
    text += ", Using array found in objID in ";
    text.AppendOperand(param->Byte(0xd), param->Word(0xe));
    if (flags & kFlipped) text += ", Flip Cinematic Anims Horizontally";
    if (flags & kFlipInTemp) text += ", Pass in Flip Cinematic Anims Horizontally value in temp 0";
    if (flags & kStartNow) text += ", Start Animations Now";
    if (flags & kShowHouse) text += ", Show Entire House";
    text += ")";
    out->Copy(text.Text());
}

void DescribeSatisfyWant(cEdithLanguage &language, const XPrimParam *param, cITSObjectSelector *object, cIGZString *out, uint32_t treeId)
{
    enum WantObject : uint32_t { kValue, kPerson, kObject, kObjectCategory, kSkill, kCareer }; // what the want is about

    cRZString name("<unknown want>");
    NodeText details(language, object, treeId);
    if (cITSWantDefinition *const want = TSGlobals()->GetWantFearService()->GetWantDefinition(param->Dword(7))) {
        name.Copy(*want->GetName());
        const uint32_t about = want->GetObjectType();
        switch (about) {
        case kValue: details += " with value "; break;
        case kPerson: details += " with person in "; break;
        case kObject:
        case kObjectCategory: details += " with object in "; break;
        case kSkill: details += " with skill "; break;
        case kCareer: details += " with career "; break;
        }
        if (about <= kCareer) details.AppendOperand(param->Byte(0xb), param->Word(0xc));
        if (about == kSkill || about == kCareer) {
            details += " and level ";
            details.AppendOperand(param->Byte(0xe), param->Word(0xf));
        }
    }

    NodeText text(language, object, treeId, *out);
    text += "( Satisfying want ";
    text += name;
    text += " on Sim in ";
    text.AppendOperand(param->Byte(4), param->Word(5));
    text += details.Text();
    text += ")";
    out->Copy(text.Text());
}

void DescribeFollowSim(cEdithLanguage &language, const XPrimParam *param, cITSObjectSelector *object, cIGZString *out, uint32_t treeId)
{
    const int16_t array = static_cast<int16_t>(param->Word(0xa));

    NodeText text(language, object, treeId, *out);
    text += "( Follow Sim in ";
    text.AppendOperand(param->Byte(4), param->Word(5));
    text += ", output result to ";
    text += param->Byte(9) ? " stack object's object array: " : " my object array: ";
    bool isNamed = false;
    if (cITSBehavior *const behavior = object->GetBehavior()) {
        const SetString name(kObjectArrays, array, behavior->GetPrivateGroup());
        isNamed = name.IsLoaded();
        if (isNamed) text += name.Text();
    }
    if (!isNamed) text.AppendFormat("%d", array);
    text += ")";
    out->Copy(text.Text());
}

void DescribeLuaScript(cEdithLanguage &language, const XPrimParam *param, cITSObjectSelector *object, cIGZString *out, uint32_t treeId)
{
    enum Flag : uint8_t { kInFile = 0x1, kPrivateScript = 0x2, kSemiGlobalScript = 0x4, kHasParameters = 0x8 };
    constexpr uint32_t kLuaTextType = 0x4d45f8e6; // the resource type of the objects' Lua files
    const uint16_t set = param->Word(4);
    const uint16_t entry = param->Word(6); // counts from 0
    const uint8_t flags = param->Byte(8);

    const char *scope = "Global";
    uint32_t group = kGlobalStrings;
    if (flags & kPrivateScript) {
        scope = "Private";
        group = object->GetGroup();
    } else if (flags & kSemiGlobalScript) {
        scope = "Semi-Global";
        group = object->GetSecondGroup();
    }

    NodeText text(language, object, treeId, *out);
    cTSString description;
    description.Construct(set, entry, group, 1, cTSString::kStringTableType);
    text += description.mString;
    text += " (";
    if (flags & kInFile) {
        text += scope;
        text += " - ";
        cTSString script;
        script.Construct(set, entry, group, 1, kLuaTextType);
        if (script.mString.IsEmpty()) text += "defined in objLua file";
        else text += script.mString;
    } else {
        text += "defined in description";
    }
    if (flags & kHasParameters) {
        text += ", Passing in params where param 0 = ";
        text.AppendOperand(param->Byte(0xa), param->Word(0xb));
        text += ", param 1 = ";
        text.AppendOperand(param->Byte(0xd), param->Word(0xe));
        text += ", param 2 = ";
        text.AppendOperand(param->Byte(0x10), param->Word(0x11));
    }
    text += ")";
    out->Copy(text.Text());
}

} // namespace edith
