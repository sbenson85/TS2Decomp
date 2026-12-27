#pragma once
// The world of the clothing dialogs' differential tests (lane 261222zzi): recording fakes for the services, windows, sim,
// outfits and skins that cTSWinProcClothingDialog, cTSWinProcClothingPurchaseDialog and their grids and thumbnails
// reach, the stand-ins for other classes' functions, and the runs that compare the two sides.
//
// Used by tests/ui_winproc_clothing_dialogs.cpp, tests/ui_winproc_clothing_shop.cpp, tests/ui_winproc_clothing_grid.cpp
// and tests/ui_clothing_skin_thumbnails.cpp.
// Each case runs four times (Both): the original's object (its constructor, its vtables) and ours, each entered through
// the vtable slot and through the function itself (the RVA; our hook's adapter). The calls an object makes on itself go
// where its vtable points, so a case for Show runs the whole class on each side.
//
// What the two sides must agree on: the answers, the calls that change something, the object's fields afterwards, the net
// count of every counted object, the service cells, and no heap block left over. Getters are not logged: neither their
// number nor their order is compared. AddRef and Release are compared as net counts. An answer that is less than a word
// wide has garbage above it, as a real callee's may.
//
// A fake's slot number, argument count and the text its arguments are logged as come from the interface's declaration
// (SlotOf, ArgText). A wrong declaration still shows: the original calls the real slot, which no fake then answers.

#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "ui_world_fx.h"
#include "vt_pairs.h"

#include "cas/cTSCASSystem.h"
#include "cas/cTSSimOutfitData.h"
#include "cas/cTSSkinBase.h"
#include "cas/cTSSkinCatalog.h"
#include "cas/cTSSkinEntry.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZLegacyControl.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWin.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZWinBtn.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZMessageServer.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSLotInfo.h"
#include "ifaces/cRZCursorManager.h"
#include "ifaces/cTSTreeStackElem.h"
#include "misc/HexParse.h"
#include "rz/MiscHelpersA.h"
#include "rz/StaticGetters.h"
#include "rz/TopCallersA.h"
#include "rz/cRZLanguageManager.h"
#include "rz/cRZLanguageUtility.h"
#include "rz/cRZMessage2Standard.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSPerson.h"
#include "ts/cTSSimulator.h"
#include "ts/cTSString.h"
#include "ui/ClothingDialogShared.h"
#include "ui/GZWinHelpers.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSWinProcBaseObjectDialog.h"
#include "ui/cTSWinSceneDBShape.h"
#include "ui/cTSWinSceneGraph.h"
#include "ui/cTSWinSimView.h"

#include <cstdarg>
#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace clothing_test {

using cc_test::cfx::Dispatch;
using cc_test::cfx::Fake;
using cc_test::cfx::gLog;
using cc_test::cfx::Hex;
using clothing::Key;
using clothing::KeyVector;
using nTSCASCore::cITSSimOutfitData;
using nTSCASCore::cITSSkinEntry;
using nTSCASCore::cITSSkinEntryBase;
using nTSCASCore::SkinKey;
using Win = ifaces::cIGZWin;

// ---- Small helpers --------------------------------------------------------------------------------------------------

inline uint32_t U(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }
inline void Out(uint32_t address, const void *value) { std::memcpy(reinterpret_cast<void *>(address), &value, 4); }
inline std::string N(int64_t v) { return std::to_string(v); }

inline void Log(const std::string &line)
{
    difftest::NotCounted notCounted;
    gLog.push_back(line);
}

struct Words4 {
    uint32_t w[4];
};
inline std::string KeyText(const void *key)
{
    if (key == nullptr) return "null";
    Words4 k;
    std::memcpy(&k, key, 16);
    return Hex(k.w[0]) + "/" + Hex(k.w[1]) + "/" + Hex(k.w[2]) + "/" + Hex(k.w[3]);
}
inline std::string KeysText(const KeyVector *keys)
{
    if (keys == nullptr) return "null";
    std::string text = "{";
    for (const Key &key : *keys) text += KeyText(&key) + " ";
    return text + "}";
}
// The skins of the tests: the instance names one. The resource falls as the instance rises, so a set ordered by the wrong
// one of the two hands its keys out the other way round.
inline Key SkinKeyOf(uint32_t instance) { return Key{0xebcf3e27, 0x5, instance, 0x100 - instance}; }

std::string Tag(const void *p);

// The slot of a pure virtual, and the stack words of its arguments.
template <class M> int SlotOf(M member)
{
    void *code;
    std::memcpy(&code, &member, sizeof code);
    uint32_t offset;
    if (!shape::VcallThunkOffset(code, &offset)) std::abort();
    return static_cast<int>(offset / 4);
}

// shape::Words, with a reference as the pointer it is passed as (sizeof gives the size of what it refers to).
template <class... A> constexpr unsigned StackWords()
{
    return shape::Words<std::conditional_t<std::is_reference_v<A>, void *, A>...>();
}

