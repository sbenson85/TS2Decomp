#pragma once
#include "rz/cRZString.h"
#include "ts/cEdithLanguageFormattersL0.h"

#include <cstdint>

class XPrimParam;
class cEdithLanguage;
class cITSObjectSelector;

// What the describers of ts/cEdithLanguageFormattersL1B.h are written with.
namespace edith {

// String sets StringSet does not have. Those of the first group are in the package's group "behavior"...
constexpr StringSet kExpressionOperators{0x88};
constexpr StringSet kNewObjectPlaces{0xa7};
constexpr StringSet kDialogTypes{0xd9};
constexpr StringSet kNamedTreeKinds{0xde};
constexpr StringSet kDialogEngagements{0xed};
constexpr StringSet kGoodLocationKinds{0xef};
constexpr StringSet kDialogIcons{0xf4};
// ... and these are an object's own, a semi-global file's, or the global objects'.
constexpr StringSet kObjectAnimations{0x86};
constexpr StringSet kMeshGroups{0x87};
constexpr StringSet kMaterials{0x88};
constexpr StringSet kWindowControls{0x96};
constexpr StringSet kDialogTexts{0x12d};
constexpr StringSet kNamedTrees{0x12f};
constexpr StringSet kDebugTexts{0x132};

// Whose data an operand is, as the set kDataOwners names them: the ones the describers know themselves.
enum KnownOwner : uint8_t { kMyData = 0x03, kLiteralValue = 0x07, kTemp = 0x08, kParameterValue = 0x09, kLocalVariable = 0x19 };

// Whose string set a number is looked up in.
enum class SetHolder { kObject, kSemiGlobal, kGlobal };
constexpr SetHolder HolderOf(bool isGlobal, bool isSemiGlobal)
{
    return isGlobal ? SetHolder::kGlobal : isSemiGlobal ? SetHolder::kSemiGlobal : SetHolder::kObject;
}

// An entry of a string set by its own number, not a value's (see SetString), loaded without the flag SetString loads with.
class SetEntry {
public:
    SetEntry(StringSet set, uint32_t entry, uint32_t group, uint32_t resourceType = cTSString::kStringTableType)
    {
        mText.Construct(set, static_cast<uint16_t>(entry), group, resourceType);
    }
    SetEntry(const SetEntry &) = delete;
    SetEntry &operator=(const SetEntry &) = delete;

    bool IsLoaded() const { return mText.mLoaded != 0; }
    const cRZString &Text() const { return mText.mString; }

private:
    cTSString mText;
};

inline const char *OrUnknown(const cRZString &name) { return name.IsEmpty() ? "???" : name.ToChar(); }

// The description of a node while it is written. Everything is appended.
class NodeDescription {
public:
    // Starts with what `out` says already.
    NodeDescription(cEdithLanguage &language, cITSObjectSelector *object, const cIGZString &out, uint32_t treeId);

    NodeDescription &operator<<(const char *words);
    NodeDescription &operator<<(const cRZString &words);
    NodeDescription &Format(const char *format, ...);
    // What the set calls the value, or its quoted number.
    NodeDescription &Value(StringSet set, uint32_t value);
    // The name of a variable. Operands pack its owner and its index there into three bytes.
    NodeDescription &Variable(uint32_t owner, uint16_t index);
    NodeDescription &PackedVariable(const XPrimParam &param, uint32_t offset);
    // " Event Tree: " after whose it is, and its name; tree 0 is none.
    NodeDescription &EventTree(uint8_t scope, uint16_t eventTreeId);
    // The name of the object definition with the GUID.
    NodeDescription &Definition(uint32_t guid);

    // The group the holder's string sets are in, for the node's object; 0: it has no semi-global file.
    uint32_t FindSetGroup(SetHolder holder) const;

    void StartAgain(const char *words) { mText = words; }
    void CopyTo(cIGZString *out) const { out->Copy(mText); }

private:
    cEdithLanguage &mLanguage;
    cITSObjectSelector *mObject;
    uint32_t mTreeId;
    cRZString mText;
};

} // namespace edith
