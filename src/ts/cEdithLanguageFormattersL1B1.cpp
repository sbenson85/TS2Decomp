// The describers of primitives that move, animate, dress, make and time objects.
#include "ts/cEdithLanguageFormattersL1B.h"

#include "simantics/SimAnticsParams.h"
#include "simantics/cTSBehavior.h"
#include "ts/cEdithLanguageFormattersL1BText.h"
#include "ts/cTSObjectSelector.h"

namespace edith {

// ---- animations ----

namespace {

// The set of an object's animations, by who they are for. The others an operand can say mean kObjectAnimations.
enum AnimationList : uint8_t {
    kGlobalAnimations = 0x80,
    kAdultAnimations = 0x81,
    kChildAnimations = 0x82,
    kSocialAnimations = 0x83,
    kToddlerAnimations = 0x89,
    kTeenAnimations = 0x8a,
    kElderAnimations = 0x8b,
    kCatAnimations = 0x8c,
    kDogAnimations = 0x8d,
    kBabyAnimations = 0x91,
    kPuppyAnimations = 0x99,
    kKittenAnimations = 0x9a,
};

const char *FindListName(uint8_t list)
{
    switch (list) {
    case kGlobalAnimations: return "Global list";
    case kAdultAnimations: return "Adult list";
    case kChildAnimations: return "Child list";
    case kSocialAnimations: return "Social Interaction list";
    case kToddlerAnimations: return "Toddler list";
    case kTeenAnimations: return "Teen list";
    case kElderAnimations: return "Elder list";
    case kCatAnimations: return "Cat list";
    case kDogAnimations: return "Dog list";
    case kBabyAnimations: return "Baby list";
    case kPuppyAnimations: return "Puppy list";
    case kKittenAnimations: return "Kitten list";
    default: return nullptr;
    }
}

void AppendAnimationNumber(NodeDescription &text, uint16_t animation, bool isInVariable)
{
    text << (isInVariable ? "anim id in s.v. " : "anim id ");
    text.Format("%d", animation);
}

// The animation's name in the object's own set, or after "S: " in its semi-global file's.
void AppendAnimationName(NodeDescription &text, StringSet list, uint16_t animation)
{
    text << ", name: ";
    const SetString own(list, animation, text.FindSetGroup(SetHolder::kObject));
    if (!own.Text().IsEmpty()) {
        text << own.Text();
        return;
    }
    if (const uint32_t semiGlobals = text.FindSetGroup(SetHolder::kSemiGlobal)) {
        const SetString shared(list, animation, semiGlobals);
        if (!shared.Text().IsEmpty()) {
            text << "S: " << shared.Text();
            return;
        }
    }
    text << "???";
}

void AppendListedAnimation(NodeDescription &text, uint8_t list, uint16_t animation, bool isInVariable)
{
    AppendAnimationNumber(text, animation, isInVariable);
    const char *const listName = FindListName(list);
    text << " from " << (listName ? listName : "Object list");
    if (list == kGlobalAnimations) {
        // ORIGINAL-BUG: a global animation is looked up in the object's own adult list (0x438d04, 0x43a15c).
        // DEVIATION(init): one that isn't there, the game takes from the set an uninitialised variable says (0x438e50, 0x43a2a8).
        const SetString name(StringSet{kAdultAnimations}, animation, text.FindSetGroup(SetHolder::kObject));
        text << ", name: " << OrUnknown(name.Text());
        return;
    }
    AppendAnimationName(text, listName ? StringSet{list} : kObjectAnimations, animation);
}

} // namespace

void DescribeAnimateObject(cEdithLanguage &language, const XPrimParam &param, cITSObjectSelector *object, cIGZString *out,
                           uint32_t treeId)
{
    enum Flag : uint8_t {
        kFlipped = 1,
        kSpeedInTemp = 2,
        kIsInVariable = 4,
        kInterruptible = 8,
        kStartAtTag = 0x10,
        kLoopCount = 0x20,
        kNoBlendOut = 0x40,
        kNoBlendIn = 0x80,
    };
    enum MoreFlag : uint8_t { kFlipInTemp = 1, kSync = 4, kAlignBlendOut = 8, kNotHurryable = 0x80 };
    const uint16_t animation = param.Word(4);
    const uint8_t flags = param.Byte(6), moreFlags = param.Byte(0xe);

    NodeDescription text(language, object, *out, treeId);
    text << "(";
    AppendAnimationNumber(text, animation, flags & kIsInVariable);
    AppendAnimationName(text, kObjectAnimations, animation);
    text << " affecting ";
    text.PackedVariable(param, 0xa);
    text << ", ";
    text.EventTree(param.Byte(0xd), param.Word(8));
    if (flags & kInterruptible) text << ", Interruptible";
    if (flags & kFlipped) text << ", Flipped";
    if (flags & kStartAtTag) text << ", Start at tag in Temp 0";
    if (flags & kLoopCount) text << ", Loop Count in Temp 1";
    if (flags & kNoBlendIn) text << ", No Blend in";
    if (flags & kNoBlendOut) text << ", No Blend out";
    if (flags & kSpeedInTemp) text << ", Anim Speed in Temp2";
    if (moreFlags & kFlipInTemp) text << ", Flip Flag in Temp 3";
    if (moreFlags & kSync) text << ", Sync to calling objects Anim";
    if (moreFlags & kAlignBlendOut) text << ", Align blend out with to calling objects Anim";
    if (moreFlags & kNotHurryable) text << ", Not Hurryable";
    text << ")";
    text.CopyTo(out);
}

void DescribeAnimateOverlay(cEdithLanguage &language, const XPrimParam &param, cITSObjectSelector *object, cIGZString *out,
                            uint32_t treeId)
{
    enum Flag : uint8_t {
        kFlipped = 1,
        kSpeedInTemp = 2,
        kIsInVariable = 4,
        kInterruptible = 8,
        kStartAtTag = 0x10,
        kLoopCount = 0x20,
        kNoBlendOut = 0x40,
        kNoBlendIn = 0x80,
    };
    enum MoreFlag : uint8_t { kFlipInTemp = 1, kSync = 0x10, kAlignBlendOut = 0x20, kOwnersList = 0x40 };
    const uint8_t flags = param.Byte(6), moreFlags = param.Byte(0x13);

    NodeDescription text(language, object, *out, treeId);
    text << "(";
    AppendListedAnimation(text, param.Byte(0xd), param.Word(4), flags & kIsInVariable);
    text << " affecting ";
    text.PackedVariable(param, 0xa);
    text << ", ";
    text.EventTree(param.Byte(0x12), param.Word(8));
    if (flags & kInterruptible) text << ", Interruptible";
    if (flags & kFlipped) text << ", Flipped";
    if (flags & kNoBlendIn) text << ", No Blend in";
    if (flags & kNoBlendOut) text << ", No Blend out";
    if (flags & kStartAtTag) text << ", Start at tag in Temp 0";
    if (flags & kLoopCount) text << ", Loop Count in Temp 1";
    if (flags & kSpeedInTemp) text << ", Anim Speed in Temp 2";
    if (moreFlags & kFlipInTemp) text << ", Flip Flag in Temp 3";
    if (moreFlags & kSync) text << ", Sync to calling objects Anim";
    if (moreFlags & kAlignBlendOut) text << ", Align blend out with to calling objects Anim";
    if (moreFlags & kOwnersList) text << ", Using tree owners anim list";
    if (param.Byte(0x10) & 1) text << ", Not Hurryable";
    switch (param.Byte(0xf)) {
    case 0: text << ", low priority"; break;
    case 1: text << ", medium priority"; break;
    case 2: text << ", high priority"; break;
    }
    text << ")";
    text.CopyTo(out);
}

void DescribeAnimateStop(cEdithLanguage &language, const XPrimParam &param, cITSObjectSelector *object, cIGZString *out,
                         uint32_t treeId)
{
    enum Flag : uint8_t {
        kFlipped = 1,
        kBlendedOut = 2,
        kIsInVariable = 4,
        kFlipInTemp = 8,
        kShortBlendOut = 0x20,
        kBothWays = 0x40,
    };
    const uint8_t flags = param.Byte(6);

    NodeDescription text(language, object, *out, treeId);
    text << "(";
    switch (param.Byte(0xb)) {
    case 0: AppendListedAnimation(text, param.Byte(0xa), param.Word(4), flags & kIsInVariable); break;
    case 1: text << "All Overlay animations"; break;
    case 2: text << "All Full Body Animations"; break;
    case 3: text << "All Animations"; break;
    case 4: text << "Carry Poses"; break;
    case 5: text << "Idle Animations"; break;
    case 6: text << "Gesture Animations"; break;
    case 7: text << "Reaction Animations"; break;
    case 8: text << "Normal Animations"; break;
    case 9: text << "Facial Animations"; break;
    case 0xa: text << "Facial Idle Animations"; break;
    case 0xb: text << "Receptivity Animations"; break;
    default: text << "Unknown Type"; break;
    }
    text << " affecting ";
    text.PackedVariable(param, 7);
    if (flags & kFlipped) text << ", Flipped";
    if (flags & kBlendedOut) text << ", blended Out";
    if (flags & kShortBlendOut) text << ", short blended Out";
    if (flags & kFlipInTemp) text << ", Flip Flag in Temp 3";
    if (flags & kBothWays) text << ", Stopping normal AND flipped anims";
    text << ", Priority ";
    switch (param.Byte(0xc)) {
    case 0: text << "Any"; break;
    case 1: text << "Low"; break;
    case 2: text << "Medium"; break;
    default: text << "High"; break;
    }
    text << ")";
    text.CopyTo(out);
}

// ---- looks ----

void DescribeMaterialChange(cEdithLanguage &language, const XPrimParam &param, cITSObjectSelector *object, cIGZString *out,
                            uint32_t treeId)
{
    enum Flag : uint8_t {
        kMeshInObject = 1, // the mesh or the material is of the object in the variable at 0xc, else of this one
        kGlobalMaterial = 2,
        kSemiGlobalMaterial = 4,
        kMaterialInObject = 8,
        kMaterialInTemp = 0x10,
        kMeshInTemp = 0x20,
        kGlobalMesh = 0x40,
        kSemiGlobalMesh = 0x80,
    };
    enum MoreFlag : uint8_t { kMovingTexture = 1, kSnapshot = 2 };
    const uint16_t material = param.Word(4);
    const int16_t meshGroup = static_cast<int16_t>(param.Word(7)); // negative: all
    const uint8_t flags = param.Byte(6);
    const bool isMovingTexture = param.Byte(0x11) & kMovingTexture;

    NodeDescription text(language, object, *out, treeId);
    text << "(change Material";
    cRZString name; // of the material, then of the mesh group
    if (param.Byte(0x11) & kSnapshot) {
        text << " using snap shot generated material";
    } else {
        if (flags & kMaterialInObject) {
            text << ", found in obj in ";
            text.PackedVariable(param, 0xc);
        } else {
            text << ", found in me, to: ";
        }
        if (flags & kMaterialInTemp) {
            name = isMovingTexture ? ", using Moving Texture Name index from temp 0" : ", using material index from temp 0";
        } else if (flags & kMaterialInObject) {
            name.Sprintf(isMovingTexture ? ", using Moving Texture Name index %d" : ", using material index %d",
                         material);
        } else {
            const SetHolder holder = HolderOf(flags & kGlobalMaterial, flags & kSemiGlobalMaterial);
            if (const uint32_t group = text.FindSetGroup(holder)) name.Copy(SetString(kMaterials, material, group).Text());
            if (name.IsEmpty()) name = "???";
        }
        text << name;
    }

    if (flags & kMeshInObject) {
        text << ", mesh found in obj in ";
        text.PackedVariable(param, 0xc);
        // ORIGINAL-BUG: a mesh group from a temp is followed by the material's words again (0x442f88).
        if (flags & kMeshInTemp) text << ", using mesh group index from temp 1";
        else name.Sprintf(", using mesh group index %d", meshGroup);
        text << name;
    } else if (flags & kMeshInTemp) {
        text << ", using mesh group index from temp 1";
    } else if (meshGroup < 0) {
        text << ", over all model";
    } else {
        text << ", On Mesh Group: ";
        // ORIGINAL-BUG: without a semi-global file to look in, the material's words stand for the mesh group (0x443040).
        const SetHolder holder = HolderOf(flags & kGlobalMesh, flags & kSemiGlobalMesh);
        if (const uint32_t group = text.FindSetGroup(holder)) name.Copy(SetString(kMeshGroups, meshGroup, group).Text());
        text << OrUnknown(name);
    }
    text << ", affecting ID in ";
    text.PackedVariable(param, 9);
    text << ")";
    text.CopyTo(out);
}

// ---- places ----

void DescribeDirectionTo(cEdithLanguage &language, const XPrimParam &param, cITSObjectSelector *object, cIGZString *out,
                         uint32_t treeId)
{
    enum Flag : uint8_t { kFromVariable = 1 };
    enum MoreFlag : uint8_t { kInDegrees = 2 };
    constexpr uint16_t kMyObjectId = 0xb;

    NodeDescription text(language, object, *out, treeId);
    text << "(";
    text.Variable(param.Word(6), param.Word(4));
    text << " := dir from ";
    if (param.Byte(8) & kFromVariable) text.PackedVariable(param, 9);
    else text.Variable(kMyData, kMyObjectId);
    text << " to stack obj";
    if (param.Byte(0xc) & kInDegrees) text << " in degrees";
    text << ")";
    text.CopyTo(out);
}

void DescribeFindGoodLocation(cEdithLanguage &language, const XPrimParam &param, cITSObjectSelector *object, cIGZString *out,
                              uint32_t treeId)
{
    enum Kind : uint8_t { kSlotInStackVariable = 5, kSlotInLocal = 6, kLiteralSlot = 7, kGlobalSlot = 8 }; // those with a slot
    enum Flag : uint8_t {
        kStartAtLocal = 1,
        kAnyTile = 2,
        kUserEditable = 4,
        kForOtherObject = 8,
        kLevelGround = 0x10,
        kEmptyBorder = 0x20,
        kInFront = 0x40,
        kLineOfSight = 0x80,
    };
    static constexpr const char *kDirections[] = {" N", " NE", " E", " SE", " S", " SW", " W", " NW"};
    const uint8_t kind = param.Byte(4), flags = param.Byte(6);

    NodeDescription text(language, object, *out, treeId);
    text << "(";
    if (kind) text.Value(kGoodLocationKinds, kind);
    if (flags & kForOtherObject) {
        if (kind) text << ", ";
        text << "find location for object in ";
        text.PackedVariable(param, 8);
        text << "relative to object in ";
        text.PackedVariable(param, 0xb);
        const int16_t slot = static_cast<int16_t>(param.Word(0xe));
        switch (kind) {
        case kSlotInStackVariable: text.Format(", routing slot in stack var %d", slot); break;
        case kSlotInLocal: text.Format(", routing slot in local var %d", slot); break;
        case kLiteralSlot: text.Format(", literal routing slot %d", slot); break;
        case kGlobalSlot: text.Format(", global routing slot %d", slot); break;
        }
        text << ", facing";
        const uint8_t excluded = param.Byte(7);
        for (unsigned i = 0; i < 8; ++i)
            if (!(excluded >> i & 1)) text << kDirections[i];
    } else if (flags & kStartAtLocal) {
        if (kind) text << ", ";
        text << "start at ";
        text.Variable(kLocalVariable, param.Byte(5));
    }
    if (flags & kUserEditable) text << ", user editable";
    if (!(flags & kAnyTile)) text << ", prefer empty";
    if (flags & kLevelGround) text << ", on level ground";
    if (flags & kEmptyBorder) text << ", with empty border";
    if (flags & kInFront) text << ", begin in front of refobj";
    if (flags & kLineOfSight) text << ", with line of site to center";
    text << ")";
    text.CopyTo(out);
}

void DescribeGotoRoutingSlot(cEdithLanguage &language, const XPrimParam &param, cITSObjectSelector *object, cIGZString *out,
                             uint32_t treeId)
{
    enum SlotKind : uint16_t { kSlotInParameter = 0, kLiteralSlot = 1, kGlobalSlot = 2, kSlotInLocal = 3 };
    enum Flag : uint8_t { kNoFailureTrees = 1, kLiteralInTemp = 2, kIgnoreFootprint = 4, kOtherAltitudes = 8 };
    const uint16_t slot = param.Word(4);
    const uint8_t flags = param.Byte(8);

    NodeDescription text(language, object, *out, treeId);
    text << "(";
    switch (param.Word(6)) {
    case kSlotInParameter:
        text << "in ";
        text.Variable(kParameterValue, slot);
        break;
    case kLiteralSlot:
        if (flags & kLiteralInTemp) text << "From Slot index in Temp 0";
        else text.Format("#%d", static_cast<int16_t>(slot));
        break;
    case kGlobalSlot: text.Format("global: #%d", static_cast<int16_t>(slot)); break;
    case kSlotInLocal:
        text << "in ";
        text.Variable(kLocalVariable, slot);
        break;
    default: text.Format("??? %d", static_cast<int16_t>(slot)); break;
    }
    if (flags & kNoFailureTrees) text << ", no failure trees";
    if (flags & kIgnoreFootprint) text << ", ignoring dest obj footprint";
    if (flags & kOtherAltitudes) text << ", allow different altitudes";
    text << ")";
    text.CopyTo(out);
}

void DescribeSnapInto(cEdithLanguage &language, const XPrimParam &param, cITSObjectSelector *object, cIGZString *out,
                      uint32_t treeId)
{
    enum Flag : uint8_t { kSlotInTemp = 1, kTestOnly = 2, kResetRootBones = 4 };
    const uint8_t flags = param.Byte(0xf);

    NodeDescription text(language, object, *out, treeId);
    text << "(Snap Object in ";
    text.PackedVariable(param, 4);
    text << " into Object in ";
    text.PackedVariable(param, 7);
    if (flags & kSlotInTemp) text << ", using slot # in temp 0";
    else text.Format(",using slot number %d", param.Byte(0xa));
    if (flags & kTestOnly) text << ", TEST ONLY";
    if (flags & kResetRootBones) text << ", Reset root bones";
    text << ")";
    text.CopyTo(out);
}

namespace {

// Where on an object an end of a ray is.
void AppendRayEnd(NodeDescription &text, uint8_t kind, uint8_t slot)
{
    text << " using ";
    switch (kind) {
    case 0: text << " point at 3/4 height of object."; return;
    case 1: text << " targeting slot"; break;
    case 2: text << " routing slot"; break;
    default: text << " containment slot"; break;
    }
    text.Format(", slot number %d.", slot);
}

} // namespace

void DescribeRayTrace(cEdithLanguage &language, const XPrimParam &param, cITSObjectSelector *object, cIGZString *out,
                      uint32_t treeId)
{
    enum Flag : uint8_t { kIgnoreWindows = 1 };
    const bool isIntoWorld = param.Byte(4) != 0;

    NodeDescription text(language, object, *out, treeId);
    text << "(RayTrace From Object in ";
    text.PackedVariable(param, 5);
    AppendRayEnd(text, param.Byte(8), param.Byte(9));
    if (isIntoWorld) {
        text << " into the world. Object hit stored in Temp 0.";
    } else {
        text << " To Object in ";
        text.PackedVariable(param, 0xc);
        AppendRayEnd(text, param.Byte(0xf), param.Byte(0x10));
    }
    if (param.Byte(0x13) & kIgnoreWindows) text << " Windows Ignored.";
    text << ")";
    text.CopyTo(out);
}

// ---- new objects ----

void DescribeCreateObject(cEdithLanguage &language, const XPrimParam &param, cITSObjectSelector *object, cIGZString *out,
                          uint32_t treeId)
{
    enum Place : int8_t { kInStackObjectSlot = 4, kInLocal = 8, kInLocalToo = 9, kInTempObjectSlot = 0xa }; // see kNewObjectPlaces
    enum Flag : uint8_t {
        kNoDuplicate = 1,
        kPassObjectIds = 2,
        kIsNeighbor = 4,
        kFailIfOccupied = 8,
        kPassTemp = 0x10,
        kGuidInToken = 0x40,
        kGuidInTemps = 0x80,
    };
    enum MoreFlag : uint8_t { kMoveInSim = 1, kCopyMaterials = 2 };
    const int8_t place = static_cast<int8_t>(param.Byte(8));
    const uint8_t flags = param.Byte(9), moreFlags = param.Byte(0xe);

    NodeDescription text(language, object, *out, treeId);
    text << "(";
    if (flags & kIsNeighbor) text << "neighbor in stack obj";
    else if (flags & kGuidInToken) text << "from GUID in temp Inventory Token";
    else if (flags & kGuidInTemps) text << "from GUID in temp0/1";
    else text.Definition(param.Dword(4));
    text << ", place ";
    if (place == kInStackObjectSlot || place == kInTempObjectSlot) {
        text << (place == kInStackObjectSlot ? "in stack objs slot " : "in obj in temp 0's slot ");
        text.Format("%d ", param.Byte(0xd));
    } else {
        text.Value(kNewObjectPlaces, place);
    }
    if (place == kInLocal || place == kInLocalToo) {
        text << " ";
        text.Variable(kLocalVariable, static_cast<int8_t>(param.Byte(0xa)));
    }
    if (flags & kPassObjectIds) text << ", pass object ids to main";
    else if (flags & kPassTemp) text << ", pass temp 0 to main";
    if (flags & kNoDuplicate) text << ", do not duplicate";
    if (flags & kFailIfOccupied) text << ", fail if tile is non-empty";
    if (moreFlags & kMoveInSim) text << ", Moving in a new Sim";
    if (moreFlags & kCopyMaterials) text << ", copying design mode materials from object in temp5";
    text << ")";
    text.CopyTo(out);
}

void DescribeMakeNewCharacter(cEdithLanguage &language, const XPrimParam &param, cITSObjectSelector *object, cIGZString *out,
                              uint32_t treeId)
{
    enum Flag : uint8_t {
        kIsBaby = 1,
        kFirstParentIsNeighbor = 2,
        kSecondParentIsNeighbor = 4,
        kGuidInTemps = 8,
        kGuidInToken = 0x10,
        kFromBin = 0x20,
        kThumbnailOutfit = 0x40,
        kOutfitGuidInTemps = 0x80,
    };
    const uint8_t flags = param.Byte(0xd);

    NodeDescription text(language, object, *out, treeId);
    if (flags & kIsBaby) {
        text << (flags & kFirstParentIsNeighbor ? "(Creating Baby using Neighbor ID in " : "(Creating Baby using ID in ");
        text.PackedVariable(param, 0xa);
        text << (flags & kSecondParentIsNeighbor ? " as parent 1 and Neighor ID in " : " as parent 1 and ID in ");
        text.PackedVariable(param, 7);
        text << " as parent 2";
    } else {
        text << "(age in ";
        text.Variable(kLocalVariable, param.Byte(5));
        text << ", gender in ";
        text.Variable(kLocalVariable, param.Byte(6));
        text << ", skin color in";
        text.Variable(kLocalVariable, param.Byte(4));
    }
    if (flags & kGuidInTemps) text << ", Getting data from object with GUID in temp0/1";
    else if (flags & kGuidInToken) text << ", Getting data from object with GUID in temp Token";
    if (flags & kFromBin) text << ", Getting character from Bin";
    if (flags & kThumbnailOutfit) {
        text << ", Using external guid for Thumbnail Outfit from ";
        if (flags & kOutfitGuidInTemps) text << "GUID in temp2/3";
        else text.Definition(param.Dword(0xe));
    }
    text << ")";
    text.CopyTo(out);
}

// ---- timers ----

void DescribeOnTimer(cEdithLanguage &language, const XPrimParam &param, cITSObjectSelector *object, cIGZString *out,
                     uint32_t treeId)
{
    enum Action : uint8_t { kStart = 0, kModify = 1, kDelete = 2 };
    enum Flag : uint8_t { kUseCurrentParameters = 1, kLooping = 2, kResetTicks = 4, kTicksInTemp = 8 };
    const uint8_t action = param.Byte(0x13), flags = param.Byte(9);

    NodeDescription text(language, object, *out, treeId);
    switch (action) {
    case kStart: text << "( Start Timer"; break;
    case kModify: text << "( Modify Timer"; break;
    case kDelete: text << "( Delete Timer"; break;
    }
    if (action != kDelete) {
        if (flags & kTicksInTemp) text << ", Getting ticks till fire from temp 1";
        else text.Format(", Ticks till fire %d", param.Word(4));
        text << " Using ";
        text.EventTree(param.Byte(6), param.Word(7));
        if (flags & kLooping) text << ", Looping";
        if (flags & kUseCurrentParameters) {
            text << ", using current params as event tree params";
        } else {
            text << ", passing in params found in  ";
            text.PackedVariable(param, 0xa);
            text << ", ";
            text.PackedVariable(param, 0xd);
            text << ", ";
            text.PackedVariable(param, 0x10);
        }
        if (action == kModify && flags & kResetTicks) text << ", Reset Timer Ticks";
    }
    text << ")";
    text.CopyTo(out);
}

} // namespace edith
