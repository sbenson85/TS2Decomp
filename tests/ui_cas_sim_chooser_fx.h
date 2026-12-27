#pragma once
// The scenes of tests/ui_cas_sim_chooser_head.cpp and tests/ui_cas_sim_chooser.cpp: a head of Create-a-Sim's row and the
// column of heads, each with fakes around it (tests/ui_required_controls_fx.h), and the stand-ins for what they call.
#include "ui_required_controls_fx.h"

#include "rz/cRZUnknownList.h"
#include "ts/cITSGameStateController.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ui/UINameText.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSWinProcCASSimChooser.h"
#include "ui/cTSWinProcCASSimChooserHead.h"
#include "ui/cTSWinProcThumbnail.h"

#include <cstdio>

namespace clothing_test {

using Head = cTSWinProcCASSimChooserHead;
using HA = cTSWinProcCASSimChooserHeadAdapters;
using HeadFace = cITSWinProcCASSimChooserHead;
using Chooser = cTSWinProcCASSimChooser;
using CA = cTSWinProcCASSimChooserAdapters;

constexpr uint32_t kClick = 0x287259f6;

// ---- Stand-ins ------------------------------------------------------------------------------------------------------

inline const cRZString *__cdecl StandFullName(const cRZString *first, const cRZString *last)
{
    const InFake inFake;
    static cRZString joined;
    joined.FromChar((std::string(first->ToChar()) + "+" + last->ToChar()).c_str());
    return &joined;
}
// A text with a place for the name.
inline cTSString *__fastcall StandFormat(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group,
                                         uint32_t type)
{
    self->ConstructEmpty();
    char text[16]; // short: no allocation
    std::snprintf(text, sizeof text, "%x/%x %%s", table & 0xffff, entry & 0xffff);
    self->mString.FromChar(text);
    if (group != 0x7f549c7f || type != cTSString::kStringTableType) Log("text of " + Hex(group) + "," + Hex(type));
    return self;
}
inline std::function<bool(cIGZScriptableControlSet **)> gLoadHead; // what the script of a head does
inline bool __cdecl StandLoadHead(uint32_t instance, cIGZUnknown *argument, cIGZWinProc *procedure,
                                  cIGZScriptableControlSet **out, bool screenSized)
{
    const InFake inFake;
    Log("LoadUIScript(" + Hex(instance) + "," + Tag(argument) + "," + Tag(procedure) + "," + N(screenSized) + ")");
    return gLoadHead(out);
}

struct RowStands : Stands {
    shape::StandIn fullName{0x743aef, &ui_text::JoinFullName, &StandFullName};
    shape::StandIn format{
        0x1d0e90, static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(&cTSString::Construct),
        &StandFormat};
    shape::StandIn loadHead{0xb41b50, &LoadUIScript, &StandLoadHead};
};

// ---- The family -----------------------------------------------------------------------------------------------------

struct SimThing : Thing {
    bool adult = true, youngAdult = false, male = true, human = true;
    SimThing(const std::string &name, bool isPerson) : Thing(name)
    {
        faces[1] = this;
        if (isPerson) faces[cITSPerson::kIid] = this;
        Get(&cITSPerson::IsAdult, [this] { return adult; });
        Get(&cITSPerson::IsYoungAdult, [this] { return youngAdult; });
        Get(&cITSPerson::IsMale, [this] { return male; });
        Get(&cITSPerson::IsFemale, [this] { return !male; });
        Get(&cITSPerson::IsHuman, [this] { return human; });
    }
};

// The bridge's family.
struct Family {
    World &world;
    std::vector<SimThing *> sims;

