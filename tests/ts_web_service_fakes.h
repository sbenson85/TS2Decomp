#pragma once
// Shared by the tests of cTSWebService (ts_web_service*.cpp): the game around the service, and a service of either side.
//
// Nothing here reaches the network: the service's HTTP client and its ping are the side's own and real, but the only way
// out is a thread, and cRZThread::StartRoutine (0x1b9bc1) is stood in for on both sides. The answers of the web site are
// made here and handed to the service as the client's messages.
#include "gz_www_system_fakes.h"
#include "logging_property_set.h"
#include "ts_services_fixture.h"

#include "app/ReportFinish.h"
#include "gz/cGZAny.h"
#include "gz/cICommand.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cIGZPersistResourceManager.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/PathFileOps.h"
#include "rz/WinApiTables.h"
#include "rz/cRZStopwatch.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cTSWebService.h"

#include <cstring>
#include <map>
#include <memory>
#include <optional>
#include <utility>

namespace webfx {

using namespace wwwfx;

// An object of the game's as the code under test sees it: a table with the slots the test fills in. Its references are
// counted; how often a service is asked for, and in what order they are released, is not compared (Services::Check
// compares the balance).
struct Fake {
    static constexpr size_t kSlots = 48;
    void *const *table;
    const char *name;
    int references = 0;
    void *slots[kSlots];

    explicit Fake(const char *called) : table(slots), name(called)
    {
        for (void *&slot : slots) slot = reinterpret_cast<void *>(&Unexpected);
        Set(1, &AddRef);
        Set(2, &Release);
    }
    template <class Fn> void Set(size_t slot, Fn function) { slots[slot] = reinterpret_cast<void *>(function); }

    static void __fastcall Unexpected(Fake *self)
    {
        std::fprintf(stderr, "ts_web_service: an unexpected call of %s\n", self->name);
        std::abort();
    }
    static uint32_t __fastcall AddRef(Fake *self) { return static_cast<uint32_t>(++self->references); }
    static uint32_t __fastcall Release(Fake *self) { return static_cast<uint32_t>(--self->references); }
};

inline std::string AnyText(const void *value)
{
    const auto *any = static_cast<const cIGZAny *>(value);
    if (any->GetType() == gz::AnyBoolean(false).GetType()) return static_cast<const gz::AnyBoolean *>(any)->mValue ? "true" : "false";
    if (any->GetType() == gz::AnyString("").GetType()) return static_cast<const gz::AnyString *>(any)->mString->ToChar();
    return "another type";
}

// The original's atexit works on its CRT's exit table, which the harness never initialises: its statics made at first use
// are left to the end of the process.
struct NoExitHandlers {
    static int __cdecl AtExit(void(__cdecl *)()) { return 0; }
    shape::CodePatch atExit{0x824cbe, reinterpret_cast<const void *>(&AtExit)};
};

// The system's temporary directory, where a message puts a body file, as one of the test's own.
struct TemporaryDirectory {
    static inline std::string path;
    static DWORD WINAPI GetPath(DWORD, wchar_t *out)
    {
        DWORD length = 0;
        for (const char c : path) out[length++] = static_cast<wchar_t>(c);
        out[length] = 0;
        return length;
    }
    static DWORD WINAPI GetLongPath(const wchar_t *from, wchar_t *to, DWORD)
    {
        const size_t length = std::wcslen(from);
        std::memmove(to, from, (length + 1) * sizeof(wchar_t));
        return static_cast<DWORD>(length);
    }
    void *before[2];
    TemporaryDirectory()
    {
        path = SandboxFile("web\\");
        before[0] = std::exchange(ts2_rva_10cb5e0.getTempPath, reinterpret_cast<void *>(&GetPath));
        before[1] = std::exchange(ts2_rva_10cb5e0.getLongPathName, reinterpret_cast<void *>(&GetLongPath));
    }
    ~TemporaryDirectory()
    {
        ts2_rva_10cb5e0.getTempPath = before[0];
        ts2_rva_10cb5e0.getLongPathName = before[1];
    }
};

// The clock as a seed (0xffffffff), the same on both sides; any other seed is taken as it is.
struct FixedClock {
    static constexpr uint32_t kSeed = 0x13572468;
    static cRZRandom *__fastcall Construct(cRZRandom *self, void *, uint32_t seed) { return self->Construct(seed == 0xffffffff ? kSeed : seed); }
    static uint32_t Seed(int, uint32_t) { return kSeed; }

