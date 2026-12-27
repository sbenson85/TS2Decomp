#pragma once
// What the pet dialogs (lane 261226o) reach beyond the world of tests/ui_clothing_dialogs_fx.h: the neighbours, their
// definitions and what they have learned, the UI's thumbnail service with the images it draws, the list boxes, and the
// stand-ins for the picture functions. Used by tests/ui_winproc_pet_*.cpp.

#include "ui_clothing_dialogs_fx.h"
#include "ui_widget_checks.h"

#include "gz/cIGZBuffer.h"
#include "ifaces/cITSNeighborManager.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cTSCatalogResource.h"
#include "ts/cTSLearnedBehavior.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSRelationshipTable.h"
#include "ui/OverlayThumbnail.h"
#include "ui/cITSUIThumbnailFactoryCASContext.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSUIWinListBox.h"
#include "ui/cITSWinProcFillBar.h"
#include "ui/cTSWinListBox.h"
#include "gz/cIGZWinText.h"
#include "ui/cIGZWinGen.h"

#include <algorithm>
#include <string>
#include <vector>

namespace clothing_test {

constexpr uint32_t kNeighborIid = 0x3b43bf8a;

// A behaviour a pet has learned. fakes: cITSLearnedBehavior
struct BehaviorThing : Thing {
    uint32_t id;
    int32_t score = 700;
    std::string text;
    Thing *definition = nullptr;

    BehaviorThing(const std::string &name, uint32_t behaviorId) : Thing(name), id(behaviorId), text(name)
    {
        faces[cITSLearnedBehavior::kIid] = this;
        Get(&cITSLearnedBehavior::GetBehaviorId, [this] { return id; });
        Get(&cITSLearnedBehavior::GetScore, [this] { return uint32_t(score); });
        Get(&cITSLearnedBehavior::IsLearned, [this] { return score >= 1000; });
        Get(&cITSLearnedBehavior::GetObjectData, [this] { return definition != nullptr ? U(definition->get()) : 0u; });
        Do(SlotOf(&cITSLearnedBehavior::GetName), 2, [this](const uint32_t *a) { return Text(a, ""); });
        Do(SlotOf(&cITSLearnedBehavior::GetDescription), 2, [this](const uint32_t *a) { return Text(a, " does"); });
    }

private:
    uint32_t Text(const uint32_t *a, const char *tail) const // where it was asked to take it from shows
    {
        reinterpret_cast<cIGZString *>(a[0])->FromChar((text + tail + ((a[1] & 0xff) != 0 ? "+" : "")).c_str());
        return Answered<bool>(1);
    }
};

// Hands the behaviours of the asked kinds out as cTSLearnedBehaviors does.
struct Learned {
    std::vector<BehaviorThing *> behaviors;
    void HandOut(const std::string &whose, const uint32_t *a) const
    {
        Log(whose + ".CollectLearnedBehaviors(" + Hex(a[1]) + "," + N(int32_t(a[2])) + ")");
        auto *out = reinterpret_cast<ServiceRefVector *>(a[0]);
        for (BehaviorThing *behavior : behaviors) out->PushBack(behavior->get());
    }
};

// A neighbour. fakes: cITSNeighbor, cITSObjectSelector, cITSCatalogResource, cITSRelationshipTable
struct NeighborThing : Thing {
    uint16_t id;
    std::string name;
    std::map<int32_t, uint16_t> attributes;
    bool isPet = true, hasDefinition = true, hasName = true, hasTexts = true, namesAreTaken = true, hasTable = true;
    uint32_t gender = 1;
    Thing definition, texts, table;
    std::map<uint32_t, uint32_t> relationships; // the bits, by neighbour id
    Learned learned;

