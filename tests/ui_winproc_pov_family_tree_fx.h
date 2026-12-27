#pragma once
// The world of the family tree as one Sim sees it (tests/ui_winproc_pov_family_tree*.cpp), on the fakes of the big
// family tree's tests: its dialog with a title, two scroll bars, the highlight and the layout's properties, portraits
// with a shadow and a mark, pictures with pixels, and neighbours who are known by their person data ids.
#include "ui_winproc_family_tree_fx.h"

#include "gz/cIGZWinScrollbar2.h"
#include "ui/cIGZWinFlatRect.h"
#include "ui/cTSWinProcPOVFamilyTree.h"

namespace vacdlg {
inline const ClassFacts kPovFamilyTree{0xdc, 0x5d3566, 0x5d36cc, {{0, 0xddac20, 26}, {8, 0xddac8c, 6}}};
template <> inline const ClassFacts &FactsOf<cTSWinProcPOVFamilyTree>() { return kPovFamilyTree; }
} // namespace vacdlg

namespace povtree {

using namespace famtree;
using Pov = cTSWinProcPOVFamilyTree;

struct PovWorld;
inline PovWorld *gPov = nullptr;

constexpr uint32_t PersonDataId(uint32_t sim) { return 0x700u + sim; } // Sim's constructor

// A picture with pixels, each a word of its own: red, green, blue, alpha from the lowest byte.
struct PixelPicture : Picture {
    std::vector<uint32_t> pixels;
    bool locks = true;

    PixelPicture(const std::string &label, uint32_t w, uint32_t h, int32_t x = 0, int32_t y = 0)
        : Picture(label, w, h, x, y)
    {
        uint32_t value = 0x9e3779b9u ^ (w * 31 + h);
        for (uint32_t i = 0; i < w * h; ++i) {
            value = value * 1664525u + 1013904223u;
            pixels.push_back(value % 5 == 0 ? value & 0xffffffu : value); // some of them transparent
        }
        On<6, 1>([this](const uint32_t *a) { return Log(name + ".Lock(" + X(a[0]) + ")"), locks; });
        On<7, 1>([this](const uint32_t *a) {
            Log(name + ".Unlock(" + X(a[0]) + ") pixels " + X(Hash()));
            return true;
        });
        On<21, 2>([this](const uint32_t *a) { return At(a[0], a[1]); });
        On<22, 3>([this](const uint32_t *a) { return At(a[0], a[1]) = a[2], 0u; });
        On<32, 4>([](const uint32_t *a) {
            return (a[0] & 0xff) | (a[1] & 0xff) << 8 | (a[2] & 0xff) << 16 | (a[3] & 0xff) << 24;
        });
        On<33, 5>([](const uint32_t *a) {
            for (int i = 0; i < 4; ++i) *reinterpret_cast<uint8_t *>(a[1 + i]) = static_cast<uint8_t>(a[0] >> (8 * i));
            return true;
        });
    }
    uint32_t &At(uint32_t x, uint32_t y)
    {
        if (x >= width || y >= height) std::abort();
        return pixels[y * width + x];
    }
    uint32_t Hash() const
    {
        uint32_t hash = 2166136261u;
        for (uint32_t pixel : pixels) hash = (hash ^ pixel) * 16777619u;
        return hash;
    }
};

struct ScrollBar : PaneControl {
    ScrollBar(const std::string &label, uint32_t id) : PaneControl(label, id, cIGZWinScrollbar2::kIID)
    {
        const auto note = [this](const char *what, const uint32_t *a) {
            return Log(name + "." + what + "(" + N(static_cast<int32_t>(a[0])) + "," + N(a[1] & 0xff) + ")"), true;
        };
        On<6, 2>([note](const uint32_t *a) { return note("SetValue", a); });
        On<9, 2>([note](const uint32_t *a) { return note("SetMinValue", a); });
        On<11, 2>([note](const uint32_t *a) { return note("SetMaxValue", a); });
        On<13, 2>([note](const uint32_t *a) { return note("SetVisibleRange", a); });
        On<17, 1>([this](const uint32_t *a) {
            return Log(name + ".SetIncrement(" + N(static_cast<int32_t>(a[0])) + ")"), true;
        });
    }
};

// A window that lets a child go, and gives VisitChildren the windows of its controls.
inline void Adapt(Pane &pane)
{
    pane.On<20, 1>([&pane](const uint32_t *a) {
        Obj *const child = reinterpret_cast<Obj *>(a[0]);
        Log(pane.name + ".RemoveChild(" + child->name + ")");
        auto &children = pane.children;
        const auto found = std::find_if(children.begin(), children.end(), [child](Obj *c) { return c->win == child->win; });
        if (found == children.end()) return false;
        children.erase(found);
        --child->refs;
        child->win->parent = nullptr;
        return true;
    });
    pane.On<37, 3>([&pane](const uint32_t *a) {
        if (a[0] != kIidWin) std::abort();
        std::vector<Obj *> now;
        {
            difftest::NotCounted quiet;
            now = pane.children;
        }
        bool all = true;
        for (Obj *child : now) {
            const auto visit = reinterpret_cast<bool(__cdecl *)(void *, uint32_t, void *, void *)>(a[1]);
            all = visit(&pane, child->win->id, child->win, reinterpret_cast<void *>(a[2])) && all;
        }
        difftest::NotCounted quiet;
        std::vector<Obj *>().swap(now);
        return all;
    });
}

struct PovWorld : FamilyWorld {
    Pane title{"title", Pov::kTitle}, highlight{"highlight", Pov::kHighlight};
    ScrollBar vertical{"vertical", Pov::kVerticalScrollBar}, horizontal{"horizontal", Pov::kHorizontalScrollBar};
    std::vector<std::unique_ptr<Pane>> propertyPanes;
    std::set<uint32_t> ghosts; // Sims' ids
    bool haveTies = true;      // the neighbourhood's
    // What a portrait consists of.
    bool haveFrame = true, haveFrameImage = true, havePortrait = true, haveShadow = true, haveButton = true;
    bool buttonHasFace = true, haveMark = true, markShows = false;
    bool haveShadowPicture = true, haveThumbnails = true;
    bool haveLineClass = true;
    int madeCanvases = 0;
    Obj *thumbnailsObj = &thumbnails;

