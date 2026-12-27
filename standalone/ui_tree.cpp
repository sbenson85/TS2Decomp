// ui_tree: standalone zero-image-ref UI script loader & window-tree proof (lane 261218zs).
// Loads real shipped .ui scripts from ui.package into a real cGZWinMgrW32 window tree using our sources only
// (cGZWinMgrW32 + cGZWinCtrlMgr + all 20 standard cGZWin* controls + cGZUIScriptService + cGZScriptTerp +
// cGZScriptVocab + cGZScriptableControlSet + cGZLegacyControl + LoadUIScript + cGZPersistResourceManager +
// cGZDBSegmentPackedFile + cGZPropertyManagerString + cGZMessageServer2 + nGZCommandParser::cBaseParser).
//
// Usage:
//   ui_tree <ui.package>                    Run the 5 multi-control smoke scripts (load, dump/hash, destroy, repeat)
//   ui_tree <ui.package> --all              Test every type-0 script in group 0xa99d8a11 (standard-control & custom)
//   ui_tree <ui.package> --script <hex> [--dump]   Load one script instance and optionally print its full tree
//
// Built from our sources with no game image: CMakeLists.txt's gate (tools/noimage.py --check) keeps the exe only when
// no live code reaches an image address.

#include "ui_tree_env.h"

#include "game/import_slots.h"
#include "game/owned.h"
#include "game/vtable.h"
#include "gz/cGZLegacyScriptWriter.h"
#include "gz/cIGZPersistResourceKeyFilter.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "gz/cIGZWinScrollbar2.h"
#include "ifaces/cIGZVariant.h"
#include "ui/cIGZWinListBox.h"
#include "ui/cIGZWinTextEdit.h"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <set>
#include <sstream>
#include <string>
#include <vector>

// Owned statics shared with standalone/owned_graphics.cpp or hood_load/lot_route (not duplicated in owned_statics.cpp).
TS2_OWNED_STATIC(ifaces::cIGZGraphicSystem *, 10f51a4){};
TS2_OWNED_STATIC(void *, 10f51b4){};
TS2_OWNED_STATIC(void *, 10f51c8){};
TS2_OWNED_STATIC(void *, 10faf68){};
TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0x54>, 105f82c){}; // cGZBuffer's pool
TS2_OWNED_STATIC(void *, d9a0a8) = reinterpret_cast<void *>(::DeleteObject);
TS2_OWNED_STATIC(void *, d9a144) = reinterpret_cast<void *>(::Sleep);
TS2_OWNED_STATIC(void *, d9a4a4) = reinterpret_cast<void *>(::GetSystemMetrics);
TS2_OWNED_STATIC(void *, d9a514) = reinterpret_cast<void *>(::ReleaseDC);
TS2_OWNED_STATIC(void *, d9a518) = reinterpret_cast<void *>(::GetDC);
TS2_OWNED_STATIC(void *, d9a548) = reinterpret_cast<void *>(::GetAsyncKeyState);
TS2_OWNED_STATIC(void *, d9a570) = reinterpret_cast<void *>(::PostMessageA);
TS2_OWNED_STATIC(void *, d9a578) = reinterpret_cast<void *>(::PeekMessageA);
TS2_OWNED_STATIC(void *, d9a57c) = reinterpret_cast<void *>(::DispatchMessageA);
TS2_OWNED_STATIC(void *, d9a580) = reinterpret_cast<void *>(::TranslateMessage);
TS2_OWNED_STATIC(void *, d9a5a4) = reinterpret_cast<void *>(::GetKeyState);
TS2_OWNED_STATIC(void *, d9a5e0) = reinterpret_cast<void *>(::ClientToScreen);

