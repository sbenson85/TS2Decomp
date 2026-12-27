#pragma once
// The world of the live mode's job panel (tests/ui_winproc_panel_job*.cpp): on the live mode panels' world
// (tests/ui_live_panel_fx.h) a selected Sim, the panel's window with all its pages, and stand-ins on both sides for what has
// tests of its own or is not ours yet. The stand-ins log their arguments.
//
// fakes: cITSWinProcBadgeGrid, cITSUICollegeSupport, cITSLotInfo, cITSNeighborhoodGroupData
#include "ui_winproc_panel_job_parts_fx.h"

#include "gz/cGZBuffer.h"
#include "ts/cTSBadge.h"
#include "ui/ElideText.h"
#include "ui/HoverProxies.h"
#include "ui/UINameText.h"
#include "ui/cTSUIKeyboardAndMouseRouter.h"
#include "ui/cTSWinProcBadgeGrid.h"
#include "ui/cTSWinProcBusinessRewards.h"
#include "ui/cTSWinProcMajorDescriptionPopup.h"
#include "ui/cTSWinProcPanelJob.h"
#include "ui/cTSWinSceneGraph.h"

#include <cstdint>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <malloc.h>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace jobfx {
using Panel = cTSWinProcPanelJob;
using Popup = cTSWinProcMajorDescriptionPopup;

inline const ClassFacts kPanelFacts{Panel::kSize,
                                    0x6550a4,
                                    0x6551dd,
                                    {{0, Panel::kOriginalVTable, 26},
                                     {8, Panel::kOriginalFaceVTable, 16},
                                     {0x14, Panel::kOriginalPanelVTable, 7},
                                     {0x18, Panel::kOriginalTargetVTable, 4}}};
inline const ClassFacts kPopupFacts{Popup::kSize,
                                    0x655064,
                                    0x6551c1,
                                    {{0, Popup::kOriginalVTable, 30},
                                     {8, Popup::kOriginalPopupVTable, 21},
                                     {0x90, Popup::kOriginalMajorVTable, 4}}};
} // namespace jobfx

namespace vacdlg {
template <> inline const ClassFacts &FactsOf<jobfx::Panel>() { return jobfx::kPanelFacts; }
template <> inline const ClassFacts &FactsOf<jobfx::Popup>() { return jobfx::kPopupFacts; }

// The popup's constructor takes the script it is made from.
template <> inline Subject<jobfx::Popup>::Subject(difftest::Context &ctx, Route itsRoute) : route(itsRoute), mCtx(ctx)
{
    std::memset(mMemory, 0, sizeof mMemory);
    if (route == Route::kOriginal) {
        ctx.Original<void *(__thiscall *)(void *, uint32_t)>(jobfx::kPopupFacts.constructor)(mMemory, 0);
        return;
    }
    ::new (static_cast<void *>(mMemory)) jobfx::Popup(0);
    if (route != Route::kHooked) return;
    for (const FaceTable &face : jobfx::kPopupFacts.faces) {
        difftest::NotCounted quiet;
        mTables.push_back(std::make_unique<hookedtable::HookedTable>(face.rva, face.slots));
        const uint32_t word = mTables.back()->Word();
        std::memcpy(mMemory + face.offset, &word, sizeof word);
    }
}
} // namespace vacdlg

namespace jobfx {

constexpr uint32_t kIidMessageTarget = 0xe98b2f57;
constexpr uint32_t kTextGroup = 0x7f96c284;
constexpr uint32_t kCareerChanged = 0x3abe58e6, kSkillsChanged = 0x3abd2aba;
constexpr uint32_t kMouseEntered = 0x1000, kMouseLeft = 0x2000, kClicked = 0x287259f6, kBarMoved = 0x2c43a897;

struct JobWorld : SeasonsWorld {
    PlainWin window{"panel", 0x500}, outer{"outer", 0x501};
    Obj messageServer2{"messageServer2"}, target{"windowTarget"}, college{"college"}, lots{"lots"}, lotInfo{"lotInfo"};
    MajorInfo majorInfo;
    Obj *thumbnailsObj = &thumbnails, *collegeObj = &college, *majorInfoObj = &majorInfo, *lotsObj = &lots, *lotInfoObj = &lotInfo;
    Sim sim{"sim"}, otherSim{"otherSim"};
    Obj *selected = &sim;
    bool cheats = false, languagesThere = true, uiServicesThere = true;
    uint32_t languageId = 1;
    int32_t acquaintances = 2;
    cRZString placeName{"Three Lakes"};
    Canvas wholePicture{"wholePicture", 64, 48}, buttonPicture{"buttonPicture", 80, 20}, courseIcon{"courseIcon", 32, 32};
    Obj *wholePictureObj = &wholePicture, *buttonPictureObj = &buttonPicture, *courseIconObj = &courseIcon;
    // What the stand-ins answer.
    bool popupLoads = true;
    int earnedBadges = 2;
    // The COM: the bars it made, the classes it does not have, and what a new buffer is like.
    std::vector<FillBar *> bars;
    std::set<uint32_t> noClass;
    std::function<void(Canvas &)> newBuffer = [](Canvas &) {};
    int buffers = 0;
    static inline JobWorld *sWorld = nullptr;