    shape::CodePatch construct{0x1b8bc8, reinterpret_cast<const void *>(&Construct)};
    decltype(gRZRandomClockSeedOverride) before = std::exchange(gRZRandomClockSeedOverride, &Seed);

    FixedClock() = default;
    ~FixedClock() { gRZRandomClockSeedOverride = before; }
    FixedClock(const FixedClock &) = delete;
    FixedClock &operator=(const FixedClock &) = delete;
};

// The game's services, for both sides. What they answer is set by the test before each side runs.
struct Services {
    // ---- what they answer ----
    bool hasTesting = true, hasCommon = true, hasCheats = true, hasFramework = true;
    std::map<std::string, std::string> settings;
    bool autodial = true;
    uint32_t language = 1;
    std::string region = "14716", contents = "1.0.0,2.1.3", version = "1.18.0.187";
    std::map<uint32_t, std::string> directories; // the options' texts

    // ---- the services ----
    Fake framework{"framework"}, testing{"testing service"}, settingsService{"settings"}, network{"net manager"},
        ssl{"SSL manager"}, common{"common system"}, cheats{"cheat system"}, languages{"language manager"},
        messages{"message server"}, windows{"window manager"}, resources{"resource manager"}, options{"application options"};
    void *director[16] = {};
    static inline Services *current = nullptr;

    svcfx::AllocatorScope allocator;
    propfx::ImageHeap heap;
    WideFunctions files;
    svcfx::Globals globals;
    const NoExitHandlers exits;
    const TemporaryDirectory temporary;
    const FixedClock clock;
    shape::StandIn version_{0x1c9b6d, &appbase::cRZVersion::GetFileVersion, &StandFileVersion};
    shape::StandIn ticks{0x1c9244, &cRZStopwatch::ReadTsc, &StandReadTsc};

    Services()
    {
        current = this;
        for (void *&slot : director) slot = reinterpret_cast<void *>(&Fake::Unexpected);
        director[12] = reinterpret_cast<void *>(&Framework);
        globals.Set(0x10c9390, director);
        globals.Set(0x10c9378, &framework);
        globals.Set(0x10f51c8, &languages);
        globals.Set(0x10f519c, &messages);
        globals.Set(0x10f51ac, &windows);
        globals.Set(0x10f51a8, &resources);
        globals.Set(0x10cc040, &options);

        framework.Set(5, &GetSystemService);
        testing.Set(4, &AddNotification);
        testing.Set(5, &RemoveNotification);
        settingsService.Set(3, &SetProperty);
        settingsService.Set(4, &RemoveProperty);
        settingsService.Set(9, &GetPropertyValue);
        network.Set(11, &IsAutodialEnabled);
        network.Set(12, &SetAutodialEnabled);
        ssl.Set(11, &SetCertificateFile);
        common.Set(17, &GetRegionCode);
        common.Set(19, &GetContentVersions);
        cheats.Set(4, &AddCommand);
        languages.Set(7, &GetLanguage);
        languages.Set(24, &GetLanguageCode);
        languages.Set(26, &GetCountryCode);
        messages.Set(4, &MessagePost);
        messages.Set(5, &ListenTo);
        messages.Set(6, &StopListeningTo);
        windows.Set(12, &PostWinMessage);
        resources.Set(3, &GetResource);
        options.Set(4, &GetOptionText);

        directories[0xce02aeb0] = SandboxFile("web\\Downloads\\");
        directories[0xcc9f7591] = SandboxFile("web\\Certificates\\");
        directories[0x2bcfce83] = SandboxFile("web\\Config\\");
        CreateDirectoryA(SandboxFile("web").c_str(), nullptr);
        for (const auto &[option, path] : directories) CreateDirectoryA(path.c_str(), nullptr);
    }
    ~Services() { current = nullptr; }