    explicit PovWorld(difftest::Context &ctx) : FamilyWorld(ctx)
    {
        gPov = this;
        neighbors.On<17, 1>([this](const uint32_t *a) {
            for (const auto &[id, neighbor] : neighborById) {
                if (static_cast<Neighbor *>(neighbor)->personDataId == a[0]) return U(neighbor);
            }
            return 0u;
        });
        globals.On<29, 0>([this](const uint32_t *) { return haveTies ? U(&allTies) : 0u; });
        uiServices.On<4, 0>([this](const uint32_t *) { return haveThumbnails ? U(&thumbnails) : 0u; });
        thumbnails.On<15, 3>([this](const uint32_t *a) {
            Log("thumbnail(" + X(a[0]) + ")");
            if (!portraitWidth) return Put(a[2], nullptr), false;
            const bool isOdd = a[0] % 2 == 1; // half of them have the window's size already
            return Make<PixelPicture>("portrait" + X(a[0]), isOdd ? portraitWidth : 41u, 43u).Query(a[1], a[2]);
        });
        thumbnails.On<23, 9>([this](const uint32_t *a) {
            Log("shadow(" + X(a[0]) + "," + N(a[1]) + "," + N(a[2]) + "," + N(a[3]) + "," + N(a[4]) + "," + N(a[7] & 0xff) +
                N(a[8] & 0xff) + ")");
            if (!haveShadowPicture) return Put(a[6], nullptr), false;
            return Make<Picture>("shadow" + X(a[0]), a[1], a[2]).Query(a[5], a[6]);
        });

        title.caption.mString = "The family of %s!";
        for (Pane *pane : {&dialog, &treeWindow}) Adapt(*pane);
        for (Obj *child : std::initializer_list<Obj *>{&title, &vertical, &horizontal}) {
            dialog.children.push_back(child);
            child->win->parent = &dialog;
        }
        FillPerson(highlight, "highlight");
        highlight.width = 77, highlight.height = 99, highlight.left = 6, highlight.top = 8;
        PutHighlightIn(&treeWindow);
        for (const Obj *object : std::initializer_list<const Obj *>{&title, &highlight, &vertical, &vertical.window,
                                                                    &horizontal, &horizontal.window}) {
            watched.push_back(object);
        }
        gLog.clear();
    }
    ~PovWorld()
    {
        difftest::NotCounted quiet;
        Pane::Forget(&dialog);
        gPov = nullptr;
    }
    void PutHighlightIn(Pane *parent)
    {
        if (highlight.parent) {
            auto &siblings = highlight.parent->win->children;
            siblings.erase(std::find(siblings.begin(), siblings.end(), &highlight));
            --highlight.refs;
        }
        highlight.parent = parent;
        if (!parent) return;
        parent->children.push_back(&highlight);
        ++highlight.refs;
    }
    void Property(const std::string &text)
    {
        difftest::NotCounted quiet;
        propertyPanes.push_back(std::make_unique<Pane>("property" + N(static_cast<int32_t>(propertyPanes.size())), 0x800u));
        propertyPanes.back()->caption.mString = text;
        propertyPanes.back()->parent = &dialog;
        dialog.children.push_back(propertyPanes.back().get());
    }

