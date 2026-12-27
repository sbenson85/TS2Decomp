#pragma once
// What the tests of the rewards panel, of its panel for an object in hand and of the inventory's items share
// (tests/ui_winproc_panel_rewards.cpp, ui_winproc_panel_add_to_inventory.cpp, ui_winproc_panel_inventory_items.cpp), on
// top of tests/ui_winproc_panels_fx.h: objects of the lot, an inventory of tokens, and the window for an object in hand.
//
// fakes: cITSObject, cITSObjectSelector, cITSInventory, cITSInventoryToken, cIGZCOM, cITSUIThumbnailService
#include "ui_winproc_panels_fx.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace ucpfx {

constexpr uint32_t kBufferClass = 0xc470d325, kTokenClass = 0x4aba86f3, kTokenIid = 0x4aba86dd;
constexpr uint32_t kAddPanelId = 0x16000000;

// An object of the lot. Its name is past the slots Obj has room for.
struct GameObject : Obj {
    static constexpr int kNameSlot = 299;
    void *slots[kNameSlot + 1];
    Obj selector, master;
    Obj *selectorObj = &selector;
    uint32_t id, guid;

    GameObject(const std::string &label, int32_t objectId, uint32_t itsGuid)
        : Obj(label), selector(label + ".selector"), master(label + ".master"), id(static_cast<uint16_t>(objectId)), guid(itsGuid)
    {
        On<47, 0>([this](const uint32_t *) { return 0x5a5a0000u | id; }); // only the low half is the answer
        GetObj<61>(selectorObj);
        On<175, 2>([this](const uint32_t *a) {
            return Log(name + ".RemoveFromContainerSlot(" + N(a[0] & 0xff) + "," + N(a[1] & 0xff) + ")"), 0u;
        });
        selector.On<27, 0>([this](const uint32_t *) { return U(&master); });
        master.Get<28>(guid);
        std::memcpy(slots, table, sizeof table);
        for (int slot = kSlots; slot < kNameSlot; ++slot) slots[slot] = nullptr;
        slots[kNameSlot] = reinterpret_cast<void *>(&GetNameInto);
        vt = slots;
    }

private:
    static void __fastcall GetNameInto(GameObject *self, void *, cIGZString *text, uint32_t skipOwner)
    {
        difftest::NotCounted quiet;
        text->FromChar(((skipOwner & 0xff) != 0 ? "bare " + self->name : "the " + self->name).c_str());
    }
};

struct Token : Obj {
    uint32_t guid = 0;
    explicit Token(const std::string &label, uint32_t itsGuid = 0) : Obj(label), guid(itsGuid)
    {
        faces[kTokenIid] = this;
        Get<6>(guid);
        On<7, 1>([this](const uint32_t *a) { return guid = a[0], Log(name + ".SetGuid(" + X(a[0]) + ")"), 0u; });
        On<9, 1>([this](const uint32_t *a) { return Log(name + ".SetFlags(" + N(a[0] & 0xffff) + ")"), 0u; });
        On<11, 1>([this](const uint32_t *a) { return Log(name + ".AddFlags(" + N(a[0] & 0xffff) + ")"), 0u; });
        On<12, 1>([this](const uint32_t *a) { return Log(name + ".ClearFlags(" + N(a[0] & 0xffff) + ")"), 0u; });
        On<28, 1>([this](const uint32_t *a) { return Log(name + ".SetObjectId(" + N(a[0]) + ")"), 0u; });
    }
};

struct Inventory : Obj {
    std::map<int32_t, Obj *> tokens;
    int16_t nextIndex = 9;
    explicit Inventory(const std::string &label) : Obj(label)
    {
        // The index is a 16-bit one; the high half is whatever the caller had there.
        On<27, 1>([this](const uint32_t *a) { return U(vacdlg::Find(tokens, static_cast<int16_t>(a[0]))); });
        On<46, 0>([](const uint32_t *) { return 0x7e57u; });
        On<15, 1>([this](const uint32_t *a) {
            Log(name + ".AddToken(" + NameOf(a[0]) + ")");
            return 0x5a5a0000u | static_cast<uint16_t>(nextIndex);
        });
    }
};

