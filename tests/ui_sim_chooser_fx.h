#pragma once
// What the difftests of the live mode's column of Sims (tests/ui_winproc_sim_chooser.cpp and
// tests/ui_winproc_sim_chooser_thumbnail.cpp) and of the options panel's neighbourhood name
// (tests/ui_panel_options_nhood_name.cpp) add to the world of tests/ui_required_controls_fx.h: the message server for
// windows, the UI's services, and a table text that shows which entry it is.
#include "ui_required_controls_fx.h"

#include "gz/cGZMessageServer.h"
#include "ts/cTSString.h"
#include "ui/cTSUIServiceManager.h"

#include <cstdio>
#include <string>

namespace clothing_test {

// The text of a table's entry, without a line in the log: when it is read doesn't matter, and what it is shows where it goes.
inline cTSString *__fastcall StandEntryText(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group,
                                            uint32_t type)
{
    const InFake inFake;
    self->ConstructEmpty();
    char text[16]; // short: no allocation
    std::snprintf(text, sizeof text, "<%x/%x/%x>", table & 0xffff, entry & 0xffff, group & 0xfff);
    self->mString.FromChar(text);
    if (type != cTSString::kStringTableType) Log("a text of type " + Hex(type));
    return self;
}

struct TextStands : Stands {
    shape::StandIn entryText{
        0x1d0e90, static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(&cTSString::Construct),
        &StandEntryText};
};

// The two services the framework has beside those of ControlServices, and the window as something that hears messages.
struct WindowServices {
    static constexpr uint32_t kUIServiceId = 0x0bd09b0b, kUIServiceIid = 0xebd09b07;

    // fakes: cIGZMessageServer, cITSUIServiceManager
    Thing server{"windowMessages"}, target{"windowTarget"}, uiServices{"uiServices"};
    bool hasUIServices = true;

    WindowServices(World &w, ControlServices &services)
    {
        const InFake inFake;
        for (Thing *t : {&server, &target, &uiServices}) w.Know(*t);
        w.window.faces[cIGZMessageTarget::kIid] = &target;
        server.faces[cIGZMessageServer::kIid] = &server;
        server.Spy(&cIGZMessageServer::AddNotification, "AddNotification");
        server.Spy(&cIGZMessageServer::RemoveNotification, "RemoveNotification");
        w.framework.Do(5, 3, [this, &w, &services](const uint32_t *a) { // GetSystemService
            Thing *found = nullptr;
            if (a[0] == cGZWinMgrW32::kServiceId && a[1] == cIGZWinMgr::kIid) found = &w.winMgr;
            else if (a[0] == cGZMessageServer2::kServiceId && a[1] == cIGZMessageServer2::kIid) found = &w.messages;
            else if (a[0] == cGZMessageServer::kServiceId && a[1] == cIGZMessageServer::kIid) found = &server;
            else if (a[0] == 0x68e9565a && a[1] == cIGZTimerService::kIid) found = &services.timer;
            else if (a[0] == kUIServiceId && a[1] == kUIServiceIid && hasUIServices) found = &uiServices;
            if (found == nullptr) return Answered<bool>(0);
            found->HandOut(a[2]);
            return Answered<bool>(1);
        });
    }
};

} // namespace clothing_test