    void FillPerson(Pane &window, const std::string &label)
    {
        difftest::NotCounted quiet;
        if (haveFrame) {
            PaneBitmap &border = Make<PaneBitmap>(label + ".frame", Pov::kPersonFrame);
            if (haveFrameImage) border.image = &Make<Picture>(label + ".frameImage", 50, 70);
            window.children.push_back(&border);
        }
        if (havePortrait) {
            PaneBitmap &portrait = Make<PaneBitmap>(label + ".portrait", Pov::kPersonPortrait);
            portrait.window.width = 41, portrait.window.height = 43;
            window.children.push_back(&portrait);
        }
        if (haveShadow) {
            PaneBitmap &shadow = Make<PaneBitmap>(label + ".shadow", Pov::kPersonShadow);
            shadow.window.width = 51, shadow.window.height = 53;
            window.children.push_back(&shadow);
        }
        if (haveMark) {
            Pane &mark = Make<Pane>(label + ".mark", Pov::kHasMoreRelatives);
            mark.flags = markShows ? 1 : 0;
            window.children.push_back(&mark);
        }
        if (haveButton) {
            PaneButton &button = Make<PaneButton>(label + ".button", Pov::kPersonButton);
            if (!buttonHasFace) button.faces.erase(kIidButton), button.window.faces.erase(kIidButton);
            window.children.push_back(&button);
        }
        for (Obj *child : window.children) child->win->parent = &window;
    }
    Pane &MakePovPerson()
    {
        difftest::NotCounted quiet;
        const std::string label = "person#" + N(++madePersons);
        Pane &window = Make<Pane>(label, 0x900u);
        window.left = 3, window.top = 5;
        window.width = personWidth, window.height = personHeight;
        FillPerson(window, label);
        return window;
    }
    Sim &AddPovSim(uint16_t id)
    {
        Sim &sim = AddSim(id, 30);
        sim.On<16, 1>([this, id](const uint32_t *a) {
            if (a[0] != 0x44) std::abort();
            return 0x5a5a0ff0u | static_cast<uint32_t>(ghosts.count(id));
        });
        return sim;
    }
};

// ---- stand-ins ------------------------------------------------------------------------------------------------------

inline bool __cdecl StandPovScript(uint32_t instance, cIGZUnknown *arg, cIGZWinProc *proc, cIGZScriptableControlSet **out,
                                   bool screenSized)
{
    if (instance != Pov::kPersonScript) std::abort();
    Log("LoadUIScript(" + X(instance) + "," + (arg ? "arg" : "null") + "," + (proc ? "proc" : "null") + "," +
        N(screenSized) + ")");
    Pane *const window = &gPov->MakePovPerson();
    difftest::NotCounted quiet;
    Obj &set = gWorld->Make<Obj>("scriptSet");
    set.On<7, 1>([window](const uint32_t *a) { return U(Win::WindowOf(window->Find(a[0], true))); });
    set.On<8, 1>([window](const uint32_t *a) { return a[0] == 0 ? U(window) : 0u; });
    set.On<9, 1>([](const uint32_t *a) { return Log("scriptSet.SetOwnsWindows(" + N(a[0] & 0xff) + ")"), 0u; });
    ++set.refs;
    *out = set.As<cIGZScriptableControlSet>();
    return true;
}
inline bool __cdecl StandPovImage(uint32_t instance, uint32_t iid, void **out, uint32_t group)
{
    if (gWorld->missingImages.count(instance)) return Log("no image " + X(instance)), *out = nullptr, false;
    const bool isLine = instance == Pov::kVerticalLine || instance == Pov::kLineAbove || instance == Pov::kLineBelow;
    const PovWorld &w = *gPov;
    return gWorld
               ->Make<Picture>("image" + X(instance) + "/" + X(group), isLine ? w.lineThickness : w.cornerWidth,
                               isLine ? w.lineThickness + 1 : w.cornerHeight)
               .Query(iid, U(out)) != 0;
}
inline bool __cdecl StandPovFit(cIGZBuffer *source, uint32_t width, uint32_t height, uint32_t iid, void **out)
{
    if (!gPov->fits) return *out = nullptr, false;
    const std::string name = "fitted(" + NameOf(U(source)) + "," + N(width) + "," + N(height) + ")";
    return gWorld->Make<PixelPicture>(name, width, height, 2, 3).Query(iid, U(out)) != 0;
}
// The COM: bitmap windows and the canvas.
inline cIGZCOM *__cdecl StandPovCOM()
{
    static Obj com("com");
    com.On<3, 3>([](const uint32_t *a) {
        PovWorld &w = *gPov;
        difftest::NotCounted quiet;
        if (a[0] == cIGZWinBitmap::kClassID) {
            if (!w.haveBitmapClass) return Put(a[2], nullptr), false;
            return w.Make<PaneBitmap>("bitmap#" + N(++w.madeBitmaps), 0u).Query(a[1], a[2]);
        }
        if (a[0] != cIGZWinFlatRect::kClassID) std::abort();
        PaneControl &canvas = w.Make<PaneControl>("canvas#" + N(++w.madeCanvases), 0x700000u, cIGZWinFlatRect::kIID);
        canvas.window.left = 11, canvas.window.top = 13; // where a new window happens to be
        Adapt(canvas.window);
        canvas.On<12, 1>([&canvas](const uint32_t *b) { return Log(canvas.name + ".SetStyle(" + X(b[0]) + ")"), true; });
        return canvas.Query(a[1], a[2]);
    });
    return com.As<cIGZCOM>();
}

struct PovStands {
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624, shape::CodeOf(&GameDelete)};
    shape::CodePatch gameAtexit{0x824cbe, shape::CodeOf(&NoAtexit)};
    shape::StandIn com{0x1ae18d, &GZCOM, &StandPovCOM};
    shape::StandIn loadScript{0xb41b50, &LoadUIScript, &StandPovScript};
    shape::StandIn loadImage{0x743877, &ui_image::LoadUIImageResource, &StandPovImage};
    shape::StandIn fit{0x74206a, &ui_image::FitBuffer, &StandPovFit};
    shape::StandIn mask{0x741d03, &ui_image::ApplyAlphaMask, &StandMask};
    svcfx::AllocatorScope allocator;
};