    explicit JobWorld(difftest::Context &ctx) : SeasonsWorld(ctx)
    {
        sWorld = this;
        AddServices();
        AddSims();
        AddTexts();
        AddPanel();
        Prime(ctx);
    }
    ~JobWorld() { sWorld = nullptr; }

    void AddServices()
    {
        const Handler services = framework.on[5];
        framework.On<5, 3>([this, services](const uint32_t *a) {
            Obj *server = nullptr;
            if (a[0] == 0x441e5070 && a[1] == 0x54b7d5 && languagesThere) server = &languages;
            if (a[0] == 0x64063387 && a[1] == 0xc1085722) server = &messageServer;
            if (a[0] == 0x04fa845b && a[1] == 0x652294c7) server = &messageServer2;
            if (a[0] == 0x0bd09b0b && !uiServicesThere) return Put(a[2], nullptr), 0u;
            if (!server) return services(a);
            ++server->refs;
            Put(a[2], server);
            return 1u;
        });
        messageServer.faces[0xc1085722] = &messageServer;
        messageServer.On<5, 2>([](const uint32_t *a) { return Log("add " + NameOf(a[0]) + " " + X(a[1])), 1u; });
        messageServer.On<6, 2>([](const uint32_t *a) { return Log("remove " + NameOf(a[0]) + " " + X(a[1])), 1u; });
        // The target here is a face of the object under test.
        messageServer2.On<5, 2>([](const uint32_t *a) { return Log("add2 " + X(a[1])), 1u; });
        messageServer2.On<6, 2>([](const uint32_t *a) { return Log("remove2 " + X(a[1])), 1u; });
        globals.On<31, 0>([this](const uint32_t *) { return Al(cheats); });
        globals.On<3, 0>([](const uint32_t *) { return 0u; }); // the simulator, once it is no longer kept
        globals.GetObj<7>(lotsObj);
        lots.On<18, 1>([this](const uint32_t *a) { return a[0] == 3 ? U(lotInfoObj) : 0u; });
        lotInfo.On<20, 0>([this](const uint32_t *) { return U(&placeName); });
        languages.Get<7>(languageId);
        languages.On<38, 1>([this](const uint32_t *a) { return a[0] == 0 && languagesThere ? U(&language) : 0u; });
        language.On<9, 4>([](const uint32_t *a) {
            if (static_cast<int32_t>(a[1]) != -1 || static_cast<int32_t>(a[2]) != -1) Log("FormatTime with minutes");
            return HandText(a[3], S(a[0]) + "h");
        });
        uiServices.GetObj<4>(thumbnailsObj);
        uiServices.GetObj<10>(collegeObj);
        college.On<4, 1>([this](const uint32_t *a) { return a[0] == sim.major.guid ? U(majorInfoObj) : 0u; });
        picture = [this](uint32_t state) { return state == 1 ? wholePictureObj : state == 2 ? buttonPictureObj : nullptr; };
        thumbnails.On<60, 3>([this](const uint32_t *a) {
            const auto *const key = reinterpret_cast<const uint32_t *>(a[0]);
            Log("icon(" + X(key[0]) + "," + X(key[1]) + "," + X(key[2]) + "," + X(key[3]) + ")");
            if (courseIconObj) return courseIconObj->Query(a[1], a[2]);
            return Put(a[2], nullptr), false;
        });
        const Obj *const services2[] = {&messageServer, &messageServer2, &target,        &college,      &lots,
                                        &lotInfo,       &majorInfo,      &wholePicture, &buttonPicture, &courseIcon};
        for (const Obj *object : services2) watched.push_back(object);
    }
    void AddSims()
    {
        bridge.GetObj<9>(selected);
        bridge.On<14, 1>([this](const uint32_t *a) { return a[0] == U(&sim) ? static_cast<uint32_t>(acquaintances) : 77u; });
        sim.Watch(*this);
        otherSim.objectId = 0xffd8; // -40
        otherSim.careerName = "Crime";
        otherSim.Watch(*this);
        sim.data[0x1f] = 21; // the neighbour
        sim.data[0x3d] = 5;  // the family
        const uint16_t points[][2] = {{10, 100}, {12, 200}, {11, 300}, {17, 400}, {18, 500}, {15, 600}, {9, 999}};
        for (const auto &[index, value] : points) sim.data[index] = value;
        AddFamily(5, 5, 4);
        AddNeighbor(21, 0x100, "Ada", "Love").On<41, 0>([](const uint32_t *) { return 1u; });
    }
    void AddFamily(int32_t key, uint32_t id, uint32_t friends)
    {
        Family &family = Make<Family>("family" + N(key), std::vector<uint32_t>{}, 0u);
        family.On<41, 0>([id](const uint32_t *) { return id; });
        family.On<61, 0>([friends](const uint32_t *) { return friends; });
        familyById[key] = &family;
    }
    void AddTexts()
    {
        const struct {
            uint16_t table, entry;
            const char *text;
        } texts[] = {
            {0x88, 0xc, "%s days off"},
            {0x89, 0xc, "%s to %s"},
            {0x89, 0xe, "work %s-%s, car %s"},
            {0x89, 0x12, "school %s-%s, bus %s"},
            {0x89, 0x13, "%s: %s"},
            {0x89, 0x14, "has %s friends"},
            {0x89, 0x15, "needs %s"},
            {0x89, 0x16, "job performance"},
            {0x89, 0x1d, "retired"},
            {0x8b, 3, "school grade"},
            {200, 1, "freshman"},
            {200, 3, "sophomore"},
            {200, 5, "junior"},
            {200, 7, "senior"},
            {200, 9, "%d.%d"},
            {200, 0xa, "final"},
            {200, 0xb, "honours"},
            {200, 0xc, "high honours"},
            {200, 0xd, "highest honours"},
            {200, 0xe, "with %s"},
            {200, 0x15, "exam %s-%s"},
            {200, 0x16, "of %s"},
            {200, 0x19, "a %s"},
            {200, 0x1a, "graduate"},
            {200, 0x22, "0.5,4.0,2.5"},
            {200, 0x25, "no grades"},
        };
        for (const auto &text : texts) Text_(kTextGroup, text.table, text.entry, text.text);
        for (uint16_t entry = 1; entry <= 7; ++entry) Text_(kTextGroup, 0x88, entry, "skill " + N(entry));
        for (uint16_t entry = 6; entry <= 0x12; ++entry) Text_(kTextGroup, 0x8b, entry, "grade " + N(entry));
    }
    // FormatMajorName (0x722428) keeps its phrase and its answer in statics: both sides have them before anything counts.
    static void Prime(difftest::Context &ctx)
    {
        const cRZString longName("a name that no other one here is longer than");
        for (const Route route : {Route::kOriginal, Route::kHooked})
            CallFree<const cRZString *>(ctx, route, 0x722428, static_cast<const cIGZString *>(&longName));
    }