// The next argument as text: what the callee may read of it (a bool's low byte, the string or key behind a pointer).
template <class A> std::string ArgText(const uint32_t *&word)
{
    using T = std::remove_cv_t<std::remove_pointer_t<std::remove_reference_t<A>>>;
    const uint32_t value = *word++;
    if constexpr (sizeof(A) == 8 && std::is_integral_v<A>) {
        return Hex(*word++) + ":" + Hex(value);
    } else if constexpr (std::is_pointer_v<A> || std::is_reference_v<A>) {
        const void *p = reinterpret_cast<const void *>(value);
        if constexpr (std::is_same_v<T, Key> || std::is_same_v<T, SkinKey>) return KeyText(p);
        else if constexpr (std::is_same_v<T, KeyVector>) return KeysText(static_cast<const KeyVector *>(p));
        else if constexpr (std::is_same_v<T, char>) return p ? static_cast<const char *>(p) : "null";
        else if constexpr (std::is_same_v<T, cIGZString>)
            return p ? "\"" + std::string(static_cast<const cIGZString *>(p)->ToChar()) + "\"" : "null";
        else if constexpr (std::is_same_v<T, float>) return KeyText(p); // a rotation: four words
        else return Tag(p);
    } else if constexpr (sizeof(A) < 4) {
        return Hex(value & (sizeof(A) == 1 ? 0xffu : 0xffffu));
    } else {
        return Hex(value);
    }
}
template <class... A> std::string ArgsText(const uint32_t *words)
{
    std::string text;
    ((text += (text.empty() ? "" : ",") + ArgText<A>(words)), ...);
    return text;
}

