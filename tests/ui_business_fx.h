#pragma once
// The world of the windows of a Sim's own business (tests/ui_business_*.cpp): on top of the vacation dialogs' world
// (tests/ui_vacation_dialogs_fx.h) the Sims with their jobs, the business, the COM classes and the badge grid.
//
// None of the classes has hook rows for its slots: the game reaches them only through the factories. A scenario runs on an
// object the original built and on ours; the logs must be the same, and every reference must be given back.
#include "ui_vacation_dialogs_fx.h"

#include "ts/cTSBadge.h"
#include "ts/cTSNeighbor.h"
#include "ui/cITSBusinessObject.h"
#include "ui/cITSWinProcFillBar.h"
#include "ui/cTSUIWinListBox.h"
#include "ui/cTSWinProcBadgeGrid.h"
#include "ui/cTSWinProcCameraCtrl.h"
#include "ui/cTSWinSimView.h"
#include "ui/cTSWinSceneGraph.h"

#include <optional>
#include <set>

namespace vacdlg {

constexpr uint32_t kTextGroup = 0x7f96c284;
constexpr uint32_t kCommandButtonClick = 0x287259f6, kCommandListSelection = 0x1949781a;
constexpr char kLongText[] = "a text too long for the string's own buffer";

inline WindowMessage Message(uint32_t id, uint32_t param1 = 0, uint32_t param2 = 0)
{
    WindowMessage message{};
    message.id = id;
    message.param1 = static_cast<int32_t>(param1);
    message.param2 = static_cast<int32_t>(param2);
    return message;
}

// A narrow argument as the game may push it: only the low byte counts.
inline uint32_t Junk(bool value) { return 0xabcdef00u | (value ? 1u : 0u); }

// Gives a reference member an object of its own, named after it.
template <class I> void Fill(World &world, cRZAutoRefCount<I> &member, const char *name)
{
    member = world.Make<Obj>(name).template As<I>();
}

// ---- windows ---------------------------------------------------------------------------------------------------------

// A window with a caption that can be read.
struct CaptionWin : Win {
    cRZString caption;
    CaptionWin(const std::string &label, uint32_t windowId, const std::string &text = "") : Win(label, windowId), caption(text)
    {
        On<89, 0>([this](const uint32_t *) { return U(&caption); });
    }
};

// The parts of a list box that keep a key for each row, and colours.
struct KeyedListBox : ListBox {
    std::function<void()> selectionChanged = [] {};
    KeyedListBox(const std::string &label, uint32_t id) : ListBox(label, id)
    {
        On<20, 4>([this](const uint32_t *a) {
            Log(name + ".AddImageRow(" + NameOf(a[0]) + "," + N(static_cast<int32_t>(a[1])) + "," +
                N(static_cast<int32_t>(a[2])) + "," + N(a[3] & 0xff) + ")");
            difftest::NotCounted quiet;
            rows.push_back({a[2], a[1]});
            return true;
        });
        On<29, 2>([this](const uint32_t *a) {
            const auto *colors = reinterpret_cast<const uint32_t *>(a[1]);
            Log(name + ".SetRowTextColors(" + N(static_cast<int32_t>(a[0])) + "," + X(colors[0]) + "," + X(colors[1]) + "," +
                X(colors[2]) + "," + X(colors[3]) + ")");
            return true;
        });
        On<30, 2>([this](const uint32_t *a) {
            if (a[0] >= rows.size()) return false;
            std::memcpy(reinterpret_cast<void *>(a[1]), &rows[a[0]].key, 4);
            return true;
        });
        On<36, 3>([this](const uint32_t *a) {
            Log(name + ".SetCellImage(" + N(static_cast<int32_t>(a[0])) + "," + N(a[1]) + "," + NameOf(a[2]) + ")");
            return true;
        });
        const Handler select = on[41];
        On<41, 4>([this, select](const uint32_t *a) {
            select(a);
            if ((a[2] & 0xff) != 0) selectionChanged();
            return true;
        });
        Color<49>("SetHoverBgColor");
        Color<50>("SetNormalBgColor");
        Color<51>("SetDisabledBgColor");
        On<61, 0>([this](const uint32_t *) { return Log(name + ".Sort"), 0u; });
        On<62, 3>([this](const uint32_t *a) {
            const bool byName = a[2] == U(GameAddress<void>(0x6ecdb8)) ||
                                a[2] == U(reinterpret_cast<const void *>(&cTSWinSimListBox::CompareNeighborsByName));
            Log(name + ".AddSortCriterion(" + N(a[0]) + "," + N(a[1] & 0xff) + (byName ? ",by name)" : ",?)"));
            return 0u;
        });
    }
    template <int Slot> void Color(const char *what)
    {
        On<Slot, 2>([this, what](const uint32_t *a) {
            Log(name + "." + what + "(" + X(a[0]) + "," + N(a[1] & 0xff) + ")");
            return 0u;
        });
    }
};

// The frame a dialog shows a Sim's portrait in.
struct PortraitFrame {
    Win frame{"frame", 0x9000};
    Bitmap mask{"portraitMask", 0x9001}, picture{"portrait", 0x9002};
    Buffer maskImage{"portraitMaskImage", 64, 72};
    PortraitFrame()
    {
        mask.image = &maskImage;
        frame.children = {&mask, &picture};
    }
};

// ---- the Sims --------------------------------------------------------------------------------------------------------

// The tree for the fair wage gets one argument; the original leaves the other three as they are on its stack.
inline void LogFirstArgumentOnly(SimObject &object)
{
    object.On<241, 7>([&object](const uint32_t *a) {
        uint16_t first;
        std::memcpy(&first, reinterpret_cast<const void *>(a[3]), sizeof first);
        const std::string tree = reinterpret_cast<const char *>(a[2]);
        const bool answer = object.script(tree, static_cast<int16_t>(first));
        Log(object.name + ".Run(" + NameOf(a[0]) + "," + N(a[1]) + "," + tree + "," + N(first) + "," + N(a[4]) + "," + N(a[5]) +
            "," + N(a[6] & 0xff) + ")->" + N(answer));
        return answer;
    });
}

// A Sim: the neighbour, and the person and the object they have while they are on the lot.
struct Sim {
    struct NeighborWithJob : Neighbor {
        std::map<uint32_t, uint16_t> attributes;
        uint32_t secondId;
        bool isWoman = false;
        NeighborWithJob(int16_t id, uint32_t personData, const std::string &first, const std::string &last)
            : Neighbor(id, personData, first, last), secondId(0xbeef0000u | static_cast<uint16_t>(id + 1000))
        {
            Get<9>(secondId);
            On<16, 1>([this](const uint32_t *a) { return 0x7e570000u | vacdlg::Find(attributes, a[0]); });
            Get<25>(isWoman);
        }
    } neighbor;
    Obj person;
    SimObject object;
    Obj definition;
    std::map<uint32_t, uint16_t> personData;
    bool onLot = false, available = true;
    uint32_t objectId, row, guid;
    const char *title = nullptr; // what the person on the lot goes by
    Obj *trees;
    uint16_t treeAnswer = 0;