    explicit Family(World &w) : world(w)
    {
        const InFake inFake;
        // Not a fake's body: the list belongs to the class, and so do the nodes.
        w.bridge.On(SlotOf(&cITSUIBridge::ListFamilyOnLot), 1, [this](void *, const uint32_t *a) {
            auto *const list = reinterpret_cast<cIGZUnknownList *>(a[0]);
            for (SimThing *sim : sims) list->PushBack(sim->As<cIGZUnknown>());
            return uint32_t(sims.size());
        });
    }
    // A Sim for each letter: a man (m), a woman (w), a young man (y) or woman (z), a boy (c), a pet (p), or something
    // that is not a person (?).
    void Move(const std::string &letters)
    {
        const InFake inFake;
        for (const char letter : letters) {
            SimThing &sim = world.New<SimThing>("sim" + N(sims.size()) + letter, letter != '?');
            sim.adult = letter != 'c';
            sim.youngAdult = letter == 'y' || letter == 'z';
            sim.male = letter != 'w' && letter != 'z';
            sim.human = letter != 'p';
            sims.push_back(&sim);
        }
    }
};

// ---- The head -------------------------------------------------------------------------------------------------------

inline const Entry kHeadConstructor{0x6068f5, 0, -1, &cTSWinProcCASSimChooserHead_Constructor};
inline const Entry kHeadDeleting{0x606b46, 0, 5, Code(&HA::DeletingDestructor)};

struct HeadScene : Scene<Head> {
    ControlServices services{*this};
    Family kin{*this};
    // fakes: cITSNeighborhoodInfo, cIGZWinGen, cITSWinProcThumbnail
    Thing hood{"hood"}, pictureHost{"pictureHost"}, thumbnail{"thumbnail"};
    ButtonThing simButton{"simButton", 4}, plus{"plus", 5};
    uint32_t hoodKind = 1;
    bool hostAnswers = true, named = true;

    HeadScene(difftest::Context &context, int whichSide, bool directRoute)
        : Scene(context, whichSide, directRoute, kHeadConstructor, kHeadDeleting)
    {
        const InFake inFake;
        Expect(*this, side == 0 || d->mGuid == 0, "our constructor clears the GUID");
        d->mGuid = 0;
        names[Face(12)] = "self+c";
        for (Thing *t : {&hood, &pictureHost, &thumbnail, static_cast<Thing *>(&simButton),
                         static_cast<Thing *>(&simButton.window), static_cast<Thing *>(&plus),
                         static_cast<Thing *>(&plus.window)})
            Know(*t);
        window.parent = &oldParent;
        oldParent.id = 0x55;
        services.Extend(*this, oldParent);
        gameState.Get(&cITSGameStateController::GetNeighborhoodInfo, [this] { return U(hood.get()); });
        hood.Get(&cITSNeighborhoodInfo::GetKind, [this] { return hoodKind; });
        pictureHost.Do(SlotOf(&cIGZWinGen::SetWinProc), 1, [this](const uint32_t *a) {
            Log("pictureHost.SetWinProc(" + std::string(a[0] != 0 ? "a procedure)" : "null)"));
            return Answered<bool>(hostAnswers);
        });
        thumbnail.Spy(&cITSWinProcThumbnail::SetImageKey, "SetImageKey");
        simObject.Get(&cITSObject::GetObjectId, [] { return 0xfff0u; }); // -16
        info.Do(SlotOf(&cITSObjectSelector::CopyCatalogName), 1, [this](const uint32_t *a) {
            if (named) reinterpret_cast<cIGZString *>(a[0])->FromChar("Bella");
            return Answered<bool>(named);
        });
        info.Do(SlotOf(&cITSObjectSelector::CopyCatalogDescription), 1, [](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->FromChar("Goth");
            return Answered<bool>(1);
        });
    }
    void GiveMenus()
    {
        const InFake inFake;
        window.parts[{5, cIGZWinBtn::kIID}] = &plus;
        for (const uint32_t id : {0xede6b942u, 0xede6b943u, 0xede6b944u, 0x0de6b957u})
            window.parts[{id, cIGZWinBtn::kIID}] = &NewButton("menu" + Hex(id), id, window);
    }
    // As after OnGenMessage5, with fakes in every place.
    void Come()
    {
        GiveMenus();
        d->mWindow = window.As<Win>();
        d->mButton = simButton.As<cIGZWinBtn>();
        d->mThumbnail = thumbnail.As<cITSWinProcThumbnail>();
        d->mBridge = bridge.As<cITSUIBridge>();
    }
    void Seat()
    {
        d->mPerson = person.As<cITSPerson>();
        d->mGuid = 0x51d1d5;
    }
    std::string Fields() override
    {
        std::string ids;
        for (const uint32_t id : d->mMessageIds) ids += Hex(id) + " ";
        return "ids " + ids + "guid " + Hex(d->mGuid) + " selected " + N(d->mSelected) + " thumbnail " +
               (d->mThumbnail ? "yes" : "no") + " person " + RefText(d->mPerson) + " window " + RefText(d->mWindow) +
               " button " + RefText(d->mButton) + " bridge " + RefText(d->mBridge);
    }
};

// ---- The column -----------------------------------------------------------------------------------------------------

inline const Entry kChooserConstructor{0x606888, 0, -1, &cTSWinProcCASSimChooser_Constructor};
inline const Entry kChooserDeleting{0x606b27, 0, 5, Code(&CA::DeletingDestructor)};

// A head of the column. fakes: cITSWinProcCASSimChooserHead, cIGZWinProc
struct HeadThing : Thing {
    Thing procedure;
    WindowThing window;
    bool hasWindow = true;
    explicit HeadThing(int number)
        : Thing("head" + N(number)), procedure("procedure" + N(number)), window("headWindow" + N(number), 0x7000)
    {
        faces[HeadFace::kIid] = this;
        faces[cIGZWinProc::kIid] = &procedure;
        window.width = 40 + number;
        window.height = 31 + number;
        window.left = number;
        Get(&HeadFace::GetWindow, [this] { return hasWindow ? U(window.get()) : 0u; });
        Spy(&HeadFace::SetSim, "SetSim");
        Spy(&HeadFace::SetSelected, "SetSelected");
        Spy(&HeadFace::ShowMenu, "ShowMenu");
    }
};

struct ChooserScene : Scene<Chooser> {
    ControlServices services{*this};
    Family kin{*this};
    WindowThing anchor{"anchor", 0x77};
    WindowThing *top = nullptr, *middle = nullptr, *bottom = nullptr;
    int heads = 0, scripts = 0, failingScript = -1;