    std::string File(const char *name) const { return directories.at(0x2bcfce83) + name; }

    // The references still held.
    void Check(Side &side)
    {
        for (Fake *fake : {&framework, &testing, &settingsService, &network, &ssl, &common, &cheats, &languages, &messages, &windows,
                           &resources, &options}) {
            if (fake->references != 0) side.Log("%s: %d references", fake->name, fake->references);
            fake->references = 0;
        }
    }

    static void *__fastcall Framework(void *, void *) { return current->hasFramework ? &current->framework : nullptr; }
    static bool __fastcall GetSystemService(Fake *, void *, uint32_t service, uint32_t iid, void **out)
    {
        const auto answer = [service, iid]() -> Fake * {
            if (service == 0x04fa845b && iid == 0x652294c7) return &current->messages;
            if (service == 0x654383c9 && iid == 0x223b8812) return &current->network;
            if (service == 0x2c805c54 && iid == 0x223b8812) return &current->ssl;
            if (service == 0x8af76dc8 && iid == 0x4af76d8c) return current->hasCommon ? &current->common : nullptr;
            if (service == 0x2a4915ea && iid == 0x4a490e00) return current->hasCheats ? &current->cheats : nullptr;
            if (service == cGZPropertyManagerString::kServiceId && iid == cIGZPropertyManagerString::kIid) return current->hasTesting ? &current->testing : nullptr;
            if (service == 0x0ac1887e && iid == 0x4bb0d269) return &current->settingsService;
            gSide->Log("an unknown service: %08x %08x", service, iid);
            return nullptr;
        }();
        if (answer == nullptr) return false;
        ++answer->references;
        *out = answer;
        return true;
    }