    Sim(World &world, int16_t id, const std::string &first, const std::string &last)
        : neighbor(id, 0x100u + static_cast<uint16_t>(id), first, last), person(first + ".person"), object(first + ".object"),
          definition(first + ".definition"), objectId(static_cast<uint16_t>(id) + 0x200u),
          row(0xfeed0000u | (static_cast<uint16_t>(id) + 0x300u)), guid(static_cast<uint16_t>(id) + 0x40000u),
          trees(&world.Make<Obj>(first + ".trees"))
    {
        person.On<8, 0>([this](const uint32_t *) { return U(&object); });
        person.On<10, 2>([this](const uint32_t *a) {
            return a[1] == 1 ? 0x7e570000u | vacdlg::Find(personData, a[0]) : 0x7777u;
        });
        person.Get<57>(row);
        person.On<69, 0>([this](const uint32_t *) { return U(title); });
        LogFirstArgumentOnly(object);
        object.Get<47>(objectId);
        object.On<61, 0>([this](const uint32_t *) { return U(&definition); });
        object.GetObj<89>(trees);
        object.Get<188>(available);
        object.On<19, 1>([this](const uint32_t *a) { return a[0] == 0 ? 0x7e570000u | treeAnswer : 0x6666u; });
        definition.Get<28>(guid);
        for (const Obj *part : std::initializer_list<const Obj *>{&neighbor, &neighbor.names, &person, &object, &definition})
            world.watched.push_back(part);
        world.neighborById[id] = &neighbor;
    }
    cITSNeighbor *AsNeighbor() { return neighbor.As<cITSNeighbor>(); }
    ifaces::cITSPerson *AsPerson() { return person.As<ifaces::cITSPerson>(); }
    // A career, by the GUID of its object, for the neighbour and the person both.
    void SetCareer(uint32_t careerGuid, uint16_t level)
    {
        for (auto *data : {&neighbor.attributes, &personData}) {
            (*data)[0x59] = static_cast<uint16_t>(careerGuid);
            (*data)[0x5a] = static_cast<uint16_t>(careerGuid >> 16);
            (*data)[0x39] = level;
        }
    }
    void Set(uint32_t index, uint16_t value) { neighbor.attributes[index] = personData[index] = value; }
};

// The view of a Sim in a dialog.
struct SimView : Control {
    SimView(const std::string &label, uint32_t id) : Control(label, id, cITSWinSimView::kIID)
    {
        On<5, 0>([this](const uint32_t *) { return Log(name + ".LoadProperties"), 0u; });
        On<7, 4>([this](const uint32_t *a) {
            return Log(name + ".SetOutfit(" + NameOf(a[0]) + "," + X(a[1]) + "," + N(a[2]) + "," + N(a[3] & 0xff) + ")"), 0u;
        });
        On<13, 3>([this](const uint32_t *a) {
            return Log(name + ".SetCameraTilt(" + X(a[0]) + "," + X(a[1]) + "," + N(a[2] & 0xff) + ")"), true;
        });
        On<14, 1>([this](const uint32_t *a) { return Log(name + ".RotateYaw(" + X(a[0]) + ")"), 0u; });
    }
};

// ---- COM classes -----------------------------------------------------------------------------------------------------

// A bar of the skills: what is asked of it.
struct FillBar : Obj {
    Obj procedure;
    int32_t min = 3; // not the one it is given: a bar shows its own
    explicit FillBar(const std::string &label) : Obj(label), procedure(label + ".proc")
    {
        faces[cITSWinProcStepFillBar::kIid] = this;
        procedure.On<6, 2>([](const uint32_t *) { return true; });
        procedure.On<7, 2>([](const uint32_t *) { return true; });
        On<3, 0>([this](const uint32_t *) { return U(&procedure); });
        Note<4, 1>("SetOrientation");
        Note<5, 1>("SetStyle");
        Note<6, 1>("SetMin");
        Note<7, 1>("SetMax");
        On<8, 3>([this](const uint32_t *a) {
            Log(name + ".SetValue(" + N(static_cast<int32_t>(a[0])) + "," + N(a[1] & 0xff) + "," + N(a[2] & 0xff) + ")");
            return 0u;
        });
        NoteFlag<11>("SetChanged");
        NoteFlag<12>("SetEditable");
        On<14, 1>([this](const uint32_t *a) { return Log(name + ".SetHostWindow(" + NameOf(a[0]) + ")"), 0u; });
        Get<16>(min);
        Note<25, 1>("SetStep");
    }
    template <int Slot, int Arity> void Note(const char *what)
    {
        On<Slot, Arity>([this, what](const uint32_t *a) {
            return Log(name + "." + what + "(" + N(static_cast<int32_t>(a[0])) + ")"), 0u;
        });
    }
    template <int Slot> void NoteFlag(const char *what)
    {
        On<Slot, 1>([this, what](const uint32_t *a) { return Log(name + "." + what + "(" + N(a[0] & 0xff) + ")"), 0u; });
    }
};

struct BusinessObject : Obj {
    int32_t lotNumber = 0, ownerId = 0;
    bool loaded = false;
    Obj *info = nullptr;
    std::set<uint32_t> employees; // the people's and the neighbours' addresses
    explicit BusinessObject(const std::string &label) : Obj(label)
    {
        faces[cITSBusinessObject::kIid] = this;
        Get<3>(loaded);
        Get<4>(lotNumber);
        Get<5>(ownerId);
        GetObj<6>(info);
        On<7, 1>([this](const uint32_t *a) { return employees.count(a[0]) != 0; });
        On<8, 1>([this](const uint32_t *a) { return employees.count(a[0]) != 0; });
        On<9, 1>([this](const uint32_t *a) {
            lotNumber = static_cast<int32_t>(a[0]);
            Log(name + ".Load(" + N(lotNumber) + ")");
            return loaded;
        });
        On<10, 0>([this](const uint32_t *) {
            lotNumber = 0;
            return Log(name + ".Unload"), 0u;
        });
    }
};

// ---- the world -------------------------------------------------------------------------------------------------------

struct BusinessWorld;
inline BusinessWorld *gBusiness = nullptr;

struct BusinessWorld : World {
    static constexpr int kMaxSims = 8;
    std::optional<Sim> sims[kMaxSims]; // side by side: a set of them has the same order on both sides
    int simCount = 0;
    BusinessObject business{"business"};
    std::map<uint32_t, std::function<Obj *()>> classes; // by class id: what the COM makes
    std::map<uint32_t, Obj *> objectsByGuid;
    Obj services{"simServices"}, tuning{"tuning"}, gameState{"gameState"};
    Obj *gameStateObj = &gameState;
    std::map<uint32_t, float> tuningFloats;
    cRZString gameTitle{"The Game"};
    int32_t currentLot = 7;
    uint32_t followedObject = 0;
    int badgeCount = 0;
    uint32_t propertyHost = 0;
    std::map<std::string, std::string> cameraProperties;
    uint32_t lotGroup = 0x7f000007;