// An answer of type R in eax, with garbage in what R does not cover.
template <class R> uint32_t Answered(uint32_t value)
{
    if constexpr (std::is_same_v<R, bool>) return 0x7e57ab00u | (value != 0 ? 1u : 0u);
    else if constexpr (std::is_void_v<R>) return 0x7e57ab00u;
    else if constexpr (sizeof(R) == 1) return 0x7e57ab00u | (value & 0xff);
    else if constexpr (sizeof(R) == 2) return 0x7e570000u | (value & 0xffff);
    else return value;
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

// What a fake allocates is not the class's: neither on the heap nor from the allocator service.
extern int gFakeDepth;
struct InFake {
    difftest::NotCounted notCounted;
    InFake() { ++gFakeDepth; }
    ~InFake() { --gFakeDepth; }
};

// Blocks of the allocator service taken outside the fakes since the last ForgetServiceBlocks and not given back.
long ServiceBlocks();
void ForgetServiceBlocks();

// ---- The fakes ------------------------------------------------------------------------------------------------------

// A counted fake: the net count, and the interfaces it answers QueryInterface with.
struct Thing : Fake {
    using Body = std::function<uint32_t(const uint32_t *)>;

    int net = 0;
    std::map<uint32_t, Thing *> faces;

    explicit Thing(const std::string &name) : Fake(name.c_str())
    {
        Do(0, 2, [this](const uint32_t *a) {
            const auto it = faces.find(a[0]);
            if (it == faces.end()) return Answered<bool>(0);
            it->second->HandOut(a[1]);
            return Answered<bool>(1);
        });
        Do(1, 0, [this](const uint32_t *) { return ++net, 2u; });
        Do(2, 0, [this](const uint32_t *) { return --net, 1u; });
    }
    Thing(const Thing &) = delete;
    Thing &operator=(const Thing &) = delete;

    void Do(int slot, int arity, Body body)
    {
        if (arity > 5) std::abort(); // Wide
        On(slot, arity, [body = std::move(body)](void *, const uint32_t *args) {
            const InFake inFake;
            return body(args);
        });
    }
    // A method that is asked something: not logged.
    template <class R, class C, class... A, class F> void Get(R (C::*method)(A...), F value)
    {
        Do(SlotOf(method), StackWords<A...>(), [value](const uint32_t *a) {
            if constexpr (std::is_invocable_v<F, const uint32_t *>) return Answered<R>(value(a));
            else return Answered<R>(static_cast<uint32_t>(value()));
        });
    }
    // One that answers a key through a hidden pointer.
    template <class C, class... A, class F> void GetKey(Key (C::*method)(A...), F value)
    {
        Do(SlotOf(method), 1, [value](const uint32_t *a) {
            const Key key = value();
            std::memcpy(reinterpret_cast<void *>(a[0]), &key, 16);
            return a[0];
        });
    }
    // A method that does something: logged with its arguments, then `then` (or the answer).
    template <class R, class C, class... A> void Spy(R (C::*method)(A...), const char *name, Body then)
    {
        Do(SlotOf(method), StackWords<A...>(), Said<R, A...>(name, std::move(then)));
    }
    template <class R, class C, class... A> void Spy(R (C::*method)(A...), const char *name, uint32_t answer = 1)
    {
        Spy(method, name, [answer](const uint32_t *) { return answer; });
    }
    template <int Slot, class R, class C, class... A> void SpyWide(R (C::*method)(A...), const char *name, Body then)
    {
        if (SlotOf(method) != Slot) std::abort();
        Do(Slot, 0, Said<R, A...>(name, std::move(then)));
        obj.table[Slot] = reinterpret_cast<void *>(&Wide<Slot, std::make_index_sequence<StackWords<A...>()>>::Call);
    }
    void HandOut(uint32_t address)
    {
        ++net;
        Out(address, get());
    }
    template <class T> T *As() { return static_cast<T *>(get()); }

private:
    template <class R, class... A> Body Said(const char *name, Body then)
    {
        return [this, name, then = std::move(then)](const uint32_t *a) {
            Log(obj.label + "." + name + "(" + ArgsText<A...>(a) + ")");
            return Answered<R>(then(a));
        };
    }
};

// fakes: ifaces::cIGZWin
struct WindowThing : Thing {
    using Parts = std::map<std::pair<uint32_t, uint32_t>, Thing *>;

    uint32_t id;
    int32_t left = 11, top = 23, width = 301, height = 200;
    int32_t screen[4] = {};
    WindowThing *parent = nullptr;
    cRZString caption;
    std::vector<WindowThing *> inside;
    std::map<uint32_t, WindowThing *> children; // GetChildWindowFromIDRecursive
    Parts parts, directParts;                   // GetChildInterfaceRecursive, GetChildInterface: (id, iid)

    WindowThing(const std::string &name, uint32_t windowId) : Thing(name), id(windowId)
    {
        faces[::cIGZWin::kIid] = this;
        Spy(&Win::Teardown, "Teardown");
        Get(&Win::GetParent, [this] { return parent ? U(parent->get()) : 0u; });
        Spy(&Win::RemoveChild, "RemoveChild");
        Spy(&Win::DestroyWindow, "DestroyWindow");
        Do(SlotOf(&Win::VisitChildren), 3, [this](const uint32_t *a) {
            Log(obj.label + ".VisitChildren(" + Hex(a[0]) + "," + Tag(reinterpret_cast<void *>(a[2])) + ")");
            const auto visit =
                reinterpret_cast<bool(__cdecl *)(void *, uint32_t, void *, void *)>(static_cast<uintptr_t>(a[1]));
            for (WindowThing *child : inside) visit(get(), child->id, child->get(), reinterpret_cast<void *>(a[2]));
            return Answered<bool>(1);
        });
        Get(&Win::GetChildWindowFromIDRecursive, [this](const uint32_t *a) {
            const auto it = children.find(a[0]);
            return it == children.end() ? 0u : U(it->second->get());
        });
        Get(&Win::GetChildInterface, [this](const uint32_t *a) { return Part(directParts, a); });
        Get(&Win::GetChildInterfaceRecursive, [this](const uint32_t *a) { return Part(parts, a); });
        Get(&Win::GetWidth, [this] { return width; });
        Get(&Win::GetHeight, [this] { return height; });
        Get(&Win::GetLeft, [this] { return left; });
        Get(&Win::GetTop, [this] { return top; });
        Get(&Win::GetRight, [this] { return left + width; });
        Get(&Win::GetBottom, [this] { return top + height; });
        Get(&Win::GetScreenAreaPtr, [this] {
            const int32_t area[] = {left, top, left + width, top + height};
            std::memcpy(screen, area, sizeof screen);
            return U(screen);
        });
        Spy(&Win::SetAreaRect, "SetAreaRect");
        Spy(&Win::MoveTo, "MoveTo");
        Spy(&Win::MoveBy, "MoveBy");
        Spy(&Win::SetWidth, "SetWidth", [this](const uint32_t *a) { return uint32_t(width = int32_t(a[0])); });
        Spy(&Win::SetHeight, "SetHeight", [this](const uint32_t *a) { return uint32_t(height = int32_t(a[0])); });
        Get(&Win::GetID, [this] { return id; });
        Spy(&Win::SetID, "SetID", [this](const uint32_t *a) { return id = a[0]; });
        Do(SlotOf(&Win::SetFlag), 2, [this](const uint32_t *a) {
            Log(obj.label + ".SetFlag(" + Hex(a[0]) + "," + Hex(a[1] & 0xff) + ")"); // a bool's word
            return 1u;
        });
        Spy(&Win::SetVisible, "SetVisible");
        Spy(&Win::Hide, "Hide");
        Get(&Win::GetCaption, [this] { return U(static_cast<cIGZString *>(&caption)); });
        Do(SlotOf(&Win::SetCaption), 1, [this](const uint32_t *a) {
            Log(obj.label + ".SetCaption(" + reinterpret_cast<const cIGZString *>(a[0])->ToChar() + ")");
            return Answered<bool>(1);
        });
        Do(SlotOf(&Win::SetUserData), 1, [this](const uint32_t *a) {
            Log(obj.label + ".SetUserData(" + Tag(reinterpret_cast<void *>(a[0])) + ")");
            return 1u;
        });
        Spy(&Win::SetNeedsRedraw, "SetNeedsRedraw");
    }
    static uint32_t Part(const Parts &from, const uint32_t *a)
    {
        const auto it = from.find({a[0], a[1]});
        if (it == from.end()) return 0;
        it->second->HandOut(a[2]);
        return 1;
    }
};

// fakes: cIGZWinBtn
struct ButtonThing : Thing {
    WindowThing window;
    bool on = false;
    ButtonThing(const std::string &name, uint32_t id) : Thing(name), window(name + ".win", id)
    {
        faces[cIGZWinBtn::kIID] = this;
        Get(&cIGZWinBtn::GetWindow, [this] { return U(window.get()); });
        Get(&cIGZWinBtn::IsOn, [this] { return on; });
        Spy(&cIGZWinBtn::SetOn, "SetOn", [this](const uint32_t *) { return on = true, 1u; });
        Spy(&cIGZWinBtn::SetOff, "SetOff", [this](const uint32_t *) { return on = false, 1u; });
        Spy(&cIGZWinBtn::SetTooltip, "SetTooltip");
    }
};

// fakes: cIGZWinBitmap
struct BitmapThing : Thing {
    WindowThing window;
    Thing *image = nullptr;
    BitmapThing(const std::string &name, uint32_t id) : Thing(name), window(name + ".win", id)
    {
        faces[cIGZWinBitmap::kIID] = this;
        Get(&cIGZWinBitmap::GetWindow, [this] { return U(window.get()); });
        Spy(&cIGZWinBitmap::SetImage, "SetImage");
        Get(&cIGZWinBitmap::GetImage, [this](const uint32_t *a) {
            if (image == nullptr) return 0u;
            image->HandOut(a[1]);
            return 1u;
        });
    }
};

// fakes: nTSCASCore::cITSSimOutfitData
struct OutfitThing : Thing {
    Key skinTone{5, 6, 7, 8}, hairTone{9, 10, 11, 12};
    uint32_t ages = 8, genders = 2, species = 1;
    bool flag19 = true, available = true;
    std::map<std::pair<uint32_t, uint32_t>, KeyVector> keys; // of (part, category)

    explicit OutfitThing(const std::string &name) : Thing(name)
    {
        using O = cITSSimOutfitData;
        Get(&O::WearsOverrides, [this] { return flag19; });
        Get(&O::GetAges, [this] { return ages; });
        Get(&O::GetGenders, [this] { return genders; });
        Get(&O::GetSpecies, [this] { return species; });
        Get(&O::GetSkinTone, [this] { return U(&skinTone); });
        Get(&O::GetHairTone, [this] { return U(&hairTone); });
        Get(&O::FindPartKeys, [this](const uint32_t *a) {
            const auto it = keys.find({a[0], a[1]});
            return it == keys.end() ? 0u : U(&it->second);
        });
        Get(&O::ArePartsAvailable, [this] { return available; });
        Get(&O::HasPartKeys, [this](const uint32_t *a) {
            if ((a[2] & 0xff) != 0) Log(obj.label + ".HasPartKeys(overrides)");
            const auto it = keys.find({a[0], a[1]});
            return uint32_t(it != keys.end() && !it->second.empty());
        });
        Spy(&O::SetAges, "SetAges", [this](const uint32_t *a) { return ages = a[0]; });
        Spy(&O::SetGenders, "SetGenders", [this](const uint32_t *a) { return genders = a[0]; });
        Spy(&O::SetSpecies, "SetSpecies", [this](const uint32_t *a) { return species = a[0]; });
        Do(55, 1, [this](const uint32_t *a) { // SetSkinTone
            Log(obj.label + ".SetSkinTone(" + KeyText(reinterpret_cast<void *>(a[0])) + ")");
            return 1u;
        });
        Spy(&O::SetHairTone, "SetHairTone");
        Spy(&O::SetWearOverrides, "SetWearOverrides");
        Spy(&O::SetFitness, "Slot67");
        Spy(&O::SetValidParts, "SetValidParts");
        Spy(&O::AddPartKey, "AddPartKey", [this](const uint32_t *a) {
            keys[{a[0], a[1]}].push_back(*reinterpret_cast<const Key *>(a[2]));
            return 1u;
        });
        Spy(&O::SetPartKey, "SetPartKey");
        Spy(&O::ClearPartKeys, "ClearPartKeys", [this](const uint32_t *a) {
            keys.erase({a[0], a[1]});
            return 1u;
        });
        Spy(&O::ClearAllPartKeys, "ClearAllPartKeys");
        Spy(&O::SelectDefaultSkeleton, "SelectDefaultSkeleton");
        Do(90, 5, [this](const uint32_t *a) { // the skins attached to a model
            Log(obj.label + ".AttachParts(" + Tag(reinterpret_cast<void *>(a[0])) + "," + Hex(a[1]) + "," + Hex(a[2]) + "," +
                Hex(a[3] & 0xff) + "," + Hex(a[4] & 0xff) + ")");
            return 1u;
        });
        Spy(&O::SelectSkinToneParts, "Slot96");
        Spy(&O::SetPartValues, "SetPartValues");
        Spy(&O::CopyFrom, "CopyFrom");
    }
    void Put(uint32_t part, uint32_t category, std::initializer_list<uint32_t> instances)
    {
        const InFake inFake;
        KeyVector &list = keys[{part, category}];
        for (const uint32_t instance : instances) list.push_back(SkinKeyOf(instance));
    }
};

// A skin of the catalog. fakes: nTSCASCore::cITSSkinEntryBase, nTSCASCore::cITSSkinEntry
struct SkinThing : Thing {
    Key key, skinTone{}, hairTone{};
    uint32_t parts, ages = 0x7f, genders = 3, species = 1, flags = 0;
    uint16_t categories = 0, product = 1;
    Thing skin;

    SkinThing(uint32_t instance, uint32_t skinParts)
        : Thing("entry" + N(instance)), key(SkinKeyOf(instance)), parts(skinParts), skin("skin" + N(instance))
    {
        GetKey(&cITSSkinEntryBase::GetKey, [this] { return key; });
        Get(&cITSSkinEntryBase::GetProduct, [this] { return product; });
        Get(&cITSSkinEntryBase::GetAge, [this] { return ages; });
        Get(&cITSSkinEntryBase::GetGender, [this] { return genders; });
        Get(&cITSSkinEntryBase::GetSpecies, [this] { return species; });
        Get(&cITSSkinEntryBase::GetParts, [this] { return parts; });
        Get(&cITSSkinEntryBase::GetFlags, [this] { return flags; });
        skin.Get(&cITSSkinEntry::GetSkinEntryBase, [this] { return U(get()); });
        skin.Get(&cITSSkinEntry::GetSkinTone, [this] { return U(&skinTone); });
        skin.Get(&cITSSkinEntry::GetHairTone, [this] { return U(&hairTone); });
        skin.Get(&cITSSkinEntry::GetCategory, [this] { return categories; });
        faces[1] = this;
        faces[cITSSkinEntry::kInterfaceId] = &skin;
        skin.faces[cITSSkinEntry::kInterfaceId] = &skin;
    }
};

// A sim fragment of the family's collection. fakes: clothing::cIOwnedClothes
struct ClothesThing : Thing {
    Key key;
    ClothesThing(const std::string &name, uint32_t instance, bool isClothes) : Thing(name), key(SkinKeyOf(instance))
    {
        Get(&clothing::cIOwnedClothes::GetSkinKey, [this] { return U(&key); });
        if (isClothes) faces[clothing::cIOwnedClothes::kIid] = this;
    }
};

// fakes: cITSInventoryToken
struct TokenThing : Thing {
    uint32_t guid = 0;
    std::vector<int16_t> properties;
    explicit TokenThing(const std::string &name) : Thing(name)
    {
        using T = cITSInventoryToken;
        Get(&T::GetGuid, [this] { return guid; });
        Spy(&T::SetGuid, "SetGuid", [this](const uint32_t *a) { return guid = a[0]; });
        Spy(&T::SetFlags, "SetFlags");
        Get(&T::GetPropertyCount, [this] { return uint32_t(properties.size()); });
        Get(&T::GetProperty, [this](const uint32_t *a) {
            const uint16_t index = static_cast<uint16_t>(a[0]);
            return index < properties.size() ? uint32_t(uint16_t(properties[index])) : 0u;
        });
        Spy(&T::AddProperty, "AddProperty", [this](const uint32_t *a) {
            properties.push_back(static_cast<int16_t>(a[0]));
            return 1u;
        });
        Spy(&T::SetProperty, "SetProperty", [this](const uint32_t *a) {
            const uint16_t index = static_cast<uint16_t>(a[0]);
            if (index >= properties.size()) properties.resize(index + 1u);
            properties[index] = static_cast<int16_t>(a[1]);
            return 1u;
        });
    }
};

// The person's model component (cIPersonModelView of cTSWinProcClothingPurchaseDialog.size.cpp): cIGZUnknown is a virtual
// base, so it is a real class here.
template <int Slot> class ModelSlots : public ModelSlots<Slot - 1> {
public:
    virtual void Unused(std::integral_constant<int, Slot>) { std::abort(); }
};
template <> class ModelSlots<-1> : public virtual cIGZUnknown {};
class Model final : public ModelSlots<15> {
public:
    int net = 0;
    void *outfit = nullptr;
    virtual void *GetOutfit() { return outfit; } // slot 16
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++net, 2; }
    uint32_t Release() override { return --net, 1; }
};

