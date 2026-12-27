// Differential tests for the library nUI of the simulator's scripts (src/ts/SimulatorLuaUI.cpp) and the two cached services it uses
// (src/rz/StaticGetters2.cpp). How the two sides run and what the fakes answer: ts_simulator_lua_library.h.
//
// Narrowings (each is also in the rows' notes, db/status/cTSSimulatorLuaCommands.jsonl):
// - 0x572600 (ShowProgressDialogControl): of what the dialog is told to do with a control only the low byte is compared: the original
//   passes a word of which it has set that byte (0x57263d, 0x572658), and the dialog reads no more (0x9352fc).
//
// Functions under test: ShowTextNotification 0x572720, DebugTNS 0x560c30, InvalidateSimThumbnail 0x56b0e0, OpenProgressDialog 0x56cb80,
// CloseProgressDialog 0x55f500, ShowProgressDialogControl 0x572600, UpdateSimChooserUI 0x5737d0, UpdateSkewerAndPortrait 0x5738a0,
// AddActionString 0x55e9a0; GetCachedNotificationService 0x20dfeb, GetCachedDialogManager 0x20dfd0, CheckRunning 0x452680.
//
// fakes: cITSUIServiceManager, cITSUINotificationService, cITSUIThumbnailService, cITSUIDialogManager, cITSScriptedProgressDialog
#include "ts_simulator_lua_library.h"

#include "rz/RZMessageServer.h"
#include "rz/StaticGetters2.h"
#include "simantics/ActionStringInteraction.h"

