#pragma once
// What the difftests of Create-a-Sim's row of Sims (tests/ui_cas_sim_chooser.cpp) and of the required text field
// (tests/ui_required_text.cpp) add to the world of tests/ui_clothing_dialogs_fx.h: the services these classes ask the
// framework for, the message server's notifications, and the window methods they call.
#include "ui_widget_checks.h"

#include "gz/cGZMessageServer2.h"
#include "gz/cGZTimerService.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZMessage2Standard.h"

#include <initializer_list>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace clothing_test {

inline std::string TextOf(const cIGZString &text) { return "\"" + std::string(text.ToChar()) + "\""; }

struct ControlServices {
    // fakes: cIGZTimerService
    Thing timer{"timer"};
    uint32_t now = 1000;
    Thing *focus = nullptr; // the window that has it
    std::map<const WindowThing *, bool> visible;

    explicit ControlServices(World &w)
    {
        const InFake inFake;
        w.Know(timer);
        timer.Get(&cIGZTimerService::GetTime, [this] { return now; });
        w.framework.Do(5, 3, [this, &w](const uint32_t *a) { // GetSystemService
            Thing *found = nullptr;
            if (a[0] == cGZWinMgrW32::kServiceId && a[1] == cIGZWinMgr::kIid) found = &w.winMgr;
            if (a[0] == cGZMessageServer2::kServiceId && a[1] == cIGZMessageServer2::kIid) found = &w.messages;
            if (a[0] == 0x68e9565a && a[1] == cIGZTimerService::kIid) found = &timer;
            if (found == nullptr) return Answered<bool>(0);
            found->HandOut(a[2]);
            return Answered<bool>(1);
        });

        using WinMgr = ifaces::cIGZWinMgr;
        w.winMgr.Get(&WinMgr::GetFocus, [this] { return focus != nullptr ? U(focus->get()) : 0u; });
        w.winMgr.Spy(&WinMgr::SetFocus, "SetFocus");
        w.winMgr.Do(SlotOf(&WinMgr::PostWinMessageStruct), 2, [](const uint32_t *a) {
            Log("winMgr.Post(" + Tag(reinterpret_cast<void *>(a[0])) + "," + KeyText(reinterpret_cast<void *>(a[1])) + ")");
            return 0u;
        });

        w.messages.Spy(&cIGZMessageServer2::AddNotification, "AddNotification");
        w.messages.Spy(&cIGZMessageServer2::RemoveNotification, "RemoveNotification");
        w.messages.Do(SlotOf(&cIGZMessageServer2::MessageSend), 1, [](const uint32_t *a) {
            auto *message = reinterpret_cast<cIGZMessage2Standard *>(a[0]);
            Log("messages.Send(" + Hex(message->GetType()) + "," + Hex(message->GetData1()) + "," +
                Hex(message->GetData2()) + "," + Hex(message->GetData3()) + ")");
            return Answered<bool>(1);
        });
    }
    // Lets `window` be shown and hidden, take messages (with `answer`) and convert a point.
    void Extend(World &w, WindowThing &window, bool answer = true)
    {
        const InFake inFake;
        WindowThing *const self = &window;
        visible[self] = true;
        window.Get(&Win::GetWinMgr, [&w] { return U(w.winMgr.get()); });
        window.Get(&Win::IsVisible, [this, self] { return visible[self]; });
        window.Do(SlotOf(&Win::IsFlagSet), 1, [this, self](const uint32_t *a) {
            if (a[0] != 1) Log(self->obj.label + ".IsFlagSet(" + Hex(a[0]) + ")");
            return Answered<bool>(visible[self]);
        });
        window.Do(SlotOf(&Win::SetFlag), 2, [this, self](const uint32_t *a) {
            Log(self->obj.label + ".SetFlag(" + Hex(a[0]) + "," + Hex(a[1] & 0xff) + ")"); // a bool's word
            if (a[0] == 1) visible[self] = (a[1] & 0xff) != 0;
            return 1u;
        });
        window.Spy(&Win::Invalidate, "Invalidate");
        window.Do(SlotOf(&Win::DoMessage), 1, [self, answer](const uint32_t *a) {
            auto *const words = reinterpret_cast<uint32_t *>(a[0]);
            Log(self->obj.label + ".DoMessage(" + KeyText(words) + ")");
            words[1] = 0x7e57; // the caller's own message has to stay as it was
            return Answered<bool>(answer);
        });
        window.Do(SlotOf(&Win::ScreenToWindow), 2, [](const uint32_t *a) {
            *reinterpret_cast<int32_t *>(a[0]) -= 5;
            *reinterpret_cast<int32_t *>(a[1]) -= 7;
            return 0u;
        });
    }
};

// What the class factory at `rva`, or ours, makes: the face at `face`, not counted yet. `faces` are the object's tables.
template <class Create>
void CheckFactory(difftest::Context &ctx, uint32_t rva, Create create, int face,
                  std::initializer_list<std::pair<uint32_t, uint32_t>> faces)
{
    std::vector<std::string> logs[2];
    for (const int side : {0, 1}) {
        gLog.clear();
        World world(ctx, side, false);
        difftest::AllocationCounter counter;
        void *const made = side == 0 ? ctx.Original<void *(__cdecl *)()>(rva)() : static_cast<void *>(create());
        struct {
            int side;
            void *object;
        } s{side, static_cast<uint8_t *>(made) - face};
        LogTables(s, faces);
        Log("refs " + N(vtpair::WordAt(s.object, 4)) + " blocks " + N(long(counter.Blocks())));
        for (const int slot : {1, 1, 2, 2}) Log("count " + N(cc_test::CallSlot<uint32_t>(made, slot)));
        Log("blocks " + N(long(counter.Blocks())) + "/" + N(ServiceBlocks()));
        if (gLog.back() != "blocks 0/0") ctx.Fail("side %d leaks: %s", side, gLog.back().c_str());
        logs[side] = gLog;
    }
    gLog.clear();
    SameLogs(ctx, "factory", logs[0], logs[1]);
}

} // namespace clothing_test