// ---- The world ------------------------------------------------------------------------------------------------------

constexpr uint32_t kCellFramework = 0x10c9378, kCellGlobals = 0x10cc288, kCellToolbar = 0x10cc28c,
                   kCellUIServices = 0x10cc2a0, kCellLanguages = 0x10cc2dc, kCellWinMgr = 0x10cc2e4,
                   kCellSecondWinMgr = 0x10f51ac, // the grid's
                   kCellCas = 0x10cc8ec, kCellMessages = 0x10f519c, kCellPersist = 0x10faf6c, kCellCatalog = 0x10faf74;

constexpr uint32_t kCommandButton = 0x287259f6;

struct World;
extern World *gWorld;

struct World {
    difftest::Context &ctx;
    const int side; // 0 the original, 1 ours
    const bool direct;
    uiworld::Cells cells;
    std::map<const void *, std::string> names;
    std::vector<Thing *> all;
    std::vector<std::unique_ptr<Thing>> owned;
    long blocks = 0; // heap blocks the class took and did not give back

    // Services. fakes: cIGZFrameWork, cIGZWinMgr, cIGZCursorManager, cITSGlobals, GscObjectTable, cITSMainToolbar,
    // cITSCASSystem, cITSPersistSystem, cITSSkinCatalog, cIGZCOM, cIGZMessageServer, cIGZLanguageManager,
    // cIGZLanguageUtility, cITSSimulator, cIUIBridge
    Thing framework{"framework"}, winMgr{"winMgr"}, cursors{"cursors"}, globals{"globals"}, objects{"objects"},
        toolbar{"toolbar"}, cas{"cas"}, persist{"persist"}, catalog{"catalog"}, com{"com"}, messages{"messages"},
        languages{"languages"}, language{"language"}, simulator{"simulator"}, bridge{"bridge"};
    // The window and its script. fakes: cIGZScriptableControlSet, cIGZWinProcHost
    WindowThing mainWindow{"mainWindow", 0}, window{"window", 0x99}, oldParent{"oldParent", 0};
    Thing controls{"controls"}, host{"host"};
    bool scriptLoads = true, scriptHasSet = true, scriptHasWindow = true, hostAnswer = true, cellLoads = true;
    int cellCount = 0;
    // The sim, and what the primitive hands the dialog. fakes: cITSPerson, cITSObject, cITSObjectSelector,
    // cITSObjectFileRef, cITSObjectHandle, cTSTreeStackElem, cITSFamilyManager, cITSFamily
    Thing person{"person"}, simObject{"simObject"}, info{"info"}, fileRef{"fileRef"}, handle{"handle"}, target{"target"},
        boundObject{"boundObject"}, families{"families"}, family{"family"};
    int16_t arguments[2] = {0, 25};
    std::vector<int16_t> locals; // of the handle's stack frame
    bool hasLanguage = true, hasFamilies = true, hasFamily = true, hasModel = true, hasInfo = true, hasObjects = true,
         hasMainWindow = true, hasBridgePerson = true, hasSimulator = true, objectFound = true;
    uint32_t bodyKind = 1, ageFlag = 8, genderFlag = 1;
    int32_t funds = 1000;
    Model model;
    std::vector<ClothesThing *> clothes; // the family owns
    std::map<std::pair<uint32_t, uint32_t>, int32_t> combinations; // of (age, gender), with the clothes in the cart
    // The lot. fakes: cITSGameStateController, cITSLotInfo, cITSNeighborhood, cITSInventory
    Thing gameState{"gameState"}, lot{"lot"}, neighborhood{"neighborhood"}, inventory{"inventory"};
    bool hasGameState = true, hasInventory = true;
    std::vector<void *> tokens;
    uint16_t simRow = 0x123;
    // The view. fakes: cITSWinSimView, cITSWinSceneDBShape, cICompositionTreeNode
    Thing simView{"simView"}, shape{"shape"}, treeNode{"treeNode"};
    bool hasTreeNode = true;
    // The outfit in the resources, and the skins there and in the catalog by the key's instance.
    OutfitThing outfit{"outfit"};
    bool outfitLoads = true;
    std::map<uint32_t, SkinThing *> skins;
    std::vector<SkinThing *> offered; // what QueryFragments finds; null for a fragment without a skin
    SkinThing *fittingHair = nullptr;  // what FindSkinPart finds
    std::set<uint32_t> agesInStock{1, 2, 8, 0x40};
    std::map<uint32_t, std::vector<Thing *>> products; // what GetClassObject makes, by class id
    uint32_t dialogAnswer = 0;