    void Watch(const Win &w)
    {
        watched.push_back(&w);
        watched.push_back(&w.gen);
    }
    // A child of `parent`, made and counted with the rest.
    Win &AddWin(Win &parent, const std::string &label, uint32_t id)
    {
        Win &child = Make<PlainWin>(label, id);
        Watch(child);
        child.parent = &parent;
        parent.children.push_back(&child);
        return child;
    }
    template <class T> T &AddControl(Win &parent, const std::string &label, uint32_t id)
    {
        T &child = Make<T>(label, id);
        Watch(child.window);
        child.window.parent = &parent;
        parent.children.push_back(&child);
        return child;
    }
    // The control or window at the end of a path of ids from the panel's window.
    Obj &At(std::initializer_list<uint32_t> path)
    {
        Obj *at = &window;
        for (const uint32_t id : path) {
            at = at->win->Find(id, false);
            if (!at) std::abort();
        }
        return *at;
    }
    Win &WinAt(std::initializer_list<uint32_t> path) { return *At(path).win; }
    // Has every window from `parent` down visible, so that all that is hidden shows in the log.
    static void ShowAll(Win &parent)
    {
        parent.flags |= 1;
        for (Obj *child : parent.children) ShowAll(*child->win);
    }
    // Takes the child `id` of the window at `path` away.
    void Remove(std::initializer_list<uint32_t> path, uint32_t id)
    {
        std::vector<Obj *> &children = WinAt(path).children;
        if (std::erase_if(children, [id](const Obj *child) { return child->win->id == id; }) != 1) std::abort();
    }
    void RemoveBridge() { bridgeObj = nullptr; }
    // Services that are neither kept nor to be had from the framework.
    void RemoveGlobals() { cells.Set(0x10cc288, nullptr); }
    void RemoveSimulator() { cells.Set(0x10cc2ac, nullptr); }
    void RemoveUIServices() { cells.Set(0x10cc2a0, nullptr), uiServicesThere = false; }

