#pragma once
// What the tests of the motives, wants and fears, and rewards panels share (tests/ui_winproc_panel_*.cpp), on top of the
// live mode panels' (tests/ui_live_panel_fx.h): a panel's window that is visible, the message servers its notifications
// go to, and the selected Sim with the questions the panels ask about it.
//
// fakes: cIGZWin, cIGZMessageServer, cIGZMessageServer2, cITSPerson
#include "ui_live_panel_fx.h"

#include "gz/cIGZWin.h"
#include "rz/cNotificationHelp1.h"

#include <functional>
#include <map>
#include <string>

namespace ucpfx {

using namespace livefx;

constexpr uint32_t kMessageServerService = 0x64063387, kMessageServerIid = 0xc1085722, kMessageTargetIid = 0xe98b2f57,
                   kMessageServer2Service = 0x04fa845b, kMessageServer2Iid = 0x652294c7;
constexpr uint32_t kOptionMaskCell = 0x10faf94;

// A Sim, by what cITSPerson tells of it. Only al is a predicate's answer.
struct SimPerson : Obj {
    Obj object, attributes;
    std::map<uint32_t, uint32_t> data; // person data; only the low half is the answer
    uint32_t bodyKind = 1, marker = 0;
    std::map<int, bool> is; // by slot, 38 (human) to 47 (young pet)

    explicit SimPerson(const std::string &label) : Obj(label), object(label + ".object"), attributes(label + ".attributes")
    {
        On<8, 0>([this](const uint32_t *) { return U(&object); });
        object.On<64, 0>([this](const uint32_t *) { return U(&attributes); });
        attributes.On<3, 1>([this](const uint32_t *a) { return a[0] == 0xcb ? marker : 0x77u; });
        On<10, 2>([this](const uint32_t *a) {
            return (a[1] & 0xff) == 1 ? 0x7b7b0000u | (vacdlg::Find(data, a[0]) & 0xffff) : 0x7b7b7b7bu;
        });
        Get<21>(bodyKind);
        Is<38>(), Is<39>(), Is<40>(), Is<41>(), Is<42>(), Is<43>(), Is<44>(), Is<45>(), Is<46>(), Is<47>();
    }

private:
    template <int S> void Is()
    {
        On<S, 0>([this](const uint32_t *) { return 0xabcdef00u | (vacdlg::Find(is, S) ? 1u : 0u); });
    }
};

struct PanelsWorld : World {
    Win window{"panel", 0x500};
    Obj messageServer2{"messageServer2"}, windowTarget{"windowTarget"};
    SimPerson sim{"sim"};
    Obj *selected = &sim;

    explicit PanelsWorld(difftest::Context &ctx) : World(ctx)
    {
        const Handler services = framework.on[5];
        framework.On<5, 3>([this, services](const uint32_t *a) {
            Obj *server = nullptr;
            if (a[0] == kMessageServerService && a[1] == kMessageServerIid) server = &messageServer;
            if (a[0] == kMessageServer2Service && a[1] == kMessageServer2Iid) server = &messageServer2;
            if (!server) return services(a);
            ++server->refs;
            Put(a[2], server);
            return 1u;
        });
        messageServer.faces[kMessageServerIid] = &messageServer;
        messageServer.On<5, 2>([](const uint32_t *a) { return Log("add " + NameOf(a[0]) + " " + X(a[1])), 1u; });
        messageServer.On<6, 2>([](const uint32_t *a) { return Log("remove " + NameOf(a[0]) + " " + X(a[1])), 1u; });
        // The targets here are the panel's own face.
        messageServer2.On<5, 2>([](const uint32_t *a) { return Log("add2 " + X(a[1])), 1u; });
        messageServer2.On<6, 2>([](const uint32_t *a) { return Log("remove2 " + X(a[1])), 1u; });
        window.faces[kMessageTargetIid] = &windowTarget;
        bridge.GetObj<9>(selected);
        Shown(window);
        for (const Obj *object : std::initializer_list<const Obj *>{&messageServer, &messageServer2, &windowTarget, &sim})
            watched.push_back(object);
    }
    // A window that is shown, remembers it, and gives back its references.
    void Shown(Win &shown)
    {
        KeepsVisibility(shown);
        shown.On<85, 0>([&shown](const uint32_t *) {
            shown.flags &= ~1u;
            return Log(shown.name + ".Hide"), 0u;
        });
        shown.flags |= 1;
        watched.push_back(&shown);
    }
    void SetOptions(uint32_t mask) { cells.Set(kOptionMaskCell, mask); }
};

// The calls of a scenario on one route.
template <class T, class Place> struct PanelCalls {
    difftest::Context &ctx;
    Subject<T> &subject;
    Place &world;

    template <class R, class... A> R Rva(uint32_t rva, A... a) { return CallRva<R>(ctx, subject.route, rva, subject.get(), a...); }
    template <class R, class... A> R Slot(unsigned slot, A... a) { return subject.template Call<R>(slot, a...); }
    template <class R, class... A> R Face(uint32_t offset, unsigned slot, A... a)
    {
        return subject.template CallFace<R>(offset, slot, a...);
    }
    bool Attach(Win *window) { return Slot<bool>(6, static_cast<void *>(window), static_cast<void *>(nullptr)); }
    bool Detach(Win *window) { return Slot<bool>(7, static_cast<void *>(window), static_cast<void *>(nullptr)); }
    bool Message(Win *window, uint32_t id, uint32_t param1 = 0, uint32_t param2 = 0)
    {
        WindowMessage message{};
        message.id = id;
        message.param1 = static_cast<int32_t>(param1);
        message.param2 = static_cast<int32_t>(param2);
        return Slot<bool>(3, static_cast<void *>(window), &message);
    }
    // Every interface of `iids` asked of every face of the object, and the references.
    void Interfaces(std::initializer_list<uint32_t> faces, std::initializer_list<uint32_t> iids)
    {
        subject.template Call<uint32_t>(1); // never down to none: that deletes it
        for (uint32_t face : faces) {
            for (uint32_t iid : iids) {
                void *out = nullptr;
                const bool found = Face<bool>(face, 0, iid, &out);
                Log(X(face) + ": " + X(iid) + " " + N(found) + (out ? " +" + X(U(out) - U(subject.get())) : " none") + ", " +
                    N(static_cast<int32_t>(Face<uint32_t>(face, 1))));
                Face<uint32_t>(face, 2);
                if (found) Face<uint32_t>(face, 2);
            }
            Log("none " + N(Face<bool>(face, 0, *iids.begin(), static_cast<void **>(nullptr))));
        }
    }
};

template <class T, class Place, class Scenario>
void ComparePanel(difftest::Context &ctx, const std::string &what, const std::string &expected,
                  const std::function<void(Place &)> &tweak, Scenario scenario)
{
    Compare<T, Place>(ctx, what, expected, tweak, [&](Subject<T> &subject, Place &world) {
        gLogReleases = false; // a scenario that turns it on means the destructor's too
        PanelCalls<T, Place> call{ctx, subject, world};
        scenario(call);
    });
    gLogReleases = false;
}

} // namespace ucpfx