    World(difftest::Context &context, int whichSide, bool directRoute)
        : ctx(context), side(whichSide), direct(directRoute), cells(context)
    {
        gWorld = this;
        const InFake inFake;
        ForgetServiceBlocks();
        for (Thing *t : {&framework, &winMgr, &cursors, &globals, &objects, &toolbar, &cas, &persist, &catalog, &com,
                         &messages, &languages, &language, &simulator, &bridge, static_cast<Thing *>(&mainWindow),
                         static_cast<Thing *>(&window), static_cast<Thing *>(&oldParent), &controls, &host, &person,
                         &simObject, &info, &fileRef, &handle, &target, &boundObject, &families, &family, &gameState, &lot,
                         &neighborhood, &inventory, &simView, &shape, &treeNode, static_cast<Thing *>(&outfit)}) {
            Know(*t);
        }
        SetServices();
        SetWindow();
        SetSim();
        SetLot();
        SetSkins();
        cells.Set(kCellFramework, framework.get());
        cells.Set(kCellGlobals, globals.get());
        cells.Set(kCellToolbar, toolbar.get());
        cells.Set(kCellWinMgr, winMgr.get());
        cells.Set(kCellSecondWinMgr, winMgr.get());
        cells.Set(kCellCas, cas.get());
        cells.Set(kCellPersist, persist.get());
        cells.Set(kCellCatalog, catalog.get());
        cells.Set(kCellMessages, messages.get());
        cells.Set(kCellLanguages, languages.get());
    }
    virtual ~World() { gWorld = nullptr; }