    NeighborThing(uint16_t neighborId, const std::string &petName)
        : Thing("neighbor" + N(neighborId)), id(neighborId), name(petName), definition("definition" + N(neighborId)),
          texts("texts" + N(neighborId)), table("table" + N(neighborId))
    {
        faces[kNeighborIid] = this;
        Get(&cITSNeighbor::GetId, [this] { return id; });
        Get(&cITSNeighbor::GetId2, [this] { return id; });
        Get(&cITSNeighbor::GetPersonData, [this] { return hasDefinition ? U(definition.get()) : 0u; });
        Get(&cITSNeighbor::GetPersonDataId, [this] { return 0x5100u + id; });
        Get(&cITSNeighbor::GetRelationshipTable, [this] { return hasTable ? U(table.get()) : 0u; });
        Get(&cITSNeighbor::GetAttribute, [this](const uint32_t *a) {
            const auto it = attributes.find(int32_t(a[0]));
            return it == attributes.end() ? 0u : uint32_t(it->second);
        });
        Get(&cITSNeighbor::IsPet, [this] { return uint32_t(isPet); });
        Get(&cITSNeighbor::IsHuman, [this] { return uint32_t(!isPet); });
        Get(&cITSNeighbor::IsGender0, [this] { return uint32_t(gender == 0); });
        Get(&cITSNeighbor::IsGender1, [this] { return uint32_t(gender == 1); });
        Do(SlotOf(&cITSNeighbor::BuildDisplayName), 1, [this](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->FromChar((name + "!").c_str());
            return 1u;
        });
        Do(50, 3, [this](const uint32_t *a) { // the learned behaviours, as slot 162 of a person
            learned.HandOut(obj.label, a);
            return 1u;
        });
        definition.Do(SlotOf(&cITSObjectSelector::CopyCatalogName), 1, [this](const uint32_t *a) {
            if (!hasName) return Answered<bool>(0);
            reinterpret_cast<cIGZString *>(a[0])->FromChar(name.c_str());
            return Answered<bool>(1);
        });
        definition.Get(&cITSObjectSelector::GetCatalogResource, [this] { return hasTexts ? U(texts.get()) : 0u; });
        definition.Get(&cITSObjectSelector::GetGUID, [this] { return 0x5100u + id; });
        texts.Spy(&cITSCatalogResource::SetName, "SetName", [this](const uint32_t *) { return uint32_t(namesAreTaken); });
        table.Get(&cITSRelationshipTable::GetValueCount,
                  [this](const uint32_t *a) { return relationships.count(a[0]) != 0 ? 2u : 1u; });
        table.Get(&cITSRelationshipTable::GetValue, [this](const uint32_t *a) {
            const auto it = relationships.find(a[0]);
            return it == relationships.end() || a[1] != 1 ? 0xffffffffu : it->second;
        });
    }
};

// A control with rows of text, each with its key and picture. fakes: cITSWinListBox
struct ListBoxThing : Thing {
    struct Row {
        std::string text;
        uint32_t key;
        bool selected = false;
    };
    WindowThing window;
    std::vector<Row> rows;