// ---- families -------------------------------------------------------------------------------------------------------

struct Draw {
    std::mt19937 engine;
    explicit Draw(uint32_t seed) : engine(seed) {}
    int32_t In(int32_t low, int32_t high)
    {
        return low + static_cast<int32_t>(engine() % static_cast<uint32_t>(high - low + 1));
    }
    bool OneIn(int32_t n) { return In(1, n) == 1; }
    template <class T> const T &Of(const std::vector<T> &list) { return list[engine() % list.size()]; }
};

// A drawn neighbourhood: couples, some of them seen so by one side only, children of couples, of single parents and of
// two who are no couple, siblings, Sims who left the neighbourhood though others are tied to them, and Sims without any
// record of ties.
struct DrawnFamily {
    std::vector<uint16_t> ids;
    std::vector<uint16_t> gone, withoutTies;
    std::set<uint32_t> ghosts;
    struct Tie {
        uint16_t a;
        FamilyTieType aHasB;
        uint16_t b;
        bool isMutual;
        FamilyTieType bHasA;
    };
    std::vector<Tie> ties;

    DrawnFamily(Draw &draw, int32_t count)
    {
        std::vector<uint16_t> spouse(count, 0), mother(count, 0), father(count, 0);
        std::set<uint16_t> used;
        for (int32_t i = 0; i < count; ++i) {
            uint16_t id;
            do id = static_cast<uint16_t>(draw.OneIn(9) ? draw.In(0x8000, 0xfffe) : draw.In(1, 400));
            while (!used.insert(id).second);
            ids.push_back(id);
            if (draw.OneIn(5)) ghosts.insert(id);
        }
        for (int32_t i = 1; i < count; ++i) {
            const int32_t k = draw.In(0, i - 1);
            if (draw.OneIn(2) || spouse[i] || spouse[k]) continue;
            spouse[i] = ids[k], spouse[k] = ids[i];
            ties.push_back({ids[i], kFamilyTieSpouse, ids[k], !draw.OneIn(8), kFamilyTieSpouse});
        }
        for (int32_t i = 1; i < count; ++i) {
            if (draw.OneIn(5)) continue;
            const int32_t k = draw.In(0, i - 1);
            const uint16_t other = draw.OneIn(4) ? ids[draw.In(0, i - 1)] : draw.OneIn(6) ? uint16_t{0} : spouse[k];
            if (ids[k] == spouse[i] || (other && (other == spouse[i] || other == ids[i] || other == ids[k]))) continue;
            const bool isMother = draw.OneIn(2);
            mother[i] = isMother ? ids[k] : other;
            father[i] = isMother ? other : ids[k];
            if (mother[i]) ties.push_back({ids[i], kFamilyTieMother, mother[i], true, kFamilyTieChild});
            if (father[i]) ties.push_back({ids[i], kFamilyTieFather, father[i], true, kFamilyTieChild});
        }
        for (int32_t i = 0; i < count; ++i) {
            for (int32_t k = 0; k < i; ++k) {
                const bool sharesParent = (mother[i] && (mother[i] == mother[k] || mother[i] == father[k])) ||
                                          (father[i] && (father[i] == father[k] || father[i] == mother[k]));
                const bool bothWithout = !mother[i] && !father[i] && !mother[k] && !father[k] && spouse[i] != ids[k];
                if ((sharesParent && !draw.OneIn(8)) || (bothWithout && draw.OneIn(5))) {
                    ties.push_back({ids[i], kFamilyTieSibling, ids[k], true, kFamilyTieSibling});
                }
            }
            if (i > 0 && draw.OneIn(9)) gone.push_back(ids[i]);
            // The original crashes on a spouse without a record (the test files' headers).
            if (i > 0 && !spouse[i] && draw.OneIn(9)) withoutTies.push_back(ids[i]);
        }
        std::shuffle(ties.begin(), ties.end(), draw.engine);
    }
    void AddTo(PovWorld &world) const
    {
        for (uint16_t id : ids) world.AddPovSim(id);
        world.ghosts = ghosts;
        difftest::NotCounted quiet;
        for (const Tie &tie : ties) {
            world.sims.at(tie.a)->ties->SetTie(tie.aHasB, tie.b);
            if (tie.isMutual) world.sims.at(tie.b)->ties->SetTie(tie.bHasA, tie.a);
        }
        for (uint16_t id : gone) world.neighborById.erase(id);
        for (uint16_t id : withoutTies) world.sims.erase(id);
    }
    // Those still there.
    std::vector<uint32_t> PersonDataIds() const
    {
        std::vector<uint32_t> known;
        for (uint16_t id : ids) {
            if (std::find(gone.begin(), gone.end(), id) == gone.end()) known.push_back(PersonDataId(id));
        }
        return known;
    }
};

