// Unit checks for TreeErrorText's image-backed vs standalone fallback providers
// (src/ts/cTSObjectErrorText.cpp, src/hook/tables/cTSObjectErrorText.cpp).
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"

#include "gz/cIGZString.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectErrorText.h"
#include "ts/cTSRoute.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace {

struct ScopedProvider {
    TreeErrorTextProvider saved;
    explicit ScopedProvider(TreeErrorTextProvider next) : saved(CurrentTreeErrorTextProvider())
    {
        SetTreeErrorTextProvider(next);
    }
    ~ScopedProvider() { SetTreeErrorTextProvider(saved); }
};

struct FakeTreeSim {
    void **vt;
    int32_t errorCode = 0;
};

int32_t __fastcall FakeGetErrorCode(FakeTreeSim *self, void *) { return self->errorCode; }

struct FakeLocationString {
    void **vt;
};

const char *__fastcall EmptyCStr(void *, void *) { return ""; }
uint32_t __fastcall EmptyLen(void *, void *) { return 0; }

struct FakeServiceC {
    void **vt;
    FakeLocationString *location;
};

void *__fastcall GetEmptyLocation(FakeServiceC *self, void *) { return self->location; }

FakeServiceC *gFakeServiceC = nullptr;
void *__cdecl FakeCachedSingletonC() { return gFakeServiceC; }
cITSRouteManager *__cdecl FakeCachedRouteManager() { return nullptr; }

// Minimal object storage: only +0x4 (the tree sim face) is read by FormatTreeError.
struct FakeObjectLayout {
    void *objVt;
    FakeTreeSim treeSim;
};

} // namespace