// The window for an object in hand (0x16000000), its picture and its texts.
struct AddPanelWindow {
    Win window{"addPanel", kAddPanelId};
    Win button{"addButton", 0x16001000}, noObject{"noObject", 0x16001003};
    TextControl text{"text", 0x16001001};
    Bitmap picture{"picture", 0x16001002};
    cRZString format{"put %s away"};

    explicit AddPanelWindow(PanelsWorld &world)
    {
        for (Win *part : {&window, &button, &noObject, &text.window, &picture.window}) world.Shown(*part);
        for (Obj *part : std::initializer_list<Obj *>{&window.gen, &text, &picture}) world.watched.push_back(part);
        window.children = {&button, &text, &picture, &noObject};
        window.parent = &world.window;
        picture.window.width = 48, picture.window.height = 36;
        text.window.On<89, 0>([this](const uint32_t *) { return U(&format); });
        format.mRefCount = 1000;
        picture.On<4, 1>([this](const uint32_t *a) {
            Log("picture.SetImage(" + NameOf(a[0]) + ")");
            return 0u;
        });
    }
};

struct RewardsWorld : PanelsWorld {
    Obj com{"com"};
    AddPanelWindow addPanel{*this};
    Inventory inventory{"inventory"};
    std::map<int32_t, Obj *> objectById;
    bool thumbnailWorks = true;
    int32_t storedRecords = 0x1234;

    explicit RewardsWorld(difftest::Context &ctx) : PanelsWorld(ctx)
    {
        window.children.push_back(&addPanel.window);
        com.On<3, 3>([this](const uint32_t *a) {
            Log("make " + X(a[0]));
            if (a[0] == kBufferClass) {
                Buffer &buffer = Make<Buffer>("empty", 0, 0);
                difftest::NotCounted quiet;
                buffer.On<3, 4>([](const uint32_t *b) {
                    return Log("Init(" + N(b[0]) + "," + N(b[1]) + "," + N(b[2]) + "," + N(b[3]) + ")"), 1u;
                });
                return buffer.Query(a[1], a[2]);
            }
            return Make<Token>("newToken").Query(a[1], a[2]);
        });
        thumbnails.On<37, 5>([this](const uint32_t *a) {
            Log("thumbnail(" + NameOf(a[0]) + "," + N(a[1]) + "," + N(a[2]) + ")");
            if (!thumbnailWorks) return Put(a[4], nullptr), false;
            return Make<Buffer>("thumbnail", 48, 36).Query(a[3], a[4]);
        });
        objects.On<29, 1>([this](const uint32_t *a) { return U(vacdlg::Find(objectById, static_cast<int32_t>(a[0]))); });
        objects.On<87, 4>([this](const uint32_t *a) {
            Log("StoreObjectRecords(" + N(a[0]) + "," + X(a[1]) + "," + N(a[2]) + "," + N(a[3]) + ")");
            return static_cast<uint32_t>(storedRecords);
        });
        objects.On<90, 3>([](const uint32_t *a) {
            return Log("DeleteObjectRecords(" + N(a[0]) + "," + X(a[1]) + "," + N(a[2]) + ")"), 1u;
        });
        for (const Obj *object : std::initializer_list<const Obj *>{&com, &inventory}) watched.push_back(object);
        sWorld = this;
    }
    ~RewardsWorld() { sWorld = nullptr; }
    GameObject &AddObject(int16_t id, uint32_t guid = 0x4711)
    {
        GameObject &object = Make<GameObject>("object" + N(id), id, guid);
        difftest::NotCounted quiet;
        objectById[id] = &object;
        return object;
    }
    static inline RewardsWorld *sWorld = nullptr;
};

inline cIGZCOM *__cdecl StandRewardsCOM() { return RewardsWorld::sWorld->com.As<cIGZCOM>(); }

struct RewardsStands {
    Stands stands;
    shape::StandIn com{0x1ae18d, &GZCOM, &StandRewardsCOM};
};

} // namespace ucpfx