    void AddDays(Win &page, const std::string &label)
    {
        Win &week = AddWin(page, label + ".days", 0x47e74b6e);
        for (uint32_t i = 0; i < 7; ++i) AddControl<PanelButton>(week, label + ".day" + S(i), 0x0c1fc411 + i);
        AddControl<PanelButton>(week, label + ".noDay", 0x0c1fc418); // the id after theirs
        AddWin(week, label + ".today", 0x0c1fc421).width = 5;
    }
    void AddJobPage(Win &parent, const std::string &label, uint32_t id)
    {
        Win &page = AddWin(parent, label, id);
        AddControl<PanelBitmap>(page, label + ".picture", 0x4c2d86df);
        AddControl<PanelButton>(page, label + ".pictureButton", 0xccc728cd);
        AddControl<PanelButton>(page, label + ".title", 0x77e74b47);
        AddControl<PanelButton>(page, label + ".hours", 0x27e74b64);
        AddWin(page, label + ".salary", 0x47e74b6d);
        AddControl<PanelText>(page, label + ".timeOff", 0xec2cfcfd);
        AddDays(page, label);
    }
    void AddSchoolPage(Win &parent, const std::string &label, uint32_t id)
    {
        Win &page = AddWin(parent, label, id);
        AddControl<PanelButton>(page, label + ".hours", 0xac2d3a85);
        AddWin(page, label + ".grade", 0xec2d3bba);
        AddWin(page, label + ".name", 0x0db4b9d5);
        AddControl<PanelBitmap>(page, label + ".picture", 0x0db4b9d6);
        AddControl<PanelButton>(page, label + ".pictureButton", 0x0db4b9d7);
        AddDays(page, label);
    }
    void AddPensionPage(Win &parent, const std::string &label, uint32_t id)
    {
        Win &page = AddWin(parent, label, id);
        AddWin(page, label + ".formerJob", 0x2d0a50a7);
        AddWin(page, label + ".amount", 0x2d0a50a6);
    }
    void AddStudies(Win &parent, const std::string &label, uint32_t id)
    {
        const struct {
            uint32_t id;
            const char *name;
        } windows[] = {{0x2ea70171, "majorName"},    {0x2ea70172, "year"},           {0x2ea70173, "gradePoints"},
                       {0x2ea70174, "task"},         {0x2ea70176, "finalGrade"},     {0x2ea70178, "grade"},
                       {0x2ea70186, "popupAnchor"},  {0x2ea70183, "classBarHost"},   {0x2ea7018a, "oldClassBarHost"}};
        Win &studies = AddWin(AddWin(parent, label, id), label + ".studies", 0x2ea70169);
        AddControl<PanelBitmap>(studies, label + ".majorPicture", 0x2ea70170);
        for (const auto &child : windows) AddWin(studies, label + "." + child.name, child.id);
        AddControl<PanelButton>(studies, label + ".examHours", 0x2ea70175);
        AddControl<PanelButton>(studies, label + ".finalGradeButton", 0x2ea70177);
        const auto place = [](Win &w, int32_t left, int32_t top, int32_t width, int32_t height) {
            w.left = left, w.top = top, w.width = width, w.height = height;
        };
        place(AddWin(studies, label + ".scoreScale", 0x2ea70180), 5, 6, 10, 211);
        place(AddWin(studies, label + ".semesters", 0x2ea70181), 30, 20, 24, 163);
        place(AddWin(studies, label + ".shown1", 0x2ea70184), 30, 100, 24, 40);
        place(AddWin(studies, label + ".next1", 0x2ea70189), 31, 90, 24, 50);
        place(AddWin(studies, label + ".shown2", 0x2ea70182), 32, 101, 24, 40);
        place(AddWin(studies, label + ".next2", 0x2ea70188), 33, 91, 24, 50);
        place(AddControl<Animation>(studies, label + ".animation", 0x2ea70187).window, 26, 80, 32, 110);
        AddImage(studies, label + ".lines", 0x2ea70185, 24, 2);
        AddImage(studies, label + ".passMark", 0x2ecd4029, 8, 5);
        AddImage(studies, label + ".failing", 0x6ece8347, 30, 18);
        AddImage(studies, label + ".passing", 0x8ece8354, 27, 15);
    }
    void AddImage(Win &parent, const std::string &label, uint32_t id, uint32_t width, uint32_t height)
    {
        AddControl<PanelBitmap>(parent, label, id).image = &Make<Canvas>(label + ".image", width, height);
    }
    void AddPanel()
    {
        window.faces[kIidMessageTarget] = &target;
        window.parent = &outer;
        for (PlainWin *w : {&window, &outer}) {
            w->flags = 1;
            Watch(*w);
        }
        AddWin(window, "toddler", 0xa1);
        AddSchoolPage(window, "child", 0xa2);
        Win &teen = AddWin(window, "teen", 0xa3);
        AddSchoolPage(teen, "schoolOnly", 0xb1);
        AddSchoolPage(teen, "schoolTab", 0xb2);
        AddJobPage(teen, "jobTab", 0xb3);
        AddControl<PanelButton>(teen, "schoolButton", 0xb4);
        AddControl<PanelButton>(teen, "jobButton", 0xb5);
        AddJobPage(window, "job", 0xa4);
        AddWin(window, "noJob", 0xa5);
        Win &skills = AddWin(window, "skills", 0xa6);
        for (uint32_t i = 0; i < 7; ++i) {
            Win &host = AddWin(skills, "skill" + S(i), 0x4bdeff01 + i);
            host.width = 250;
            AddWin(host, "needed" + S(i), 5).top = 3;
        }
        AddWin(skills, "noSkill", 0x4bdeff08); // the id after theirs
        AddControl<PanelButton>(AddWin(window, "performance", 0xa7), "performanceButton", 0x0c1fc419);
        Win &friends = AddWin(window, "friends", 0xa8);
        AddWin(friends, "hasFriends", 0x4c3cc65c);
        AddWin(friends, "needsFriends", 0x4c3cc65d);
        Win &pensioner = AddWin(window, "pensioner", 0xa9);
        AddPensionPage(pensioner, "pensionOnly", 0xc1);
        AddPensionPage(pensioner, "pensionTab", 0xc2);
        AddJobPage(pensioner, "oldJobTab", 0xc3);
        AddControl<PanelButton>(pensioner, "pensionButton", 0xc4);
        AddControl<PanelButton>(pensioner, "oldJobButton", 0xc5);
        AddStudies(window, "student", 0xaa);
        AddStudies(window, "graduate", 0xab);
        Win &badges = AddWin(window, "badges", 0xae);
        badges.flags = 1;
        AddWin(badges, "tooYoung", 0xf0aeab42);
        AddWin(badges, "noBadges", 0xf0aeab43);
        AddControl<PanelButton>(window, "skillsButton", 0x506e0940);
        AddControl<PanelButton>(window, "badgesButton", 0x506e0941);
        for (uint32_t id : {0x8cb609abu, 0xd06e0e91u, 0x306e0ef1u, 0x8cb609acu, 0xd06e0e90u, 0x306e0ef0u})
            AddWin(window, "look" + X(id), id);
    }