// Pictures and portraits of other sizes.
inline void Vary(Draw &draw, PovWorld &world)
{
    world.cornerWidth = draw.In(3, 30);
    world.cornerHeight = draw.In(3, 20);
    world.lineThickness = draw.In(1, 12);
    world.personWidth = draw.In(31, 90);
    world.personHeight = draw.In(20, 90);
    world.treeWindow.width = draw.In(50, 900);
    world.treeWindow.height = draw.In(50, 900);
    for (const char *key : {"kXMargin", "kYMargin", "kShadowXOffset", "kShadowYOffset"}) {
        if (draw.OneIn(3)) world.Property(std::string(key) + "=" + N(draw.In(-3, 40)));
    }
    if (draw.OneIn(3)) world.Property("kVerticalSpacing=" + N(draw.In(30, 80)));
}

// Two parents who are a couple, their three children, of whom 13 has a spouse and two children, and 13's half sibling
// 19 by the mother.
inline void SmallNeighborhood(PovWorld &w)
{
    for (uint16_t id : std::initializer_list<uint16_t>{11, 12, 13, 14, 15, 16, 17, 18, 19}) w.AddPovSim(id);
    w.Marry(11, 12);
    w.Marry(13, 16);
    for (uint16_t child : std::initializer_list<uint16_t>{13, 14, 15}) {
        w.Child(child, 11, kFamilyTieMother);
        w.Child(child, 12, kFamilyTieFather);
    }
    w.Child(19, 11, kFamilyTieMother);
    w.Siblings(13, 14), w.Siblings(13, 15), w.Siblings(14, 15);
    for (uint16_t other : std::initializer_list<uint16_t>{13, 14, 15}) w.Siblings(19, other);
    for (uint16_t child : std::initializer_list<uint16_t>{17, 18}) {
        w.Child(child, 13, kFamilyTieFather);
        w.Child(child, 16, kFamilyTieMother);
    }
    w.Siblings(17, 18);
    w.ghosts = {12};
}