DIFF_TEST(TSObjectErrorText_Providers, 0x5290e0)
{
    TreeErrorTextProvider imageProvider = CurrentTreeErrorTextProvider();
    // Hooked/difftest builds register the image-backed provider during startup.
    if (!imageProvider) {
        ctx.Fail("expected image-backed TreeErrorText provider to be registered");
        return;
    }

    const int32_t knownSample[] = {0x0, 0x1, 0x25, 0x3e, 0x41, 0x6a, 0x6c, 0x80, 0x81, 0x9a, 0x9c, 0xa0, 0x3e8, 0x3e9,
                                   0x44c, 0x452};
    const int32_t unknownSample[] = {-1, 0x3f, 0x40, 0x6b, 0x9b, 0xa1, 0xa2, 0x3e7, 0x3ea, 0x44b, 0x453, 0x7fff};

    // Pinned RVA anchors guard the table itself against silent RVA drift.
    ++ctx.cases;
    if (TreeErrorTextRva(0x0) != 0xdd0d8c || TreeErrorTextRva(0x1) != 0xdd0fb4 || TreeErrorTextRva(0x3f) != 0) {
        ctx.Fail("pinned TreeErrorTextRva anchor mismatch");
        return;
    }

    // Every known code in the image-backed provider must match the exact image address from TreeErrorTextRva.
    for (int32_t code = -4; code <= 0x460; ++code) {
        ++ctx.cases;
        const uint32_t rva = TreeErrorTextRva(code);
        const char *text = TreeErrorText(code);
        if (rva == 0) {
            if (text != nullptr) {
                ctx.Fail("image provider returned non-null for unknown code 0x%x", code);
                return;
            }
        } else {
            const char *expected = ctx.image.At<const char>(rva);
            if (text != expected) {
                ctx.Fail("image provider mismatch for code 0x%x: got %p expected %p", code, text, expected);
                return;
            }
        }
    }

    // Passing nullptr resets to the standalone diagnostic fallback.
    {
        ScopedProvider scoped(nullptr);
        if (CurrentTreeErrorTextProvider() == imageProvider) {
            ctx.Fail("SetTreeErrorTextProvider(nullptr) did not switch to standalone fallback");
            return;
        }
        for (int32_t code = -4; code <= 0x460; ++code) {
            ++ctx.cases;
            const uint32_t rva = TreeErrorTextRva(code);
            const char *text = TreeErrorText(code);
            if (rva == 0) {
                if (text != nullptr) {
                    ctx.Fail("standalone fallback returned non-null for unknown code 0x%x", code);
                    return;
                }
            } else {
                char expected[32];
                std::snprintf(expected, sizeof(expected), "BHAV error 0x%x", static_cast<unsigned>(code));
                if (!text || std::strcmp(text, expected) != 0) {
                    ctx.Fail("standalone fallback for 0x%x: got '%s' expected '%s'", code, text ? text : "<null>", expected);
                    return;
                }
            }
        }
        for (int32_t code : unknownSample) {
            ++ctx.cases;
            if (TreeErrorText(code) != nullptr) {
                ctx.Fail("standalone fallback returned non-null for unknown code 0x%x", code);
                return;
            }
        }
        (void)knownSample;
    }

    // Custom provider override works and is restored cleanly by ScopedProvider.
    auto customProvider = [](int32_t code) -> const char * { return code == 0x2a ? "custom" : nullptr; };
    {
        ScopedProvider scoped(customProvider);
        ++ctx.cases;
        if (CurrentTreeErrorTextProvider() != customProvider) {
            ctx.Fail("SetTreeErrorTextProvider(custom) did not install provider");
            return;
        }
        const char *hit = TreeErrorText(0x2a);
        const char *miss = TreeErrorText(0x0);
        if (!hit || std::strcmp(hit, "custom") != 0 || miss != nullptr) {
            ctx.Fail("custom provider returned unexpected results");
            return;
        }
    }

    ++ctx.cases;
    if (CurrentTreeErrorTextProvider() != imageProvider) {
        ctx.Fail("ScopedProvider did not restore image-backed provider");
        return;
    }

    // Confirm cTSObject::FormatTreeError works cleanly under the standalone fallback for known and unknown codes.
    {
        ScopedProvider scoped(nullptr);
        void *treeVt[20] = {};
        treeVt[17] = reinterpret_cast<void *>(&FakeGetErrorCode);
        void *strVt[16] = {};
        strVt[5] = reinterpret_cast<void *>(&EmptyCStr);
        strVt[6] = reinterpret_cast<void *>(&EmptyCStr);
        strVt[7] = reinterpret_cast<void *>(&EmptyLen);
        void *svcVt[30] = {};
        svcVt[27] = reinterpret_cast<void *>(&GetEmptyLocation);

        FakeLocationString loc{strVt};
        FakeServiceC svc{svcVt, &loc};
        gFakeServiceC = &svc;

        shape::CodePatch cachedC(reinterpret_cast<void *>(&GetCachedSingletonC), reinterpret_cast<void *>(&FakeCachedSingletonC));
        shape::CodePatch cachedRoute(reinterpret_cast<void *>(&CachedRouteManager), reinterpret_cast<void *>(&FakeCachedRouteManager));

        FakeObjectLayout obj{};
        obj.treeSim.vt = treeVt;

        cRZString out;
        out.Construct("");

        // Known code -> standalone diagnostic text.
        ++ctx.cases;
        obj.treeSim.errorCode = 0x25;
        reinterpret_cast<cTSObject *>(&obj)->cTSObject::FormatTreeError(out.AsInterface());
        if (out.mString != "BHAV error 0x25") {
            ctx.Fail("FormatTreeError standalone fallback for 0x25: got '%s'", out.mString.c_str());
            out.Destruct();
            gFakeServiceC = nullptr;
            return;
        }

        // Route error code -> still copies fallback cleanly with no route manager.
        ++ctx.cases;
        obj.treeSim.errorCode = 0x80;
        reinterpret_cast<cTSObject *>(&obj)->cTSObject::FormatTreeError(out.AsInterface());
        if (out.mString != "BHAV error 0x80") {
            ctx.Fail("FormatTreeError standalone fallback for 0x80: got '%s'", out.mString.c_str());
            out.Destruct();
            gFakeServiceC = nullptr;
            return;
        }

        // Unknown code -> unrecognized format with signed code.
        ++ctx.cases;
        obj.treeSim.errorCode = 0x3f;
        reinterpret_cast<cTSObject *>(&obj)->cTSObject::FormatTreeError(out.AsInterface());
        if (out.mString != "Unrecognized error condition : 63") {
            ctx.Fail("FormatTreeError standalone fallback for 0x3f: got '%s'", out.mString.c_str());
            out.Destruct();
            gFakeServiceC = nullptr;
            return;
        }

        out.Destruct();
        gFakeServiceC = nullptr;
    }
}
