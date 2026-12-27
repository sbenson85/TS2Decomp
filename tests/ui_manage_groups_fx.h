#pragma once
// The world of the Manage Groups dialog (tests/ui_winproc_manage_groups.cpp): its window and controls, the neighbourhood
// with its groups' tokens and strings, the neighbours, families and people it asks, as fakes that keep state and log what is
// done to them. tests/ui_sim_dialog_fx.h says how a case runs.
#include "ui_dialog_previews_fx.h"

#include "rz/ServiceGetters.h"
#include "rz/cRZUnknownList.h"
#include "ts/DataTableValue.h"
#include "ts/cITSDataTables.h"
#include "ts/cTSInventoryToken.h"
#include "ui/UINameText.h"
#include "ui/cTSWinProcGroupNameDialog.h"
#include "ui/cTSWinProcManageGroups.h"

#include <algorithm>
#include <climits>

namespace manage_groups_test {

using namespace simdlg;
using Dialog = cTSWinProcManageGroups;
using A = cTSWinProcManageGroupsAdapters;

constexpr uint32_t kPersonIid = 0x5a69d3d5, kKnownSimIid = 0x37f2931f;
constexpr uint32_t kYes = 0x5301814c; // what the message box answers for its yes button
constexpr uint32_t kCaller = 0x00010005;

// Only the low half of a 16-bit answer means anything.
inline uint32_t Ax(uint32_t value) { return 0x5a5a0000u | (value & 0xffff); }

// fakes: cITSObjectSelector, for what it says of a Sim or of the object a tree belongs to.
struct SelectorThing : Thing {
    std::string first, last;
    uint32_t guid;
    // fakes: cITSObjectFileRef
    Thing *source = nullptr, *objectFile = nullptr;
    SelectorThing(const std::string &name, uint32_t itsGuid, const std::string &firstName, const std::string &lastName)
        : Thing(name), first(firstName), last(lastName), guid(itsGuid)
    {
        Answer(28, [this] { return guid; });
        // Counted, as what the copy allocates is the caller's.
        On(49, 1, [this](void *, const uint32_t *a) { return CopyTo(a[0], first); });
        On(51, 1, [this](void *, const uint32_t *a) { return CopyTo(a[0], last); });
        Answer(67, [this] { return source ? U(source->get()) : 0u; });
        Answer(70, [this] { return objectFile ? U(objectFile->get()) : 0u; });
    }
    static uint32_t CopyTo(uint32_t out, const std::string &text)
    {
        reinterpret_cast<cIGZString *>(out)->FromChar(text.c_str());
        return Al(true);
    }
};

enum Age { kBaby, kChild, kTeen, kYoungAdult, kAdult, kElder };

// fakes: cITSPerson
struct PersonThing : Thing {
    Thing *simObject = nullptr;
    uint32_t unlisted = 0;
    Age age = kAdult;
    explicit PersonThing(const std::string &name) : Thing(name)
    {
        faces[kPersonIid] = this;
        Answer(8, [this] { return simObject ? U(simObject->get()) : 0u; });
        Do(10, 2, [this](const uint32_t *a) { return a[0] == 0x44 && a[1] == 1 ? unlisted : 0x77u; });
        for (const auto &[slot, itsAge] : {std::pair{41, kChild}, {42, kTeen}, {43, kYoungAdult}, {44, kAdult}, {45, kElder}})
            Answer(slot, [this, itsAge = itsAge] { return Al(age == itsAge); });
    }
};

// fakes: cITSDataTables, with the perk that lists every neighbour.
struct TablesThing : Thing {
    bool has = false, on = false;
    explicit TablesThing(const std::string &name) : Thing(name)
    {
        Do(29, 2, [this](const uint32_t *a) {
            const auto *key = reinterpret_cast<const DataTableValue *>(a[1]);
            return Al(has && a[0] == 1 && key->GetKind() == DataTableValue::kString && IsPerk(key->GetString()));
        });
        Do(35, 2, [this](const uint32_t *a) {
            return Al(on && a[0] == 1 && IsPerk(reinterpret_cast<const char *>(a[1])));
        });
    }
    static bool IsPerk(const char *text) { return std::strcmp(text, "Head For Numbers") == 0; }
};

// fakes: cITSNeighbor
struct NeighborThing : Thing {
    uint32_t personDataId;
    uint16_t id, family = 3, unlisted = 0;
    Age age = kAdult;
    bool kind11 = false;
    SelectorThing names;
    TablesThing tables;
    NeighborThing(uint32_t person, uint16_t itsId, const std::string &first, const std::string &last)
        : Thing("neighbor " + first), personDataId(person), id(itsId), names(first + ".names", person, first, last),
          tables(first + ".tables")
    {
        Answer(8, [this] { return Ax(id); });
        Answer(10, [this] { return U(names.get()); });
        Do(14, 1, [this](const uint32_t *a) { return (a[0] & 0xff) == 1 ? U(tables.get()) : 0u; });
        Answer(15, [this] { return personDataId; });
        Do(16, 1, [this](const uint32_t *a) { return Ax(a[0] == 0x44 ? unlisted : a[0] == 0x3d ? family : 0x7777); });
        for (const auto &[slot, itsAge] : {std::pair{28, kChild}, {29, kTeen}, {30, kYoungAdult}, {31, kAdult}, {32, kElder}})
            Answer(slot, [this, itsAge = itsAge] { return Al(age == itsAge); });
        Answer(34, [this] { return Al(kind11); });
    }
};

// fakes: cITSFamily
struct FamilyThing : Thing {
    std::vector<uint32_t> members;
    uint32_t homeLot;
    FamilyThing(const std::string &name, std::vector<uint32_t> people, uint32_t lot)
        : Thing(name), members(std::move(people)), homeLot(lot)
    {
        Do(29, 1, [this](const uint32_t *a) {
            return Al(std::find(members.begin(), members.end(), a[0]) != members.end());
        });
        Answer(42, [this] { return homeLot; });
    }
};

// One Sim the caller knows, as the UI bridge lists them (iid 0x37f2931f).
struct KnownThing : Thing {
    KnownThing(uint32_t personDataId, bool answers25, bool answers26) : Thing("known " + Hex(personDataId))
    {
        faces[kKnownSimIid] = this;
        Answer(5, [personDataId] { return personDataId; });
        Answer(25, [answers25] { return Al(answers25); });
        Answer(26, [answers26] { return Al(answers26); });
    }
};

// fakes: cITSInventoryToken, with properties that live.
struct TokenThing : Thing {
    uint32_t guid = 0;
    std::vector<uint16_t> properties;
    TokenThing(const std::string &name, uint32_t itsGuid, std::vector<uint16_t> values)
        : Thing(name), guid(itsGuid), properties(std::move(values))
    {
        Answer(6, [this] { return guid; });
        Say(7, "SetGuid", "x");
        Say(9, "SetFlags", "h");
        Say(11, "AddFlags", "h");
        Answer(18, [this] { return static_cast<uint32_t>(properties.size()); });
        Do(21, 1, [this](const uint32_t *a) {
            const uint32_t index = a[0] & 0xffff;
            return Ax(index < properties.size() ? properties[index] : 0u);
        });
        Do(22, 2, [this](const uint32_t *a) {
            const uint32_t index = a[0] & 0xffff;
            Log(obj.label + ".SetProperty(" + Hex(index) + "," + Hex(a[1] & 0xffff) + ")");
            if (properties.size() <= index) properties.resize(index + 1);
            properties[index] = static_cast<uint16_t>(a[1]);
            return Al(true);
        });
        Do(23, 1, [this](const uint32_t *a) {
            const uint32_t index = a[0] & 0xffff;
            Log(obj.label + ".RemoveProperty(" + Hex(index) + ")");
            properties.erase(properties.begin() + index);
            return Al(true);
        });
    }
};

// A picture that has an image (slot 5) as well.
struct MaskThing : PictureThing {
    // fakes: cIGZBuffer
    Thing image;
    bool hasImage = true;
    MaskThing(const std::string &name, uint32_t id) : PictureThing(name, id), image(name + ".image")
    {
        image.Answer(9, [] { return 61u; });
        image.Answer(10, [] { return 62u; });
        Do(5, 2, [this](const uint32_t *a) {
            if (hasImage && a[0] == cIGZBuffer::kIid) image.HandOut(a[1]);
            return Al(hasImage && a[0] == cIGZBuffer::kIid);
        });
    }
};

inline const Entry kDeletingDestructor{0x6e6ca4, 0, 5, Code(&A::DeletingDestructor)};

struct GroupsScene : ListScene {
    Dialog *d = nullptr; // `object`, for its fields (one layout on both sides)
    static const Entry &DeletingEntry() { return kDeletingDestructor; }

