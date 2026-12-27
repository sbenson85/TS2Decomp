#pragma once
#include "rz/cRZString.h"
#include "ts/cEdithLanguageFormattersL0.h"

#include <cstdint>

class cEdithLanguage;
class cITSObjectSelector;

// What the describers of ts/cEdithLanguageFormattersL1A.h share: the text they write, and where the names in it come from.
namespace edith {

// Whose data an operand is (the string set kDataOwners names them): those the describers choose themselves.
enum DataOwner : uint8_t {
    kOwnerMy = 0x03,
    kOwnerLiteral = 0x07,
    kOwnerTemp = 0x08,
    kOwnerParameter = 0x09,
    kOwnerMyMotive = 0x0e,
    kOwnerLocal = 0x19,
};

// More of the debugger's own string sets (package group "behavior").
constexpr StringSet kSetToNextKinds{0xa4};
constexpr StringSet kInteractionPriorities{0xe0};
constexpr StringSet kExpenseTypes{0xf0};
constexpr StringSet kOutfits{0xfa};

// The string sets an object has for its own things, in its group, its semi-globals' or the global one.
enum ObjectStringSet : uint16_t {
    kAdultAnimations = 0x81,
    kChildAnimations = 0x82,
    kSocialAnimations = 0x83,
    kObjectAnimations = 0x86,
    kToddlerAnimations = 0x89,
    kTeenAnimations = 0x8a,
    kElderAnimations = 0x8b,
    kCatAnimations = 0x8c,
    kDogAnimations = 0x8d,
    kLights = 0x8e,
    kEffects = 0x8f,
    kBabyAnimations = 0x91,
    kConversationIcons = 0x95,
    kScenes = 0x97,
    kPuppyAnimations = 0x99,
    kKittenAnimations = 0x9a,
    kRelationshipVariables = 0x102,
    kActionStrings = 0x12e,
};

constexpr uint32_t kGlobalStrings = 0x7fd46cd0; // the group of the global objects' string sets

// The description of one node while it is written.
class NodeText {
public:
    NodeText(cEdithLanguage &language, cITSObjectSelector *object, uint32_t treeId) : mLanguage(language), mObject(object), mTreeId(treeId) {}
    NodeText(cEdithLanguage &language, cITSObjectSelector *object, uint32_t treeId, const cIGZString &text)
        : mLanguage(language), mObject(object), mTreeId(treeId), mText(text)
    {
    }

    NodeText &operator+=(const char *text)
    {
        mText.Append(text);
        return *this;
    }
    NodeText &operator+=(const cIGZString &text)
    {
        mText.Append(text);
        return *this;
    }
    void AppendFormat(const char *format, ...);
    void AppendValue(StringSet set, uint32_t value) { AppendValueName(mText, set, value); }
    // The name of a variable: whose data it is, and its index there.
    void AppendOperand(uint32_t owner, uint32_t index) { NameOperand(owner, index, mText); }
    void NameOperand(uint32_t owner, uint32_t index, cIGZString &name); // appends it to `name` instead
    // The tree that animations and looks send their events to: its scope (0 private, 1 semi-global, else global) and name.
    void AppendEventTree(uint8_t scope, uint16_t treeId);

    const cRZString &Text() const { return mText; }

private:
    cEdithLanguage &mLanguage;
    cITSObjectSelector *mObject;
    uint32_t mTreeId;
    cRZString mText;
};

// What a string set in some group calls a value; empty without a name.
void FindName(uint16_t set, uint32_t value, uint32_t group, cRZString &name);
// The same in the group of the object's own strings, and in its semi-globals' (false: it has none, and `name` is left alone).
void FindPrivateName(uint16_t set, uint32_t value, cITSObjectSelector *object, cRZString &name);
bool FindSemiGlobalName(uint16_t set, uint32_t value, cITSObjectSelector *object, cRZString &name);
// An object's own name for an animation, or its semi-globals' after "S: "; "???" for none.
void FindAnimationName(ObjectStringSet list, uint32_t animation, cITSObjectSelector *object, cRZString &name);

// The kind of objects with this GUID; null: there is none.
cITSObjectSelector *FindObjectType(uint32_t guid);
// Its name, or the GUID of one there is none of.
void AppendObjectType(NodeText &text, uint32_t guid);

} // namespace edith