    virtual std::string AtModal() { return ""; } // the object's fields while its dialog runs

    void Know(Thing &thing)
    {
        names[thing.get()] = thing.obj.label;
        all.push_back(&thing);
    }
    template <class T, class... Args> T &New(Args &&...args)
    {
        difftest::NotCounted notCounted;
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
        parent.directParts[{id, ::cIGZWin::kIid}] = &made;
        parent.inside.push_back(&made);
        made.parent = &parent;
        return made;
    }
    ButtonThing &NewButton(const std::string &name, uint32_t id, WindowThing &parent)
    {
        ButtonThing &made = New<ButtonThing>(name, id);
        Know(made.window);
        parent.directParts[{id, cIGZWinBtn::kIID}] = &made;
        return made;
    }
    BitmapThing &NewBitmap(const std::string &name, uint32_t id, WindowThing &parent)
    {
        BitmapThing &made = New<BitmapThing>(name, id);
        Know(made.window);
        parent.directParts[{id, cIGZWinBitmap::kIID}] = &made;
        return made;
    }
    SkinThing &NewSkin(uint32_t instance, uint32_t parts)
    {
        SkinThing &made = New<SkinThing>(instance, parts);
        Know(made.skin);
        skins[instance] = &made;
        return made;
    }
    ClothesThing &Own(uint32_t instance, bool isClothes = true)
    {
        ClothesThing &made = New<ClothesThing>("owned" + N(instance), instance, isClothes);
        clothes.push_back(&made);
        return made;
    }
    TokenThing &NewToken(const std::string &name, uint32_t guid, std::vector<int16_t> properties)
    {
        TokenThing &made = New<TokenThing>(name);
        made.guid = guid;
        made.properties = std::move(properties);
        return made;
    }
    cIGZWinProc *cellProcedure = nullptr; // whose cell is being made
    // A cell's window, handed to its procedure as the script does. `button` is its button.
    virtual WindowThing &NewCell(WindowThing *parent)
    {
        WindowThing &cell = New<WindowThing>("cell" + N(cellCount++), 0x7000);
        cell.width = 40;
        cell.height = 31;
        cell.parent = parent;
        NewButton(cell.obj.label + ".button", 5, cell);
        return cell;
    }