    explicit BusinessWorld(difftest::Context &ctx) : World(ctx)
    {
        gBusiness = this;
        neighbors.On<16, 2>([this](const uint32_t *a) {
            return (a[1] & 0xff) == 1 ? U(vacdlg::Find(neighborById, static_cast<int32_t>(a[0]))) : 0u;
        });
        objects.On<29, 1>([this](const uint32_t *a) {
            if (a[0] == 0xfffffffbu) return U(&stackObject);
            return 0u;
        });
        objects.On<42, 1>([this](const uint32_t *a) { return U(vacdlg::Find(objectsByGuid, a[0])); });
        objects.On<43, 1>([this](const uint32_t *a) {
            for (std::optional<Sim> &sim : sims)
                if (sim && sim->neighbor.personDataId == a[0]) return sim->onLot ? U(&sim->person) : 0u;
            return 0u;
        });
        toolbar.On<38, 1>([](const uint32_t *a) { return Log("toolbar.FollowPerson(" + NameOf(a[0]) + ")"), 0u; });
        toolbar.On<41, 2>([](const uint32_t *a) {
            return Log("toolbar.SetFollowedPerson(" + NameOf(a[0]) + "," + N(a[1] & 0xff) + ")"), 0u;
        });
        toolbar.Get<43>(followedObject);
        toolbar.On<45, 0>([this](const uint32_t *) { return U(&gameTitle); });
        services.On<64, 0>([this](const uint32_t *) { return U(&tuning); });
        tuning.On<5, 2>([this](const uint32_t *a) {
            const auto found = tuningFloats.find(a[0]);
            if (found == tuningFloats.end()) return false;
            std::memcpy(reinterpret_cast<void *>(a[1]), &found->second, 4);
            return true;
        });
        globals.GetObj<23>(gameStateObj);
        gameState.Get<11>(lotGroup);
        gameState.Get<12>(currentLot);
        classes[cITSBusinessObject::kClassId] = [this] { return &business; };
        classes[cITSWinProcStepFillBar::kClassId] = [this] { return &Make<FillBar>("bar" + N(barCount++)); };
        cells.Set(0x10cc290, &services);
        cells.Set(0x10cc2a8, &gameState);
        for (const Obj *object : std::initializer_list<const Obj *>{&business, &services, &tuning, &gameState, &target,
                                                                    &stackObject, &neighbors, &objects, &main})
            watched.push_back(object);
    }
    ~BusinessWorld() { gBusiness = nullptr; }

