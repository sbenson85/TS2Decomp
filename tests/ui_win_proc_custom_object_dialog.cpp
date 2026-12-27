// cTSWinProcCustomObjectDialog (src/ui/cTSWinProcCustomObjectDialog.h; lane 261224zf): the original and ours over one
// fake world. Each seed draws a world (settings, properties, packages, what the window finds) and a run of operations;
// each side builds its dialog in the same storage, runs them and logs every call on the fakes plus the object's state.
// The original's dialog carries the game's vtable and ours ours, so virtual calls run the side's own code; the helpers
// without a slot are called at their RVAs and through our adapters. On odd seeds our slots are entered through the hook
// adapters too, on even ones through the compiler's vtable.
#include "app/AppInit.h"
#include "code_patch.h"
#include "difftest.h"
#include "fuzz_helpers.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZAny.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cIGZWinProc.h"
#include "impfx.h"
#include "rz/MiscHelpersA.h"
#include "ts/cTSString.h"
#include "ui/GZWinHelpers.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSWinProcCustomObjectDialog.h"
#include "ui_world_fx.h"
#include "vt_pairs.h"

#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace {

using cc_test::CallSlot;
using cc_test::cfx::Fake;
using cc_test::cfx::gLog;
using cc_test::cfx::Hex;
using cc_test::cfx::Log;
using Dialog = cTSWinProcCustomObjectDialog;
using Adapters = cTSWinProcCustomObjectDialogAdapters;

