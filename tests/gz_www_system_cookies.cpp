// cRZCookieManager. The original's side is the original's constructor, vtable and code; ours is
// tested through our compiler's vtable and through the image's vtable with our hook rows in it (Route). The files are
// real, in the run's own directory, which is also the current one (the default file name has no directory).
//
// Narrowings:
//  - The ports of a parsed cookie are compared up to the 0 that ends them: 0x9777e4 leaves the rest of the list as it
//    was (it stores the ports it read, 0x977b8e, and the 0 after them, 0x977b9e, or one port and a 0, 0x977bd4 and
//    0x977bcd; its record's constructor 0x9748a1 does not clear the list), ours has zeros there.
//  - 0x9780c6 (MakeRoom) never ends when fewer than half of the cookies asked for had expired and there are others
//    left (it looks for the oldest again and drops none, 0x978184): it is run where it ends, which is also when
//    0x974fa7 meets it (mMaxCookies is set low for that).
//  - 0x974fa7 calls itself for ever on a cookie whose text gives no name at all (nothing but quotes or semicolons),
//    from a URL without a host and path: it parses the text (0x974ffe) and passes the result, again a text without
//    pairs, to itself (0x97500f). Not run there on either side.
//  - The list's limit of 10000 cookies (0x977dbf) is reached with cRZIniFile::GetString (0x9c679f, verified on its
//    own) stood in for on both sides; the other files are read by it.
//  - Times that come from the clock are compared in hundreds of seconds from now (gz_www_system_fakes.h), as the
//    sides run one after the other: ParseCookie reads it at 0x977839, AddCookie at 0x9752d5.
#include "gz_www_system_fakes.h"

#include "rz/cRZHTTPCookies.h"
#include "rz/cRZIniFile.h"

#include <algorithm>
#include <cstring>
#include <iterator>
#include <string>