    uint32_t MakeObject(uint32_t classId, uint32_t iid, uint32_t out)
    {
        Log("create " + X(classId) + " " + X(iid));
        Put(out, nullptr);
        if (noClass.count(classId)) return Al(false);
        Obj *object = nullptr;
        if ((classId == 0x4bdf049e && iid == 0x6bdf04ba) || (classId == 0xcc30c4fb && iid == 0xcc30c503)) {
            FillBar &bar = Make<FillBar>("bar" + S(static_cast<uint32_t>(bars.size())));
            bar.image = &Make<Canvas>(bar.name + ".image", 21u, 24u);
            difftest::NotCounted quiet;
            bars.push_back(&bar);
            object = &bar;
        } else if (classId == cGZBuffer::kClassId && iid == cIGZBuffer::kIid) {
            Canvas &buffer = Make<Canvas>("buffer" + N(buffers++), 0u, 0u);
            newBuffer(buffer);
            object = &buffer;
        }
        if (!object) std::abort(); // a class no test expects
        ++object->refs;
        Put(out, object);
        return Al(true);
    }
};

// Leaves out what a scenario did so far.
inline void ForgetLog()
{
    difftest::NotCounted quiet;
    gLog.clear();
}

inline WindowMessage Message(uint32_t id, uint32_t param1 = 0, uint32_t param2 = 0)
{
    WindowMessage message{};
    message.id = id;
    message.param1 = static_cast<int32_t>(param1);
    message.param2 = static_cast<int32_t>(param2);
    return message;
}

// ---- stand-ins -------------------------------------------------------------------------------------------------------

inline cIGZCOM *__cdecl StandCOM()
{
    static Obj com("com");
    com.On<3, 3>([](const uint32_t *a) { return JobWorld::sWorld->MakeObject(a[0], a[1], a[2]); });
    return com.As<cIGZCOM>();
}
inline cRZString *__cdecl StandMoney(int32_t amount)
{
    difftest::NotCounted quiet;
    static cRZString text;
    text.mString = "$" + N(amount);
    return &text;
}
inline void __cdecl StandElide(cRZString *text, uint32_t fontId, int32_t width, int32_t height, bool wrap)
{
    difftest::NotCounted quiet;
    Log("ElideText('" + std::string(text->ToChar()) + "'," + X(fontId) + "," + N(width) + "," + N(height) + "," + N(wrap) + ")");
    text->Copy(cRZString("cut")); // short enough to stay in the string
}
inline bool __cdecl StandInstallHover(cIGZWin *window)
{
    Log("InstallHoverProxies(" + NameOf(U(window)) + ")");
    return true;
}
inline void __fastcall StandAttachRouter(cTSUIKeyboardAndMouseRouter *router, void *, void *window)
{
    Log("router.Attach(" + NameOf(U(window)) + ") for " + NameOf(U(router->mTarget)) + ", references " +
        N(static_cast<int32_t>(vtpair::WordAt(router, 4))));
}
inline void __cdecl StandCollectBadges(cITSNeighbor *neighbor, BadgeList *out, bool earnedOnly)
{
    Log("CollectBadgesOf(" + NameOf(U(neighbor)) + "," + N(earnedOnly) + ") on " + N(static_cast<int32_t>(out->size())));
    for (int i = 0; i < JobWorld::sWorld->earnedBadges; ++i)
        out->push_back(cRZAutoRefCount<cITSBadge>(JobWorld::sWorld->Make<Obj>("badge" + N(i)).As<cITSBadge>()));
}

// The badge grid and the dialog with the business rewards, which are not ours yet: objects of the size they are made with,
// whose face counts and logs.
struct UnownedFace {
    const void *const *table;
    int32_t references;
};
template <size_t kSize, size_t kFace> void DeleteUnowned(UnownedFace *face)
{
    ::operator delete(reinterpret_cast<uint8_t *>(face) - kFace);
}
inline uint32_t __fastcall FaceAddRef(UnownedFace *face) { return static_cast<uint32_t>(++face->references); }
template <size_t kSize, size_t kFace> uint32_t __fastcall FaceRelease(UnownedFace *face)
{
    if (--face->references != 0) return static_cast<uint32_t>(face->references);
    Log("object of " + X(kSize) + " gone");
    DeleteUnowned<kSize, kFace>(face);
    return 0;
}
inline void __fastcall GridAttach(UnownedFace *, void *, void *host, uint32_t script)
{
    Log("grid.Attach(" + NameOf(U(host)) + "," + X(script) + ")");
}
inline void __fastcall GridSetBadges(UnownedFace *, void *, BadgeList *badges)
{
    std::string line = "grid.SetBadges(";
    for (const auto &badge : *badges) line += " " + NameOf(U(badge.Get()));
    Log(line + ")");
}
inline void __fastcall RewardsSetNeighbor(UnownedFace *, void *, int32_t id) { Log("rewards.SetNeighbor(" + N(id) + ")"); }
inline void __fastcall RewardsOpen(UnownedFace *face) { Log("rewards.Open, references " + N(face->references)); }

template <size_t kSize, size_t kFace> void *StartUnowned(void *memory, const char *what, const void *const *table)
{
    Log(std::string("new ") + what + ", " + X(static_cast<uint32_t>(_msize(memory))) + " bytes");
    std::memset(memory, 0xcd, kSize);
    *reinterpret_cast<UnownedFace *>(static_cast<uint8_t *>(memory) + kFace) = {table, 0};
    return memory;
}
inline void *__fastcall StandNewGrid(void *memory)
{
    static const void *const table[] = {nullptr, reinterpret_cast<void *>(&FaceAddRef),
                                        reinterpret_cast<void *>(&FaceRelease<0x174, 0x160>),
                                        reinterpret_cast<void *>(&GridAttach), reinterpret_cast<void *>(&GridSetBadges)};
    return StartUnowned<0x174, 0x160>(memory, "badge grid", table);
}
inline void *__fastcall StandNewRewards(void *memory)
{
    static const void *table[28] = {nullptr, reinterpret_cast<void *>(&FaceAddRef),
                                    reinterpret_cast<void *>(&FaceRelease<0xf8, 0>)};
    table[26] = reinterpret_cast<void *>(&RewardsSetNeighbor);
    table[27] = reinterpret_cast<void *>(&RewardsOpen);
    return StartUnowned<0xf8, 0>(memory, "business rewards", table);
}

using PopupFace = cITSWinProcPopup;
inline bool __fastcall StandPopupLoad(PopupFace *face)
{
    Log("popup.LoadWindow " + X(CallSlot<uint32_t>(static_cast<cTSWinProcPopup *>(face), 25)));
    return JobWorld::sWorld->popupLoads;
}
inline bool __fastcall StandPopupDestroy(PopupFace *) { return Log("popup.DestroyWindow"), true; }
inline void __fastcall StandPopupHide(PopupFace *) { Log("popup.Hide"); }
inline std::string PopupParent(PopupFace *face)
{
    return " in " + NameOf(U(static_cast<cTSWinProcPopup *>(face)->mParentWindow.mObject));
}
inline void __fastcall StandPopupShow(PopupFace *face) { Log("popup.Show" + PopupParent(face)); }
inline void __fastcall StandPopupAnchor(PopupFace *, void *, int32_t x, int32_t y, uint32_t width)
{
    Log("popup.SetAnchorPosition(" + N(x) + "," + N(y) + "," + S(width) + ")");
}
inline void __fastcall StandPopupAvoid(PopupFace *, void *, const int32_t *rect)
{
    Log("popup.SetAvoidRect(" + RectText(U(rect)) + ")");
}
inline void __fastcall StandPopupRequest(PopupFace *face, void *, void *window, uint32_t delay)
{
    Log("popup.RequestShow(" + NameOf(U(window)) + "," + S(delay) + ")" + PopupParent(face));
}
inline void __fastcall StandPopupLayout(cTSWinProcPopup *) { Log("popup.UpdateLayout"); }

// A virtual member of a base class on both sides: the image's code, the body in our table, and what the hook row installs
// (an adapter that may have the body in it).
template <class Stand> struct BaseStand {
    shape::CodePatch image, ours, hooked;
    BaseStand(uint32_t rva, const void *ourTable, int slot, Stand *stand)
        : image(rva, shape::CodeOf(stand)), ours(static_cast<void *const *>(ourTable)[slot], shape::CodeOf(stand)),
          hooked(Replacement(rva), shape::CodeOf(stand))
    {
    }
    static void *Replacement(uint32_t rva)
    {
        const HookSpec *const row = hookedtable::HookAt(rva);
        if (!row) std::abort();
        return const_cast<void *>(reinterpret_cast<const void *>(row->replacement));
    }
};

struct JobStands {
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624, shape::CodeOf(&GameDelete)};
    shape::CodePatch gameAtexit{0x824cbe, shape::CodeOf(&NoAtexit)};
    shape::StandIn com{0x1ae18d, &GZCOM, &StandCOM};
    shape::StandIn formatInteger{0x743d7e, &FormatIntegerLocalized, &StandFormatInteger};
    shape::StandIn money{0x743c47, &UIMakeMoneyString, &StandMoney};
    shape::StandIn elide{0x74190e, &ui_text::ElideText, &StandElide};
    shape::StandIn badges{0x54c7e0, &CollectBadgesOf, &StandCollectBadges};
    shape::StandIn hover{0x744829, &hover_proxies::Install, &StandInstallHover};
    shape::StandIn router{0x741eff, &cTSUIKeyboardAndMouseRouter::Attach, &StandAttachRouter};
    shape::StandIn newGrid{0x77e2fa, &cTSWinProcBadgeGrid_Constructor, &StandNewGrid};
    shape::StandIn newRewards{0x77c6b4, &cTSWinProcBusinessRewards_Constructor, &StandNewRewards};
    svcfx::AllocatorScope allocator;