    // fakes: cITSNeighborhood, cITSInventory, cITSStringSet, cITSLotInfo, cITSFamilyManager, cITSNeighborManager,
    // GscObjectTable, GscObjectDefTable, cITSCommonSystem, cITSStringPool
    Thing neighborhood{"neighborhood"}, inventory{"inventory"}, strings{"strings"}, lot{"lot"}, families{"families"},
        neighbors{"neighbors"}, objects{"objects"}, definitions{"definitions"}, bridge{"bridge"},
        commonSystem{"commonSystem"}, stringPool{"stringPool"}, icon{"icon"};
    LabelThing neighborsHeading{"neighborsHeading", Dialog::kNeighborsHeading},
        groupsHeading{"groupsHeading", Dialog::kGroupsHeading}, title{"title", Dialog::kTitle},
        capacity{"capacity", Dialog::kCapacityText};
    ButtonThing add{"add", Dialog::kAddButton}, remove{"remove", Dialog::kRemoveButton},
        newGroup{"newGroup", Dialog::kNewGroupButton}, deleteGroup{"deleteGroup", Dialog::kDeleteGroupButton};
    ListThing neighborList{"neighborList", Dialog::kNeighborList}, memberList{"memberList", Dialog::kMemberList},
        groupList{"groupList", Dialog::kGroupList};
    WindowThing frame{"frame", Dialog::kPortraitFrame};
    MaskThing mask{"mask", 0x9001};
    PictureThing portrait{"portrait", 0x9002};