namespace {

using namespace lualibrary;

struct Dialog : FakeObject {
    Dialog() : FakeObject(nullptr)
    {
        static const SlotTable<8> slots{On(7, [](Dialog *self, uint32_t control, uint32_t show) {
            Log("dialog.SetChildProperty(%x, %u)", control, show & 0xff);
            return Junk8(self->hasControl);
        })};
        table = slots.slots;
    }
    bool hasControl = true;
};

// The services of the UI, reached through the manager alone: the caches of two of them start empty.
struct Services {
    explicit Services(difftest::Context &ctx) : mManagerCell(ctx, 0x10cc2a0, &mManager), notificationCell(ctx, 0x10cc2bc, nullptr), dialogCell(ctx, 0x10cc2c0, nullptr)
    {
        static const SlotTable<15> manager{On(3, [](View *self) { return Log("notifications asked for"), self->owner.hasNotifications ? &self->owner.mNotifications : nullptr; }),
                                           On(4, [](View *self) { return &self->owner.mThumbnails; }),
                                           On(5, [](View *self) { return Log("dialogs asked for"), self->owner.hasDialogs ? &self->owner.mDialogs : nullptr; })};
        static const SlotTable<12> notifications{
            On(3, [](View *self, uint32_t layout, const cIGZString *text, void *info, uint32_t objectId) {
                Log("notification(%x, '%s', %s, %x)", layout, text->ToChar(),
                    !info                          ? "nobody"
                    : info == self->owner.person ? "the person"
                                                   : static_cast<luatown::Selector *>(info)->name.c_str(),
                    objectId);
                return Junk16(self->owner.nextId);
            }),
            On(6, [](View *, uint32_t id, uint32_t timeout) { return Log("timeout of %x = %u", id & 0xffff, timeout), Junk8(true); }),
            On(7, [](View *, uint32_t id, uint32_t priority) { return Log("priority of %x = %u", id & 0xffff, priority), Junk8(true); })};
        static const SlotTable<64> thumbnails{On(20, [](View *, uint32_t guid) { return Log("drop the picture of %x", guid), Junk8(guid != 0x1002); })};
        static const SlotTable<30> dialogs{On(25, [](View *self) { return self->owner.dialog; })};
        mManager.table = manager.slots;
        mNotifications.table = notifications.slots;
        mThumbnails.table = thumbnails.slots;
        mDialogs.table = dialogs.slots;
    }
    bool hasNotifications = true, hasDialogs = true;
    int16_t nextId = 0x71;
    void *person = nullptr; // what a token names
    Dialog *dialog = nullptr;

private:
    struct View : FakeObject {
        explicit View(Services &owner) : FakeObject(nullptr), owner(owner) {}
        Services &owner;
    };
    View mManager{*this}, mNotifications{*this}, mThumbnails{*this}, mDialogs{*this};
    Cell mManagerCell;

public:
    Cell notificationCell, dialogCell;
};

DIFF_TEST(SimulatorLua_TextNotification, 0x572720)
{
    World world(ctx);
    Compare(world, "notifications", [&](World &) {
        Globals globals(ctx);
        Services services(ctx);
        globals.AddDefinition(0x80000123).name = "a sim"; // (-2147483357 to a script)
        Scripts scripts(globals);
        scripts.Run("log(nUI.ShowTextNotification(4, 'a text'))");
        scripts.Run("nUI.ShowTextNotification(-4, 'a text that is longer than a small string is', -2147483357)");
        scripts.Run("nUI.ShowTextNotification(4, 'a text', 9)"); // there is no such definition
        scripts.Run("nUI.ShowTextNotification(4, 'a text', -2147483357, -8)");
        scripts.Run("nUI.ShowTextNotification(4, 'a text', -2147483357, 5, 60)");
        scripts.Run("nUI.ShowTextNotification(4, 'a text', -2147483357, 5, 60, 7) nUI.ShowTextNotification(4, 'a text', 9, 5, 60, 7, 8)");
        services.nextId = -1;
        scripts.Run("log(nUI.ShowTextNotification(4, 'not shown', -2147483357, 5, 60, 7))");
        services.nextId = 0;
        scripts.Run("log(nUI.ShowTextNotification(4, 'the first', 0, 0, 1, 2))");
        scripts.Run("log(nUI.ShowTextNotification(4))"); // no text
        scripts.Run("log(nUI.DebugTNS('a text', 5))");
    });
    Compare(world, "a script's notifications", [&](World &) {
        Globals globals(ctx);
        Services services(ctx);
        FakeObject person(nullptr);
        services.person = &person;
        globals.AddDefinition(5).name = "a sim";
        Thing &object = globals.AddThing(30);
        object.expanded = "Bella";
        static const SlotTable<3> frameSlots{CountedRef(1), CountedRef(2)};
        FakeObject frame(frameSlots.slots);
        {
            Scripts scripts(globals);
            scripts.context.object.Assign(object.As<cITSObject>());
            scripts.Run("nUI.ShowTextNotification(1, '$Me')"); // no frame: the text as it is
            scripts.context.frame.Assign(frame.As<cITSTreeStackElem>());
            scripts.Run("nUI.ShowTextNotification(1, '$Me')");
            object.person = &person;
            scripts.Run("nUI.ShowTextNotification(1, '$Me') nUI.ShowTextNotification(1, '$Me', 9) nUI.ShowTextNotification(1, '$Me', 5)");
            object.expanded = nullptr;
            scripts.Run("nUI.ShowTextNotification(1, '$Me')");
            scripts.NoContext();
            scripts.Run("nUI.ShowTextNotification(1, '$Me')");
        }
        Log("frame %d", frame.count);
    });
    Compare(world, "no notifications", [&](World &) {
        Globals globals(ctx);
        Services services(ctx);
        services.hasNotifications = false;
        Scripts scripts(globals);
        scripts.Run("log(nUI.ShowTextNotification(4, 'a text'))");
        services.hasNotifications = true;
        scripts.Run("log(nUI.ShowTextNotification(4, 'a text'))"); // nothing was cached: asked for again
    });
}

DIFF_TEST(SimulatorLua_ProgressDialog, 0x572600)
{
    World world(ctx);
    Compare(world, "progress dialog", [&](World &) {
        Globals globals(ctx);
        Services services(ctx);
        MessageServer server(ctx);
        Scripts scripts(globals);
        for (const bool taken : {true, false}) {
            server.answer = taken;
            scripts.Run("log(nUI.OpenProgressDialog(-77)) nUI.OpenProgressDialog(77, true) nUI.OpenProgressDialog(77, false) nUI.OpenProgressDialog(77, 5, 1)");
            scripts.Run("log(nUI.CloseProgressDialog())");
            scripts.Run("log(nUI.ShowProgressDialogControl(-3, true), nUI.ShowProgressDialogControl(4, false), nUI.ShowProgressDialogControl(4))");
        }
        Dialog dialog;
        services.dialog = &dialog;
        for (const bool there : {true, false}) {
            dialog.hasControl = there;
            scripts.Run("log(nUI.ShowProgressDialogControl(-3, true), nUI.ShowProgressDialogControl(4, false))");
        }
    });
    Compare(world, "no dialogs", [&](World &) {
        Globals globals(ctx);
        Services services(ctx);
        services.hasDialogs = false;
        MessageServer server(ctx);
        Scripts scripts(globals);
        scripts.Run("log(nUI.ShowProgressDialogControl(3, true))");
    });
}

DIFF_TEST(SimulatorLua_InvalidateSimThumbnail, 0x56b0e0)
{
    World world(ctx);
    Compare(world, "thumbnails", [&](World &) {
        Globals globals(ctx);
        Services services(ctx);
        globals.AddDefinition(0x80001001);
        globals.AddDefinition(0x1002);
        globals.AddDefinition(0x1003).isUsers = false;
        Scripts scripts(globals);
        scripts.Run("log(nUI.InvalidateSimThumbnail(-2147479551), nUI.InvalidateSimThumbnail(4098), nUI.InvalidateSimThumbnail(4099))");
        scripts.Run("log(nUI.InvalidateSimThumbnail(4100))");
    });
}

DIFF_TEST(SimulatorLua_HouseholdDisplay, 0x5738a0)
{
    World world(ctx);
    Compare(world, "household display", [&](World &) {
        Globals globals(ctx);
        luatown::Object object;
        object.id = -21;
        luatown::Person person;
        person.object = &object;
        person.row = -3;
        Scripts scripts(globals);
        {
            MessageServer server(ctx);
            scripts.Run("log(nUI.UpdateSimChooserUI()) log(nUI.UpdateSkewerAndPortrait())"); // nobody is selected
            globals.selected = &person;
            scripts.Run("nUI.UpdateSkewerAndPortrait()");
        }
    });
}

// Without a message server: the getter asks the framework for one each time; both sides' getters are sent to this.
void *NoMessageServer()
{
    Log("message server asked for");
    return nullptr;
}

DIFF_TEST(SimulatorLua_NoMessageServer, 0x5737d0)
{
    World world(ctx);
    shape::StandIn server{0x9c5a89u, &GetCachedMessageServer, &NoMessageServer};
    Compare(world, "no message server", [&](World &) {
        Globals globals(ctx);
        Scripts scripts(globals);
        scripts.Run("log(nUI.UpdateSimChooserUI(), nUI.UpdateSkewerAndPortrait())");
    });
}

void __cdecl StandActionString(const char *name, const uint16_t *arguments, FakeObject *person, uint32_t flag12, uint32_t flag13)
{
    // (the two flags are bytes: 0x4526a0 stores them so)
    Log("action string '%s' %x %x %x %x for a person of row %d, %u %u", name, arguments[0], arguments[1], arguments[2], arguments[3],
        static_cast<luatown::Person *>(person)->row, flag12 & 0xff, flag13 & 0xff);
}

DIFF_TEST(SimulatorLua_AddActionString, 0x55e9a0)
{
    World world(ctx);
    shape::StandIn action{0x4526a0u, &AddActionStringInteraction, &StandActionString};
    Compare(world, "action strings", [&](World &) {
        Globals globals(ctx);
        FakeObject interaction(nullptr);
        luatown::Person person;
        person.row = 12;
        uint8_t &shown = *ctx.image.At<uint8_t>(0x10da96c);
        const uint8_t shownBefore = shown;
        shown = 0;
        {
            Cell checked(ctx, 0x10da968, nullptr);
            Scripts scripts(globals);
            globals.selected = &person;
            scripts.Run("log(nUI.AddActionString('Sit', 1, 2, 3, 4))"); // outside a check
            Log("shown %u", shown);
            *checked.at = &interaction;
            globals.selected = nullptr;
            scripts.Run("log(nUI.AddActionString('Sit', 1, 2, 3, 4))"); // nobody is selected
            Log("shown %u", shown);
            globals.selected = &person;
            scripts.Run("log(nUI.AddActionString('Sit', -1, 65538, 3, 4.9))");
            Log("shown %u", shown);
        }
        shown = shownBefore;
    });
}

DIFF_TEST(CachedUIServices, 0x20dfeb)
{
    using Getter = void *(__cdecl *)();
    World world(ctx);
    Compare(world, "cached services", [&](World &) {
        const Getter notifications = OfSide<Getter>(0x20dfeb, reinterpret_cast<Getter>(&GetCachedNotificationService));
        const Getter dialogs = OfSide<Getter>(0x20dfd0, reinterpret_cast<Getter>(&GetCachedDialogManager));
        for (const bool there : {false, true}) {
            Services services(ctx);
            services.hasNotifications = services.hasDialogs = there;
            for (int i = 0; i < 2; ++i) {
                Log("notifications %d, kept %d", notifications() != nullptr, *services.notificationCell.at == notifications());
                Log("dialogs %d, kept %d", dialogs() != nullptr, *services.dialogCell.at == dialogs());
            }
            Log("the same %d", notifications() == dialogs());
        }
        // What is in the cells is given as it is.
        int kept = 0;
        Cell manager(ctx, 0x10cc2a0, nullptr), notificationCell(ctx, 0x10cc2bc, &kept), dialogCell(ctx, 0x10cc2c0, &kept);
        Log("kept %d %d", notifications() == &kept, dialogs() == &kept);
    });
}

DIFF_TEST(CheckRunning, 0x452680)
{
    const auto original = ctx.Original<bool(__cdecl *)()>(0x452680);
    int interaction = 0;
    for (void *const checked : {static_cast<void *>(nullptr), static_cast<void *>(&interaction)}) {
        const Cell cell(ctx, 0x10da968, checked);
        ++ctx.cases;
        if (original() != CheckRunning() || CheckRunning() != (checked != nullptr)) ctx.Fail("with%s a check", checked ? "" : "out");
    }
}

} // namespace