// ---- the tree -------------------------------------------------------------------------------------------------------

inline std::string IdsText(const Pov::IdVector &ids)
{
    std::string text = "ids";
    for (uint32_t id : ids) text += " " + X(id);
    return text;
}

inline void LogPeople(Pov *tree)
{
    for (const auto &[id, person] : tree->mPeople) {
        Log(X(id) + "=" + X(person.mId) + " " + NameOf(U(person.mNeighbor.Get())) + " " + TiesText(person.mTies.Get()) + " in " +
            NameOf(U(person.mWindow.Get())) + (person.mWindow ? " " + RectText(person.mArea) : ""));
    }
    Log("siblings " + IdsText(tree->mSiblings) + " spouses " + IdsText(tree->mSpouses));
}

inline void LogTree(Pov *tree, PovWorld &world)
{
    LogPeople(tree);
    Log("windows " + NameOf(U(tree->mWindow)) + " " + NameOf(U(tree->mTreeWindow)) + " " + NameOf(U(tree->mCanvas.Get())) +
        " title '" + tree->mTitleFormat.mString + "' person " + X(tree->mPersonDataId) + " handlers " +
        N(static_cast<int32_t>(tree->mButtonHandlers.size())) + " properties " +
        N(static_cast<int32_t>(tree->mProperties.mProperties.size())));
    Log(world.dialog.State());
}

inline bool AttachTree(Subject<Pov> &tree, PovWorld &world)
{
    WindowMessage message{};
    return tree.Call<bool>(6, &world.dialog, &message);
}
inline bool DetachTree(Subject<Pov> &tree, PovWorld &world)
{
    WindowMessage message{};
    return tree.Call<bool>(7, &world.dialog, &message);
}
inline void OpenTree(Subject<Pov> &tree, PovWorld &world, uint32_t personDataId)
{
    tree.CallFace<void>(kFace, 5, &world.treeWindow, personDataId);
    Log("attached " + N(AttachTree(tree, world)));
}

// Runs a scenario on a tree on every route; what it left in the windows goes before the references are counted.
template <class Scenario>
void CompareTree(difftest::Context &ctx, const std::string &what, const std::string &expected,
                 const std::function<void(PovWorld &)> &tweak, Scenario scenario)
{
    Compare<Pov, PovWorld>(ctx, what, expected, tweak, [&](Subject<Pov> &tree, PovWorld &world) {
        scenario(tree, world);
        world.treeWindow.Clear();
    });
}

} // namespace povtree