    // The Sim the dialog is for. fakes: cTSObject
    Thing target{"target"}, targetWithoutPerson{"targetWithoutPerson"};
    PersonThing person{"person"};
    SelectorThing callerInfo{"callerInfo", kCaller, "Cally", "Caller"};
    // The tree that opens the dialog. fakes: cITSObjectHandle, cTSTreeStackElem, cTSBehavior, cITSObjectFileRef
    Thing stackFrame{"stackFrame"}, behavior{"behavior"}, sourceFile{"sourceFile"}, objectFile{"objectFile"},
        globalsFile{"globalsFile"};
    SelectorThing treeOwner{"treeOwner", 0x4000, "", ""};

    // The window of the name dialog, given to it by GiveNameWindow.
    WindowThing nameWindow{"nameWindow", 0x66};
    ButtonThing nameAccept{"nameAccept", 0xa000}, nameCancel{"nameCancel", 0xa001};
    EditThing nameEdit{"nameEdit", 1};

    std::map<uint32_t, NeighborThing *> neighborByPerson;
    std::map<uint32_t, PersonThing *> personById;
    std::map<int16_t, FamilyThing *> familyById;
    std::vector<KnownThing *> known;
    std::map<uint32_t, std::string> stringAt; // of the neighbourhood's string table
    std::vector<void *> tokens; // of the inventory
    std::vector<TokenThing *> allTokens;
    std::map<std::string, int> pooled;
    cRZString lotName{"Lot Name"};
    int32_t counter = 40;
    uint32_t lotId = 7;
    bool hasInventory = true, hasStrings = true, writable = true, hasBridge = true, hasFamilies = true, hasLot = true,
         hasDefinitions = true;
    uint32_t dialogAnswer = kYes;
    int16_t argument = 4;
    std::function<void()> modal = [] {};