    ListBoxThing(const std::string &name, uint32_t id) : Thing(name), window(name + ".win", id)
    {
        using L = cITSWinListBox;
        faces[L::kIid] = this;
        Get(&L::AsIGZWin, [this] { return U(window.get()); });
        Spy(&L::SetVisibleRowCount, "SetVisibleRowCount");
        Spy(&L::SetRowHeight, "SetRowHeight");
        Spy(&L::SetFont, "SetFont");
        Spy(&L::SetTransparentBackground, "SetTransparentBackground");
        Get(&L::GetVisibleRowCount, [] { return 0; });
        Get(&L::GetRowHeight, [] { return 20; });
        Spy(&L::AddColumn, "AddColumn");
        Get(&L::GetRowCount, [this] { return uint32_t(rows.size()); });
        Spy(&L::AddTextRow, "AddTextRow", [this](const uint32_t *a) {
            rows.push_back({reinterpret_cast<const cIGZString *>(a[0])->ToChar(), a[3]});
            return 1u;
        });
        Spy(&L::AddImageCell, "AddImageCell");
        Spy(&L::ClearRows, "ClearRows", [this](const uint32_t *) { return rows.clear(), 1u; });
        Get(&L::GetRowKey, [this](const uint32_t *a) {
            if (a[0] >= rows.size()) return 0u;
            *reinterpret_cast<uint32_t *>(a[1]) = rows[a[0]].key;
            return 1u;
        });
        Get(&L::GetCellText, [this](const uint32_t *a) {
            if (a[0] >= rows.size()) return 0u;
            reinterpret_cast<cIGZString *>(a[2])->FromChar(rows[a[0]].text.c_str());
            return 1u;
        });
        Spy(&L::SetCellText, "SetCellText", [this](const uint32_t *a) {
            if (a[0] < rows.size()) rows[a[0]].text = reinterpret_cast<const cIGZString *>(a[2])->ToChar();
            return 1u;
        });
        Get(&L::IsSelectionEmpty, [this] { return uint32_t(Selected() < 0); });
        Get(&L::GetFirstSelectedRow, [this] { return uint32_t(Selected()); });
        Get(&L::GetFirstSelectedRowKey, [this] { return Selected() < 0 ? 0u : rows[size_t(Selected())].key; });
        Spy(&L::SelectRow, "SelectRow", [this](const uint32_t *a) {
            if (a[0] < rows.size()) rows[a[0]].selected = (a[1] & 0xff) != 0;
            return 1u;
        });
        Spy(&L::ClearSelection, "ClearSelection", [this](const uint32_t *) {
            for (Row &row : rows) row.selected = false;
            return 1u;
        });
        Spy(&L::SetDefaultTextColor, "SetDefaultTextColor");
        Do(48, 2, [this](const uint32_t *a) { return Colors("selected", a); });
        Do(49, 2, [this](const uint32_t *a) { return Colors("hover", a); });
        Do(50, 2, [this](const uint32_t *a) { return Colors("normal", a); });
        Do(51, 2, [this](const uint32_t *a) { return Colors("disabled", a); });
        Do(61, 0, [this](const uint32_t *) { return Log(obj.label + ".Sort"), 1u; });
        Do(62, 3, [this](const uint32_t *a) {
            Log(obj.label + ".AddSortCriterion(" + Hex(a[0]) + "," + Hex(a[1] & 0xff) + "," + N(a[2] != 0) + ")");
            return 1u;
        });
    }
    int32_t Selected() const
    {
        for (size_t i = 0; i < rows.size(); ++i)
            if (rows[i].selected) return int32_t(i);
        return -1;
    }
    uint32_t Colors(const char *what, const uint32_t *a) const
    {
        Log(obj.label + ".colour, " + what + "(" + Hex(a[0]) + "," + Hex(a[1] & 0xff) + ")");
        return 1u;
    }
};

// The shared fakes have 140 slots. This gives one a table with room for the slots after them, answered by functions of
// their own. It copies the fake's slots, so it comes after the last of them is set.
struct TallTable {
    std::vector<void *> slots;
    TallTable(Thing &thing, std::initializer_list<std::pair<int, void *>> more)
        : slots(thing.obj.table.begin(), thing.obj.table.end())
    {
        slots.resize(320, nullptr);
        for (const auto &[slot, body] : more) slots[size_t(slot)] = body;
        thing.obj.vt = slots.data();
    }
};

// The neighbours of a world, the thumbnail service and the images. Made after the world, for one of its scenes.
struct Pets {
    World &world;
    Thing &manager, &uiServices, &thumbnails, &context;
    std::map<uint32_t, NeighborThing *> neighbors;
    bool hasManager = true, hasThumbnails = true, draws = true, drawsOwnPictures = true;
    int images = 0;
    Learned ofPerson; // what the world's person has learned, once HavePersonLearn is called
    std::vector<std::unique_ptr<TallTable>> tables;
    Key cacheKey{1, 2, 3, 4};

