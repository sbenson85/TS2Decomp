// Differential tests for cTSWinProcVanityDialog (lane 261222zy; src/ui/cTSWinProcVanityDialog.h): every slot of its own
// on both faces, its helpers, and the free functions and out-of-line counted-pointer assignments it calls.
//
// Each case runs four times: the original's object (its constructor, its vtables) and ours, each entered through the
// vtable slot and again through the function itself (the RVA; our hook's adapter). The calls the dialog makes on itself
// go where that object's vtable points, so a case for LoadWindows or Show runs the whole class on each side. What the two
// sides must agree on: the answers, the calls that change something (windows, components, editor, outfit, services), the
// object's fields afterwards, the net count of every counted object, the service cells, and no heap block left over.
//
// Stand-ins (both sides): functions of other classes that are ours and tested elsewhere (Stands).
//
// Narrowings (what the original does that is not compared):
//  - Getters are not logged, so neither their number nor their order is compared. The original asks GetMainWindow three
//    times in Show (0x6d9502), an overlay entry's bin also when its subtype does not match (0x6d724d), and a catalog
//    entry's key twice (0x6d7557). They are pure.
//  - AddRef and Release are compared as net counts (and in order only by the lifetime test). The original counts the
//    sim's family in 0x6d7557 and for the left list in 0x6d9806, and each catalog entry in 0x6d724d and 0x6d7557; ours
//    does not, and nothing between can drop them (the family manager and the item list hold them).
//  - Bind (0x6d936b) asks the globals for the family manager and uses it for nothing; ours does not ask.
// Preconditions (the original reads through these unchecked): a window manager with a cursor manager in LoadWindows
// (0x6d783e); mEditor in every tab and tick function (0x6d61d4, 0x6d666c, 0x6d6cbb); mFaceOverlays and mFacialHair on
// their tabs (0x6d6cbb, 0x6d666c) and for a hair colour button (0x6da19f); the head's outfit and its editor's outfit in
// RefreshHead (0x6d9a89); the window of the layout ShowJewelryList and ShowJewelryPair show (0x6d9669, 0x6d9806); a
// catalog entry for each skin key of the outfit's segment (0x6d741b); a window that took the dialog as its procedure
// when SetWinProc says so (0x6d783e). Bool arguments are 0 or 1.

#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "ui_world_fx.h"
#include "vt_pairs.h"

#include "cas/cITSCASBodyPartSystem.h"
#include "cas/cTSCASSystem.h"
#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSSimOutfitData.h"
#include "cas/cTSSkinEntry.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "gz/LoadUIScript.h"
#include "ifaces/cIGZWin.h"
#include "gz/cGZLegacyControl.h"
#include "gz/cGZWin.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceKeyFilter.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "misc/HexParse.h"
#include "misc/UtilitiesD.h"
#include "rz/MiscHelpersA.h"
#include "rz/StaticGetters.h"
#include "rz/TopCallersA.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cTSPerson.h"
#include "ts/cTSSimDNA.h"
#include "ui/GZWinHelpers.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSWinPersonHead.h"
#include "ui/cTSWinProcVanityDialog.h"
#include "ui/cTSWinSceneDBShape.h"

#include <cstdint>
#include <cstring>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <new>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace vanity_test {

using cc_test::cfx::Dispatch;
using cc_test::cfx::Fake;
using cc_test::cfx::gLog;
using cc_test::cfx::Hex;
using Dialog = cTSWinProcVanityDialog;
using A = cTSWinProcVanityDialogAdapters;
using IdList = Dialog::IdList;
using IdSet = Dialog::IdSet;
using Key = cGZPersistResourceKey;
using nTSCASCore::cITSMeshOverlayEntry;
using nTSCASCore::cITSTextureOverlayEntry;
using nTSCASCore::cTSMeshOverlayEntry;
using nTSCASCore::cTSTextureOverlayEntry;
using nTSCASCore::SkinKey;
using ifacesWin = ifaces::cIGZWin;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcVanityDialog+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcVanityDialog+8", Dialog::kOriginalFaceVTable, &Dialog::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

// ---- Small helpers --------------------------------------------------------------------------------------------------

uint32_t U(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }
uint32_t Al(bool value) { return 0x7e57ab00u | (value ? 1u : 0u); } // a bool answer: only al means anything
void Out(uint32_t address, const void *value) { std::memcpy(reinterpret_cast<void *>(address), &value, 4); }
float F(uint32_t word)
{
    float value;
    std::memcpy(&value, &word, 4);
    return value;
}
std::string N(int32_t v) { return std::to_string(v); }
std::string FloatText(float v)
{
    uint32_t word;
    std::memcpy(&word, &v, 4);
    return Hex(word);
}

struct Words4 {
    uint32_t w[4];
};
std::string KeyText(const void *key)
{
    if (key == nullptr) return "null";
    Words4 k;
    std::memcpy(&k, key, 16);
    return Hex(k.w[0]) + "/" + Hex(k.w[1]) + "/" + Hex(k.w[2]) + "/" + Hex(k.w[3]);
}
Key MakeKey(uint32_t type, uint32_t group, uint32_t instance, uint32_t resource)
{
    const Words4 words{{type, group, instance, resource}};
    Key key;
    std::memcpy(&key, &words, 16);
    return key;
}
template <class List> std::string ListText(const List &list)
{
    std::string text = "{";
    for (const auto &value : list) text += Hex(static_cast<uint32_t>(value)) + " ";
    return text + "}";
}

void Log(const std::string &line)
{
    difftest::NotCounted notCounted;
    gLog.push_back(line);
}

// Slots with more than the five arguments the shared fakes take.
template <size_t> using Word = uint32_t;
template <int Slot, class Seq> struct Wide;
template <int Slot, size_t... I> struct Wide<Slot, std::index_sequence<I...>> {
    static uint32_t __fastcall Call(void *self, void *, Word<I>... args)
    {
        const uint32_t words[] = {args...};
        return Dispatch(self, Slot, words);
    }
};

// ---- The world ------------------------------------------------------------------------------------------------------

struct Scene;
Scene *gScene = nullptr;
bool gLogRefs = false;

// A counted fake: the net count, and the interfaces it answers QueryInterface with.
struct Thing : Fake {
    int net = 0;
    std::map<uint32_t, Thing *> faces;

    explicit Thing(const std::string &name) : Fake(name.c_str())
    {
        Do(0, 2, [this](const uint32_t *a) {
            const auto it = faces.find(a[0]);
            if (it == faces.end()) return Al(false);
            it->second->HandOut(a[1]);
            return Al(true);
        });
        Do(1, 0, [this](const uint32_t *) {
            ++net;
            if (gLogRefs) Log(obj.label + ".AddRef");
            return 2u;
        });
        Do(2, 0, [this](const uint32_t *) {
            --net;
            if (gLogRefs) Log(obj.label + ".Release");
            return 1u;
        });
    }
    Thing(const Thing &) = delete;
    Thing &operator=(const Thing &) = delete;

    using Body = std::function<uint32_t(const uint32_t *)>;
    void Do(int slot, int arity, Body body)
    {
        On(slot, arity, [body = std::move(body)](void *, const uint32_t *args) {
            difftest::NotCounted notCounted;
            return body(args);
        });
    }
    template <int Slot, int Arity> void DoWide(Body body)
    {
        Do(Slot, 0, std::move(body));
        obj.table[Slot] = reinterpret_cast<void *>(&Wide<Slot, std::make_index_sequence<Arity>>::Call);
    }
    void Answer(int slot, std::function<uint32_t()> value)
    {
        Do(slot, 0, [value = std::move(value)](const uint32_t *) { return value(); });
    }
    void Note(int slot, const char *name, uint32_t answer = 1)
    {
        Do(slot, 0, [this, name, answer](const uint32_t *) {
            Log(obj.label + "." + name);
            return answer;
        });
    }
    void HandOut(uint32_t address)
    {
        ++net;
        Out(address, get());
    }
    template <class T> T *As() { return static_cast<T *>(get()); }
};

std::string Tag(const void *p);

// fakes: ifaces::cIGZWin
struct WindowThing : Thing {
    uint32_t id;
    uint32_t flags = 1;
    int32_t width = 301, height = 200;
    bool shown = true; // whether IsVisible follows the visible flag, or the window is hidden by an ancestor
    WindowThing *parent = nullptr;
    cRZString caption;
    std::map<uint32_t, WindowThing *> children;                        // slot 39
    std::map<std::pair<uint32_t, uint32_t>, Thing *> parts;            // slot 45 (id, iid)
    std::map<std::pair<uint32_t, uint32_t>, Thing *> directParts;      // slot 43

    WindowThing(const std::string &name, uint32_t windowId) : Thing(name), id(windowId)
    {
        Note(5, "Teardown");
        Answer(11, [this] { return parent ? U(parent->get()) : 0u; });
        Do(20, 1, [this](const uint32_t *a) {
            Log(obj.label + ".RemoveChild(" + Tag(reinterpret_cast<void *>(a[0])) + ")");
            return 1u;
        });
        Do(39, 1, [this](const uint32_t *a) {
            const auto it = children.find(a[0]);
            return it == children.end() ? 0u : U(it->second->get());
        });
        Do(43, 3, [this](const uint32_t *a) { return Part(directParts, a); });
        Do(45, 3, [this](const uint32_t *a) { return Part(parts, a); });
        Answer(49, [this] { return static_cast<uint32_t>(width); });
        Answer(50, [this] { return static_cast<uint32_t>(height); });
        Do(66, 2, [this](const uint32_t *a) {
            Log(obj.label + ".MoveTo(" + N(int32_t(a[0])) + "," + N(int32_t(a[1])) + ")");
            return 1u;
        });
        Answer(78, [this] { return id; });
        Do(83, 2, [this](const uint32_t *a) {
            const bool on = (a[1] & 0xff) != 0;
            flags = on ? flags | a[0] : flags & ~a[0];
            Log(obj.label + ".SetFlag(" + Hex(a[0]) + "," + Hex(a[1] & 0xff) + ")");
            return 1u;
        });
        Do(84, 1, [this](const uint32_t *a) {
            Log(obj.label + ".SetVisible(" + Hex(a[0]) + ")");
            return 1u;
        });
        Note(85, "Hide");
        Answer(86, [this] { return Al(shown && (flags & 1) != 0); });
        Answer(89, [this] { return U(static_cast<cIGZString *>(&caption)); });
        Do(99, 1, [this](const uint32_t *a) {
            Log(obj.label + ".SetUserData(" + Tag(reinterpret_cast<void *>(a[0])) + ")");
            return 1u;
        });
    }
    static uint32_t Part(const std::map<std::pair<uint32_t, uint32_t>, Thing *> &from, const uint32_t *a)
    {
        const auto it = from.find({a[0], a[1]});
        if (it == from.end()) return Al(false);
        it->second->HandOut(a[2]);
        return Al(true);
    }
};

// fakes: cIGZWinBtn
struct ButtonThing : Thing {
    WindowThing window;
    ButtonThing(const std::string &name, uint32_t id) : Thing(name), window(name + ".win", id)
    {
        Answer(3, [this] { return U(window.get()); });
        Note(6, "SetOn");
        Note(7, "SetOff");
    }
};

// fakes: vanity::cITSUICASComponent
struct ComponentThing : Thing {
    WindowThing window;
    explicit ComponentThing(const std::string &name) : Thing(name), window(name + ".win", 0)
    {
        Do(3, 1, [this](const uint32_t *a) {
            Log(obj.label + ".SetEditor(" + Tag(reinterpret_cast<void *>(a[0])) + ")");
            return 1u;
        });
        Do(5, 1, [this](const uint32_t *a) {
            Log(obj.label + ".Refresh(" + Hex(a[0]) + ")");
            return 1u;
        });
        Note(6, "Activate");
        Note(7, "Deactivate");
        Do(8, 1, [this](const uint32_t *a) {
            Log(obj.label + ".NotifyChange(" + Hex(a[0]) + ")");
            return 1u;
        });
        Answer(10, [this] { return U(window.get()); });
    }
};

// fakes: vanity::cITSUICASComponentOverlays
struct OverlaysThing : Thing {
    ComponentThing component;
    explicit OverlaysThing(const std::string &name) : Thing(name), component(name + ".component")
    {
        Do(3, 1, [this](const uint32_t *a) {
            Log(obj.label + ".SetSubtypes(" + ListText(*reinterpret_cast<const IdList *>(a[0])) + ")");
            return 1u;
        });
        Do(4, 1, [this](const uint32_t *a) {
            Log(obj.label + ".SetBins(" + ListText(*reinterpret_cast<const IdList *>(a[0])) + ")");
            return 1u;
        });
        Do(10, 1, [this](const uint32_t *a) {
            Log(obj.label + ".SetFamily(" + Tag(reinterpret_cast<void *>(a[0])) + ")");
            return 1u;
        });
        Answer(11, [this] { return U(component.get()); });
        Do(12, 1, [this](const uint32_t *a) {
            Log(obj.label + ".SetOutfitCategory(" + Hex(a[0]) + ")");
            return 1u;
        });
    }
};

// fakes: nTSCASCore::cITSSimOutfitData
struct OutfitThing : Thing {
    Key key = MakeKey(0xac598eac, 0x77, 1, 0), skinTone = MakeKey(5, 6, 7, 8), hairTone = MakeKey(9, 10, 11, 12);
    uint32_t ages = 8, genders = 2, species = 1;
    bool flag19 = true;
    std::map<std::pair<uint32_t, uint32_t>, nTSCASCore::ResourceKeyVector> partKeys;