const vtpair::Entry kPairs[] = {
    {"cTSWinProcCustomObjectDialog+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
};
REGISTER_VT_PAIRS(kPairs);

constexpr uint32_t kCtorRva = 0x769d5b, kDtorRva = 0x769dd7;
constexpr uint32_t kReadSettingsRva = 0x769efe, kSetUpListRva = 0x76a37d, kBuildDetailsRva = 0x76a4c3;
constexpr uint32_t kShowDetailsRva = 0x76af47, kCompareRowsRva = 0x76ae88;
// The bodies the original's side reaches through its vtable.
constexpr struct {
    uint32_t slot, rva;
} kSlots[] = {{5, 0x769edc},  {6, 0x76b1e0},  {7, 0x76b6bf},  {13, 0x76b64a},
              {25, 0x76b531}, {26, 0x76adbc}, {27, 0x76b05c}, {28, 0x76acbf}};

uint32_t U(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }
template <class T> T *P(uint32_t v) { return reinterpret_cast<T *>(static_cast<uintptr_t>(v)); }
std::string N(uint32_t v) { return std::to_string(v); }
std::string S(int32_t v) { return std::to_string(v); }

// ---- the drawn world --------------------------------------------------------------------------------------------------

struct PackageSpec {
    std::string name;
    bool flag = false;
    std::vector<std::string> lists[4];
    struct Entry {
        uint32_t kind, detail;
        std::string text[3];
    };
    std::vector<Entry> entries;
};

struct Config {
    bool haveWinMgr, haveCtrlMgr, haveFont, haveDefaultFont, haveMain, propsLoad, listFound, listQueried;
    bool scriptLoads, haveScriptSet, haveScriptWindow, haveParent, hostFound, hostTakes;
    bool haveIcon, scaled, haveDetailsText, haveEdit, fileOpens;
    bool disable, disabled, verbose, haveDisableKey, haveDisabledKey, haveVerboseKey;
    uint32_t iconWidth, iconHeight, rowHeight, listRowHeight, listHeight, listWidth, modalResult, topRow, rowKey;
    int32_t selectedRow, mainWidth, mainHeight, windowWidth, windowHeight;
    std::vector<PackageSpec> packages;
};

std::string Word(std::mt19937 &rng)
{
    static const char *const kWords[] = {"", "a", "chair", "Downloads", "sofa.package", "a much longer name than the short buffer",
                                         "x y", "Lamp%d"};
    return kWords[rng() % 8];
}

std::string Path(std::mt19937 &rng)
{
    static const char *const kPaths[] = {"C:\\Downloads\\chair.package", "C:\\Downloads\\Chair.package", "chair.package",
                                         "dir/sub/a very long package name in here.package", "D:\\a.b.c", "plain", "noname\\",
                                         "zzz.package", "Alpha.package", ""};
    return kPaths[rng() % 10];
}

Config Draw(std::mt19937 &rng)
{
    const auto often = [&rng](uint32_t outOf) { return rng() % outOf != 0; };
    Config c{};
    c.haveWinMgr = often(8);
    c.haveCtrlMgr = often(6);
    c.haveFont = often(3);
    c.haveDefaultFont = often(3);
    c.haveMain = often(5);
    c.propsLoad = often(10);
    c.listFound = often(10);
    c.listQueried = often(10);
    c.scriptLoads = often(5);
    c.haveScriptSet = often(6);
    c.haveScriptWindow = often(6);
    c.haveParent = often(3);
    c.hostFound = often(5);
    c.hostTakes = often(3);
    c.haveIcon = often(4);
    c.scaled = often(5);
    c.haveDetailsText = often(8);
    c.haveEdit = often(4);
    c.fileOpens = often(6);
    c.disable = rng() % 2;
    c.disabled = rng() % 2;
    c.verbose = rng() % 2;
    c.haveDisableKey = often(5);
    c.haveDisabledKey = often(5);
    c.haveVerboseKey = often(5);
    c.iconWidth = 1 + rng() % 64;
    c.iconHeight = 1 + rng() % 64;
    c.rowHeight = 5 + rng() % 40;
    c.listRowHeight = 1 + rng() % 30;
    c.listHeight = rng() % 400;
    c.listWidth = 100 + rng() % 500;
    c.modalResult = rng() % 4;
    c.topRow = rng() % 5;
    c.rowKey = rng() % 5;
    c.selectedRow = rng() % 4 ? static_cast<int32_t>(rng() % 5) : -1;
    c.mainWidth = static_cast<int32_t>(rng() % 1200);
    c.mainHeight = static_cast<int32_t>(rng() % 900);
    c.windowWidth = static_cast<int32_t>(rng() % 900);
    c.windowHeight = static_cast<int32_t>(rng() % 700);

    const uint32_t count = rng() % 6 == 0 ? 0 : 1 + rng() % 4;
    for (uint32_t i = 0; i < count; ++i) {
        PackageSpec p;
        p.name = Path(rng);
        p.flag = rng() % 6 == 0;
        for (auto &list : p.lists) {
            const uint32_t n = rng() % 3 == 0 ? 1 + rng() % 3 : 0;
            for (uint32_t k = 0; k < n; ++k) list.push_back(Word(rng));
        }
        const uint32_t entries = rng() % 2 ? 0 : 1 + rng() % 3;
        for (uint32_t k = 0; k < entries; ++k) {
            PackageSpec::Entry e;
            e.kind = rng() % 24;
            e.detail = rng() % 3 == 0 ? 0 : rng() % 100;
            for (auto &t : e.text) t = Word(rng);
            p.entries.push_back(e);
        }
        c.packages.push_back(p);
    }
    return c;
}

FolderPackageInfos MakePackages(const Config &c)
{
    FolderPackageInfos out;
    for (const PackageSpec &spec : c.packages) {
        FolderPackageInfo info{};
        info.mName = spec.name.c_str();
        info.mFlag = spec.flag;
        for (int i = 0; i < 4; ++i)
            for (const std::string &s : spec.lists[i]) info.mLists[i].push_back(FolderString(s.c_str()));
        for (const PackageSpec::Entry &e : spec.entries) {
            FolderPackageEntry entry{};
            entry.mA = e.kind;
            entry.mB = e.detail;
            for (int i = 0; i < 3; ++i) entry.mText[i] = e.text[i].c_str();
            info.mEntries.push_back(entry);
        }
        out.push_back(info);
    }
    return out;
}

// ---- the fakes --------------------------------------------------------------------------------------------------------

struct World;
World *gWorld = nullptr;

// What the fakes change as a side runs; reset before each side.
struct State {
    std::map<const Fake *, int32_t> refs;
    std::map<const Fake *, uint32_t> flags;
    uint32_t rows = 0;
    uint32_t iconWidth = 0;
};

struct World {
    Config config;
    State state;
    bool original = true; // which side runs
    int allocations = 0;  // live blocks of the fake allocator service

    Fake framework{"framework"}, allocSvc{"allocSvc"}, settings{"settings"}, winMgr{"winMgr"}, mainWin{"mainWin"},
        window{"window"}, parent{"parent"}, ctrlMgr{"ctrlMgr"}, font{"font"}, defaultFont{"defaultFont"}, list{"list"},
        listWin{"listWin"}, icon{"icon"}, scaled{"scaled"}, thumb{"thumb"}, arrows{"arrows"}, container{"container"},
        scriptSet{"scriptSet"}, scriptWindow{"scriptWindow"}, host{"host"}, globals{"globals"}, folder{"folder"},
        edit{"edit"};
    std::map<uint32_t, std::unique_ptr<Fake>> children;

    std::string Name(uint32_t p)
    {
        if (p == 0) return "null";
        for (Fake *f : {&framework, &settings, &winMgr, &mainWin, &window, &parent, &ctrlMgr, &font, &defaultFont, &list,
                        &listWin, &icon, &scaled, &thumb, &arrows, &container, &scriptSet, &scriptWindow, &host, &edit})
            if (p == U(f->get())) return f->obj.label;
        for (auto &[id, f] : children)
            if (p == U(f->get())) return f->obj.label;
        return "<other>";
    }

    void AddRefOf(Fake &f) { Log(f.obj.label + ".AddRef->" + S(++state.refs[&f])); }

    void Counted(Fake &f)
    {
        f.On(1, 0, [this, &f](void *, const uint32_t *) {
            AddRefOf(f);
            return static_cast<uint32_t>(state.refs[&f]);
        });
        f.On(2, 0, [this, &f](void *, const uint32_t *) {
            Log(f.obj.label + ".Release->" + S(--state.refs[&f]));
            return static_cast<uint32_t>(state.refs[&f]);
        });
    }

    // Hands a counted object out through an out-parameter.
    uint32_t Give(uint32_t out, Fake &f, bool have)
    {
        if (have) AddRefOf(f);
        *P<uint32_t>(out) = have ? U(f.get()) : 0;
        return fuzz::DirtyBool(have);
    }

    Fake &Child(uint32_t id)
    {
        auto &slot = children[id];
        if (slot) return *slot;
        slot = std::make_unique<Fake>(("child" + Hex(id)).c_str());
        Fake &f = *slot;
        Counted(f);
        f.On(0, 2, [this, &f](void *, const uint32_t *a) {
            Log(f.obj.label + ".QueryInterface(" + Hex(a[0]) + ")");
            return Give(a[1], edit, a[0] == 0x231a1c57 && config.haveEdit);
        });
        f.On(82, 1, [this, &f](void *, const uint32_t *a) { return fuzz::DirtyBool((state.flags[&f] & a[0]) != 0); });
        f.On(83, 2, [this, &f](void *, const uint32_t *a) {
            Log(f.obj.label + ".SetFlag(" + Hex(a[0]) + "," + N(a[1] & 0xff) + ")");
            if (a[1] & 0xff) state.flags[&f] |= a[0];
            else state.flags[&f] &= ~a[0];
            return 1u;
        });
        f.On(90, 1, [this, &f](void *, const uint32_t *a) {
            Log(f.obj.label + ".SetCaption[" + P<cIGZString>(a[0])->ToChar() + "]");
            return fuzz::DirtyBool(true);
        });
        return f;
    }

    static void __fastcall SetScrollbar(void *, void *, uint32_t autoShow, uint32_t always, uint32_t arrowsImage,
                                        uint32_t containerImage, uint32_t thumbImage, int32_t padding)
    {
        World &w = *gWorld;
        Log("list.SetScrollbar(" + N(autoShow & 0xff) + "," + N(always & 0xff) + "," + w.Name(arrowsImage) + "," +
            w.Name(containerImage) + "," + w.Name(thumbImage) + "," + S(padding) + ")");
    }

    World()
    {
        for (Fake *f : {&settings, &winMgr, &window, &ctrlMgr, &font, &defaultFont, &list, &icon, &scaled, &thumb, &arrows,
                        &container, &scriptSet, &host, &edit})
            Counted(*f);

        framework.On(5, 3, [this](void *, const uint32_t *a) {
            Log("framework.GetSystemService(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            if (a[0] == 0x0ac1887e && a[1] == 0x4bb0d269) return Give(a[2], settings, true);
            if (a[0] == 0xa417445e && a[1] == 0x5a4) return Give(a[2], winMgr, config.haveWinMgr);
            if (a[0] == 0xc2c2eb0f && a[1] == 0x22c2eb1f) return Give(a[2], ctrlMgr, config.haveCtrlMgr);
            *P<uint32_t>(a[2]) = 0;
            return 0u;
        });
        allocSvc.On(1, 0, [](void *, const uint32_t *) { return 1u; });
        allocSvc.On(2, 0, [](void *, const uint32_t *) { return 1u; });
        allocSvc.On(3, 1, [this](void *, const uint32_t *a) {
            ++allocations;
            return U(::operator new(a[0]));
        });
        allocSvc.On(4, 1, [this](void *, const uint32_t *a) {
            if (a[0]) --allocations;
            ::operator delete(P<void>(a[0]));
            return 0u;
        });

        settings.On(3, 2, [](void *, const uint32_t *a) {
            const auto *key = P<const GZServiceString>(a[0]);
            const auto *any = static_cast<const gz::AnyBoolean *>(P<::cIGZAny>(a[1]));
            Log("settings.SetProperty(" + std::string(key->c_str()) + "," + N(any->mValue) + ")");
            return 1u;
        });
        settings.On(9, 2, [this](void *, const uint32_t *a) {
            const std::string key = P<const GZServiceString>(a[0])->c_str();
            auto *any = static_cast<gz::AnyBoolean *>(P<::cIGZAny>(a[1]));
            Log("settings.GetPropertyValue(" + key + ",init=" + N(any->mValue) + ")");
            const bool have = key == "disableCustomObjects"    ? config.haveDisableKey
                              : key == "customObjectsDisabled" ? config.haveDisabledKey
                                                               : config.haveVerboseKey;
            const bool value = key == "disableCustomObjects"    ? config.disable
                               : key == "customObjectsDisabled" ? config.disabled
                                                                : config.verbose;
            if (have) any->mValue = value ? 1 : 0;
            return fuzz::DirtyBool(have);
        });

        winMgr.On(3, 0, [this](void *, const uint32_t *) {
            Log("winMgr.GetMainWindow");
            return config.haveMain ? U(mainWin.get()) : 0u;
        });
        winMgr.On(42, 1, [this](void *, const uint32_t *a) {
            Log("winMgr.DoModal(" + Name(a[0]) + ")");
            return config.modalResult;
        });
        mainWin.On(49, 0, [this](void *, const uint32_t *) {
            Log("mainWin.GetWidth");
            return static_cast<uint32_t>(config.mainWidth);
        });
        mainWin.On(50, 0, [this](void *, const uint32_t *) {
            Log("mainWin.GetHeight");
            return static_cast<uint32_t>(config.mainHeight);
        });

        window.On(0, 2, [this](void *, const uint32_t *a) {
            Log("window.QueryInterface(" + Hex(a[0]) + ")");
            return Give(a[1], host, a[0] == 0x5386d516 && config.hostFound);
        });
        window.On(5, 0, [](void *, const uint32_t *) {
            Log("window.Teardown");
            return fuzz::DirtyBool(true);
        });
        window.On(11, 0, [this](void *, const uint32_t *) {
            Log("window.GetParent");
            return config.haveParent ? U(parent.get()) : 0u;
        });
        window.On(39, 1, [this](void *, const uint32_t *a) {
            Log("window.GetChildWindowFromIDRecursive(" + Hex(a[0]) + ")");
            if (a[0] == Dialog::kDetailsTextId && !config.haveDetailsText) return 0u;
            return U(Child(a[0]).get());
        });
        window.On(45, 3, [this](void *, const uint32_t *a) {
            Log("window.GetChildInterfaceRecursive(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            return Give(a[2], list, config.listFound);
        });
        window.On(49, 0, [this](void *, const uint32_t *) {
            Log("window.GetWidth");
            return static_cast<uint32_t>(config.windowWidth);
        });
        window.On(50, 0, [this](void *, const uint32_t *) {
            Log("window.GetHeight");
            return static_cast<uint32_t>(config.windowHeight);
        });
        window.On(66, 2, [](void *, const uint32_t *a) {
            Log("window.MoveTo(" + S(static_cast<int32_t>(a[0])) + "," + S(static_cast<int32_t>(a[1])) + ")");
            return 0u;
        });
        window.On(85, 0, [](void *, const uint32_t *) {
            Log("window.Hide");
            return 0u;
        });
        parent.On(20, 1, [this](void *, const uint32_t *a) {
            Log("parent.RemoveChild(" + Name(a[0]) + ")");
            return fuzz::DirtyBool(true);
        });
        ctrlMgr.On(5, 1, [this](void *, const uint32_t *a) {
            Log("ctrlMgr.GetFont(" + Hex(a[0]) + ")");
            if (a[0] == Dialog::kDefaultFontId) return config.haveDefaultFont ? U(defaultFont.get()) : 0u;
            return config.haveFont ? U(font.get()) : 0u;
        });

        list.On(0, 2, [this](void *, const uint32_t *a) {
            Log("list.QueryInterface(" + Hex(a[0]) + ")");
            return Give(a[1], list, config.listQueried);
        });
        list.On(3, 0, [this](void *, const uint32_t *) {
            Log("list.AsIGZWin");
            return U(listWin.get());
        });
        list.On(4, 1, Logged("list.SetVisibleRowCount", 1));
        list.On(5, 1, Logged("list.SetRowHeight", 1));
        list.On(6, 1, Named("list.SetFont"));
        list.On(7, 1, [](void *, const uint32_t *a) {
            Log("list.SetTransparentBackground(" + N(a[0] & 0xff) + ")");
            return 1u;
        });
        list.On(12, 0, [this](void *, const uint32_t *) {
            Log("list.GetRowHeight");
            return config.listRowHeight;
        });
        list.On(13, 1, Logged("list.AddColumn", 1));
        list.On(18, 2, Logged("list.SetColumnAlignment", 2));
        list.On(19, 0, [this](void *, const uint32_t *) {
            Log("list.GetRowCount->" + N(state.rows));
            return state.rows;
        });
        list.On(20, 4, [this](void *, const uint32_t *a) {
            Log("list.AddImageRow(" + Name(a[0]) + "," + Tag(a[1]) + "," + N(a[2]) + "," + N(a[3] & 0xff) + ")");
            ++state.rows;
            return fuzz::DirtyBool(true);
        });
        list.On(22, 4, [this](void *, const uint32_t *a) {
            Log("list.AddTextRow([" + std::string(P<cIGZString>(a[0])->ToChar()) + "]," + Name(a[1]) + "," + Tag(a[2]) +
                "," + N(a[3]) + ")");
            ++state.rows;
            return fuzz::DirtyBool(true);
        });
        list.On(24, 5, [this](void *, const uint32_t *a) {
            const uint32_t *colors = P<const uint32_t>(a[2]);
            Log("list.AddTextCellWithColors(" + N(a[0]) + ",[" + P<cIGZString>(a[1])->ToChar() + "]," + Hex(colors[0]) +
                " " + Hex(colors[1]) + " " + Hex(colors[2]) + " " + Hex(colors[3]) + "," + Name(a[3]) + "," + Tag(a[4]) +
                ")");
            return fuzz::DirtyBool(true);
        });
        list.On(30, 2, [this](void *, const uint32_t *a) {
            Log("list.GetRowKey(" + S(static_cast<int32_t>(a[0])) + ")");
            *P<uint32_t>(a[1]) = config.rowKey;
            return fuzz::DirtyBool(true);
        });
        list.On(41, 4, [](void *, const uint32_t *a) {
            Log("list.SelectRow(" + N(a[0]) + "," + N(a[1] & 0xff) + "," + N(a[2] & 0xff) + "," + N(a[3] & 0xff) + ")");
            return fuzz::DirtyBool(true);
        });
        list.On(43, 0, [this](void *, const uint32_t *) {
            Log("list.GetFirstSelectedRow");
            return static_cast<uint32_t>(config.selectedRow);
        });
        const char *const colorSetters[] = {"list.SetSelectedBgColor", "list.SetHoverBgColor", "list.SetNormalBgColor",
                                            "list.SetDisabledBgColor"};
        for (int i = 0; i < 4; ++i) {
            const std::string name = colorSetters[i];
            list.On(48 + i, 2, [name](void *, const uint32_t *a) {
                Log(name + "(" + Hex(a[0]) + "," + N(a[1] & 0xff) + ")");
                return 0u;
            });
        }
        list.obj.table[52] = reinterpret_cast<void *>(&SetScrollbar);
        list.On(59, 0, [this](void *, const uint32_t *) {
            Log("list.GetTopRow");
            return config.topRow;
        });
        list.On(61, 0, [](void *, const uint32_t *) {
            Log("list.Sort");
            return 0u;
        });
        list.On(62, 3, [this](void *, const uint32_t *a) {
            const bool mine = original ? a[2] == U(GameAddress<void>(kCompareRowsRva))
                                       : a[2] == U(reinterpret_cast<const void *>(&Dialog::CompareRows));
            Log("list.AddSortCriterion(" + N(a[0]) + "," + N(a[1] & 0xff) + "," + (mine ? "CompareRows" : "?") + ")");
            return 0u;
        });
        listWin.On(49, 0, [this](void *, const uint32_t *) {
            Log("listWin.GetWidth");
            return config.listWidth;
        });
        listWin.On(50, 0, [this](void *, const uint32_t *) {
            Log("listWin.GetHeight");
            return config.listHeight;
        });

        const auto size = [this](Fake &f, uint32_t width, uint32_t height) {
            f.On(9, 0, [&f, width](void *, const uint32_t *) {
                Log(f.obj.label + ".GetWidth");
                return width ? width : gWorld->state.iconWidth;
            });
            f.On(10, 0, [this, &f, height](void *, const uint32_t *) {
                Log(f.obj.label + ".GetHeight");
                return height ? height : config.iconHeight;
            });
        };
        size(icon, 0, 0);
        size(scaled, 23, 17);

        scriptSet.On(8, 1, [this](void *, const uint32_t *a) {
            Log("scriptSet.GetWindowAt(" + N(a[0]) + ")");
            return config.haveScriptWindow ? U(window.get()) : 0u;
        });
        scriptSet.On(9, 1, [](void *, const uint32_t *a) {
            Log("scriptSet.SetOwnsWindows(" + N(a[0] & 0xff) + ")");
            return 0u;
        });
        host.On(7, 1, [this](void *, const uint32_t *a) {
            Log("host.SetWinProc(" + Tag(a[0]) + ")");
            return fuzz::DirtyBool(config.hostTakes);
        });
        edit.On(28, 0, [](void *, const uint32_t *) {
            Log("edit.ScrollToTop");
            return fuzz::DirtyBool(true);
        });
        globals.On(24, 0, [this](void *, const uint32_t *) {
            Log("globals.GetObjectDefTable");
            return U(folder.get());
        });
        folder.On(57, 1, [this](void *, const uint32_t *a) {
            Log("folder.GetPackageInfos");
            *P<FolderPackageInfos>(a[0]) = MakePackages(config);
            return 0u;
        });
    }

    static cc_test::cfx::Handler Logged(const char *name, int arity)
    {
        return [name = std::string(name), arity](void *, const uint32_t *a) {
            std::string line = name + "(" + N(a[0]);
            if (arity > 1) line += "," + N(a[1]);
            Log(line + ")");
            return fuzz::DirtyBool(true);
        };
    }
    cc_test::cfx::Handler Named(const char *name)
    {
        return [this, name = std::string(name)](void *, const uint32_t *a) {
            Log(name + "(" + Name(a[0]) + ")");
            return fuzz::DirtyBool(true);
        };
    }

    // The dialog handed on as a number (cell data, the window procedure): both sides build it in one place.
    std::string Tag(uint32_t value) const;

    void Reset(bool originalSide)
    {
        original = originalSide;
        state = State{};
        state.iconWidth = config.iconWidth;
    }
};

alignas(8) uint8_t gStorage[Dialog::kSize];
Dialog *Object() { return reinterpret_cast<Dialog *>(gStorage); }

std::string World::Tag(uint32_t value) const { return value == U(gStorage) ? "dialog" : Hex(value); }

// ---- stand-ins --------------------------------------------------------------------------------------------------------

bool __fastcall StandLoadFromChild(cTSUIPropertyTable *self, void *, void *window, uint32_t childId)
{
    World &w = *gWorld;
    Log("LoadFromChild(" + w.Name(U(window)) + "," + Hex(childId) + ")");
    if (!w.config.propsLoad) return false;
    const std::string rowHeight = N(w.config.rowHeight);
    self->SetProperty("kListBoxScrollbarThumb", "1a2b");
    self->SetProperty("kListBoxScrollbarArrows", "3c4d");
    self->SetProperty("kListBoxScrollbarContainer", "5e6f");
    self->SetProperty("kListBoxWarningIcon", "7a7b");
    self->SetProperty("kListBoxFont", "9c9d");
    self->SetProperty("kListBoxRowHeight", rowHeight.c_str());
    static const char *const kColors[] = {"kListBoxTextColorNormal",     "kListBoxTextColorSelected",
                                          "kListBoxTextColorHighlited",  "kListBoxTextColorDisabled",
                                          "kListBoxSelectedRowColor",    "kListBoxBgColorNormal",
                                          "kListBoxBgColorHighlited",    "kListBoxBgColorDisabled"};
    for (uint32_t i = 0; i < 8; ++i) {
        const std::string text = "(" + N(10 + i) + "," + N(20 + i) + "," + N(30 + i) + ")";
        self->SetProperty(kColors[i], text.c_str());
    }
    return true;
}

bool __cdecl StandLoadImage(uint32_t instanceId, uint32_t iid, void **out, uint32_t groupId)
{
    World &w = *gWorld;
    Log("LoadUIImageResource(" + Hex(instanceId) + "," + Hex(iid) + "," + Hex(groupId) + ",out=" + w.Name(U(*out)) + ")");
    Fake *image = instanceId == 0x1a2b ? &w.thumb : instanceId == 0x3c4d ? &w.arrows : &w.container;
    if (instanceId == 0x7a7b) image = w.config.haveIcon ? &w.icon : nullptr;
    if (image == nullptr) return false;
    w.AddRefOf(*image);
    *out = image->get();
    return true;
}

bool __cdecl StandScaleBuffer(void *source, int32_t width, int32_t height, uint32_t iid, void **out, uint32_t zero)
{
    World &w = *gWorld;
    Log("ScaleBuffer(" + w.Name(U(source)) + "," + S(width) + "," + S(height) + "," + Hex(iid) + "," + N(zero & 0xff) +
        ")");
    if (!w.config.scaled) return false;
    w.AddRefOf(w.scaled);
    *out = w.scaled.get();
    return true;
}

bool __cdecl StandLoadUIScript(uint32_t instance, void *scriptArg, void *winProc, void **out, uint32_t screenSized)
{
    World &w = *gWorld;
    Log("LoadUIScript(" + Hex(instance) + "," + Hex(U(scriptArg)) + "," + Hex(U(winProc)) + ",out=" + w.Name(U(*out)) +
        "," + N(screenSized & 0xff) + ")");
    if (w.config.haveScriptSet) {
        w.AddRefOf(w.scriptSet);
        *out = w.scriptSet.get();
    }
    return w.config.scriptLoads;
}

bool __cdecl StandAppOption(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t mask)
{
    Log("GetAppOptionText(" + Hex(id) + "," + N(a) + "," + N(b) + "," + S(mask) + ")");
    std::wstring folder = difftest::SandboxDir();
    if (!gWorld->config.fileOpens) folder += L"missing\\";
    out->FromChar(cc_test::Utf8(folder).c_str());
    return true;
}

void __cdecl StandServiceCall(const void *window, uint32_t arg)
{
    Log("ServiceCallWithHeld(" + gWorld->Name(U(window)) + "," + N(arg) + ")");
}

void __cdecl StandEnableOnly(void *window, uint32_t first, uint32_t count, uint32_t selected)
{
    Log("GZWinEnableOnlyInRange(" + gWorld->Name(U(window)) + "," + N(first) + "," + N(count) + "," + N(selected) + ")");
}

cTSString *__fastcall StandTableString(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group,
                                       uint32_t type)
{
    Log("cTSString(" + Hex(table & 0xffff) + "," + Hex(entry & 0xffff) + "," + Hex(group) + "," + Hex(type) + ")");
    const uint32_t n = entry & 0xffff;
    const bool format = n >= 0x20 && n <= 0x23;
    const std::string text = "<t" + Hex(n) + (format ? ":%s>" : ">");
    ::new (&self->mString) cRZString(text.c_str());
    return self;
}

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }
void __cdecl GameDeleteUnsized(void *p) { ::operator delete(p); }
int __cdecl StubAtexit(void (*)()) { return 0; }

using ConstructFn = cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t);

// The image's own stream and locale need its stdio tables, and leave the classic locale set (tests/rz_file_streams.cpp).
struct Stdio {
    uint8_t *locale;
    uint8_t saved[8];
    explicit Stdio(difftest::Context &ctx) : locale(ctx.image.At<uint8_t>(0x10df6cc))
    {
        std::memcpy(saved, locale, sizeof saved);
        if (*ctx.image.At<int32_t>(0x104f49c) == -1) {
            uint32_t dummy = 0;
            ctx.Original<void *(__thiscall *)(void *)>(0x821884)(&dummy);
        }
        if (*ctx.image.At<void *>(0x10dfcb4) == nullptr) ctx.Original<int(__cdecl *)()>(0x838d0d)();
    }
    ~Stdio() { std::memcpy(locale, saved, sizeof saved); }
};

// Everything both sides run over.
struct Harness {
    World world;
    Stdio stdio;
    uiworld::Cells cells;
    shape::CodePatch newPatch{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch deletePatch{0x824624, shape::CodeOf(&GameDelete)};
    shape::CodePatch plainDeletePatch{0x82540f, shape::CodeOf(&GameDeleteUnsized)};
    shape::CodePatch atexitPatch{0x824cbe, shape::CodeOf(&StubAtexit)};
    shape::StandIn loadProperties{0x744e87, &cTSUIPropertyTable::LoadFromChild, &StandLoadFromChild};
    shape::StandIn loadImage{0x743877, &ui_image::LoadUIImageResource, &StandLoadImage};
    shape::StandIn scale{0x7444d5, &ui_image::ScaleBuffer, &StandScaleBuffer};
    shape::StandIn script{0xb41b50, &LoadUIScript, &StandLoadUIScript};
    shape::StandIn option{0x1d0c00, &appinit::GetAppOptionText, &StandAppOption};
    shape::StandIn serviceCall{0xb41750, &ServiceCallWithHeld, &StandServiceCall};
    shape::StandIn enableOnly{0x9350d2, &GZWinEnableOnlyInRange, &StandEnableOnly};
    shape::StandIn tableString{0x1d0e90, static_cast<ConstructFn>(&cTSString::Construct), &StandTableString};

    explicit Harness(difftest::Context &ctx) : stdio(ctx), cells(ctx)
    {
        gWorld = &world;
        cells.Set(0x10c9378, world.framework.get());
        cells.Set(0x10cc288, world.globals.get());
        cells.Set(0x10c95d4, world.allocSvc.get());
        cells.Set(0x10c95d8, 0x80000000u); // the guard: initialised
        // cRZFileName completes a relative package name from the process's directory (both sides alike).
        cells.Set(impfx::FindImport("GetCurrentDirectoryW"), reinterpret_cast<const void *>(&::GetCurrentDirectoryW));
        cells.Set(impfx::FindImport("GetDriveTypeW"), reinterpret_cast<const void *>(&::GetDriveTypeW));
        cells.Set(impfx::FindImport("GetFullPathNameW"), reinterpret_cast<const void *>(&::GetFullPathNameW));
    }
    ~Harness() { gWorld = nullptr; }
};

// ---- the dialog on either side ----------------------------------------------------------------------------------------

struct Runner {
    difftest::Context &ctx;
    Harness &h;
    bool original;
    bool loaded = false;   // OnGenMessage5 read the properties
    bool adapters = false; // our slots are entered through the hook adapters

    bool Adapted() const { return adapters && !original; }

    World &w() { return h.world; }

    void Construct()
    {
        std::memset(gStorage, 0x5a, sizeof gStorage);
        if (original) ctx.Original<void *(__thiscall *)(void *)>(kCtorRva)(gStorage);
        else ::new (gStorage) Dialog();
    }
    void Destroy()
    {
        if (original) ctx.Original<void(__thiscall *)(void *)>(kDtorRva)(gStorage);
        else Object()->Dialog::~Dialog();
    }

    static std::string Text(const FolderString &s) { return std::string(s.c_str(), s.size()); }

    void Snapshot(const char *when)
    {
        World &world = w();
        Dialog *d = Object();
        std::string line = std::string(when) + ": vt=" + Hex(vtpair::ToGame(vtpair::WordAt(gStorage))) +
                           " refs=" + N(d->mRefCount) + " modal=" + N(gStorage[8]) + " win=" + world.Name(U(d->mWindow.Get())) +
                           " script=" + world.Name(U(d->mScript.Get())) + " list=" + world.Name(U(d->mList.Get()));
        line += " colors=" + Hex(d->mSelectedRowColor);
        for (uint32_t c : d->mTextColors) line += " " + Hex(c);
        line += " " + Hex(d->mBgColorNormal) + " " + Hex(d->mBgColorHighlighted) + " " + Hex(d->mBgColorDisabled);
        line += " icon=" + world.Name(U(d->mWarningIcon.Get())) + " font=" + world.Name(U(d->mFont.Get())) +
                " images=" + world.Name(U(d->mScrollbarContainer.Get())) + " " +
                world.Name(U(d->mScrollbarArrows.Get())) + " " + world.Name(U(d->mScrollbarThumb.Get()));
        if (loaded) line += " row=" + N(d->mRowHeight) + " column=" + N(d->mColumnWidth);
        line += " packages=" + N(static_cast<uint32_t>(d->mPackageInfos.size()));
        for (const FolderPackageInfo &info : d->mPackageInfos) {
            line += " {" + Text(info.mName) + "," + N(info.mFlag);
            for (const auto &list : info.mLists) line += "," + N(static_cast<uint32_t>(list.size()));
            line += "," + N(static_cast<uint32_t>(info.mEntries.size())) + "}";
        }
        Log(line);
    }

    static ifaces::cIGZWin *Win(void *window) { return static_cast<ifaces::cIGZWin *>(window); }
    bool Slot6(void *window)
    {
        WindowMessage message{};
        if (Adapted()) return Adapters::OnGenMessage5(Object(), nullptr, Win(window), &message);
        return CallSlot<bool>(gStorage, 6, window, &message);
    }
    bool Slot7(void *window)
    {
        WindowMessage message{};
        if (Adapted()) return Adapters::OnGenMessage6(Object(), nullptr, Win(window), &message);
        return CallSlot<bool>(gStorage, 7, window, &message);
    }
    bool Command(uint32_t slot, void *window, uint32_t param1, uint32_t param2)
    {
        WindowMessage message{};
        message.param1 = param1;
        message.param2 = param2;
        if (Adapted())
            return slot == 13 ? Adapters::OnCommand(Object(), nullptr, Win(window), &message)
                              : Adapters::OnButton(Object(), nullptr, Win(window), &message);
        return CallSlot<bool>(gStorage, slot, window, &message);
    }
    bool Load()
    {
        if (Adapted()) return Adapters::LoadDialog(Object());
        return CallSlot<bool>(gStorage, 26);
    }
    // The flag is a bool: its upper bytes are whatever the caller left.
    uint32_t Show(bool force)
    {
        const uint32_t word = 0x5a5a5a00u | (force ? 1u : 0u);
        if (Adapted()) return Adapters::ShowModal(Object(), nullptr, word);
        return CallSlot<uint32_t>(gStorage, 27, word);
    }
    void EntryName(uint32_t index, cRZString *name, bool *marked)
    {
        if (Adapted()) Adapters::GetEntryName(Object(), nullptr, index, name, marked);
        else CallSlot<void>(gStorage, 28, index, name, marked);
    }
    bool ReadSettings()
    {
        using Fn = bool(__thiscall *)(void *);
        if (original) return ctx.Original<Fn>(kReadSettingsRva)(gStorage);
        return reinterpret_cast<bool(__fastcall *)(void *)>(&Adapters::ReadCustomObjectSettings)(gStorage);
    }
    bool SetUpList(uint32_t childId, uint32_t riid, void **out)
    {
        using Fn = bool(__thiscall *)(void *, uint32_t, uint32_t, void **);
        if (original) return ctx.Original<Fn>(kSetUpListRva)(gStorage, childId, riid, out);
        return Adapters::SetUpListBox(Object(), nullptr, childId, riid, out);
    }
    void BuildDetails(uint32_t index, cRZString *out, uint32_t verbose, bool *marked)
    {
        using Fn = void(__thiscall *)(void *, uint32_t, cRZString *, uint32_t, bool *);
        if (original) ctx.Original<Fn>(kBuildDetailsRva)(gStorage, index, out, verbose, marked);
        else Adapters::BuildEntryDetails(Object(), nullptr, index, out, verbose, marked);
    }
    void ShowDetails(uint32_t index)
    {
        using Fn = void(__thiscall *)(void *, uint32_t);
        if (original) ctx.Original<Fn>(kShowDetailsRva)(gStorage, index);
        else Adapters::ShowEntryDetails(Object(), nullptr, index);
    }
    int8_t Compare(uint32_t a, uint32_t b, uint32_t keyA, uint32_t keyB)
    {
        using Fn = int8_t(__cdecl *)(uint32_t, uint32_t, uint32_t, uint32_t, bool);
        const Fn fn = original ? ctx.Original<Fn>(kCompareRowsRva) : static_cast<Fn>(&Dialog::CompareRows);
        return fn(a, b, keyA, keyB, true);
    }
};

struct Op {
    uint32_t kind, a, b;
};

// How often each thing the test is for happened (counted on our side).
struct Seen {
    uint32_t loaded = 0, scaled = 0, listed = 0, marked = 0, unmarked = 0, emptyWarning = 0, modal = 0, torn = 0,
             written = 0, unopened = 0, shown = 0, ordered = 0, verbose = 0, pastEnd = 0, script = 0;
};

void Apply(Runner &r, const Op &op)
{
    World &w = r.w();
    Dialog *d = Object();
    void *const window = w.window.get();
    const uint32_t count = static_cast<uint32_t>(d->mPackageInfos.size());
    // An index in the list, its end, past it, or far past it.
    const auto index = [count](uint32_t v) { return v % 8 == 7 ? 0xffffffffu : v % (count + 2); };
    switch (op.kind) {
    case 0: {
        const bool result = r.Slot6(op.a % 8 == 0 ? nullptr : window);
        r.loaded = r.loaded || (op.a % 8 != 0 && w.config.propsLoad);
        Log("OnGenMessage5->" + N(result));
        break;
    }
    case 1:
        if (d->mWindow && d->mList) Log("ReadCustomObjectSettings->" + N(r.ReadSettings()));
        else if (!d->mWindow) Log("ReadCustomObjectSettings(no window)->" + N(r.ReadSettings()));
        break;
    case 2:
        if (!d->mWindow || d->mList) {
            const bool force = op.a % 3 == 0;
            Log("ShowModal->" + N(r.Show(force)));
        }
        break;
    case 3: {
        // A list selection; without a list only another control's.
        const uint32_t id = op.a % 4 == 0 ? Dialog::kDetailsTextId : Dialog::kListId;
        if (id != Dialog::kListId || d->mList)
            Log("OnCommand(selection)->" + N(r.Command(13, window, Dialog::kCommandListSelection, id)));
        break;
    }
    case 4: {
        static const uint32_t kButtons[] = {1, 2, 10, 3, 0, 9, 11};
        void *const from = op.b % 8 == 0 ? nullptr : window;
        const uint32_t command = op.b % 5 == 0 ? 0x12345678u : Dialog::kCommandControl;
        Log("OnCommand(button)->" + N(r.Command(op.a % 2 ? 13 : 25, from, command, kButtons[op.a % 7])));
        break;
    }
    case 5: {
        cRZString text("before");
        bool marked = op.b % 2 != 0;
        r.BuildDetails(index(op.a), &text, op.b % 3 == 0 ? 0 : 0x100u * (op.b % 2) + 1, &marked);
        Log("BuildEntryDetails[" + text.mString + "]" + N(marked));
        break;
    }
    case 6: {
        cRZString name("before");
        bool marked = op.b % 2 != 0;
        r.EntryName(index(op.a), &name, &marked);
        Log("GetEntryName[" + name.mString + "]" + N(marked));
        break;
    }
    case 7:
        if (count > 0) {
            const uint32_t self = U(gStorage);
            const uint32_t a = op.b % 9 == 0 ? 0 : self, b = op.b % 7 == 0 ? 0 : self;
            Log("CompareRows->" + S(r.Compare(a, b, op.a % (count + 1), (op.a >> 8) % (count + 1))));
        }
        break;
    case 8:
        r.ShowDetails(index(op.a));
        break;
    case 9: {
        void *out = nullptr;
        if (r.loaded || !d->mWindow) {
            const bool ok = r.SetUpList(Dialog::kListId, 0xac17ce2e, &out);
            Log("SetUpListBox->" + N(ok) + " " + w.Name(U(out)));
            if (out) CallSlot<uint32_t>(out, 2);
        }
        break;
    }
    case 10:
        Log("LoadDialog->" + N(r.Load()));
        break;
    case 11:
        Log("OnGenMessage6->" + N(r.Slot7(window)));
        break;
    case 12:
        // A dialog already running modally.
        gStorage[8] = 1;
        Log("ShowModal(running)->" + N(r.Show(true)));
        gStorage[8] = 0;
        break;
    }
}

std::vector<std::string> RunSide(difftest::Context &ctx, Harness &h, bool original, bool adapters,
                                 const std::vector<Op> &ops, std::string &file)
{
    h.world.Reset(original);
    const int allocationsBefore = h.world.allocations;
    DeleteFileW(difftest::SandboxPath(L"CustomContentObjects.txt").c_str());
    gLog.clear();

    Runner r{ctx, h, original};
    r.adapters = adapters;
    r.Construct();
    r.Snapshot("constructed");
    for (size_t i = 0; i < ops.size(); ++i) {
        ctx.Mark(original ? "custom objects: original" : "custom objects: ours");
        Apply(r, ops[i]);
        r.Snapshot(("after " + N(static_cast<uint32_t>(i))).c_str());
    }
    r.Destroy();
    for (const auto &[fake, refs] : h.world.state.refs) Log("final " + fake->obj.label + " refs=" + S(refs));
    Log("live allocations=" + S(h.world.allocations - allocationsBefore));
    bool exists = false;
    file = cc_test::ReadSandboxFile(difftest::SandboxPath(L"CustomContentObjects.txt"), &exists);
    if (!exists) file = "<no file>";
    return gLog;
}

void Count(const std::vector<std::string> &log, const std::string &file, Seen &seen)
{
    const auto has = [](const std::string &line, const char *what) { return line.find(what) != std::string::npos; };
    for (const std::string &line : log) {
        seen.loaded += has(line, "list.AddSortCriterion");
        seen.scaled += has(line, "ScaleBuffer(");
        seen.listed += has(line, "list.AddTextCellWithColors");
        seen.marked += has(line, "list.AddImageRow");
        seen.unmarked += has(line, "list.AddTextRow");
        seen.emptyWarning += has(line, "cTSString(0xfa,0x28");
        seen.modal += has(line, "winMgr.DoModal");
        seen.torn += has(line, "window.Teardown");
        seen.shown += has(line, ".SetCaption[");
        seen.ordered += has(line, "CompareRows->-1") || has(line, "CompareRows->1");
        seen.verbose += has(line, "cTSString(0xfa,0x20,");
        seen.pastEnd += has(line, "BuildEntryDetails[before]");
        seen.script += has(line, "host.SetWinProc");
    }
    seen.written += file != "<no file>" && !file.empty();
    seen.unopened += file == "<no file>";
}

} // namespace

// Whole runs: construction, the window messages, the list filled from the folder, the modal run, commands, details,
// the comparator and destruction; every call, the object's state and the written file must match.
DIFF_TEST(TSWinProcCustomObjectDialog_Runs, 0x769d5b)
{
    Harness h(ctx);
    Seen seen;
    for (const auto &entry : kSlots) {
        ++ctx.cases;
        if (ctx.image.At<uint32_t>(Dialog::kOriginalVTable)[entry.slot] != U(GameAddress<void>(entry.rva)))
            ctx.Fail("slot %u of the game's vtable is not 0x%x", entry.slot, entry.rva);
    }
    for (const uint32_t seed : fuzz::Seeds(1500, 2612240)) {
        std::mt19937 rng(seed);
        h.world.config = Draw(rng);
        std::vector<Op> ops;
        // Mostly the dialog's own order: opened, then run, then used.
        if (rng() % 4) ops.push_back({10, 0, 0});
        if (rng() % 8) ops.push_back({0, 1, 0});
        if (rng() % 3) ops.push_back({rng() % 2 ? 1u : 2u, static_cast<uint32_t>(rng()), 0});
        const uint32_t steps = 2 + rng() % 12;
        for (uint32_t i = 0; i < steps; ++i)
            ops.push_back({static_cast<uint32_t>(rng() % 13), static_cast<uint32_t>(rng()), static_cast<uint32_t>(rng())});

        std::string originalFile, ourFile;
        const std::vector<std::string> original = RunSide(ctx, h, true, false, ops, originalFile);
        const std::vector<std::string> ours = RunSide(ctx, h, false, seed % 2 != 0, ops, ourFile);
        ++ctx.cases;
        size_t i = 0;
        while (i < original.size() && i < ours.size() && original[i] == ours[i]) ++i;
        if (i != original.size() || i != ours.size()) {
            ctx.Fail("seed %u: log[%zu] differs (%zu / %zu lines):\n  orig=%.400s\n  ours=%.400s", seed, i, original.size(),
                     ours.size(), i < original.size() ? original[i].c_str() : "<end>",
                     i < ours.size() ? ours[i].c_str() : "<end>");
            return;
        }
        ++ctx.cases;
        if (originalFile != ourFile) {
            ctx.Fail("seed %u: the written files differ:\n  orig=%.300s\n  ours=%.300s", seed, originalFile.c_str(),
                     ourFile.c_str());
            return;
        }
        Count(ours, ourFile, seen);
    }
    fuzz::RequireOccurred(ctx, "a list set up", seen.loaded, 100);
    fuzz::RequireOccurred(ctx, "an icon scaled", seen.scaled, 100);
    fuzz::RequireOccurred(ctx, "a row filled", seen.listed, 100);
    fuzz::RequireOccurred(ctx, "a marked row with the icon", seen.marked, 50);
    fuzz::RequireOccurred(ctx, "a row without it", seen.unmarked, 50);
    fuzz::RequireOccurred(ctx, "constants without objects", seen.emptyWarning, 50);
    fuzz::RequireOccurred(ctx, "a modal run", seen.modal, 50);
    fuzz::RequireOccurred(ctx, "a teardown", seen.torn, 50);
    fuzz::RequireOccurred(ctx, "a list file written", seen.written, 100);
    fuzz::RequireOccurred(ctx, "no list file", seen.unopened, 50);
    fuzz::RequireOccurred(ctx, "details shown", seen.shown, 100);
    fuzz::RequireOccurred(ctx, "an ordered pair", seen.ordered, 100);
    fuzz::RequireOccurred(ctx, "verbose text", seen.verbose, 50);
    fuzz::RequireOccurred(ctx, "an index past the end", seen.pastEnd, 100);
    fuzz::RequireOccurred(ctx, "the window procedure set", seen.script, 50);
}

// The deleting destructor (slot 5): destroys in place, and frees 0x84 bytes only when asked to.
DIFF_TEST(TSWinProcCustomObjectDialog_DeletingDestructor, 0x769edc)
{
    Harness h(ctx);
    std::mt19937 rng(261224);
    h.world.config = Draw(rng);
    // The original's slot 5, ours through the compiler's vtable, and the hook adapter.
    static const char *const kRoutes[] = {"original", "ours", "adapter"};
    for (const uint32_t flags : {0u, 1u, 2u, 3u}) {
        std::vector<std::string> logs[3];
        for (int route = 0; route < 3; ++route) {
            const bool original = route == 0;
            h.world.Reset(original);
            gLog.clear();
            gLog.reserve(16); // keep gLog growth out of DeleteRecorder when this test runs first in a shard
            void *const block = ::operator new(Dialog::kSize);
            std::memset(block, 0x5a, Dialog::kSize);
            if (original) ctx.Original<void *(__thiscall *)(void *)>(kCtorRva)(block);
            else ::new (block) Dialog();
            auto *const d = static_cast<Dialog *>(block);
            d->mWindow.Assign(static_cast<ifaces::cIGZWin *>(h.world.window.get()));
            d->mFont.Assign(static_cast<cIGZFont *>(h.world.font.get()));
            shape::DeleteRecorder deletes;
            deletes.Begin();
            void *const result = route == 2 ? static_cast<void *>(Adapters::DeletingDestructor(d, nullptr, flags))
                                            : CallSlot<void *>(block, 5, flags);
            deletes.End();
            const bool freed = (flags & 1) != 0;
            const bool last = deletes.Count() > 0 && deletes.Is(deletes.Count() - 1, block, Dialog::kSize);
            Log("returned self=" + N(result == block) + " freed the block=" + N(last) + " deletes=" + N(deletes.Count()));
            ++ctx.cases;
            if (last != freed || result != block) ctx.Fail("flags %u, %s: wrong delete or result", flags, kRoutes[route]);
            deletes.Release();
            if (!freed) ::operator delete(block);
            logs[route] = gLog;
        }
        ++ctx.cases;
        if (logs[0] != logs[1] || logs[0] != logs[2]) ctx.Fail("flags %u: logs differ", flags);
    }
}