    static bool __fastcall AddNotification(Fake *, void *, cIGZMessageTarget2 *target, uint32_t type, const GZServiceString *key,
                                           void *value)
    {
        gSide->Log("testing.AddNotification %08x %s=%s target %d", type, key->c_str(), AnyText(value).c_str(), target != nullptr);
        return true;
    }
    static bool __fastcall RemoveNotification(Fake *, void *, cIGZMessageTarget2 *target, uint32_t type, const GZServiceString *key)
    {
        gSide->Log("testing.RemoveNotification %08x %s target %d", type, key->c_str(), target != nullptr);
        return true;
    }
    static bool __fastcall SetProperty(Fake *, void *, const GZServiceString *key, void *value)
    {
        gSide->Log("settings.Set %s=%s", key->c_str(), AnyText(value).c_str());
        const difftest::NotCounted bookkeeping;
        current->settings[key->c_str()] = AnyText(value);
        return true;
    }
    static bool __fastcall RemoveProperty(Fake *, void *, const GZServiceString *key)
    {
        gSide->Log("settings.Remove %s", key->c_str());
        const difftest::NotCounted bookkeeping;
        current->settings.erase(key->c_str());
        return true;
    }
    static bool __fastcall GetPropertyValue(Fake *, void *, const GZServiceString *key, void *out)
    {
        const auto found = current->settings.find(key->c_str());
        gSide->Log("settings.Get %s: %d", key->c_str(), found != current->settings.end());
        if (found == current->settings.end()) return false;
        return static_cast<cIGZAny *>(out)->Assign(gz::AnyString(found->second.c_str()));
    }
    static bool __fastcall IsAutodialEnabled(Fake *) { return current->autodial; }
    static bool __fastcall SetAutodialEnabled(Fake *, void *, bool enabled)
    {
        gSide->Log("network.SetAutodialEnabled %d", enabled);
        current->autodial = enabled;
        return true;
    }
    static bool __fastcall SetCertificateFile(Fake *, void *, const char *path)
    {
        gSide->Log("ssl.SetCertificateFile %s", path);
        return true;
    }
    static bool __fastcall GetRegionCode(Fake *, void *, cIGZString *out)
    {
        out->Append(current->region.c_str());
        return true;
    }
    static bool __fastcall GetContentVersions(Fake *, void *, cIGZString *out)
    {
        out->Append(current->contents.c_str());
        return true;
    }
    static bool __fastcall AddCommand(Fake *, void *, nGZCommandParser::cICommand *command)
    {
        command->AddRef();
        gSide->Log("cheats.AddCommand %s", command->GetName());
        command->Release();
        return true;
    }
    static uint32_t __fastcall GetLanguage(Fake *) { return current->language; }
    static bool __fastcall GetLanguageCode(Fake *, void *, cIGZString *out, uint32_t language)
    {
        out->FromChar(language == 0 ? "de" : "?");
        return true;
    }
    static bool __fastcall GetCountryCode(Fake *, void *, cIGZString *out, uint32_t country)
    {
        out->FromChar(country == 0 ? "at" : "?");
        return true;
    }
    static void __fastcall PostWinMessage(Fake *, void *, void *window, uint32_t id, uint32_t a, uint32_t b, uint32_t c)
    {
        gSide->Log("window %08x message %08x: %u %u %u", static_cast<uint32_t>(reinterpret_cast<uintptr_t>(window)), id, a, b, c);
    }
    static uint32_t __fastcall GetResource(Fake *, void *, const cGZPersistResourceKey *key, uint32_t iid, void **out, uint32_t flags,
                                           uint32_t)
    {
        const auto *words = reinterpret_cast<const uint32_t *>(key);
        const difftest::NotCounted bookkeeping;
        gSide->Log("text %08x %08x %08x %08x iid %08x flags %x", words[0], words[1], words[2], words[3], iid, flags);
        char text[64];
        std::snprintf(text, sizeof text, "text %08x/%08x", words[1], words[2]);
        auto *made = new cRZString(text);
        made->AddRef();
        made->AddRef(); // kept: freed with the test
        *out = made;
        current->texts.emplace_back(made);
        return 1;
    }
    std::vector<std::unique_ptr<cRZString>> texts;
    static bool __fastcall GetOptionText(Fake *, void *, uint32_t option, cIGZString *out, uint32_t a, uint32_t b, int32_t mask)
    {
        if (a != 1 || b != 0 || mask != -1) gSide->Log("option %08x: %u %u %d", option, a, b, mask);
        out->FromChar(current->directories.at(option).c_str());
        return true;
    }
    static uint8_t __fastcall StandFileVersion(appbase::cRZVersion *, void *, cRZString *out)
    {
        out->mString = current->version;
        return 1;
    }
    static void __cdecl StandReadTsc(uint64_t *out) { *out = 0x123456789abcdef0; }