    explicit OutfitThing(const std::string &name) : Thing(name)
    {
        Do(3, 1, [this](const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(a[0]), &key, 16);
            return a[0];
        });
        Do(15, 1, [this](const uint32_t *a) { return Said("Slot15", Hex(a[0] & 0xff)); });
        Answer(19, [this] { return Al(flag19); });
        Answer(22, [this] { return ages; });
        Answer(23, [this] { return genders; });
        Answer(24, [this] { return species; });
        Answer(28, [this] { return U(&skinTone); });
        Answer(29, [this] { return U(&hairTone); });
        Do(42, 2, [this](const uint32_t *a) {
            const auto it = partKeys.find({a[0], a[1]});
            return it == partKeys.end() ? 0u : U(&it->second);
        });
        Do(56, 1, [this](const uint32_t *a) { return Said("SetHairTone", KeyText(reinterpret_cast<void *>(a[0]))); });
        Do(72, 3, [this](const uint32_t *a) {
            std::string keys = "null";
            if (a[2] != 0) {
                keys = "";
                for (const Key &k : *reinterpret_cast<const nTSCASCore::ResourceKeyVector *>(a[2])) keys += KeyText(&k) + " ";
            }
            return Said("AddPartKeys", Hex(a[0]) + "," + Hex(a[1]) + "," + keys);
        });
        Do(73, 3, [this](const uint32_t *a) {
            return Said("SetPartKey", Hex(a[0]) + "," + Hex(a[1]) + "," + KeyText(reinterpret_cast<void *>(a[2])));
        });
        Do(82, 2, [this](const uint32_t *a) { return Said("ClearPartKeys", Hex(a[0]) + "," + Hex(a[1])); });
        DoWide<97, 6>([this](const uint32_t *a) {
            return Said("AttachSkin", Tag(reinterpret_cast<void *>(a[0])) + "," + Tag(reinterpret_cast<void *>(a[1])) + "," +
                                          Tag(reinterpret_cast<void *>(a[2])) + "," + Hex(a[3]) + "," +
                                          reinterpret_cast<const char *>(a[4]) + "," + Hex(a[5] & 0xff));
        });
        Do(103, 1, [this](const uint32_t *a) { return Said("Slot103", Hex(a[0])); });
    }
    uint32_t Said(const char *what, const std::string &args)
    {
        Log(obj.label + "." + what + "(" + args + ")");
        return 1u;
    }
    void Put(uint32_t part, uint32_t category, uint32_t count)
    {
        auto &keys = partKeys[{part, category}];
        for (uint32_t i = 0; i < count; ++i) keys.push_back(MakeKey(part, category, i, 0x100 + i));
    }
};

// A skin or overlay of the catalog. fakes: nTSCASCore::cITSSkinEntryBase
struct EntryThing : Thing {
    uint32_t type, subtype, bin, age = 0;
    Key key;
    Key family;
    Thing mesh, texture, skin; // cITSMeshOverlayEntry, cITSTextureOverlayEntry, cITSSkinEntry

    EntryThing(const std::string &name, uint32_t skinType, uint32_t entrySubtype, uint32_t entryBin, const Key &entryKey)
        : Thing(name), type(skinType), subtype(entrySubtype), bin(entryBin), key(entryKey),
          family(MakeKey(0xfa, entrySubtype, entryBin, 0)), mesh(name + ".mesh"), texture(name + ".texture"),
          skin(name + ".skin")
    {
        Do(3, 1, [this](const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(a[0]), &key, 16);
            return a[0];
        });
        Answer(12, [this] { return type; });
        Answer(19, [this] { return age; });
        mesh.Answer(4, [this] { return subtype; });
        mesh.Answer(5, [this] { return U(&family); });
        mesh.Answer(6, [this] { return bin; });
        texture.Answer(4, [this] { return subtype; });
        texture.Answer(7, [this] { return bin; });
        skin.Answer(3, [this] { return U(get()); });
        if (type == cTSMeshOverlayEntry::kSkinTypeMeshOverlay) faces[cITSMeshOverlayEntry::kInterfaceId] = &mesh;
        if (type == cTSTextureOverlayEntry::kSkinTypeTextureOverlay) faces[cITSTextureOverlayEntry::kInterfaceId] = &texture;
    }
};

// The person's model component (cIPersonModelComponent of cTSWinProcVanityDialogLook.size.cpp): cIGZUnknown is a virtual
// base, so it is a real class here.
class ModelInterface : public virtual cIGZUnknown {
public:
    virtual void Slot0Unused() = 0;
    virtual void Slot1Unused() = 0;
    virtual void Slot2Unused() = 0;
    virtual void Slot3Unused() = 0;
    virtual void Slot4Unused() = 0;
    virtual void Prepare() = 0;
    virtual void Slot6Unused() = 0;
    virtual void Slot7Unused() = 0;
    virtual void Apply(uint32_t age, uint32_t a, uint32_t outfit, uint32_t b, uint32_t c) = 0;
};
class Model final : public ModelInterface {
public:
    int net = 0;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++net, 2; }
    uint32_t Release() override { return --net, 1; }
    void Slot0Unused() override { std::abort(); }
    void Slot1Unused() override { std::abort(); }
    void Slot2Unused() override { std::abort(); }
    void Slot3Unused() override { std::abort(); }
    void Slot4Unused() override { std::abort(); }
    void Prepare() override { Log("model.Prepare"); }
    void Slot6Unused() override { std::abort(); }
    void Slot7Unused() override { std::abort(); }
    void Apply(uint32_t age, uint32_t a, uint32_t outfit, uint32_t b, uint32_t c) override
    {
        Log("model.Apply(" + Hex(age) + "," + Hex(a) + "," + Hex(outfit) + "," + Hex(b) + "," + Hex(c) + ")");
    }
};

constexpr uint32_t kCellFramework = 0x10c9378, kCellGlobals = 0x10cc288, kCellToolbar = 0x10cc28c;
constexpr uint32_t kCellBodyParts = 0x10faf70, kCellCas = 0x10cc8ec, kCellPersist = 0x10faf6c, kCellCatalog = 0x10faf74;

constexpr uint32_t kHairPanel = 0x2cedf326, kMakeupPanel = 0x2cedf327, kFaceOverlayPanel = 0x2cedf328,
                   kFacialHairPanel = 0xad4f1b1c, kJewelryPanel = 0x2cedf329, kHairColorPanel = 0x2d4f258c,
                   kPairWindow = 0x10006600, kListWindow = 0x10006601, kHeadWindow = 0xacb91188;
constexpr uint32_t kTabs[] = {Dialog::kTabHair,        Dialog::kTabMakeup,      Dialog::kTabCostumeMakeup,
                              Dialog::kTabHeadAccessories,    Dialog::kTabBeards, Dialog::kTabEyebrows,
                              Dialog::kTabStubble, Dialog::kTabJewelry};
constexpr uint32_t kCompactTabs[] = {Dialog::kCompactTab1, Dialog::kCompactTab2, Dialog::kCompactTab3,
                                     Dialog::kCompactTab4, Dialog::kCompactTab5, Dialog::kCompactTab6};
constexpr uint32_t kCompactPanels[] = {0x8cb8a7a5, 0xacb8a7bb, 0x2cb8a844, 0x4cb8a856, 0x4cb8a868, 0xed2a53c1};
constexpr uint32_t kCompactComponents[] = {0x4ca50588, 0xacb8a9ae};
constexpr uint32_t kCategoryButtons[] = {Dialog::kButtonEveryday, Dialog::kButtonFormal,   Dialog::kButtonUnderwear,
                                         Dialog::kButtonSleepwear, Dialog::kButtonSwimwear, Dialog::kButtonAthletic,
                                         Dialog::kButtonOuterwear};

// An entry of the class: its RVA, where it sits (face 0 or 8, slot; slot -1 for a function that is not virtual) and the
// function our hook jumps to.
struct Entry {
    uint32_t rva;
    int face;
    int slot;
    const void *ours;
};
template <class Fn> const void *Code(Fn fn) { return reinterpret_cast<const void *>(fn); }
const Entry kQueryInterface{0x6d8f99, 0, 0, Code(&A::QueryInterface)};
const Entry kDoWinProcMessage{0x6d61d4, 0, 3, Code(&A::DoWinProcMessage)};
const Entry kDeletingDestructor{0x6d5f46, 0, 5, Code(&A::DeletingDestructor)};
const Entry kOnGenMessage5{0x6da02d, 0, 6, Code(&A::OnGenMessage5)};
const Entry kOnGenMessage6{0x6da604, 0, 7, Code(&A::OnGenMessage6)};
const Entry kOnCommand{0x6da486, 0, 13, Code(&A::OnCommand)};
const Entry kOnButtonClick{0x6da19f, 0, 25, Code(&A::OnButtonClick)};
const Entry kAddMakeupComponent{0x6d60b2, 0, 26, Code(&A::AddMakeupComponent)};
const Entry kLoadWindows{0x6d783e, 0, 27, Code(&A::LoadWindows)};
const Entry kAcceptChanges{0x6d8cc1, 0, 28, Code(&A::AcceptChanges)};
const Entry kCancelChanges{0x6d8c66, 0, 29, Code(&A::CancelChanges)};
const Entry kSelectTab{0x6d8f5f, 0, 30, Code(&A::SelectTab)};
const Entry kShowTab{0x6d6cbb, 0, 31, Code(&A::ShowTab)};
const Entry kHideTab{0x6d666c, 0, 32, Code(&A::HideTab)};
const Entry kRefreshHead{0x6d9a89, 0, 33, Code(&A::RefreshHead)};
const Entry kHasCosmetics{0x6d724d, 0, 34, Code(&A::HasCosmetics)};
const Entry kSetUpCompactPanel{0x6d7740, 0, 35, Code(&A::SetUpCompactPanel)};
const Entry kShowCompactPanel{0x6d5f73, 0, 36, Code(&A::ShowCompactPanel)};
const Entry kHasFamilyJewelry{0x6d7557, 0, 37, Code(&A::HasFamilyJewelry)};
const Entry kSetTarget{0x6d8fde, 8, 5, Code(&A::SetTarget)};
const Entry kBind{0x6d936b, 8, 6, Code(&A::Bind)};
const Entry kShow{0x6d9502, 8, 8, Code(&A::Show)};
const Entry kAccept{0x6d5f68, 8, 9, Code(&A::MarkClosed)};
const Entry kMarkClosed{0x6d5f68, 8, 10, Code(&A::MarkClosed)};
const Entry kGetName{0x6d645a, 8, 11, Code(&A::GetName)};
const Entry kAddJewelryComponent{0x6d6143, 0, -1, Code(&A::AddJewelryComponent)};
const Entry kSelectCategory{0x6d64b4, 0, -1, Code(&A::SelectCategory)};
const Entry kToggleAllCategories{0x6d662d, 0, -1, Code(&A::ToggleAllCategories)};
const Entry kUpdateCategoryButtons{0x6d8ff2, 0, -1, Code(&A::UpdateCategoryButtons)};
const Entry kShowJewelry{0x6d6968, 0, -1, Code(&A::ShowJewelry)};
const Entry kShowJewelryList{0x6d9669, 0, -1, Code(&A::ShowJewelryList)};
const Entry kShowJewelryPair{0x6d9806, 0, -1, Code(&A::ShowJewelryPair)};
const Entry kHasSkinsForLaterAges{0x6d741b, 0, -1, Code(&A::HasSkinsForLaterAges)};

struct Scene {
    difftest::Context &ctx;
    const int side; // 0 the original, 1 ours
    const bool direct;
    uiworld::Cells cells;
    std::map<const void *, std::string> names;
    std::vector<Thing *> all;
    std::vector<std::unique_ptr<Thing>> owned;
    long blocks = 0; // heap blocks the class took and did not give back
    void *object = nullptr;
    Dialog *d = nullptr; // `object`, for its fields (one layout on both sides)

    // Services. fakes: cIGZFrameWork, cIGZWinMgr, cIGZCursorManager, cIGZCursor, cITSGlobals, GscObjectTable,
    // cITSMainToolbar, cITSCASBodyPartSystem, cITSCASSystem, cITSPersistSystem, cITSSkinCatalog, cIGZCOM
    Thing framework{"framework"}, winMgr{"winMgr"}, cursors{"cursors"}, globals{"globals"}, objects{"objects"},
        toolbar{"toolbar"}, bodyParts{"bodyParts"}, cas{"cas"}, persist{"persist"}, catalog{"catalog"}, com{"com"};
    std::map<uint32_t, std::unique_ptr<Thing>> cursorThings;
    int winMgrAnswers = 1000; // how many more times the framework finds the window manager
    // The window and its script. fakes: cIGZScriptableControlSet, cIGZWinProcHost
    WindowThing mainWindow{"mainWindow", 0}, window{"window", 0x99}, oldParent{"oldParent", 0};
    Thing controls{"controls"}, host{"host"};
    bool scriptLoads = true, scriptHasSet = true, scriptHasWindow = true, hostAnswer = true;
    // The sim. fakes: cITSPerson, cTSObject, cITSObjectSelector, cITSObjectFileRef, cITSObjectHandle, cITSFamilyManager,
    // cITSFamily
    Thing person{"person"}, simObject{"simObject"}, info{"info"}, fileRef{"fileRef"}, handle{"handle"}, target{"target"},
        boundObject{"boundObject"}, families{"families"}, family{"family"};
    std::map<uint32_t, uint32_t> personData{{0x08, 0x0c}, {0x3d, 0x21}, {0x54, 0}, {0x77, 0x8765}, {0x78, 0x1234}};
    uint32_t targetArgument = 0;
    bool hasFamily = true, hasModel = true, objectFound = true;
    std::set<uint32_t> ownedInstances; // what the family bought: HasObjectInGroup1 by the key's instance
    Model model;
    // The look. fakes: vanity::cITSUISimEditor, cITSWinPersonHead, cITSWinSceneDBShape
    OutfitThing outfit{"outfit"}, edited{"edited"};
    Thing editor{"editor"}, head{"head"}, shape{"shape"};
    bool changed = false, editorHasOutfit = true;
    uint32_t ageCode = 3, genderCode = 1, editorCategory = 0;
    Key editorHairTone = MakeKey(0x21, 0x22, 0x23, 0x24), editorSkinTone = MakeKey(0x31, 0x32, 0x33, 0x34), hairKeys[13];
    SkinKey storedHairColor{};
    bool hairLoads = true, hasRoot = true, hasSkeleton = true, hairFits = true;
    // fakes: nGZSceneGraph::cIShapeRefNode, cICompositionTreeNode, cIObjectGraphNode, cIShape
    Thing root{"root"}, skeleton{"skeleton"}, modelNode{"modelNode"}, faceNode{"faceNode"}, faceCopy{"faceCopy"};
    std::vector<Thing *> linkedParts;
    // The catalog and the resources (by the key's instance). fakes: cIGZPersistDBSegment
    std::vector<EntryThing *> items;
    std::map<uint32_t, EntryThing *> resources;
    Thing segment{"segment"};
    bool hasSegment = true;
    std::vector<Key> segmentKeys;
    std::set<std::pair<uint32_t, uint32_t>> clothes; // (parts, category bit) HasFragments has
    // The images of a button. fakes: cIGZBuffer
    Thing masked{"masked"};
    bool copies = true;