    Sim &AddSim(int16_t id, const std::string &first, const std::string &last)
    {
        difftest::NotCounted quiet;
        if (simCount == kMaxSims) std::abort();
        return sims[simCount++].emplace(*this, id, first, last);
    }
    void WatchWindow(const Win &window)
    {
        watched.push_back(&window);
        watched.push_back(&window.gen);
    }
    void WatchControl(const Control &control)
    {
        watched.push_back(&control);
        WatchWindow(control.window);
    }
    int barCount = 0;
};

// ---- stand-ins -------------------------------------------------------------------------------------------------------

inline cIGZCOM *__cdecl StandBusinessCOM()
{
    difftest::NotCounted quiet;
    static Obj com("com");
    com.On<3, 3>([](const uint32_t *a) {
        const auto found = gBusiness->classes.find(a[0]);
        if (found != gBusiness->classes.end()) return found->second()->Query(a[1], a[2]) ? 0x5a5a5a01u : 0x5a5a5a00u;
        Log("no class " + X(a[0]));
        Put(a[2], nullptr);
        return 0x5a5a5a00u; // the game's answer is only the low byte
    });
    return com.As<cIGZCOM>();
}

inline cRZString *__cdecl StandMoney(int32_t amount)
{
    difftest::NotCounted quiet;
    static cRZString text;
    text.mString = "$" + N(amount);
    return &text;
}

inline void __cdecl StandCollectBadges(cITSNeighbor *neighbor, BadgeList *out, bool earnedOnly)
{
    Log("CollectBadgesOf(" + NameOf(U(neighbor)) + "," + N(earnedOnly) + ")");
    for (int i = 0; i < gBusiness->badgeCount; ++i) {
        cRZAutoRefCount<cITSBadge> badge;
        Fill(*gBusiness, badge, "badge");
        out->push_back(badge);
    }
}

// The badge grid has tests of its own; here is only what a dialog sees of it: the +0x160 face.
struct FakeBadgeGrid {
    uint8_t grid[0x160];
    void **face;
    int refs;
    uint8_t rest[0xc];