    const void *const table = cTSWinProcPopup::OwnVTable(), *const face = cTSWinProcPopup::OwnFaceVTable();
    BaseStand<decltype(StandPopupLayout)> layout{0x74904d, table, 28, StandPopupLayout};
    BaseStand<decltype(StandPopupLoad)> load{0x748f02, face, 3, StandPopupLoad};
    BaseStand<decltype(StandPopupDestroy)> destroy{0x748f39, face, 4, StandPopupDestroy};
    BaseStand<decltype(StandPopupHide)> hide{0x748fa8, face, 5, StandPopupHide};
    BaseStand<decltype(StandPopupShow)> show{0x7495da, face, 6, StandPopupShow};
    BaseStand<decltype(StandPopupAnchor)> anchor{0x74955a, face, 8, StandPopupAnchor};
    BaseStand<decltype(StandPopupAvoid)> avoid{0x7495a7, face, 10, StandPopupAvoid};
    BaseStand<decltype(StandPopupRequest)> request{0x74965d, face, 16, StandPopupRequest};
};

// ---- scenarios -------------------------------------------------------------------------------------------------------

template <class T> struct Calls {
    difftest::Context &ctx;
    Subject<T> &subject;
    JobWorld &world;
    T *operator->() { return subject.get(); }
    template <class R, class... A> R Rva(uint32_t rva, A... a) { return CallRva<R>(ctx, subject.route, rva, subject.get(), a...); }
    template <class R, class... A> R Slot(unsigned slot, A... a) { return subject.Call<R>(slot, a...); }
    template <class R, class... A> R Face(uint32_t offset, unsigned slot, A... a)
    {
        return subject.CallFace<R>(offset, slot, a...);
    }
    // The page at `path` as a function's argument.
    void *Page(std::initializer_list<uint32_t> path) { return &world.WinAt(path); }
    uint32_t Attach(Win *window) { return Slot<uint32_t>(6, static_cast<void *>(window), static_cast<void *>(nullptr)); }
    uint32_t Detach(Win *window) { return Slot<uint32_t>(7, static_cast<void *>(window), static_cast<void *>(nullptr)); }
    uint32_t Send(uint32_t slot, Win *window, WindowMessage message)
    {
        return Slot<uint32_t>(slot, static_cast<void *>(window), &message);
    }
};
using PanelCalls = Calls<Panel>;
using PopupCalls = Calls<Popup>;