    Scene(difftest::Context &context, int whichSide, bool directRoute)
        : ctx(context), side(whichSide), direct(directRoute), cells(context)
    {
        gScene = this;
        for (Thing *t : {&framework, &winMgr, &cursors, &globals, &objects, &toolbar, &bodyParts, &cas, &persist, &catalog,
                         &com, static_cast<Thing *>(&mainWindow), static_cast<Thing *>(&window),
                         static_cast<Thing *>(&oldParent), &controls, &host, &person, &simObject, &info, &fileRef, &handle,
                         &target, &boundObject, &families, &family, static_cast<Thing *>(&outfit),
                         static_cast<Thing *>(&edited), &editor, &head, &shape, &root, &skeleton, &modelNode, &faceNode,
                         &faceCopy, &segment, &masked}) {
            Know(*t);
        }
        names[static_cast<ModelInterface *>(&model)] = "model";
        for (uint32_t i = 0; i < 13; ++i) hairKeys[i] = MakeKey(0x40 + i, 0x50, 0x60 + i, 0x70);
        SetServices();
        SetWindow();
        SetSim();
        SetLook();
        cells.Set(kCellFramework, framework.get());
        cells.Set(kCellGlobals, globals.get());
        cells.Set(kCellToolbar, toolbar.get());
        cells.Set(kCellBodyParts, bodyParts.get());
        cells.Set(kCellCas, cas.get());
        cells.Set(kCellPersist, persist.get());
        cells.Set(kCellCatalog, catalog.get());
        Build();
    }
    ~Scene() { gScene = nullptr; }

    void Know(Thing &thing)
    {
        names[thing.get()] = thing.obj.label;
        all.push_back(&thing);
    }
    template <class T, class... Args> T &New(Args &&...args)
    {
        auto thing = std::make_unique<T>(std::forward<Args>(args)...);
        T &made = *thing;
        Know(made);
        owned.push_back(std::move(thing));
        return made;
    }
    WindowThing &NewWindow(const std::string &name, uint32_t id, WindowThing &parent)
    {
        WindowThing &made = New<WindowThing>(name, id);
        parent.children[id] = &made;
        parent.parts[{id, ::cIGZWin::kIid}] = &made;
        made.parent = &parent;
        return made;
    }
    ComponentThing &NewComponent(const std::string &name)
    {
        ComponentThing &made = New<ComponentThing>(name);
        Know(made.window);
        return made;
    }
    OverlaysThing &NewOverlays(const std::string &name)
    {
        OverlaysThing &made = New<OverlaysThing>(name);
        Know(made.component);
        Know(made.component.window);
        return made;
    }
    ButtonThing &NewButton(const std::string &name, uint32_t id)
    {
        ButtonThing &made = New<ButtonThing>(name, id);
        Know(made.window);
        return made;
    }
    EntryThing &NewEntry(const std::string &name, uint32_t type, uint32_t subtype, uint32_t bin, uint32_t instance)
    {
        EntryThing &made = New<EntryThing>(name, type, subtype, bin, MakeKey(0xe0 + type, 0x5, instance, 0));
        Know(made.mesh);
        Know(made.texture);
        Know(made.skin);
        resources[instance] = &made;
        return made;
    }

