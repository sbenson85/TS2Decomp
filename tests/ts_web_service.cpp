// cTSWebService: the service's life, its slots, its step stack, connecting step by step, and what it asks the site for.
// The original's side is the original's constructor, vtables and code; ours is tested twice, through our compiler's
// vtables and through the image's four vtables with our hook rows in them. The site's answers, uploads, forms and the
// small classes are in ts_web_service_answers.cpp, the HTTP pieces under the service in ts_web_service_http.cpp. The
// world around the service is in ts_web_service_fakes.h: no thread is started and nothing reaches the network. It counts
// the references to the game's services, so that every one is given back; the lookups themselves are not logged. The
// clock that seeds the transaction ids' generator in the constructor (0x1cbc60) and the time-stamp counter that seeds it
// again in Init (0x1cd101) are stood in for on both sides.
#include "ts_web_service_fakes.h"

#include <string>
#include <vector>

namespace {

using namespace webfx;
using Answer = Made::Answer;

const vtpair::Entry kVtPairs[] = {
    {"cTSWebService+0", cTSWebService::kVTable, &cTSWebService::OwnVTable},
    {"cTSWebService+4", cTSWebService::kUnknownVTable, &cTSWebService::OwnUnknownVTable},
    {"cTSWebService+0x1c", cTSWebService::kTargetVTable, &cTSWebService::OwnTargetVTable},
    {"cTSWebService+0x20", cTSWebService::kWebVTable, &cTSWebService::OwnWebVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

void DumpHeaderFields(Side &side)
{
    for (const auto &[name, value] : ts2_rva_10cb748) side.Text(name.c_str(), value);
}

// ---- the service's life ----

// Covers 0x1cbbf2 0x1cd3ce 0x1cbf61
DIFF_TEST(WebService_Construct, 0x1cbbf2)
{
    Services world;
    const Threads threads;
    BothTables(ctx, "constructed", [&](Side &side, Tables kind) {
        Made made(side, world, kind);
        cTSWebService *service = made.service;
        auto *system = static_cast<cIGZSystemService *>(service);
        auto *unknown = static_cast<rz::cRZUnknownMT *>(service);
        auto *target = static_cast<cIGZMessageTarget2 *>(service);
        if (kind == Tables::Own) {
            side.Log("tables %d %d %d %d", HasTable(side, system, cTSWebService::kVTable, cTSWebService::OwnVTable()),
                     HasTable(side, unknown, cTSWebService::kUnknownVTable, cTSWebService::OwnUnknownVTable()),
                     HasTable(side, target, cTSWebService::kTargetVTable, cTSWebService::OwnTargetVTable()),
                     HasTable(side, made.web, cTSWebService::kWebVTable, cTSWebService::OwnWebVTable()));
        }
        side.Log("client %p ping %p service %08x %d", service->mClient, service->mPing, service->mServiceId, service->mPriority);
        side.Log("untouched %08x %08x %08x", service->mUnidentified4C[0], service->mUnidentified4C[1], service->mUnidentified4C[2]);
        uint32_t random[sizeof service->mRandom / sizeof(uint32_t)];
        std::memcpy(random, &service->mRandom, sizeof random);
        for (const uint32_t word : random) side.Log("random %08x", word);
        made.DumpAll();
        cIGZUnknown *const faces[] = {static_cast<cIGZUnknown *>(made.web), static_cast<cIGZUnknown *>(target),
                                      static_cast<cIGZUnknown *>(system), static_cast<cIGZUnknown *>(unknown)};
        for (const uint32_t iid : {1u, cITSWebService::kIid, cTSWebService::kMessageTargetIid, 3u, 0x12345678u, 0x287fb697u}) {
            for (cIGZUnknown *face : faces) {
                void *out = nullptr;
                const bool answered = face->QueryInterface(iid, &out);
                side.Log("%08x: %d at %d, refs %d", iid, answered,
                         out != nullptr ? static_cast<int>(static_cast<char *>(out) - reinterpret_cast<char *>(service)) : -1,
                         service->mRefCount);
            }
        }
        side.Log("release %u", made.web->Release());
        side.Log("add %u", system->AddRef());
        service->mRefCount = 0;
    });
}

// Covers 0x1cc5c7 0x1cbdde 0x1cbf61
DIFF_TEST(WebService_Create, 0x1cc5c7)
{
    Services world;
    Compare(ctx, "the factory", [&](Side &side) {
        const Statics statics;
        auto *web = static_cast<cITSWebService *>(side.Code<cIGZUnknown *(__cdecl *)()>(0x1cc5c7)());
        auto *service = static_cast<cTSWebService *>(web);
        side.Log("refs %d, 148 %08x, service %08x", service->mRefCount, service->mUnidentified148, service->mServiceId);
        side.Log("ready %d busy %d", web->IsReady(), web->IsBusy());
        web->AddRef();
        web->AddRef();
        side.Log("released %u", web->Release());
        side.Log("released %u", web->Release()); // through the +4 face's deleting destructor
    });
    Compare(ctx, "the destructor", [&](Side &side) {
        const Statics statics;
        Noise<cTSWebService> memory, other;
        auto *service = side.Code<cTSWebService *(__thiscall *)(void *)>(0x1cbbf2)(memory.Get());
        service->mPending.push_back(3);
        service->mErrorText.mString.assign(100, 'e');
        side.Code<void(__thiscall *)(cTSWebService *)>(0x1cbdde)(service);
        service = side.Code<cTSWebService *(__thiscall *)(void *)>(0x1cbbf2)(other.Get());
        side.Log("kept %d", side.Code<cTSWebService *(__thiscall *)(cTSWebService *, uint32_t)>(0x1cbf61)(service, 0) == service);
    });
}

// Covers 0x1ccf3b 0x1cdbd3 0x1cd223 0x1cc60d
DIFF_TEST(WebService_InitShutdown, 0x1ccf3b)
{
    Services world;
    const Threads threads;
    for (int i = 0; i < 16; ++i) {
        const bool stored = (i & 1) != 0, autodial = (i & 2) != 0, connected = (i & 4) != 0;
        BothTables(ctx, "init, case " + std::to_string(i), [&](Side &side, Tables kind) {
            world.settings.clear();
            if (stored) world.settings["autoLoginInfo"] = "kept login";
            world.autodial = autodial;
            world.hasCheats = (i & 8) == 0;
            world.hasTesting = true;
            Made made(side, world, kind);
            made.service->mMessageIds.insert(0x1234); // the constructor leaves it empty
            side.Log("init %d", made.service->Init());
            made.DumpAll();
            DumpHeaderFields(side);
            const cRZHTTPClient *client = made.service->mClient;
            side.Log("client: refs %u timeout %u target %d", client->mRefCount, client->mTimeoutSeconds,
                     client->mTarget == static_cast<cIGZMessageTarget2 *>(made.service));
            side.Text("directory", client->mTempDirectory);
            side.Log("ping: refs %u", made.service->mPing->mRefCount);
            made.web->MakeTransactionId();
            side.Text("id", made.service->mTransactionId);
            if (connected) made.LogIn();
            world.hasTesting = (i & 8) == 0;
            side.Log("shutdown %d", made.service->Shutdown());
            side.Log("client %p, ping %p", made.service->mClient, made.service->mPing);
            side.Log("again %d", made.service->Shutdown());
            made.DumpAll();
            world.hasTesting = world.hasCheats = true;
        });
    }
}

// Covers 0x1cd223
DIFF_TEST(WebService_InitHeaders, 0x1cd223)
{
    Services world;
    for (const uint32_t language : {0u, 1u, 9u, 0x7fffffffu}) {
        Compare(ctx, "headers", [&](Side &side) {
            world.language = language;
            const Statics statics;
            side.Code<void(__cdecl *)()>(0x1cd223)();
            DumpHeaderFields(side);
            world.language = 1;
        });
    }
}

// ---- the slots ----

// Covers 0x1cc677 0x1cc69c 0x1cdbc5 0x1cc60d 0x1cdbab 0x1cdbb8 0x1cc670
DIFF_TEST(WebService_Fields, 0x1cc677)
{
    Services world;
    const Threads threads;
    for (const bool paths : {false, true}) {
        BothTables(ctx, paths ? "with paths" : "without paths", [&](Side &side, Tables kind) {
            Made made(side, world, kind);
            made.Start();
            if (paths) made.LogIn();
            for (uint32_t i = 0; i < cITSWebService::kPathCount; ++i) side.Text("path", std::string(made.web->GetPath(i)->ToChar()));
            made.DumpAll();
            made.service->mErrorCode = 0;
            side.Text("server", std::string(made.web->GetServer(false)->ToChar()));
            side.Text("secure", std::string(made.web->GetServer(true)->ToChar()));
            side.Log("error %u", made.web->GetErrorCode());
            side.Text("error", std::string(made.web->GetErrorText()->ToChar()));
            made.web->SetProgressWindow(reinterpret_cast<cIGZUnknown *>(0x1234));
            side.Log("window %p", made.web->GetProgressWindow());
            made.web->SetUnidentified148(0x778899aa);
            made.web->SetTimeout(77);
            side.Log("timeout %u auto %d", made.service->mClient->mTimeoutSeconds, made.web->GetAutoLogin());
            made.service->mAutoLogin = true;
            side.Log("auto %d", made.web->GetAutoLogin());
            for (int i = 0; i < 4; ++i) {
                made.web->MakeTransactionId();
                side.Text("id", made.service->mTransactionId);
            }
            made.DumpAll();
        });
    }
}

// Every combination of the texts that decide. Covers 0x1cf700 0x1cf6c3
DIFF_TEST(WebService_Ready, 0x1cf700)
{
    Services world;
    const Threads threads;
    for (int i = 0; i < 64; ++i) {
        BothTables(ctx, "ready, case " + std::to_string(i), [&](Side &side, Tables kind) {
            Made made(side, world, kind);
            made.Start();
            if ((i & 1) != 0) made.MakePaths();
            if ((i & 2) != 0) made.service->mServer.mString = "s";
            if ((i & 4) != 0) made.service->mSession.mString = "e";
            if ((i & 8) != 0) made.service->mTransactionId.mString = "t";
            if ((i & 16) != 0) made.service->mLoginInfo.mString = "l";
            made.service->mAutoLogin = (i & 32) != 0;
            side.Log("ready %d needs a login %d", made.web->IsReady(), made.web->NeedsLogin());
        });
    }
}

// Covers 0x1cf7bd
DIFF_TEST(WebService_Credentials, 0x1cf7bd)
{
    Services world;
    const Threads threads;
    for (const char *user : {"", "somebody", "a much longer user name than fits"}) {
        for (const char *password : {"", "secret"}) {
            BothTables(ctx, std::string("credentials ") + user, [&](Side &side, Tables kind) {
                Made made(side, world, kind);
                made.Start();
                const cRZString first(user), second(password);
                side.Log("set %d", made.web->SetCredentials(&first, &second));
                made.DumpAll();
            });
        }
    }
}

// Covers 0x1cd8ca 0x1cc3f6 0x1cc464
DIFF_TEST(WebService_AutoLogin, 0x1cd8ca)
{
    Services world;
    const Threads threads;
    for (int i = 0; i < 4; ++i) {
        BothTables(ctx, "auto login, case " + std::to_string(i), [&](Side &side, Tables kind) {
            Made made(side, world, kind);
            made.Start();
            made.service->mAutoLogin = (i & 1) != 0;
            made.web->SetAutoLogin((i & 2) != 0);
            // What the testing service then sends.
            made.service->mLoginInfo.mString = "a login";
            gz::AnyBoolean value((i & 2) != 0);
            side.Log("told %d", made.Send(cTSWebService::kMessageAutoLoginChanged, &value, nullptr));
            side.Log("told nothing %d", made.Send(cTSWebService::kMessageAutoLoginChanged, nullptr, nullptr));
            made.DumpAll();
        });
    }
    BothTables(ctx, "forgotten", [&](Side &side, Tables kind) {
        Made made(side, world, kind);
        made.Start();
        made.service->mLoginInfo.mString = "a login";
        side.Code<void(__thiscall *)(cTSWebService *)>(0x1cc3f6)(made.service);
        made.DumpAll();
    });
}

// An object that is no standard message.
class OtherObject : public cIGZUnknown {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
};

// Covers 0x1cc464 0x1cc6ca 0x1cc988 0x1cc829
DIFF_TEST(WebService_DoMessage, 0x1cc464)
{
    Services world;
    const Threads threads;
    for (const uintptr_t window : {uintptr_t(0), uintptr_t(0x1234)}) {
        BothTables(ctx, "messages", [&](Side &side, Tables kind) {
            Made made(side, world, kind);
            made.Start();
            made.service->mProgressWindow = reinterpret_cast<cIGZUnknown *>(window);
            OtherObject other;
            side.Log("null message %d", static_cast<cIGZMessageTarget2 *>(made.service)->DoMessage(nullptr));
            side.Log("another object %d", static_cast<cIGZMessageTarget2 *>(made.service)->DoMessage(&other));
            side.Log("another type %d", made.Send(0x12345678, nullptr, nullptr));
            cRZTransferProgress progress = {123, 456, 26};
            cRZHTTPTransaction transaction;
            transaction.mId = 5;
            transaction.mStatus = 3;
            for (int i = 0; i < 4; ++i) {
                side.Log("progress %d", made.Send(cTSWebService::kMessageHTTPProgress, (i & 1) != 0 ? &progress : nullptr,
                                                  (i & 2) != 0 ? &transaction : nullptr));
            }
            side.Log("counter %u", ts2_rva_10cb7d8);
            // The end of a request that is not the service's.
            side.Log("done %d", made.Send(cTSWebService::kMessageHTTPDone, nullptr, nullptr));
            side.Log("done %d", made.Send(cTSWebService::kMessageHTTPDone, nullptr, &transaction));
            cTSWebService::Request none(0, cRZString("x"));
            transaction.mUserData = &none;
            side.Log("done %d", made.Send(cTSWebService::kMessageHTTPDone, nullptr, &transaction));
            // The two ways it goes on check the same again.
            for (cRZHTTPTransaction *third : {static_cast<cRZHTTPTransaction *>(nullptr), &transaction}) {
                for (void *user : {static_cast<void *>(nullptr), transaction.mUserData}) {
                    cRZMessage2Standard message;
                    message.SetType(1);
                    if (third != nullptr) message.SetVoid3(third);
                    void *before = std::exchange(transaction.mUserData, user);
                    auto *standard = static_cast<cIGZMessage2Standard *>(&message);
                    side.Log("handled %d", side.Code<bool(__thiscall *)(cTSWebService *, void *)>(0x1cc988)(made.service, standard));
                    side.Code<void(__thiscall *)(cTSWebService *, void *)>(0x1cc829)(made.service, standard);
                    transaction.mUserData = before;
                }
            }
            made.DumpAll();
        });
    }
}

// Covers 0x1cc3dc 0x1cf765 0x1ce44a
DIFF_TEST(WebService_Cancel, 0x1cc3dc)
{
    Services world;
    const Threads threads;
    for (const bool started : {false, true}) {
        BothTables(ctx, "cancel", [&](Side &side, Tables kind) {
            Made made(side, world, kind);
            for (const uint32_t step : {1u, 5u, 3u}) ts2_rva_10cb7e4.Push(step);
            if (started) {
                made.Start();
                side.Log("asked %d", made.web->LoadPaths());
            }
            side.Log("busy %d", made.web->IsBusy());
            made.web->Cancel();
            side.Log("busy %d, worker %d", made.web->IsBusy(), started && made.service->mClient->mWorker != nullptr);
            made.DumpSteps(side);
        });
    }
}

// Covers 0x1cd38d 0x1cf49e
DIFF_TEST(WebService_IsRequestDone, 0x1cd38d)
{
    Services world;
    const Threads threads;
    BothTables(ctx, "requests", [&](Side &side, Tables kind) {
        Made made(side, world, kind);
        made.Start();
        made.LogIn();
        const cRZString path("C:\\keywords.txt");
        for (int i = 0; i < 3; ++i) side.Log("asked %u", made.web->RequestAlbumKeywords(&path));
        for (uint32_t id = 0; id < 5; ++id) side.Log("%u: %d", id, made.web->IsRequestDone(id));
        made.service->mPending.remove(2); // known to the client only
        side.Log("busy %d, 2: %d", made.web->IsBusy(), made.web->IsRequestDone(2));
        made.service->mPending.push_back(9); // unknown to the client
        side.Log("9: %d", made.web->IsRequestDone(9));
    });
}

// ---- the step stack ----

// Covers 0x1ce551 0x1ce4aa 0x1ce4fe 0x1ce4f6 0x1ce44a
DIFF_TEST(WebService_Steps, 0x1ce551)
{
    Compare(ctx, "steps", [&](Side &side) {
        const Statics statics;
        cTSWebServiceSteps *steps = &ts2_rva_10cb7e4;
        const auto push = side.Code<void(__thiscall *)(void *, uint32_t)>(0x1ce551);
        const auto next = side.Code<uint32_t(__thiscall *)(void *)>(0x1ce4aa);
        const auto pop = side.Code<uint32_t(__thiscall *)(void *, uint32_t, uint32_t)>(0x1ce4fe);
        const auto clear = side.Code<void(__thiscall *)(void *)>(0x1ce44a);
        side.Log("empty: next %u", next(steps));
        side.Log("empty: pop %u", pop(steps, 0, 0));
        side.Code<void(__thiscall *)(void *)>(0x1ce4f6)(steps);
        Made::DumpSteps(side);
        for (const uint32_t step : {4u, 5u, 6u, 0xffffffffu}) push(steps, step);
        Made::DumpSteps(side);
        side.Log("next %u", next(steps));
        side.Log("pop %u", pop(steps, 0, 0));
        side.Log("next %u", next(steps));
        clear(steps);
        Made::DumpSteps(side);
        clear(steps);
        side.Log("pop %u", pop(steps, 0, 0));
        side.Log("pop %u", pop(steps, 1, 2));
        clear(steps);
        Made::DumpSteps(side);
    });
}

// ---- connecting ----

const char *const kIni = "[Paths]\r\nServer=site.example.com\r\nUploadSim=/us\r\nUploadLot=/ul\r\nUploadStory=/ut\r\n"
                         "ContentHomepage=/home\r\nDownloadFile=/down\r\nCheckIfFilesExist=/check\r\nObtainLkey=/lkey\r\n"
                         "AlbumKeywords=/album\r\nPatchCheck=/patch\r\nUploadPet=/up\r\n";

// Covers 0x1cd4c1
DIFF_TEST(WebService_ReadIni, 0x1cd4c1)
{
    Services world;
    const Threads threads;
    std::string withoutPath = kIni, withoutServer = kIni;
    withoutPath.erase(withoutPath.find("PatchCheck"), 19);
    withoutServer.erase(withoutServer.find("Server"), 25);
    for (const std::string &text : {std::string(kIni), withoutPath, withoutServer, std::string(), std::string("no ini file"), std::string("(none)")}) {
        BothTables(ctx, "ini file of " + std::to_string(text.size()), [&](Side &side, Tables kind) {
            const std::string path = world.File("TSWebService.ini");
            RemoveFile(path);
            if (text != "(none)") MakeFile(path, text);
            Made made(side, world, kind);
            made.Start();
            side.Log("read %d", side.Code<bool(__thiscall *)(cTSWebService *)>(0x1cd4c1)(made.service));
            made.DumpAll();
            made.madePaths.reset(made.service->mPaths);
            RemoveFile(path);
        });
    }
}

// Covers 0x1cdcde
DIFF_TEST(WebService_LocalIni, 0x1cdcde)
{
    Services world;
    for (const bool there : {false, true}) {
        Compare(ctx, "marker", [&](Side &side) {
            if (there) MakeFile(world.File("web_test"));
            side.Log("%d", side.Code<bool(__cdecl *)()>(0x1cdcde)());
            RemoveFile(world.File("web_test"));
        });
    }
}

// The whole way to a login, with what can go wrong on it.
struct Login {
    std::string what;
    bool automatic = false;   // with the login info kept from before
    bool credentials = true;
    bool local = false;       // the ini file is there, and the marker for it
    bool iniOnly = false;     // the ini file is there without the marker
    Answer ini{0, nullptr, nullptr, nullptr, kIni};
    Answer login{0, "0", "OK", nullptr, "0,user,new session,new login"};
    bool noLoginInfo = false; // automatic, but nothing was kept
    const char *user = "somebody", *password = "secret";
};

// Covers 0x1cefd8 0x1cf80e 0x1cd4c1 0x1cc6ca 0x1cd940
DIFF_TEST(WebService_Connect, 0x1cefd8)
{
    Services world;
    const Threads threads;
    std::vector<Login> cases = {{"a login"},
                                {"an automatic login", true},
                                {"no credentials", false, false},
                                {"a local ini", false, true, true},
                                {"an ini without its marker", false, true, false, true}};
    const auto add = [&](const std::string &what, auto change) {
        for (const bool automatic : {false, true}) {
            cases.push_back({what, automatic});
            change(cases.back());
        }
    };
    add("no ini", [](Login &l) { l.ini.status = 4; });
    add("an empty ini", [](Login &l) { l.ini.body = "nothing"; });
    add("no login answer", [](Login &l) { l.login.status = 2; });
    add("a refused login", [](Login &l) { l.login.code = "102"; });
    add("a login without headers", [](Login &l) { l.login.code = nullptr; });
    for (const char *body : {"", "0", "0,a", "0,a,b", "0,a,b,c,d", "0,a,b,c,d,e", "0,a,b,c,d,e,f", "7,wrong", "102,x", "103,", "x,y,z,w", ",",
                             "135,x,y,z", "6004,no", "0,,,", " 0 , a , b , c "}) {
        add(std::string("the answer '") + body + "'", [&](Login &l) { l.login.body = body; });
    }
    cases.push_back({"no user name"});
    cases.back().user = "";
    cases.push_back({"no password"});
    cases.back().password = "";
    for (const char *body : {"0,user,new session,new login", "7,wrong", ""}) {
        cases.push_back({std::string("nothing kept, the answer '") + body + "'", true});
        cases.back().noLoginInfo = true;
        cases.back().login.body = body;
    }
    for (const Login &login : cases) {
        BothTables(ctx, "connect: " + login.what + (login.automatic ? " (automatic)" : ""), [&](Side &side, Tables kind) {
            const std::string path = world.File("TSWebService.ini"), marker = world.File("web_test");
            if (login.local) MakeFile(marker);
            if (login.local || login.iniOnly) MakeFile(path, kIni);
            Made made(side, world, kind);
            made.Start();
            if (login.automatic) {
                if (!login.noLoginInfo) made.service->mLoginInfo.mString = "old login";
                made.service->mAutoLogin = true;
            }
            if (login.credentials) {
                made.service->mUserName.mString = login.user;
                made.service->mPassword.mString = login.password;
            }
            side.Log("connect %d", made.web->Connect());
            made.DumpAll();
            for (const Answer *answer : {&login.ini, &login.login}) {
                if (made.Requests() == 0) break;
                if (login.local && answer == &login.ini) continue;
                made.Finish(*answer);
                made.DumpAll();
            }
            side.Log("ini left %d", FileThere(path));
            made.madePaths.reset(made.service->mPaths);
            RemoveFile(path);
            RemoveFile(marker);
        });
    }
}

// Connect and LoadPaths with the addresses known, or logged in. Covers 0x1cefd8 0x1cefb0
DIFF_TEST(WebService_ConnectAgain, 0x1cefb0)
{
    Services world;
    const Threads threads;
    for (int i = 0; i < 16; ++i) {
        BothTables(ctx, "connect again, case " + std::to_string(i), [&](Side &side, Tables kind) {
            Made made(side, world, kind);
            made.Start();
            if ((i & 1) != 0) made.MakePaths();
            if ((i & 2) != 0) made.service->mSession.mString = "session";
            if ((i & 4) != 0) made.service->mLoginInfo.mString = "login";
            made.service->mUserName.mString = made.service->mPassword.mString = "x";
            side.Log("%d", (i & 8) != 0 ? made.web->LoadPaths() : made.web->Connect());
            made.DumpAll();
            if (made.Requests() != 0) {
                made.Finish({0, nullptr, nullptr, nullptr, kIni});
                made.DumpAll();
            }
            if (made.madePaths == nullptr) made.madePaths.reset(made.service->mPaths);
        });
    }
}

// Every step, after a success and after a failure. Covers 0x1cf80e
DIFF_TEST(WebService_Advance, 0x1cf80e)
{
    Services world;
    const Threads threads;
    for (uint32_t step = 0; step < 12; ++step) {
        for (int i = 0; i < 32; ++i) {
            BothTables(ctx, "step " + std::to_string(step) + ", case " + std::to_string(i), [&](Side &side, Tables kind) {
                Made made(side, world, kind);
                made.Start();
                made.MakePaths();
                made.service->mSecureServer.mString = "https://site";
                if ((i & 2) != 0) made.service->mSession.mString = "session";
                if ((i & 16) != 0) made.service->mTransactionId.mString = "12";
                if ((i & 4) != 0) made.service->mErrorCode = 3;
                made.service->mAutoLogin = (i & 8) != 0;
                made.service->mLoginInfo.mString = "login";
                ts2_rva_10cb7e4.Push(step);
                side.Log("%d", side.Code<bool(__thiscall *)(cTSWebService *, bool)>(0x1cf80e)(made.service, (i & 1) != 0));
                made.DumpAll();
            });
        }
    }
}

// Covers 0x1ce9ab 0x1cc464 0x1cf80e 0x9925f0 0x992566
DIFF_TEST(WebService_CheckConnection, 0x1ce9ab)
{
    Services world;
    const Threads threads;
    for (const bool connected : {false, true}) {
        BothTables(ctx, "ping", [&](Side &side, Tables kind) {
            Made made(side, world, kind);
            made.Start();
            side.Log("%d", made.web->CheckConnection());
            const cRZHTTPPing::Job *job = Threads::pings.at(0);
            side.Text("host", job->mAddress.mHostName);
            side.Log("job: ping %d number %u elapsed %p target %d refs %d", job->mPing == made.service->mPing, job->mId, job->mElapsed,
                     job->mTarget == static_cast<cIGZMessageTarget2 *>(made.service), made.service->mRefCount);
            made.DumpAll();
            const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
            message->SetType(cRZHTTPPing::kMessageDone);
            message->SetData2(connected);
            side.Log("told %d", static_cast<cIGZMessageTarget2 *>(made.service)->DoMessage(message.Get()));
            made.DumpAll();
            --made.service->mRefCount; // the job's, which its thread would release
        });
    }
}

bool __fastcall RefusePing(cRZHTTPPing *, void *, const cRZString *host, uint32_t *id, cIGZMessageTarget2 *target, uint32_t *elapsed)
{
    gSide->Text("no ping", *host);
    gSide->Log("id %p target %d elapsed %p", id, target != nullptr, elapsed);
    return false;
}

// What the service does when nothing goes out: a ping that fails at once, and a client whose request ids start again at 0,
// the id that means "not sent". Covers 0x1ce9ab 0x1cefd8 0x1cf49e 0x1cea44 0x1cf072 0x1cf80e
DIFF_TEST(WebService_NotSent, 0x1ce9ab)
{
    Services world;
    const Threads threads;
    BothTables(ctx, "no ping", [&](Side &side, Tables kind) {
        const shape::StandIn refused(0x9925f0, &cRZHTTPPing::Ping, &RefusePing);
        Made made(side, world, kind);
        made.Start();
        side.Log("%d", made.web->CheckConnection());
        made.DumpAll();
    });
    const char *const calls[] = {"the ini", "a login", "an automatic login", "keywords", "a patch", "a package"};
    for (size_t i = 0; i < std::size(calls); ++i) {
        BothTables(ctx, std::string("not sent: ") + calls[i], [&](Side &side, Tables kind) {
            Made made(side, world, kind);
            made.Start();
            if (i != 0) made.LogIn();
            if (i == 1 || i == 2) made.service->mSession.mString.clear();
            made.service->mAutoLogin = i == 2;
            made.service->mUserName.mString = made.service->mPassword.mString = "x";
            made.service->mClient->mLastRequestId = 0xffffffff;
            const cRZString text("x");
            switch (i) {
            case 3: side.Log("%u", made.web->RequestAlbumKeywords(&text)); break;
            case 4: side.Log("%d", made.web->CheckForPatch()); break;
            case 5: side.Log("%d", made.web->DownloadPackage(&text, &text, 0, &text)); break;
            default: side.Log("%d", made.web->Connect()); break;
            }
            made.DumpAll();
        });
    }
}

// ---- asking the site ----

// Covers 0x1cf072 0x1cf264 0x1ce754
DIFF_TEST(WebService_Download, 0x1cf072)
{
    Services world;
    const Threads threads;
    for (const char *name : {"", "a package.package"}) {
        for (const char *path : {"", "C:\\down\\a file"}) {
            for (const char *asset : {"", "99"}) {
                for (uint32_t kind = 0; kind < 7; ++kind) {
                    BothTables(ctx, std::string("download '") + name + "' '" + asset + "' " + std::to_string(kind), [&](Side &side, Tables tables) {
                        Made made(side, world, tables);
                        made.Start();
                        made.LogIn();
                        if (asset[0] == 0) made.service->mTransactionId.mString.clear();
                        const cRZString first(name), second(path), third(asset);
                        side.Log("package %d", made.web->DownloadPackage(&first, &second, kind, &third));
                        made.DumpAll();
                        side.Log("xml %d", made.web->DownloadXml(&third, &second, kind));
                        made.DumpAll();
                    });
                }
            }
        }
    }
    // Without the common system the address stays unfinished.
    BothTables(ctx, "no common system", [&](Side &side, Tables tables) {
        world.hasCommon = false;
        Made made(side, world, tables);
        made.Start();
        made.LogIn();
        const cRZString text("x");
        side.Log("package %d", made.web->DownloadPackage(&text, &text, 0, &text));
        side.Log("xml %d", made.web->DownloadXml(&text, &text, 0));
        side.Log("patch %d", made.web->CheckForPatch());
        made.DumpAll();
        world.hasCommon = true;
    });
}

// Covers 0x1ce754
DIFF_TEST(WebService_AddIdentity, 0x1ce754)
{
    Services world;
    const Threads threads;
    for (int i = 0; i < 16; ++i) {
        BothTables(ctx, "identity, case " + std::to_string(i), [&](Side &side, Tables kind) {
            Made made(side, world, kind);
            made.Start();
            if ((i & 1) != 0) made.service->mSession.mString = "session";
            if ((i & 2) != 0) made.service->mTransactionId.mString = "12";
            made.service->mLoginInfo.mString = "login";
            world.hasCommon = (i & 8) == 0;
            cRZString url("http://x");
            side.Log("%d", made.web->AddIdentity(&url, (i & 4) != 0));
            side.Text("url", url);
            made.DumpAll();
            world.hasCommon = true;
        });
    }
}

// Covers 0x1cf49e
DIFF_TEST(WebService_AlbumKeywords, 0x1cf49e)
{
    Services world;
    const Threads threads;
    for (const uint32_t language : {1u, 12u}) {
        BothTables(ctx, "keywords", [&](Side &side, Tables kind) {
            world.language = language;
            Made made(side, world, kind);
            made.Start();
            made.LogIn();
            const cRZString path("C:\\keywords.txt");
            side.Log("%u", made.web->RequestAlbumKeywords(&path));
            made.DumpAll();
            world.language = 1;
        });
    }
}

// Covers 0x1cecda
DIFF_TEST(WebService_CheckFiles, 0x1cecda)
{
    Services world;
    const Threads threads;
    const Texts none{}, one{"one"}, three{"one", "", "three.package"};
    for (const Texts *names : {&none, &one, &three}) {
        for (uint32_t kind = 0; kind < 6; ++kind) {
            for (int i = 0; i < 4; ++i) {
                BothTables(ctx, "check files, kind " + std::to_string(kind) + ", case " + std::to_string(i), [&](Side &side, Tables tables) {
                    Made made(side, world, tables);
                    made.Start();
                    made.LogIn();
                    if ((i & 2) != 0) made.service->mSession.mString.clear();
                    side.Log("%d", made.web->CheckIfFilesExist(&names->vector, kind, (i & 1) != 0));
                    made.DumpAll();
                });
            }
        }
    }
}

// Covers 0x1cea44
DIFF_TEST(WebService_CheckForPatch, 0x1cea44)
{
    Services world;
    const Threads threads;
    for (const bool paths : {false, true}) {
        BothTables(ctx, "patch check", [&](Side &side, Tables tables) {
            Made made(side, world, tables);
            made.Start();
            made.service->mServer.mString = "http://site";
            if (paths) made.LogIn();
            side.Log("%d", made.web->CheckForPatch());
            made.DumpAll();
            made.Finish({0, "0", "OK", nullptr, "http://a.patch/"});
            made.DumpAll();
        });
    }
}

} // namespace