    // `hostThing` hosts procedures for `hosted`, which tells a new one that it is there. Not a fake's body: what the class
    // allocates then is counted.
    static void HostWindow(Thing &hostThing, WindowThing &hosted, const bool *answer = nullptr)
    {
        hostThing.On(SlotOf(&cIGZWinProcHost::SetWinProc), 1, [&hostThing, &hosted, answer](void *, const uint32_t *a) {
            Log(hostThing.obj.label + ".SetWinProc(" + Tag(reinterpret_cast<void *>(a[0])) + ")");
            WindowMessage message{};
            cc_test::CallSlot<bool>(reinterpret_cast<void *>(a[0]), 6, hosted.get(), &message);
            return Answered<bool>(answer == nullptr || *answer);
        });
    }

    void SetServices();
    void SetWindow();
    void SetSim();
    void SetLot();
    void SetSkins();

    std::string CountsText() const
    {
        std::string counts;
        for (const Thing *thing : all)
            if (thing->net != 0) counts += thing->obj.label + ":" + N(thing->net) + " ";
        return counts + "model:" + N(model.net);
    }
    std::string CellsText()
    {
        std::string text;
        for (const uint32_t cell : {kCellToolbar, kCellLanguages, kCellWinMgr, kCellCas, kCellPersist, kCellCatalog,
                                    kCellMessages})
            text += Tag(*ctx.image.At<void *>(cell)) + " ";
        return text;
    }
};

inline WindowThing *WindowAt(const void *p) // the window of a fake's address
{
    for (Thing *thing : gWorld->all)
        if (thing->get() == p) return static_cast<WindowThing *>(thing);
    return nullptr;
}

template <class Fn> const void *Code(Fn fn) { return reinterpret_cast<const void *>(fn); }

// An entry of a class: its RVA, where it sits (the face's offset, the slot; -1 for a function that is not virtual) and
// the function our hook jumps to.
struct Entry {
    uint32_t rva;
    int face;
    int slot;
    const void *ours;
};