    void SetServices()
    {
        framework.Do(5, 3, [this](const uint32_t *a) {
            static const std::map<std::pair<uint32_t, uint32_t>, Thing Scene::*> kServices = {
                {{0xa417445e, 0x5a4}, &Scene::winMgr},          {{0xeb7d6513, 0xcb7d64f8}, &Scene::bodyParts},
                {{0x4cf22ab5, 0x2cf22a9b}, &Scene::cas},        {{0x056b906e, 0x9af5e924}, &Scene::persist},
                {{0x4bcf1bb0, 0x0bcf1b58}, &Scene::catalog},
            };
            const auto it = kServices.find({a[0], a[1]});
            Thing *found = it == kServices.end() ? nullptr : &(this->*it->second);
            if (found == &winMgr && winMgrAnswers-- <= 0) found = nullptr;
            if (found == nullptr) return Al(false);
            found->HandOut(a[2]);
            return Al(true);
        });
        winMgr.Answer(3, [this] { return hasMainWindow ? U(mainWindow.get()) : 0u; });
        winMgr.Answer(33, [this] { return U(cursors.get()); });
        winMgr.Do(42, 1, [this](const uint32_t *a) {
            Log("winMgr.DoModal(" + Tag(reinterpret_cast<void *>(a[0])) + ") busy=" + N(d->mBusy) + " state=" +
                N(int32_t(d->mState)));
            return 1u;
        });
        cursors.Do(9, 1, [this](const uint32_t *a) {
            auto &cursor = cursorThings[a[0]];
            if (!cursor) {
                cursor = std::make_unique<Thing>("cursor" + Hex(a[0]));
                cursor->Do(5, 1, [t = cursor.get()](const uint32_t *b) {
                    Log(t->obj.label + ".SetCursor(" + Hex(b[0] & 0xff) + ")");
                    return 1u;
                });
            }
            return U(cursor->get());
        });
        globals.Answer(9, [this] { return U(families.get()); });
        globals.Answer(26, [this] { return hasObjects ? U(objects.get()) : 0u; });
        objects.Do(29, 1, [this](const uint32_t *a) {
            Log("objects.FindObject(" + N(static_cast<int16_t>(a[0])) + ")");
            return objectFound ? U(boundObject.get()) : 0u;
        });
        families.Do(11, 1, [this](const uint32_t *a) {
            if (a[0] != static_cast<uint32_t>(static_cast<int16_t>(personData[0x3d]))) Log("GetFamily(" + Hex(a[0]) + ")");
            return hasFamily ? U(family.get()) : 0u;
        });
        family.Do(12, 1, [this](const uint32_t *a) {
            Words4 key;
            std::memcpy(&key, reinterpret_cast<void *>(a[0]), 16);
            return Al(ownedInstances.count(key.w[2]) != 0);
        });
        toolbar.Note(18, "PushPause");
        toolbar.Note(19, "PopPause");
        com.Do(3, 3, [this](const uint32_t *a) {
            Log("com.GetClassObject(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            editor.HandOut(a[2]);
            return 1u;
        });

        const auto said = [](const char *what, std::initializer_list<uint32_t> args) {
            std::string line = std::string(what) + "(";
            for (const uint32_t arg : args) line += Hex(arg) + ",";
            Log(line + ")");
            return 1u;
        };
        bodyParts.Do(3, 1, [said](const uint32_t *a) { return said("bodyParts.ClearData", {a[0]}); });
        bodyParts.Do(12, 1, [said](const uint32_t *a) { return said("bodyParts.SaveSnapshot", {a[0]}); });
        bodyParts.Do(17, 2, [said](const uint32_t *a) { return said("bodyParts.ClearPartWeight", {a[0], a[1]}); });
        bodyParts.DoWide<22, 6>([said](const uint32_t *a) {
            return said("bodyParts.ApplyAll", {a[0], a[1], a[2], a[3], a[4], a[5]});
        });
        bodyParts.Do(38, 3, [](const uint32_t *a) {
            Log("bodyParts.ApplyGuidText(" + std::string(reinterpret_cast<const char *>(a[0])) + "," + Hex(a[1]) + "," +
                Hex(a[2]) + ")");
            return 1u;
        });
        bodyParts.Do(52, 3, [this, said](const uint32_t *a) {
            said("bodyParts.GetPart", {a[0], a[1], a[2]});
            return U(faceNode.get());
        });
        bodyParts.DoWide<53, 6>([this, said](const uint32_t *a) {
            said("bodyParts.CollectLinkedParts", {a[0], a[1], a[2], a[4], a[5]});
            for (Thing *part : linkedParts) reinterpret_cast<ServiceRefVector *>(a[3])->PushBack(part->get());
            return 1u;
        });
        bodyParts.Do(74, 1, [this](const uint32_t *a) {
            Log("bodyParts.StoreBlockC8(" + KeyText(reinterpret_cast<void *>(a[0])) + ")");
            std::memcpy(&storedHairColor, reinterpret_cast<void *>(a[0]), 16);
            return 1u;
        });
        bodyParts.Answer(75, [this] { return U(&storedHairColor); });

        cas.Do(8, 5, [](const uint32_t *a) {
            Log("cas.RunOutfitJob(" + Hex(a[0]) + "," + Hex(a[1]) + "," + KeyText(reinterpret_cast<void *>(a[2])) + "," +
                KeyText(reinterpret_cast<void *>(a[3])) + "," + Hex(a[4]) + ")");
            return Al(true);
        });
        cas.DoWide<22, 7>([this](const uint32_t *a) {
            Log("cas.HasFragments(" + Hex(a[0]) + "," + Hex(a[1]) + "," + Hex(a[2]) + "," + Hex(a[3]) + "," +
                KeyText(reinterpret_cast<void *>(a[4])) + "," + KeyText(reinterpret_cast<void *>(a[5])) + "," + Hex(a[6]) +
                ")");
            return Al(clothes.count({a[2], a[3]}) != 0);
        });
        cas.Do(24, 3, [this](const uint32_t *a) {
            Log("cas.LoadResource(" + KeyText(reinterpret_cast<void *>(a[0])) + "," + Hex(a[1]) + ")");
            if (!hairLoads) return Al(false);
            loadedHair->skin.HandOut(a[2]);
            return Al(true);
        });
        cas.DoWide<26, 10>([this](const uint32_t *a) {
            Log("cas.GetCosmetics(" + Tag(reinterpret_cast<void *>(a[0])) + "," + Hex(a[2]) + "," + Hex(a[3]) + "," + Hex(a[4]) +
                "," + KeyText(reinterpret_cast<void *>(a[5])) + "," + KeyText(reinterpret_cast<void *>(a[6])) + "," +
                KeyText(reinterpret_cast<void *>(a[7])) + "," + Hex(a[8]) + "," + Hex(a[9]) + ")");
            auto *out = reinterpret_cast<nTSCASCore::CASItemVector *>(a[1]);
            for (EntryThing *entry : items) {
                nTSCASCore::CASItem item{};
                item.refs[nTSCASCore::CASItem::kRefOverlay] = entry->As<cIGZUnknown>();
                out->push_back(item);
            }
            return Al(!items.empty());
        });
        cas.DoWide<32, 7>([this](const uint32_t *a) {
            Log("cas.FindSkinPart(" + Hex(a[0]) + "," + Tag(reinterpret_cast<void *>(a[1])) + "," + Hex(a[2]) + "," +
                Hex(a[3]) + "," + KeyText(reinterpret_cast<void *>(a[4])) + "," + KeyText(reinterpret_cast<void *>(a[5])) +
                "," + Hex(a[6]) + ")");
            return hairFits ? U(fittingHair->skin.get()) : 0u;
        });
        cas.Do(33, 3, [](const uint32_t *a) {
            Log("cas.ApplyParts(" + Tag(reinterpret_cast<void *>(a[0])) + "," + KeyText(reinterpret_cast<void *>(a[1])) + "," +
                Hex(a[2]) + ")");
            return Al(true);
        });
        cas.Do(36, 2, [this](const uint32_t *a) {
            Log("cas.ShowFace(" + Tag(reinterpret_cast<void *>(a[0])) + "," + Hex(a[1]) + ")");
            storedHairColor = reinterpret_cast<const SkinKey &>(shownHairColor); // the face brings its own colour
            return Al(true);
        });

        persist.Do(5, 5, [this](const uint32_t *a) {
            Words4 key;
            std::memcpy(&key, reinterpret_cast<void *>(a[0]), 16);
            if (a[1] == 0xac598ea8) {
                Log("persist.GetResource(outfit " + KeyText(&key) + "," + Hex(a[3]) + "," + Hex(a[4]) + ")");
                if (!outfitLoads) return Al(false);
                outfit.HandOut(a[2]);
                return Al(true);
            }
            Log("persist.GetResource(" + KeyText(&key) + "," + Hex(a[1]) + "," + Hex(a[3]) + "," + Hex(a[4]) + ")");
            const auto it = resources.find(key.w[2]);
            if (it == resources.end()) return Al(false);
            Thing *found = nullptr;
            if (a[1] == nTSCASCore::cITSSkinEntryBase::kInterfaceId) found = it->second;
            else if (it->second->faces.count(a[1]) != 0) found = it->second->faces[a[1]];
            if (found == nullptr) return Al(false);
            found->HandOut(a[2]);
            return Al(true);
        });
        persist.Do(34, 3, [this](const uint32_t *a) {
            Log("persist.FindSegment(" + KeyText(reinterpret_cast<void *>(a[0])) + "," + Hex(a[1]) + ")");
            if (!hasSegment) return Al(false);
            segment.HandOut(a[2]);
            return Al(true);
        });
        segment.Do(19, 2, [this](const uint32_t *a) {
            auto *list = reinterpret_cast<cIGZPersistResourceKeyList *>(a[0]);
            auto *filter = reinterpret_cast<cIGZPersistResourceKeyFilter *>(a[1]);
            for (const Key &key : segmentKeys) {
                Words4 words;
                std::memcpy(&words, &key, 16);
                if (filter->IsKeyIncluded(words.w)) list->push_back(key);
            }
            return static_cast<uint32_t>(list->size());
        });
    }

    void SetWindow()
    {
        mainWindow.width = 800;
        mainWindow.height = 601;
        window.faces[cIGZWinProcHost::kIID] = &host;
        controls.Do(8, 1, [this](const uint32_t *a) {
            if (a[0] != 0) Log("controls.GetWindowAt(" + Hex(a[0]) + ")");
            return scriptHasWindow ? U(window.get()) : 0u;
        });
        controls.Do(9, 1, [](const uint32_t *a) {
            Log("controls.SetOwnsWindows(" + Hex(a[0] & 0xff) + ")");
            return 1u;
        });
        host.Do(7, 1, [this](const uint32_t *a) {
            Log("host.SetWinProc(" + Tag(reinterpret_cast<void *>(a[0])) + ")");
            // The window tells its new procedure that it is there.
            WindowMessage message{};
            void *proc = reinterpret_cast<void *>(a[0]);
            cc_test::CallSlot<bool>(proc, 6, window.get(), &message);
            return Al(hostAnswer);
        });
    }

    void SetSim()
    {
        target.Do(19, 1, [this](const uint32_t *a) {
            if (a[0] != 0) Log("target.GetArgument(" + Hex(a[0]) + ")");
            return 0x55550000u | (targetArgument & 0xffff);
        });
        handle.Answer(12, [] { return 0x5555fffeu; }); // -2
        boundObject.faces[cITSPerson::kIid] = &person;
        person.Answer(8, [this] { return U(simObject.get()); });
        person.Do(10, 2, [this](const uint32_t *a) {
            const auto it = personData.find(a[0]);
            if (it == personData.end() || a[1] != 1) Log("person.GetPersonData(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            return it == personData.end() ? 0u : 0x33330000u | it->second;
        });
        person.Do(11, 3, [](const uint32_t *a) {
            Log("person.SetPersonData(" + Hex(a[0]) + "," + Hex(a[1] & 0xffff) + "," + Hex(a[2]) + ")");
            return 1u;
        });
        simObject.Do(9, 3, [this](const uint32_t *a) {
            Log("simObject.QueryComponent(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            if (!hasModel) return Al(false);
            ++model.net;
            Out(a[2], static_cast<ModelInterface *>(&model));
            return Al(true);
        });
        simObject.Answer(61, [this] { return U(info.get()); });
        info.Answer(28, [] { return 0x51d1d5u; });
        info.Answer(67, [this] { return U(fileRef.get()); });
        fileRef.Answer(11, [] { return 0x6e0f11eu; });
    }

    void SetLook()
    {
        editor.Answer(9, [this] { return changed ? 0x100u : 0u; }); // the whole word counts
        editor.Note(11, "ClearChanged");
        editor.Do(20, 1, [](const uint32_t *a) {
            Log("editor.SetOutfit(" + Tag(reinterpret_cast<void *>(a[0])) + ")");
            return 1u;
        });
        editor.Answer(24, [this] { return ageCode; });
        editor.Answer(26, [this] { return genderCode; });
        editor.Answer(31, [this] { return editorHasOutfit ? U(edited.get()) : 0u; });
        editor.Answer(33, [this] { return U(&editorHairTone); });
        editor.Answer(36, [this] { return U(&editorSkinTone); });
        editor.Do(56, 1, [this](const uint32_t *a) { return a[0] < 13 ? U(&hairKeys[a[0]]) : 0u; });
        editor.Do(57, 1, [](const uint32_t *a) {
            Log("editor.LoadParts(" + Tag(reinterpret_cast<void *>(a[0])) + ")");
            return 1u;
        });
        editor.Answer(62, [this] { return editorCategory; });
        editor.Do(63, 1, [this](const uint32_t *a) {
            editorCategory = a[0];
            Log("editor.SetCategory(" + Hex(a[0]) + ")");
            return 1u;
        });
        editor.Do(65, 1, [](const uint32_t *a) {
            Log("editor.SetAllCategories(" + Hex(a[0] & 0xff) + ")");
            return 1u;
        });
        editor.Do(77, 1, [](const uint32_t *a) {
            Log("editor.SetWindow(" + Tag(reinterpret_cast<void *>(a[0])) + ")");
            return 1u;
        });

        head.faces[cITSWinSceneDBShape::kIid] = &shape;
        head.Do(5, 3, [](const uint32_t *a) {
            Log("head.SetPersonHead(" + Tag(reinterpret_cast<void *>(a[0])) + "," + Hex(a[1]) + "," + Hex(a[2]) + ")");
            return Al(true);
        });
        const auto floats = [](Thing &thing, int slot, const char *name) {
            thing.Do(slot, 1, [&thing, name](const uint32_t *a) {
                Log(thing.obj.label + "." + name + "(" + Hex(a[0]) + ")");
                return 1u;
            });
        };
        floats(head, 10, "SetCameraAngle");
        floats(head, 12, "SetZoomScale");
        floats(shape, 21, "ScaleLightIntensities");
        floats(shape, 26, "RotateYaw");
        shape.Do(6, 2, [this](const uint32_t *a) {
            Log("shape.QueryShapeInterface(" + Hex(a[0]) + ")");
            if (!hasRoot) return Al(false);
            root.HandOut(a[1]);
            return Al(true);
        });
        shape.Do(10, 2, [](const uint32_t *a) {
            Log("shape.FrameShapeZoom(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            return 1u;
        });
        shape.Do(14, 1, [](const uint32_t *a) {
            Log("shape.LoadLighting(" + std::string(reinterpret_cast<const char *>(a[0])) + ")");
            return Al(true);
        });
        shape.Do(15, 1, [](const uint32_t *a) {
            Log("shape.InitAnimation(" + Hex(a[0]) + ")");
            return Al(true);
        });
        shape.Do(25, 4, [](const uint32_t *a) {
            Log("shape.SetRotationControl(" + Hex(a[0] & 0xff) + "," + Hex(a[1] & 0xff) + "," + Hex(a[2]) + "," + Hex(a[3]) +
                ")");
            return 1u;
        });
        skeleton.Answer(34, [this] { return U(modelNode.get()); });
        faceNode.Do(15, 4, [this](const uint32_t *a) {
            Log("faceNode.Clone(" + Hex(a[0]) + "," + Hex(a[1]) + "," + Hex(a[3]) + ")");
            faceCopy.HandOut(a[2]);
            return 1u;
        });
        loadedHair = &NewEntry("loadedHair", 1, 0, 0, 0x900);
        fittingHair = &NewEntry("fittingHair", 1, 0, 0, 0x901);
    }

    // ---- the object

    void Build()
    {
        void *memory = ::operator new(Dialog::kSize);
        std::memset(memory, 0xa7, Dialog::kSize);
        const auto construct = side == 0 ? ctx.Original<void *(__thiscall *)(void *)>(0x6d5caf)
                                         : reinterpret_cast<void *(__thiscall *)(void *)>(
                                               const_cast<uint8_t *>(&cTSWinProcVanityDialog_Constructor));
        difftest::AllocationCounter counter;
        object = construct(memory);
        blocks += long(counter.Blocks());
        d = static_cast<Dialog *>(object);
        names[object] = "dialog";
        names[static_cast<uint8_t *>(object) + 8] = "dialog+8";
    }
    void *Face(int offset) const { return static_cast<uint8_t *>(object) + offset; }

    // Calls the entry on this side, through the vtable or directly.
    template <class R, class... Args> R Call(const Entry &entry, Args... args)
    {
        using Fn = R(__thiscall *)(void *, Args...);
        Fn fn;
        void *self = Face(entry.face);
        if (!direct && entry.slot >= 0) {
            fn = reinterpret_cast<Fn>((*static_cast<void ***>(self))[entry.slot]);
        } else if (side == 0) {
            fn = ctx.Original<Fn>(entry.rva);
        } else {
            fn = reinterpret_cast<Fn>(const_cast<void *>(entry.ours));
        }
        difftest::AllocationCounter counter;
        if constexpr (std::is_void_v<R>) {
            fn(self, args...);
            blocks += long(counter.Blocks());
        } else {
            R result = fn(self, args...);
            blocks += long(counter.Blocks());
            return result;
        }
    }
    template <class... Args> void CallBool(const char *what, const Entry &entry, Args... args)
    {
        Log(std::string(what) + " begins");
        const bool result = Call<bool>(entry, args...);
        Log(std::string(what) + " = " + (result ? "true" : "false"));
    }
    template <class... Args> void CallVoid(const char *what, const Entry &entry, Args... args)
    {
        Log(std::string(what) + " begins");
        Call<void>(entry, args...);
        Log(std::string(what) + " done");
    }

    template <class T> static std::string RefsText(const std::vector<cRZAutoRefCount<T>> &refs)
    {
        std::string text = "[";
        for (const auto &ref : refs) text += Tag(ref.Get()) + " ";
        return text + "]cap" + N(int32_t(refs.capacity()));
    }
    void Dump(const char *when)
    {
        const std::string at = std::string(when) + ": ";
        Log(at + "refs=" + N(int32_t(vtpair::WordAt(object, 4))) + " makeup=" + RefsText(d->mMakeupComponents) +
            " jewelry=" + RefsText(d->mJewelryComponents) + " tabs=" + RefsText(d->mTabButtons));
        Log(at + "hair=" + Tag(d->mHairComponent.Get()) + " overlays=" + Tag(d->mFaceOverlays.Get()) +
            " facialHair=" + Tag(d->mFacialHair.Get()) + " tab=" + Hex(d->mCurrentTab) + " editor=" + Tag(d->mEditor.Get()) +
            " head=" + Tag(d->mHead.Get()) + " person=" + Tag(d->mPerson.Get()) + " outfit=" + Tag(d->mOutfit.Get()));
        Log(at + "tone=" + KeyText(&d->mOriginalHairTone) + " color=" + KeyText(&d->mFacialHairColor) + " flags=" +
            N(d->mOutfitFlag) + N(d->mCompact) + N(d->mHairAllowed) + " speeds=" + FloatText(d->mRotationSpeed) + "," +
            FloatText(d->mZoomSpeed) + "," + FloatText(d->mZoom) + " props=" + N(int32_t(d->mProperties.mProperties.size())));
        Log(at + "window=" + Tag(d->mWindow.Get()) + " busy=" + N(d->mBusy) + " state=" + Hex(d->mState) + " target=" +
            Tag(d->mTarget) + " bound=" + Tag(d->mBoundObject) + " category=" + Hex(d->mCategory) + "/" +
            Hex(d->mPreviousCategory) + "/" + N(d->mAllCategories) + " jewelryTab=" + Hex(d->mJewelryTab) + " bin=" +
            Tag(d->mCosmeticsBin.Get()));
        std::string counts;
        for (const Thing *thing : all)
            if (thing->net != 0) counts += thing->obj.label + ":" + N(thing->net) + " ";
        Log(at + "counts " + counts + "model:" + N(model.net));
        std::string services;
        for (const uint32_t cell : {kCellBodyParts, kCellCas, kCellPersist, kCellCatalog})
            services += Tag(*ctx.image.At<void *>(cell)) + " ";
        Log(at + "services " + services);
    }

    // The fields and counts, then the deleting destructor (flag 1), the counts again and the heap.
    void Finish()
    {
        Dump("end");
        names.erase(object);
        Call<void *>(kDeletingDestructor, 1u);
        ++blocks; // the object's own block, which the test allocated outside the counter
        object = nullptr;
        std::string counts;
        for (const Thing *thing : all)
            if (thing->net != 0) counts += thing->obj.label + ":" + N(thing->net) + " ";
        Log("destroyed: counts " + counts + "model:" + N(model.net) + " blocks " + N(int32_t(blocks)));
    }

    // ---- common set-ups

    void AddProperties()
    {
        difftest::AllocationCounter counter;
        d->mProperties.mProperties["a property with a long name"].FromChar("and a value longer than sixteen");
        d->mProperties.mProperties["b"].FromChar("1");
        blocks += long(counter.Blocks());
    }
    void TakeEditor() { d->mEditor = editor.As<vanity::cITSUISimEditor>(); }
    void TakeSim()
    {
        d->mPerson = person.As<cITSPerson>();
        d->mOutfit = outfit.As<nTSCASCore::cITSSimOutfitData>();
    }
    void TakeHead() { d->mHead = head.As<cITSWinPersonHead>(); }
    void TakeWindow() { d->mWindow = window.As<ifacesWin>(); }
    void TakeAll()
    {
        TakeEditor();
        TakeSim();
        TakeHead();
        TakeWindow();
    }
    // The tab panels with what is on them, and the components in the dialog.
    void AddPanels()
    {
        for (const auto &panel : {std::pair{"hairPanel", kHairPanel}, std::pair{"makeupPanel", kMakeupPanel},
                                  std::pair{"overlayPanel", kFaceOverlayPanel}, std::pair{"facialHairPanel", kFacialHairPanel},
                                  std::pair{"jewelryPanel", kJewelryPanel}, std::pair{"hairColorPanel", kHairColorPanel}}) {
            NewWindow(panel.first, panel.second, window);
        }
        AddJewelryLists();
    }
    void AddJewelryLists()
    {
        WindowThing &pair = NewWindow("pairWindow", kPairWindow, window);
        WindowThing &list = NewWindow("listWindow", kListWindow, window);
        const uint32_t iid = vanity::cITSUICASComponentOverlays::kIid;
        list.parts[{0x6ca52070, iid}] = &NewOverlays("list");
        pair.parts[{0x6ca52071, iid}] = &NewOverlays("leftList");
        pair.parts[{0x6ca52072, iid}] = &NewOverlays("rightList");
    }
    void TakeComponents(int count)
    {
        for (int i = 0; i < count; ++i) {
            d->mMakeupComponents.push_back(
                cRZAutoRefCount<vanity::cITSUICASComponent>(NewComponent("makeup" + N(i)).As<vanity::cITSUICASComponent>()));
            d->mJewelryComponents.push_back(
                cRZAutoRefCount<vanity::cITSUICASComponent>(NewComponent("jewelry" + N(i)).As<vanity::cITSUICASComponent>()));
        }
        d->mHairComponent = NewComponent("hair").As<vanity::cITSUICASComponent>();
        d->mFaceOverlays = NewOverlays("faceOverlays").As<vanity::cITSUICASComponentOverlays>();
        d->mFacialHair = NewOverlays("facialHair").As<vanity::cITSUICASComponentOverlays>();
    }

    EntryThing *loadedHair = nullptr, *fittingHair = nullptr;
    bool hasMainWindow = true, hasObjects = true, outfitLoads = true;
    Key shownHairColor = MakeKey(0x81, 0x82, 0x83, 0x84);
};

std::string Tag(const void *p)
{
    if (p == nullptr) return "null";
    const auto it = gScene->names.find(p);
    return it == gScene->names.end() ? "<unknown>" : it->second;
}

// ---- Stand-ins ------------------------------------------------------------------------------------------------------

std::map<std::string, float> gProperties; // what the script's property window holds

bool __fastcall StandHas(const cTSUIPropertyTable *, void *, const char *key)
{
    difftest::NotCounted notCounted;
    return gProperties.count(key) != 0;
}
float __fastcall StandGetFloat(const cTSUIPropertyTable *, void *, const char *key)
{
    difftest::NotCounted notCounted;
    const auto it = gProperties.find(key);
    return it == gProperties.end() ? 0.0f : it->second;
}
bool __fastcall StandLoadFromChild(cTSUIPropertyTable *self, void *, void *window, uint32_t id)
{
    difftest::NotCounted notCounted;
    Log(std::string("LoadFromChild(") + (self == &gScene->d->mProperties ? "properties" : "?") + "," + Tag(window) + "," +
        Hex(id) + ")");
    return true;
}
cIGZCOM *StandGZCOM() { return gScene->com.As<cIGZCOM>(); }
bool __cdecl StandLoadUIScript(uint32_t instance, cIGZUnknown *argument, cIGZWinProc *proc, cIGZScriptableControlSet **out,
                               bool screenSized)
{
    difftest::NotCounted notCounted;
    Log("LoadUIScript(" + Hex(instance) + "," + Tag(argument) + "," + (proc == nullptr ? "null" : "proc") + "," +
        N(screenSized) + ")");
    if (gScene->scriptHasSet) gScene->controls.HandOut(U(out));
    return gScene->scriptLoads;
}
void StandServiceCallWithHeld(const void *window, uint32_t result)
{
    difftest::NotCounted notCounted;
    Log("EndModal(" + Tag(window) + "," + Hex(result) + ")");
}
uint8_t __cdecl StandFindChildAndSetEnabled(void *window, uint32_t id, uint32_t enabled)
{
    difftest::NotCounted notCounted;
    Log("FindChildAndSetEnabled(" + Tag(window) + "," + Hex(id) + "," + Hex(enabled & 0xff) + ")");
    return 1;
}
uint8_t __cdecl StandSetWindowEnabled(ifacesWin *window, uint32_t id, uint32_t enabled)
{
    difftest::NotCounted notCounted;
    Log("SetWindowEnabled(" + Tag(window) + "," + Hex(id) + "," + Hex(enabled & 0xff) + ")");
    return 1;
}
void __cdecl StandEnableOnlyInRange(void *window, uint32_t first, uint32_t count, uint32_t selected)
{
    difftest::NotCounted notCounted;
    Log("EnableOnlyInRange(" + Tag(window) + "," + Hex(first) + "," + Hex(count) + "," + Hex(selected) + ")");
}
bool StandSetChildFlagNotify(ifacesWin *window, uint32_t id, uint32_t value, uint32_t notify)
{
    difftest::NotCounted notCounted;
    Log("SetChildFlagNotify(" + Tag(window) + "," + Hex(id) + "," + Hex(value & 0xff) + "," + Hex(notify & 0xff) + ")");
    return true;
}
void *__cdecl StandParseGuidText(void *out, const char *text) // "c5": the key {0xc0, 0xc1, 5, 0}
{
    const Words4 key{{0xc0, 0xc1, static_cast<uint32_t>(std::atoi(text + 1)), 0}};
    std::memcpy(out, &key, 16);
    return out;
}
SkinKey *__cdecl StandHairColorKey(SkinKey *out, uint32_t ages, uint32_t genders, const SkinKey *key)
{
    difftest::NotCounted notCounted;
    Log("HairColorKey(" + Hex(ages) + "," + Hex(genders) + "," + KeyText(key) + ")");
    Words4 words;
    std::memcpy(&words, key, 16);
    words = {{0xc0, 0xc1, words.w[2] & 0xf, 0}};
    std::memcpy(out, &words, 16);
    return out;
}
void StandSkinKeyToText(const void *key, GZServiceString *out)
{
    difftest::NotCounted notCounted;
    Words4 words;
    std::memcpy(&words, key, 16);
    *out = ("f" + Hex(words.w[2])).c_str(); // short: no allocation
}
// The image's takes the key in ecx.
void __fastcall StandSkinKeyToTextImage(const void *key, void *, GZServiceString *out) { StandSkinKeyToText(key, out); }
bool __cdecl StandCopyBuffer(cIGZBuffer *source, uint32_t iid, void **out)
{
    difftest::NotCounted notCounted;
    Log("CopyBuffer(" + Tag(source) + "," + Hex(iid) + ")");
    if (!gScene->copies) return false;
    gScene->masked.HandOut(U(out));
    return true;
}
bool __cdecl StandApplyAlphaMask(cIGZBuffer *mask, cIGZBuffer *image)
{
    difftest::NotCounted notCounted;
    Log("ApplyAlphaMask(" + Tag(mask) + "," + Tag(image) + ")");
    return true;
}
bool StandFindNode(const char *name, void *node, int32_t skip, uint32_t iid, void **out)
{
    difftest::NotCounted notCounted;
    Log("FindNodeOfKindByName(" + std::string(name) + "," + Tag(node) + "," + N(skip) + "," + Hex(iid) + ")");
    if (!gScene->hasSkeleton) return false;
    gScene->skeleton.HandOut(U(out));
    return true;
}
void StandUndoSkins(void *node, uint32_t word)
{
    difftest::NotCounted notCounted;
    Log("UndoSkinsWithWord(" + Tag(node) + "," + Hex(word) + ")");
}

void *__cdecl GameNew(size_t size) { return ::operator new(size); }
void __cdecl GameDelete(void *block, size_t) { ::operator delete(block); }
int __cdecl GameAtexit(void(__cdecl *)()) { return 0; }

struct Stands {
    svcfx::AllocatorScope allocator;
    shape::CodePatch newPatch{0x824632u, Code(&GameNew)}, deletePatch{0x824624u, Code(&GameDelete)},
        atexitPatch{0x824cbeu, Code(&GameAtexit)};
    shape::StandIn has{0x744a5b, &cTSUIPropertyTable::Has, &StandHas};
    shape::StandIn getFloat{0x744c97, &cTSUIPropertyTable::GetFloat, &StandGetFloat};
    shape::StandIn loadFromChild{0x744e87, &cTSUIPropertyTable::LoadFromChild, &StandLoadFromChild};
    shape::StandIn gzcom{0x1ae18d, &GZCOM, &StandGZCOM};
    shape::StandIn loadScript{0xb41b50, &LoadUIScript, &StandLoadUIScript};
    shape::StandIn endModal{0xb41750, &ServiceCallWithHeld, &StandServiceCallWithHeld};
    shape::StandIn childEnabled{0x9351fd, &FindChildAndSetEnabled, &StandFindChildAndSetEnabled};
    shape::StandIn windowEnabled{0x93526f, &SetWindowEnabled, &StandSetWindowEnabled};
    shape::StandIn onlyInRange{0x9350d2, &GZWinEnableOnlyInRange, &StandEnableOnlyInRange};
    shape::StandIn childFlag{0x9352d8, &SetChildFlagNotify, &StandSetChildFlagNotify};
    shape::StandIn parseGuid{0x4f8eb0, &hexparse::ParseGuidText, &StandParseGuidText};
    shape::StandIn hairColor{0xb5cce0, &nTSCASCore::HairColorKey, &StandHairColorKey};
    shape::CodePatch keyTextImage{0x4fdd30u, Code(&StandSkinKeyToTextImage)};
    shape::CodePatch keyTextOurs{shape::CodeOf(&nTSCASCore::SkinKeyToText), Code(&StandSkinKeyToText)};
    shape::StandIn copyBuffer{0x7422fc, &ui_image::CopyBuffer, &StandCopyBuffer};
    shape::StandIn alphaMask{0x741d03, &ui_image::ApplyAlphaMask, &StandApplyAlphaMask};
    shape::StandIn findNode{0xae7820, &nGZSceneGraph::FindNodeOfKindByName, &StandFindNode};
    shape::StandIn undoSkins{0xaea4b0, &nGZSceneGraph::UndoSkinsWithWord, &StandUndoSkins};

    Stands() { gProperties.clear(); }
    ~Stands() { gProperties.clear(); }
};

// ---- Running both sides ---------------------------------------------------------------------------------------------

void SameLogs(difftest::Context &ctx, const std::string &what, const std::vector<std::string> &original,
              const std::vector<std::string> &ours)
{
    ++ctx.cases;
    for (size_t i = 0; i < original.size() || i < ours.size(); ++i) {
        const char *a = i < original.size() ? original[i].c_str() : "(nothing)";
        const char *b = i < ours.size() ? ours[i].c_str() : "(nothing)";
        if (std::strcmp(a, b) != 0) {
            ctx.Fail("%s: line %zu\n  original: %s\n  ours:     %s\n  after:    %s", what.c_str(), i, a, b,
                     i > 0 ? original[i - 1].c_str() : "(start)");
            return;
        }
    }
}

template <class Body> void Both(difftest::Context &ctx, const std::string &what, Body body)
{
    for (const bool direct : {false, true}) {
        std::vector<std::string> logs[2];
        for (const int side : {0, 1}) {
            gLog.clear();
            Scene scene(ctx, side, direct);
            body(scene);
            scene.Finish();
            logs[side] = gLog;
        }
        gLog.clear();
        SameLogs(ctx, what + (direct ? " (direct)" : " (slot)"), logs[0], logs[1]);
        // The blocks are compared by the logs; ours must also be none.
        if (logs[1].empty() || logs[1].back().find("blocks 0") == std::string::npos)
            ctx.Fail("%s: ours leaks: %s", what.c_str(), logs[1].empty() ? "" : logs[1].back().c_str());
    }
}

WindowMessage Message(uint32_t id, uint32_t param1 = 0, uint32_t param2 = 0, uint32_t param3 = 0)
{
    WindowMessage message{};
    message.id = id;
    message.param1 = param1;
    message.param2 = param2;
    message.param3 = param3;
    return message;
}

// ---- Lifetime and the object dialog face ----------------------------------------------------------------------------

DIFF_TEST(VanityDialog_Lifetime, 0x6d5caf)
{
    Stands stands;
    Both(ctx, "constructed", [&](Scene &s) {
        s.Dump("new");
        const auto side = s.side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
        Log("tables " + N(vtpair::IsTableOf(vtpair::WordAt(s.object, 0), side, Dialog::kOriginalVTable)) +
            N(vtpair::IsTableOf(vtpair::WordAt(s.object, 8), side, Dialog::kOriginalFaceVTable)));
    });
    Both(ctx, "destroyed with properties", [&](Scene &s) { s.AddProperties(); });
    // Everything filled, then destroyed: by the destructor (0x6d5e06) or the deleting one (0x6d5f46, flags 0 and 1), of
    // the side that built the object or of the other.
    for (const int how : {0, 1, 2}) {
        std::vector<std::string> logs[4];
        for (int combination = 0; combination < 4; ++combination) {
            gLog.clear();
            Scene s(ctx, combination & 1, true);
            s.TakeAll();
            s.TakeComponents(3);
            s.d->mTabButtons.push_back(cRZAutoRefCount<cIGZWinBtn>(s.NewButton("tab", 1).As<cIGZWinBtn>()));
            s.d->mTabButtons.push_back(cRZAutoRefCount<cIGZWinBtn>(s.NewButton("tab2", 2).As<cIGZWinBtn>()));
            s.d->mCosmeticsBin = s.catalog.As<cIGZUnknown>();
            s.d->mBoundObject = s.boundObject.As<cIGZUnknown>();
            s.AddProperties();
            const bool byOriginal = (combination & 2) == 0;
            gLogRefs = true;
            void *object = s.object;
            if (how == 0) {
                const auto destroy = byOriginal ? ctx.Original<void(__thiscall *)(void *)>(0x6d5e06)
                                                : reinterpret_cast<void(__thiscall *)(void *)>(
                                                      const_cast<uint8_t *>(&cTSWinProcVanityDialog_Destructor));
                destroy(object);
                ::operator delete(object);
            } else {
                const uint32_t flags = how == 1 ? 0u : 1u;
                void *result = byOriginal
                                   ? ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x6d5f46)(object, flags)
                                   : static_cast<void *>(A::DeletingDestructor(static_cast<Dialog *>(object), nullptr, flags));
                Log(result == object ? "returns this" : "returns something else");
                if (flags == 0) ::operator delete(object);
            }
            gLogRefs = false;
            logs[combination] = gLog;
        }
        gLog.clear();
        for (int combination = 1; combination < 4; ++combination)
            SameLogs(ctx, "destroyed " + N(how) + "/" + N(combination), logs[0], logs[combination]);
    }
}

// The COM factory: a new dialog, handed out as its object dialog face, not counted.
DIFF_TEST(VanityDialog_Create, 0x6d63bb)
{
    Stands stands;
    Both(ctx, "created", [](Scene &s) {
        using Create = cITSObjectDialog *(__cdecl *)();
        const Create create = s.side == 0 ? s.ctx.Original<Create>(0x6d63bb) : &Dialog::Create;
        void *face = nullptr;
        const auto counted = [&s](auto body) {
            difftest::AllocationCounter counter;
            body();
            s.blocks += long(counter.Blocks());
        };
        counted([&] { face = create(); });
        void *const whole = static_cast<uint8_t *>(face) - 8;
        const auto side = s.side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
        Log("tables " + N(vtpair::IsTableOf(vtpair::WordAt(whole, 0), side, Dialog::kOriginalVTable)) +
            N(vtpair::IsTableOf(vtpair::WordAt(face, 0), side, Dialog::kOriginalFaceVTable)));
        Log("refs " + N(int32_t(vtpair::WordAt(whole, 4))));
        counted([face] {
            cc_test::CallSlot<uint32_t>(face, 1);
            cc_test::CallSlot<uint32_t>(face, 2); // the last reference
        });
    });
}

DIFF_TEST(VanityDialog_QueryInterface, 0x6d8f99)
{
    Stands stands;
    for (const uint32_t iid : {1u, 0x22e85d8eu, cITSObjectDialog::kIID, 0xdeadbeefu}) {
        Both(ctx, "iid " + Hex(iid), [&](Scene &s) {
            void *out = &s;
            s.CallBool("QueryInterface", kQueryInterface, iid, &out);
            Log(out == &s ? "untouched" : Tag(out));
            out = &s;
            s.CallBool("no out", kQueryInterface, iid, static_cast<void **>(nullptr));
            // The face's own slots 0..2.
            const bool found = cc_test::CallSlot<bool>(s.Face(8), 0, iid, &out);
            Log("face " + N(found) + (out == &s ? "untouched" : Tag(out)));
            Log("face counts " + Hex(cc_test::CallSlot<uint32_t>(s.Face(8), 1)) +
                Hex(cc_test::CallSlot<uint32_t>(s.Face(8), 1)) + Hex(cc_test::CallSlot<uint32_t>(s.Face(8), 2)));
        });
    }
}

DIFF_TEST(VanityDialog_ObjectDialogFace, 0x6d8fde)
{
    Stands stands;
    const auto face = [](Scene &s) {
        Log("state " + Hex(cc_test::CallSlot<uint32_t>(s.Face(8), 7)) + " target " +
            Tag(reinterpret_cast<void *>(cc_test::CallSlot<uint32_t>(s.Face(8), 12))));
    };
    Both(ctx, "states", [&](Scene &s) {
        cc_test::CallSlot<void>(s.Face(8), 3, 7u); // two nops
        cc_test::CallSlot<void>(s.Face(8), 4, 7u);
        s.d->mState = 3;
        s.CallVoid("SetTarget", kSetTarget, U(s.target.get()));
        face(s);
        s.CallVoid("Accept", kAccept);
        face(s);
        s.d->mState = 1;
        s.CallVoid("MarkClosed", kMarkClosed);
        face(s);
    });
}

DIFF_TEST(VanityDialog_GetName, 0x6d645a)
{
    Stands stands;
    // The function's static and its guard, put back afterwards (never destroyed: its text is the empty one inside it).
    uint8_t *object = ctx.image.At<uint8_t>(0x10dd88c);
    uint8_t *guard = ctx.image.At<uint8_t>(0x10dd8ac);
    uint8_t savedObject[0x20], savedGuard[4];
    std::memcpy(savedObject, object, sizeof savedObject);
    std::memcpy(savedGuard, guard, sizeof savedGuard);
    Both(ctx, "name", [&](Scene &s) {
        cRZString *first = s.Call<cRZString *>(kGetName);
        cRZString *second = s.Call<cRZString *>(kGetName);
        Log("same " + N(first == second) + " text '" + first->ToChar() + "'");
    });
    std::memcpy(object, savedObject, sizeof savedObject);
    std::memcpy(guard, savedGuard, sizeof savedGuard);
}

// ---- Messages -------------------------------------------------------------------------------------------------------

DIFF_TEST(VanityDialog_Tick, 0x6d61d4)
{
    Stands stands;
    const auto tick = [&](const std::string &what, std::function<void(Scene &)> prepare) {
        Both(ctx, what, [&](Scene &s) {
            s.TakeAll();
            prepare(s);
            WindowMessage message = Message(WindowMessage::kTick);
            s.CallBool("tick", kDoWinProcMessage, s.window.get(), &message);
        });
    };
    tick("bare", [](Scene &s) { s.d->mHead = nullptr; });
    for (const bool changed : {false, true}) {
        tick("components, changed " + N(changed), [=](Scene &s) {
            s.TakeComponents(2);
            s.changed = changed;
        });
    }
    tick("head without a shape", [](Scene &s) {
        s.head.faces.clear();
        s.d->mRotationSpeed = 0.5f;
        s.d->mZoomSpeed = 0.5f;
    });
    tick("no head to turn", [](Scene &s) {
        s.d->mHead = nullptr;
        s.d->mRotationSpeed = 0.5f;
    });
    // The zoom's bounds: the built-in 0.1 and 10, or the script's, which count only when both are there.
    for (const int bounds : {0, 1, 2, 3}) {
        gProperties.clear();
        if ((bounds & 1) != 0) gProperties["kZoomMin"] = 0.5f;
        if ((bounds & 2) != 0) gProperties["kZoomMax"] = 2.0f;
        for (const float zoom : {0.2f, 1.0f, 3.0f, 9.95f}) {
            for (const float speed : {0.0f, 0.125f, -0.125f, -5.0f, 7.0f}) {
                tick("zoom " + FloatText(zoom) + " by " + FloatText(speed) + " bounds " + N(bounds), [=](Scene &s) {
                    s.d->mZoom = zoom;
                    s.d->mZoomSpeed = speed;
                    s.d->mRotationSpeed = speed / 2;
                });
            }
        }
    }
    // Every other message is the base's to hand out.
    for (const uint32_t id : {uint32_t(WindowMessage::kCommand), 0x1234u}) {
        Both(ctx, "message " + Hex(id), [&](Scene &s) {
            s.TakeAll();
            WindowMessage message = Message(id, Dialog::kCommandHeadChange);
            s.CallBool("message", kDoWinProcMessage, s.window.get(), &message);
        });
    }
}

DIFF_TEST(VanityDialog_WindowComesAndGoes, 0x6da02d)
{
    Stands stands;
    WindowMessage message{};
    for (const int parts : {0, 1, 2, 3}) { // no head, a head without a shape, both; no window
        for (const bool properties : {false, true}) {
            gProperties.clear();
            if (properties) gProperties = {{"kFOV", 33.0f}, {"kUpAxisRotationSpeed", 0.25f}};
            Both(ctx, "window with parts " + N(parts) + N(properties), [&](Scene &s) {
                if (parts != 0) s.window.parts[{kHeadWindow, cITSWinPersonHead::kIID}] = &s.head;
                if (parts == 1) s.head.faces.clear();
                s.CallBool("OnGenMessage5", kOnGenMessage5, parts == 3 ? nullptr : s.window.get(), &message);
            });
        }
    }
    Both(ctx, "window goes", [&](Scene &s) {
        s.TakeAll();
        s.TakeComponents(1);
        s.AddProperties();
        s.CallBool("OnGenMessage6", kOnGenMessage6, s.window.get(), &message);
        s.CallBool("again", kOnGenMessage6, s.window.get(), &message);
    });
}

DIFF_TEST(VanityDialog_OnCommand, 0x6da486)
{
    Stands stands;
    const auto command = [&](const std::string &what, uint32_t which, uint32_t detail, uint32_t held) {
        Both(ctx, what, [&](Scene &s) {
            s.TakeAll();
            s.TakeComponents(2);
            s.d->mRotationSpeed = 5.0f;
            s.d->mZoomSpeed = 6.0f;
            WindowMessage message = Message(WindowMessage::kCommand, which, detail, held);
            s.CallBool("OnCommand", kOnCommand, s.window.get(), &message);
        });
    };
    for (const bool properties : {false, true}) {
        gProperties.clear();
        if (properties) gProperties = {{"kUpAxisRotationSpeedButtons", 0.75f}, {"kZoomSpeed", 0.375f}};
        for (const uint32_t button : {Dialog::kButtonRotateRight, Dialog::kButtonRotateLeft, Dialog::kButtonZoomOut,
                                      Dialog::kButtonZoomIn, Dialog::kButtonAccept}) {
            for (const uint32_t held : {0u, 1u, 0x100u})
                command("held " + Hex(button) + " " + Hex(held) + N(properties), Dialog::kCommandButtonHeld, button, held);
        }
    }
    command("click", Dialog::kCommandButtonClick, Dialog::kButtonCancel, 0);
    command("head change", Dialog::kCommandHeadChange, 5, 0);
    command("component change", Dialog::kCommandComponentChange, 0x55, 0);
    command("another", 0x1234, Dialog::kButtonCancel, 1);
}

DIFF_TEST(VanityDialog_OnButtonClick, 0x6da19f)
{
    Stands stands;
    const auto click = [&](const std::string &what, uint32_t id, std::function<void(Scene &)> prepare) {
        Both(ctx, what + " " + Hex(id), [&](Scene &s) {
            s.TakeAll();
            s.TakeComponents(1);
            prepare(s);
            WindowMessage message = Message(WindowMessage::kCommand, Dialog::kCommandButtonClick, id);
            s.CallBool("OnButtonClick", kOnButtonClick, s.window.get(), &message);
        });
    };
    const auto panels = [](Scene &s) {
        s.AddPanels();
        s.d->mCategory = 5;
        for (const uint32_t button : {0x8800u, 0x8802u, 0x8804u, 0x800u}) { // 0x800: one of the two bits is enough
            WindowThing &made = s.NewWindow("color" + Hex(button), button, *s.window.children[kHairColorPanel]);
            made.caption.FromChar(button == 0x8802 ? "c2" : "c4");
        }
        for (const uint32_t button : {0x6600u, 0x6601u, 0x6602u, 0x6603u, 0x6604u, 0x921bfda3u, 0x921bfdb1u, 0x921bfeb1u})
            s.NewWindow("jewelry" + Hex(button), button, *s.window.children[kJewelryPanel]);
    };
    Both(ctx, "no window", [&](Scene &s) {
        s.TakeAll();
        WindowMessage message = Message(WindowMessage::kCommand, Dialog::kCommandButtonClick, Dialog::kButtonAccept);
        s.CallBool("OnButtonClick", kOnButtonClick, static_cast<void *>(nullptr), &message);
    });
    std::vector<uint32_t> ids{Dialog::kButtonAccept, Dialog::kButtonCancel, 0x8800, 0x8802, 0x8804, 0x8803, 0x6600, 0x6601,
                              0x6602, 0x6603, 0x6604, 0x6605, 0x921bfda3, 0x921bfdb1, 0x921bfeb1, 0x921bfda1, 0, 0x100, 0x800,
                              0x200};
    ids.insert(ids.end(), std::begin(kTabs), std::end(kTabs));
    ids.insert(ids.end(), std::begin(kCompactTabs), std::end(kCompactTabs));
    for (const uint32_t id : ids) {
        click("with panels", id, panels);
        click("without panels", id, [](Scene &) {});
    }
}

// ---- Loading --------------------------------------------------------------------------------------------------------

DIFF_TEST(VanityDialog_AddComponents, 0x6d60b2)
{
    Stands stands;
    for (const bool hasEditor : {false, true}) {
        Both(ctx, "add, editor " + N(hasEditor), [&](Scene &s) {
            if (hasEditor) s.TakeEditor();
            std::vector<void *> components;
            for (int i = 0; i < 6; ++i) components.push_back(s.NewComponent("component" + N(i)).get());
            for (const int i : {0, 1, 0, 2, 3, 4, 1, 5, 5}) { // past the four and five kept free
                s.CallVoid("AddMakeupComponent", kAddMakeupComponent, components[size_t(i)]);
                s.CallVoid("AddJewelryComponent", kAddJewelryComponent, components[size_t(5 - i)]);
            }
        });
    }
}

// The full script: every panel, tab, component and button LoadWindows looks for.
void AddScript(Scene &s, bool withTabs)
{
    const uint32_t component = vanity::cITSUICASComponent::kIid, overlays = vanity::cITSUICASComponentOverlays::kIid;
    s.AddPanels();
    s.window.parts[{kHeadWindow, cITSWinPersonHead::kIID}] = &s.head;
    for (const uint32_t id : {0x6ca52071u, 0x6ca52072u, 0x6ca52070u, 0x6ca52067u, 0x6ca52068u, 0x6ca52069u, 0xad474c78u,
                              0x2ced6a8du}) {
        s.window.parts[{id, component}] = &s.NewComponent("component" + Hex(id));
    }
    s.window.parts[{0x6ca52066, overlays}] = &s.NewOverlays("faceOverlays");
    s.window.parts[{0x8d4f1feb, overlays}] = &s.NewOverlays("facialHair");
    if (withTabs) {
        for (const uint32_t tab : kTabs) s.window.parts[{tab, cIGZWinBtn::kIID}] = &s.NewButton("tab" + Hex(tab), tab);
    }
    // The hair colour buttons, each in a frame with its two images.
    WindowThing &panel = *s.window.children[kHairColorPanel];
    for (uint32_t i = 0; i < 5; ++i) {
        WindowThing &frame = s.NewWindow("frame" + N(int32_t(i)), 0x700 + i, panel);
        WindowThing &button = s.NewWindow("color" + N(int32_t(i)), 0x8800 + i, frame);
        panel.children[0x8800 + i] = &button;
        button.caption.FromChar(("c" + N(int32_t(i) + 1)).c_str());
        for (uint32_t image = 0; image < 2; ++image) {
            const std::string name = "bitmap" + N(int32_t(i)) + N(int32_t(image));
            Thing &bitmap = s.New<Thing>(name); // fakes: cIGZWinBitmap
            Thing &buffer = s.New<Thing>(name + ".buffer");
            bitmap.Do(4, 1, [&bitmap](const uint32_t *a) {
                Log(bitmap.obj.label + ".SetImage(" + Tag(reinterpret_cast<void *>(a[0])) + ")");
                return 1u;
            });
            bitmap.Do(5, 2, [&buffer](const uint32_t *a) {
                if (a[0] != cIGZBuffer::kIid) return Al(false);
                buffer.HandOut(a[1]);
                return Al(true);
            });
            frame.directParts[{image, cIGZWinBitmap::kIID}] = &bitmap;
        }
    }
}

DIFF_TEST(VanityDialog_LoadWindows, 0x6d783e)
{
    Stands stands;
    const auto load = [&](const std::string &what, std::function<void(Scene &)> prepare) {
        Both(ctx, what, [&](Scene &s) {
            s.TakeSim();
            prepare(s);
            s.CallBool("LoadWindows", kLoadWindows);
        });
    };
    const auto full = [](Scene &s) { AddScript(s, true); };
    load("full", full);
    load("full, services asked for", [&](Scene &s) {
        full(s);
        for (const uint32_t cell : {kCellBodyParts, kCellCas, kCellPersist, kCellCatalog}) s.cells.Set(cell, nullptr);
    });
    load("already there", [&](Scene &s) {
        s.TakeAll();
        s.d->mCurrentTab = 1;
    });
    load("an editor already", [&](Scene &s) {
        full(s);
        s.TakeEditor();
    });
    load("no outfit, no script", [&](Scene &s) {
        s.d->mOutfit = nullptr;
        s.scriptLoads = false;
        s.scriptHasSet = false;
    });
    load("script fails with a set", [](Scene &s) { s.scriptLoads = false; });
    load("script without a set", [](Scene &s) { s.scriptHasSet = false; });
    load("script without a window", [](Scene &s) { s.scriptHasWindow = false; });
    load("in a parent", [&](Scene &s) {
        full(s);
        s.window.parent = &s.oldParent;
    });
    load("not taken", [&](Scene &s) {
        full(s);
        s.hostAnswer = false;
    });
    load("no tabs", [](Scene &s) { AddScript(s, false); });
    load("hair fixed", [&](Scene &s) {
        full(s);
        s.d->mHairAllowed = false;
    });
    load("hair fixed, no hair component", [&](Scene &s) {
        full(s);
        s.d->mHairAllowed = false;
        s.window.parts.erase({0x2ced6a8d, vanity::cITSUICASComponent::kIid});
    });
    // Components missing one at a time, and all of them.
    for (const uint32_t id : {0x6ca52071u, 0x6ca52072u, 0x6ca52070u, 0x6ca52067u, 0x6ca52068u, 0x6ca52069u, 0xad474c78u,
                              0x2ced6a8du}) {
        load("without " + Hex(id), [&](Scene &s) {
            full(s);
            s.window.parts.erase({id, vanity::cITSUICASComponent::kIid});
        });
    }
    load("no overlay components", [&](Scene &s) {
        full(s);
        s.window.parts.erase({0x6ca52066, vanity::cITSUICASComponentOverlays::kIid});
        s.window.parts.erase({0x8d4f1feb, vanity::cITSUICASComponentOverlays::kIid});
        s.window.parts.erase({kFaceOverlayPanel, ::cIGZWin::kIid});
        s.window.parts.erase({kFacialHairPanel, ::cIGZWin::kIid});
    });
    load("no hair colour panel", [&](Scene &s) {
        full(s);
        s.window.children.erase(kHairColorPanel);
    });
    // What the catalog and the family have decides the tabs: the hair is fixed, so the first enabled tab shows.
    struct Offer {
        const char *what;
        uint32_t type, subtype, bin;
    };
    for (const Offer &offer :
         {Offer{"makeup 2", 4, 2, 0}, Offer{"makeup 6", 4, 6, 9}, Offer{"makeup 7", 5, 7, 1}, Offer{"overlay 4", 4, 4, 3},
          Offer{"overlay 5", 4, 5, 3}, Offer{"facial 0/2", 4, 0, 2}, Offer{"facial 1", 4, 1, 7}, Offer{"facial 0/1", 5, 0, 1},
          Offer{"facial 0/3", 4, 0, 3}, Offer{"jewelry", 5, 8, 0x34}}) {
        for (const bool hair : {false, true}) {
            load(std::string("offers ") + offer.what + N(hair), [&](Scene &s) {
                full(s);
                s.d->mHairAllowed = hair;
                s.d->mCosmeticsBin = s.catalog.As<cIGZUnknown>(); // dropped on the way
                s.items.push_back(&s.NewEntry("offered", offer.type, offer.subtype, offer.bin, 0x500));
                s.ownedInstances.insert(0x500);
            });
        }
    }
    for (uint32_t bin = 0x31; bin <= 0x41; ++bin) {
        load("owned jewelry " + Hex(bin), [&](Scene &s) {
            full(s);
            s.d->mHairAllowed = false;
            s.items.push_back(&s.NewEntry("owned", 5, 8, bin, 0x500));
            s.ownedInstances.insert(0x500);
        });
    }
    // The sim's hair colour picks the button; elders have a button of their own.
    for (const uint32_t color : {0u, 1u, 2u, 3u, 5u}) {
        for (const uint32_t age : {3u, 4u}) {
            load("hair colour " + Hex(color) + " age " + Hex(age), [&](Scene &s) {
                full(s);
                s.ageCode = age;
                s.shownHairColor = MakeKey(0xc0, 0xc1, color, 0);
            });
        }
    }
    load("colour buttons twice the same", [&](Scene &s) {
        full(s);
        s.shownHairColor = MakeKey(0xc0, 0xc1, 2, 0);
        s.window.children[kHairColorPanel]->children[0x8802]->caption.FromChar("c2");
    });
    // Images a button may lack.
    for (const int missing : {0, 1, 2, 3, 4, 5, 6}) {
        load("button images " + N(missing), [&](Scene &s) {
            full(s);
            WindowThing &panel = *s.window.children[kHairColorPanel];
            WindowThing &frame = *panel.children[0x8801]->parent;
            if (missing < 2) frame.directParts.erase({uint32_t(missing), cIGZWinBitmap::kIID});
            else if (missing < 4)
                frame.directParts[{uint32_t(missing - 2), cIGZWinBitmap::kIID}]->Do(5, 2, [](const uint32_t *) {
                    return Al(false);
                });
            else if (missing == 4) s.copies = false;
            else if (missing == 5) frame.shown = false;
            else panel.children[0x8801]->parent = nullptr;
        });
    }
    load("a colour button missing", [&](Scene &s) {
        full(s);
        s.window.children[kHairColorPanel]->children.erase(0x8803);
    });
    // The compact form.
    for (const int parts : {0, 1, 2, 3}) {
        load("compact " + N(parts), [&](Scene &s) {
            s.d->mCompact = true;
            for (const uint32_t id : kCompactPanels) {
                WindowThing &panel = s.NewWindow("compact" + Hex(id), id, s.window);
                for (int i = 0; i < 2; ++i) {
                    if ((parts & (1 << i)) != 0)
                        panel.parts[{kCompactComponents[i], vanity::cITSUICASComponent::kIid}] =
                            &s.NewComponent(panel.obj.label + "." + N(i));
                }
            }
            for (const uint32_t tab : kCompactTabs) {
                if (parts != 3 || tab != Dialog::kCompactTab2)
                    s.window.parts[{tab, cIGZWinBtn::kIID}] = &s.NewButton("tab" + Hex(tab), tab);
            }
        });
    }
}

// ---- Tabs -----------------------------------------------------------------------------------------------------------

DIFF_TEST(VanityDialog_Tabs, 0x6d6cbb)
{
    Stands stands;
    std::vector<uint32_t> tabs(std::begin(kTabs), std::end(kTabs));
    tabs.insert(tabs.end(), std::begin(kCompactTabs), std::end(kCompactTabs));
    tabs.insert(tabs.end(), {0u, 0x4cedf124u, 0x4cedf12au, 0x4cedf133u, 0x4cb80000u, 0x4cb80007u});
    enum Setup { kPlain, kNoPanels, kHairFixed, kNoHairComponent, kSetups };
    const auto prepare = [](Scene &s, int setup) {
        s.TakeAll();
        s.TakeComponents(2);
        s.d->mCurrentTab = 0x77;
        s.d->mJewelryTab = 0x6601;
        if (setup != kNoPanels) {
            s.AddPanels();
            for (const uint32_t id : kCompactPanels) {
                s.NewWindow("compact" + Hex(id), id, s.window).parts[{kCompactComponents[0], vanity::cITSUICASComponent::kIid}] =
                    &s.NewComponent("component" + Hex(id));
            }
        }
        if (setup == kHairFixed) s.d->mHairAllowed = false;
        if (setup == kNoHairComponent) s.d->mHairComponent = nullptr;
    };
    for (const uint32_t tab : tabs) {
        for (int setup = 0; setup < kSetups; ++setup) {
            const std::string what = Hex(tab) + " setup " + N(setup);
            Both(ctx, "show " + what, [&](Scene &s) {
                prepare(s, setup);
                s.CallBool("ShowTab", kShowTab, tab);
            });
            Both(ctx, "hide " + what, [&](Scene &s) {
                prepare(s, setup);
                s.CallBool("HideTab", kHideTab, tab);
            });
        }
        Both(ctx, "select " + Hex(tab), [&](Scene &s) {
            prepare(s, kPlain);
            for (const uint32_t other : {uint32_t(Dialog::kTabMakeup), tab, uint32_t(Dialog::kTabJewelry)})
                s.d->mTabButtons.push_back(cRZAutoRefCount<cIGZWinBtn>(s.NewButton("tab", other).As<cIGZWinBtn>()));
            s.d->mCurrentTab = Dialog::kTabHair;
            s.CallBool("SelectTab", kSelectTab, tab);
        });
    }
}

DIFF_TEST(VanityDialog_CompactPanels, 0x6d5f73)
{
    Stands stands;
    for (const int parts : {-2, -1, 0, 1, 2, 3}) { // no window, no panel, then which components it holds
        const auto prepare = [=](Scene &s) {
            s.TakeAll();
            if (parts == -2) s.d->mWindow = nullptr;
            if (parts < 0) return;
            WindowThing &panel = s.NewWindow("panel", 0x55, s.window);
            for (int i = 0; i < 2; ++i) {
                if ((parts & (1 << i)) != 0)
                    panel.parts[{kCompactComponents[i], vanity::cITSUICASComponent::kIid}] = &s.NewComponent("part" + N(i));
            }
        };
        Both(ctx, "set up " + N(parts), [&](Scene &s) {
            prepare(s);
            s.CallVoid("SetUpCompactPanel", kSetUpCompactPanel, 0x55u);
        });
        for (const uint32_t show : {0u, 1u}) {
            Both(ctx, "show " + N(parts) + Hex(show), [&](Scene &s) {
                prepare(s);
                s.CallBool("ShowCompactPanel", kShowCompactPanel, 0x55u, show);
            });
        }
    }
}

// ---- Binding and running --------------------------------------------------------------------------------------------

DIFF_TEST(VanityDialog_Bind, 0x6d936b)
{
    Stands stands;
    const auto bind = [&](const std::string &what, std::function<void(Scene &)> prepare, bool hasHandle = true) {
        Both(ctx, what, [&](Scene &s) {
            s.d->mTarget = s.target.As<cTSObject>();
            for (const uint32_t part : {1u, 2u, 4u, 8u, 0x10u, 0x20u}) s.outfit.Put(part, 0x20, part % 3);
            prepare(s);
            s.CallVoid("Bind", kBind, hasHandle ? s.handle.get() : nullptr, 9u);
        });
    };
    const auto nothing = [](Scene &) {};
    bind("bound", nothing);
    bind("no handle", nothing, false);
    bind("no target", [](Scene &s) { s.d->mTarget = nullptr; });
    bind("no globals", [](Scene &s) { s.cells.Set(kCellGlobals, nullptr); });
    bind("no object table", [](Scene &s) { s.hasObjects = false; });
    bind("no object", [](Scene &s) { s.objectFound = false; });
    bind("not a person", [](Scene &s) { s.boundObject.faces.clear(); });
    bind("no outfit", [](Scene &s) { s.outfitLoads = false; });
    bind("outfit flag off", [](Scene &s) { s.outfit.flag19 = false; });
    bind("bound twice", [](Scene &s) {
        s.TakeSim();
        s.d->mBoundObject = s.family.As<cIGZUnknown>();
    });
    bind("services asked for", [](Scene &s) {
        s.cells.Set(kCellPersist, nullptr);
        s.cells.Set(kCellCatalog, nullptr);
    });
    for (const uint32_t argument : {1u, 2u, 0xffffu}) bind("argument " + Hex(argument), [=](Scene &s) {
        s.targetArgument = argument;
    });
    for (const uint32_t flags : {0x100u, 0xff00u, 0xfeffu}) bind("monster " + Hex(flags), [=](Scene &s) {
        s.personData[0x54] = flags;
    });
}

DIFF_TEST(VanityDialog_Show, 0x6d9502)
{
    Stands stands;
    const auto show = [&](const std::string &what, std::function<void(Scene &)> prepare) {
        Both(ctx, what, [&](Scene &s) {
            s.TakeSim();
            prepare(s);
            s.CallBool("Show", kShow);
        });
    };
    show("from the script", [](Scene &s) { AddScript(s, true); });
    show("window there", [](Scene &s) { s.TakeAll(); });
    show("busy", [](Scene &s) {
        s.TakeAll();
        s.d->mBusy = true;
    });
    show("no window", [](Scene &s) { s.scriptLoads = false; });
    show("no window manager", [](Scene &s) {
        s.TakeAll();
        s.d->mBusy = false;
        s.winMgrAnswers = 2; // the two cursors
    });
    show("no main window", [](Scene &s) {
        s.TakeAll();
        s.hasMainWindow = false;
    });
    show("no toolbar", [](Scene &s) {
        s.TakeAll();
        s.cells.Set(kCellToolbar, nullptr);
    });
    for (const int width : {799, 800, 803, 1101}) {
        show("width " + N(width), [=](Scene &s) {
            s.TakeAll();
            s.window.width = width;
            s.window.height = width + 1;
        });
    }
}

// ---- The look -------------------------------------------------------------------------------------------------------

DIFF_TEST(VanityDialog_AcceptChanges, 0x6d8cc1)
{
    Stands stands;
    const auto accept = [&](const std::string &what, std::function<void(Scene &)> prepare) {
        Both(ctx, what, [&](Scene &s) {
            s.TakeAll();
            for (uint32_t i = 0; i < 16; ++i) s.edited.Put(0x20, 1u << i, i % 3);
            s.edited.partKeys.erase({0x20, 0x10});
            s.d->mFacialHairColor = reinterpret_cast<const SkinKey &>(s.editorHairTone);
            prepare(s);
            s.CallBool("AcceptChanges", kAcceptChanges);
        });
    };
    accept("plain", [](Scene &) {});
    accept("no window", [](Scene &s) { s.d->mWindow = nullptr; });
    accept("no outfit", [](Scene &s) { s.d->mOutfit = nullptr; });
    accept("hair fixed", [](Scene &s) { s.d->mHairAllowed = false; });
    accept("no edited outfit", [](Scene &s) { s.editorHasOutfit = false; });
    accept("no model", [](Scene &s) { s.hasModel = false; });
    accept("compact, flag off", [](Scene &s) {
        s.d->mCompact = true;
        s.d->mOutfitFlag = false;
    });
    accept("services asked for", [](Scene &s) {
        for (const uint32_t cell : {kCellBodyParts, kCellCas, kCellPersist}) s.cells.Set(cell, nullptr);
    });
    accept("negative data", [](Scene &s) { s.personData = {{0x08, 0xfff0}, {0x77, 0xffff}, {0x78, 0x8000}}; });
    // A category without hair is one whose key is all zeros: one word is enough to make it one.
    for (int word = 0; word < 5; ++word) {
        accept("hair keys " + N(word), [=](Scene &s) {
            for (Key &key : s.hairKeys) key = MakeKey(word == 0, word == 1, word == 2, word == 3);
        });
    }
    accept("skins for later ages", [](Scene &s) {
        s.segmentKeys = {MakeKey(0xebcf3e27, 5, 0x500, 0)};
        s.NewEntry("skin", 1, 0, 0, 0x500).age = 0x7f;
    });
}

DIFF_TEST(VanityDialog_CancelChanges, 0x6d8c66)
{
    Stands stands;
    for (const int missing : {0, 1, 2, 3}) {
        for (const bool flag : {false, true}) {
            Both(ctx, "cancel " + N(missing) + N(flag), [&](Scene &s) {
                s.TakeAll();
                if (missing == 1) s.d->mWindow = nullptr;
                if (missing == 2) s.d->mOutfit = nullptr;
                if (missing == 3) s.cells.Set(kCellBodyParts, nullptr);
                s.d->mOriginalHairTone = MakeKey(1, 2, 3, 4);
                s.d->mOutfitFlag = flag;
                s.CallBool("CancelChanges", kCancelChanges);
            });
        }
    }
}

DIFF_TEST(VanityDialog_HasSkinsForLaterAges, 0x6d741b)
{
    Stands stands;
    Both(ctx, "no outfit", [&](Scene &s) { s.CallBool("HasSkins", kHasSkinsForLaterAges); });
    Both(ctx, "no segment", [&](Scene &s) {
        s.TakeSim();
        s.hasSegment = false;
        s.CallBool("HasSkins", kHasSkinsForLaterAges);
    });
    const std::vector<std::vector<uint32_t>> skins = {{},           {0x7f},       {0x5f},       {0x01, 0x5e}, {0x08, 0x10, 0x40},
                                                      {0x10},       {0x10, 0x40}, {0x18, 0x40}, {0x40},       {0x02, 0x04, 0x58},
                                                      {0x20, 0x01}, {0x50},       {0x5c},       {0x5e},       {0x4c}};
    for (const uint32_t age : {0u, 1u, 2u, 4u, 8u, 0x10u, 0x20u, 0x40u, 0x18u, 0x0cu}) {
        for (size_t set = 0; set < skins.size(); ++set) {
            Both(ctx, "age " + Hex(age) + " skins " + N(int32_t(set)), [&](Scene &s) {
                s.TakeSim();
                s.outfit.ages = age;
                uint32_t instance = 0x500;
                for (const uint32_t skinAge : skins[set]) {
                    s.segmentKeys.push_back(MakeKey(0xebcf3e27, 5, instance, 0));
                    s.NewEntry("skin" + Hex(instance), 1, 0, 0, instance).age = skinAge;
                    ++instance;
                }
                s.segmentKeys.push_back(MakeKey(0xac598eac, 5, 1, 0)); // the outfit itself is no skin
                s.CallBool("HasSkins", kHasSkinsForLaterAges);
            });
        }
    }
}

DIFF_TEST(VanityDialog_RefreshHead, 0x6d9a89)
{
    Stands stands;
    const auto refresh = [&](const std::string &what, std::function<void(Scene &)> prepare) {
        Both(ctx, what, [&](Scene &s) {
            s.TakeAll();
            s.editorCategory = 4;
            for (const uint32_t part : {1u, 2u, 4u, 8u, 0x10u, 0x20u}) s.outfit.Put(part, 0x10, 1 + part % 3);
            prepare(s);
            s.CallBool("RefreshHead", kRefreshHead);
        });
    };
    refresh("plain", [](Scene &) {});
    refresh("no head", [](Scene &s) { s.d->mHead = nullptr; });
    refresh("no person", [](Scene &s) { s.d->mPerson = nullptr; });
    refresh("no shape", [](Scene &s) { s.head.faces.clear(); });
    refresh("no hair entry", [](Scene &s) { s.hairLoads = false; });
    refresh("no hair that fits", [](Scene &s) { s.hairFits = false; });
    refresh("no root", [](Scene &s) { s.hasRoot = false; });
    refresh("no skeleton", [](Scene &s) { s.hasSkeleton = false; });
    refresh("nothing worn", [](Scene &s) {
        s.outfit.partKeys.clear();
        s.editorCategory = 12;
    });
    refresh("services asked for", [](Scene &s) {
        for (const uint32_t cell : {kCellBodyParts, kCellCas, kCellPersist, kCellCatalog}) s.cells.Set(cell, nullptr);
    });
    for (const uint32_t age : {0u, 1u, 2u, 3u, 4u, 8u, 0x40u})
        refresh("age " + Hex(age), [=](Scene &s) { s.outfit.ages = age; });
    for (const size_t linked : {size_t(1), size_t(3)}) {
        refresh("accessories and linked parts " + N(int32_t(linked)), [=](Scene &s) {
            auto &worn = s.edited.partKeys[{0x20, 0x10}];
            for (uint32_t i = 0; i < 4; ++i) worn.push_back(MakeKey(0x2c, 5, 0x500 + i, 0));
            s.NewEntry("mesh0", 5, 8, 0x10, 0x500);
            s.NewEntry("texture", 4, 8, 0x11, 0x501); // no mesh overlay
            s.NewEntry("mesh1", 5, 8, 0x12, 0x503);   // and 0x502 is not there
            for (size_t i = 0; i < linked; ++i) s.linkedParts.push_back(&s.New<Thing>("linked" + N(int32_t(i))));
        });
    }
}

DIFF_TEST(VanityDialog_HasCosmetics, 0x6d724d)
{
    Stands stands;
    struct Offer {
        uint32_t type, subtype, bin;
    };
    const std::vector<std::vector<Offer>> catalogs = {
        {},
        {{4, 2, 1}},
        {{5, 2, 1}},
        {{1, 2, 1}},
        {{4, 3, 1}, {5, 3, 1}},
        {{4, 2, 9}, {5, 2, 9}},
        {{1, 2, 1}, {4, 3, 1}, {5, 7, 3}},
        {{3, 2, 1}, {6, 2, 1}, {0, 2, 1}},
    };
    const std::vector<std::pair<IdSet, IdSet>> wanted = {{{2}, {}}, {{2, 7}, {1}}, {{7}, {1, 3}}, {{}, {}}, {{}, {1}}};
    for (size_t c = 0; c < catalogs.size(); ++c) {
        for (size_t w = 0; w < wanted.size(); ++w) {
            Both(ctx, "catalog " + N(int32_t(c)) + " wanted " + N(int32_t(w)), [&](Scene &s) {
                s.TakeAll();
                if (w == 1) s.d->mCosmeticsBin = s.catalog.As<cIGZUnknown>();
                uint32_t instance = 0x500;
                for (const Offer &offer : catalogs[c])
                    s.items.push_back(&s.NewEntry("item" + Hex(instance), offer.type, offer.subtype, offer.bin, instance)),
                        ++instance;
                s.CallBool("HasCosmetics", kHasCosmetics, &wanted[w].first, &wanted[w].second);
            });
        }
    }
    Both(ctx, "an entry without the interface", [&](Scene &s) {
        s.TakeAll();
        EntryThing &broken = s.NewEntry("broken", 5, 2, 1, 0x500);
        broken.faces.clear();
        s.items = {&broken, &s.NewEntry("whole", 4, 2, 1, 0x501)};
        s.CallBool("HasCosmetics", kHasCosmetics, &wanted[0].first, &wanted[0].second);
    });
}

DIFF_TEST(VanityDialog_HasFamilyJewelry, 0x6d7557)
{
    Stands stands;
    const IdSet bins{0x32, 0x34};
    const auto has = [&](const std::string &what, std::function<void(Scene &)> prepare) {
        Both(ctx, what, [&](Scene &s) {
            s.TakeAll();
            prepare(s);
            s.CallBool("HasFamilyJewelry", kHasFamilyJewelry, &bins);
        });
    };
    has("nothing", [](Scene &) {});
    has("no person", [](Scene &s) { s.d->mPerson = nullptr; });
    has("no family", [](Scene &s) { s.hasFamily = false; });
    has("a family below zero", [](Scene &s) { s.personData[0x3d] = 0xfffe; });
    for (const uint32_t bin : {0x31u, 0x32u, 0x33u, 0x34u}) {
        for (const bool owned : {false, true}) {
            has("bin " + Hex(bin) + N(owned), [=](Scene &s) {
                s.items = {&s.NewEntry("first", 5, 8, 0x33, 0x500), &s.NewEntry("second", 5, 8, bin, 0x501),
                           &s.NewEntry("third", 5, 8, 0x50, 0x502)};
                s.ownedInstances = {0x500, 0x502};
                if (owned) s.ownedInstances.insert(0x501);
            });
        }
    }
    has("owned but not a mesh", [](Scene &s) {
        s.items = {&s.NewEntry("texture", 4, 8, 0x32, 0x500)};
        s.ownedInstances = {0x500};
    });
}

DIFF_TEST(VanityDialog_CategoryButtons, 0x5f05af)
{
    const auto categoryOf = ctx.Original<uint32_t(__stdcall *)(uint32_t)>(0x5f05af);
    const auto buttonOf = ctx.Original<uint32_t(__stdcall *)(uint32_t)>(0x6d6401);
    for (uint32_t button = 0x921bfd90; button < 0x921bfdc0; ++button) {
        ++ctx.cases;
        const uint32_t original = categoryOf(button), ours = Dialog::CategoryOfButton(button);
        if (original != ours) ctx.Fail("category of 0x%x: %u, ours %u", button, original, ours);
    }
    for (const uint32_t value : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 0xffffffffu, 0x80000000u}) {
        ++ctx.cases;
        if (buttonOf(value) != Dialog::ButtonOfCategory(value)) ctx.Fail("button of category %u", value);
        if (categoryOf(value) != Dialog::CategoryOfButton(value)) ctx.Fail("category of %u", value);
    }
}

DIFF_TEST(VanityDialog_Categories, 0x6d64b4)
{
    Stands stands;
    std::vector<uint32_t> buttons(std::begin(kCategoryButtons), std::end(kCategoryButtons));
    buttons.insert(buttons.end(), {uint32_t(Dialog::kButtonAllCategories), uint32_t(Dialog::kButtonOneCategory), 0x921bfda7u});
    for (const uint32_t button : buttons) {
        for (const bool allCategories : {false, true}) {
            for (const bool panels : {false, true}) {
                const auto prepare = [=](Scene &s) {
                    s.TakeAll();
                    if (panels) s.AddPanels();
                    else s.AddJewelryLists();
                    s.d->mCategory = 9;
                    s.d->mJewelryTab = 0x6603;
                    s.d->mAllCategories = allCategories;
                };
                const std::string what = Hex(button) + N(allCategories) + N(panels);
                Both(ctx, "select " + what, [&](Scene &s) {
                    prepare(s);
                    s.CallVoid("SelectCategory", kSelectCategory, button);
                });
                Both(ctx, "toggle " + what, [&](Scene &s) {
                    prepare(s);
                    s.CallVoid("ToggleAllCategories", kToggleAllCategories, button);
                });
            }
        }
    }
    // Which categories have clothes: none, one part of each at a time, all.
    for (const uint32_t category : {0u, 3u, 4u, 5u, 6u, 9u, 12u, 0x20u, 0x21u}) {
        for (const bool allCategories : {false, true}) {
            Both(ctx, "clothes " + Hex(category) + N(allCategories), [&](Scene &s) {
                s.TakeAll();
                s.AddPanels();
                s.d->mAllCategories = allCategories;
                s.d->mCategory = category & 0xf;
                s.d->mJewelryTab = 0x6601;
                for (uint32_t c = 0; c < 13; ++c) {
                    if (category == 0x21 || c == category)
                        for (const uint32_t parts : {8u, 0x1cu}) s.clothes.insert({parts, 1u << c});
                }
                if (category == 0x20) s.cells.Set(kCellCas, nullptr);
                s.CallVoid("UpdateCategoryButtons", kUpdateCategoryButtons);
            });
        }
    }
    Both(ctx, "no jewelry panel", [&](Scene &s) {
        s.TakeAll();
        s.CallVoid("UpdateCategoryButtons", kUpdateCategoryButtons);
    });
}

DIFF_TEST(VanityDialog_Jewelry, 0x6d6968)
{
    Stands stands;
    for (const uint32_t button : {0x65ffu, 0x6600u, 0x6601u, 0x6602u, 0x6603u, 0x6604u, 0x6605u, 0u}) {
        for (const bool allCategories : {false, true}) {
            Both(ctx, "jewelry " + Hex(button) + N(allCategories), [&](Scene &s) {
                s.TakeAll();
                s.AddPanels();
                s.d->mCategory = 6;
                s.d->mAllCategories = allCategories;
                s.hasFamily = !allCategories;
                s.CallVoid("ShowJewelry", kShowJewelry, button);
            });
        }
    }
    // The two layouts, with the other one's window or a list missing.
    for (const int missing : {0, 1, 2, 3, 4, 5}) {
        const auto prepare = [=](Scene &s) {
            s.TakeAll();
            s.AddPanels();
            const uint32_t overlays = vanity::cITSUICASComponentOverlays::kIid;
            if (missing == 1) s.window.parts.erase({kPairWindow, ::cIGZWin::kIid});
            if (missing == 2) s.window.parts.erase({kListWindow, ::cIGZWin::kIid});
            if (missing == 3) s.window.children[kPairWindow]->parts.erase({0x6ca52071, overlays});
            if (missing == 4) s.window.children[kPairWindow]->parts.erase({0x6ca52072, overlays});
            if (missing == 5) s.window.children[kListWindow]->parts.erase({0x6ca52070, overlays});
        };
        if (missing != 2) Both(ctx, "list, missing " + N(missing), [&](Scene &s) {
            prepare(s);
            s.CallVoid("ShowJewelryList", kShowJewelryList, IdList{8, 9}, IdList{1, 2, 3});
        });
        if (missing != 1) Both(ctx, "pair, missing " + N(missing), [&](Scene &s) {
            prepare(s);
            s.CallVoid("ShowJewelryPair", kShowJewelryPair, IdList{8}, IdList{1, 2}, IdList{});
        });
    }
}

// ---- Free functions and shared bodies -------------------------------------------------------------------------------

DIFF_TEST(VanityDialog_FreeFunctions, 0x54b0d0)
{
    Stands stands;
    const auto fixedHair = ctx.Original<bool(__cdecl *)(cITSPerson *)>(0x54b0d0);
    Scene s(ctx, 1, true);
    for (const uint32_t flags : {0u, 0x100u, 0x1u, 0xfeffu, 0xffffu, 0x8000u, 0x200u, 0x80u}) {
        ++ctx.cases;
        s.personData[0x54] = flags;
        if (fixedHair(s.person.As<cITSPerson>()) != HasFixedHair(s.person.As<cITSPerson>())) ctx.Fail("flags 0x%x", flags);
    }
    ++ctx.cases;
    if (fixedHair(nullptr) || HasFixedHair(nullptr)) ctx.Fail("no person");

    const auto selectButton = ctx.Original<void(__thiscall *)(const VanityTabSelector *, cIGZWinBtn *)>(0x6d5f18);
    ButtonThing &button = s.NewButton("button", 5);
    for (const uint32_t selected : {4u, 5u, 6u}) {
        const VanityTabSelector selector{selected};
        std::vector<std::string> logs[2];
        for (const int side : {0, 1}) {
            gLog.clear();
            if (side == 0) selectButton(&selector, button.As<cIGZWinBtn>());
            else A::SelectButton(&selector, nullptr, button.As<cIGZWinBtn>());
            logs[side] = gLog;
        }
        SameLogs(ctx, "select button " + Hex(selected), logs[0], logs[1]);
    }

    // The two out-of-line cRZAutoRefCount::operator=(T *): none, the same, another and none again.
    using Counted = cRZAutoRefCount<cIGZUnknown>;
    Counted &(Counted::*const assign)(cIGZUnknown *) = &Counted::operator=;
    for (const uint32_t rva : {0x4365a0u, 0x57ca80u}) {
        const auto original = ctx.Original<Counted *(__thiscall *)(Counted *, cIGZUnknown *)>(rva);
        std::vector<std::string> logs[2];
        gLogRefs = true;
        for (const int side : {0, 1}) {
            gLog.clear();
            Counted held;
            for (Thing *next : {static_cast<Thing *>(nullptr), &s.target, &s.target, &s.family, static_cast<Thing *>(nullptr)}) {
                cIGZUnknown *pointer = next == nullptr ? nullptr : next->As<cIGZUnknown>();
                Counted *result = side == 0 ? original(&held, pointer) : &(held.*assign)(pointer);
                Log("holds " + Tag(held.Get()) + (result == &held ? "" : " returns another"));
            }
            logs[side] = gLog;
        }
        gLogRefs = false;
        SameLogs(ctx, "assign " + Hex(rva), logs[0], logs[1]);
    }
    gLog.clear();
    s.Finish();
    gLog.clear();
}

} // namespace vanity_test