    static bool __fastcall ListenTo(Fake *, void *, cIGZMessageTarget2 *target, uint32_t type)
    {
        gSide->Log("messages.AddNotification %08x target %d", type, target != nullptr);
        return true;
    }
    static bool __fastcall StopListeningTo(Fake *, void *, cIGZMessageTarget2 *target, uint32_t type)
    {
        gSide->Log("messages.RemoveNotification %08x target %d", type, target != nullptr);
        return true;
    }
    static bool __fastcall MessagePost(Fake *, void *, cIGZMessage2 *message, bool urgent)
    {
        auto *standard = static_cast<cIGZMessage2Standard *>(message);
        const uint32_t type = standard->GetType();
        gSide->Log("post %08x urgent %d: %d %08x, %d %08x, %d, %d, string %d, object %d, extra %d", type, urgent, standard->HasData1(),
                   type == cITSWebService::kMessageFilesChecked ? 0 : standard->GetData1(), standard->HasData2(), standard->GetData2(),
                   standard->HasData3(), standard->HasData4(), standard->HasString(), standard->HasIGZUnknown(), standard->HasExtra());
        if (standard->HasString()) {
            void *found = nullptr;
            standard->GetString(cRZString::kGZIID_cIGZString, &found);
            auto *text = static_cast<cIGZString *>(found);
            gSide->Text("  string", std::string(text->ToChar()));
            text->Release();
        }
        if (type == cITSWebService::kMessageFilesChecked && standard->GetVoid1() != nullptr) {
            // As the content support does: reads the list and drops it.
            auto *list = static_cast<cITSWebService::cICheckIfFilesExistOnServerList *>(standard->GetVoid1());
            for (uint32_t i = 0; list->GetName(i)->Strlen() != 0; ++i) {
                gSide->Log("  %s: %d", list->GetName(i)->ToChar(), list->Exists(i));
            }
            gSide->Log("  released: %u", list->ReleaseWithEntries());
        }
        return true;
    }
};

// Threads are not started: their data is kept, and what they were for is logged.
struct Threads {
    static inline std::vector<cRZHTTPPing::Job *> pings;
    static inline std::vector<cRZHTTPWorker *> workers;
    static uint32_t __fastcall Start(cRZThread *, void *, const void *routine, void *data)
    {
        const difftest::NotCounted bookkeeping;
        if (routine == GameAddress<void>(0x992868) || routine == reinterpret_cast<const void *>(&cRZHTTPPing::RunJob)) {
            gSide->Log("thread: ping");
            pings.push_back(static_cast<cRZHTTPPing::Job *>(data));
        } else if (wwwfx::RoutineRva(routine) == 0x99134b) { // cRZHTTPClient::WorkerThread, either side's
            gSide->Log("thread: worker");
            auto *worker = static_cast<cRZHTTPWorker *>(data);
            if (std::find(workers.begin(), workers.end(), worker) == workers.end()) workers.push_back(worker);
        } else {
            gSide->Log("thread: unknown");
        }
        return 1;
    }
    static void DropWorkers()
    {
        for (cRZHTTPWorker *worker : workers) delete worker;
        workers.clear();
    }
    shape::CodePatch image{0x1b9bc1, reinterpret_cast<const void *>(&Start)};
    shape::CodePatch ours{OurStartRoutine(), reinterpret_cast<const void *>(&Start)};
};

// What each side's run starts from: the module's statics, which the image's static initialisers would build.
struct Statics {
    Statics()
    {
        ::new (&ts2_rva_10cb7e4) cTSWebServiceSteps;
        ::new (&ts2_rva_10cb728) cRZString;
        for (rzhttp::HeaderField &field : ts2_rva_10cb748) ::new (&field) rzhttp::HeaderField;
        ts2_rva_10cb7d8 = 7;
        ts2_rva_10f4fc8 = 41;
    }
    ~Statics()
    {
        std::destroy_at(&ts2_rva_10cb7e4);
        std::destroy_at(&ts2_rva_10cb728);
        std::destroy_n(static_cast<rzhttp::HeaderField *>(ts2_rva_10cb748), 3);
    }
};

// Texts as a vector of interfaces.
struct Texts {
    std::vector<std::unique_ptr<cRZString>> texts;
    std::vector<void *> pointers;
    ServiceRefVector vector{};
    Texts(std::initializer_list<std::string> list)
    {
        for (const std::string &text : list) {
            texts.push_back(std::make_unique<cRZString>(text));
            texts.back()->AddRef();
            pointers.push_back(static_cast<cIGZString *>(texts.back().get()));
        }
        vector.mFirst = pointers.data();
        vector.mLast = pointers.data() + pointers.size();
    }
};

// How the calls reach the service: the original's object, ours through our compiler's tables, or ours through the image's
// tables with our hook rows in them.
enum class Tables { Own, Hooked };

// A service built by the side's constructor. Its slots are called as virtual functions, so through the object's tables.
struct Made {
    Side &side;
    Services &world;
    Statics statics;
    hookedtable::HookedTable tables[4]{{cTSWebService::kVTable, 13},
                                       {cTSWebService::kUnknownVTable, 6},
                                       {cTSWebService::kTargetVTable, 4},
                                       {cTSWebService::kWebVTable, 31}};
    cTSWebService *service;
    cITSWebService *web;