// A world with an object of T in it, made by the side's constructor in memory filled with garbage.
template <class T> struct Scene : World {
    void *object = nullptr;
    T *d = nullptr; // `object`, for its fields (one layout on both sides)
    Entry destroy;

    Scene(difftest::Context &context, int whichSide, bool directRoute, const Entry &constructor, const Entry &destructor)
        : World(context, whichSide, directRoute), destroy(destructor)
    {
        using Fn = void *(__thiscall *)(void *);
        void *memory = ::operator new(T::kSize);
        std::memset(memory, 0xa7, T::kSize);
        const Fn construct = side == 0 ? ctx.Original<Fn>(constructor.rva)
                                       : reinterpret_cast<Fn>(const_cast<void *>(constructor.ours));
        difftest::AllocationCounter counter;
        object = construct(memory);
        blocks += long(counter.Blocks());
        d = static_cast<T *>(object);
        names[object] = "self";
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
    // Runs something that allocates for the object.
    template <class Body> void Counted(Body body)
    {
        difftest::AllocationCounter counter;
        body();
        blocks += long(counter.Blocks());
    }

    virtual std::string Fields() = 0;
    void Dump(const char *when)
    {
        Log(std::string(when) + ": refs=" + N(int32_t(vtpair::WordAt(object, 4))) + " " + Fields());
        Log(std::string(when) + ": counts " + CountsText());
        Log(std::string(when) + ": cells " + CellsText());
    }
    // The fields and counts, then the deleting destructor (flag 1), the counts again and the heap.
    void Finish()
    {
        Dump("end");
        names.erase(object);
        Call<void *>(destroy, 1u);
        ++blocks; // the object's own block, which the test allocated outside the counter
        object = nullptr;
        Log("destroyed: counts " + CountsText() + " blocks " + N(blocks) + "/" + N(ServiceBlocks()));
    }
};

// ---- Stand-ins and runs (tests/ui_clothing_dialogs_fx.cpp) -----------------------------------------------------------


extern std::map<std::string, float> gFloats;      // what the script's property window holds
extern std::map<std::string, uint32_t> gNumbers;

struct Stands {
    struct Patches;
    svcfx::AllocatorScope allocator;
    std::unique_ptr<Patches> patches;
    Stands();
    ~Stands();
};

void SameLogs(difftest::Context &ctx, const std::string &what, const std::vector<std::string> &original,
              const std::vector<std::string> &ours);

template <class S, class Body> void Both(difftest::Context &ctx, const std::string &what, Body body)
{
    for (const bool direct : {false, true}) {
        std::vector<std::string> logs[2];
        for (const int side : {0, 1}) {
            gLog.clear();
            S scene(ctx, side, direct);
            body(scene);
            scene.Finish();
            logs[side] = gLog;
        }
        gLog.clear();
        SameLogs(ctx, what + (direct ? " (direct)" : " (slot)"), logs[0], logs[1]);
        // The blocks are compared by the logs; ours must also be none.
        if (logs[1].empty() || logs[1].back().find("blocks 0/0") == std::string::npos)
            ctx.Fail("%s: ours leaks: %s", what.c_str(), logs[1].empty() ? "" : logs[1].back().c_str());
    }
}

// Destroys what `fill` made of a scene with the destructor (0) or the deleting one with flags 0 and 1 (1, 2), of the side
// that built the object and of the other.
template <class S, class T, class Fill>
void DestroyedByEither(difftest::Context &ctx, uint32_t destructorRva, const uint8_t *destructor, const Entry &deleting,
                       Fill fill)
{
    for (const int how : {0, 1, 2}) {
        std::vector<std::string> logs[4];
        for (int combination = 0; combination < 4; ++combination) {
            gLog.clear();
            S s(ctx, combination & 1, true);
            fill(s);
            const bool byOriginal = (combination & 2) == 0;
            void *object = s.object;
            if (how == 0) {
                using Fn = void(__thiscall *)(void *);
                (byOriginal ? ctx.Original<Fn>(destructorRva) : reinterpret_cast<Fn>(const_cast<uint8_t *>(destructor)))(object);
            } else {
                using Fn = void *(__thiscall *)(void *, uint32_t);
                const Fn run = byOriginal ? ctx.Original<Fn>(deleting.rva)
                                          : reinterpret_cast<Fn>(const_cast<void *>(deleting.ours));
                Log(run(object, how == 1 ? 0u : 1u) == object ? "returns this" : "returns something else");
            }
            if (how != 2) ::operator delete(object);
            Log("counts " + s.CountsText());
            logs[combination] = gLog;
        }
        gLog.clear();
        for (int combination = 1; combination < 4; ++combination)
            SameLogs(ctx, "destroyed " + N(how) + "/" + N(combination), logs[0], logs[combination]);
    }
}

inline WindowMessage Message(uint32_t id, uint32_t param1 = 0, uint32_t param2 = 0, uint32_t param3 = 0)
{
    WindowMessage message{};
    message.id = id;
    message.param1 = param1;
    message.param2 = param2;
    message.param3 = param3;
    return message;
}

template <class T> std::string RefText(const cRZAutoRefCount<T> &ref) { return Tag(ref.Get()); }

} // namespace clothing_test