    ChooserScene(difftest::Context &context, int whichSide, bool directRoute)
        : Scene(context, whichSide, directRoute, kChooserConstructor, kChooserDeleting)
    {
        const InFake inFake;
        Expect(*this, side == 0 || d->mFrameHeight == 0, "our constructor clears the frame height");
        d->mFrameHeight = 0;
        Know(anchor);
        anchor.left = 91;
        anchor.top = 402;
        window.parent = &oldParent;
        services.Extend(*this, oldParent);
        top = &NewWindow("top", 1, window);
        middle = &NewWindow("middle", 2, window);
        bottom = &NewWindow("bottom", 3, window);
        top->height = 17;
        middle->height = 60;
        middle->left = 4;
        bottom->height = 19;
        gLoadHead = [this](cIGZScriptableControlSet **out) {
            const int number = scripts++;
            New<Thing>("controls" + N(number)).HandOut(U(out));
            return number != failingScript;
        };
    }
    ~ChooserScene() override { gLoadHead = nullptr; }

    HeadThing &NewHead()
    {
        HeadThing &head = New<HeadThing>(heads++);
        Know(head.procedure);
        Know(head.window);
        return head;
    }
    void Stock(int count) // heads for the class factory to hand out
    {
        const InFake inFake;
        for (int i = 0; i < count; ++i) products[Head::kClassId].push_back(&NewHead());
    }
    // As after OnGenMessage5, with an anchor.
    void Come()
    {
        d->mWindow = window.As<Win>();
        d->mAnchor = anchor.As<Win>();
        d->mTop = top->As<Win>();
        d->mMiddle = middle->As<Win>();
        d->mBottom = bottom->As<Win>();
        d->mFrameHeight = 36;
    }
    // Cells as Update makes them; the one at `empty` has no head.
    void Fill(int count, int empty = -1)
    {
        for (int i = 0; i < count; ++i) {
            HeadThing &head = NewHead();
            Thing &cellControls = New<Thing>("cellControls" + N(i));
            Counted([&] {
                Chooser::HeadCell &cell = d->mHeads.emplace_back();
                cell.mControls = cellControls.As<cIGZScriptableControlSet>();
                if (i != empty) cell.mHead = head.As<HeadFace>();
            });
        }
    }
    std::string Fields() override
    {
        std::string cells;
        for (const Chooser::HeadCell &cell : d->mHeads) cells += RefText(cell.mControls) + ":" + RefText(cell.mHead) + " ";
        return "heads " + cells + N(d->mHeads.size()) + " frame " + N(d->mFrameHeight) + " guid " + Hex(d->mSelectedGuid) +
               " window " + RefText(d->mWindow) + " anchor " + RefText(d->mAnchor) + " pieces " + RefText(d->mTop) + " " +
               RefText(d->mMiddle) + " " + RefText(d->mBottom);
    }
};

} // namespace clothing_test