    Made(Side &on, Services &services, Tables kind = Tables::Own) : side(on), world(services)
    {
        void *block = ::operator new(sizeof(cTSWebService));
        std::memset(block, 0x5b, sizeof(cTSWebService));
        service = side.Code<cTSWebService *(__thiscall *)(void *)>(0x1cbbf2)(block);
        web = service;
        service->AddRef(); // the game's framework
        if (side.ours && kind == Tables::Hooked) {
            Table(static_cast<cIGZSystemService *>(service)) = tables[0].Word();
            Table(static_cast<rz::cRZUnknownMT *>(service)) = tables[1].Word();
            Table(static_cast<cIGZMessageTarget2 *>(service)) = tables[2].Word();
            Table(web) = tables[3].Word();
        }
    }
    template <class Face> static uint32_t &Table(Face *face) { return *reinterpret_cast<uint32_t *>(face); }

    // Init with the settings of the world, its log dropped.
    void Start()
    {
        const std::string before = side.log;
        service->Init();
        side.log = before;
    }
    ~Made()
    {
        const std::string before = side.log;
        if (service->mClient != nullptr) {
            Drain();
            service->Shutdown();
        }
        side.log = before;
        side.Code<cTSWebService *(__thiscall *)(cTSWebService *, uint32_t)>(0x1cbf61)(service, 1);
        for (cRZHTTPPing::Job *job : Threads::pings) delete job;
        Threads::pings.clear();
        Threads::DropWorkers();
        world.settings.clear();
        world.Check(side);
    }

    void Path(uint32_t index, const char *text) { service->mPaths[index]->mString = text; }
    // As after a successful login.
    void LogIn()
    {
        service->mServer.mString = "http://site";
        service->mSecureServer.mString = "https://site";
        service->mLoginInfo.mString = "the login";
        service->mSession.mString = "the session";
        service->mTransactionId.mString = "4711";
        MakePaths();
    }
    void MakePaths()
    {
        service->mPaths = new cRZString *[cITSWebService::kPathCount];
        for (uint32_t i = 0; i < cITSWebService::kPathCount; ++i) {
            // Each made by the side: the service releases them.
            service->mPaths[i] = side.ours ? new cRZString : ::new (::operator new(sizeof(cRZString))) cRZString;
            service->mPaths[i]->mString = "/path" + std::to_string(i);
            service->mPaths[i]->AddRef();
        }
        madePaths.reset(service->mPaths); // ORIGINAL-BUG: 0x1cdcb6 the service leaves the array
    }
    std::unique_ptr<cRZString *[]> madePaths;

    // ---- the site ----

    size_t Requests() const { return service->mClient->mQueue.size(); }
    // The next request ends: with an answer (headers, body), or without one. Its transaction leaves the client's queue,
    // as the client's thread would have it.
    struct Answer {
        uint32_t status = 0;
        const char *code = "0";     // X-MaxisStatusCode, null for none
        const char *message = "OK"; // X-MaxisStatusMessage
        const char *session = nullptr;
        std::string body;
        bool hasResponse = true;
        uint32_t downloadSize = 0, uploadSize = 0;
    };
    bool Finish(const Answer &answer)
    {
        cRZHTTPTransaction transaction = service->mClient->mQueue.front();
        service->mClient->mQueue.pop_front();
        transaction.mStatus = answer.status;
        transaction.mDownloadSize = answer.downloadSize;
        transaction.mUploadSize = answer.uploadSize;
        cRZHTTPMessage *response = answer.hasResponse ? Response(answer) : nullptr;
        transaction.mResponse = response;
        const bool result = Send(cTSWebService::kMessageHTTPDone, nullptr, &transaction);
        side.Log("  answered: %d", result);
        ReleaseMessage(transaction.mRequest);
        if (response != nullptr) {
            side.Log("  response: %d references, body in a file %d", response->mRefCount, response->mBodyIsFile);
            ReleaseMessage(response);
        }
        return result;
    }
    cRZHTTPMessage *Response(const Answer &answer) const
    {
        auto *response = side.Code<cRZHTTPMessage *(__thiscall *)(void *)>(0x98d6c3)(::operator new(sizeof(cRZHTTPMessage)));
        response->AddRef();
        response->mHeaders.emplace_back("Date", "today");
        if (answer.code != nullptr) response->mHeaders.emplace_back("X-MaxisStatusCode", answer.code);
        if (answer.message != nullptr) response->mHeaders.emplace_back("X-MaxisStatusMessage", answer.message);
        if (answer.session != nullptr) response->mHeaders.emplace_back("X-MaxisSession", answer.session);
        response->mBody = answer.body;
        return response;
    }
    void ReleaseMessage(cRZHTTPMessage *message) const
    {
        side.Code<uint32_t(__thiscall *)(cRZHTTPMessage *)>(0x99108b)(message);
    }
    // A message to the service's target face, null for data that is not there.
    bool Send(uint32_t type, void *second, void *third) const
    {
        const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
        message->SetType(type);
        if (second != nullptr) message->SetVoid2(second);
        if (third != nullptr) message->SetVoid3(third);
        return static_cast<cIGZMessageTarget2 *>(service)->DoMessage(message.Get());
    }
    // Drops what was never answered.
    void Drain()
    {
        for (cRZHTTPTransaction &transaction : service->mClient->mQueue) {
            FreeRequest(static_cast<cTSWebService::Request *>(transaction.mUserData));
            transaction.mUserData = nullptr;
        }
    }
    static void FreeRequest(cTSWebService::Request *request)
    {
        if (request == nullptr) return;
        if (request->mFiles != nullptr) request->mFiles->ReleaseWithEntries();
        delete request;
    }