using Tweak = std::function<void(JobWorld &)>;
inline const Tweak kAsItIs = [](JobWorld &) {};

template <class T, class Scenario>
void Run(difftest::Context &ctx, const std::string &what, const std::string &expected, const Tweak &tweak, Scenario scenario)
{
    Compare<T, JobWorld>(ctx, what, expected, tweak, [&](Subject<T> &subject, JobWorld &world) {
        Calls<T> call{ctx, subject, world};
        scenario(call, world);
    });
}

// The panel, attached, with a Sim of which nothing has been shown yet.
inline void Start(PanelCalls &call, JobWorld &world)
{
    call.Attach(&world.window);
    call->mPerson = world.sim.As<cITSPerson>();
    ForgetLog();
}

// What the panel holds and remembers.
inline void LogPanel(PanelCalls &call)
{
    const auto name = [](auto &held) { return NameOf(U(held.Get())); };
    std::string line = "window " + NameOf(U(call->GetSecond())) + ", person " + name(call->mPerson) + ", bars";
    for (auto &bar : call->mSkillBars) line += " " + name(bar);
    line += ", performance " + name(call->mPerformanceBar) + ", class " + name(call->mClassBar) + "/" +
            name(call->mOldClassBar) + " from " + name(call->mClassBarImage) + ", lines " + name(call->mSemesterLines) + "/" +
            name(call->mSemesterLine) + ", images " + name(call->mFailingImage) + "/" + name(call->mPassingImage);
    line += (call->mMajorDescription ? ", description" : "");
    line += (call->mBadgeGrid ? ", grid" : "");
    line += ", tabs " + N(call->mTeenTab) + "/" + N(call->mPensionerTab) + ", text " + N(call->mShowsCustomText) + " '" +
            call->mCustomText.ToChar() + "', performance " + N(call->mShownPerformance);
    Log(line);
}

// QueryInterface through every face: what it hands out, and the count that goes with it.
template <class T> void CheckInterfaces(difftest::Context &ctx, std::initializer_list<uint32_t> iids)
{
    Run<T>(ctx, "interfaces", " true +", kAsItIs, [&](Calls<T> &call, JobWorld &) {
        call.template Slot<uint32_t>(1); // never down to none: that deletes it
        for (const FaceTable &face : FactsOf<T>().faces) {
            for (const uint32_t iid : iids) {
                void *out = &call;
                const uint32_t found = call.template Face<uint32_t>(face.offset, 0, iid, &out);
                Log(X(face.offset) + ": " + X(iid) + " " + B(found) +
                    ((found & 0xff) ? " +" + X(U(out) - U(call.subject.get())) : "") + ", " +
                    S(call.template Face<uint32_t>(face.offset, 1)));
                call.template Face<uint32_t>(face.offset, 2);
                if ((found & 0xff) != 0) call.template Face<uint32_t>(face.offset, 2);
            }
            for (const uint32_t iid : iids)
                Log("none " + B(call.template Face<uint32_t>(face.offset, 0, iid, static_cast<void **>(nullptr))));
        }
    });
}

} // namespace jobfx