namespace {

constexpr uint32_t kUiScriptType = 0;
constexpr uint32_t kUiScriptGroup = 0xa99d8a11u;
constexpr uint32_t kClassIdProperty = 0xe85eebdeu;

// The 5 multi-control smoke scripts from notes/feedback/261218zm.md.
constexpr uint32_t kSmokeScripts[] = {
    0x8cabeaefu, // 20 controls
    0xcb980e81u, // 35 controls
    0x8baff56fu, // 37 controls (includes GZWinTreeView)
    0x8c354a82u, // 58 controls
    0xeeca0006u, // 89 controls
};

const char *ClassName(uint32_t clsid)
{
    switch (clsid) {
    case 0xe2ba00eeu: return "GZWin";
    case 0x4386d516u: return "GZWinGen";
    case 0x22ecfc47u: return "GZWinBtn";
    case 0x00000592u: return "GZWinText";
    case 0x231a1c58u: return "GZWinTextEdit";
    case 0xc2afa76eu: return "GZWinFlatRect";
    case 0x82fe68c4u: return "GZWinBMP";
    case 0x61325a2eu: return "GZWinScrollbar";
    case 0x4b42da5du: return "GZWinScrollbar2";
    case 0x21325208u: return "GZWinSlider";
    case 0x612ce0c4u: return "GZWinSpinner";
    case 0x00000598u: return "GZWinListBox";
    case 0x0000059bu: return "GZWinCombo";
    case 0x21335c5au: return "GZWinLineInput";
    case 0xa1336cc1u: return "GZWinOptGrp";
    case 0x4303e5b6u: return "GZWinOutline";
    case 0x078e8055u: return "GZWinFolders";
    case 0x3ae8bae1u: return "GZWinTreeView";
    case 0x00000593u: return "GZWinMsgBox";
    case 0x86cb8b28u: return "GZWinPieMenu";
    default: return "Unknown";
    }
}

uint32_t ReadClassProperty(cIGZWin *win)
{
    ifaces::cIGZVariant *var = nullptr;
    if (!win->GetProperty(kClassIdProperty, &var) || !var) return 0;
    const uint32_t clsid = var->ValUint32();
    var->Release();
    return clsid;
}

uint64_t Fnv1a64(const std::string &s)
{
    uint64_t h = 14695981039346656037ull;
    for (unsigned char c : s) {
        h ^= c;
        h *= 1099511628211ull;
    }
    return h;
}

struct TreeDumpContext {
    std::ostringstream out;
    int depth = 0;
    uint32_t nodeCount = 0;
    uint32_t maxDepth = 0;
    uint32_t scrollbarAttachments = 0;
    uint32_t serializedBytes = 0;
};

bool __cdecl DumpChildVisitor(cIGZWin *, uint32_t, void *childPtr, void *ctxPtr);

void DumpWindow(cIGZWin *win, TreeDumpContext &ctx)
{
    ++ctx.nodeCount;
    if (static_cast<uint32_t>(ctx.depth) > ctx.maxDepth) ctx.maxDepth = static_cast<uint32_t>(ctx.depth);

    const uint32_t clsid = ReadClassProperty(win);
    const uint32_t id = win->GetID();
    const int32_t l = win->GetLeft();
    const int32_t t = win->GetTop();
    const int32_t r = win->GetRight();
    const int32_t b = win->GetBottom();
    const bool visible = win->IsFlagSet(0x1u);
    const bool enabled = win->IsFlagSet(0x2u);
    const uint32_t childCount = win->GetChildCount();

    // Check scrollbar attachments on TextEdit and ListBox controls.
    char sbInfo[32] = "";
    void *rawEdit = nullptr;
    if (win->QueryInterface(cIGZWinTextEdit::kIID, &rawEdit) && rawEdit) {
        auto *const te = static_cast<cIGZWinTextEdit *>(rawEdit);
        const bool v = te->IsVScrollbarVisible();
        const bool h = te->IsHScrollbarVisible();
        if (v || h) ++ctx.scrollbarAttachments;
        std::snprintf(sbInfo, sizeof sbInfo, " sb=v%d/h%d", v ? 1 : 0, h ? 1 : 0);
        te->Release();
    } else {
        void *rawList = nullptr;
        if (win->QueryInterface(cIGZWinListBox::kIID, &rawList) && rawList) {
            auto *const lb = static_cast<cIGZWinListBox *>(rawList);
            int8_t v = 0, h = 0;
            lb->GetScrollbars(&v, &h);
            if (v || h) ++ctx.scrollbarAttachments;
            std::snprintf(sbInfo, sizeof sbInfo, " sb=v%d/h%d", v ? 1 : 0, h ? 1 : 0);
            lb->Release();
        }
    }

    // Exercise WriteWindowAttributes (including WriteWindowPropertyVisitor 0x86e7aa) on each loaded node.
    cRZString roundTrip;
    WriteWindowAttributes(As<ifaces::cIGZWin>(win), &roundTrip);
    ctx.serializedBytes += static_cast<uint32_t>(roundTrip.mString.size());

    for (int i = 0; i < ctx.depth; ++i) ctx.out << "  ";
    char line[256];
    std::snprintf(line, sizeof line, "%s(0x%08x) id=0x%08x area=(%d,%d,%d,%d) vis=%d ena=%d children=%u%s\n",
                  ClassName(clsid), clsid, id, l, t, r, b, visible ? 1 : 0, enabled ? 1 : 0, childCount, sbInfo);
    ctx.out << line;

    ++ctx.depth;
    win->VisitChildren(cIGZWin::kIid, &DumpChildVisitor, &ctx);
    --ctx.depth;
}

bool __cdecl DumpChildVisitor(cIGZWin *, uint32_t, void *childPtr, void *ctxPtr)
{
    if (!childPtr || !ctxPtr) return true;
    DumpWindow(static_cast<cIGZWin *>(childPtr), *static_cast<TreeDumpContext *>(ctxPtr));
    return true;
}

struct LoadResult {
    bool ok = false;
    bool missingClass = false;
    uint32_t controlSetCount = 0;
    uint32_t nodeCount = 0;
    uint32_t maxDepth = 0;
    uint32_t scrollbarAttachments = 0;
    uint32_t serializedBytes = 0;
    uint32_t leftoverChildren = 0;
    uint64_t hash = 0;
    std::string dump;
    std::set<std::pair<uint32_t, uint32_t>> missingPairs;
};

LoadResult LoadOnce(uitree::UiRuntime &rt, uint32_t instance)
{
    LoadResult res;
    rt.Framework().Com().ClearMissingClasses();

    cIGZWin *const mainWin = static_cast<cIGZWin *>(rt.WinMgr()->GetMainWindow());
    const uint32_t beforeChildren = mainWin->GetChildCount();

    cIGZScriptableControlSet *set = nullptr;
    const bool loaded = LoadUIScript(instance, 0, nullptr, &set, false);
    res.missingPairs = rt.Framework().Com().MissingPairs();
    res.missingClass = !res.missingPairs.empty();

    if (loaded && set) {
        res.ok = true;
        res.controlSetCount = set->GetCount();
        TreeDumpContext dumpCtx;
        mainWin->VisitChildren(cIGZWin::kIid, &DumpChildVisitor, &dumpCtx);
        res.nodeCount = dumpCtx.nodeCount;
        res.maxDepth = dumpCtx.maxDepth;
        res.scrollbarAttachments = dumpCtx.scrollbarAttachments;
        res.serializedBytes = dumpCtx.serializedBytes;
        res.dump = dumpCtx.out.str();
        res.hash = Fnv1a64(res.dump);

        // Clean destruction of the control set and all loaded windows.
        set->SetOwnsWindows(true);
        set->Release();
        rt.WinMgr()->FlushDeferredDestroys();
    } else if (set) {
        set->SetOwnsWindows(true);
        set->Release();
        rt.WinMgr()->FlushDeferredDestroys();
    }

    // Ensure any stray top-level children created during a partial/failed load are removed.
    if (mainWin->GetChildCount() != beforeChildren) {
        res.leftoverChildren = mainWin->GetChildCount() - beforeChildren;
        mainWin->DestroyChildren();
        rt.WinMgr()->FlushDeferredDestroys();
    }
    return res;
}

struct GroupFilter : cIGZPersistResourceKeyFilter {
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool IsKeyIncluded(const uint32_t *key) override
    {
        return key[0] == kUiScriptType && key[1] == kUiScriptGroup;
    }
};

bool RunOneAndRepeat(uitree::UiRuntime &rt, uint32_t instance, bool printDump, bool verbose)
{
    const LoadResult first = LoadOnce(rt, instance);
    const LoadResult second = LoadOnce(rt, instance);
    const bool same = first.ok && second.ok && first.dump == second.dump && first.hash == second.hash &&
                      first.nodeCount == second.nodeCount && first.controlSetCount == second.controlSetCount &&
                      first.leftoverChildren == 0 && second.leftoverChildren == 0;
    if (verbose || !same) {
        std::printf("script 0x%08x: %s controls=%u nodes=%u depth=%u sb=%u writerBytes=%u hash=%016llx repeat=%s",
                    instance, first.ok ? "OK" : "FAIL", first.controlSetCount, first.nodeCount, first.maxDepth,
                    first.scrollbarAttachments, first.serializedBytes,
                    static_cast<unsigned long long>(first.hash), same ? "MATCH" : "MISMATCH");
        if (first.leftoverChildren || second.leftoverChildren)
            std::printf(" leftover=%u/%u", first.leftoverChildren, second.leftoverChildren);
        if (!first.missingPairs.empty()) {
            std::printf(" missing=");
            bool comma = false;
            for (const auto &p : first.missingPairs) {
                std::printf("%s0x%08x(iid=0x%08x)", comma ? "," : "", p.first, p.second);
                comma = true;
            }
        }
        std::printf("\n");
    }
    if (printDump && first.ok) std::fputs(first.dump.c_str(), stdout);
    return same && !first.missingClass;
}

int RunAll(uitree::UiRuntime &rt, bool verbose)
{
    GroupFilter filter;
    cIGZPersistResourceKeyList keys;
    cGZPersistDBSegment *const seg = rt.PackageSegment();
    seg->GetResourceKeyList(&keys, &filter);
    std::sort(keys.begin(), keys.end(), [](const cGZPersistResourceKey &a, const cGZPersistResourceKey &b) {
        return a.instance < b.instance;
    });

    uint32_t total = 0;
    uint32_t standardTotal = 0;
    uint32_t standardOk = 0;
    uint32_t customSkipped = 0;
    uint32_t failed = 0;
    uint32_t totalNodes = 0;
    std::set<uint32_t> customClasses;

    for (const cGZPersistResourceKey &key : keys) {
        ++total;
        const LoadResult first = LoadOnce(rt, key.instance);
        if (first.missingClass) {
            ++customSkipped;
            for (const auto &p : first.missingPairs) customClasses.insert(p.first);
            continue;
        }
        ++standardTotal;
        const LoadResult second = LoadOnce(rt, key.instance);
        const bool same = first.ok && second.ok && first.dump == second.dump && first.hash == second.hash &&
                          first.leftoverChildren == 0 && second.leftoverChildren == 0;
        if (same) {
            ++standardOk;
            totalNodes += first.nodeCount;
            if (verbose) {
                std::printf("  OK 0x%08x controls=%u nodes=%u depth=%u hash=%016llx\n", key.instance,
                            first.controlSetCount, first.nodeCount, first.maxDepth,
                            static_cast<unsigned long long>(first.hash));
            }
        } else {
            ++failed;
            std::printf("  FAIL 0x%08x ok=%d/%d nodes=%u/%u leftover=%u/%u\n", key.instance, first.ok ? 1 : 0,
                        second.ok ? 1 : 0, first.nodeCount, second.nodeCount, first.leftoverChildren,
                        second.leftoverChildren);
        }
    }

    std::printf(
        "ui_tree --all: total=%u standard=%u/%u ok (nodes=%u, deterministic repeat) "
        "custom_with_missing_clsid=%u failed=%u\n",
        total, standardOk, standardTotal, totalNodes, customSkipped, failed);
    if (!customClasses.empty()) {
        std::printf("unregistered custom class ids (%u):", static_cast<unsigned>(customClasses.size()));
        for (uint32_t id : customClasses) std::printf(" 0x%08x", id);
        std::printf("\n");
    }
    return failed == 0 ? 0 : 1;
}

} // namespace