    // ---- what is compared ----

    void DumpRequest(const cRZHTTPTransaction &transaction) const
    {
        side.Log("request %u", transaction.mId);
        Dump(side, transaction.mRequest);
        const auto *request = static_cast<const cTSWebService::Request *>(transaction.mUserData);
        if (request == nullptr) return;
        side.Log("  for %08x", request->mKind);
        side.Text("  file", request->mPath);
        if (request->mFiles == nullptr) return;
        side.Log("  %u files, %u references", static_cast<uint32_t>(request->mFiles->mEntries.size()), request->mFiles->mRefCount);
        for (const auto *entry : request->mFiles->mEntries) {
            side.Text("    name", std::string(entry->first->ToChar()));
            side.Log("    exists %d", entry->second);
        }
    }
    void DumpAll() const
    {
        side.Log("refs %d error %08x auto login %d autodial %d window %p 148 %08x", service->mRefCount, service->mErrorCode,
                 service->mAutoLogin, service->mAutodialWasEnabled, service->mProgressWindow, service->mUnidentified148);
        side.Text("response text", service->mResponseText);
        side.Text("server", service->mServer);
        side.Text("secure", service->mSecureServer);
        side.Text("login", service->mLoginInfo);
        side.Text("session", service->mSession);
        side.Text("id", service->mTransactionId);
        side.Text("error text", service->mErrorText);
        side.Text("user", service->mUserName);
        side.Text("password", service->mPassword);
        if (service->mPaths == nullptr) side.Log("no paths");
        else for (uint32_t i = 0; i < cITSWebService::kPathCount; ++i) side.Text("path", *service->mPaths[i]);
        for (const uint32_t id : service->mPending) side.Log("pending %u", id);
        DumpSteps(side);
        if (service->mClient != nullptr) {
            for (const cRZHTTPTransaction &transaction : service->mClient->mQueue) DumpRequest(transaction);
        }
    }
    static void DumpSteps(Side &side)
    {
        std::string steps;
        for (const uint32_t step : ts2_rva_10cb7e4.items) steps += " " + std::to_string(step);
        side.Log("steps%s", steps.c_str());
    }
};

// The body on both sides, ours through our own tables and through the hooked ones.
template <class Body> std::string BothTables(difftest::Context &ctx, const std::string &what, Body body)
{
    std::string log;
    for (const Tables kind : {Tables::Own, Tables::Hooked}) {
        log = Compare(ctx, what + (kind == Tables::Own ? "" : " (hooked tables)"), [&](Side &side) { body(side, kind); });
    }
    return log;
}

} // namespace webfx