    explicit Pets(World &w);
    ~Pets();
    NeighborThing &New(uint16_t id, const std::string &name)
    {
        NeighborThing &made = world.New<NeighborThing>(id, name);
        world.Know(made.definition);
        world.Know(made.texts);
        world.Know(made.table);
        neighbors[id] = &made;
        return made;
    }
    BehaviorThing &NewBehavior(const std::string &name, uint32_t id)
    {
        BehaviorThing &made = world.New<BehaviorThing>(name, id);
        made.definition = &world.New<Thing>(name + ".definition");
        return made;
    }
    ListBoxThing &NewListBox(const std::string &name, uint32_t id, WindowThing &parent)
    {
        ListBoxThing &made = world.New<ListBoxThing>(name, id);
        world.Know(made.window);
        parent.parts[{id, cITSWinListBox::kIid}] = &made;
        parent.children[id] = &made.window;
        return made;
    }
    // A picture control, found at any depth.
    BitmapThing &NewPicture(const std::string &name, uint32_t id, WindowThing &parent)
    {
        BitmapThing &made = world.NewBitmap(name, id, parent);
        parent.parts[{id, cIGZWinBitmap::kIID}] = &made;
        made.window.width = 44;
        made.window.height = 33;
        return made;
    }
    Thing &NewImage(const std::string &name, uint32_t width = 64, uint32_t height = 48)
    {
        Thing &made = world.New<Thing>(name);
        made.Get(&cIGZBuffer::GetWidth, [width] { return width; });
        made.Get(&cIGZBuffer::GetHeight, [height] { return height; });
        made.faces[cIGZBuffer::kIid] = &made;
        return made;
    }
    void HavePersonLearn();
    uint32_t Draw(uint32_t out, bool has)
    {
        if (!has) return 0;
        NewImage("image" + N(images++)).HandOut(out);
        return 1;
    }

private:
    // A thumbnail getter with its `out` in the word `out`.
    template <class R, class... A>
    void Draws(R (cITSUIThumbnailService::*method)(A...), const char *name, size_t out, bool Pets::*answer = &Pets::draws)
    {
        thumbnails.Spy(method, name, [this, out, answer](const uint32_t *a) { return Draw(a[out], this->*answer); });
    }
    template <int Slot, class R, class... A>
    void DrawsWide(R (cITSUIThumbnailService::*method)(A...), const char *name, size_t out)
    {
        thumbnails.SpyWide<Slot>(method, name, [this, out](const uint32_t *a) { return Draw(a[out], draws); });
    }
};
extern Pets *gPets;

// A window that takes a procedure. fakes: cIGZWinGen
struct GenThing : Thing {
    WindowThing window;
    void *procedure = nullptr;
    GenThing(const std::string &name, uint32_t id) : Thing(name), window(name + ".win", id)
    {
        faces[cIGZWinGen::kIID] = this;
        window.faces[cIGZWinGen::kIID] = this;
        Get(&cIGZWinGen::GetWindow, [this] { return U(window.get()); });
        Spy(&cIGZWinGen::SetWinProc, "SetWinProc", [this](const uint32_t *a) {
            procedure = reinterpret_cast<void *>(a[0]);
            return 1u;
        });
    }
};

// A label that is as high as its text says when it is sized to it. fakes: cIGZWinText
struct TextThing : Thing {
    WindowThing window;
    int32_t fitted = 60;
    TextThing(const std::string &name, uint32_t id) : Thing(name), window(name + ".win", id)
    {
        faces[cIGZWinText::kIID] = this;
        Get(&cIGZWinText::GetWindow, [this] { return U(window.get()); });
        Spy(&cIGZWinText::SetCaption, "SetCaption");
        Spy(&cIGZWinText::SizeToText, "SizeToText", [this](const uint32_t *) { return window.height = fitted, 1u; });
    }
};

// fakes: cITSWinProcFillBar
struct FillBarThing : Thing {
    explicit FillBarThing(const std::string &name) : Thing(name)
    {
        using Bar = cITSWinProcFillBar;
        faces[Bar::kIid] = this;
        Get(&Bar::AsWinProc, [this] { return U(get()); });
        Spy(&Bar::SetOrientation, "SetOrientation");
        Spy(&Bar::SetStyle, "SetStyle");
        Spy(&Bar::SetMin, "SetMin");
        Spy(&Bar::SetMax, "SetMax");
        Spy(&Bar::SetValue, "SetValue");
    }
};

// A world with an object of T in it: as Scene of tests/ui_clothing_dialogs_fx.h, with the neighbours and the thumbnail
// service, and for constructors with arguments: the scene's own constructor calls Make.
template <class T> struct PetScene : World {
    Pets pets;
    void *object = nullptr;
    T *d = nullptr; // `object`, for its fields (one layout on both sides)
    Entry destroy;
    std::set<uint32_t> without; // the children NewCell leaves out

    PetScene(difftest::Context &context, int whichSide, bool directRoute, const Entry &destructor)
        : World(context, whichSide, directRoute), pets(*this), destroy(destructor)
    {
    }
    template <class... Args> void Make(const Entry &constructor, Args... args)
    {
        using Fn = void *(__thiscall *)(void *, Args...);
        void *memory = ::operator new(T::kSize);
        std::memset(memory, 0xa7, T::kSize);
        names[memory] = "self";
        const Fn construct = side == 0 ? ctx.Original<Fn>(constructor.rva)
                                       : reinterpret_cast<Fn>(const_cast<void *>(constructor.ours));
        difftest::AllocationCounter counter;
        object = construct(memory, args...);
        blocks += long(counter.Blocks());
        d = static_cast<T *>(object);
    }
    void *Face(int offset) const { return static_cast<uint8_t *>(object) + offset; }

    // Calls the entry on this side, through the vtable or directly.
    template <class R, class... Args> R Call(const Entry &entry, Args... args)
    {
        using Fn = R(__thiscall *)(void *, Args...);
        Fn fn;
        void *self = Face(entry.face);
        if (!direct && entry.slot >= 0) fn = reinterpret_cast<Fn>((*static_cast<void ***>(self))[entry.slot]);
        else if (side == 0) fn = ctx.Original<Fn>(entry.rva);
        else fn = reinterpret_cast<Fn>(const_cast<void *>(entry.ours));
        difftest::AllocationCounter counter;
        if constexpr (std::is_void_v<R>) {
            fn(self, args...);
            blocks += long(counter.Blocks());
        } else {
            const R result = fn(self, args...);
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
    }
    void Finish()
    {
        Dump("end");
        names.erase(object);
        Call<void *>(destroy, 1u);
        ++blocks; // the object's own block, which the scene allocated outside the counter
        object = nullptr;
        Log("destroyed: counts " + CountsText() + " blocks " + N(blocks) + "/" + N(ServiceBlocks()));
    }

    // The window of a thumbnail: its picture (2) and button (3), the shape of the picture (1), a label (4), marks (7, 8,
    // 0xdd, 0xee) and a progress bar (0xaa).
    WindowThing &NewCell(WindowThing *parent) override
    {
        const std::string name = "cell" + N(cellCount++);
        WindowThing &cell = New<WindowThing>(name, 0x7000);
        cell.width = 40;
        cell.height = 31;
        cell.parent = parent;
        if (without.count(1) == 0) pets.NewPicture(name + ".shape", 1, cell).image = &pets.NewImage(name + ".mask");
        if (without.count(2) == 0) pets.NewPicture(name + ".picture", 2, cell);
        if (without.count(3) == 0) NewButton(name + ".button", 3, cell).window.parent = &cell;
        if (without.count(4) == 0) NewButton(name + ".label", 4, cell);
        for (const uint32_t mark : {7u, 8u, 0xddu, 0xeeu})
            if (without.count(mark) == 0) NewWindow(name + ".mark" + Hex(mark), mark, cell);
        if (without.count(0xaa) == 0) {
            GenThing &progress = New<GenThing>(name + ".progress", 0xaau);
            Know(progress.window);
            cell.parts[{0xaa, cIGZWinGen::kIID}] = &progress;
        }
        return cell;
    }
};

// The texts of the property window that a grid's script has in the child 0x3000. While there are none, there is no such
// child.
extern std::map<std::string, std::string> gTexts;
extern bool gPropertiesLoad; // whether there is any other property window

// The clothing dialogs' stand-ins, and those of the picture functions.
struct PetStands : Stands {
    struct Pictures;
    std::unique_ptr<Pictures> pictures;
    PetStands();
    ~PetStands();
};

// Runs a body once for each side in a world without an object; gives the original's log.
std::vector<std::string> EachSide(difftest::Context &ctx, const std::string &what,
                                  const std::function<void(World &, Pets &)> &body);
template <class Fn> Fn SideOf(const World &world, uint32_t rva, Fn ours)
{
    return world.side == 0 ? world.ctx.Original<Fn>(rva) : ours;
}
inline bool Has(const std::vector<std::string> &log, const std::string &text)
{
    return std::any_of(log.begin(), log.end(), [&](const std::string &line) { return line.find(text) != std::string::npos; });
}

} // namespace clothing_test