int main(int argc, char **argv)
{
    if (argc < 2) {
        std::fprintf(stderr, "usage: ui_tree <ui.package> [--all] [--verbose] [--script <hex>] [--dump]\n");
        return 2;
    }

    const std::string packagePath = argv[1];
    bool runAll = false;
    bool dump = false;
    bool verbose = false;
    std::vector<uint32_t> explicitScripts;

    for (int i = 2; i < argc; ++i) {
        if (std::strcmp(argv[i], "--all") == 0) {
            runAll = true;
        } else if (std::strcmp(argv[i], "--dump") == 0) {
            dump = true;
        } else if (std::strcmp(argv[i], "--verbose") == 0) {
            verbose = true;
        } else if (std::strcmp(argv[i], "--script") == 0 && i + 1 < argc) {
            explicitScripts.push_back(static_cast<uint32_t>(std::strtoul(argv[++i], nullptr, 16)));
        } else {
            std::fprintf(stderr, "ui_tree: unknown option '%s'\n", argv[i]);
            return 2;
        }
    }

    uitree::UiRuntime runtime;
    if (!runtime.Start(packagePath)) {
        std::fprintf(stderr, "ui_tree: %s\n", runtime.Error());
        return 1;
    }

    int exitCode = 0;
    if (runAll) {
        exitCode = RunAll(runtime, verbose);
    } else if (!explicitScripts.empty()) {
        for (uint32_t id : explicitScripts) {
            if (!RunOneAndRepeat(runtime, id, dump, true)) exitCode = 1;
        }
    } else {
        uint32_t passed = 0;
        for (uint32_t id : kSmokeScripts) {
            if (RunOneAndRepeat(runtime, id, dump, true)) ++passed;
            else exitCode = 1;
        }
        std::printf("ui_tree smoke: %u/%u scripts passed (load + deterministic repeat + clean teardown)\n", passed,
                    static_cast<unsigned>(std::size(kSmokeScripts)));
    }

    runtime.Shutdown();
    return exitCode;
}