    static FakeBadgeGrid &Of(void *self) { return *reinterpret_cast<FakeBadgeGrid *>(static_cast<uint8_t *>(self) - 0x160); }
    static uint32_t __fastcall AddRef(void *self) { return static_cast<uint32_t>(++Of(self).refs); }
    static uint32_t __fastcall Release(void *self)
    {
        if (--Of(self).refs > 0) return static_cast<uint32_t>(Of(self).refs);
        Log("badges gone");
        ::operator delete(&Of(self));
        return 0;
    }
    static bool __fastcall Attach(void *, void *, void *window, uint32_t script)
    {
        Log("badges.Attach(" + NameOf(U(window)) + "," + X(script) + ")");
        return true;
    }
    static void __fastcall SetBadges(void *, void *, const BadgeList *badges)
    {
        Log("badges.SetBadges(" + N(static_cast<int32_t>(badges->size())) + ")");
    }
    static void __fastcall Clear(void *) { Log("badges.Clear"); }
    static void *__fastcall Construct(void *memory)
    {
        static void *table[] = {nullptr, reinterpret_cast<void *>(&AddRef), reinterpret_cast<void *>(&Release),
                                reinterpret_cast<void *>(&Attach), reinterpret_cast<void *>(&SetBadges), nullptr,
                                reinterpret_cast<void *>(&Clear)};
        auto *const self = static_cast<FakeBadgeGrid *>(memory);
        self->face = table;
        self->refs = 0;
        return memory;
    }
};
static_assert(sizeof(FakeBadgeGrid) == cTSWinProcBadgeGrid::kSize, "size");

// A dialog's property child, by the id its class asks for. Not logged: the dialogs read their properties with it, once or
// twice.
inline bool __fastcall StandReadProperties(cTSUIPropertyTable *table, void *, cIGZWin *window, uint32_t id)
{
    const std::map<std::string, std::string> *properties = nullptr;
    if (window && gWorld->haveProperties && id == gBusiness->propertyHost) properties = &gWorld->properties;
    if (window && id == cTSWinProcCameraCtrl::kPropertyHost) properties = &gBusiness->cameraProperties;
    if (!properties) {
        constexpr uint32_t kGridProperties = 0x3000; // cTSWinProcGrid's own
        if (id != kGridProperties) Log("no properties in " + X(id));
        return false;
    }
    for (const auto &property : *properties) CallSlot<void>(table, 1, property.first.c_str(), property.second.c_str());
    return true;
}

struct BusinessStands : Stands {
    shape::StandIn readProperties{0x744e87, &cTSUIPropertyTable::LoadFromChild, &StandReadProperties};
    shape::StandIn businessCom{0x1ae18d, &GZCOM, &StandBusinessCOM};
    shape::StandIn money{0x743c47, &UIMakeMoneyString, &StandMoney};
    shape::StandIn badges{0x54c7e0, &CollectBadgesOf, &StandCollectBadges};
    shape::StandIn badgeGrid{0x77e2fa, const_cast<uint8_t *>(&cTSWinProcBadgeGrid_Constructor), &FakeBadgeGrid::Construct};
};

// ---- lifetimes -------------------------------------------------------------------------------------------------------

// Runs Create (0 `rva`) on both sides: the interfaces the new object answers for, and its end with the last reference.
template <class Face>
void CheckCreate(difftest::Context &ctx, uint32_t rva, Face *(__cdecl *ours)(), uint32_t faceOffset,
                 std::initializer_list<uint32_t> iids)
{
    std::vector<std::string> logs[2];
    for (int side = 0; side < 2; ++side) {
        BusinessWorld world(ctx);
        gLog.clear();
        difftest::AllocationCounter counter;
        Face *const face = side == 0 ? ctx.Original<Face *(__cdecl *)()>(rva)() : ours();
        void *const object = reinterpret_cast<uint8_t *>(face) - faceOffset;
        Log("references " + N(static_cast<int32_t>(CallSlot<uint32_t>(face, 1))));
        for (uint32_t iid : iids) {
            void *out = reinterpret_cast<void *>(0x5a5a5a5a);
            const bool known = CallSlot<bool>(object, 0, iid, &out);
            Log(X(iid) + ": " + (known ? "at +" + N(static_cast<int32_t>(U(out) - U(object))) : "no, " + X(U(out))));
            Log("without out: " + N(CallSlot<bool>(object, 0, iid, static_cast<void **>(nullptr))));
            if (known) Log("references " + N(static_cast<int32_t>(CallSlot<uint32_t>(face, 2))));
        }
        CallSlot<uint32_t>(face, 2); // the last reference: gone
        ++ctx.cases;
        if (counter.Blocks() != 0) ctx.Fail("Create %x side %d: blocks left", rva, side);
        logs[side] = gLog;
    }
    SameLogs(ctx, "Create " + X(rva), logs[0], logs[1]);
}

template <class Place> struct Variant {
    const char *name;
    std::function<void(Place &)> tweak;
};

constexpr Route kBothRoutes[] = {Route::kOriginal, Route::kOurs};

// The deleting destructor (`slot` of the face at `faceOffset`) on both sides: what it returns, and that it frees the block for an odd flag only.
template <class T> void CheckDeleting(difftest::Context &ctx, const char *name, unsigned slot = 5, uint32_t faceOffset = 0)
{
    const ClassFacts &facts = FactsOf<T>();
    for (uint32_t flags : {0u, 1u, 2u, 3u}) {
        std::vector<std::string> original;
        for (Route route : kBothRoutes) {
            BusinessWorld world(ctx);
            gLog.clear();
            difftest::AllocationCounter counter;
            auto *const memory = static_cast<uint8_t *>(::operator new(facts.size));
            std::memset(memory, 0, facts.size);
            if (route == Route::kOriginal) {
                ctx.Original<void *(__thiscall *)(void *)>(facts.constructor)(memory);
            } else {
                ::new (static_cast<void *>(memory)) T;
            }
            bool freed;
            void *result;
            {
                difftest::FreeRecorder frees;
                result = CallSlot<void *>(memory + faceOffset, slot, flags);
                frees.Stop();
                freed = frees.Freed(memory);
            }
            Log(std::string(result == memory ? "itself" : "another") + (freed ? ", freed" : ", kept"));
            if (!freed) ::operator delete(memory);
            ++ctx.cases;
            if (counter.Blocks() != 0) ctx.Fail("%s: blocks left (%s, flags %u)", name, RouteName(route), flags);
            if (route == Route::kOriginal) original = gLog;
            else SameLogs(ctx, std::string(name) + " deleting", original, gLog);
        }
    }
}

// Either side's constructor with either side's destructor, on an object `fill` gave references to: what is let go, and
// in which order. `state` logs the new object.
template <class T>
void CheckLifetime(difftest::Context &ctx, const char *name, const std::function<void(T &, BusinessWorld &)> &fill,
                   const std::function<void(const T &)> &state)
{
    const ClassFacts &facts = FactsOf<T>();
    std::vector<std::string> expected;
    for (int way = 0; way < 4; ++way) {
        BusinessWorld world(ctx);
        gLog.clear();
        alignas(8) uint8_t memory[sizeof(T)];
        std::memset(memory, 0xcd, sizeof memory);
        difftest::AllocationCounter counter;
        if (way & 1) {
            ::new (static_cast<void *>(memory)) T;
        } else {
            ctx.Original<void *(__thiscall *)(void *)>(facts.constructor)(memory);
        }
        T &object = *reinterpret_cast<T *>(memory);
        state(object);
        fill(object, world);
        gLogReleases = true;
        if (way & 2) {
            object.~T();
        } else {
            ctx.Original<void(__thiscall *)(void *)>(facts.destructor)(memory);
        }
        gLogReleases = false;
        world.LogReferences();
        ++ctx.cases;
        if (counter.Blocks() != 0) ctx.Fail("%s: blocks left (way %d)", name, way);
        if (way == 0) {
            expected = gLog;
        } else {
            SameLogs(ctx, std::string(name) + " lifetime, way " + N(way), expected, gLog);
        }
    }
}

template <class T, class Place, class Build, class Scenario>
void CompareBoth(difftest::Context &ctx, const std::string &what, const std::string &expected, Build build, Scenario scenario)
{
    Compare<T, Place>(ctx, what, expected, build, scenario, {Route::kOriginal, Route::kOurs});
}

} // namespace vacdlg