    GroupsScene(difftest::Context &context, int whichSide, bool directRoute) : ListScene(context, whichSide, directRoute)
    {
        for (Thing *t : {&neighborhood, &inventory, &strings, &lot, &families, &neighbors, &objects, &definitions, &bridge,
                         &commonSystem, &stringPool, &icon, &target, &targetWithoutPerson, &stackFrame, &behavior, &sourceFile,
                         &objectFile, &globalsFile, &mask.image, static_cast<Thing *>(&mask), static_cast<Thing *>(&portrait),
                         static_cast<Thing *>(&person), static_cast<Thing *>(&callerInfo), static_cast<Thing *>(&treeOwner),
                         static_cast<Thing *>(&nameEdit)})
            Know(*t);
        for (LabelThing *label : {&neighborsHeading, &groupsHeading, &title, &capacity}) KnowBoth(*label);
        for (ButtonThing *button : {&add, &remove, &newGroup, &deleteGroup, &nameAccept, &nameCancel}) KnowBoth(*button);
        for (ListThing *list : {&neighborList, &memberList, &groupList}) KnowBoth(*list);
        for (WindowThing *w : {&frame, &nameWindow, &nameEdit.window}) Know(*w);
        style["kListBoxIconPlumbob"] = "14";
        SetNeighborhood();
        SetTree();
        com.Do(3, 3, [this](const uint32_t *a) {
            Log("com.GetClassObject(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            NewToken("newToken" + N(int32_t(allTokens.size())), 0, {}).HandOut(a[2]);
            return 1u;
        });
        toolbar.Do(82, 5, [this](const uint32_t *a) {
            Log("toolbar.ShowDialog('" + std::string(Text(a[0])) + "','" + Text(a[1]) + "'," + N(int32_t(a[2])) + "," +
                N(int32_t(a[3])) + "," + Tag(a[4]) + ")");
            return dialogAnswer;
        });
        winMgr.On(42, 1, [this](void *, const uint32_t *a) {
            Log("winMgr.DoModal(" + Tag(a[0]) + ") state " + N(int32_t(d->mState)) + " showing " + N(d->mShowing));
            modal();
            return 1u;
        });
        Build(Dialog::kSize, 0x6e6742, cTSWinProcManageGroups_Constructor, "dialog", {8, 0xc});
        d = static_cast<Dialog *>(object);
        if (side == 0) d->mRowHeight = 0; // what the original's constructor leaves unset
    }
    template <class T> void KnowBoth(T &control)
    {
        Know(control);
        Know(control.window);
    }

    void SetNeighborhood()
    {
        globals.Answer(6, [this] { return U(neighborhood.get()); });
        globals.Answer(9, [this] { return hasFamilies ? U(families.get()) : 0u; });
        globals.Answer(10, [this] { return U(neighbors.get()); });
        globals.Answer(15, [this] { return hasBridge ? U(bridge.get()) : 0u; });
        globals.Answer(24, [this] { return hasDefinitions ? U(definitions.get()) : 0u; });
        globals.Answer(26, [this] { return U(objects.get()); });
        neighborhood.Answer(36, [this] { return hasInventory ? U(inventory.get()) : 0u; });
        neighborhood.Do(57, 1, [this](const uint32_t *a) { return hasLot && a[0] == lotId ? U(lot.get()) : 0u; });
        neighborhood.Answer(73, [this] { return hasStrings ? U(strings.get()) : 0u; });
        neighborhood.Do(74, 1, [this](const uint32_t *a) {
            Log("neighborhood.AdjustCounter(" + N(int32_t(a[0])) + ")");
            return static_cast<uint32_t>(counter += int32_t(a[0]));
        });
        lot.Answer(20, [this] { return U(static_cast<cIGZString *>(&lotName)); });
        inventory.Do(15, 1, [this](const uint32_t *a) {
            Log("inventory.AddToken(" + Tag(a[0]) + ")");
            return 1u;
        });
        inventory.Say(19, "PurgeMarkedTokens");
        inventory.Do(28, 1, [this](const uint32_t *a) { return Iterator(a[0], tokens.data()); });
        inventory.Do(29, 1, [this](const uint32_t *a) { return Iterator(a[0], tokens.data() + tokens.size()); });
        strings.On(7, 3, [this](void *, const uint32_t *a) {
            const auto found = stringAt.find(a[1]);
            if (found == stringAt.end() || a[2] != 0xffffffffu) return Al(false);
            reinterpret_cast<cIGZString *>(a[0])->FromChar(found->second.c_str());
            return Al(true);
        });
        strings.Do(10, 3, [this](const uint32_t *a) {
            Log("strings.SetString('" + std::string(Text(a[0])) + "'," + Hex(a[1]) + "," + N(int32_t(a[2])) + ")");
            stringAt[a[1]] = Text(a[0]);
            return 1u;
        });
        strings.Say(21, "Commit");
        strings.Answer(28, [this] { return Al(writable); });
        families.Do(11, 1, [this](const uint32_t *a) {
            const auto found = familyById.find(static_cast<int16_t>(a[0]));
            return found != familyById.end() && a[0] == uint32_t(int32_t(found->first)) && found->second
                       ? U(found->second->get())
                       : 0u;
        });
        families.On(19, 1, [this](void *, const uint32_t *a) {
            auto &ids = *reinterpret_cast<Dialog::FamilyIds *>(a[0]);
            for (const auto &family : familyById) ids.push_back(family.first);
            return 1u;
        });
        neighbors.Do(16, 2, [this](const uint32_t *a) {
            for (const auto &neighbor : neighborByPerson)
                if (neighbor.second->id == a[0] && (a[1] & 0xff) == 1) return U(neighbor.second->get());
            return 0u;
        });
        neighbors.Do(17, 1, [this](const uint32_t *a) {
            const auto found = neighborByPerson.find(a[0]);
            return found == neighborByPerson.end() ? 0u : U(found->second->get());
        });
        neighbors.On(18, 3, [this](void *, const uint32_t *a) {
            Log("neighbors.GetNeighborIds(" + Hex(a[1]) + "," + N((a[2] & 0xff) != 0) + ")");
            auto &ids = *reinterpret_cast<std::vector<uint32_t, GZServiceAllocator<uint32_t>> *>(a[0]);
            for (const auto &neighbor : neighborByPerson) ids.push_back(neighbor.second->id);
            return 1u;
        });
        objects.Do(43, 1, [this](const uint32_t *a) {
            const auto found = personById.find(a[0]);
            return found == personById.end() ? 0u : U(found->second->get());
        });
        bridge.On(12, 2, [this](void *, const uint32_t *a) {
            Log("bridge.ListKnownSims(" + Tag(a[0]) + ")");
            for (KnownThing *sim : known) reinterpret_cast<cIGZUnknownList *>(a[1])->PushBack(sim->As<cIGZUnknown>());
            return 1u;
        });
        // The string pool of the common system; the original keeps it in a static of its own.
        commonSystem.Answer(20, [this] { return U(stringPool.get()); });
        stringPool.Do(6, 1, [this](const uint32_t *a) {
            const auto entry = pooled.try_emplace(reinterpret_cast<const char *>(a[0])).first;
            ++stringPool.net;
            return U(entry->first.c_str());
        });
        stringPool.Do(7, 1, [this](const uint32_t *) { return static_cast<uint32_t>(--stringPool.net); });
        cells.Set(0x10faf64, commonSystem.get());
        cells.Set(0x10fc59c, stringPool.get());
        cells.Set(0x10fc5a0, static_cast<uint32_t>(INT32_MIN)); // constructed
    }
    static uint32_t Iterator(uint32_t out, void **at)
    {
        std::memcpy(reinterpret_cast<void *>(out), &at, 4);
        return out;
    }

    void SetTree()
    {
        target.faces[kPersonIid] = &person;
        person.simObject = &target;
        for (Thing *asker : {&target, &targetWithoutPerson}) {
            asker->Do(19, 1, [this](const uint32_t *a) { return Ax(a[0] == 5 ? uint16_t(argument) : 0x55u); });
            asker->Answer(61, [this] { return U(callerInfo.get()); });
            asker->PutPastTheEnd(262, reinterpret_cast<void *>(&ExpandStringTokens));
        }
        stackFrame.Answer(12, [] { return Ax(0x8003); });
        stackFrame.Answer(20, [this] { return U(behavior.get()); });
        behavior.Answer(38, [] { return 0x4000u; });
        definitions.Answer(6, [this] { return U(globalsFile.get()); });
        definitions.Do(14, 1, [this](const uint32_t *a) { return a[0] == treeOwner.guid ? U(treeOwner.get()) : 0u; });
        treeOwner.source = &sourceFile;
        treeOwner.objectFile = &objectFile;
        sourceFile.Answer(11, [] { return 0x101u; });
        objectFile.Answer(11, [] { return 0x102u; });
        globalsFile.Answer(11, [] { return 0x103u; });
    }
    static uint32_t __fastcall ExpandStringTokens(void *self, void *, uint32_t text, uint32_t stackObject, uint32_t frame,
                                                  uint32_t pair, uint32_t person)
    {
        difftest::NotCounted notCounted;
        Log(Tag(self) + ".ExpandStringTokens('" + Text(text) + "'," + Hex(stackObject & 0xffff) + "," + Tag(frame) + "," +
            Tag(pair) + "," + Tag(person) + ")");
        reinterpret_cast<cIGZString *>(text)->FromChar("room for %d");
        return 1u;
    }

    Thing *Image(uint32_t instance) override
    {
        return imagesLoad && instance == 0x14 ? &icon : ListScene::Image(instance);
    }
    // The dialog's texts, with as many names as the game's have.
    std::string TableText(uint32_t table, uint32_t entry) override
    {
        if (table != 0xd5) return "up to %d $Me";
        switch (entry) {
        case 1: return "groups of %s";
        case 2: return "around %s";
        case 4: return "in %s";
        case 9: return "for %s";
        case 12: return "a name";
        case 14: return "%s leaves %s: %s";
        case 15: return "%s ends %s: %s/%s/%s";
        case 16: return "delete %s? %s";
        case 17: return "taken";
        default: return "?";
        }
    }

    // ---- what it logs

    static std::string Groups(const std::vector<Dialog::GroupRef> &groups)
    {
        std::string all;
        for (const auto &group : groups) all += " " + Group(group.Get());
        return all;
    }
    static std::string Group(cTSUIGroupInfo *group)
    {
        if (group == nullptr) return "none";
        std::string text = std::string(group->mName.ToChar()) + "#" + N(group->mId) + "/" + N(group->mStringIndex) + "x" +
                           N(int32_t(vtpair::WordAt(group, 4))) + "{";
        for (const int32_t member : group->mMembers) text += Hex(uint32_t(member)) + " ";
        return text + "}";
    }
    static std::string Tokens(const Dialog::TokensByName &tokens)
    {
        std::string all;
        for (const auto &token : tokens) all += " " + std::string(token.first.ToChar()) + ":" + Tag(token.second.Get());
        return all;
    }
    static std::string Neighbor(cTSUIGroupNeighborInfo *n)
    {
        return Hex(n->mPersonDataId) + "=" + n->mFirstName.ToChar() + "|" + n->mLastName.ToChar() + "|" + n->mFullName.ToChar() +
               "|" + n->mLotName.ToChar() + "|" + N(n->mUnplayable) + N(n->mCandidate) + " id " + N(n->mNeighborId) + " x" +
               N(int32_t(vtpair::WordAt(n, 4)));
    }
    void DumpFields(const std::string &at) override
    {
        Log(at + "window=" + Tag(d->mWindow.Get()) + " lists=" + Tag(d->mNeighborList.Get()) + "," + Tag(d->mMemberList.Get()) +
            "," + Tag(d->mGroupList.Get()) + " font=" + Tag(d->mFont.Get()) + " images=" + Tag(d->mScrollbarContainer.Get()) +
            "," + Tag(d->mScrollbarArrows.Get()) + "," + Tag(d->mScrollbarThumb.Get()) + "," + Tag(d->mPlayableIcon.Get()) +
            " buttons=" + Tag(d->mAddButton.Get()) + "," + Tag(d->mRemoveButton.Get()) + "," + Tag(d->mNewGroupButton.Get()) +
            "," + Tag(d->mDeleteGroupButton.Get()) + " capacity=" + Tag(d->mCapacityText.Get()) + " strings=" +
            Tag(d->mStrings.Get()));
        std::string colors;
        for (const uint32_t color : d->mTextColors) colors += " " + Hex(color);
        Log(at + "colors" + colors + " " + Hex(d->mSelectedRowColor) + " height=" + N(int32_t(d->mRowHeight)) + " properties=" +
            N(int32_t(d->mProperties.mProperties.size())) + " script=" + Hex(d->mScriptInstance) + " target=" + Tag(d->mTarget) +
            " caller=" + Hex(d->mCaller) + " canSelect=" + N(d->mCanSelect) + " naming=" + N(int32_t(d->mNaming)) + " showing=" +
            N(d->mShowing) + " ask=" + N(d->mAskForName) + " state=" + N(int32_t(d->mState)) + " unidentified=" +
            N(int32_t(d->mUnidentified9C.size())) + " selected=" + Hex(d->mSelected) + "," + N(d->mSelectedIsCandidate) + " ids=" +
            N(d->mFirstNewId) + "," + N(d->mNextId) + " nameDialog=" + N(bool(d->mNameDialog)) + " format='" +
            d->mCapacityFormat.ToChar() + "' max=" + N(d->mMaxMembers));
        std::string candidates;
        for (const uint32_t id : d->mCandidates) candidates += " " + Hex(id);
        Log(at + "group=" + Group(d->mGroup.Get()) + " groups:" + Groups(d->mGroups) + " saved:" + Tokens(d->mSaved) + " changed:" +
            Tokens(d->mChanged) + " candidates:" + candidates);
        for (const auto &neighbor : d->mNeighbors) Log(at + "neighbor " + Hex(neighbor.first) + ": " + Neighbor(neighbor.second.Get()));
    }

    // ---- common set-ups

    // The script's controls.
    void AddControls()
    {
        for (LabelThing *label : {&neighborsHeading, &groupsHeading, &title, &capacity})
            window.directParts[{label->window.id, cIGZWinText::kIID}] = label;
        for (ButtonThing *button : {&add, &remove, &newGroup, &deleteGroup})
            window.directParts[{button->window.id, cIGZWinBtn::kIID}] = button;
        for (ListThing *list : {&neighborList, &memberList, &groupList})
            window.parts[{list->window.id, cITSWinListBox::kIid}] = list;
        window.directParts[{Dialog::kPortraitFrame, ::cIGZWin::kIid}] = &frame;
        frame.directParts[{0x9001, cIGZWinBitmap::kIID}] = &mask;
        frame.directParts[{0x9002, cIGZWinBitmap::kIID}] = &portrait;
    }
    // The dialog as it is while its window is open.
    void TakeWindow()
    {
        AddControls();
        d->mWindow = window.As<ifaces::cIGZWin>();
    }
    void TakeControls()
    {
        TakeWindow();
        d->mNeighborList = neighborList.As<cITSWinListBox>();
        d->mMemberList = memberList.As<cITSWinListBox>();
        d->mGroupList = groupList.As<cITSWinListBox>();
        d->mAddButton = add.As<cIGZWinBtn>();
        d->mRemoveButton = remove.As<cIGZWinBtn>();
        d->mNewGroupButton = newGroup.As<cIGZWinBtn>();
        d->mDeleteGroupButton = deleteGroup.As<cIGZWinBtn>();
        d->mCapacityText = capacity.As<cIGZWinText>();
        d->mPlayableIcon = icon.As<cIGZBuffer>();
        d->mStrings = strings.As<cITSStringSet>();
        for (uint32_t i = 0; i < 4; ++i) d->mTextColors[i] = 0xff000010 + i;
        d->mTarget = reinterpret_cast<cTSObject *>(target.get());
        d->mCaller = kCaller;
    }
    void TakeStyle()
    {
        d->mFont = font.As<cIGZUnknown>();
        d->mScrollbarContainer = container.As<cIGZLegacyImage>();
        d->mScrollbarArrows = arrows.As<cIGZLegacyImage>();
        d->mScrollbarThumb = thumb.As<cIGZLegacyImage>();
        d->mRowHeight = 19;
        d->mSelectedRowColor = 0xff010203;
    }
    // Lists whose selections send the dialog their message, as the game's do.
    void ConnectLists()
    {
        for (ListThing *list : {&neighborList, &memberList, &groupList}) {
            list->onSelect = [this, list] {
                WindowMessage message = Message(WindowMessage::kCommand, Dialog::kCommandRowSelected, list->window.id);
                cc_test::CallSlot<bool>(object, 13, window.get(), &message);
            };
        }
    }
    // Runs `body`, which fills the object's containers, with its blocks counted as the object's.
    template <class Body> auto Counted(Body body)
    {
        difftest::AllocationCounter allocations;
        if constexpr (std::is_void_v<decltype(body())>) {
            body();
            blocks += long(allocations.Blocks());
        } else {
            auto result = body();
            blocks += long(allocations.Blocks());
            return result;
        }
    }
    // A new object of one of the dialog's info classes, of this side's constructor. Call it in Counted.
    template <class T> T *NewInfo(uint32_t constructor, const uint8_t &ourConstructor)
    {
        void *const memory = ::operator new(T::kSize);
        std::memset(memory, 0xa7, T::kSize);
        const auto construct =
            side == 0 ? ctx.Original<T *(__thiscall *)(void *)>(constructor)
                      : reinterpret_cast<T *(__thiscall *)(void *)>(const_cast<uint8_t *>(&ourConstructor));
        return construct(memory);
    }
    Dialog::GroupRef NewGroup(const char *name, int32_t id, std::initializer_list<uint32_t> members, int32_t stringIndex = 0)
    {
        const Dialog::GroupRef group(NewInfo<cTSUIGroupInfo>(0x6e65b1, cTSUIGroupInfo_Constructor));
        group->mName.FromChar(name);
        group->mId = id;
        group->mStringIndex = stringIndex;
        for (const uint32_t member : members) group->AddMember(int32_t(member));
        return group;
    }
    TokenThing &NewToken(const std::string &name, uint32_t guid, std::vector<uint16_t> properties)
    {
        TokenThing &made = New<TokenThing>(name, guid, std::move(properties));
        allTokens.push_back(&made);
        return made;
    }
    // A group the dialog has loaded, with its token.
    TokenThing &AddGroup(const char *name, int32_t id, std::initializer_list<uint32_t> members, int32_t stringIndex = 0)
    {
        TokenThing &token = NewToken("token " + std::string(name), Dialog::kGroupToken,
                                     {14, uint16_t(id), uint16_t(stringIndex), 1, 1, 1, 9, 9, 9});
        Counted([&] {
            d->mGroups.push_back(NewGroup(name, id, members, stringIndex));
            d->mSaved[cRZString(name)] = token.As<cITSInventoryToken>();
        });
        return token;
    }
    void AddNeighborInfo(uint32_t personDataId, const char *first, const char *last, bool unplayable = false)
    {
        Counted([&] {
            const Dialog::NeighborRef info(NewInfo<cTSUIGroupNeighborInfo>(0x6e660c, cTSUIGroupNeighborInfo_Constructor));
            info->mPersonDataId = personDataId;
            info->mFirstName.FromChar(first);
            info->mLastName.FromChar(last);
            info->mFullName.FromChar((std::string(first) + " " + last).c_str());
            info->mUnplayable = unplayable;
            d->mNeighbors[personDataId] = info;
        });
    }
    void AddCandidates(std::initializer_list<uint32_t> ids)
    {
        Counted([&] {
            for (const uint32_t id : ids) d->mCandidates.push_back(id);
        });
    }
    void MarkChanged(const char *name, TokenThing *token)
    {
        Counted([&] {
            auto &changed = d->mChanged[cRZString(name)];
            if (token != nullptr) changed = token->As<cITSInventoryToken>();
        });
    }
    // The caller and four others, two groups the caller is in and one they are not in.
    void LoadCommon()
    {
        TakeControls();
        AddNeighborInfo(kCaller, "Cally", "Caller");
        AddNeighborInfo(6, "Ann", "Zed");
        AddNeighborInfo(7, "Bob", "Young");
        AddNeighborInfo(8, "Cat", "young", true);
        AddNeighborInfo(0x20009, "Abe", "Zed");
        AddCandidates({kCaller, 6, 7, 8});
        AddGroup("Walkers", 11, {kCaller, 6, 8}, 3);
        AddGroup("Others", 12, {6, 7}, 4);
        AddGroup("bakers", 13, {kCaller, 0x20009}, 5);
        d->mGroup = d->mGroups[0];
        d->mFirstNewId = d->mNextId = 41;
        d->mMaxMembers = 4;
    }

    // Neighbours the neighbourhood has.
    NeighborThing &AddNeighbor(uint32_t personDataId, uint16_t id, const std::string &first, const std::string &last)
    {
        NeighborThing &made = New<NeighborThing>(personDataId, id, first, last);
        Know(made.names);
        Know(made.tables);
        neighborByPerson[personDataId] = &made;
        return made;
    }
    TokenThing &AddToken(const std::string &name, std::vector<uint16_t> properties, uint32_t guid = Dialog::kGroupToken)
    {
        TokenThing &made = NewToken(name, guid, std::move(properties));
        tokens.push_back(made.get());
        return made;
    }
    // Five neighbours, two families, three groups in the inventory (one of them with an id still to be given).
    void FillNeighborhood()
    {
        AddNeighbor(kCaller, 21, "Cally", "Caller");
        AddNeighbor(6, 22, "Ann", "Zed").family = 0;
        AddNeighbor(7, 23, "Bob", "Young").family = 0x7cff;
        AddNeighbor(8, 24, "Cat", "Young").family = 0x7d00;
        AddNeighbor(0x20009, 0xfff0, "Abe", "Zed").age = kChild;
        familyById[2] = nullptr;
        familyById[3] = &New<FamilyThing>("callers", std::vector<uint32_t>{kCaller, 6}, 7u);
        familyById[4] = &New<FamilyThing>("homeless", std::vector<uint32_t>{7}, 0u);
        familyById[-5] = &New<FamilyThing>("elsewhere", std::vector<uint32_t>{8}, 9u);
        for (const auto &[id, a, b] : {std::tuple{kCaller, false, false}, {6u, false, false}, {8u, true, false}, {7u, false, true},
                                       {7u, false, false}, {6u, false, false}, {99u, false, false}})
            known.push_back(&New<KnownThing>(id, a, b));
        stringAt = {{3, "Walkers"}, {4, "Others"}, {5, "bakers"}, {6, ""}};
        AddToken("walkers", {14, 11, 3, 3, 5, 1, 6, 0, 9, 2});
        tokens.push_back(nullptr);
        AddToken("notAGroup", {14, 11, 3, 1, 5, 1}, 0x1234);
        AddToken("others", {14, 0, 4, 2, 6, 0, 7, 0});
        AddToken("bakers", {14, 0xfffe, 5, 2, 7, 0, 5, 1});
    }

    // Gives the name dialog the window its script would bring.
    void GiveNameWindow()
    {
        nameWindow.area = {1, 2, 101, 62};
        nameWindow.parts[{0xa000, 0x8810}] = &nameAccept;
        nameWindow.parts[{0xa001, 0x8810}] = &nameCancel;
        nameWindow.parts[{1, cIGZWinTextEdit::kIID}] = &nameEdit;
        nameWindow.Say(28, "BringToFront");
        WindowMessage message{};
        cc_test::CallSlot<bool>(d->mNameDialog.Get(), 6, nameWindow.get(), &message);
    }
};

inline GroupsScene &Now() { return *static_cast<GroupsScene *>(gScene); }

inline bool __cdecl StandApplyAlphaMask(cIGZBuffer *mask, cIGZBuffer *target)
{
    difftest::NotCounted notCounted;
    Log("ApplyAlphaMask(" + Tag(mask) + "," + Tag(target) + ")");
    return true;
}
// The full name; like the game's, one string kept.
inline const cRZString *__cdecl StandJoinFullName(const cRZString *first, const cRZString *last)
{
    difftest::NotCounted notCounted;
    static cRZString joined;
    joined.FromChar((std::string(first->ToChar()) + "+" + last->ToChar()).c_str());
    return &joined;
}

struct GroupsStands : ListStands {
    shape::StandIn applyMask{0x741d03, &ui_image::ApplyAlphaMask, &StandApplyAlphaMask};
    shape::StandIn joinName{0x743aef, &ui_text::JoinFullName, &StandJoinFullName};
};

} // namespace manage_groups_test