namespace {

using namespace wwwfx;

const vtpair::Entry kVtPairs[] = {
    {"cRZCookieManager", cRZCookieManager::kVTable, &cRZCookieManager::OwnVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr size_t kSlots = 20;
const std::string kFile = "CookieData.ini";
const std::string kOtherFile = "Other.ini";

enum Route { kOwnTable, kHookRows };
constexpr Route kRoutes[] = {kOwnTable, kHookRows};
std::string RouteName(Route route) { return route == kOwnTable ? " (own table)" : " (hook rows)"; }

struct World {
    explicit World(difftest::Context &ctx) { PrepareTimeZone(ctx); }
    WideFunctions files;
    InSandbox current;
};

std::string ExpiryText(uint32_t time)
{
    if (time == cRZCookie::kExpiryDiscard) return "discard";
    if (time == cRZCookie::kExpirySession) return "session";
    return TimeFromNow(time);
}

void Dump(Side &side, const cRZCookie &cookie)
{
    side.Text("cookie", cookie.mText);
    DumpHeaders(side, cookie.mPairs);
    side.Text("  comment", cookie.mComment);
    side.Text("  comment URL", cookie.mCommentURL);
    side.Text("  domain", cookie.mDomain);
    side.Text("  path", cookie.mPath);
    side.Log("  version %u expires %s secure %u", cookie.mVersion, ExpiryText(cookie.mExpires).c_str(), cookie.mSecure);
    for (const uint32_t port : cookie.mPorts) {
        side.Log("  port %u", port);
        if (port == 0) break;
    }
}

struct SideManager {
    Side &side;
    Route route;
    hookedtable::HookedTable hooked{cRZCookieManager::kVTable, kSlots};
    Noise<cRZCookieManager> memory;
    cRZCookieManager *manager;

    SideManager(Side &on, Route by) : side(on), route(by)
    {
        RemoveFiles();
        manager = Build(memory.bytes);
    }
    ~SideManager()
    {
        side.Code<void(__thiscall *)(cRZCookieManager *)>(0x974c2f)(manager);
        DumpFiles();
        RemoveFiles();
    }
    cRZCookieManager *Build(void *at) const
    {
        auto *built = side.Code<cRZCookieManager *(__thiscall *)(void *)>(0x974ad4)(at);
        if (side.ours && route == kHookRows) *reinterpret_cast<uint32_t *>(at) = hooked.Word();
        return built;
    }
    static void RemoveFiles()
    {
        for (const std::string &file : {kFile, kOtherFile}) RemoveFile(SandboxFile(file));
    }
    void DumpFiles() const
    {
        for (const std::string &file : {kFile, kOtherFile}) side.Text(file.c_str(), FileText(SandboxFile(file)));
    }
    void Dump() const
    {
        side.Log("manager: ready %d refs %u binary %d most %u, %u cookies", manager->mReady, manager->mRefCount, manager->mBinary,
                 manager->mMaxCookies, static_cast<uint32_t>(manager->mCookies.size()));
        side.Text("file", manager->mFile);
        for (const cRZCookie &cookie : manager->mCookies) ::Dump(side, cookie);
    }
    bool Set(const std::string &header, const char *url)
    {
        const cRZString from(url != nullptr ? url : "");
        const bool set = manager->SetCookie(&header, url != nullptr ? &from : nullptr);
        side.Log("set %d", set);
        return set;
    }
    void Header(const char *url)
    {
        const cRZString to(url);
        std::string header = "left over";
        side.Log("%d", manager->GetCookieHeader(&to, &header));
        side.Text("header", header);
    }
};

const char *const kUrls[] = {
    "http://www.maxis.com/games/sims/index.html", "https://www.maxis.com/games/", "http://maxis.com/", "http://www.maxis.com:8080/games/x",
    "http://a.b.maxis.com/x", "http://localhost/games", "www.maxis.com/games", "http://www.ea.com/", "ftp://ftp.maxis.com/games/a.zip",
    "http://www.maxis.com", "", "http://xmaxis.com/", "http://maxis.com.maxis.com/",
    "http://maxis.com./", "http://x.y/",
};

const char *const kHeaders[] = {
    "a=1",
    "a=2; path=/",
    "a=3; path=/games; domain=.maxis.com",
    "a=4; Path=/games/sims; Domain=maxis.com; Secure",
    "b=5; DOMAIN=.com",
    "b=6; domain=com.",
    "b=7; domain=.b.maxis.com; path=/",
    "b=8; domain=www.maxis.com; path=/",
    "b=9; domain=ea.com; path=/",
    "b=10; domain=x",
    "b=11; domain=; path=",
    "c=12; expires=Wed, 07 Nov 2001 08:49:37 GMT",
    "c=13; expires=Fri, 07 Nov 2036 08:49:37 GMT",
    "c=14; Expires=nonsense",
    "c=15; Max-Age=0",
    "c=16; Max-Age=1000; path=/; domain=.maxis.com",
    "c=17; max-age=-100",
    "c=18; discard",
    "d=19; port; path=/",
    "d=20; port=\"\"; path=/",
    "d=21; port=\"80\"; path=/",
    "d=22; port=\"80,8080\"; path=/; domain=.maxis.com",
    "d=23; port=\"8080,81,443\"; path=/; domain=.maxis.com",
    "d=24; port=\"1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,8080,80,17\"; path=/; domain=.maxis.com",
    "e=25; Version=1; Comment=\"what it is for\"; CommentURL=\"http://www.maxis.com/why\"; path=/; domain=.maxis.com",
    "e=26; version=7; path=/games; domain=.maxis.com; f=27; g",
    "Version=1; e=28; path=/; domain=.maxis.com",
    "e",
    "=29",
    "e==30=; path=/",
    "\"e=31\"; path=/",
    "\"\"",
    ";;;",
    "comment=32; path=/; domain=.maxis.com",
    "h=33; domain=maxis.com.; path=/",
    "h=34; domain=x.y; path=/",
    "h=35; domain=.y; path=/",
    "",
};

// Every header from every URL, and what is then sent to each. Reaches 0x9753b8 (SetCookie), 0x9777e4 (ParseCookie),
// 0x974fa7 (AddCookie), 0x976b51 and 0x97687f (the header sent).
DIFF_TEST(WWWSystem_CookiesFromHeaders, 0x9777e4)
{
    const World world(ctx);
    uint32_t kept = 0, sent = 0;
    for (const Route route : kRoutes) {
        for (const char *header : kHeaders) {
            const bool nameless = std::strcmp(header, "\"\"") == 0 || std::strcmp(header, ";;;") == 0;
            for (const char *url : kUrls) {
                if (*url == '\0' && nameless) continue; // see above
                const std::string log = Compare(ctx, std::string("cookie ") + header + " from " + url + RouteName(route), [&](Side &side) {
                    SideManager made(side, route);
                    made.Set(header, url);
                    made.Dump();
                    for (const char *to : kUrls) made.Header(to);
                });
                if (log.find("set 1") != std::string::npos) ++kept;
                if (log.find("header='a=") != std::string::npos) ++sent;
            }
            Compare(ctx, std::string("cookie ") + header + " from nowhere" + RouteName(route), [&](Side &side) {
                SideManager made(side, route);
                made.Set(header, nullptr);
                made.Dump();
                for (const char *to : kUrls) made.Header(to);

                cRZCookie cookie;
                cookie.mText = header;
                cookie.mComment = cookie.mDomain = "left over";
                cookie.mPorts[0] = 7;
                side.Log("parsed %d", made.manager->ParseCookie(&cookie, nullptr));
                Dump(side, cookie);
            });
        }
    }
    if (kept == 0 || sent == 0) ctx.Fail("%u cookies kept, %u sent", kept, sent);
}

// Attributes past the 40 that are read, and cookies past the 1000 that are sent.
DIFF_TEST(WWWSystem_CookieLimits, 0x97687f)
{
    const World world(ctx);
    for (const Route route : kRoutes) {
        for (const int count : {38, 39, 40, 41}) {
            Compare(ctx, "attributes " + std::to_string(count) + RouteName(route), [&](Side &side) {
                SideManager made(side, route);
                std::string header = "a=1";
                for (int i = 0; i < count; ++i) header += "; x" + std::to_string(i) + "=" + std::to_string(i);
                made.Set(header, "http://www.maxis.com/");
                side.Log("%u pairs", static_cast<uint32_t>(made.manager->mCookies.front().mPairs.size()));
                made.Header("http://www.maxis.com/");
            });
        }
        Compare(ctx, "1001 cookies" + RouteName(route), [&](Side &side) {
            SideManager made(side, route);
            cRZCookie cookie;
            cookie.mPairs = {{"name", "value"}};
            cookie.mDomain = ".maxis.com";
            cookie.mPath = "/";
            for (int i = 0; i < 1001; ++i) {
                cookie.mPairs[0].second = std::to_string(i);
                made.manager->mCookies.push_back(cookie);
            }
            made.Header("http://www.maxis.com/");
        });
    }
}

// 0x974ad4, 0x976dbd (Init), 0x97859e (Shutdown), 0x975a9c, 0x977fb6 (the counts), 0x974f85 and 0x974c2f (the end).
DIFF_TEST(WWWSystem_CookieManagerLifetime, 0x974ad4)
{
    const World world(ctx);
    const std::string saved = "[CookieData]\r\nCookieData00000=a=1; path=/; domain=.maxis.com; max-age=1000\r\n";
    for (const Route route : kRoutes) {
        for (int i = 0; i < 8; ++i) {
            Compare(ctx, "manager, case " + std::to_string(i) + RouteName(route), [&](Side &side) {
                SideManager made(side, route);
                cRZCookieManager *manager = made.manager;
                if ((i & 1) != 0) MakeFile(SandboxFile(kFile), saved);
                side.Log("this %d", manager == made.memory.Get());
                if (route == kOwnTable) side.Log("table %d", HasTable(side, manager, cRZCookieManager::kVTable, cRZCookieManager::OwnVTable()));
                made.Dump();
                side.Log("%d", manager->Shutdown()); // not ready: nothing is saved
                made.DumpFiles();
                if ((i & 2) != 0) made.Set("b=2; path=/; max-age=500", "http://www.maxis.com/"); // kept instead of the file
                for (int again = 0; again < 2; ++again) {
                    side.Log("%d", manager->Init());
                    made.Dump();
                }
                manager->mCookies.clear();
                MakeFile(SandboxFile(kFile), saved);
                side.Log("%d", manager->Init()); // ready: the file is not read again
                made.Dump();
                for (int count = 0; count < 3; ++count) side.Log("%u", manager->AddRef());
                side.Log("%u", manager->Release());
                side.Log("%u", manager->Release());
                if ((i & 4) != 0) {
                    side.Log("%d", manager->Shutdown());
                    made.Dump();
                }
            });
        }
        for (const uint32_t how : {0u, 1u, 2u, 3u, 4u, 5u}) {
            Compare(ctx, "manager freed, case " + std::to_string(how) + RouteName(route), [&](Side &side) {
                using Deleting = void *(__thiscall *)(void *, uint32_t);
                SideManager made(side, route); // for its table
                void *heap = ::operator new(sizeof(cRZCookieManager));
                cRZCookieManager *manager = made.Build(heap);
                if (how == 5) manager->AddRef();
                difftest::FreeRecorder frees;
                if (how < 4) side.Log("this %d", side.Code<Deleting>(0x974f85)(manager, how) == heap);
                else side.Log("%u", manager->Release());
                frees.Stop();
                const bool freed = frees.Freed(heap);
                side.Log("freed %d", freed);
                if (!freed) ::operator delete(heap);
            });
        }
    }
}

// Has a cookie for every key but that of the binary files; the same one, but for its value.
bool __fastcall StandGetString(cRZIniFile *, void *, const cIGZString *section, const cIGZString *key, cIGZString *out)
{
    if (std::strcmp(section->ToChar(), "CookieData") != 0) return false;
    const std::string text = std::string("a=") + key->ToChar() + "; path=/";
    out->FromChar(text.c_str(), static_cast<uint32_t>(text.size()));
    return true;
}

// The file: 0x9785bc (Save), 0x977dbf (Load), 0x978548 (SetBinary), 0x9764a0, 0x97849d (its name), 0x975c56
// (RemoveSavedFile), 0x977fed (Clear).
DIFF_TEST(WWWSystem_CookieFile, 0x9785bc)
{
    const World world(ctx);
    uint32_t loaded = 0;
    for (const Route route : kRoutes) {
        for (const bool binary : {false, true}) {
            for (int i = 0; i < 4; ++i) {
                const std::string log = Compare(ctx, "cookie file, case " + std::to_string(i) + RouteName(route), [&](Side &side) {
                    SideManager made(side, route);
                    cRZCookieManager *manager = made.manager;
                    manager->SetBinary(binary);
                    if (i != 0) {
                        made.Set("a=1; max-age=1000", "http://www.maxis.com/games/x");
                        made.Set("session=1", "http://www.maxis.com/");
                        made.Set("b=\"2; 3\"; path=/; domain=.maxis.com; max-age=2000; secure", nullptr);
                        made.Set("c=\x01\x80\xff; path=/; domain=.maxis.com; max-age=2000", nullptr);
                    }
                    if (i == 2) made.Set("long=" + std::string(17000, 'x') + "; max-age=300; path=/", nullptr);
                    side.Log("saved %d", manager->Save());
                    made.DumpFiles();
                    side.Log("cleared %d", manager->Clear());
                    made.Dump();
                    side.Log("loaded %d", manager->Load());
                    side.Log("%u back", static_cast<uint32_t>(manager->mCookies.size()));
                    made.Dump();

                    cRZString name("left over");
                    const cRZString other(SandboxFile(kOtherFile)), first(SandboxFile(kFile));
                    side.Log("%d", manager->SetFile(&other)); // no such file: no cookies
                    side.Log("%d", manager->GetFile(&name));
                    side.Log("other %d", name.mString == other.mString);
                    side.Log("%u cookies", static_cast<uint32_t>(manager->mCookies.size()));
                    made.Set("d=4; max-age=100; path=/", nullptr);
                    side.Log("%d", manager->SetFile(&other)); // the same: not loaded again
                    side.Log("%u cookies", static_cast<uint32_t>(manager->mCookies.size()));
                    side.Log("%d", manager->Save());
                    side.Log("%d", manager->SetFile(&first));
                    side.Log("%u cookies", static_cast<uint32_t>(manager->mCookies.size()));
                    if (i == 3) {
                        void *held = difftest::SandboxCreateFile(L"CookieData.ini", GENERIC_READ, OPEN_EXISTING, 0);
                        side.Log("removed %d", manager->RemoveSavedFile());
                        difftest::SandboxCloseFile(held);
                    }
                    for (int again = 0; again < 2; ++again) side.Log("removed %d", manager->RemoveSavedFile());
                    made.DumpFiles();
                });
                if (log.find("\n3 back\n") != std::string::npos) ++loaded;
            }
        }
        // The 10000 cookies that are read. A file with so many takes 0x9c679f minutes, so it is stood in for.
        Compare(ctx, "many cookies" + RouteName(route), [&](Side &side) {
            const shape::StandIn get(0x9c679f, shape::OurVirtualBody<cRZIniFile>(&cRZIniFile::GetString), &StandGetString);
            SideManager made(side, route);
            MakeFile(SandboxFile(kFile), "a file");
            side.Log("loaded %d", made.manager->Load());
            made.Dump();
        });
        // A gap ends the list; an entry in the section "Admin" makes it a binary one.
        for (const char *text : {"[CookieData]\r\nCookieData00000=a=1; path=/\r\nCookieData00002=b=2; path=/\r\n",
                                 "[Admin]\r\nBinary=0\r\n[CookieData]\r\nCookieData00000=613D313B20706174683D2F\r\nCookieData00001=zz\r\n",
                                 "[CookieData]\r\nCookieData00000=\r\nCookieData00001=b=2; path=/\r\n", "nothing of the kind"}) {
            Compare(ctx, std::string("cookie file ") + text + RouteName(route), [&](Side &side) {
                SideManager made(side, route);
                MakeFile(SandboxFile(kFile), text);
                side.Log("loaded %d", made.manager->Load());
                made.Dump();
            });
        }
    }
    if (loaded == 0) ctx.Fail("no cookies came back from a file");
}

using FindSameFn = int32_t(__thiscall *)(void *, const cRZCookie *);

// 0x974fa7 on cookies of the test's own making, with 0x976bf8 (FindSame) and 0x976ddb (AllowsPort).
DIFF_TEST(WWWSystem_AddCookie, 0x974fa7)
{
    const World world(ctx);
    const auto now = static_cast<uint32_t>(_time64(nullptr));
    uint32_t added = 0;
    for (const Route route : kRoutes) {
        for (uint32_t seed = 0; seed < 400; ++seed) {
            const std::string log = Compare(ctx, "add cookie, seed " + std::to_string(seed) + RouteName(route), [&](Side &side) {
                Rng rng(seed);
                SideManager made(side, route);
                const char *const names[] = {"a", "b", "A"};
                const std::string domains[] = {".maxis.com", ".maxis.com", "maxis.com", "", ".", ".com", "com", "a.", ".m.", ".b.maxis.com",
                                               ".xis.com", "www.maxis.com", "x.y"};
                const std::string paths[] = {"/", "/", "/games", "/games/sims", "", "games"};
                const uint32_t expiries[] = {cRZCookie::kExpirySession, cRZCookie::kExpirySession, cRZCookie::kExpiryDiscard, 0, 3,
                                             now - 1000, now + 1000, 0xffffffff};
                for (int step = 0; step < 8; ++step) {
                    cRZCookie cookie;
                    const uint32_t kind = Below(rng, 8);
                    if (kind > 1) cookie.mPairs.emplace_back(Pick(rng, names), std::to_string(step));
                    if (kind == 1) cookie.mText = "a=" + std::to_string(step) + "; path=/; domain=.maxis.com";
                    cookie.mDomain = Pick(rng, domains);
                    cookie.mPath = Pick(rng, paths);
                    cookie.mExpires = Pick(rng, expiries);
                    const uint32_t ports = Below(rng, 4) == 0 ? Below(rng, cRZCookie::kMaxPorts + 1) : 0;
                    for (uint32_t i = 0; i < ports; ++i) cookie.mPorts[i] = i == ports - 1 ? 8080 : 80 + (seed + i) % 3;
                    const cRZString url(Pick(rng, kUrls));
                    using AllowsPortFn = bool(__thiscall *)(void *, uint32_t, const cRZCookie *);
                    for (const uint32_t port : {80u, 81u, 8080u, 0u}) {
                        side.Log("port %u: %d", port, side.Code<AllowsPortFn>(0x976ddb)(made.manager, port, &cookie));
                    }
                    side.Log("added %d", made.manager->AddCookie(&cookie, Below(rng, 3) == 0 ? nullptr : &url));
                    side.Log("same %d", side.Code<FindSameFn>(0x976bf8)(made.manager, &cookie));
                    made.Dump();
                }
                // A cookie without a name is like no other.
                if (Below(rng, 2) == 0 && !made.manager->mCookies.empty()) made.manager->mCookies.front().mPairs.clear();
                cRZCookie last;
                last.mPairs.emplace_back("a", "");
                last.mDomain = ".maxis.com";
                last.mPath = "/";
                side.Log("same %d", side.Code<FindSameFn>(0x976bf8)(made.manager, &last));
                last.mPairs.clear();
                side.Log("same %d", side.Code<FindSameFn>(0x976bf8)(made.manager, &last));
            });
            if (log.find("added 1") != std::string::npos) ++added;
        }
    }
    if (added < 100) ctx.Fail("only %u runs added a cookie", added);
}

// 0x9764cf (FindCookie), 0x9767f3, 0x97683b (the copies) and 0x976402 (GetCookies).
DIFF_TEST(WWWSystem_FindCookie, 0x9764cf)
{
    const World world(ctx);
    const auto now = static_cast<uint32_t>(_time64(nullptr));
    uint32_t matches = 0;
    for (const Route route : kRoutes) {
        for (uint32_t seed = 0; seed < 300; ++seed) {
            const std::string log = Compare(ctx, "find cookie, seed " + std::to_string(seed) + RouteName(route), [&](Side &side) {
                Rng rng(seed);
                SideManager made(side, route);
                const std::string domains[] = {".maxis.com", ".com", "", "maxis.com", ".b.maxis.com", "localhost", ".ea.com"};
                const std::string paths[] = {"/", "/", "/games", "/games/sims", "", "ames"};
                const uint32_t expiries[] = {cRZCookie::kExpirySession, cRZCookie::kExpiryDiscard, now - 1000, now + 1000, now + 1000};
                const uint32_t count = Below(rng, 7);
                for (uint32_t i = 0; i < count; ++i) {
                    cRZCookie cookie;
                    cookie.mPairs = {{"n" + std::to_string(i), "v"}};
                    cookie.mDomain = Pick(rng, domains);
                    cookie.mPath = Pick(rng, paths);
                    cookie.mExpires = Pick(rng, expiries);
                    cookie.mSecure = Below(rng, 4) == 0;
                    if (Below(rng, 3) == 0) {
                        cookie.mPorts[0] = 81;
                        const uint32_t last = Below(rng, 2) == 0 ? 1 : cRZCookie::kMaxPorts - 1;
                        cookie.mPorts[last] = Below(rng, 2) == 0 ? 80 : 8080;
                    }
                    made.manager->mCookies.push_back(cookie);
                }
                const cRZString address(Pick(rng, kUrls));
                cRZURL url(&address);
                using FindFn = bool(__thiscall *)(void *, cRZURL *, cRZCookie **, uint32_t);
                for (uint32_t i = 0; i <= count; ++i) {
                    cRZCookie *found = nullptr;
                    const bool any = side.Code<FindFn>(0x9764cf)(made.manager, &url, &found, i);
                    side.Log("found %d at %d", any, any ? static_cast<int>(found - made.manager->mCookies.data()) : -1);
                    cRZCookie copy, other;
                    side.Log("%d", made.manager->FindCookieCopy(&url, &copy, i));
                    Dump(side, copy);
                    side.Log("%d", made.manager->GetCookie(&address, &other, i));
                    Dump(side, other);
                }
                std::string header;
                side.Log("%d", made.manager->MakeCookieHeader(&url, &header));
                side.Text("header", header);
                for (const uint32_t room : {0u, 3u, 8u}) {
                    cRZCookie cookies[8];
                    uint32_t got = room;
                    side.Log("%d", made.manager->GetCookies(cookies, &got));
                    side.Log("%u", got);
                    for (const cRZCookie &cookie : cookies) side.Log("%u", static_cast<uint32_t>(cookie.mPairs.size()));
                }
            });
            if (log.find("found 1 at") != std::string::npos) ++matches;
        }
    }
    if (matches < 50) ctx.Fail("only %u runs found a cookie", matches);
}

// 0x97804a (DropExpired) and 0x9780c6 (MakeRoom), alone and from 0x974fa7.
DIFF_TEST(WWWSystem_CookieEviction, 0x9780c6)
{
    const World world(ctx);
    const auto now = static_cast<uint32_t>(_time64(nullptr));
    enum How : uint32_t { kDropExpired = 0, kMakeRoomLast = 4, kSpared = 5, kAdd = 6, kHowCount }; // 1 ... 4: MakeRoom for so many
    for (const Route route : kRoutes) {
        for (uint32_t expired = 0; expired < 5; ++expired) {
            for (uint32_t others = 0; others < 4; ++others) {
                for (uint32_t how = 0; how < kHowCount; ++how) {
                    // The original ends when enough were dropped, none are left, or all that are left are spared.
                    const uint32_t asked = (std::min)(how, static_cast<uint32_t>(kMakeRoomLast));
                    const bool enough = expired >= asked || expired >= (std::min)(others, asked - expired);
                    if (!enough && how != kSpared) continue;
                    if (how == kAdd && expired + others == 0) continue; // nothing to drop, and nothing may be kept
                    const std::string what = std::to_string(expired) + " expired, " + std::to_string(others) + " not, case ";
                    Compare(ctx, "make room, " + what + std::to_string(how) + RouteName(route), [&](Side &side) {
                        SideManager made(side, route);
                        const uint32_t past[] = {0, cRZCookie::kExpiryDiscard, 3, now - 1000, 500};
                        const uint32_t future[] = {cRZCookie::kExpirySession, now + 1000, 0xffffffff};
                        for (uint32_t i = 0; i < expired + others; ++i) {
                            cRZCookie cookie;
                            cookie.mPairs = {{"n" + std::to_string(i), "v"}};
                            cookie.mDomain = ".maxis.com";
                            cookie.mPath = "/";
                            cookie.mExpires = i < expired ? past[i] : future[i - expired];
                            made.manager->mCookies.push_back(cookie);
                        }
                        // Not all of the expired ones at the front.
                        if (expired != 0 && others != 0) std::swap(made.manager->mCookies.front(), made.manager->mCookies.back());
                        const std::string domain = "www.maxis.com"; // spares the cookies of its own domain
                        using MakeRoomFn = uint32_t(__thiscall *)(void *, uint32_t, const std::string *);
                        if (how == kDropExpired) {
                            side.Log("dropped %u", side.Code<uint32_t(__thiscall *)(void *)>(0x97804a)(made.manager));
                        } else if (how == kAdd) { // one more than fit
                            made.manager->mMaxCookies = expired + others;
                            made.Set("new=1; path=/", nullptr);
                        } else {
                            side.Log("dropped %u", side.Code<MakeRoomFn>(0x9780c6)(made.manager, asked, how == kSpared ? &domain : nullptr));
                        }
                        made.Dump();
                    });
                }
            }
        }
    }
}

// Cookies that expire a second ago, now and in a second: 0x974fa7 (kept?), 0x97683b (sent?), 0x9785bc (saved?) and
// 0x97804a (dropped?).
DIFF_TEST(WWWSystem_CookieExpiresNow, 0x9785bc)
{
    const World world(ctx);
    for (const Route route : kRoutes) {
        Compare(ctx, "cookies that expire now" + RouteName(route), [&](Side &side) {
            WithinOneSecond(side, [&](uint32_t now) {
                SideManager made(side, route);
                for (uint32_t i = 0; i < 3; ++i) {
                    cRZCookie cookie;
                    cookie.mText = "n" + std::to_string(i) + "=1";
                    cookie.mPairs = {{"n" + std::to_string(i), "1"}};
                    cookie.mDomain = ".maxis.com";
                    cookie.mPath = "/";
                    cookie.mExpires = now - 1 + i;
                    side.Log("added %d", made.manager->AddCookie(&cookie, nullptr));
                    made.manager->mCookies.push_back(cookie);
                }
                made.Header("http://www.maxis.com/");
                side.Log("saved %d", made.manager->Save());
                made.DumpFiles();
                side.Log("dropped %u", side.Code<uint32_t(__thiscall *)(void *)>(0x97804a)(made.manager));
                side.Log("%u left", static_cast<uint32_t>(made.manager->mCookies.size()));
            });
        });
    }
}

// Everything, in any order.
DIFF_TEST(WWWSystem_CookieRandomCalls, 0x9753b8)
{
    const World world(ctx);
    for (const Route route : kRoutes) {
        for (uint32_t seed = 0; seed < 150; ++seed) {
            Compare(ctx, "cookie calls, seed " + std::to_string(seed) + RouteName(route), [&](Side &side) {
                Rng rng(seed);
                SideManager made(side, route);
                side.Log("%d", made.manager->Init());
                for (int step = 0; step < 14; ++step) {
                    const uint32_t action = Below(rng, 12);
                    side.Log("-- %u", action);
                    const char *url = Pick(rng, kUrls);
                    if (action < 8) made.Set(kHeaders[Below(rng, 27)], *url != '\0' && action < 6 ? url : nullptr);
                    else if (action == 8) made.manager->SetBinary(Below(rng, 2) != 0);
                    else if (action == 9) side.Log("%d", made.manager->Save());
                    else if (action == 10) side.Log("%d", made.manager->Load());
                    else side.Log("%d", Below(rng, 3) == 0 ? made.manager->Clear() : made.manager->RemoveSavedFile());
                    made.Header(url);
                }
                made.Dump();
                side.Log("%d", made.manager->Shutdown());
                made.DumpFiles();
                side.Log("%d", made.manager->Init());
                made.Dump();
            });
        }
    }
}

// 0x975c8d, the text of a binary file.
DIFF_TEST(WWWSystem_CookieFileText, 0x975c8d)
{
    for (const std::string text : {std::string(), std::string("a=1"), std::string("a\0b\xff longer than the string itself", 34)}) {
        for (const bool inPlace : {false, true}) {
            Compare(ctx, "cookie text of " + std::to_string(text.size()), [&](Side &side) {
                std::string from = text, to = "left over";
                side.Log("%d", side.Code<bool(__thiscall *)(void *, const std::string *, std::string *)>(0x975c8d)(nullptr, &from, inPlace ? &from : &to));
                side.Text("from", from);
                side.Text("to", to);
            });
        }
    }
}

} // namespace
